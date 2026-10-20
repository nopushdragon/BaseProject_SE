#include "stdafx.h"
#include "LowPoly.h"
#include <Windows.h>
#include <fstream>
#include <iostream>
#include <cstring>

namespace proto
{
    namespace
    {
        struct Reader
        {
            std::vector<char> bytes;
            size_t position = 0;

            explicit Reader(const std::filesystem::path& path)
            {
                std::ifstream in(path, std::ios::binary | std::ios::ate);
                if (!in || in.tellg() < 32 || in.tellg() > 256 * 1024 * 1024)
                {
                    throw std::runtime_error("Missing/oversized LowPoly asset pack: " +
                                             path.string());
                }
                bytes.resize(size_t(in.tellg()));
                in.seekg(0);
                if (!in.read(bytes.data(), bytes.size()))
                {
                    throw std::runtime_error("Truncated LowPoly pack");
                }
            }

            template <class T> T Read()
            {
                if (sizeof(T) > bytes.size() - position)
                {
                    throw std::runtime_error("Truncated LowPoly record");
                }
                T result;
                std::memcpy(&result, bytes.data() + position, sizeof(T));
                position += sizeof(T);
                return result;
            }

            uint32_t Count(uint32_t limit)
            {
                auto value = Read<uint32_t>();
                if (value > limit)
                {
                    throw std::runtime_error("LowPoly count exceeds bounds");
                }
                return value;
            }

            float Number()
            {
                float value = Read<float>();
                if (!std::isfinite(value))
                {
                    throw std::runtime_error("Non-finite model data");
                }
                return value;
            }

            std::string String()
            {
                auto size = Count(4096);
                if (size > bytes.size() - position)
                {
                    throw std::runtime_error("Truncated model name");
                }
                std::string value(bytes.data() + position, size);
                position += size;
                return value;
            }
        };

