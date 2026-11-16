#pragma once
#include "RenderTypes.h"
#include <string>

namespace proto
{
    using ActorId = uint64_t;
    class SceneGraph;

    // Immutable primitive geometry; only these parameters change per frame.
    struct RenderInstance
    {
        M4 model;
        V3 color{1, 1, 1};
        float uv[4] = {0, 0, 1, 1};
        // material, outer radius, thickness, primitive kind (0 sprite, 1 ring)
        float parameters[4] = {8, 0, 0, 0};
    };

    using RenderInstances = std::vector<RenderInstance>;

    struct FrameContext
    {
        float clock = 0;
        bool showRange = true;
        bool cleared = false;
    };

    class Actor
    {
    public:

        explicit Actor(std::string name = "Actor");
        virtual ~Actor() = default;
        Actor(const Actor&) = delete;
        Actor& operator=(const Actor&) = delete;

        ActorId Id() const
        {
            return id;
        }

        ActorId Parent() const
        {
            return parent;
        }

        const std::string& Name() const
        {
            return name;
        }

        V3 WorldPosition() const;
        void SetWorldPosition(V3 value);
        M4 WorldMatrix() const;
        uint64_t WorldVersion() const;
        bool IsVisible() const;

        virtual void Gather(RenderInstances& output, const FrameContext& frame) const
        {
        }

        // Local transform, inherited through the scene graph.
        V3 position;
        float rotationY = 0;
        V3 scale{1, 1, 1};
        bool active = true;
        bool visible = true;

    private:

        friend class SceneGraph;
        ActorId id = 0, parent = 0;
        SceneGraph* scene = nullptr;
        std::string name;
        std::vector<ActorId> children;
        bool pendingDestroy = false;
        Actor* parentActor = nullptr;
        mutable bool transformCached = false;
        mutable V3 cachedPosition{}, cachedScale{};
        mutable float cachedRotation = 0;
        mutable ActorId cachedParent = 0;
        mutable uint64_t parentTransformVersion = 0, transformVersion = 0;
        mutable M4 cachedWorld{};
    };

    class MeshActor : public Actor
    {
    public:

        MeshActor(std::string name, uint32_t buffer, size_t first, size_t count)
            : Actor(std::move(name)), buffer(buffer), first(first), count(count)
        {
        }

        // Non-owning slice of an immutable cached GPU mesh. Renderer owns its lifetime.
        uint32_t buffer;
        size_t first, count;
        V3 meshOrigin, minimum, maximum;
        bool canOcclude = false;
    };

    class GeometryActor : public Actor
    {
    public:

        using Actor::Actor;
        void Gather(RenderInstances& output, const FrameContext& frame) const override = 0;
    };

    class SpriteActor : public GeometryActor
    {
    public:

        using GeometryActor::GeometryActor;
        int facing = 0, frame = 0;
        V3 tint{1, 1, 1};
        float spriteScale = 1, material = 8;
        void Gather(RenderInstances& output, const FrameContext& frame) const override;
    };

    void EmitSpriteInstance(RenderInstances& output,
                            V3 position,
                            int direction,
                            int row,
                            V3 tint,
                            float scale = 1,
                            float material = 8);
    void EmitRingInstance(
        RenderInstances& output, V3 position, float radius, V3 color, float thickness);
    V3 TransformPoint(const M4& matrix, V3 point);
    M4 LocalMatrix(const Actor& actor);
    M4 IdentityMatrix();
    M4 InverseAffine(const M4& matrix);
} // namespace proto
