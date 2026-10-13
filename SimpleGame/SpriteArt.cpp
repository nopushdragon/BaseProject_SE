#include "stdafx.h"
#include "SpriteAtlas.h"
#include "EnvironmentArt.h"
#include <array>
#include <iostream>

namespace proto
{
    std::vector<unsigned char> BuildLegacySpriteAtlas();

    namespace
    {
        std::array<float, SpriteRows * SpriteColumns> headHeights{};

        struct Pixel
        {
            unsigned char r = 0, g = 0, b = 0, a = 0;
        };

        using Cell = std::array<Pixel, SpriteWidth * SpriteHeight>;
        using Views = std::vector<Cell>;

        struct Sheet
        {
            RasterImage image;
            std::vector<int> cuts;
            int columnOffset = 0;
        };

        Pixel Read(const RasterImage& image, int x, int y)
        {
            const auto* p = &image.rgba[(size_t(y) * image.width + x) * 4];
            // The source export has isolated saturated matte pixels around transparent edges.
            // Reject the red/green key at import, before area filtering, preserving actual alpha.
            bool matte =
                (p[0] > 245 && p[1] < 25 && p[2] < 25) || (p[1] > 245 && p[0] < 25 && p[2] < 25);
            return matte ? Pixel{} : Pixel{p[0], p[1], p[2], p[3]};
        }

        Views Import(const Sheet& sheet,
                     int row,
                     float maxWidth,
                     float maxHeight,
                     float center = 24,
                     float bottom = 65)
        {
            struct Bounds
            {
                int left, top, right, bottom;
            } bounds[8];

            // Generated sheets have slightly uneven spacing. Find the transparent valley
            // between neighboring views instead of slicing a wing, tool or shoulder at 1/8.
            std::vector<int> ink(sheet.image.width);
            for (int y = sheet.cuts[row]; y < sheet.cuts[row + 1]; ++y)
            {
                for (int x = 0; x < sheet.image.width; ++x)
                {
                    ink[x] += Read(sheet.image, x, y).a >= 96;
                }
            }
            std::array<int, 9> columns{};
            columns[8] = sheet.image.width;
            for (int boundary = 1; boundary < 8; ++boundary)
            {
                int expected = boundary * sheet.image.width / 8 + sheet.columnOffset;
                int radius = sheet.image.width / 24;
                int best = expected, bestScore = INT_MAX;
                for (int x = expected - radius; x <= expected + radius; ++x)
                {
                    int score = (ink[x - 1] + ink[x] + ink[x + 1]) * 1024 + std::abs(x - expected);
                    if (score < bestScore)
                    {
                        best = x;
                        bestScore = score;
                    }
                }
                columns[boundary] = best;
            }
            int largestWidth = 1, largestHeight = 1;
            for (int dir = 0; dir < 8; ++dir)
            {
                int x0 = columns[dir], x1 = columns[dir + 1];
                Bounds b{x1, sheet.cuts[row + 1], x0, sheet.cuts[row]};
                std::vector<int> columnInk(x1 - x0), rowInk(sheet.cuts[row + 1] - sheet.cuts[row]);
                int total = 0;
                for (int y = sheet.cuts[row]; y < sheet.cuts[row + 1]; ++y)
                {
                    for (int x = x0; x < x1; ++x)
                    {
                        if (Read(sheet.image, x, y).a >= 96)
                        {
                            ++columnInk[x - x0];
                            ++rowInk[y - sheet.cuts[row]];
                            ++total;
                            b.left = std::min(b.left, x);
                            b.top = std::min(b.top, y);
                            b.right = std::max(b.right, x + 1);
                            b.bottom = std::max(b.bottom, y + 1);
                        }
                    }
                }
                if (b.right <= b.left || b.bottom <= b.top)
                {
                    throw std::runtime_error("Missing direction in sprite art sheet");
                }
                // Reject tiny export specks and a neighboring item's few pixels at cell edges.
                // A shared scale for the eight cleaned bounds preserves narrow profile views.
                auto trimmed = [](const std::vector<int>& counts, int budget, bool reverse)
                {
                    int sum = 0;
                    for (int i = 0; i < int(counts.size()); ++i)
                    {
                        int at = reverse ? int(counts.size()) - 1 - i : i;
                        sum += counts[at];
                        if (sum > budget)
                        {
                            return at;
                        }
                    }
                    return 0;
                };
                b.left = x0 + trimmed(columnInk, total / 150, false);
                b.right = x0 + trimmed(columnInk, total / 150, true) + 1;
                b.top = sheet.cuts[row] + trimmed(rowInk, total / 350, false);
                b.bottom = sheet.cuts[row] + trimmed(rowInk, total / 350, true) + 1;
                bounds[dir] = b;
                largestWidth = std::max(largestWidth, b.right - b.left);
                largestHeight = std::max(largestHeight, b.bottom - b.top);
            }
            const float scale = std::min(maxWidth / largestWidth, maxHeight / largestHeight);
            Views result(8);
            for (int dir = 0; dir < 8; ++dir)
            {
                const auto& b = bounds[dir];
                float width = (b.right - b.left) * scale, height = (b.bottom - b.top) * scale;
                float left = center - width * .5f, top = bottom - height;
                for (int y = std::max(0, int(top));
                     y < std::min(SpriteHeight, int(std::ceil(bottom)));
                     ++y)
                {
                    for (int x = std::max(0, int(left));
                         x < std::min(SpriteWidth, int(std::ceil(left + width)));
                         ++x)
                    {
                        float red = 0, green = 0, blue = 0, alpha = 0;
                        // Small premultiplied box filter retains fine strokes without dark halos.
                        for (int sy = 0; sy < 3; ++sy)
                        {
                            for (int sx = 0; sx < 3; ++sx)
                            {
                                float u = (x + (sx + .5f) / 3 - left) / scale + b.left;
                                float v = (y + (sy + .5f) / 3 - top) / scale + b.top;
                                if (u < b.left || u >= b.right || v < b.top || v >= b.bottom)
                                {
                                    continue;
                                }
                                auto p = Read(sheet.image, int(u), int(v));
                                red += p.r * p.a;
                                green += p.g * p.a;
                                blue += p.b * p.a;
                                alpha += p.a;
                            }
                        }
                        if (alpha >= 9 * 48)
                        {
                            result[dir][y * SpriteWidth + x] = {
                                static_cast<unsigned char>(red / alpha),
                                static_cast<unsigned char>(green / alpha),
                                static_cast<unsigned char>(blue / alpha),
                                static_cast<unsigned char>(alpha / 9)};
                        }
                    }
                }
            }
            return result;
        }

