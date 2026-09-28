#pragma once
#include <vector>

namespace proto
{
    constexpr int SpriteWidth = 32, SpriteHeight = 48, SpriteColumns = 32, SpriteRows = 96;
    constexpr int SpriteNpcFirst = 32, SpriteEnemyFirst = 140, SpriteObjectFirst = 320;
    // Four vertical pages share a single 1024x4608 texture; each page contains 96 logical rows.
    std::vector<unsigned char> BuildSpriteAtlas();
} // namespace proto
