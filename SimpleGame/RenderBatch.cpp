#include "stdafx.h"
#include "Renderer.h"
#define NOMINMAX
#include <Windows.h>
#include <filesystem>
#include <sstream>
#include <iostream>
#include <cstring>
#include <chrono>
#include <set>

using namespace proto;

namespace
{
    // Version covers the vertex layout, topology and shader interpretation.
    constexpr uint32_t CacheVersion = 1;

    uint32_t Checksum(const Geometry& vertices)
    {
        uint32_t hash = 2166136261u;
        const auto* data = reinterpret_cast<const unsigned char*>(vertices.data());
        for (size_t i = 0; i < vertices.size() * sizeof(Vertex); ++i)
        {
            hash = (hash ^ data[i]) * 16777619u;
        }
        return hash;
    }

    Geometry Primitive(const std::filesystem::path& path, bool ring, std::ostream& log)
    {
        const uint32_t count = ring ? 576 : 6;
        uint32_t header[5] = {};
        Geometry vertices(count);
        std::ifstream input(path, std::ios::binary);
        bool valid = bool(input.read(reinterpret_cast<char*>(header), sizeof(header))) &&
                     header[0] == 0x4C4C4D43 && header[1] == CacheVersion &&
                     header[2] == sizeof(Vertex) && header[3] == count;
        if (valid)
        {
            valid = bool(input.read(reinterpret_cast<char*>(vertices.data()),
                                    count * sizeof(Vertex))) &&
                    input.peek() == std::char_traits<char>::eof() &&
                    Checksum(vertices) == header[4];
            for (const auto& v : vertices)
            {
                float values[12];
                std::memcpy(values, &v, sizeof(values));
                for (int i = 0; i < 12; ++i)
                {
                    valid = valid && std::isfinite(values[i]);
                }
            }
        }
        input.close();
        if (valid)
        {
            log << "cache_hit path=" << path.string() << " vertices=" << count << std::endl;
            return vertices;
        }
        vertices.clear();
        if (!ring)
        {
            Vertex a{{-.86f, -.28f, 0}, {0, 0, 1}, {1, 1, 1}, 0, 1, 8};
            Vertex b{{.86f, -.28f, 0}, {0, 0, 1}, {1, 1, 1}, 1, 1, 8};
            Vertex c{{.86f, 2.37f, 0}, {0, 0, 1}, {1, 1, 1}, 1, 0, 8};
            Vertex d{{-.86f, 2.37f, 0}, {0, 0, 1}, {1, 1, 1}, 0, 0, 8};
            vertices = {a, b, c, a, c, d};
        }
        else
        {
            for (int i = 0; i < 96; ++i)
            {
                float a = i * 2 * Pi / 96, b = (i + 1) * 2 * Pi / 96;
                Vertex A{{std::cos(a), 0, std::sin(a)}, {0, -1, 0}, {1, 1, 1}, 0, 0, 6};
                Vertex B{{std::cos(b), 0, std::sin(b)}, {0, -1, 0}, {1, 1, 1}, 0, 0, 6};
                Vertex C = B, D = A;
                C.u = D.u = 1;
                vertices.insert(vertices.end(), {A, B, C, A, C, D});
            }
        }
        header[0] = 0x4C4C4D43;
        header[1] = CacheVersion;
        header[2] = sizeof(Vertex);
        header[3] = count;
        header[4] = Checksum(vertices);
        auto temporary = path;
        temporary += "." + std::to_string(GetCurrentProcessId()) + ".tmp";
        std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
        output.write(reinterpret_cast<const char*>(header), sizeof(header));
        output.write(reinterpret_cast<const char*>(vertices.data()), count * sizeof(Vertex));
        output.close();
        bool saved =
            bool(output) && MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING);
        if (!saved)
        {
            std::error_code error;
            std::filesystem::remove(temporary, error);
        }
        log << "cache_miss_or_invalid path=" << path.string() << " generated_vertices=" << count
            << " saved=" << saved << std::endl;
        return vertices;
    }
} // namespace

