#pragma once
#include "Dependencies/glew.h"
#include "RenderTypes.h"
#include <map>
#include <string>

class SpriteUI
{
public:

    explicit SpriteUI(GLuint program);
    ~SpriteUI();
    void Begin();
    unsigned End();

    struct ImageRect
    {
        float x, y, w, h;
    };

    // Source coordinates are normalized. Images use the same 1600x900 UI canvas.
    void Image(GLuint image,
               ImageRect destination,
               ImageRect source = {0, 0, 1, 1},
               proto::V3 color = {1, 1, 1},
               float alpha = 1);
    void MenuArt(int id, ImageRect destination, float alpha = 1);
    void Widget(int id, float x, float y, float w, float h);
    void ItemIcon(int id, float x, float y, float size);
    void Panel(float x, float y, float w, float h);
    void Fill(float x, float y, float w, float h, proto::V3 color, float alpha = 1);
    void Icon(int kind, float x, float y, float size, proto::V3 color = {1, 1, 1});
    float Text(float x,
               float y,
               int width,
               int height,
               const std::wstring& text,
               int size = 20,
               proto::V3 color = {.9f, .88f, .79f},
               bool nameplate = false);
    float Nameplate(float centerX,
                    float bottomY,
                    const std::wstring& text,
                    proto::V3 color = {1.f, .95f, .82f});

private:

    struct Rect
    {
        int x, y, w, h;
    };

    struct Vertex
    {
        float x, y, u, v, r, g, b, a;
    };

    GLuint program = 0, texture = 0, vao = 0, vbo = 0;
    GLuint menuTexture = 0;
    int menuWidth = 1, menuHeight = 1;
    int penX = 0, penY = 256, lineHeight = 0;
    unsigned calls = 0;

    struct TextCell
    {
        Rect image;
        int offsetX, offsetY;
    };

    std::map<std::wstring, TextCell> textCache;
    std::vector<Vertex> vertices;
    void ResetAtlas();
    void Quad(Rect uv, float x, float y, float w, float h, proto::V3 color, float alpha = 1);
    void Flush(GLuint image = 0);
};
