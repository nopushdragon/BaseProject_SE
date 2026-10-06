#include "stdafx.h"
#include "Renderer.h"
#define NOMINMAX
#include <Windows.h>
#include <filesystem>
#include <sstream>
#include <iostream>
#include <cstring>
#include <chrono>

using namespace proto;

namespace
{
    // Version covers the vertex layout, topology and shader interpretation.
    constexpr uint32_t CacheVersion = 1;

    uint32_t Checksum(const Geometry& vertices)
    {
        uint32_t hash = 2166136261u;
        const auto* data = reinterpret_cast<const unsigned char*>(vertices.data());
        for (size_t i = 0; i < vertices.size() * sizeof(Vertex); ++i)
        {
            hash = (hash ^ data[i]) * 16777619u;
        }
        return hash;
    }

    Geometry Primitive(const std::filesystem::path& path, bool ring, std::ostream& log)
    {
        const uint32_t count = ring ? 576 : 6;
        uint32_t header[5] = {};
        Geometry vertices(count);
        std::ifstream input(path, std::ios::binary);
        bool valid = bool(input.read(reinterpret_cast<char*>(header), sizeof(header))) &&
                     header[0] == 0x4C4C4D43 && header[1] == CacheVersion &&
                     header[2] == sizeof(Vertex) && header[3] == count;
        if (valid)
        {
            valid = bool(input.read(reinterpret_cast<char*>(vertices.data()),
                                    count * sizeof(Vertex))) &&
                    input.peek() == std::char_traits<char>::eof() &&
                    Checksum(vertices) == header[4];
            for (const auto& v : vertices)
            {
                float values[12];
                std::memcpy(values, &v, sizeof(values));
                for (int i = 0; i < 12; ++i)
                {
                    valid = valid && std::isfinite(values[i]);
                }
            }
        }
        input.close();
        if (valid)
        {
            log << "cache_hit path=" << path.string() << " vertices=" << count << std::endl;
            return vertices;
        }
        vertices.clear();
        if (!ring)
        {
            Vertex a{{-.86f, -.28f, 0}, {0, 0, 1}, {1, 1, 1}, 0, 1, 8};
            Vertex b{{.86f, -.28f, 0}, {0, 0, 1}, {1, 1, 1}, 1, 1, 8};
            Vertex c{{.86f, 2.37f, 0}, {0, 0, 1}, {1, 1, 1}, 1, 0, 8};
            Vertex d{{-.86f, 2.37f, 0}, {0, 0, 1}, {1, 1, 1}, 0, 0, 8};
            vertices = {a, b, c, a, c, d};
        }
        else
        {
            for (int i = 0; i < 96; ++i)
            {
                float a = i * 2 * Pi / 96, b = (i + 1) * 2 * Pi / 96;
                Vertex A{{std::cos(a), 0, std::sin(a)}, {0, -1, 0}, {1, 1, 1}, 0, 0, 6};
                Vertex B{{std::cos(b), 0, std::sin(b)}, {0, -1, 0}, {1, 1, 1}, 0, 0, 6};
                Vertex C = B, D = A;
                C.u = D.u = 1;
                vertices.insert(vertices.end(), {A, B, C, A, C, D});
            }
        }
        header[0] = 0x4C4C4D43;
        header[1] = CacheVersion;
        header[2] = sizeof(Vertex);
        header[3] = count;
        header[4] = Checksum(vertices);
        auto temporary = path;
        temporary += "." + std::to_string(GetCurrentProcessId()) + ".tmp";
        std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
        output.write(reinterpret_cast<const char*>(header), sizeof(header));
        output.write(reinterpret_cast<const char*>(vertices.data()), count * sizeof(Vertex));
        output.close();
        bool saved =
            bool(output) && MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING);
        if (!saved)
        {
            std::error_code error;
            std::filesystem::remove(temporary, error);
        }
        log << "cache_miss_or_invalid path=" << path.string() << " generated_vertices=" << count
            << " saved=" << saved << std::endl;
        return vertices;
    }
} // namespace

