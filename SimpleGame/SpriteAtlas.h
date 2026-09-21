#pragma once
#include <vector>

namespace proto
{
    constexpr int SpriteWidth = 32, SpriteHeight = 48, SpriteColumns = 8, SpriteRows = 32;
    std::vector<unsigned char> BuildSpriteAtlas();
} // namespace proto
