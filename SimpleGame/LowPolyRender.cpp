#include "stdafx.h"
#include "LowPolyRender.h"
#include <iostream>

namespace proto
{
    LowPolyBatch::LowPolyBatch()
    {
        const auto& library = LowPolyLibrary::Get();
        GLint limit = 0;
        glGetIntegerv(GL_MAX_TEXTURE_BUFFER_SIZE, &limit);
        if (library.vertices.size() / 4 > size_t(limit) || library.bones.size() / 4 > size_t(limit))
        {
            throw std::runtime_error("GPU texture-buffer limit is too small for LowPoly pack");
        }
        glGenBuffers(3, buffers);
        glGenTextures(3, textures);
        for (int i = 0; i < 2; ++i)
        {
            const auto& data = i == 0 ? library.vertices : library.bones;
            glBindBuffer(GL_TEXTURE_BUFFER, buffers[i]);
            glBufferData(
                GL_TEXTURE_BUFFER, data.size() * sizeof(float), data.data(), GL_STATIC_DRAW);
            glBindTexture(GL_TEXTURE_BUFFER, textures[i]);
            glTexBuffer(GL_TEXTURE_BUFFER, GL_RGBA32F, buffers[i]);
        }
        maskData.push_back(0);
        masksDirty = true;
        for (auto& bucket : buckets)
        {
            glGenVertexArrays(1, &bucket.vao);
            glGenVertexArrays(1, &bucket.fadeVao);
            glGenBuffers(1, &bucket.buffer);
            BindInstanceAttributes(bucket.vao, bucket.buffer, 0);
        }
        glBindVertexArray(0);
        std::cout << "[LOWPOLY_GPU] immutable_vertex_bytes=" << library.vertices.size() * 4
                  << " immutable_animation_bytes=" << library.bones.size() * 4
                  << " skinning=GPU batching=triangle_buckets\n";
    }

