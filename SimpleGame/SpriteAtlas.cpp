#include "stdafx.h"
#include "SpriteAtlas.h"
#include <cmath>
#include <algorithm>

namespace proto
{
    constexpr int LegacySpriteWidth = 32, LegacySpriteHeight = 48;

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
            Ink pix[LegacySpriteWidth * LegacySpriteHeight]{};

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

    std::vector<unsigned char> BuildLegacySpriteAtlas()
    {
        constexpr int W = LegacySpriteWidth * SpriteColumns, H = LegacySpriteHeight * SpriteRows;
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
        for (int frame = 16; frame < 32; ++frame)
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
                for (int y = 0; y < LegacySpriteHeight; ++y)
                {
                    for (int x = 0; x < LegacySpriteWidth; ++x)
                    {
                        const auto ink = c.pix[y * LegacySpriteWidth + x];
                        int offset =
                            ((frame * LegacySpriteHeight + y) * W + dir * LegacySpriteWidth + x) *
                            4;
                        rgba[offset] = ink.r;
                        rgba[offset + 1] = ink.g;
                        rgba[offset + 2] = ink.b;
                        rgba[offset + 3] = ink.a;
                    }
                }
            }
        }

        // Regional residents: 18 authored costumes, six idle/walk frames, eight views.
        auto blit = [&](const Cell& c, int row, int dir)
        {
            for (int y = 0; y < 48; ++y)
            {
                for (int x = 0; x < 32; ++x)
                {
                    auto ink = c.pix[y * 32 + x];
                    int offset = (((row % SpriteRows) * 48 + y) * W + (row / SpriteRows) * 256 +
                                  dir * 32 + x) *
                                 4;
                    rgba[offset] = ink.r;
                    rgba[offset + 1] = ink.g;
                    rgba[offset + 2] = ink.b;
                    rgba[offset + 3] = ink.a;
                }
            }
        };
        const Ink palettes[] = {{106, 137, 123},
                                {175, 145, 77},
                                {135, 92, 64},
                                {73, 139, 157},
                                {145, 126, 166},
                                {154, 115, 81}};
        const int jobs[] = {0, 1, 2, 3, 4, 5, 6, 2, 7, 8, 9, 10, 0, 11, 12, 5, 3, 5};
        for (int style = 0; style < 40; ++style)
        {
            for (int frame = 0; frame < 6; ++frame)
            {
                for (int dir = 0; dir < 8; ++dir)
                {
                    Cell c;
                    bool back = dir >= 3 && dir <= 5, side = dir == 2 || dir == 6;
                    int sign = dir >= 1 && dir <= 3 ? 1 : dir >= 5 ? -1 : 0;
                    int job = style < 18 ? jobs[style] : (style - 18) % 13, bob = frame % 2,
                        stride = frame >= 2 ? (frame == 2   ? 2
                                               : frame == 4 ? -2
                                                            : 0)
                                            : 0;
                    int center = 16, head = 16 + sign, w = side ? 4 : 6;
                    Ink cloth = palettes[style < 18 ? style / 3 : (style - 18) % 6],
                        light{static_cast<unsigned char>(std::min(255, cloth.r + 35)),
                              static_cast<unsigned char>(std::min(255, cloth.g + 32)),
                              static_cast<unsigned char>(std::min(255, cloth.b + 24))};
                    int shortness = job == 4 ? 6 : 0;
                    c.line(13, 31 + shortness, 13 - stride, 42, 4, Outline);
                    c.line(19, 31 + shortness, 19 + stride, 42, 4, Outline);
                    c.line(13, 32 + shortness, 13 - stride, 40, 2, Leather);
                    c.line(19, 32 + shortness, 19 + stride, 40, 2, Leather);
                    c.ellipse(center, 28 + bob + shortness / 2, w + 1, 10 - shortness / 2, Outline);
                    c.rect(center - w, 21 + bob + shortness, w * 2, 15 - shortness, cloth);
                    c.line(center - w + 2, 22 + bob + shortness, center - w + 1, 34, 2, light);
                    c.line(center - w,
                           23 + shortness,
                           center - w - 2 - stride / 2,
                           32 + shortness,
                           3,
                           cloth);
                    c.line(center + w,
                           23 + shortness,
                           center + w + 2 + stride / 2,
                           32 + shortness,
                           3,
                           cloth);
                    c.ellipse(head, 15 + bob + shortness, 5, 6, Outline);
                    c.ellipse(head, 15 + bob + shortness, 4, 5, Skin);
                    Ink hair = style % 3 == 0   ? Ink{86, 64, 48}
                               : style % 3 == 1 ? Ink{153, 123, 85}
                                                : Ink{181, 178, 160};
                    c.rect(head - 4, 10 + bob + shortness, 8, 3, hair);
                    if (back)
                    {
                        c.ellipse(head, 15 + bob + shortness, 4, 5, hair);
                    }
                    else
                    {
                        if (!side)
                        {
                            c.set(head - 2, 15 + bob + shortness, Outline);
                        }
                        c.set(head + 2, 15 + bob + shortness, Outline);
                    }
                    if (job == 0 || job == 12) // Scribe / pilgrim: hood and book.
                    {
                        c.line(head - 5, 18 + bob, head - 5, 11 + bob, 2, cloth);
                        c.line(head - 5, 10 + bob, head + 5, 10 + bob, 3, cloth);
                        if (!back)
                        {
                            c.rect(20, 25, 7, 9, Outline);
                            c.rect(21, 26, 5, 7, {213, 195, 150});
                            c.line(23, 27, 23, 32, 1, Leather);
                        }
                    }
                    if (job == 1 || job == 9 || job == 10) // Shawls, satchel and herb bundle.
                    {
                        c.line(9, 21 + bob, 22, 28 + bob, 4, light);
                        c.rect(20, 30, 5, 7, Leather);
                        if (job == 10)
                        {
                            c.line(25, 34, 27, 23, 1, {88, 141, 72});
                            c.ellipse(27, 24, 3, 4, {119, 153, 80});
                        }
                    }
                    if (job == 2) // Cook with tall cap, apron and ladle.
                    {
                        c.rect(11, 7 + bob, 10, 5, {229, 219, 180});
                        c.ellipse(16, 7 + bob, 6, 3, {229, 219, 180});
                        if (!back)
                        {
                            c.rect(12, 23 + bob, 8, 12, {224, 208, 164});
                        }
                        c.line(25, 23, 25, 37, 1, Steel);
                        c.ellipse(25, 23, 2, 3, Steel);
                    }
                    if (job == 3 || job == 4)
                    {
                        c.rect(head - 7, 10 + bob + shortness, 14, 2, {191, 158, 82});
                        c.rect(head - 4, 6 + bob + shortness, 8, 4, {172, 135, 64});
                    }
                    if (job == 5) // Guard: helmet, spear and shield.
                    {
                        c.ellipse(head, 12 + bob, 6, 5, Steel);
                        if (!back)
                        {
                            c.rect(head - 4, 14 + bob, 8, 2, Outline);
                        }
                        c.line(27, 12, 27, 43, 1, Leather);
                        c.line(27, 6, 25, 13, 2, Steel);
                        c.ellipse(7, 29, 4, 7, Outline);
                        c.ellipse(7, 29, 3, 6, cloth);
                        c.line(7, 25, 7, 32, 1, Steel);
                    }
                    if (job == 6 || job == 7 ||
                        job == 11) // Smith / miner / mason: distinct work tools.
                    {
                        if (!back)
                        {
                            c.rect(12, 24, 8, 13, {76, 55, 41});
                        }
                        c.line(25, 22, 24, 39, 2, Leather);
                        c.rect(job == 7 ? 20 : 22, 20, job == 7 ? 10 : 7, job == 7 ? 2 : 4, Steel);
                        if (job == 7)
                        {
                            c.rect(11, 9 + bob, 10, 4, {109, 94, 62});
                            c.rect(15, 9 + bob, 3, 3, {254, 214, 104});
                        }
                    }
                    if (job == 8)
                    {
                        c.line(26, 9, 26, 43, 2, Leather);
                        c.ellipse(26, 39, 2, 5, Leather);
                        c.rect(10, 10 + bob, 12, 2, light);
                    }
                    blit(c,
                         (style < 18 ? 32 + style * 6 : SpriteResidentFirst + (style - 18) * 6) +
                             frame,
                         dir);
                }
            }
        }
        // Different silhouettes, not player recolours. Four species and one boss per region.
        const int families[] = {0,  1, 2,  3, 4, 5,  6,  7,  8,  9, 10, 11, 12, 13, 14,
                                15, 7, 16, 0, 2, 10, 17, 11, 14, 1, 4,  10, 13, 16, 18};
        for (int species = 0; species < 30; ++species)
        {
            for (int frame = 0; frame < 6; ++frame)
            {
                for (int dir = 0; dir < 8; ++dir)
                {
                    Cell c;
                    int region = species < 24 ? species / 4 : species - 24;
                    bool boss = species >= 24;
                    bool back = dir >= 3 && dir <= 5, side = dir == 2 || dir == 6;
                    int sign = dir >= 1 && dir <= 3 ? 1
                               : dir >= 5           ? -1
                                                    : 0,
                        bob = frame % 2,
                        stride = frame == 0   ? -2
                                 : frame == 2 ? 2
                                              : 0;
                    int family = families[species], w = side ? 9 : 7;
                    Ink base = palettes[region],
                        light{static_cast<unsigned char>(std::min(255, base.r + 45)),
                              static_cast<unsigned char>(std::min(255, base.g + 35)),
                              static_cast<unsigned char>(std::min(255, base.b + 30))};
                    Ink eye = boss ? Ink{255, 86, 61} : Ink{247, 194, 100};
                    int hx = 16 + sign * 4;
                    if (family == 0 || family == 1 || family == 6 ||
                        family == 17) // Wolves, boars and rats.
                    {
                        c.ellipse(16, 30 + bob, w + 2, 8, Outline);
                        c.ellipse(16, 30 + bob, w + 1, 7, base);
                        for (int n : {-5, 5})
                        {
                            c.line(16 + n, 33, 16 + n + stride, 42, 3, base);
                        }
                        c.ellipse(hx, 23 + bob, family == 1 ? 7 : 5, 6, Outline);
                        c.ellipse(hx, 23 + bob, family == 1 ? 6 : 4, 5, base);
                        c.line(hx - 4, 21, hx - 5, 15, 3, base);
                        c.line(hx + 4, 21, hx + 5, 15, 3, base);
                        if (family == 1)
                        {
                            c.line(hx - 5, 27, hx - 7, 22, 2, {226, 214, 175});
                            c.line(hx + 5, 27, hx + 7, 22, 2, {226, 214, 175});
                        }
                        if (family == 6)
                        {
                            c.line(7, 31, 2, 24, 2, light);
                        }
                        if (family == 17)
                        {
                            for (int y = 27; y < 37; y += 3)
                            {
                                c.rect(11, y, 10, 1, Steel);
                            }
                        }
                    }
                    else if (family == 2 || family == 8 ||
                             family == 13) // Arthropods: eight legs / tail / claws.
                    {
                        c.ellipse(16, 29 + bob, 7, 8, Outline);
                        c.ellipse(16, 29 + bob, 6, 7, base);
                        for (int n = 0; n < 4; ++n)
                        {
                            for (int sideSign : {-1, 1})
                            {
                                c.line(16 + sideSign * 5,
                                       26 + n * 3,
                                       16 + sideSign * 12,
                                       23 + n * 5 + stride,
                                       2,
                                       light);
                            }
                        }
                        if (family == 8)
                        {
                            c.line(16, 24, 22, 13, 3, base);
                            c.line(22, 13, 16, 8, 3, light);
                        }
                        if (family == 13)
                        {
                            c.ellipse(5, 21 + stride, 4, 5, base);
                            c.ellipse(27, 21 - stride, 4, 5, base);
                        }
                        hx = 16;
                    }
                    else if (family == 4 || family == 7 ||
                             family == 11) // Beak, moth antennae, bat wing fingers.
                    {
                        int wing = frame % 2 ? 9 : 4;
                        c.line(14, 25, 3, 16 + wing, 6, base);
                        c.line(18, 25, 29, 16 + wing, 6, base);
                        c.line(3, 16 + wing, 6, 30, 2, light);
                        c.line(29, 16 + wing, 26, 30, 2, light);
                        c.ellipse(16, 28 + bob, 5, 9, Outline);
                        c.ellipse(16, 28 + bob, 4, 8, base);
                        c.ellipse(hx, 20 + bob, 5, 5, base);
                        if (family == 4 && !back)
                        {
                            c.line(
                                hx, 22, hx + sign * 5 + (sign == 0 ? 2 : 0), 25, 3, {201, 160, 70});
                        }
                        if (family == 7)
                        {
                            c.line(12, 19, 9, 12, 1, light);
                            c.line(20, 19, 23, 12, 1, light);
                        }
                        if (family == 11)
                        {
                            c.line(12, 18, 11, 11, 3, base);
                            c.line(20, 18, 21, 11, 3, base);
                        }
                    }
                    else if (family == 12 || family == 15)
                    {
                        if (family == 12)
                        {
                            c.ellipse(16, 32 + bob, 10, 7, base);
                            c.ellipse(8, 37, 5, 4, light);
                            c.ellipse(24, 37, 5, 4, light);
                            c.ellipse(11, 25, 4, 5, light);
                            c.ellipse(21, 25, 4, 5, light);
                        }
                        else
                        {
                            for (int y = 20; y < 41; y += 2)
                            {
                                c.ellipse(
                                    16 + int(std::sin(float(y + frame) * .3f) * 6), y, 4, 3, base);
                            }
                            c.ellipse(hx, 19, 5, 4, light);
                        }
                    }
                    else // Stump, scarecrow, golem, armour, ghost, marionette, Arden.
                    {
                        int bw = family == 9 ? 9 : family == 3 ? 8 : 6;
                        c.ellipse(16, 28 + bob, bw + 1, 12, Outline);
                        c.rect(16 - bw, 20 + bob, bw * 2, 18, base);
                        c.line(11, 34, 10 - stride, 43, 4, base);
                        c.line(21, 34, 22 + stride, 43, 4, base);
                        c.line(16 - bw, 22, 4, frame >= 4 ? 17 : 31 + stride, 3, light);
                        c.line(16 + bw, 22, 28, frame >= 4 ? 17 : 31 - stride, 3, light);
                        c.ellipse(hx, 15 + bob, 6, 7, Outline);
                        c.ellipse(hx, 15 + bob, 5, 6, base);
                        if (family == 3)
                        {
                            c.line(12, 12, 8, 3, 3, base);
                            c.line(20, 12, 25, 5, 3, base);
                        }
                        if (family == 5)
                        {
                            c.rect(7, 10, 18, 2, light);
                            c.rect(11, 5, 10, 5, base);
                            c.line(16, 27, 16, 44, 2, Leather);
                        }
                        if (family == 9)
                        {
                            c.rect(10, 24, 12, 8, light);
                            c.rect(14, 26, 4, 4, {246, 143, 67});
                        }
                        if (family == 10)
                        {
                            c.rect(10, 12, 12, 3, Steel);
                            c.line(27, 15, 27, 39, 3, Steel);
                            c.rect(24, 28, 6, 2, light);
                        }
                        if (family == 14)
                        {
                            for (int x = 9; x < 24; x += 4)
                            {
                                c.line(x, 32, x + stride, 43, 3, light);
                            }
                        }
                        if (family == 16)
                        {
                            c.line(4, 10, 4, 29, 1, Steel);
                            c.line(28, 10, 28, 29, 1, Steel);
                            c.line(4, 10, 28, 10, 1, Steel);
                        }
                        if (family == 18)
                        {
                            c.line(8, 13, 5, 4, 3, light);
                            c.line(24, 13, 27, 4, 3, light);
                            c.rect(8, 12, 16, 3, {213, 177, 101});
                            c.rect(12, 25, 8, 12, {86, 46, 62});
                        }
                    }
                    if (!back)
                    {
                        int y = (family <= 2 || family == 8 || family == 13 || family == 17) ? 25
                                : (family == 4 || family == 7 || family == 11 || family == 12 ||
                                   family == 15)
                                    ? 20
                                    : 16;
                        if (!side)
                        {
                            c.rect(hx - 3, y + bob, 2, 2, eye);
                        }
                        c.rect(hx + 2, y + bob, 2, 2, eye);
                    }
                    else
                    {
                        c.line(hx - 2, 18, hx + 2, 21, 2, light);
                    }
                    if (boss)
                    {
                        c.rect(9, 8, 14, 2, {213, 177, 101});
                        c.rect(10, 5, 2, 4, eye);
                        c.rect(20, 5, 2, 4, eye);
                    }
                    blit(c, 140 + species * 6 + frame, dir);
                }
            }
        }

        // Quest props have their own silhouettes: no sword placeholder for a cart or letter.
        for (int item = 0; item < 18; ++item)
        {
            for (int dir = 0; dir < 8; ++dir)
            {
                Cell c;
                int region = item % 6;
                Ink accent = palettes[region];
                if (item < 6)
                {
                    if (region == 0)
                    {
                        c.ellipse(8, 39, 4, 4, Outline);
                        c.ellipse(25, 39, 4, 4, Outline);
                        c.rect(4, 24, 25, 13, Leather);
                        c.rect(5, 26, 23, 2, CloakLight);
                        c.rect(7, 18, 8, 6, {183, 160, 110});
                        c.rect(18, 17, 8, 7, {141, 140, 99});
                    }
                    else if (region == 3)
                    {
                        c.rect(7, 22, 18, 18, Outline);
                        c.rect(9, 24, 14, 14, accent);
                        c.ellipse(16, 30, 5, 5, Steel);
                        c.ellipse(16, 30, 2, 2, Outline);
                        c.line(16, 23, 25, 14, 2, Steel);
                    }
                    else
                    {
                        c.rect(7, 15, 18, 26, Outline);
                        c.rect(
                            9, 17, 14, 22, region == 2 ? Ink{101, 156, 176} : Ink{220, 199, 148});
                        for (int y = 22; y < 37; y += 5)
                        {
                            c.line(12, y, 22, y, 1, Leather);
                        }
                        if (region == 5)
                        {
                            c.line(13, 33, 21, 24, 2, accent);
                            c.line(16, 24, 21, 24, 2, accent);
                        }
                    }
                }
                else if (item < 12)
                {
                    if (region == 0 || region == 1)
                    {
                        c.line(8, 19, 24, 26, 5, accent);
                        c.line(24, 24, 19, 39, 5, accent);
                    }
                    else if (region == 2)
                    {
                        c.line(15, 40, 19, 17, 2, Leather);
                        for (int y = 18; y < 36; y += 6)
                        {
                            c.ellipse(13, y, 4, 2, {128, 167, 87});
                            c.ellipse(22, y + 3, 4, 2, {102, 145, 74});
                        }
                    }
                    else if (region == 3)
                    {
                        c.rect(5, 23, 23, 15, {222, 207, 170});
                        c.line(5, 23, 16, 32, 1, Leather);
                        c.line(28, 23, 16, 32, 1, Leather);
                    }
                    else if (region == 4)
                    {
                        c.rect(7, 18, 7, 22, Steel);
                        c.rect(18, 20, 7, 22, accent);
                    }
                    else
                    {
                        c.ellipse(16, 29, 11, 9, Steel);
                        c.ellipse(16, 29, 8, 6, {213, 205, 177});
                        c.line(29, 19, 29, 41, 1, Steel);
                    }
                }
                else
                {
                    c.rect(5, 16, 4, 26, Steel);
                    c.rect(24, 16, 4, 26, Steel);
                    c.line(6, 17, 16, 7, 4, Steel);
                    c.line(26, 17, 16, 7, 4, Steel);
                    c.line(11, 35, 16, 20, 2, accent);
                    c.line(16, 20, 21, 35, 2, accent);
                    c.line(11, 35, 21, 35, 2, accent);
                }
                blit(c, SpriteObjectFirst + item, dir);
            }
        }
        // Paper doll: 16 poses x 8 eye-level views, with independently aligned equipment masks.
        const Ink cloth[] = {{187, 170, 132}, {111, 69, 41}, {81, 91, 94}, {37, 94, 103}};
        for (int pose = 0; pose < 16; ++pose)
        {
            for (int dir = 0; dir < 8; ++dir)
            {
                bool back = dir >= 3 && dir <= 5, side = dir == 2 || dir == 6;
                int sign = dir >= 1 && dir <= 3 ? 1 : dir >= 5 ? -1 : 0;
                int gait = pose >= 2 && pose < 6 ? (pose == 2 ? 2 : pose == 4 ? -2 : 0) : 0;
                int bob = pose == 1 || pose == 3 || pose == 5 ? -1 : 0;
                int x = 16 + (pose == 10 ? -2 : pose == 11 ? 1 : 0), h = x + sign;
                int shoulder = side ? 4 : 6, hand = sign < 0 ? -1 : 1;
                int ax = x + (shoulder + 1) * hand, ay = 30 + bob;
                if (pose >= 6 && pose < 10)
                {
                    ax += 2 * hand;
                    ay -= pose == 7 ? 7 : 3;
                }
                auto writePose = [&](Cell source, int row)
                {
                    if (pose >= 12)
                    {
                        Cell fallen;
                        float t = (pose - 11) / 4.f;
                        for (int yy = 0; yy < 48; ++yy)
                        {
                            for (int xx = 0; xx < 32; ++xx)
                            {
                                auto ink = source.pix[yy * 32 + xx];
                                if (ink.a)
                                {
                                    fallen.set(
                                        int(16 + (xx - 16) * (1 - t * .12f) + (yy - 28) * t * .32f),
                                        int(42 - (42 - yy) * (1 - t * .73f)),
                                        ink);
                                }
                            }
                        }
                        source = fallen;
                    }
                    blit(source, row, dir);
                };
                Cell body;
                body.line(x - 3, 32 + bob, x - 3 - gait, 41, 5, Outline);
                body.line(x + 3, 32 + bob, x + 3 + gait, 41, 5, Outline);
                body.line(x - 3, 32 + bob, x - 3 - gait, 41, 3, Skin);
                body.line(x + 3, 32 + bob, x + 3 + gait, 41, 3, Skin);
                body.ellipse(x, 27 + bob, shoulder + 1, 9, Outline);
                body.ellipse(x, 27 + bob, shoulder, 8, Skin);
                body.rect(x - shoulder, 30 + bob, shoulder * 2 + 1, 5, {225, 218, 190});
                body.line(x + shoulder * hand, 22 + bob, ax, ay, 4, Outline);
                body.line(x + shoulder * hand, 22 + bob, ax, ay, 2, Skin);
                body.line(x - shoulder * hand,
                          22 + bob,
                          x - (shoulder + 1) * hand,
                          30 + bob - gait,
                          4,
                          Outline);
                body.line(x - shoulder * hand,
                          22 + bob,
                          x - (shoulder + 1) * hand,
                          30 + bob - gait,
                          2,
                          Skin);
                body.ellipse(h, 14 + bob, side ? 5 : 6, 7, Outline);
                body.ellipse(h, 14 + bob, side ? 4 : 5, 6, back ? Hair : Skin);
                body.ellipse(h - 1, 10 + bob, side ? 4 : 5, 3, Hair);
                if (back)
                {
                    body.rect(h - 4, 12 + bob, 8, 5, Hair);
                }
                else
                {
                    if (!side)
                    {
                        body.set(h - 2 + sign, 14 + bob, Outline);
                    }
                    body.set(h + 2 + sign, 14 + bob, Outline);
                }
                writePose(body, SpriteBodyFirst + pose);
                for (int id = 1; id <= 16; ++id)
                {
                    Cell gear;
                    int slot = (id - 1) % 4, tier = (id - 1) / 4;
                    Ink color = cloth[tier];
                    if (slot == 0)
                    {
                        int wx = ax + hand * 2, wy = ay;
                        gear.line(wx, wy - 8, wx + hand * 3, wy, 2, Leather);
                        gear.line(wx + hand * 3, wy, wx, wy + 8, 2, tier >= 2 ? Steel : Leather);
                        gear.line(wx, wy - 8, wx, wy + 8, 1, {211, 194, 149});
                        if (tier == 1 || tier == 2)
                        {
                            gear.line(wx - hand * 4, wy, wx + hand * 5, wy, 3, color);
                        }
                        gear.rect(ax - 1, ay - 1, 3, 3, Skin);
                    }
                    if (slot == 1)
                    {
                        gear.ellipse(x, 27 + bob, shoulder + 1, 9, Outline);
                        gear.ellipse(x, 27 + bob, shoulder, 8, color);
                        gear.rect(x - shoulder, 30 + bob, shoulder * 2 + 1, 2, Leather);
                        gear.line(x + shoulder * hand, 22 + bob, ax, ay - 2, 3, color);
                        gear.line(x - shoulder * hand,
                                  22 + bob,
                                  x - (shoulder + 1) * hand,
                                  27 + bob - gait,
                                  3,
                                  color);
                        gear.rect(x - shoulder,
                                  21 + bob,
                                  shoulder * 2,
                                  2,
                                  tier == 3 ? CloakLight : Leather);
                        if (tier == 2)
                        {
                            for (int n = 0; n < 3; ++n)
                            {
                                gear.line(
                                    x - 4, 24 + bob + n * 2, x + 3, 24 + bob + n * 2, 1, Steel);
                            }
                        }
                        if (tier == 3 && back)
                        {
                            gear.rect(x - 5, 24 + bob, 10, 9, color);
                        }
                    }
                    if (slot == 2)
                    {
                        gear.line(x - 3, 33 + bob, x - 3 - gait, 40, 5, Outline);
                        gear.line(x + 3, 33 + bob, x + 3 + gait, 40, 5, Outline);
                        gear.line(x - 3, 33 + bob, x - 3 - gait, 40, 3, color);
                        gear.line(x + 3, 33 + bob, x + 3 + gait, 40, 3, color);
                        gear.rect(x - 6 - gait, 40, 6, 3, Boot);
                        gear.rect(x + gait, 40, 6, 3, Boot);
                    }
                    if (slot == 3)
                    {
                        gear.ellipse(h, 11 + bob, side ? 5 : 7, 5, Outline);
                        gear.ellipse(h, 11 + bob, side ? 4 : 6, 4, color);
                        gear.rect(h - 5, 13 + bob, 10, 2, tier == 3 ? CloakLight : Leather);
                        if (back)
                        {
                            gear.rect(h - 5, 14 + bob, 10, 5, color);
                        }
                        if (tier == 1)
                        {
                            gear.rect(h - 7, 14 + bob, 14, 2, color);
                        }
                        if (tier == 2)
                        {
                            gear.line(h, 8 + bob, h, 14 + bob, 1, Steel);
                        }
                    }
                    writePose(gear, SpriteGearFirst + (id - 1) * 16 + pose);
                }
            }
        }
        return rgba;
    }
} // namespace proto
