#pragma once
#include "RenderTypes.h"
#include <array>

namespace proto
{
    constexpr float GroundTileMaterial = 10.f;
    constexpr float HouseSpriteMaterial = 11.f;

    struct SpriteRect
    {
        int x, y, width, height;
    };

    struct RasterImage
    {
        int width = 0, height = 0;
        std::vector<unsigned char> rgba;
    };

    struct EnvironmentArt
    {
        RasterImage houses, ground;
        std::array<SpriteRect, 18> houseRects;
        static const EnvironmentArt& Get();
    };

    RasterImage ReadAssetPng(const wchar_t* name);

    void HouseSprite(Geometry& geometry, V3 base, float width, int region, int variant);
    void GroundTile(Geometry& geometry, V3 center);
    bool EnvironmentArtTest();
} // namespace proto