void Renderer::InitializeBatches()
{
    wchar_t executable[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, executable, MAX_PATH);
    auto root = std::filesystem::path(executable).parent_path();
    std::error_code error;
    std::filesystem::create_directories(root / "MeshCache", error);
    std::filesystem::create_directories(root / "Logs", error);
    auto session = std::to_string(std::chrono::system_clock::now().time_since_epoch().count()) +
                   "-" + std::to_string(GetCurrentProcessId());
    auto logPath = root / "Logs" / ("render-" + session + ".log");
    profileLog.open(logPath);
    frameLog.open(root / "Logs" / ("frames-" + session + ".csv"));
    std::cout << "[PROFILE] " << logPath.string() << std::endl;
    if (!profileLog || !frameLog)
    {
        std::cerr << "[PROFILE] Cannot write profiling logs in " << root.string() << std::endl;
    }
    profileLog << "schema=3 cache_version=" << CacheVersion
               << " seed=" << (game ? game->map->seed : 0) << " gpu=" << glGetString(GL_RENDERER)
               << " gl=" << glGetString(GL_VERSION) << " build=" << __DATE__ << " " << __TIME__
               << " width=" << width << " height=" << height << std::endl;
    if (houseAtlas && groundAtlas)
    {
        profileLog
            << "environment_art=alpha_houses_18+ground_array_24 grid_metres=2 repeat_metres=4 "
               "cpu_bytes=12582912 gpu_bytes=14680032 static_batch=shared texture_upload=once\n";
    }
    frameLog << "frame,simulation_seconds,draw_calls,shadow_calls,world_calls,post_calls,sprites,"
                "rings,instance_upload_bytes,static_upload_bytes,batch_rebuilds,static_vertices,"
                "prepare_cpu_ms,render_cpu_ms,monotonic_ms,generated_chunks,chunk_cache_hits,"
                "source_mesh_bytes,static_batch_bytes,width,height,bloom,seed,fog,blur,vignette,"
                "exposure,ui_calls,campaign_region,campaign_instance,main_stage,hope\n";
    actors = Upload(Primitive(root / "MeshCache" / "sprite-v1.mesh", false, profileLog));
    ringPrimitive = Upload(Primitive(root / "MeshCache" / "ring-v1.mesh", true, profileLog));
    staticBatch = Upload({}, true);
    glGenBuffers(2, instanceBuffers);
}

void Renderer::UploadInstances(Mesh& mesh, GLuint buffer, const RenderInstances& instances)
{
    static_assert(sizeof(RenderInstance) == 108, "GPU instance layout changed");
    glBindVertexArray(mesh.vao);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    auto bytes = instances.size() * sizeof(RenderInstance);
    // Orphan the small parameter buffer, not the immutable mesh vertex buffer.
    glBufferData(GL_ARRAY_BUFFER, bytes, instances.data(), GL_STREAM_DRAW);
    instanceUploadBytes += bytes;
    const GLint sizes[] = {4, 4, 4, 4, 3, 4, 4};
    const size_t offsets[] = {0, 16, 32, 48, 64, 76, 92};
    for (GLuint i = 0; i < 7; ++i)
    {
        glEnableVertexAttribArray(5 + i);
        glVertexAttribPointer(5 + i,
                              sizes[i],
                              GL_FLOAT,
                              GL_FALSE,
                              sizeof(RenderInstance),
                              reinterpret_cast<const void*>(offsets[i]));
        glVertexAttribDivisor(5 + i, 1);
    }
}

void Renderer::PrepareStaticBatch()
{
    std::vector<BatchEntry> entries;
    entries.reserve(batchEntries.size());
    scene->Visit(
        [&](const Actor& actor, const M4& world)
        {
            const auto* mesh = dynamic_cast<const MeshActor*>(&actor);
            if (!mesh || !mesh->count)
            {
                return;
            }
            M4 origin = IdentityMatrix();
            origin.v[12] = -mesh->meshOrigin.x;
            origin.v[13] = -mesh->meshOrigin.y;
            origin.v[14] = -mesh->meshOrigin.z;
            entries.push_back({mesh->buffer, mesh->first, mesh->count, Multiply(world, origin)});
        });
    bool same = entries.size() == batchEntries.size();
    for (size_t i = 0; same && i < entries.size(); ++i)
    {
        const auto& a = entries[i];
        const auto& b = batchEntries[i];
        same = a.buffer == b.buffer && a.first == b.first && a.count == b.count &&
               std::memcmp(a.model.v, b.model.v, sizeof(a.model.v)) == 0;
    }
    if (same && !staticBatchDirty)
    {
        return;
    }
    std::map<GLuint, const Geometry*> sources;
    for (const auto& pair : chunks)
    {
        sources[pair.second.vao] = pair.second.cpu.get();
    }
    for (const auto& pair : meshCache)
    {
        sources[pair.second.mesh.vao] = pair.second.mesh.cpu.get();
    }
    Geometry merged;
    size_t total = 0;
    for (const auto& entry : entries)
    {
        total += entry.count;
    }
    merged.reserve(total);
    for (const auto& entry : entries)
    {
        auto source = sources.find(entry.buffer);
        if (source == sources.end() || !source->second || entry.first > source->second->size() ||
            entry.count > source->second->size() - entry.first)
        {
            throw std::runtime_error("Static batch references an unavailable mesh slice");
        }
        const M4 identity = IdentityMatrix();
        if (std::memcmp(entry.model.v, identity.v, sizeof(identity.v)) == 0)
        {
            // Chunk vertices already use world coordinates. Copy unchanged ranges in bulk.
            const auto& vertices = *source->second;
            merged.insert(merged.end(),
                          vertices.begin() + entry.first,
                          vertices.begin() + entry.first + entry.count);
            continue;
        }
        M4 inverse = InverseAffine(entry.model);
        for (size_t i = entry.first; i < entry.first + entry.count; ++i)
        {
            Vertex vertex = (*source->second)[i];
            vertex.p = TransformPoint(entry.model, vertex.p);
            V3 n = vertex.n;
            vertex.n = Unit({inverse.v[0] * n.x + inverse.v[1] * n.y + inverse.v[2] * n.z,
                             inverse.v[4] * n.x + inverse.v[5] * n.y + inverse.v[6] * n.z,
                             inverse.v[8] * n.x + inverse.v[9] * n.y + inverse.v[10] * n.z});
            merged.push_back(vertex);
        }
    }
    glBindBuffer(GL_ARRAY_BUFFER, staticBatch.vbo);
    staticUploadBytes = merged.size() * sizeof(Vertex);
    glBufferData(GL_ARRAY_BUFFER, staticUploadBytes, merged.data(), GL_STATIC_DRAW);
    staticBatch.count = GLsizei(merged.size());
    batchEntries = std::move(entries);
    staticBatchDirty = false;
    ++batchRebuilds;
    profileLog << "batch_rebuild frame=" << profileFrame + 1 << " actors=" << batchEntries.size()
               << " vertices=" << staticBatch.count << " upload_bytes=" << staticUploadBytes
               << " chunks=" << chunks.size() << std::endl;
}

