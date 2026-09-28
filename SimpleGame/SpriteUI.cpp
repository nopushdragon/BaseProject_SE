#include "stdafx.h"
#include "SpriteUI.h"
#include <Windows.h>
#include <stdexcept>
#include <cstring>

SpriteUI::SpriteUI(GLuint shader) : program(shader)
{
    glGenTextures(1, &texture);
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    for (int i = 0; i < 3; ++i)
    {
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i,
                              i == 2 ? 4 : 2,
                              GL_FLOAT,
                              GL_FALSE,
                              sizeof(Vertex),
                              reinterpret_cast<void*>(size_t(i == 0   ? 0
                                                             : i == 1 ? 8
                                                                      : 16)));
    }
    ResetAtlas();
}

SpriteUI::~SpriteUI()
{
    glDeleteTextures(1, &texture);
    glDeleteBuffers(1, &vbo);
    glDeleteVertexArrays(1, &vao);
    glDeleteProgram(program);
}

void SpriteUI::ResetAtlas()
{
    textCache.clear();
    penX = 0;
    penY = 128;
    lineHeight = 0;
    std::vector<unsigned char> data(2048 * 2048 * 4, 0);
    auto pixel = [&](int x, int y, int r, int g, int b, int a)
    {
        size_t p = (y * 2048 + x) * 4;
        data[p] = static_cast<unsigned char>(r);
        data[p + 1] = static_cast<unsigned char>(g);
        data[p + 2] = static_cast<unsigned char>(b);
        data[p + 3] = static_cast<unsigned char>(a);
    };
    for (int y = 0; y < 64; ++y)
    {
        for (int x = 0; x < 64; ++x)
        {
            bool border = x < 3 || y < 3 || x > 60 || y > 60;
            bool cut = (x < 5 || x > 58) && (y < 5 || y > 58);
            pixel(x, y, border ? 115 : 19, border ? 100 : 28, border ? 69 : 28, cut ? 0 : 235);
        }
    }
    pixel(65, 0, 255, 255, 255, 255);
    for (int kind = 0; kind < 4; ++kind)
    {
        for (int y = 0; y < 32; ++y)
        {
            for (int x = 0; x < 32; ++x)
            {
                bool on = false;
                if (kind == 0)
                {
                    on = ((x - 10) * (x - 10) + (y - 10) * (y - 10) < 49 ||
                          (x - 22) * (x - 22) + (y - 10) * (y - 10) < 49 ||
                          (y >= 11 && y < 28 && std::abs(x - 16) < (28 - y)));
                }
                if (kind == 1)
                {
                    on = std::abs(x - 16) + std::abs(y - 16) < 12;
                }
                if (kind == 2)
                {
                    on = (x > 4 && x < 28 && y > 5 && y < 23) ||
                         (y >= 23 && y < 29 && x > 8 && x < 13);
                }
                if (kind == 3)
                {
                    on = (std::abs(x - 16) < 3 && y > 4 && y < 20) ||
                         (x > 13 && x < 19 && y > 24 && y < 29);
                }
                if (on)
                {
                    pixel(96 + kind * 32 + x, y, 255, 255, 255, 255);
                }
            }
        }
    }
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 2048, 2048, 0, GL_RGBA, GL_UNSIGNED_BYTE, data.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

void SpriteUI::Begin()
{
    vertices.clear();
    calls = 0;
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

void SpriteUI::Quad(Rect uv, float x, float y, float w, float h, proto::V3 c, float a)
{
    auto vertex = [&](float X, float Y, float u, float v)
    {
        return Vertex{X / 800 - 1, 1 - Y / 450, u / 2048, v / 2048, c.x, c.y, c.z, a};
    };
    Vertex A = vertex(x, y, float(uv.x) + .5f, float(uv.y) + .5f),
           B = vertex(x + w, y, float(uv.x + uv.w) - .5f, float(uv.y) + .5f),
           C = vertex(x + w, y + h, float(uv.x + uv.w) - .5f, float(uv.y + uv.h) - .5f),
           D = vertex(x, y + h, float(uv.x) + .5f, float(uv.y + uv.h) - .5f);
    vertices.insert(vertices.end(), {A, B, C, A, C, D});
}

void SpriteUI::Fill(float x, float y, float w, float h, proto::V3 c, float alpha)
{
    Quad({65, 0, 1, 1}, x, y, w, h, c, alpha);
}

void SpriteUI::Icon(int kind, float x, float y, float size, proto::V3 c)
{
    Quad({96 + kind * 32, 0, 32, 32}, x, y, size, size, c);
}

void SpriteUI::Panel(float x, float y, float w, float h)
{
    const float widths[] = {8, w - 16, 8}, heights[] = {8, h - 16, 8};
    const int source[] = {0, 8, 56}, extent[] = {8, 48, 8};
    float py = y;
    for (int row = 0; row < 3; ++row)
    {
        float px = x;
        for (int col = 0; col < 3; ++col)
        {
            Quad({source[col], source[row], extent[col], extent[row]},
                 px,
                 py,
                 widths[col],
                 heights[row],
                 {1, 1, 1});
            px += widths[col];
        }
        py += heights[row];
    }
}

void SpriteUI::Text(
    float x, float y, int width, int height, const std::wstring& text, int size, proto::V3 color)
{
    if (text.empty())
    {
        return;
    }
    width = std::clamp(width, 1, 1800);
    height = std::clamp(height, 1, 700);
    std::wstring key = std::to_wstring(width) + L"/" + std::to_wstring(height) + L"/" +
                       std::to_wstring(size) + L"/" + text;
    auto found = textCache.find(key);
    if (found == textCache.end())
    {
        if (penX + width + 2 > 2048)
        {
            penX = 0;
            penY += lineHeight + 2;
            lineHeight = 0;
        }
        if (penY + height + 2 > 2048)
        {
            Flush();
            ResetAtlas();
        }
        HDC dc = CreateCompatibleDC(nullptr);
        BITMAPINFO info = {};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = width;
        info.bmiHeader.biHeight = -height;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        void* bits = nullptr;
        HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (!dc || !bitmap || !bits)
        {
            throw std::runtime_error("UI text rasterization failed");
        }
        HGDIOBJ old = SelectObject(dc, bitmap);
        HFONT font = CreateFontW(-size,
                                 0,
                                 0,
                                 0,
                                 FW_NORMAL,
                                 FALSE,
                                 FALSE,
                                 FALSE,
                                 DEFAULT_CHARSET,
                                 OUT_DEFAULT_PRECIS,
                                 CLIP_DEFAULT_PRECIS,
                                 ANTIALIASED_QUALITY,
                                 DEFAULT_PITCH,
                                 L"Malgun Gothic");
        HGDIOBJ oldFont = SelectObject(dc, font);
        std::memset(bits, 0, size_t(width) * height * 4);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(255, 255, 255));
        RECT rect{0, 0, width, height};
        DrawTextW(dc,
                  text.c_str(),
                  int(text.size()),
                  &rect,
                  DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX);
        std::vector<unsigned char> rgba(size_t(width) * height * 4);
        const auto* pixels = static_cast<unsigned char*>(bits);
        for (size_t i = 0; i < rgba.size(); i += 4)
        {
            rgba[i] = rgba[i + 1] = rgba[i + 2] = 255;
            rgba[i + 3] = pixels[i];
        }
        SelectObject(dc, oldFont);
        SelectObject(dc, old);
        DeleteObject(font);
        DeleteObject(bitmap);
        DeleteDC(dc);
        Rect cell{penX, penY, width, height};
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexSubImage2D(
            GL_TEXTURE_2D, 0, penX, penY, width, height, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
        found = textCache.emplace(std::move(key), cell).first;
        penX += width + 2;
        lineHeight = std::max(lineHeight, height);
    }
    Quad(found->second, x, y, float(width), float(height), color);
}

void SpriteUI::Flush()
{
    if (vertices.empty())
    {
        return;
    }
    glUseProgram(program);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);
    glUniform1i(glGetUniformLocation(program, "u_Atlas"), 0);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(
        GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, GLsizei(vertices.size()));
    ++calls;
    vertices.clear();
}

unsigned SpriteUI::End()
{
    Flush();
    glDisable(GL_BLEND);
    return calls;
}