void Renderer::InitializeBatches()
{
    wchar_t executable[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, executable, MAX_PATH);
    auto root = std::filesystem::path(executable).parent_path();
    std::error_code error;
    std::filesystem::create_directories(root / "MeshCache", error);
    std::filesystem::create_directories(root / "Logs", error);
    auto session = std::to_string(std::chrono::system_clock::now().time_since_epoch().count()) +
                   "-" + std::to_string(GetCurrentProcessId());
    auto logPath = root / "Logs" / ("render-" + session + ".log");
    profileLog.open(logPath);
    frameLog.open(root / "Logs" / ("frames-" + session + ".csv"));
    std::cout << "[PROFILE] " << logPath.string() << std::endl;
    if (!profileLog || !frameLog)
    {
        std::cerr << "[PROFILE] Cannot write profiling logs in " << root.string() << std::endl;
    }
#ifdef _DEBUG
    profileLog << "configuration=Debug ";
    std::cout << "[PROFILE] configuration=Debug (checked build)\n";
#else
    profileLog << "configuration=Release ";
    std::cout << "[PROFILE] configuration=Release\n";
#endif
    profileLog << "schema=6 cache_version=" << CacheVersion
               << " seed=" << (game ? game->map->seed : 0) << " gpu=" << glGetString(GL_RENDERER)
               << " gl=" << glGetString(GL_VERSION) << " build=" << __DATE__ << " " << __TIME__
               << " width=" << width << " height=" << height << std::endl;
    if (houseAtlas && groundAtlas)
    {
        profileLog
            << "environment_art=alpha_houses_18+ground_array_24 grid_metres=2 repeat_metres=4 "
               "cpu_bytes=12582912 gpu_bytes=14680032 static_batch=shared texture_upload=once\n";
    }
    frameLog
        << "frame,simulation_seconds,draw_calls,shadow_calls,world_calls,post_calls,sprites,"
           "rings,instance_upload_bytes,static_upload_bytes,batch_rebuilds,static_vertices,"
           "prepare_cpu_ms,render_cpu_ms,monotonic_ms,generated_chunks,chunk_cache_hits,"
           "source_mesh_bytes,static_batch_bytes,width,height,bloom,seed,fog,blur,vignette,"
           "exposure,ui_calls,campaign_region,campaign_instance,main_stage,hope,ai_ticks,ai_"
           "tick_cpu_ms,ai_candidate_tests,stamina,inventory_items,update_cpu_ms,stream_cpu_ms,"
           "navigation_cpu_ms,projectile_cpu_ms,enemy_cpu_ms,resident_cpu_ms,static_prepare_cpu_ms,"
           "instance_prepare_cpu_ms,ui_cpu_ms,monitor_cpu_ms,previous_present_ms,previous_swap_ms,"
           "static_gpu_copy_bytes,static_reserved_bytes,static_subdraws,model_instances,model_"
           "calls,model_instance_bytes\n";
    if (Campaign())
    {
        profileLog << "rpg_props=" << game->map->props.size() << " cached_models=20 npc_count="
                   << scene->Query<proto::TownNpc>(game->Root(), true).size()
                   << " adventurers=" << scene->Query<proto::Adventurer>(game->Root(), true).size()
                   << " equipment_items=" << ItemDatabase::Get().All().size()
                   << " "
                      "sprite_atlas_bytes=88473600 ai_hz=10 npc_hz=10\n";
    }
    if (modelBatch)
    {
        const auto& library = LowPolyLibrary::Get();
        profileLog << "lowpoly_models=" << library.Models().size()
                   << " clips=" << library.Clips().size()
                   << " vertex_bytes=" << library.vertices.size() * 4
                   << " bone_bytes=" << library.bones.size() * 4
                   << " mesh_upload=once pose_update=instance_only\n";
    }
    actors = Upload(Primitive(root / "MeshCache" / "sprite-v1.mesh", false, profileLog));
    ringPrimitive = Upload(Primitive(root / "MeshCache" / "ring-v1.mesh", true, profileLog));
    staticBatch = Upload({}, true);
    glGenBuffers(2, instanceBuffers);
}

