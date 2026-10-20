#pragma once
#include "Actor.h"
#include <filesystem>
#include <map>

namespace proto
{
    class ModelActor : public GeometryActor
    {
    public:

        ModelActor(const std::string& name, int model) : GeometryActor(name), model(model)
        {
        }

        int model;

        void Gather(RenderInstances&, const FrameContext&) const override
        {
        }
    };

    struct ModelAsset
    {
        uint32_t id = 0, rig = 0, first = 0, count = 0, faces = 0, showHair = 0;
        std::wstring name;
        V3 minimum, maximum;
        std::vector<uint32_t> hiddenFaces;
    };

    struct AnimationClip
    {
        uint32_t id = 0, target = 0, frames = 0, bones = 0, offset = 0, loop = 0;
        std::string name;
        float duration = 0, fps = 0;
        std::map<std::string, float> events;
        std::vector<float> morphs;
        float Event(const std::string& name, float fallback = 0) const;
        void Sample(float time, int& first, int& next, float& alpha) const;
    };

    struct OutfitSpec
    {
        uint32_t id = 0, region = 0, body = 0, upper = 0, lower = 0, head = 0, hair = 0;
        uint32_t weapon = 0, shield = 0;
        std::wstring job, personality, name;
    };

    // CPU data is loaded once, immutable afterwards and safe for concurrent chunk generation.
    class LowPolyLibrary
    {
    public:

        static const LowPolyLibrary& Get();
        explicit LowPolyLibrary(const std::filesystem::path& path);
        const ModelAsset* Model(int id) const;
        const AnimationClip* Clip(const std::string& name) const;
        const AnimationClip* EnvironmentClip(int model) const;
        const OutfitSpec* Outfit(int id) const;
        const OutfitSpec* CivilOutfit(int region,
                                      const std::wstring& job,
                                      int temperament,
                                      int identity) const;
        Geometry StaticGeometry(int id, V3 position, V3 scale) const;

        bool Ready() const
        {
            return !models.empty();
        }

        const std::map<int, ModelAsset>& Models() const
        {
            return models;
        }

        const std::map<std::string, AnimationClip>& Clips() const
        {
            return clips;
        }

        std::vector<float> vertices, bones;

    private:

        std::map<int, ModelAsset> models;
        std::map<std::string, AnimationClip> clips;
        std::map<int, OutfitSpec> outfits;
        std::map<int, const AnimationClip*> environmentClips;
    };
} // namespace proto
