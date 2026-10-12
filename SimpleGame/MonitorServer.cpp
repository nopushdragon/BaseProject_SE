#include "stdafx.h"
#include <winsock2.h>
#include <ws2tcpip.h>
#include "MonitorServer.h"
#include <atomic>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>
#include <thread>

#pragma comment(lib, "Ws2_32.lib")

struct MonitorServer::Impl
{
    SOCKET listener = INVALID_SOCKET;
    bool winsock = false;
    std::atomic<bool> stop{false};
    std::thread worker;
    std::mutex mutex;
    std::string snapshot = "{\"ready\":false}";
    std::string html;
    unsigned short port = 0;
    uint64_t published = 0, requests = 0;
    int64_t lastPublished = 0;

    ~Impl()
    {
        stop = true;
        if (worker.joinable())
        {
            worker.join();
        }
        if (listener != INVALID_SOCKET)
        {
            closesocket(listener);
        }
        if (winsock)
        {
            WSACleanup();
        }
    }

    void Serve(SOCKET client)
    {
        ++requests;
        // Bound slow/disconnected clients, request size, and shutdown latency.
        DWORD timeout = 200;
        setsockopt(client,
                   SOL_SOCKET,
                   SO_RCVTIMEO,
                   reinterpret_cast<const char*>(&timeout),
                   sizeof(timeout));
        setsockopt(client,
                   SOL_SOCKET,
                   SO_SNDTIMEO,
                   reinterpret_cast<const char*>(&timeout),
                   sizeof(timeout));
        std::string request;
        char buffer[2048];
        auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(400);
        while (request.find("\r\n\r\n") == std::string::npos && request.size() < 8192 && !stop &&
               std::chrono::steady_clock::now() < deadline)
        {
            int count = recv(client, buffer, sizeof(buffer), 0);
            if (count <= 0)
            {
                return;
            }
            request.append(buffer, count);
        }
        if (request.find("\r\n\r\n") == std::string::npos)
        {
            return;
        }
        std::string lower = request;
        for (auto& c : lower)
        {
            c = char(std::tolower(static_cast<unsigned char>(c)));
        }
        const auto host = "\r\nhost: 127.0.0.1:" + std::to_string(port) + "\r\n";
        const auto localhost = "\r\nhost: localhost:" + std::to_string(port) + "\r\n";
        std::string status = "200 OK", type = "application/json; charset=utf-8", body;
        // No CORS or arbitrary file paths. Host validation prevents DNS rebinding reads.
        if (lower.find(host) == std::string::npos && lower.find(localhost) == std::string::npos)
        {
            status = "403 Forbidden";
            body = "{\"error\":\"loopback host required\"}";
        }
        else if (request.rfind("GET /api/state HTTP/1.", 0) == 0)
        {
            std::lock_guard<std::mutex> guard(mutex);
            body = snapshot;
        }
        else if (request.rfind("GET /api/health HTTP/1.", 0) == 0)
        {
            std::lock_guard<std::mutex> guard(mutex);
            body = "{\"running\":true,\"published\":" + std::to_string(published) +
                   ",\"requests\":" + std::to_string(requests) +
                   ",\"lastPublishedUnixMs\":" + std::to_string(lastPublished) + "}";
        }
        else if (request.rfind("GET / HTTP/1.", 0) == 0 ||
                 request.rfind("GET /index.html HTTP/1.", 0) == 0)
        {
            type = "text/html; charset=utf-8";
            body = html;
        }
        else
        {
            status = "404 Not Found";
            body = "{\"error\":\"not found\"}";
        }
        std::string response =
            "HTTP/1.1 " + status + "\r\nContent-Type: " + type +
            "\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\n" +
            "Content-Security-Policy: default-src 'self'; script-src 'unsafe-inline'; style-src "
            "'unsafe-inline'; connect-src 'self'; frame-ancestors 'none'\r\n" +
            "Connection: close\r\nContent-Length: " + std::to_string(body.size()) + "\r\n\r\n" +
            body;
        size_t sent = 0;
        deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(400);
        while (sent < response.size() && !stop && std::chrono::steady_clock::now() < deadline)
        {
            int count = send(client, response.data() + sent, int(response.size() - sent), 0);
            if (count <= 0)
            {
                break;
            }
            sent += count;
        }
    }

    void Run()
    {
        while (!stop)
        {
            fd_set read;
            FD_ZERO(&read);
            FD_SET(listener, &read);
            timeval timeout{0, 100000};
            if (select(0, &read, nullptr, nullptr, &timeout) <= 0)
            {
                continue;
            }
            SOCKET client = accept(listener, nullptr, nullptr);
            if (client == INVALID_SOCKET)
            {
                continue;
            }
            Serve(client);
            closesocket(client);
        }
    }
};

MonitorServer::MonitorServer(unsigned short port) : impl(std::make_unique<Impl>())
{
    if (!port)
    {
        return;
    }
    wchar_t exe[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    auto path = std::filesystem::path(exe).parent_path() / "Monitor" / "index.html";
    std::ifstream file(path, std::ios::binary);
    if (!file)
    {
        std::cerr << "[MONITOR] Missing dashboard: " << path << '\n';
        return;
    }
    impl->html.assign(std::istreambuf_iterator<char>(file), {});
    WSADATA data{};
    int startup = WSAStartup(MAKEWORD(2, 2), &data);
    if (startup != 0)
    {
        std::cerr << "[MONITOR] WSAStartup failed: " << startup << std::endl;
        return;
    }
    impl->winsock = true;
    impl->listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    BOOL exclusive = TRUE;
    setsockopt(impl->listener,
               SOL_SOCKET,
               SO_EXCLUSIVEADDRUSE,
               reinterpret_cast<const char*>(&exclusive),
               sizeof(exclusive));
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (impl->listener == INVALID_SOCKET ||
        bind(impl->listener, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0 ||
        listen(impl->listener, 8) != 0)
    {
        std::cerr << "[MONITOR] Could not listen on 127.0.0.1:" << port << " (WSA "
                  << WSAGetLastError() << "). Game continues; use --monitor-port <port>.\n";
        return;
    }
    impl->port = port;
    impl->worker = std::thread(
        [this]
        {
            impl->Run();
        });
    std::cout << "[MONITOR] RUNNING http://127.0.0.1:" << port
              << "/ | GET /api/state | GET /api/health | JSON v2, 2 Hz" << std::endl;
}

MonitorServer::~MonitorServer() = default;

bool MonitorServer::Running() const
{
    return impl->worker.joinable();
}

void MonitorServer::Publish(std::string json)
{
    std::lock_guard<std::mutex> guard(impl->mutex);
    impl->snapshot = std::move(json);
    ++impl->published;
    impl->lastPublished = std::chrono::duration_cast<std::chrono::milliseconds>(
                              std::chrono::system_clock::now().time_since_epoch())
                              .count();
}