        std::wstring Wide(const std::string& text)
        {
            int count = MultiByteToWideChar(
                CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), int(text.size()), nullptr, 0);
            if (!text.empty() && !count)
            {
                throw std::runtime_error("Invalid model UTF-8");
            }
            std::wstring result(count, L'\0');
            MultiByteToWideChar(
                CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), int(text.size()), result.data(), count);
            return result;
        }
    } // namespace

    float AnimationClip::Event(const std::string& name, float fallback) const
    {
        auto found = events.find(name);
        return found == events.end() ? fallback : found->second;
    }

    void AnimationClip::Sample(float time, int& first, int& next, float& alpha) const
    {
        float phase =
            loop ? std::fmod(std::max(0.f, time), duration) : std::clamp(time, 0.f, duration);
        float frame = phase * fps;
        first = std::min(int(frame), int(frames) - 1);
        next = loop ? (first + 1) % frames : std::min(first + 1, int(frames) - 1);
        alpha = first == next ? 0 : frame - first;
    }

    LowPolyLibrary::LowPolyLibrary(const std::filesystem::path& path)
    {
        Reader in(path);
        if (std::memcmp(in.bytes.data(), "LLPOLY01", 8))
        {
            throw std::runtime_error("Invalid LowPoly magic");
        }
        in.position = 8;
        if (in.Read<uint32_t>() != 1)
        {
            throw std::runtime_error("Unsupported LowPoly pack version");
        }
        auto modelCount = in.Count(8192), clipCount = in.Count(8192);
        auto vertexFloats = in.Count(32 * 1024 * 1024), boneFloats = in.Count(16 * 1024 * 1024);
        auto outfitCount = in.Count(8192);
        if (vertexFloats % 28 || boneFloats % 16)
        {
            throw std::runtime_error("Invalid model buffer layout");
        }
        for (uint32_t n = 0; n < modelCount; ++n)
        {
            ModelAsset model;
            model.id = in.Read<uint32_t>();
            model.rig = in.Read<uint32_t>();
            model.first = in.Read<uint32_t>();
            model.count = in.Read<uint32_t>();
            model.faces = in.Count(65536);
            model.showHair = in.Count(1);
            model.name = Wide(in.String());
            model.minimum = {in.Number(), in.Number(), in.Number()};
            model.maximum = {in.Number(), in.Number(), in.Number()};
            auto count = in.Count(65536);
            for (uint32_t i = 0; i < count; ++i)
            {
                model.hiddenFaces.push_back(in.Count(65535));
            }
            if (!model.count || model.count % 3 || model.first > vertexFloats / 28 ||
                model.count > vertexFloats / 28 - model.first ||
                !models.emplace(model.id, model).second)
            {
                throw std::runtime_error("Invalid/duplicate model range");
            }
        }
        for (uint32_t n = 0; n < clipCount; ++n)
        {
            AnimationClip clip;
            clip.id = in.Read<uint32_t>();
            clip.target = in.Read<uint32_t>();
            clip.frames = in.Count(4096);
            clip.bones = in.Count(256);
            clip.offset = in.Read<uint32_t>();
            clip.loop = in.Count(1);
            clip.name = in.String();
            clip.duration = in.Number();
            clip.fps = in.Number();
            auto count = in.Count(256);
            for (uint32_t i = 0; i < count; ++i)
            {
                auto name = in.String();
                float time = in.Number();
                if (time < 0 || time > clip.duration)
                {
                    throw std::runtime_error("Invalid animation event");
                }
                clip.events.emplace(name, time);
            }
            count = in.Count(8192);
            for (uint32_t i = 0; i < count; ++i)
            {
                clip.morphs.push_back(in.Number());
            }
            if (!clip.frames || clip.duration <= 0 || clip.fps <= 0 || clip.fps > 240 ||
                (clip.bones && (uint64_t(clip.offset) + uint64_t(clip.frames) * clip.bones * 4 >
                                boneFloats / 4)) ||
                (!clip.bones && clip.morphs.size() != clip.frames * 2) ||
                !clips.emplace(clip.name, clip).second)
            {
                throw std::runtime_error("Invalid animation range");
            }
        }
        for (uint32_t n = 0; n < outfitCount; ++n)
        {
            OutfitSpec outfit;
            outfit.id = in.Read<uint32_t>();
            outfit.region = in.Read<uint32_t>();
            outfit.body = in.Read<uint32_t>();
            outfit.upper = in.Read<uint32_t>();
            outfit.lower = in.Read<uint32_t>();
            outfit.head = in.Read<uint32_t>();
            outfit.hair = in.Read<uint32_t>();
            outfit.weapon = in.Read<uint32_t>();
            outfit.shield = in.Read<uint32_t>();
            outfit.job = Wide(in.String());
            outfit.personality = Wide(in.String());
            outfit.name = Wide(in.String());
            for (auto id : {outfit.body,
                            outfit.upper,
                            outfit.lower,
                            outfit.head,
                            outfit.hair,
                            outfit.weapon,
                            outfit.shield})
            {
                if (id && !Model(id))
                {
                    throw std::runtime_error("Outfit references missing model");
                }
            }
            if (!outfits.emplace(outfit.id, outfit).second)
            {
                throw std::runtime_error("Duplicate outfit");
            }
        }
        vertices.reserve(vertexFloats);
        bones.reserve(boneFloats);
        for (uint32_t i = 0; i < vertexFloats; ++i)
        {
            vertices.push_back(in.Number());
        }
        for (uint32_t i = 0; i < boneFloats; ++i)
        {
            bones.push_back(in.Number());
        }
        if (in.position != in.bytes.size())
        {
            throw std::runtime_error("Trailing model data");
        }
        for (const auto& pair : models)
        {
            const auto& m = pair.second;
            for (uint32_t v = m.first; v < m.first + m.count; ++v)
            {
                auto p = &vertices[size_t(v) * 28];
                float sum = 0;
                for (int j = 0; j < 4; ++j)
                {
                    if (p[12 + j] < 0 || p[12 + j] > 1 || p[16 + j] < 0 || p[16 + j] >= 256 ||
                        p[16 + j] != std::floor(p[16 + j]))
                    {
                        throw std::runtime_error("Invalid skin influence");
                    }
                    sum += p[12 + j];
                }
                if (std::abs(sum - 1) > .001f || p[3] < 0 || p[3] >= m.faces)
                {
                    throw std::runtime_error("Invalid skin/face");
                }
            }
        }
        for (const auto& pair : clips)
        {
            if (!pair.second.bones)
            {
                environmentClips.emplace(pair.second.target, &pair.second);
            }
        }
        std::cout << "[LOWPOLY] models=" << models.size() << " clips=" << clips.size()
                  << " vertex_bytes=" << vertices.size() * 4 << " bone_bytes=" << bones.size() * 4
                  << " load=once\n";
    }

    const LowPolyLibrary& LowPolyLibrary::Get()
    {
        static const LowPolyLibrary library(
            []
            {
                wchar_t exe[MAX_PATH]{};
                GetModuleFileNameW(nullptr, exe, MAX_PATH);
                return std::filesystem::path(exe).parent_path() / "Assets/LowPoly/world.llmodel";
            }());
        return library;
    }

    const ModelAsset* LowPolyLibrary::Model(int id) const
    {
        auto found = models.find(id);
        return found == models.end() ? nullptr : &found->second;
    }

    const AnimationClip* LowPolyLibrary::Clip(const std::string& name) const
    {
        auto found = clips.find(name);
        return found == clips.end() ? nullptr : &found->second;
    }

    const AnimationClip* LowPolyLibrary::EnvironmentClip(int model) const
    {
        auto found = environmentClips.find(model);
        return found == environmentClips.end() ? nullptr : found->second;
    }

    const OutfitSpec* LowPolyLibrary::Outfit(int id) const
    {
        auto found = outfits.find(id);
        return found == outfits.end() ? nullptr : &found->second;
    }

    const OutfitSpec* LowPolyLibrary::CivilOutfit(int region,
                                                  const std::wstring& job,
                                                  int temperament,
                                                  int identity) const
    {
        const OutfitSpec* best = nullptr;
        int value = -100000;
        const wchar_t* traits[] = {L"검소", L"활", L"단정", L"호기심", L"온화"};
        for (const auto& pair : outfits)
        {
            const auto& outfit = pair.second;
            if (outfit.id < 200)
            {
                continue;
            }
            int score =
                (job.find(outfit.job) != std::wstring::npos ? 100 : 0) +
                (outfit.region == uint32_t(region % 6) ? 20 : 0) +
                (outfit.personality.find(traits[temperament % 5]) != std::wstring::npos ? 8 : 0) +
                int(Hash(identity, outfit.id) % 5);
            if (score > value)
            {
                value = score;
                best = &outfit;
            }
        }
        return best;
    }

    Geometry LowPolyLibrary::StaticGeometry(int id, V3 position, V3 scale) const
    {
        Geometry geometry;
        const auto* model = Model(id);
        if (!model)
        {
            return geometry;
        }
        geometry.reserve(model->count);
        for (uint32_t i = model->first; i < model->first + model->count; ++i)
        {
            const auto* v = &vertices[size_t(i) * 28];
            geometry.push_back({position + V3{v[0] * scale.x, v[1] * scale.y, v[2] * scale.z},
                                Unit({v[4] / scale.x, v[5] / scale.y, v[6] / scale.z}),
                                {v[8], v[9], v[10]},
                                0,
                                0,
                                12});
        }
        return geometry;
    }
} // namespace proto
