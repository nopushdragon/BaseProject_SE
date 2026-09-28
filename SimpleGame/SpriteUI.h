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
    void Panel(float x, float y, float w, float h);
    void Fill(float x, float y, float w, float h, proto::V3 color, float alpha = 1);
    void Icon(int kind, float x, float y, float size, proto::V3 color = {1, 1, 1});
    void Text(float x,
              float y,
              int width,
              int height,
              const std::wstring& text,
              int size = 20,
              proto::V3 color = {.9f, .88f, .79f});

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
    int penX = 0, penY = 128, lineHeight = 0;
    unsigned calls = 0;
    std::map<std::wstring, Rect> textCache;
    std::vector<Vertex> vertices;
    void ResetAtlas();
    void Quad(Rect uv, float x, float y, float w, float h, proto::V3 color, float alpha = 1);
    void Flush();
};
