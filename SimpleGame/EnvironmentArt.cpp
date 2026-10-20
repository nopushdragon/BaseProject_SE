#include "stdafx.h"
#include "EnvironmentArt.h"
#include "CampaignData.h"
#include <Windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <filesystem>
#include <iostream>
#include <stdexcept>

#pragma comment(lib, "Windowscodecs.lib")

namespace proto
{
    namespace
    {
        using Microsoft::WRL::ComPtr;

        void Require(HRESULT result)
        {
            if (FAILED(result))
            {
                throw std::runtime_error("Environment PNG decode failed (WIC)");
            }
        }

        RasterImage ReadPng(const wchar_t* name)
        {
            struct Apartment
            {
                HRESULT result = CoInitializeEx(nullptr, COINIT_MULTITHREADED);

                ~Apartment()
                {
                    if (SUCCEEDED(result))
                    {
                        CoUninitialize();
                    }
                }
            } apartment;

            if (apartment.result != RPC_E_CHANGED_MODE)
            {
                Require(apartment.result);
            }
            wchar_t executable[MAX_PATH]{};
            GetModuleFileNameW(nullptr, executable, MAX_PATH);
            auto path = std::filesystem::path(executable).parent_path() / "Assets" / name;
            ComPtr<IWICImagingFactory> factory;
            Require(CoCreateInstance(CLSID_WICImagingFactory,
                                     nullptr,
                                     CLSCTX_INPROC_SERVER,
                                     IID_PPV_ARGS(factory.GetAddressOf())));
            ComPtr<IWICBitmapDecoder> decoder;
            Require(factory->CreateDecoderFromFilename(
                path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &decoder));
            ComPtr<IWICBitmapFrameDecode> frame;
            Require(decoder->GetFrame(0, &frame));
            UINT width = 0, height = 0;
            Require(frame->GetSize(&width, &height));
            if (!width || !height || width > 4096 || height > 4096)
            {
                throw std::runtime_error("Environment atlas dimensions are invalid");
            }
            ComPtr<IWICFormatConverter> converter;
            Require(factory->CreateFormatConverter(&converter));
            Require(converter->Initialize(frame.Get(),
                                          GUID_WICPixelFormat32bppRGBA,
                                          WICBitmapDitherTypeNone,
                                          nullptr,
                                          0,
                                          WICBitmapPaletteTypeCustom));
            RasterImage image{int(width), int(height)};
            image.rgba.resize(size_t(width) * height * 4);
            Require(converter->CopyPixels(
                nullptr, width * 4, UINT(image.rgba.size()), image.rgba.data()));
            return image;
        }

        V3 GroundWeights(V3 p)
        {
            float village = VillageBlend(p, RegionAt(p.x));
            float path = std::clamp((4.4f - TrailDistance(p)) / 3.f, 0.f, 1.f);
            float grass = std::clamp(
                .7f - village * .55f + .2f * std::sin(p.x * .19f) * std::cos(p.z * .17f), 0.f, 1.f);
            float cobble = path * std::clamp((village - .25f) / .65f, 0.f, 1.f) * .78f;
            return {grass, path * .65f, cobble};
        }
    } // namespace

    RasterImage ReadAssetPng(const wchar_t* name)
    {
        return ReadPng(name);
    }

    const EnvironmentArt& EnvironmentArt::Get()
    {
        // Immutable CPU source shared by the renderer and asynchronous chunk builders.
        static const EnvironmentArt data = []
        {
            EnvironmentArt art;
            art.houses = ReadPng(L"village-houses-simple.png");
            art.ground = ReadPng(L"regional-ground-simple.png");
            if (art.houses.width != 1536 || art.houses.height != 1024 || art.ground.width != 1024 ||
                art.ground.height != 1536)
            {
                throw std::runtime_error(
                    "Environment sprite atlas layout does not match its manifest");
            }
            for (int variant = 0; variant < 3; ++variant)
            {
                int y0 = variant * art.houses.height / 3,
                    y1 = (variant + 1) * art.houses.height / 3;
                int region = 0, left = -1, top = y1, bottom = y0;
                // Find actual alpha silhouettes: a wide roof can cross the nominal cell edge.
                // Transparent column gaps prevent a neighbour's roof tip entering the UV rectangle.
                for (int x = 0; x <= art.houses.width; ++x)
                {
                    bool occupied = false;
                    for (int y = y0; y < y1; ++y)
                    {
                        if (x < art.houses.width &&
                            art.houses.rgba[(y * art.houses.width + x) * 4 + 3] >= 128)
                        {
                            occupied = true;
                            top = std::min(top, y);
                            bottom = std::max(bottom, y);
                        }
                    }
                    if (occupied && left < 0)
                    {
                        left = x;
                    }
                    if (!occupied && left >= 0)
                    {
                        if (x - left > 70)
                        {
                            if (region >= 6)
                            {
                                throw std::runtime_error("Too many house silhouettes in atlas row");
                            }
                            art.houseRects[variant * RegionArtCount + region++] = {
                                left, top, x - left, bottom - top + 1};
                        }
                        left = -1;
                        top = y1;
                        bottom = y0;
                    }
                }
                if (region != 6)
                {
                    throw std::runtime_error(
                        "Expected six separate house silhouettes per atlas row");
                }
            }
            return art;
        }();
        return data;
    }

