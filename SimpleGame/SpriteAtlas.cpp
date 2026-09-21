#include "stdafx.h"
#include "SpriteAtlas.h"
#include <cmath>
#include <algorithm>

namespace proto
{
    namespace
    {
        struct Ink
        {
            unsigned char r, g, b, a = 255;
        };

        const Ink Outline{31, 30, 28}, Boot{51, 43, 34}, Leather{100, 67, 40}, Coat{68, 88, 83},
            LightCoat{110, 131, 113}, Cloak{163, 113, 55}, CloakLight{199, 153, 82},
            Skin{210, 174, 129}, SkinLight{239, 203, 153}, Hair{189, 183, 156},
            Steel{174, 192, 184};

        struct Cell
        {
            Ink pix[SpriteWidth * SpriteHeight]{};

            Cell()
            {
                for (auto& p : pix)
                {
                    p = {0, 0, 0, 0};
                }
            }

            void set(int x, int y, Ink c)
            {
                if (x >= 0 && x < 32 && y >= 0 && y < 48)
                {
                    pix[y * 32 + x] = c;
                }
            }

            void rect(int x, int y, int w, int h, Ink c)
            {
                for (int j = y; j < y + h; ++j)
                {
                    for (int i = x; i < x + w; ++i)
                    {
                        set(i, j, c);
                    }
                }
            }

            void ellipse(int x, int y, int rx, int ry, Ink c)
            {
                for (int j = -ry; j <= ry; ++j)
                {
                    for (int i = -rx; i <= rx; ++i)
                    {
                        if (float(i * i) / (rx * rx) + float(j * j) / (ry * ry) <= 1.08f)
                        {
                            set(x + i, y + j, c);
                        }
                    }
                }
            }

            void line(int x, int y, int X, int Y, int w, Ink c)
            {
                int n = std::max(std::abs(X - x), std::abs(Y - y));

                for (int i = 0; i <= n; ++i)
                {
                    rect(x + (X - x) * i / std::max(1, n) - w / 2,
                         y + (Y - y) * i / std::max(1, n) - w / 2,
                         w,
                         w,
                         c);
                }
            }
        };
    } // namespace

