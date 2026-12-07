#include "stdafx.h"
#include "SpriteUI.h"
#include "EnvironmentArt.h"
#include "ItemSystem.h"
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
    auto menu = proto::ReadAssetPng(L"journal-ui.png");
    menuWidth = menu.width;
    menuHeight = menu.height;
    glGenTextures(1, &menuTexture);
    glBindTexture(GL_TEXTURE_2D, menuTexture);
    glTexImage2D(GL_TEXTURE_2D,
                 0,
                 GL_RGBA8,
                 menuWidth,
                 menuHeight,
                 0,
                 GL_RGBA,
                 GL_UNSIGNED_BYTE,
                 menu.rgba.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

SpriteUI::~SpriteUI()
{
    glDeleteTextures(1, &menuTexture);
    glDeleteTextures(1, &texture);
    glDeleteBuffers(1, &vbo);
    glDeleteVertexArrays(1, &vao);
    glDeleteProgram(program);
}

void SpriteUI::ResetAtlas()
{
    textCache.clear();
    penX = 0;
    penY = 512;
    lineHeight = 0;
    std::vector<unsigned char> data(2048 * 2048 * 4, 0);
    static const auto skin = proto::ReadAssetPng(L"rpg-ui.png");
    static const auto items = proto::ReadAssetPng(L"lowpoly-equipment-icons.png");
    auto copyCell = [&](const proto::RasterImage& source, int cell, int dx, int dy, int size)
    {
        int left = cell % 4 * source.width / 4, right = (cell % 4 + 1) * source.width / 4;
        int top = cell / 4 * source.height / 4, bottom = (cell / 4 + 1) * source.height / 4;
        // Authored source rectangles: the generated atlas has uneven gutters, not exact cell edges.
        if (&source == &skin)
        {
            static const Rect rects[] = {{54, 64, 274, 260},
                                         {388, 96, 206, 195},
                                         {661, 96, 205, 195},
                                         {928, 130, 280, 131},
                                         {89, 405, 201, 177},
                                         {410, 361, 143, 246},
                                         {662, 398, 219, 190},
                                         {1019, 367, 94, 237},
                                         {61, 656, 238, 237},
                                         {394, 688, 177, 164},
                                         {704, 681, 129, 192},
                                         {944, 727, 258, 109},
                                         {60, 952, 249, 228},
                                         {364, 951, 246, 229},
                                         {704, 951, 159, 238},
                                         {951, 939, 247, 253}};
            const auto& r = rects[cell];
            left = r.x;
            top = r.y;
            right = r.x + r.w;
            bottom = r.y + r.h;
            if (right > source.width || bottom > source.height)
            {
                throw std::runtime_error("UI atlas manifest mismatch");
            }
        }
        int x0 = right, y0 = bottom, x1 = left, y1 = top;
        for (int y = top; y < bottom; ++y)
        {
            for (int x = left; x < right; ++x)
            {
                if (source.rgba[(y * source.width + x) * 4 + 3] > 128)
                {
                    x0 = std::min(x0, x);
                    y0 = std::min(y0, y);
                    x1 = std::max(x1, x);
                    y1 = std::max(y1, y);
                }
            }
        }
        if (x1 < x0 || y1 < y0)
        {
            throw std::runtime_error("Empty UI sprite cell");
        }
        for (int y = 0; y < size; ++y)
        {
            for (int x = 0; x < size; ++x)
            {
                int sx = x0 + x * (x1 - x0 + 1) / size, sy = y0 + y * (y1 - y0 + 1) / size;
                std::memcpy(&data[((dy + y) * 2048 + dx + x) * 4],
                            &source.rgba[(sy * source.width + sx) * 4],
                            4);
            }
        }
    };
    copyCell(skin, 0, 0, 0, 64);
    // Solid fill sampled from the PNG's opaque centre; no runtime-drawn UI artwork.
    size_t sample = ((skin.height / 8) * skin.width + skin.width / 8) * 4;
    for (int k = 0; k < 3; ++k)
    {
        data[65 * 4 + k] = 255;
    }
    data[65 * 4 + 3] = skin.rgba[sample + 3];
    for (int kind = 0; kind < 4; ++kind)
    {
        copyCell(skin, 4 + kind, 96 + kind * 32, 0, 32);
    }
    for (int id = 0; id < 16; ++id)
    {
        copyCell(skin, id, id * 64, 64, 64);
    }
    if (items.width != 1024 || items.height > 384 ||
        items.height < int((proto::ItemDatabase::Get().All().size() + 15) / 16) * 64)
    {
        throw std::runtime_error("Model icon atlas layout mismatch");
    }
    for (int y = 0; y < items.height; ++y)
    {
        std::memcpy(
            &data[((128 + y) * 2048) * 4], &items.rgba[y * items.width * 4], items.width * 4);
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

void SpriteUI::Widget(int id, float x, float y, float w, float h)
{
    Quad({id * 64, 64, 64, 64}, x, y, w, h, {1, 1, 1});
}

void SpriteUI::ItemIcon(int id, float x, float y, float size)
{
    if (const auto* item = proto::ItemDatabase::Get().Find(id))
    {
        Quad({(item->id - 1) % 16 * 64, 128 + (item->id - 1) / 16 * 64, 64, 64},
             x,
             y,
             size,
             size,
             {1, 1, 1});
    }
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

float SpriteUI::Nameplate(float centerX, float bottomY, const std::wstring& text, proto::V3 color)
{
    return Text(centerX - 160, bottomY - 32, 320, 32, text, 18, color, true);
}

float SpriteUI::Text(float x,
                     float y,
                     int width,
                     int height,
                     const std::wstring& text,
                     int size,
                     proto::V3 color,
                     bool nameplate)
{
    if (text.empty())
    {
        return 0;
    }
    width = std::clamp(width, 1, 1800);
    height = std::clamp(height, 1, 700);
    std::wstring key = std::to_wstring(width) + L"/" + std::to_wstring(height) + L"/" +
                       std::to_wstring(size) + (nameplate ? L"/name/" : L"/body/") + text;
    auto found = textCache.find(key);
    if (found == textCache.end())
    {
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
                                 nameplate ? FW_SEMIBOLD : FW_NORMAL,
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
                  (nameplate ? DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS
                             : DT_LEFT | DT_TOP | DT_WORDBREAK) |
                      DT_NOPREFIX);
        // Pack actual ink, not the entire layout rectangle. Dialogue/name changes must not
        // evict the 16MiB atlas and rerasterize every HUD string during combat.
        const auto* pixels = static_cast<unsigned char*>(bits);
        int left = width, top = height, right = -1, bottom = -1;
        for (int y = 0; y < height; ++y)
        {
            for (int x = 0; x < width; ++x)
            {
                if (pixels[(y * width + x) * 4])
                {
                    left = std::min(left, x);
                    top = std::min(top, y);
                    right = std::max(right, x);
                    bottom = std::max(bottom, y);
                }
            }
        }
        if (right < left)
        {
            left = top = right = bottom = 0;
        }
        if (nameplate)
        {
            left = std::max(0, left - 2);
            top = std::max(0, top - 2);
            right = std::min(width - 1, right + 2);
            bottom = std::min(height - 1, bottom + 2);
        }
        int inkWidth = right - left + 1, inkHeight = bottom - top + 1;
        std::vector<unsigned char> rgba(size_t(inkWidth) * inkHeight * 4, 255);
        for (int y = 0; y < inkHeight; ++y)
        {
            for (int x = 0; x < inkWidth; ++x)
            {
                unsigned ink = pixels[((y + top) * width + x + left) * 4];
                unsigned coverage = ink;
                if (nameplate)
                {
                    for (int dy = -2; dy <= 2; ++dy)
                    {
                        for (int dx = -2; dx <= 2; ++dx)
                        {
                            int px = x + left + dx, py = y + top + dy;
                            if (dx * dx + dy * dy <= 5 && px >= 0 && py >= 0 && px < width &&
                                py < height)
                            {
                                coverage =
                                    std::max(coverage, unsigned(pixels[(py * width + px) * 4]));
                            }
                        }
                    }
                    unsigned color = coverage ? (ink * 255 + (coverage - ink) * 12) / coverage : 0;
                    for (int channel = 0; channel < 3; ++channel)
                    {
                        rgba[(y * inkWidth + x) * 4 + channel] = static_cast<unsigned char>(color);
                    }
                }
                rgba[(y * inkWidth + x) * 4 + 3] = static_cast<unsigned char>(coverage);
            }
        }
        SelectObject(dc, oldFont);
        SelectObject(dc, old);
        DeleteObject(font);
        DeleteObject(bitmap);
        DeleteDC(dc);
        if (penX + inkWidth + 2 > 2048)
        {
            penX = 0;
            penY += lineHeight + 2;
            lineHeight = 0;
        }
        if (penY + inkHeight + 2 > 2048)
        {
            Flush();
            ResetAtlas();
        }
        Rect cell{penX, penY, inkWidth, inkHeight};
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexSubImage2D(GL_TEXTURE_2D,
                        0,
                        penX,
                        penY,
                        inkWidth,
                        inkHeight,
                        GL_RGBA,
                        GL_UNSIGNED_BYTE,
                        rgba.data());
        found = textCache.emplace(std::move(key), TextCell{cell, left, top}).first;
        penX += inkWidth + 2;
        lineHeight = std::max(lineHeight, inkHeight);
    }
    const auto& cell = found->second;
    Quad(cell.image,
         x + cell.offsetX,
         y + cell.offsetY,
         float(cell.image.w),
         float(cell.image.h),
         color);
    return float(cell.image.w);
}

void SpriteUI::MenuArt(int id, ImageRect destination, float alpha)
{
    static const ImageRect cells[] = {{60, 62, 936, 894},
                                      {1090, 92, 158, 160},
                                      {1320, 92, 158, 160},
                                      {1090, 317, 158, 161},
                                      {1320, 317, 158, 161},
                                      {1090, 542, 158, 160},
                                      {1320, 542, 158, 160},
                                      {1090, 768, 158, 160},
                                      {1320, 768, 158, 160}};
    const auto& c = cells[std::clamp(id, 0, 8)];
    Image(menuTexture,
          destination,
          {c.x / menuWidth, c.y / menuHeight, c.w / menuWidth, c.h / menuHeight},
          {1, 1, 1},
          alpha);
}

void SpriteUI::Image(
    GLuint image, ImageRect destination, ImageRect source, proto::V3 color, float alpha)
{
    Flush();
    auto vertex = [&](float x, float y, float u, float v)
    {
        return Vertex{x / 800 - 1, 1 - y / 450, u, v, color.x, color.y, color.z, alpha};
    };
    const auto& d = destination;
    const auto& s = source;
    Vertex a = vertex(d.x, d.y, s.x, s.y);
    Vertex b = vertex(d.x + d.w, d.y, s.x + s.w, s.y);
    Vertex c = vertex(d.x + d.w, d.y + d.h, s.x + s.w, s.y + s.h);
    Vertex e = vertex(d.x, d.y + d.h, s.x, s.y + s.h);
    vertices.insert(vertices.end(), {a, b, c, a, c, e});
    Flush(image);
}

void SpriteUI::Flush(GLuint image)
{
    if (vertices.empty())
    {
        return;
    }
    glUseProgram(program);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, image ? image : texture);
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