    void HouseSprite(Geometry& g, V3 base, float width, int region, int variant)
    {
        const auto& art = EnvironmentArt::Get();
        const auto& rect = art.houseRects.at(variant * RegionArtCount + RegionArt(region));
        // Same fixed camera-facing plane as character sprites; geometry remains static and batched.
        V3 up{0, .778f, -.628f}, normal{0, .628f, .778f};
        float height = width * float(rect.height) / rect.width;
        V3 a = base + V3{-width * .5f, .02f, 0}, b = base + V3{width * .5f, .02f, 0};
        V3 c = b + up * height, d = a + up * height;
        float u0 = (rect.x + .5f) / art.houses.width;
        float u1 = (rect.x + rect.width - .5f) / art.houses.width;
        float v0 = (rect.y + .5f) / art.houses.height;
        float v1 = (rect.y + rect.height - .5f) / art.houses.height;
        Vertex vertices[] = {{a, normal, {1, 1, 1}, u0, v1, HouseSpriteMaterial},
                             {b, normal, {1, 1, 1}, u1, v1, HouseSpriteMaterial},
                             {c, normal, {1, 1, 1}, u1, v0, HouseSpriteMaterial},
                             {d, normal, {1, 1, 1}, u0, v0, HouseSpriteMaterial}};
        for (int index : {0, 1, 2, 0, 2, 3})
        {
            g.push_back(vertices[index]);
        }
    }

    void GroundTile(Geometry& g, V3 center)
    {
        const V3 offsets[] = {{-1, 0, -1}, {-1, 0, 1}, {1, 0, 1}, {1, 0, -1}};
        Vertex vertices[4];
        for (int n = 0; n < 4; ++n)
        {
            V3 p = center + offsets[n];
            vertices[n] = {p,
                           {0, 1, 0},
                           GroundWeights(p),
                           (p.x + 1) * .25f,
                           (p.z + 1) * .25f,
                           GroundTileMaterial};
        }
        for (int index : {0, 1, 2, 0, 2, 3})
        {
            g.push_back(vertices[index]);
        }
    }

    bool EnvironmentArtTest()
    {
        const auto& art = EnvironmentArt::Get();
        bool ok = true;
        for (int i = 0; i < 18; ++i)
        {
            const auto& rect = art.houseRects[i];
            std::cout << "[EnvironmentArt] sprite=" << i << " x=" << rect.x << " y=" << rect.y
                      << " width=" << rect.width << " height=" << rect.height << '\n';
            ok = ok && rect.width > 70 && rect.height > 70 && rect.width <= 256 &&
                 rect.height <= 342;
            Geometry sprite;
            HouseSprite(sprite, {}, 7, i % 6, i / 6);
            ok = ok && sprite.size() == 6 && sprite[0].v > sprite[2].v && sprite[0].u < sprite[1].u;
        }
        // Identical world coordinates on shared tile edges must have identical UVs and blend
        // weights.
        Geometry left, right;
        GroundTile(left, {-800, 0, 0});
        GroundTile(right, {-798, 0, 0});
        auto a = left[2], b = right[1];
        ok = ok && a.u == b.u && a.v == b.v && Dot(a.color - b.color, a.color - b.color) < .000001f;
        // Verify projected house rectangles, using actual sprite proportions rather than only
        // physics footprints. Foreground roofs must not cover a neighbouring house facade.
        for (int region = 0; region < RegionCount; ++region)
        {
            const auto& houses = VillageBuildings(region);
            for (size_t i = 0; i < houses.size(); ++i)
            {
                auto extent = [&](const HouseSpec& house)
                {
                    const auto& r =
                        art.houseRects[house.variant * RegionArtCount + RegionArt(region)];
                    float bottom = -.628f * (house.position.z + house.depth * .5f);
                    return std::pair<float, float>{bottom,
                                                   bottom + (house.width + 1) * r.height / r.width};
                };
                auto first = extent(houses[i]);
                for (size_t j = i + 1; j < houses.size(); ++j)
                {
                    auto second = extent(houses[j]);
                    ok = ok && (std::abs(houses[i].position.x - houses[j].position.x) >=
                                    (houses[i].width + houses[j].width) * .5f + 1 ||
                                first.first >= second.second || second.first >= first.second);
                }
            }
        }
        std::cout << "ENVIRONMENT ART " << (ok ? "PASS" : "FAIL")
                  << ": 18 alpha-cutout houses, 24 ground tiles, continuous grid UV/weights, "
                     "projected spacing\n";
        return ok;
    }
} // namespace proto