    std::vector<unsigned char> BuildSpriteAtlas()
    {
        constexpr int W = SpriteWidth * SpriteColumns, H = SpriteHeight * SpriteRows;
        std::vector<unsigned char> rgba(W * H * 4, 0);

        for (int frame = 0; frame < 16; ++frame)
        {
            for (int dir = 0; dir < 8; ++dir)
            {
                Cell c;
                bool back = dir >= 3 && dir <= 5, side = dir == 2 || dir == 6;
                int sign = (dir >= 1 && dir <= 3) ? 1 : ((dir >= 5) ? -1 : 0);
                int gait = frame >= 2 && frame < 6 ? (frame == 2 ? 2 : frame == 4 ? -2 : 0) : 0;
                int bob = (frame == 1 || frame == 3 || frame == 5) ? -1 : 0;
                int bodyX = 16 + (frame == 10 ? -2 : frame == 11 ? 1 : 0), headX = bodyX + sign;
                int shoulder = side ? 4 : 6;
                c.line(bodyX - 3, 32 + bob, bodyX - 3 - gait, 41, 5, Outline);
                c.line(bodyX + 3, 32 + bob, bodyX + 3 + gait, 41, 5, Outline);
                c.line(bodyX - 3, 33 + bob, bodyX - 3 - gait, 40, 3, Leather);
                c.line(bodyX + 3, 33 + bob, bodyX + 3 + gait, 40, 3, Leather);
                c.rect(bodyX - 6 - gait, 40, 6, 3, Boot);
                c.rect(bodyX + gait, 40, 6, 3, Boot);
                c.ellipse(bodyX, 27 + bob, shoulder + 2, 10, Outline);
                c.ellipse(bodyX, 27 + bob, shoulder + 1, 9, Coat);
                c.rect(bodyX - shoulder, 23 + bob, shoulder * 2, 9, back ? Cloak : Coat);
                c.line(bodyX - shoulder + 1,
                       22 + bob,
                       bodyX - shoulder + 2,
                       32 + bob,
                       2,
                       back ? CloakLight : LightCoat);
                c.rect(bodyX - shoulder, 31 + bob, shoulder * 2 + 1, 2, Leather);

                if (!back)
                {
                    c.rect(bodyX, 31 + bob, 2, 2, CloakLight);
                }

                int handSign = sign < 0 ? -1 : 1;
                int armEnd = bodyX + (shoulder + 1) * handSign, armY = 30 + bob;

                if (frame >= 6 && frame < 10)
                {
                    armEnd += (frame == 7 ? 3 : 1) * handSign;
                    armY -= frame == 7 ? 8 : 3;
                }

                c.line(bodyX + shoulder * handSign, 22 + bob, armEnd, armY, 5, Outline);
                c.line(bodyX + shoulder * handSign, 22 + bob, armEnd, armY, 3, Coat);
                c.rect(armEnd - 1, armY - 1, 3, 3, Skin);
                c.line(bodyX - shoulder * handSign,
                       22 + bob,
                       bodyX - (shoulder + 1) * handSign,
                       29 + bob - gait,
                       4,
                       Outline);
                c.line(bodyX - shoulder * handSign,
                       22 + bob,
                       bodyX - (shoulder + 1) * handSign,
                       29 + bob - gait,
                       2,
                       LightCoat);
                c.rect(bodyX - (shoulder + 1) * handSign - 1, 29 + bob - gait, 3, 3, Skin);

                if (frame >= 6 && frame < 10)
                {
                    const int swingX[] = {-2, 2, 5, 0}, swingY[] = {-14, -12, -5, -10};
                    int tipX = armEnd + swingX[frame - 6] * handSign,
                        tipY = armY + swingY[frame - 6];
                    c.line(armEnd, armY, tipX, tipY, 3, Outline);
                    c.line(armEnd, armY - 3, tipX, tipY + 1, 1, Steel);
                    c.rect(armEnd - 3, armY - 3, 6, 1, CloakLight);
                }
                else
                {
                    c.line(bodyX + shoulder, 32 + bob, bodyX + shoulder + 3, 40, 2, Leather);
                }

                // Broad collar and a head drawn at eye level: never a top-down head disc.
                c.ellipse(bodyX, 21 + bob, shoulder + 1, 3, Cloak);
                c.rect(bodyX - 4, 21 + bob, 8, 1, CloakLight);
                c.ellipse(headX, 14 + bob, side ? 5 : 6, 7, Outline);
                c.ellipse(headX, 14 + bob, side ? 4 : 5, 6, back ? Hair : Skin);
                c.ellipse(headX - 1, 10 + bob, side ? 4 : 5, 3, Hair);

                if (back)
                {
                    c.rect(headX - 4, 12 + bob, 8, 5, Hair);
                    c.line(headX - 2, 11 + bob, headX - 1, 17 + bob, 1, {145, 144, 127});
                    c.rect(headX - 3, 18 + bob, 6, 2, Leather);
                }
                else
                {
                    int eye = headX + sign * 2;

                    if (!side)
                    {
                        c.set(eye - 2, 14 + bob, Outline);
                    }

                    c.set(eye + 2, 14 + bob, Outline);
                    c.rect(headX + sign * 4, 15 + bob, 2, 2, SkinLight);
                    c.rect(headX - 1 + sign, 18 + bob, 3, 1, Leather);
                    c.rect(headX - 4, 11 + bob, 2, 5, Hair);
                }

                // Collapse is authored in every direction; it is a visual preview, not game death.
                for (int y = 0; y < 48; ++y)
                {
                    for (int x = 0; x < 32; ++x)
                    {
                        int xx = x, yy = y;

                        if (frame >= 12)
                        {
                            float p = float(frame - 11) / 4;
                            xx = std::clamp(
                                int(16 + (x - 16) * (1 - p * .12f) + (y - 28) * p * .32f), 0, 31);
                            yy = int(42 - (42 - y) * (1 - p * .73f));
                        }

                        auto ink = c.pix[y * 32 + x];

                        if (!ink.a)
                        {
                            continue;
                        }

                        int offset = ((frame * 48 + yy) * W + dir * 32 + xx) * 4;
                        rgba[offset] = ink.r;
                        rgba[offset + 1] = ink.g;
                        rgba[offset + 2] = ink.b;
                        rgba[offset + 3] = ink.a;
                    }
                }
            }
        }

        // Enemies are vertical paper figures, authored at eye level in all eight directions.
        for (int frame = 16; frame < SpriteRows; ++frame)
        {
            for (int dir = 0; dir < 8; ++dir)
            {
                Cell c;
                bool back = dir >= 3 && dir <= 5;
                int sign = dir >= 1 && dir <= 3 ? 1 : (dir >= 5 ? -1 : 0);
                int bob = frame % 2;
                if (frame < 28)
                {
                    bool boss = frame >= 24;
                    Ink cloak = boss ? Ink{101, 56, 66} : Ink{78, 107, 105};
                    Ink light = boss ? Ink{174, 105, 88} : Ink{126, 165, 146};
                    int w = dir == 2 || dir == 6 ? 6 : 9;
                    c.ellipse(16, 27 + bob, w + 1, 14, Outline);
                    c.ellipse(16, 27 + bob, w, 13, cloak);
                    c.rect(16 - w, 32, w * 2 + 1, 9, cloak);
                    c.line(16 - w + 2, 27, 14, 38, 2, light);
                    for (int x = 9; x < 25; x += 5)
                    {
                        c.rect(x, 39 + (x + frame) % 3, 3, 3, cloak);
                    }
                    c.ellipse(16 + sign, 16 + bob, 7, 9, Outline);
                    c.ellipse(16 + sign, 15 + bob, 6, 8, cloak);
                    if (!back)
                    {
                        c.ellipse(16 + sign * 2, 17 + bob, 4, 5, Outline);
                        c.rect(13 + sign * 2, 16 + bob, 2, 2, {251, 191, 93});
                        c.rect(18 + sign * 2, 16 + bob, 2, 2, {251, 191, 93});
                    }
                    if (boss)
                    {
                        c.line(10, 11, 6, 3, 3, Steel);
                        c.line(21, 11, 25, 3, 3, Steel);
                        c.rect(9, 10, 15, 3, CloakLight);
                        c.line(27, 19, 27, 42, 2, Leather);
                        c.ellipse(27, 20, 3, 5, {239, 129, 69});
                    }
                    else
                    {
                        c.line(16 - w, 24, 5 + frame % 3, 34, 3, light);
                        c.line(16 + w, 24, 27 - frame % 3, 34, 3, light);
                    }
                }
                else if (frame == 28)
                {
                    c.rect(12, 19, 8, 5, CloakLight);
                    c.ellipse(16, 31, 8, 10, Outline);
                    c.ellipse(16, 31, 6, 8, {194, 67, 63});
                    c.rect(14, 25, 2, 6, {255, 158, 125});
                }
                else if (frame == 29)
                {
                    c.line(9, 39, 24, 17, 6, Outline);
                    c.line(10, 37, 23, 18, 3, Steel);
                    c.line(7, 29, 17, 37, 3, CloakLight);
                    c.rect(7, 37, 4, 5, Leather);
                }
                else
                {
                    Ink color = frame == 30 ? Ink{98, 214, 221} : Ink{255, 218, 127};
                    c.line(16, 18, 8, 30, 3, color);
                    c.line(8, 30, 16, 41, 3, color);
                    c.line(16, 41, 24, 30, 3, color);
                    c.line(24, 30, 16, 18, 3, color);
                    c.ellipse(16, 30, 5, 9, color);
                    c.line(16, 22, 14, 31, 2, {239, 255, 225});
                }
                for (int y = 0; y < SpriteHeight; ++y)
                {
                    for (int x = 0; x < SpriteWidth; ++x)
                    {
                        const auto ink = c.pix[y * SpriteWidth + x];
                        int offset = ((frame * SpriteHeight + y) * W + dir * SpriteWidth + x) * 4;
                        rgba[offset] = ink.r;
                        rgba[offset + 1] = ink.g;
                        rgba[offset + 2] = ink.b;
                        rgba[offset + 3] = ink.a;
                    }
                }
            }
        }
        return rgba;
    }
} // namespace proto