void Renderer::UploadInstances(Mesh& mesh, GLuint buffer, const RenderInstances& instances)
{
    static_assert(sizeof(RenderInstance) == 108, "GPU instance layout changed");
    glBindVertexArray(mesh.vao);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    auto bytes = instances.size() * sizeof(RenderInstance);
    // Orphan the small parameter buffer, not the immutable mesh vertex buffer.
    glBufferData(GL_ARRAY_BUFFER, bytes, instances.data(), GL_STREAM_DRAW);
    instanceUploadBytes += bytes;
    const GLint sizes[] = {4, 4, 4, 4, 3, 4, 4};
    const size_t offsets[] = {0, 16, 32, 48, 64, 76, 92};
    for (GLuint i = 0; i < 7; ++i)
    {
        glEnableVertexAttribArray(5 + i);
        glVertexAttribPointer(5 + i,
                              sizes[i],
                              GL_FLOAT,
                              GL_FALSE,
                              sizeof(RenderInstance),
                              reinterpret_cast<const void*>(offsets[i]));
        glVertexAttribDivisor(5 + i, 1);
    }
}

void Renderer::ResizeStaticPool(bool compact)
{
    size_t required = staticTail;
    if (compact)
    {
        required = 0;
        for (const auto& pair : staticGroups)
        {
            required += pair.second.capacity;
        }
    }
    size_t capacity = 16384;
    while (capacity < required)
    {
        capacity *= 2;
    }
    if (!compact && capacity <= staticCapacity)
    {
        return;
    }
    GLuint buffer = 0;
    glGenBuffers(1, &buffer);
    glBindBuffer(GL_COPY_WRITE_BUFFER, buffer);
    glBufferData(GL_COPY_WRITE_BUFFER, capacity * sizeof(Vertex), nullptr, GL_DYNAMIC_DRAW);
    glBindBuffer(GL_COPY_READ_BUFFER, staticBatch.vbo);
    size_t destination = 0;
    for (auto& pair : staticGroups)
    {
        auto& group = pair.second;
        size_t first = compact ? destination : group.first;
        if (group.count)
        {
            glCopyBufferSubData(GL_COPY_READ_BUFFER,
                                GL_COPY_WRITE_BUFFER,
                                group.first * sizeof(Vertex),
                                first * sizeof(Vertex),
                                group.count * sizeof(Vertex));
            staticCopyBytes += group.count * sizeof(Vertex);
        }
        group.first = first;
        destination += group.capacity;
    }
    if (compact)
    {
        staticFreeRanges.clear();
        staticTail = destination;
    }
    glBindVertexArray(staticBatch.vao);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    const int sizes[] = {3, 3, 3, 2, 1};
    const size_t offsets[] = {0, 12, 24, 36, 44};
    for (int i = 0; i < 5; ++i)
    {
        glVertexAttribPointer(
            i, sizes[i], GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsets[i]));
    }
    glDeleteBuffers(1, &staticBatch.vbo);
    staticBatch.vbo = buffer;
    staticCapacity = capacity;
}

