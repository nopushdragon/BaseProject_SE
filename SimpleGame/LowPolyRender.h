#pragma once
#include "LowPoly.h"
#include "Dependencies/glew.h"
#include <array>

namespace proto
{
    // Vertex pulling groups different meshes by triangle count. Only instance data changes.
    class LowPolyBatch
    {
    public:

        LowPolyBatch();
        ~LowPolyBatch();
        LowPolyBatch(const LowPolyBatch&) = delete;
        LowPolyBatch& operator=(const LowPolyBatch&) = delete;
        void Begin();
        void Add(int model,
                 const M4& transform,
                 V3 color,
                 const AnimationClip* clip,
                 float time,
                 int mask = -1);
        int BodyMask(int body, int upper, int lower);
        uint64_t Upload();
        uint64_t Draw(GLuint program);
        size_t InstanceCount() const;

    private:

        struct Instance
        {
            M4 transform;
            float color[4];
            float mesh[4];      // first vertex, vertex count, mask offset, frame interpolation
            float animation[4]; // first/next skin offset, morph A/B
        };

        struct Bucket
        {
            GLuint vao = 0, buffer = 0;
            size_t capacity = 0;
            std::vector<Instance> instances;
        };

        std::array<Bucket, 11> buckets;
        GLuint buffers[3]{}, textures[3]{};
        std::map<std::array<int, 3>, int> masks;
        std::vector<float> maskData;
        bool masksDirty = false;
    };
} // namespace proto