        Cell Pose(const Cell& base, int pose, int dir, V3 tint = {1, 1, 1})
        {
            Cell output{};
            float gait = pose == 2 ? 2.f : pose == 4 ? -2.f : 0;
            float bob = pose == 1 || pose == 3 || pose == 5 ? -1.f : 0;
            float hit = pose == 10 ? -2.f : pose == 11 ? 1.f : 0;
            float collapse = pose >= 12 ? (pose - 11) / 4.f : 0;
            float sign = dir >= 1 && dir <= 3 ? 1.f : dir >= 5 ? -1.f : 1.f;
            float attack = pose >= 6 && pose <= 9 ? (pose == 7 ? 1.f : pose == 8 ? .7f : .3f) : 0;
            for (int y = 0; y < SpriteHeight; ++y)
            {
                for (int x = 0; x < SpriteWidth; ++x)
                {
                    float sy = 65 - (65 - float(y)) / (1 - collapse * .73f);
                    float sx = 24 + (x - 24 - (sy - 42) * collapse * .32f) / (1 - collapse * .12f);
                    sx -= hit;
                    sy -= bob;
                    if (sy >= 49 && collapse == 0)
                    {
                        float leg = x < 24 ? -1.f : 1.f;
                        sx -= leg * gait * std::clamp((sy - 49) / 16.f, 0.f, 1.f);
                        sy += std::max(0.f, leg * gait) * .65f;
                    }
                    if (attack > 0 && collapse == 0)
                    {
                        float upper = std::clamp((55 - sy) / 25.f, 0.f, 1.f);
                        sx -= sign * attack * upper * 2;
                        if ((sx - 24) * sign > 8 && sy > 29 && sy < 51)
                        {
                            sy += attack * 5;
                        }
                    }
                    int ix = int(std::round(sx)), iy = int(std::round(sy));
                    if (ix >= 0 && ix < SpriteWidth && iy >= 0 && iy < SpriteHeight)
                    {
                        auto p = base[iy * SpriteWidth + ix];
                        p.r = static_cast<unsigned char>(std::clamp(p.r * tint.x, 0.f, 255.f));
                        p.g = static_cast<unsigned char>(std::clamp(p.g * tint.y, 0.f, 255.f));
                        p.b = static_cast<unsigned char>(std::clamp(p.b * tint.z, 0.f, 255.f));
                        output[y * SpriteWidth + x] = p;
                    }
                }
            }
            return output;
        }

