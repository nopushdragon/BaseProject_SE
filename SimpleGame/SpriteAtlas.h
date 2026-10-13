#pragma once
#include <vector>

namespace proto
{
    constexpr int SpriteWidth = 48, SpriteHeight = 72, SpriteColumns = 32, SpriteRows = 200;
    constexpr int SpriteNpcFirst = 32, SpriteEnemyFirst = 140, SpriteObjectFirst = 320;
    constexpr int SpriteResidentFirst = 624, SpriteBodyFirst = 352, SpriteGearFirst = 368;
    constexpr int SpriteDropFirst = 756;
    constexpr int SpriteClothedBodyFirst = 772;

    // Four horizontal pages, eight directions per row: 1536 x 14400 RGBA, 84.375 MiB.
    inline size_t SpritePixel(int row, int direction, int x, int y)
    {
        return (size_t((row % SpriteRows) * SpriteHeight + y) * SpriteWidth * SpriteColumns +
                ((row / SpriteRows) * 8 + direction) * SpriteWidth + x) *
               4;
    }

    std::vector<unsigned char> BuildSpriteAtlas();
    float SpriteHeadHeight(int row, int direction);
} // namespace proto