void Renderer::PrepareStaticBatch()
{
    std::set<GLuint> dirty;
    if (staticSceneRevision != scene->MeshRevision())
    {
        std::vector<StaticDependency> next;
        auto meshes = scene->Query<MeshActor>(0, true);
        next.reserve(meshes.size());
        size_t previous = 0;
        for (auto& actor : meshes)
        {
            while (previous < staticDependencies.size() &&
                   staticDependencies[previous].id < actor.Id())
            {
                const auto& removed = staticDependencies[previous++];
                if (removed.visible)
                {
                    dirty.insert(removed.buffer);
                }
            }
            if (previous < staticDependencies.size() &&
                staticDependencies[previous].id == actor.Id())
            {
                next.push_back(staticDependencies[previous++]);
            }
            else
            {
                next.push_back({&actor, actor.Id()});
            }
        }
        while (previous < staticDependencies.size())
        {
            const auto& removed = staticDependencies[previous++];
            if (removed.visible)
            {
                dirty.insert(removed.buffer);
            }
        }
        staticDependencies.swap(next);
        staticSceneRevision = scene->MeshRevision();
    }
    for (auto& dependency : staticDependencies)
    {
        const auto& mesh = *dependency.actor;
        bool visible = mesh.IsVisible() && mesh.count > 0;
        uint64_t version = visible ? mesh.WorldVersion() : 0;
        bool geometryChanged =
            dependency.buffer != mesh.buffer || dependency.first != mesh.first ||
            dependency.count != mesh.count || dependency.origin.x != mesh.meshOrigin.x ||
            dependency.origin.y != mesh.meshOrigin.y || dependency.origin.z != mesh.meshOrigin.z;
        if (visible != dependency.visible ||
            (visible && (version != dependency.version || geometryChanged)))
        {
            if (dependency.visible)
            {
                dirty.insert(dependency.buffer);
            }
            if (visible)
            {
                dirty.insert(mesh.buffer);
            }
        }
        dependency.visible = visible;
        dependency.version = version;
        dependency.buffer = mesh.buffer;
        dependency.first = mesh.first;
        dependency.count = mesh.count;
        dependency.origin = mesh.meshOrigin;
    }
    if (dirty.empty())
    {
        return;
    }
    std::map<GLuint, std::vector<BatchEntry>> changed;
    for (auto source : dirty)
    {
        changed[source];
    }
    for (auto& dependency : staticDependencies)
    {
        if (!dependency.visible || dirty.count(dependency.buffer) == 0)
        {
            continue;
        }
        const auto& mesh = *dependency.actor;
        M4 model = mesh.WorldMatrix();
        V3 translation = TransformPoint(model, mesh.meshOrigin * -1.f);
        model.v[12] = translation.x;
        model.v[13] = translation.y;
        model.v[14] = translation.z;
        auto& entries = changed[mesh.buffer];
        dependency.batchOffset =
            entries.empty() ? 0 : entries.back().batchOffset + entries.back().count;
        entries.push_back({mesh.buffer, mesh.first, mesh.count, dependency.batchOffset, model});
    }
    std::map<GLuint, const Geometry*> sources;
    for (const auto& pair : chunks)
    {
        sources[pair.second.vao] = pair.second.cpu.get();
    }
    for (const auto& pair : meshCache)
    {
        sources[pair.second.mesh.vao] = pair.second.mesh.cpu.get();
    }
    std::map<GLuint, Geometry> uploads;
    for (const auto& pair : changed)
    {
        auto existing = staticGroups.find(pair.first);
        size_t count = 0;
        for (const auto& entry : pair.second)
        {
            count += entry.count;
        }
        if (existing != staticGroups.end() && (count == 0 || count > existing->second.capacity))
        {
            staticFreeRanges.push_back({existing->second.first, existing->second.capacity});
            staticGroups.erase(existing);
        }
        if (!count)
        {
            continue;
        }
        Geometry& merged = uploads[pair.first];
        merged.reserve(count);
        auto source = sources.find(pair.first);
        for (const auto& entry : pair.second)
        {
            if (source == sources.end() || !source->second ||
                entry.first > source->second->size() ||
                entry.count > source->second->size() - entry.first)
            {
                throw std::runtime_error("Static batch references an unavailable mesh slice");
            }
            const auto& vertices = *source->second;
            const M4 identity = IdentityMatrix();
            if (std::memcmp(entry.model.v, identity.v, sizeof(identity.v)) == 0)
            {
                merged.insert(merged.end(),
                              vertices.begin() + entry.first,
                              vertices.begin() + entry.first + entry.count);
                continue;
            }
            M4 inverse = InverseAffine(entry.model);
            for (size_t i = entry.first; i < entry.first + entry.count; ++i)
            {
                Vertex vertex = vertices[i];
                vertex.p = TransformPoint(entry.model, vertex.p);
                V3 n = vertex.n;
                vertex.n = Unit({inverse.v[0] * n.x + inverse.v[1] * n.y + inverse.v[2] * n.z,
                                 inverse.v[4] * n.x + inverse.v[5] * n.y + inverse.v[6] * n.z,
                                 inverse.v[8] * n.x + inverse.v[9] * n.y + inverse.v[10] * n.z});
                merged.push_back(vertex);
            }
        }
    }
    // Coalesce free slots before allocating arriving chunks. The atlas of vertex ranges keeps
    // unchanged chunks in GPU memory; a new chunk never causes a full CPU merge/upload.
    std::sort(staticFreeRanges.begin(), staticFreeRanges.end());
    std::vector<std::pair<size_t, size_t>> free;
    for (auto range : staticFreeRanges)
    {
        if (!free.empty() && free.back().first + free.back().second == range.first)
        {
            free.back().second += range.second;
        }
        else
        {
            free.push_back(range);
        }
    }
    staticFreeRanges.swap(free);
    for (const auto& pair : uploads)
    {
        if (staticGroups.count(pair.first))
        {
            continue;
        }
        size_t capacity = (pair.second.size() + 255) / 256 * 256;
        size_t first = staticTail;
        auto available = std::find_if(staticFreeRanges.begin(),
                                      staticFreeRanges.end(),
                                      [&](const auto& range)
                                      {
                                          return range.second >= capacity;
                                      });
        if (available != staticFreeRanges.end())
        {
            first = available->first;
            available->first += capacity;
            available->second -= capacity;
            if (!available->second)
            {
                staticFreeRanges.erase(available);
            }
        }
        else
        {
            staticTail += capacity;
        }
        staticGroups[pair.first] = {first, capacity, 0};
    }
    size_t liveCapacity = 0;
    for (const auto& pair : staticGroups)
    {
        liveCapacity += pair.second.capacity;
    }
    bool compact = staticTail > std::max(size_t(65536), liveCapacity * 2);
    if (compact || staticTail > staticCapacity)
    {
        ResizeStaticPool(compact);
    }
    glBindBuffer(GL_ARRAY_BUFFER, staticBatch.vbo);
    for (const auto& pair : uploads)
    {
        auto& group = staticGroups.at(pair.first);
        group.count = pair.second.size();
        glBufferSubData(GL_ARRAY_BUFFER,
                        group.first * sizeof(Vertex),
                        group.count * sizeof(Vertex),
                        pair.second.data());
        staticUploadBytes += group.count * sizeof(Vertex);
    }
    staticStarts.clear();
    staticCounts.clear();
    staticBatch.count = 0;
    for (const auto& pair : staticGroups)
    {
        staticStarts.push_back(GLint(pair.second.first));
        staticCounts.push_back(GLsizei(pair.second.count));
        staticBatch.count += GLsizei(pair.second.count);
    }
    ++batchRebuilds;
    profileLog << "batch_update frame=" << profileFrame + 1 << " chunks=" << staticGroups.size()
               << " dirty_chunks=" << dirty.size() << " upload_bytes=" << staticUploadBytes
               << " gpu_copy_bytes=" << staticCopyBytes
               << " reserved_bytes=" << staticCapacity * sizeof(Vertex) << '\n';
}