    void LowPolyBatch::BindInstanceAttributes(GLuint vao, GLuint buffer, size_t offset)
    {
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, buffer);
        for (int attribute = 0; attribute < 7; ++attribute)
        {
            glEnableVertexAttribArray(attribute);
            glVertexAttribPointer(attribute,
                                  4,
                                  GL_FLOAT,
                                  GL_FALSE,
                                  sizeof(Instance),
                                  reinterpret_cast<const void*>(offset + size_t(attribute) * 16));
            glVertexAttribDivisor(attribute, 1);
        }
    }

    LowPolyBatch::~LowPolyBatch()
    {
        for (auto& bucket : buckets)
        {
            glDeleteVertexArrays(1, &bucket.vao);
            glDeleteVertexArrays(1, &bucket.fadeVao);
            glDeleteBuffers(1, &bucket.buffer);
        }
        glDeleteBuffers(3, buffers);
        glDeleteTextures(3, textures);
    }

    void LowPolyBatch::Begin()
    {
        hasTranslucent = false;
        for (auto& bucket : buckets)
        {
            bucket.instances.clear();
            bucket.translucent.clear();
        }
    }

    int LowPolyBatch::BodyMask(int body, int upper, int lower)
    {
        if (!upper && !lower)
        {
            return -1;
        }
        std::array<int, 3> key{body, upper, lower};
        auto found = masks.find(key);
        if (found != masks.end())
        {
            return found->second;
        }
        const auto& library = LowPolyLibrary::Get();
        const auto* base = library.Model(body);
        if (!base || masks.size() >= 4096)
        {
            throw std::runtime_error("Invalid/excessive body masks");
        }
        int offset = int(maskData.size());
        maskData.resize(maskData.size() + base->faces, 0);
        for (int id : {upper, lower})
        {
            if (const auto* part = library.Model(id))
            {
                for (auto face : part->hiddenFaces)
                {
                    if (face >= base->faces)
                    {
                        throw std::runtime_error("Garment mask exceeds body");
                    }
                    maskData[offset + face] = 1;
                }
            }
        }
        masks.emplace(key, offset);
        masksDirty = true;
        return offset;
    }

    void LowPolyBatch::Add(int id,
                           const M4& transform,
                           V3 color,
                           const AnimationClip* clip,
                           float time,
                           int mask,
                           float opacity)
    {
        const auto* model = LowPolyLibrary::Get().Model(id);
        if (!model)
        {
            return;
        }
        if (clip && clip->bones && model->rig != clip->target)
        {
            throw std::runtime_error("Incompatible model/animation rig");
        }
        Instance value{};
        value.transform = transform;
        value.color[0] = color.x;
        value.color[1] = color.y;
        value.color[2] = color.z;
        value.mesh[0] = float(model->first);
        value.mesh[1] = float(model->count);
        value.mesh[2] = float(mask);
        if (clip)
        {
            int first, next;
            float alpha;
            clip->Sample(time, first, next, alpha);
            value.mesh[3] = alpha;
            if (clip->bones)
            {
                value.animation[0] = float(clip->offset + first * clip->bones * 4);
                value.animation[1] = float(clip->offset + next * clip->bones * 4);
            }
            else if (clip->target == model->id)
            {
                value.animation[2] =
                    clip->morphs[first * 2] * (1 - alpha) + clip->morphs[next * 2] * alpha;
                value.animation[3] =
                    clip->morphs[first * 2 + 1] * (1 - alpha) + clip->morphs[next * 2 + 1] * alpha;
            }
        }
        // Static/rest-pose meshes use the identity matrix at offset zero for every joint.
        value.color[3] = clip && clip->bones ? opacity : -opacity;
        size_t bucket = 0, triangles = 16;
        while (triangles * 3 < model->count && bucket + 1 < buckets.size())
        {
            ++bucket;
            triangles *= 2;
        }
        if (triangles * 3 < model->count)
        {
            throw std::runtime_error("Model exceeds batch triangle limit");
        }
        if (opacity < 1.f)
        {
            buckets[bucket].translucent.push_back(value);
            hasTranslucent = true;
        }
        else
        {
            buckets[bucket].instances.push_back(value);
        }
    }

    uint64_t LowPolyBatch::Upload()
    {
        uint64_t bytes = 0;
        if (masksDirty)
        {
            glBindBuffer(GL_TEXTURE_BUFFER, buffers[2]);
            glBufferData(GL_TEXTURE_BUFFER, maskData.size() * 4, maskData.data(), GL_STATIC_DRAW);
            glBindTexture(GL_TEXTURE_BUFFER, textures[2]);
            glTexBuffer(GL_TEXTURE_BUFFER, GL_R32F, buffers[2]);
            masksDirty = false;
            bytes += maskData.size() * 4;
        }
        for (auto& bucket : buckets)
        {
            if (bucket.instances.empty() && bucket.translucent.empty())
            {
                continue;
            }
            size_t opaqueBytes = bucket.instances.size() * sizeof(Instance);
            size_t fadeBytes = bucket.translucent.size() * sizeof(Instance);
            size_t required = opaqueBytes + fadeBytes;
            glBindBuffer(GL_ARRAY_BUFFER, bucket.buffer);
            if (required > bucket.capacity)
            {
                bucket.capacity = std::max(required, bucket.capacity * 2);
                glBufferData(GL_ARRAY_BUFFER, bucket.capacity, nullptr, GL_STREAM_DRAW);
            }
            if (opaqueBytes)
            {
                glBufferSubData(GL_ARRAY_BUFFER, 0, opaqueBytes, bucket.instances.data());
            }
            if (fadeBytes)
            {
                glBufferSubData(GL_ARRAY_BUFFER, opaqueBytes, fadeBytes, bucket.translucent.data());
                BindInstanceAttributes(bucket.fadeVao, bucket.buffer, opaqueBytes);
            }
            bytes += required;
        }
        return bytes;
    }

    uint64_t LowPolyBatch::Draw(GLuint program, Part part)
    {
        const char* names[] = {"u_Vertices", "u_Bones", "u_Masks"};
        for (int i = 0; i < 3; ++i)
        {
            glActiveTexture(GL_TEXTURE4 + i);
            glBindTexture(GL_TEXTURE_BUFFER, textures[i]);
            glUniform1i(glGetUniformLocation(program, names[i]), 4 + i);
        }
        uint64_t calls = 0;
        int triangles = 16;
        for (auto& bucket : buckets)
        {
            size_t count =
                part == Part::Translucent ? bucket.translucent.size() : bucket.instances.size();
            if (part == Part::All)
            {
                count += bucket.translucent.size();
            }
            if (count)
            {
                glBindVertexArray(part == Part::Translucent ? bucket.fadeVao : bucket.vao);
                glDrawArraysInstanced(GL_TRIANGLES, 0, triangles * 3, GLsizei(count));
                ++calls;
            }
            triangles *= 2;
        }
        return calls;
    }

    size_t LowPolyBatch::InstanceCount() const
    {
        size_t count = 0;
        for (const auto& bucket : buckets)
        {
            count += bucket.instances.size() + bucket.translucent.size();
        }
        return count;
    }
} // namespace proto