void Renderer::LogPerformance(const std::string& message)
{
    std::ostringstream details;
    details << message << " | pass=" << shadowCalls << '/' << worldCalls << '/'
            << drawCalls - shadowCalls - worldCalls - uiCalls << " ui=" << uiCalls
            << " | instances=" << frameInstances.size()
            << " | instance_bytes=" << instanceUploadBytes
            << " | static_bytes=" << staticUploadBytes << " | rebuilds=" << batchRebuilds
            << " | prepare_ms=" << prepareMs;
    std::cout << details.str() << std::endl;
    profileLog << details.str() << std::endl;
    frameLog.flush();
}

bool Renderer::BatchTest()
{
    bool previousBloom = bloom;
    try
    {
        auto require = [](bool condition, const char* message)
        {
            if (!condition)
            {
                throw std::runtime_error(message);
            }
        };
        Draw();
        auto rebuilds = batchRebuilds;
        GLuint spriteBuffer = actors.vbo, ringBuffer = ringPrimitive.vbo;
        Geometry sprite(actors.count), ring(ringPrimitive.count);
        auto read = [](GLuint buffer, Geometry& geometry)
        {
            glBindBuffer(GL_ARRAY_BUFFER, buffer);
            glGetBufferSubData(
                GL_ARRAY_BUFFER, 0, geometry.size() * sizeof(Vertex), geometry.data());
        };
        read(spriteBuffer, sprite);
        read(ringBuffer, ring);
        auto spriteHash = Checksum(sprite), ringHash = Checksum(ring);
        for (int i = 0; i < 3; ++i)
        {
            Draw();
            require(staticUploadBytes == 0 && rebuilds == batchRebuilds,
                    "Warm frame rebuilt static geometry");
            require(instanceUploadBytes == frameInstances.size() * sizeof(RenderInstance),
                    "Unexpected instance upload size");
            require(shadowCalls <= 3 && worldCalls <= 3, "Geometry batch draw budget exceeded");
        }
        bloom = true;
        Draw();
        auto withBloom = drawCalls;
        bloom = false;
        Draw();
        require(withBloom == drawCalls + 7, "Post pass draw count mismatch");
        read(spriteBuffer, sprite);
        read(ringBuffer, ring);
        require(spriteHash == Checksum(sprite) && ringHash == Checksum(ring),
                "Immutable primitive vertices changed");
        require(spriteBuffer == actors.vbo && ringBuffer == ringPrimitive.vbo,
                "Primitive buffer recreated");
        auto path =
            std::filesystem::temp_directory_path() /
            ("last-lantern-cache-test-" + std::to_string(GetCurrentProcessId()) + "-" +
             std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".mesh");
        std::ostringstream events;
        auto cold = Primitive(path, true, events);
        auto warm = Primitive(path, true, events);
        require(Checksum(cold) == Checksum(warm) &&
                    events.str().find("cache_hit") != std::string::npos,
                "Disk cache reload mismatch");
        {
            std::ofstream corrupt(path, std::ios::binary | std::ios::trunc);
            corrupt << "invalid";
        }
        auto recovered = Primitive(path, true, events);
        std::error_code error;
        std::filesystem::remove(path, error);
        require(Checksum(cold) == Checksum(recovered), "Corrupt cache regeneration failed");
        require(glGetError() == GL_NO_ERROR, "Batch OpenGL error");
        bloom = previousBloom;
        std::cout << "BATCH TEST PASS: draw budget, warm static reuse, immutable primitives, "
                     "instance uploads, disk reload and corruption recovery\n";
        return true;
    }
    catch (const std::exception& error)
    {
        bloom = previousBloom;
        std::cerr << "BATCH TEST FAIL: " << error.what() << '\n';
        return false;
    }
}