        void Store(std::vector<unsigned char>& atlas, const Cell& cell, int row, int dir)
        {
            int top = SpriteHeight;
            for (int y = 0; y < SpriteHeight; ++y)
            {
                for (int x = 0; x < SpriteWidth; ++x)
                {
                    const auto& p = cell[y * SpriteWidth + x];
                    if (p.a >= 128)
                    {
                        top = std::min(top, y);
                    }
                    size_t i = SpritePixel(row, dir, x, y);
                    atlas[i] = p.r;
                    atlas[i + 1] = p.g;
                    atlas[i + 2] = p.b;
                    atlas[i + 3] = p.a;
                }
            }
            headHeights[row * 8 + dir] = 2.37f - top * (2.65f / SpriteHeight);
        }
    } // namespace

    std::vector<unsigned char> BuildSpriteAtlas()
    {
        const int width = SpriteWidth * SpriteColumns, height = SpriteHeight * SpriteRows;
        std::vector<unsigned char> atlas(size_t(width) * height * 4);
        // Keep authored quest props/legacy preview rows, resampling only during initialization.
        {
            auto legacy = BuildLegacySpriteAtlas();
            for (int y = 0; y < height; ++y)
            {
                for (int x = 0; x < width; ++x)
                {
                    size_t source = (size_t(y * 48 / SpriteHeight) * 32 * SpriteColumns +
                                     x * 32 / SpriteWidth) *
                                    4;
                    std::copy_n(&legacy[source], 4, &atlas[(size_t(y) * width + x) * 4]);
                }
            }
        }
        Sheet peopleA{ReadAssetPng(L"people-v2-a.png"), {0, 169, 342, 519, 689, 871, 1008, 1173}};
        Sheet peopleB{
            ReadAssetPng(L"people-v2-b.png"), {0, 185, 360, 536, 710, 874, 1037, 1173}, 20};
        Sheet monstersA{ReadAssetPng(L"monsters-v2-a.png"),
                        {0, 183, 355, 491, 679, 817, 1022, 1173}};
        Sheet monstersB{ReadAssetPng(L"monsters-v2-b.png"),
                        {0, 196, 353, 537, 741, 871, 999, 1173}};
        Sheet monstersC{ReadAssetPng(L"monsters-v2-c.png"),
                        {0, 168, 318, 494, 643, 838, 1010, 1173}};
        Sheet items{ReadAssetPng(L"items-v2.png"), {0, 170, 333, 480, 599, 774, 914, 1081, 1254}};
        Sheet gearA{ReadAssetPng(L"gear-v2-a.png"), {0, 176, 357, 585, 719, 865, 1086}};
        Sheet gearB{ReadAssetPng(L"gear-v2-b.png"), {0, 194, 341, 523, 721, 921, 1086}};
        for (const Sheet* sheet :
             {&peopleA, &peopleB, &monstersA, &monstersB, &monstersC, &items, &gearA, &gearB})
        {
            if (sheet->image.height != sheet->cuts.back())
            {
                throw std::runtime_error(
                    "Sprite source dimensions differ from the reviewed layout");
            }
        }
        const int jobs[] = {0, 1, 2, 3, 4, 5, 6, 2, 7, 8, 9, 10, 0, 11, 12, 5, 3, 5};
        const V3 palettes[] = {{1, 1, 1},
                               {1.08f, 1, .82f},
                               {.94f, .94f, 1.02f},
                               {.82f, 1.04f, 1.08f},
                               {1, .87f, 1.05f},
                               {1.06f, .95f, .86f}};
        std::array<Views, 13> residents;
        for (int job = 0; job < 13; ++job)
        {
            residents[job] = Import(job < 6 ? peopleA : peopleB,
                                    job < 6 ? job + 1 : job - 6,
                                    34,
                                    job == 4 ? 45.f : 57.f);
        }
        for (int style = 0; style < 40; ++style)
        {
            int job = style < 18 ? jobs[style] : (style - 18) % 13;
            int first =
                style < 18 ? SpriteNpcFirst + style * 6 : SpriteResidentFirst + (style - 18) * 6;
            for (int pose = 0; pose < 6; ++pose)
            {
                for (int dir = 0; dir < 8; ++dir)
                {
                    Store(atlas,
                          Pose(residents[job][dir],
                               pose,
                               dir,
                               palettes[style < 18 ? style / 3 : (style - 18) % 6]),
                          first + pose,
                          dir);
                }
            }
        }
        std::array<Views, 21> creatures;
        for (int family = 0; family < 21; ++family)
        {
            const Sheet& sheet = family < 7 ? monstersA : family < 14 ? monstersB : monstersC;
            creatures[family] = Import(sheet, family % 7, 42, 60);
        }
        const int families[] = {0,  1, 2,  3, 4, 5,  6,  7,  8,  9,  10, 11, 12, 13, 14,
                                15, 7, 16, 0, 2, 10, 17, 11, 14, 19, 20, 10, 13, 16, 18};
        for (int species = 0; species < 30; ++species)
        {
            for (int frame = 0; frame < 6; ++frame)
            {
                for (int dir = 0; dir < 8; ++dir)
                {
                    int pose = frame == 0 ? 0 : frame + 2;
                    Store(atlas,
                          Pose(creatures[families[species]][dir],
                               pose,
                               dir,
                               palettes[species < 24 ? species / 4 : species - 24]),
                          SpriteEnemyFirst + species * 6 + frame,
                          dir);
                }
            }
        }
        auto body = Import(peopleA, 0, 29, 55);
        for (int dir = 0; dir < 8; ++dir)
        {
            Cell clothedBody = body[dir];
            // Pants replace the legs rather than revealing bare legs beside narrower side views.
            // Apply this mask before deformation so it follows walking, hits and collapse exactly.
            for (int y = 46; y < SpriteHeight; ++y)
            {
                for (int x = 0; x < SpriteWidth; ++x)
                {
                    clothedBody[y * SpriteWidth + x] = {};
                }
            }
            for (int pose = 0; pose < 16; ++pose)
            {
                Store(atlas, Pose(body[dir], pose, dir), SpriteBodyFirst + pose, dir);
                Store(atlas, Pose(clothedBody, pose, dir), SpriteClothedBodyFirst + pose, dir);
            }
        }
        for (int id = 1; id <= 16; ++id)
        {
            const Sheet& sheet = id <= 4 ? items : id <= 10 ? gearA : gearB;
            int sourceRow = id <= 4 ? id + 3 : id <= 10 ? id - 5 : id - 11;
            int slot = (id - 1) % 4;
            auto drop = Import(sheet, sourceRow, 30, 41);
            auto worn = Import(sheet,
                               sourceRow,
                               slot == 0   ? 16.f
                               : slot == 1 ? 28.f
                               : slot == 2 ? 22.f
                                           : 21.f,
                               slot == 0   ? 28.f
                               : slot == 1 ? 24.f
                               : slot == 2 ? 22.f
                               : id == 8   ? 10.f
                                           : 23.f,
                               24,
                               slot == 0   ? 58.f
                               : slot == 1 ? 49.f
                               : slot == 2 ? 65.f
                               : id == 8   ? 20.f
                                           : 32.f);
            for (int dir = 0; dir < 8; ++dir)
            {
                Cell aligned{};
                int shift = slot == 0 ? (dir >= 5 ? -11 : 11) : 0;
                for (int y = 0; y < SpriteHeight; ++y)
                {
                    for (int x = 0; x < SpriteWidth; ++x)
                    {
                        if (x - shift >= 0 && x - shift < SpriteWidth)
                        {
                            aligned[y * SpriteWidth + x] = worn[dir][y * SpriteWidth + x - shift];
                        }
                    }
                }
                Store(atlas, drop[dir], SpriteDropFirst + id - 1, dir);
                for (int pose = 0; pose < 16; ++pose)
                {
                    Store(atlas,
                          Pose(aligned, pose, dir),
                          SpriteGearFirst + (id - 1) * 16 + pose,
                          dir);
                }
            }
        }
        for (int item = 0; item < 4; ++item)
        {
            auto views = Import(items, item, 29, 40);
            for (int dir = 0; dir < 8; ++dir)
            {
                Store(atlas, views[dir], 28 + item, dir);
            }
        }
        std::cout
            << "[SPRITE_ART] revision=2 cell=48x72 directions=8 npc_styles=40 monster_species=30 "
               "equipment=16 source_sheets=8 atlas_bytes="
            << atlas.size() << " load=once_per_atlas_build\n";
        return atlas;
    }

    float SpriteHeadHeight(int row, int direction)
    {
        return row >= 0 && row < SpriteRows * SpriteColumns / 8 && direction >= 0 && direction < 8
                   ? headHeights[row * 8 + direction]
                   : 2.37f;
    }
} // namespace proto