void Renderer::LogPerformance(const std::string& message)
{
    std::ostringstream details;
    details << message << " | pass=" << shadowCalls << '/' << worldCalls << '/'
            << drawCalls - shadowCalls - worldCalls - uiCalls << " ui=" << uiCalls
            << " | instances=" << frameInstances.size()
            << " | instance_bytes=" << instanceUploadBytes
            << " | static_bytes=" << staticUploadBytes << " | rebuilds=" << batchRebuilds
            << " | prepare_ms=" << prepareMs << " | update_ms=" << updateMs
            << " | stream_ms=" << streamMs << " | monitor_ms=" << monitorMs
            << " | swap_ms=" << previousSwapMs << " | static_subdraws=" << staticGroups.size();
    std::cout << details.str() << std::endl;
    if (IsDebuggerPresent())
    {
        // Diagnostics remain available in VS Output even if a console cannot be created.
        OutputDebugStringA((details.str() + '\n').c_str());
    }
    profileLog << details.str() << std::endl;
    frameLog.flush();
}

bool Renderer::BatchTest()
{
    bool previousBloom = bloom;
    try
    {
        auto require = [](bool condition, const char* message)
        {
            if (!condition)
            {
                throw std::runtime_error(message);
            }
        };
        Draw();
        auto rebuilds = batchRebuilds;
        GLuint spriteBuffer = actors.vbo, ringBuffer = ringPrimitive.vbo;
        Geometry sprite(actors.count), ring(ringPrimitive.count);
        auto read = [](GLuint buffer, Geometry& geometry)
        {
            glBindBuffer(GL_ARRAY_BUFFER, buffer);
            glGetBufferSubData(
                GL_ARRAY_BUFFER, 0, geometry.size() * sizeof(Vertex), geometry.data());
        };
        read(spriteBuffer, sprite);
        read(ringBuffer, ring);
        auto spriteHash = Checksum(sprite), ringHash = Checksum(ring);
        for (int i = 0; i < 3; ++i)
        {
            Draw();
            require(staticUploadBytes == 0 && rebuilds == batchRebuilds,
                    "Warm frame rebuilt static geometry");
            require(instanceUploadBytes == frameInstances.size() * sizeof(RenderInstance),
                    "Unexpected instance upload size");
            require(shadowCalls <= 3 && worldCalls <= 3, "Geometry batch draw budget exceeded");
        }
        auto meshView = scene->Query<MeshActor>();
        require(!meshView.empty(), "Missing static objects");
        auto& changed = meshView[0];
        V3 original = changed.position;
        changed.position.x += .25f;
        Draw();
        size_t ownerBytes = 0;
        for (const auto& pair : chunks)
        {
            if (pair.second.vao == changed.buffer)
            {
                ownerBytes = size_t(pair.second.count) * sizeof(Vertex);
            }
        }
        require(staticUploadBytes > 0 && staticUploadBytes <= ownerBytes &&
                    staticUploadBytes < size_t(staticBatch.count) * sizeof(Vertex),
                "Single-object edit uploaded unrelated chunks");
        changed.position = original;
        Draw();
        Draw();
        require(staticUploadBytes == 0, "Restored static pool did not settle");
        bloom = true;
        Draw();
        auto withBloom = drawCalls;
        bloom = false;
        Draw();
        require(withBloom == drawCalls + 7, "Post pass draw count mismatch");
        read(spriteBuffer, sprite);
        read(ringBuffer, ring);
        require(spriteHash == Checksum(sprite) && ringHash == Checksum(ring),
                "Immutable primitive vertices changed");
        require(spriteBuffer == actors.vbo && ringBuffer == ringPrimitive.vbo,
                "Primitive buffer recreated");
        auto path =
            std::filesystem::temp_directory_path() /
            ("last-lantern-cache-test-" + std::to_string(GetCurrentProcessId()) + "-" +
             std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".mesh");
        std::ostringstream events;
        auto cold = Primitive(path, true, events);
        auto warm = Primitive(path, true, events);
        require(Checksum(cold) == Checksum(warm) &&
                    events.str().find("cache_hit") != std::string::npos,
                "Disk cache reload mismatch");
        {
            std::ofstream corrupt(path, std::ios::binary | std::ios::trunc);
            corrupt << "invalid";
        }
        auto recovered = Primitive(path, true, events);
        std::error_code error;
        std::filesystem::remove(path, error);
        require(Checksum(cold) == Checksum(recovered), "Corrupt cache regeneration failed");
        require(glGetError() == GL_NO_ERROR, "Batch OpenGL error");
        bloom = previousBloom;
        std::cout << "BATCH TEST PASS: draw budget, warm static reuse, immutable primitives, "
                     "instance uploads, disk reload and corruption recovery\n";
        return true;
    }
    catch (const std::exception& error)
    {
        bloom = previousBloom;
        std::cerr << "BATCH TEST FAIL: " << error.what() << '\n';
        return false;
    }
}
