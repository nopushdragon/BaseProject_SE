#include "stdafx.h"
#include <Windows.h>
#include "Renderer.h"
#include "World.h"
#include "SpriteAtlas.h"
#include <fstream>
#include <sstream>
#include <iostream>
#include <array>
#include <cstring>
#include <stdexcept>
#include <chrono>

using namespace proto;

namespace
{
    std::string Asset(const char* file)
    {
        char exe[MAX_PATH] = {};
        GetModuleFileNameA(nullptr, exe, MAX_PATH);
        std::string root(exe);
        root = root.substr(0, root.find_last_of("\\/"));
        std::ifstream in(root + "/Shaders/" + file, std::ios::binary);

        if (!in)
        {
            throw std::runtime_error("Missing executable-relative shader: " + root + "/Shaders/" +
                                     file);
        }

        return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    }

    void IntUniform(GLuint p, const char* key, int v)
    {
        glUniform1i(glGetUniformLocation(p, key), v);
    }

    void Panel(float x, float y, float w, float h, float a)
    {
        glColor4f(.055f, .075f, .064f, a);
        glBegin(GL_QUADS);
        glVertex2f(x, y);
        glVertex2f(x + w, y);
        glVertex2f(x + w, y + h);
        glVertex2f(x, y + h);
        glEnd();
    }
} // namespace

void Renderer::Text(float x, float y, const std::string& text, int pixels)
{
    auto& lists = legacyFonts[pixels == 18 ? 1 : 0];
    if (!lists)
    {
        HDC dc = wglGetCurrentDC();
        HFONT font = CreateFontA(-pixels,
                                 0,
                                 0,
                                 0,
                                 FW_NORMAL,
                                 FALSE,
                                 FALSE,
                                 FALSE,
                                 ANSI_CHARSET,
                                 OUT_TT_PRECIS,
                                 CLIP_DEFAULT_PRECIS,
                                 DEFAULT_QUALITY,
                                 FF_SWISS,
                                 "Arial");
        if (!dc || !font)
        {
            if (font)
            {
                DeleteObject(font);
            }
            throw std::runtime_error("Legacy bitmap font creation failed");
        }
        auto oldFont = SelectObject(dc, font);
        lists = glGenLists(95);
        bool ok = lists && wglUseFontBitmapsA(dc, 32, 95, lists);
        SelectObject(dc, oldFont);
        DeleteObject(font);
        if (!ok)
        {
            if (lists)
            {
                glDeleteLists(lists, 95);
                lists = 0;
            }
            throw std::runtime_error("Legacy bitmap font cache creation failed");
        }
    }
    glRasterPos2f(x, y);
    glPushAttrib(GL_LIST_BIT);
    glListBase(lists - 32);
    glCallLists(static_cast<GLsizei>(text.size()), GL_UNSIGNED_BYTE, text.data());
    glPopAttrib();
}

GLuint Renderer::Program(const char* vs, const char* fs)
{
    GLuint shaders[2] = {}, p = 0;

    try
    {
        const char* files[] = {vs, fs};

        for (int i = 0; i < 2; ++i)
        {
            std::string source = Asset(files[i]);
            const char* ptr = source.c_str();
            shaders[i] = glCreateShader(i ? GL_FRAGMENT_SHADER : GL_VERTEX_SHADER);
            glShaderSource(shaders[i], 1, &ptr, nullptr);
            glCompileShader(shaders[i]);
            GLint ok = 0;
            glGetShaderiv(shaders[i], GL_COMPILE_STATUS, &ok);

            if (!ok)
            {
                char log[4096] = {};
                glGetShaderInfoLog(shaders[i], 4096, nullptr, log);
                throw std::runtime_error(std::string(files[i]) + ": " + log);
            }
        }

        p = glCreateProgram();

        for (auto s : shaders)
        {
            glAttachShader(p, s);
        }

        glLinkProgram(p);
        GLint ok = 0;
        glGetProgramiv(p, GL_LINK_STATUS, &ok);

        if (!ok)
        {
            char log[4096] = {};
            glGetProgramInfoLog(p, 4096, nullptr, log);
            throw std::runtime_error(log);
        }

        for (auto s : shaders)
        {
            glDetachShader(p, s);
            glDeleteShader(s);
        }

        return p;
    }
    catch (...)
    {
        for (auto s : shaders)
        {
            if (s)
            {
                glDeleteShader(s);
            }
        }

        if (p)
        {
            glDeleteProgram(p);
        }

        throw;
    }
}

Renderer::Mesh Renderer::Upload(const Geometry& v, bool dynamic)
{
    Mesh mesh;
    mesh.count = GLsizei(v.size());
    if (!dynamic)
    {
        mesh.cpu = std::make_shared<const Geometry>(v);
    }
    glGenVertexArrays(1, &mesh.vao);
    glGenBuffers(1, &mesh.vbo);
    glBindVertexArray(mesh.vao);
    glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
    glBufferData(GL_ARRAY_BUFFER,
                 v.size() * sizeof(Vertex),
                 v.data(),
                 dynamic ? GL_DYNAMIC_DRAW : GL_STATIC_DRAW);
    const int sizes[] = {3, 3, 3, 2, 1};
    const size_t offsets[] = {0, 12, 24, 36, 44};
    static_assert(sizeof(Vertex) == 48, "GPU vertex layout changed");

    for (int i = 0; i < 5; ++i)
    {
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(
            i, sizes[i], GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsets[i]));
    }

    glBindVertexArray(0);

    return mesh;
}

void Renderer::Release(Mesh& m)
{
    if (m.actor)
    {
        scene->Destroy(m.actor);
        scene->FlushDestroyed();
        m.actor = 0;
    }
    if (m.vbo)
    {
        glDeleteBuffers(1, &m.vbo);
    }

    if (m.vao)
    {
        glDeleteVertexArrays(1, &m.vao);
    }

    m = {};
}

void Renderer::DestroyTargets()
{
    if (sceneFbo)
    {
        glDeleteFramebuffers(1, &sceneFbo);
    }

    if (sceneColor)
    {
        glDeleteTextures(1, &sceneColor);
    }

    if (sceneDepth)
    {
        glDeleteTextures(1, &sceneDepth);
    }

    if (atmosphereFbo)
    {
        glDeleteFramebuffers(1, &atmosphereFbo);
    }

    if (atmosphereColor)
    {
        glDeleteTextures(1, &atmosphereColor);
    }

    glDeleteFramebuffers(2, bloomFbo);
    glDeleteTextures(2, bloomColor);
    atmosphereFbo = atmosphereColor = 0;

    for (int i = 0; i < 2; i++)
    {
        bloomFbo[i] = 0;
        bloomColor[i] = 0;
    }

    sceneFbo = sceneColor = sceneDepth = 0;
}

bool Renderer::Targets()
{
    DestroyTargets();
    glGenFramebuffers(1, &sceneFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, sceneFbo);
    glGenTextures(1, &sceneColor);
    glBindTexture(GL_TEXTURE_2D, sceneColor);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, width, height, 0, GL_RGBA, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sceneColor, 0);
    glGenTextures(1, &sceneDepth);
    glBindTexture(GL_TEXTURE_2D, sceneDepth);
    glTexImage2D(GL_TEXTURE_2D,
                 0,
                 GL_DEPTH_COMPONENT24,
                 width,
                 height,
                 0,
                 GL_DEPTH_COMPONENT,
                 GL_UNSIGNED_INT,
                 nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, sceneDepth, 0);
    bool ok = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    auto colorTarget = [&](GLuint& fbo, GLuint& tex, int w, int h)
    {
        glGenFramebuffers(1, &fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glGenTextures(1, &tex);
        glBindTexture(GL_TEXTURE_2D, tex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
        ok = (glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE) && ok;
    };
    colorTarget(atmosphereFbo, atmosphereColor, width, height);
    bloomWidth = std::max(1, (width + 1) / 2);
    bloomHeight = std::max(1, (height + 1) / 2);

    for (int i = 0; i < 2; i++)
    {
        colorTarget(bloomFbo[i], bloomColor[i], bloomWidth, bloomHeight);
    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    return ok;
}

Renderer::Renderer(int w,
                   int h,
                   bool levelMode,
                   uint32_t seed,
                   bool campaignMode,
                   bool persistence,
                   bool freshCampaign,
                   bool titleScreen)
    : campaignSeed(seed), width(w), height(h)
{
    try
    {
        worldProgram = Program("World.vs", "World.fs");
        shadowProgram = Program("Shadow.vs", "Shadow.fs");
        postProgram = Program("Post.vs", "Post.fs");
        atmosphereProgram = Program("Atmosphere.vs", "Atmosphere.fs");
        bloomProgram = Program("Bloom.vs", "Bloom.fs");
        glGenVertexArrays(1, &emptyVao);
        auto pixels = BuildSpriteAtlas();
        glGenTextures(1, &atlas);
        glBindTexture(GL_TEXTURE_2D, atlas);
        glTexImage2D(GL_TEXTURE_2D,
                     0,
                     GL_RGBA8,
                     SpriteWidth * SpriteColumns,
                     SpriteHeight * SpriteRows,
                     0,
                     GL_RGBA,
                     GL_UNSIGNED_BYTE,
                     pixels.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        if (campaignMode)
        {
            InitializeEnvironmentArt();
            modelProgram = Program("LowPoly.vs", "World.fs");
            modelShadowProgram = Program("LowPoly.vs", "LowPolyShadow.fs");
            modelBatch = std::make_unique<LowPolyBatch>();
        }
        glGenFramebuffers(1, &shadowFbo);
        glGenTextures(1, &shadowDepth);
        glBindTexture(GL_TEXTURE_2D, shadowDepth);
        glTexImage2D(GL_TEXTURE_2D,
                     0,
                     GL_DEPTH_COMPONENT24,
                     2048,
                     2048,
                     0,
                     GL_DEPTH_COMPONENT,
                     GL_UNSIGNED_INT,
                     nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadowDepth, 0);
        glDrawBuffer(GL_NONE);
        glReadBuffer(GL_NONE);

        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        {
            throw std::runtime_error("Shadow framebuffer incomplete");
        }

        if (!Targets())
        {
            throw std::runtime_error("Scene framebuffer incomplete");
        }

        if (levelMode)
        {
            if (campaignMode)
            {
                showRange = false;
                ui = std::make_unique<SpriteUI>(Program("UI.vs", "UI.fs"));
                if (titleScreen)
                {
                    title = std::make_unique<TitleScreen>(CampaignWorld::SaveSlotPath());
                }
                else
                {
                    game =
                        std::make_unique<CampaignWorld>(seed, scene, persistence, !freshCampaign);
                }
            }
            else
            {
                game = std::make_unique<LevelOne>(seed, scene);
            }
            if (game)
            {
                player = game->Player().WorldPosition();
                cameraTarget = player + V3{0, 0, -1};
            }
        }
        if (!game && !title)
        {
            previewPlayer = scene->Spawn<SpriteActor>(0, "Preview player").Id();
            const V3 homes[] = {{-3, 0, -.8f}, {4, 0, -3}, {-9, 0, -1.9f}, {9, 0, -3}, {0, 0, 15}};
            for (int i = 0; i < 5; i++)
            {
                scene->Spawn<NpcActor>(0, i, homes[i]);
            }
        }
        if (!title)
        {
            DrainStreaming();
        }
        InitializeBatches();
        initialized = true;
    }
    catch (const std::exception& e)
    {
        std::cerr << "Renderer initialization failed: " << e.what() << "\n";
        Shutdown();
    }
}

Renderer::~Renderer()
{
    Shutdown();
}

void Renderer::Shutdown()
{
    monitor.reset();
    // Workers produce CPU data only. Join them before destroying the owning renderer.
    for (auto& job : pendingChunks)
    {
        try
        {
            job.second.get();
        }
        catch (const std::exception& e)
        {
            std::cerr << "Chunk worker shutdown: " << e.what() << "\n";
        }
    }

    pendingChunks.clear();
    initialized = false;
    title.reset();
    ui.reset();
    for (auto& font : legacyFonts)
    {
        if (font)
        {
            glDeleteLists(font, 95);
            font = 0;
        }
    }
    modelBatch.reset();
    glDeleteProgram(modelProgram);
    glDeleteProgram(modelShadowProgram);
    modelProgram = modelShadowProgram = 0;

    for (auto& kv : chunks)
    {
        Release(kv.second);
    }

    chunks.clear();
    ClearMeshCache();
    Release(actors);
    Release(ringPrimitive);
    Release(staticBatch);
    glDeleteBuffers(2, instanceBuffers);
    instanceBuffers[0] = instanceBuffers[1] = 0;
    staticDependencies.clear();
    staticGroups.clear();
    staticFreeRanges.clear();
    staticStarts.clear();
    staticCounts.clear();
    staticTail = staticCapacity = 0;
    staticSceneRevision = UINT64_MAX;
    DestroyTargets();

    if (shadowFbo)
    {
        glDeleteFramebuffers(1, &shadowFbo);
    }

    if (shadowDepth)
    {
        glDeleteTextures(1, &shadowDepth);
    }

    if (atlas)
    {
        glDeleteTextures(1, &atlas);
    }
    glDeleteTextures(1, &houseAtlas);
    glDeleteTextures(1, &groundAtlas);
    houseAtlas = groundAtlas = 0;

    if (emptyVao)
    {
        glDeleteVertexArrays(1, &emptyVao);
    }

    if (worldProgram)
    {
        glDeleteProgram(worldProgram);
    }

    if (shadowProgram)
    {
        glDeleteProgram(shadowProgram);
    }

    if (postProgram)
    {
        glDeleteProgram(postProgram);
    }

    if (atmosphereProgram)
    {
        glDeleteProgram(atmosphereProgram);
    }

    if (bloomProgram)
    {
        glDeleteProgram(bloomProgram);
    }

    atmosphereProgram = bloomProgram = 0;
    worldProgram = shadowProgram = postProgram = atlas = shadowFbo = shadowDepth = emptyVao = 0;
}

void Renderer::Zoom(double steps)
{
    if (title)
    {
        return;
    }
    auto* campaign = Campaign();
    if (!std::isfinite(steps) || (campaign && (campaign->dialogOpen || campaign->inventoryOpen ||
                                               campaign->questOpen || campaign->helpOpen)))
    {
        return;
    }
    viewSpan =
        std::clamp(viewSpan * std::pow(.92f, float(std::clamp(steps, -12.0, 12.0))), 8.f, 25.f);
}

void Renderer::Resize(int w, int h)
{
    if (!initialized || w <= 0 || h <= 0)
    {
        return;
    }

    if (width == w && height == h)
    {
        return;
    }

    width = w;
    height = h;

    if (!Targets())
    {
        initialized = false;
        std::cerr << "Resize framebuffer allocation failed\n";
    }
}

void Renderer::Stream()
{
    CpuSample sample(streamMs);
    int cx = int(std::floor(player.x / ChunkSize)), cz = int(std::floor(player.z / ChunkSize));
    auto needed = [&](const std::pair<int, int>& key)
    {
        return std::abs(key.first - cx) <= ChunkRadius && std::abs(key.second - cz) <= ChunkRadius;
    };

    if (cx != streamX || cz != streamZ)
    {
        for (auto it = chunks.begin(); it != chunks.end();)
        {
            if (!needed(it->first))
            {
                CacheMesh(it->first, it->second);
                it = chunks.erase(it);
            }
            else
            {
                ++it;
            }
        }

        streamX = cx;
        streamZ = cz;
    }

    // At most one completed chunk is uploaded in a frame. No OpenGL calls on workers.
    bool uploaded = false;

    for (auto it = pendingChunks.begin(); it != pendingChunks.end();)
    {
        if (it->second.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
        {
            ++it;
            continue;
        }

        if (needed(it->first) && uploaded)
        {
            ++it;
            continue;
        }

        const auto key = it->first;
        auto future = std::move(it->second);
        it = pendingChunks.erase(it);
        ChunkData data = future.get();

        if (needed(key))
        {
            Mesh mesh = Upload(data.vertices);
            mesh.obstacles = std::move(data.obstacles);
            AttachChunkActors(mesh, data, key);
            chunks.emplace(key, std::move(mesh));
            uploaded = true;
            ++generatedChunks;
        }
        else
        {
            ++discardedChunks;
        }
    }

    // Bound in-flight memory and prioritize holes nearest to the player.
    std::vector<std::pair<int, int>> missing;

    for (int z = cz - ChunkRadius; z <= cz + ChunkRadius; ++z)
    {
        for (int x = cx - ChunkRadius; x <= cx + ChunkRadius; ++x)
        {
            const auto key = std::make_pair(x, z);

            if (chunks.count(key) == 0 && pendingChunks.count(key) == 0)
            {
                missing.push_back(key);
            }
        }
    }

    auto distance = [&](const std::pair<int, int>& key)
    {
        float dx = (key.first + .5f) * ChunkSize - player.x,
              dz = (key.second + .5f) * ChunkSize - player.z;

        return dx * dx + dz * dz;
    };
    std::sort(missing.begin(),
              missing.end(),
              [&](const auto& a, const auto& b)
              {
                  return distance(a) < distance(b);
              });

    for (auto key : missing)
    {
        auto cached = meshCache.find(key);
        if (cached != meshCache.end())
        {
            cacheBytes -= size_t(cached->second.mesh.count) * sizeof(Vertex);
            if (auto* root = scene->Find(cached->second.mesh.actor))
            {
                root->active = true;
            }
            chunks.emplace(key, std::move(cached->second.mesh));
            meshCache.erase(cached);
            ++cacheHits;
            continue;
        }
        if (pendingChunks.size() >= MaxChunkJobs)
        {
            continue;
        }

        pendingChunks.emplace(key,
                              std::async(std::launch::async,
                                         [key, map = game ? game->map : nullptr]
                                         {
                                             return map ? map->Build(key.first, key.second)
                                                        : BuildChunk(key.first, key.second);
                                         }));
    }
}

void Renderer::DrainStreaming()
{
    // Blocking is reserved for initial loading and explicit verification, never gameplay.
    auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
    do
    {
        Stream();

        if (chunks.size() == size_t((ChunkRadius * 2 + 1) * (ChunkRadius * 2 + 1)) &&
            pendingChunks.empty())
        {
            return;
        }

        if (std::chrono::steady_clock::now() > deadline)
        {
            throw std::runtime_error("Chunk loading timed out");
        }

        if (!pendingChunks.empty())
        {
            pendingChunks.begin()->second.wait_for(std::chrono::milliseconds(2));
        }
    } while (true);
}

bool Renderer::CanMove(float x, float z) const
{
    const int cx = int(std::floor(x / ChunkSize)), cz = int(std::floor(z / ChunkSize));

    if (game)
    {
        return chunks.count({cx, cz}) != 0 && game->map->CanStand({x, 0, z});
    }
    if (chunks.count({cx, cz}) == 0 || !Walkable(x, z))
    {
        return false;
    }

    // Adjacent chunks can own trunks or rocks protruding into the current chunk.
    for (int dz = -1; dz <= 1; dz++)
    {
        for (int dx = -1; dx <= 1; dx++)
        {
            auto it = chunks.find({cx + dx, cz + dz});

            if (it == chunks.end())
            {
                continue;
            }

            for (const auto& o : it->second.obstacles)
            {
                float ox = x - o.x, oz = z - o.z, r = o.radius + .25f;

                if (ox * ox + oz * oz < r * r)
                {
                    return false;
                }
            }
        }
    }

    return true;
}

void Renderer::Update(float dt, float dx, float dz)
{
    CpuSample sample(updateMs);
    if (game)
    {
        game->performance = {};
    }
    if (!initialized || title)
    {
        return;
    }

    dt = std::clamp(dt, 0.f, .05f);
    clock += dt;
    frameSeconds = frameSeconds * .94f + dt * .06f;

    if (game)
    {
        Pointer(pointerX, pointerY);
        bool wasDead = game->Player().dead;
        game->Update(dt,
                     dx,
                     dz,
                     [&](V3 p)
                     {
                         return CanMove(p.x, p.z);
                     });
        SyncCampaignScene();
        player = game->Player().WorldPosition();
        facing = game->Player().facing;
        moving = game->Player().moving;
        if (moving)
        {
            walkTime += dt;
        }
        if (game->Player().dead)
        {
            actionTime = wasDead ? actionTime + dt : 0;
        }
        try
        {
            Stream();
        }
        catch (const std::exception& e)
        {
            initialized = false;
            std::cerr << "Level streaming failed: " << e.what() << "\n";
        }
        cameraTarget =
            cameraTarget + (player + V3{0, 0, -1} - cameraTarget) * (1 - std::exp(-dt * 4));
        return;
    }
    if (action)
    {
        actionTime += dt;

        if ((action == 1 && actionTime > .6f) || (action == 2 && actionTime > .34f))
        {
            action = 0;
            actionTime = 0;
        }
    }

    moving = false;
    const float length = std::sqrt(dx * dx + dz * dz);

    if (length > .01f && action == 0)
    {
        dx /= length;
        dz /= length;
        facing = Direction(dx, dz);
        float step = dt * 4.f;
        V3 old = player;

        if (CanMove(player.x + dx * step, player.z))
        {
            player.x += dx * step;
        }

        if (CanMove(player.x, player.z + dz * step))
        {
            player.z += dz * step;
        }

        moving = Dot(player - old, player - old) > .0000001f;

        if (moving)
        {
            walkTime += dt;
        }
    }

    player.y = Ground(player.x, player.z);

    try
    {
        Stream();
    }
    catch (const std::exception& e)
    {
        initialized = false;
        std::cerr << "Chunk streaming failed: " << e.what() << "\n";

        return;
    }

    cameraTarget =
        cameraTarget + (V3{player.x, 0, player.z - 1} - cameraTarget) * (1 - std::exp(-dt * 4));
}

void Renderer::Command(unsigned char key)
{
    if (title)
    {
        StartTitleAction(title->Command(key));
        return;
    }
    if (auto* campaign = Campaign())
    {
        if (key == 'q')
        {
            campaign->questOpen = !campaign->questOpen;
            campaign->helpOpen = campaign->inventoryOpen = false;
            CancelInput();
            return;
        }
        if (campaign->questOpen || campaign->helpOpen)
        {
            if (key == 'i')
            {
                campaign->questOpen = campaign->helpOpen = false;
                campaign->inventoryOpen = true;
            }
            CancelInput();
            return;
        }
        if (key == '\t' && !campaign->dialogOpen && !campaign->inventoryOpen)
        {
            campaign->CycleTrackedQuest();
            return;
        }
        if (key == 'i')
        {
            campaign->inventoryOpen = !campaign->inventoryOpen;
            CancelInput();
            return;
        }
        if (key == ' ')
        {
            if (!campaign->dialogOpen && !campaign->inventoryOpen)
            {
                campaign->Player().dashRequested = true;
            }
            return;
        }
        if (campaign->inventoryOpen)
        {
            return;
        }
        if (key == 'e' || key == '\r')
        {
            campaign->Interact();
            SyncCampaignScene();
        }
        if (key == '1' || key == '2')
        {
            campaign->Choose(key - '1');
        }
        return;
    }
    if (game)
    {
        if (key == 'r' || key == 'n')
        {
            try
            {
                ResetLevel(key == 'r' ? game->map->seed
                                      : Hash(int(game->map->seed), int(clock * 1000), 919u));
            }
            catch (const std::exception& e)
            {
                initialized = false;
                std::cerr << e.what() << "\n";
            }
            return;
        }
        if (key == ' ' || key == 'j')
        {
            game->ToggleAutoFire();
            return;
        }
        if (key == 'c')
        {
            showRange = !showRange;
            return;
        }
        if (key == 'k' || key == 'l')
        {
            return;
        }
    }
    switch (key)
    {
        case '+':
        case '=':
            viewSpan = std::max(10.f, viewSpan - 1);
            break;
        case '-':
            viewSpan = std::min(23.f, viewSpan + 1);
            break;
        case 'h':
            bloom = !bloom;
            break;
        case 'v':
            vignette = !vignette;
            break;
        case 'p':
            SetPostComparison(!(fog || blur || bloom || vignette));
            break;
        case '[':
            exposure = std::max(.4f, exposure - .1f);
            break;
        case ']':
            exposure = std::min(2.f, exposure + .1f);
            break;
        case 'f':
            fog = !fog;
            break;
        case 'b':
            blur = !blur;
            break;
        case '\t':
            stats = !stats;
            break;
        case 'g':
            gallery = !gallery;
            break;
        case 'j':
            if (action != 3)
            {
                action = 1;
                actionTime = 0;
            }

            break;
        case 'k':
            if (action != 3)
            {
                action = 2;
                actionTime = 0;
            }

            break;
        case 'l':
            action = 3;
            actionTime = 0;
            break;
        case 'r':
            player = {0, 0, 1};
            cameraTarget = {0, 0, 0};
            facing = 0;
            action = 0;
            actionTime = 0;
            walkTime = 0;
            Stream();
            break;
    }
}

void Renderer::SetPostComparison(bool enabled)
{
    fog = blur = bloom = vignette = enabled;
}

void Renderer::Actors()
{
    if (!game)
    {
        auto* actor = dynamic_cast<SpriteActor*>(scene->Find(previewPlayer));
        if (actor)
        {
            actor->position = player;
            actor->facing = facing;
            actor->frame = moving ? 2 + int(walkTime * 9) % 4 : int(clock * 1.5f) % 2;
            if (action == 1)
            {
                actor->frame = 6 + std::min(3, int(actionTime / .15f));
            }
            if (action == 2)
            {
                actor->frame = 10 + std::min(1, int(actionTime / .17f));
            }
            if (action == 3)
            {
                actor->frame = 12 + std::min(3, int(actionTime / .22f));
            }
            actor->tint = {1.1f, 1.03f, .93f};
        }
        for (auto& npc : scene->Query<NpcActor>())
        {
            npc.Animate(clock,
                        [&](V3 p)
                        {
                            return CanMove(p.x, p.z);
                        });
            auto p = npc.WorldPosition();
            npc.visible = chunks.count({int(std::floor(p.x / ChunkSize)),
                                        int(std::floor(p.z / ChunkSize))}) != 0;
        }
    }
    if (modelBatch)
    {
        modelBatch->Begin();
    }
    frameInstances.clear();
    spriteInstances.clear();
    ringInstances.clear();
    FrameContext frame{clock, showRange, game && game->cleared};
    for (const auto& actor : scene->Query<GeometryActor>())
    {
        M4 world = actor.WorldMatrix();
        const V3 position = TransformPoint(world, {});
        if (!scene->Visible(actor.Id()) ||
            (Campaign() && Dot(position - player, position - player) > 90 * 90))
        {
            continue;
        }
        const auto* point = dynamic_cast<const CampaignPoint*>(&actor);
        if (point && point->kind == 9 && Campaign() && !Campaign()->InvasionLighting())
        {
            continue;
        }
        bool modeled = modelBatch && GatherModel(actor);
        size_t first = frameInstances.size();
        actor.Gather(frameInstances, frame);
        for (size_t i = first; i < frameInstances.size(); ++i)
        {
            auto& instance = frameInstances[i];
            if (modeled && instance.parameters[3] == 0)
            {
                continue;
            }
            instance.model = Multiply(world, instance.model);
            (instance.parameters[3] == 0 ? spriteInstances : ringInstances).push_back(instance);
        }
    }
    if (modelBatch)
    {
        modelUploadBytes = modelBatch->Upload();
        instanceUploadBytes += modelUploadBytes;
    }
    UploadInstances(actors, instanceBuffers[0], spriteInstances);
    UploadInstances(ringPrimitive, instanceBuffers[1], ringInstances);
}

void Renderer::UniformMatrix(GLuint p, const char* name, const M4& m)
{
    glUniformMatrix4fv(glGetUniformLocation(p, name), 1, GL_FALSE, m.v);
}

bool Renderer::OccludesPlayer(const M4& transform, V3 low, V3 high) const
{
    if (!game || high.y - low.y < .5f)
    {
        return false;
    }
    V3 pivot = TransformPoint(transform, (low + high) * .5f);
    V3 delta = pivot - player;
    if (Dot(delta, delta) > 24.f * 24.f)
    {
        return false;
    }
    M4 inverse = InverseAffine(transform);
    V3 axis = TransformPoint(inverse, {0, 25, 31}) - TransformPoint(inverse, {});
    for (float y : {.45f, 1.25f, 1.9f})
    {
        V3 eye = player + V3{0, y, 0};
        V3 origin = TransformPoint(inverse, eye);
        float start = .01f, end = .55f;
        auto meets = [&](float p, float d, float a, float b)
        {
            if (std::abs(d) < .00001f)
            {
                return p >= a && p <= b;
            }
            float from = (a - p) / d, to = (b - p) / d;
            start = std::max(start, std::min(from, to));
            end = std::min(end, std::max(from, to));
            return start <= end;
        };
        if (meets(origin.x, axis.x, low.x, high.x) && meets(origin.y, axis.y, low.y, high.y) &&
            meets(origin.z, axis.z, low.z, high.z))
        {
            return true;
        }
    }
    return false;
}

void Renderer::CollectOcclusionRanges(GLuint program)
{
    // Ranges mirror the order in PrepareStaticBatch. The same pooled vertices are retained.
    std::array<GLint, MaxOccluders * 2> ranges{};
    fadeCount = 0;
    for (const auto& dependency : staticDependencies)
    {
        if (size_t(fadeCount) == MaxOccluders)
        {
            break;
        }
        const auto& mesh = *dependency.actor;
        if (!dependency.visible || !mesh.canOcclude ||
            !OccludesPlayer(mesh.WorldMatrix(), mesh.minimum, mesh.maximum))
        {
            continue;
        }
        size_t offset = staticGroups.at(mesh.buffer).first + dependency.batchOffset;
        ranges[fadeCount * 2] = GLint(offset);
        ranges[fadeCount * 2 + 1] = GLint(offset + mesh.count);
        fadeStarts[fadeCount] = GLint(offset);
        fadeCounts[fadeCount] = GLsizei(mesh.count);
        ++fadeCount;
    }
    IntUniform(program, "u_FadeCount", fadeCount);
    if (fadeCount)
    {
        glUniform2iv(glGetUniformLocation(program, "u_FadeRanges[0]"), fadeCount, ranges.data());
    }
}

void Renderer::DrawTranslucentWorld()
{
    bool models = modelBatch && modelBatch->HasTranslucent();
    if (!fadeCount && !models)
    {
        return;
    }
    auto submit = [&](int pass)
    {
        if (fadeCount)
        {
            glUseProgram(worldProgram);
            IntUniform(worldProgram, "u_FadePass", pass);
            glBindVertexArray(staticBatch.vao);
            glMultiDrawArrays(GL_TRIANGLES, fadeStarts.data(), fadeCounts.data(), fadeCount);
            ++drawCalls;
            IntUniform(worldProgram, "u_FadePass", 0);
        }
        if (models)
        {
            glUseProgram(modelProgram);
            IntUniform(modelProgram, "u_FadePass", pass);
            auto calls = modelBatch->Draw(modelProgram, LowPolyBatch::Part::Translucent);
            drawCalls += calls;
            modelCalls += calls;
            IntUniform(modelProgram, "u_FadePass", 0);
        }
    };

    // Resolve the front surface first. Each pixel blends once even through a multi-sided roof.
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    submit(2);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_FALSE);
    glDepthFunc(GL_EQUAL);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    submit(1);
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LESS);
}

void Renderer::DrawMeshes(GLuint program)
{
    UniformMatrix(program, "u_Model", IdentityMatrix());
    IntUniform(program, "u_Instanced", 0);
    if (staticBatch.count)
    {
        glBindVertexArray(staticBatch.vao);
        ++drawCalls;
        glMultiDrawArrays(
            GL_TRIANGLES, staticStarts.data(), staticCounts.data(), GLsizei(staticCounts.size()));
    }
    IntUniform(program, "u_Instanced", 1);
    auto submit = [&](const Mesh& mesh, size_t count)
    {
        if (count == 0)
        {
            return;
        }
        glBindVertexArray(mesh.vao);
        ++drawCalls;
        glDrawArraysInstanced(GL_TRIANGLES, 0, mesh.count, GLsizei(count));
    };
    submit(actors, spriteInstances.size());
    submit(ringPrimitive, ringInstances.size());
    IntUniform(program, "u_Instanced", 0);
}

void Renderer::DrawArrays(GLenum mode, GLint first, GLsizei count)
{
    ++drawCalls;
    glDrawArrays(mode, first, count);
}

void Renderer::Draw()
{
    drawCalls = uiCalls = modelCalls = modelUploadBytes = 0;

    if (!initialized)
    {
        return;
    }

    if (title)
    {
        uiCalls = drawCalls = title->Draw(*ui, width, height);
        return;
    }

    const auto prepareStart = std::chrono::steady_clock::now();
    instanceUploadBytes = staticUploadBytes = staticCopyBytes = 0;
    {
        CpuSample sample(staticPrepareMs);
        PrepareStaticBatch();
    }
    {
        CpuSample sample(instancesMs);
        Actors();
    }
    prepareMs =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - prepareStart)
            .count();
    V3 eye = cameraTarget + V3{0, 25, 31};
    M4 view = LookAt(eye, cameraTarget);
    float span = viewSpan, aspect = float(width) / height;
    M4 vp = Multiply(Ortho(-span * aspect, span * aspect, -span, span, .1f, 140), view);
    currentVP = vp;
    M4 light = Multiply(Ortho(-44, 44, -44, 44, 1, 130),
                        LookAt(cameraTarget + V3{-35, 55, 27}, cameraTarget));
    glDisable(GL_FRAMEBUFFER_SRGB);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LESS);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, atlas);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D_ARRAY, groundAtlas);
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, houseAtlas);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo);
    glViewport(0, 0, 2048, 2048);
    glClear(GL_DEPTH_BUFFER_BIT);
    glUseProgram(shadowProgram);
    UniformMatrix(shadowProgram, "u_ViewProjection", light);
    UniformMatrix(shadowProgram, "u_LightProjection", light);
    glUniform1f(glGetUniformLocation(shadowProgram, "u_Time"), clock);
    IntUniform(shadowProgram, "u_Atlas", 0);
    IntUniform(shadowProgram, "u_HouseAtlas", 3);
    DrawMeshes(shadowProgram);
    if (modelBatch)
    {
        glUseProgram(modelShadowProgram);
        UniformMatrix(modelShadowProgram, "u_ViewProjection", light);
        UniformMatrix(modelShadowProgram, "u_LightProjection", light);
        const auto calls = modelBatch->Draw(modelShadowProgram);
        drawCalls += calls;
        modelCalls += calls;
    }
    shadowCalls = drawCalls;
    glBindFramebuffer(GL_FRAMEBUFFER, sceneFbo);
    glViewport(0, 0, width, height);
    glClearColor(.175f, .215f, .205f, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glUseProgram(worldProgram);
    UniformMatrix(worldProgram, "u_ViewProjection", vp);
    UniformMatrix(worldProgram, "u_LightProjection", light);
    glUniform1f(glGetUniformLocation(worldProgram, "u_Time"), clock);
    IntUniform(worldProgram, "u_Atlas", 0);
    IntUniform(worldProgram, "u_GroundAtlas", 2);
    IntUniform(worldProgram, "u_HouseAtlas", 3);
    std::array<float, RegionCount * 2> centers{};
    for (int r = 0; r < RegionCount; ++r)
    {
        V3 center = TownPosition(r);
        centers[r * 2] = center.x;
        centers[r * 2 + 1] = center.z;
    }
    glUniform2fv(
        glGetUniformLocation(worldProgram, "u_TownCenters[0]"), RegionCount, centers.data());
    CollectOcclusionRanges(worldProgram);
    IntUniform(worldProgram, "u_ShadowMap", 1);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, shadowDepth);
    DrawMeshes(worldProgram);
    if (modelBatch)
    {
        glUseProgram(modelProgram);
        UniformMatrix(modelProgram, "u_ViewProjection", vp);
        UniformMatrix(modelProgram, "u_LightProjection", light);
        glUniform1f(glGetUniformLocation(modelProgram, "u_Time"), clock);
        IntUniform(modelProgram, "u_ShadowMap", 1);
        IntUniform(modelProgram, "u_Atlas", 0);
        IntUniform(modelProgram, "u_HouseAtlas", 3);
        IntUniform(modelProgram, "u_GroundAtlas", 2);
        const auto calls = modelBatch->Draw(modelProgram, LowPolyBatch::Part::Opaque);
        drawCalls += calls;
        modelCalls += calls;
    }
    DrawTranslucentWorld();
    worldCalls = drawCalls - shadowCalls;
    glDisable(GL_DEPTH_TEST);
    glBindVertexArray(emptyVao);
    // Render-result atmosphere pass: reconstruct world positions from orthographic depth.
    glBindFramebuffer(GL_FRAMEBUFFER, atmosphereFbo);
    glUseProgram(atmosphereProgram);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, sceneColor);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, sceneDepth);
    IntUniform(atmosphereProgram, "u_Scene", 0);
    IntUniform(atmosphereProgram, "u_Depth", 1);
    IntUniform(atmosphereProgram, "u_Fog", fog);
    V3 forward = Unit(cameraTarget - eye), up = Cross({1, 0, 0}, forward);
    auto vec3Uniform = [](GLuint p, const char* key, V3 v)
    {
        glUniform3f(glGetUniformLocation(p, key), v.x, v.y, v.z);
    };
    vec3Uniform(atmosphereProgram, "u_Eye", eye);
    vec3Uniform(atmosphereProgram, "u_Forward", forward);
    vec3Uniform(atmosphereProgram, "u_Up", up);
    glUniform2f(glGetUniformLocation(atmosphereProgram, "u_HalfExtent"), span * aspect, span);
    glUniform1f(glGetUniformLocation(atmosphereProgram, "u_Time"), clock);
    DrawArrays(GL_TRIANGLES, 0, 3);
    // Extract unclipped highlights and blur at half resolution, using distinct read/write targets.
    if (bloom)
    {
        glViewport(0, 0, bloomWidth, bloomHeight);
        glUseProgram(bloomProgram);
        IntUniform(bloomProgram, "u_Source", 0);
        glBindFramebuffer(GL_FRAMEBUFFER, bloomFbo[0]);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, atmosphereColor);
        IntUniform(bloomProgram, "u_Mode", 0);
        glUniform2f(glGetUniformLocation(bloomProgram, "u_Texel"), 1.f / width, 1.f / height);
        DrawArrays(GL_TRIANGLES, 0, 3);

        for (int pass = 0; pass < 6; pass++)
        {
            int source = pass % 2, destination = 1 - source;
            glBindFramebuffer(GL_FRAMEBUFFER, bloomFbo[destination]);
            glBindTexture(GL_TEXTURE_2D, bloomColor[source]);
            IntUniform(bloomProgram, "u_Mode", pass % 2 ? 2 : 1);
            glUniform2f(
                glGetUniformLocation(bloomProgram, "u_Texel"), 1.f / bloomWidth, 1.f / bloomHeight);
            DrawArrays(GL_TRIANGLES, 0, 3);
        }
    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, width, height);
    glUseProgram(postProgram);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, atmosphereColor);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, sceneDepth);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, bloomColor[0]);
    IntUniform(postProgram, "u_Scene", 0);
    IntUniform(postProgram, "u_Depth", 1);
    IntUniform(postProgram, "u_Blur", blur);
    IntUniform(postProgram, "u_Bloom", 2);
    IntUniform(postProgram, "u_BloomOn", bloom);
    IntUniform(postProgram, "u_Vignette", vignette);
    bool invasion = Campaign() && Campaign()->InvasionLighting();
    glUniform1f(glGetUniformLocation(postProgram, "u_Exposure"), exposure);
    IntUniform(postProgram, "u_Invasion", invasion);
    V3 focus = player + V3{0, 1, 0};
    float focusX = vp.v[0] * focus.x + vp.v[4] * focus.y + vp.v[8] * focus.z + vp.v[12];
    float focusY = vp.v[1] * focus.x + vp.v[5] * focus.y + vp.v[9] * focus.z + vp.v[13];
    glUniform2f(
        glGetUniformLocation(postProgram, "u_FocusUV"), focusX * .5f + .5f, focusY * .5f + .5f);
    glUniform1f(glGetUniformLocation(postProgram, "u_FocusDepth"), Dot(focus - eye, forward));
    glUniform2f(glGetUniformLocation(postProgram, "u_Resolution"), float(width), float(height));
    glBindVertexArray(emptyVao);
    DrawArrays(GL_TRIANGLES, 0, 3);
    {
        CpuSample sample(uiMs);
        Overlay();
    }
    if (frameLog)
    {
        auto finished = std::chrono::steady_clock::now();
        double renderMs =
            std::chrono::duration<double, std::milli>(finished - prepareStart).count();
        double monotonicMs =
            std::chrono::duration<double, std::milli>(finished.time_since_epoch()).count();
        size_t sourceBytes = cacheBytes;
        for (const auto& entry : chunks)
        {
            sourceBytes += size_t(entry.second.count) * sizeof(Vertex);
        }
        frameLog << ++profileFrame << ',' << clock << ',' << drawCalls << ',' << shadowCalls << ','
                 << worldCalls << ',' << drawCalls - shadowCalls - worldCalls - uiCalls << ','
                 << spriteInstances.size() << ',' << ringInstances.size() << ','
                 << instanceUploadBytes << ',' << staticUploadBytes << ',' << batchRebuilds << ','
                 << staticBatch.count << ',' << prepareMs << ',' << renderMs << ',' << std::fixed
                 << monotonicMs << ',' << generatedChunks << ',' << cacheHits << ',' << sourceBytes
                 << ',' << size_t(staticBatch.count) * sizeof(Vertex) << ',' << width << ','
                 << height << ',' << bloom << ',' << (game ? game->map->seed : 0) << ',' << fog
                 << ',' << blur << ',' << vignette << ',' << exposure << ',' << uiCalls << ','
                 << (Campaign() ? Campaign()->Region() : -1) << ','
                 << (Campaign() ? Campaign()->instance : -1) << ','
                 << (Campaign() ? Campaign()->mainStage[Campaign()->Region()] : -1) << ','
                 << (Campaign() ? Campaign()->hope : 0) << ','
                 << (Campaign() ? Campaign()->aiTicks : 0) << ','
                 << (Campaign() ? Campaign()->aiMilliseconds : 0) << ','
                 << (Campaign() ? Campaign()->aiCandidates : 0) << ','
                 << (game ? game->Player().stamina : 0) << ','
                 << (game ? game->Player().inventory.Count() : 0) << ',' << updateMs << ','
                 << streamMs << ',' << (game ? game->performance.flowMs : 0) << ','
                 << (game ? game->performance.projectilesMs : 0) << ','
                 << (game ? game->performance.enemiesMs : 0) << ','
                 << (game ? game->performance.residentsMs : 0) << ',' << staticPrepareMs << ','
                 << instancesMs << ',' << uiMs << ',' << monitorMs << ',' << previousPresentMs
                 << ',' << previousSwapMs << ',' << staticCopyBytes << ','
                 << staticCapacity * sizeof(Vertex) << ',' << staticGroups.size() << ','
                 << (modelBatch ? modelBatch->InstanceCount() : 0) << ',' << modelCalls << ','
                 << modelUploadBytes << '\n';
        if (profileFrame % 60 == 0)
        {
            frameLog.flush();
        }
    }
}

void Renderer::Overlay()
{
    if (Campaign())
    {
        CampaignOverlay();
        return;
    }
    glUseProgram(0);
    glBindVertexArray(0);
    glActiveTexture(GL_TEXTURE1);
    glDisable(GL_TEXTURE_2D);
    glActiveTexture(GL_TEXTURE0);
    glDisable(GL_TEXTURE_2D);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, width, height, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    if (game)
    {
        LevelOverlay();
        glDisable(GL_BLEND);
        return;
    }
    Panel(26, 25, 345, 92, .82f);
    glColor4f(.80f, .66f, .40f, 1);
    Text(44, 48, "T H E   L A S T   L A N T E R N");
    glColor4f(.94f, .91f, .80f, 1);
    Text(44, 77, "JAEUL  /  THE FIRST LIGHT", 18);
    glColor4f(.61f, .68f, .59f, 1);
    Text(44, 99, "A village at the edge of the old kingdom");
    Panel(float(width) - 275, 25, 249, 59, .76f);
    glColor4f(.85f, .82f, .69f, 1);
    Text(float(width) - 257, 49, "DUSK  /  EARLY AUTUMN");
    glColor4f(.58f, .67f, .58f, 1);
    Text(float(width) - 257, 68, "HDR / ATMOSPHERE STUDY  02");
    Panel(26, float(height) - 83, float(width) - 52, 58, .82f);
    glColor4f(.84f, .85f, .76f, 1);
    Text(44,
         float(height) - 60,
         "WASD / ARROWS  Move     J  Attack     K  Hit     L  Fall     R  Reset     G  Sprites     "
         "+/-  Zoom");
    glColor4f(.64f, .70f, .61f, 1);
    Text(44,
         float(height) - 40,
         "F  Fog    B  Blur    H  Bloom    V  Vignette    [ / ]  Exposure    P  Effects on/off    "
         "TAB  Stats    ESC  Exit");

    if (action == 3)
    {
        Panel(float(width) / 2 - 165, float(height) - 118, 330, 36, .85f);
        glColor4f(.91f, .77f, .55f, 1);
        Text(float(width) / 2 - 146, float(height) - 95, "Animation preview only - R to return");
    }

    if (stats)
    {
        std::ostringstream s;
        s << "Chunks " << chunks.size() << " / jobs " << pendingChunks.size() << " | pos "
          << int(player.x) << ", " << int(player.z) << " | "
          << int(1 / std::max(.001f, frameSeconds)) << " fps";
        Panel(26, 130, 460, 101, .86f);
        glColor4f(.79f, .85f, .72f, 1);
        Text(44, 151, s.str());
        Text(44,
             173,
             std::string("Fog ") + (fog ? "ON" : "OFF") + " | Focus " + (blur ? "ON" : "OFF") +
                 " | Generated placeholder sprites");
        Text(44, 195, "Async CPU generation / max 1 GPU upload per frame");
        std::ostringstream fx;
        fx << "HDR 16F | Bloom " << (bloom ? "ON" : "OFF") << " | Vignette "
           << (vignette ? "ON" : "OFF") << " | Exposure " << exposure;
        Text(44, 217, fx.str());
    }

    if (gallery)
    {
        float gx = float(width) / 2 - 320, gy = float(height) / 2 - 240;
        Panel(gx, gy, 640, 480, .96f);
        glColor4f(.88f, .80f, .60f, 1);
        Text(gx + 20, gy + 28, "EYE-LEVEL SPRITES / 8 DIRECTIONS / MOTION STUDY");
        const int frames[] = {int(clock) % 2,
                              2 + int(clock * 8) % 4,
                              6 + int(clock * 6) % 4,
                              10 + int(clock * 6) % 2,
                              12 + int(clock * 4) % 4};
        const char* labels[] = {"IDLE", "WALK", "ATTACK", "HIT", "FALL"};
        const char* dirs[] = {"S", "SE", "E", "NE", "N", "NW", "W", "SW"};

        for (int d = 0; d < 8; d++)
        {
            glColor4f(.7f, .75f, .64f, 1);
            Text(gx + 95 + d * 64, gy + 50, dirs[d]);
        }

        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, atlas);
        glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);

        for (int row = 0; row < 5; row++)
        {
            for (int d = 0; d < 8; d++)
            {
                float x = gx + 78 + d * 64, y = gy + 58 + row * 77,
                      u0 = (d * SpriteWidth + .5f) / float(SpriteWidth * SpriteColumns),
                      u1 = ((d + 1) * SpriteWidth - .5f) / float(SpriteWidth * SpriteColumns),
                      v0 = (frames[row] * SpriteHeight + .5f) / float(SpriteHeight * SpriteRows),
                      v1 = ((frames[row] + 1) * SpriteHeight - .5f) /
                           float(SpriteHeight * SpriteRows);
                glColor4f(1, 1, 1, 1);
                glBegin(GL_QUADS);
                glTexCoord2f(u0, v0);
                glVertex2f(x, y);
                glTexCoord2f(u1, v0);
                glVertex2f(x + 48, y);
                glTexCoord2f(u1, v1);
                glVertex2f(x + 48, y + 72);
                glTexCoord2f(u0, v1);
                glVertex2f(x, y + 72);
                glEnd();
            }
        }

        glDisable(GL_TEXTURE_2D);

        for (int row = 0; row < 5; row++)
        {
            glColor4f(.75f, .77f, .65f, 1);
            Text(gx + 14, gy + 96 + row * 77, labels[row]);
        }

        glColor4f(.65f, .7f, .6f, 1);
        Text(gx + 20, gy + 463, "Temporary procedural artwork / G to close");
    }

    glDisable(GL_BLEND);
}

bool Renderer::Capture(const std::string& filename)
{
    int stride = (width * 3 + 3) & ~3;
    std::vector<unsigned char> data(size_t(stride) * height);
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, width, height, GL_BGR, GL_UNSIGNED_BYTE, data.data());
    BITMAPFILEHEADER fh = {};
    BITMAPINFOHEADER ih = {};
    fh.bfType = 0x4d42;
    fh.bfOffBits = sizeof(fh) + sizeof(ih);
    fh.bfSize = DWORD(fh.bfOffBits + data.size());
    ih.biSize = sizeof(ih);
    ih.biWidth = width;
    ih.biHeight = height;
    ih.biPlanes = 1;
    ih.biBitCount = 24;
    ih.biSizeImage = DWORD(data.size());
    std::ofstream out(filename, std::ios::binary);
    out.write(reinterpret_cast<char*>(&fh), sizeof(fh));
    out.write(reinterpret_cast<char*>(&ih), sizeof(ih));
    out.write(reinterpret_cast<char*>(data.data()), data.size());

    return bool(out) && glGetError() == GL_NO_ERROR;
}

bool Renderer::SelfTest()
{
    auto require = [](bool ok, const char* message)
    {
        if (!ok)
        {
            throw std::runtime_error(message);
        }
    };

    try
    {
        const float dirs[8][2] = {
            {0, 1}, {1, 1}, {1, 0}, {1, -1}, {0, -1}, {-1, -1}, {-1, 0}, {-1, 1}};

        for (int i = 0; i < 8; i++)
        {
            require(Direction(dirs[i][0], dirs[i][1]) == i, "Eight direction mapping");
        }

        require(!Walkable(-10, -5), "House collision");
        require(!Walkable(5, 8), "River collision");
        require(Walkable(0, 8), "Bridge crossing");
        require(Ground(0, 8) > .6f, "Bridge elevation");
        Geometry a = BuildChunk(-2, 1).vertices, b = BuildChunk(-2, 1).vertices;
        require(a.size() == b.size() &&
                    std::memcmp(a.data(), b.data(), a.size() * sizeof(Vertex)) == 0,
                "Deterministic negative-coordinate chunk");
        auto village = BuildChunk(0, -1);
        size_t roofVertices = 0;

        for (const auto& v : village.vertices)
        {
            if (v.material == 3)
            {
                require(v.n.y > 0, "Roof lighting normal");
                ++roofVertices;
            }
        }

        require(roofVertices > 0, "Roof geometry exists");
        size_t obstacles = 0;

        for (const auto& kv : chunks)
        {
            for (const auto& o : kv.second.obstacles)
            {
                require(!CanMove(o.x, o.z), "Generated prop collision");
                ++obstacles;
            }
        }

        require(obstacles > 100, "Collision test covers generated props");
        require(!CanMove(5, 1), "Noticeboard collision");
        require(!CanMove(1000, 1000), "Unloaded terrain blocks entry");
        Command('r');
        Update(.05f, 1, 0);
        float straight = std::sqrt(Dot(player - V3{0, 0, 1}, player - V3{0, 0, 1}));
        Command('r');
        Update(.05f, 1, 1);
        float diagonal = std::sqrt(Dot(player - V3{0, 0, 1}, player - V3{0, 0, 1}));
        require(std::abs(straight - diagonal) < .001f, "Normalized diagonal movement");

        for (int x : {-33, 33, 0})
        {
            player = {float(x), 0, 0};
            DrainStreaming();
            require(chunks.size() == 49, "Bounded resident chunk count");
        }

        // Launch requests at a distant point then leave immediately; stale jobs must
        // finish without replacing current chunks or growing the worker count.
        player = {300, 0, 300};
        Stream();
        require(pendingChunks.size() <= MaxChunkJobs, "Bounded jobs");
        require(!CanMove(300, 300), "Pending terrain blocks entry");
        player = {-300, 0, -300};
        Stream();
        player = {0, 0, 1};
        DrainStreaming();
        require(chunks.size() == 49 && pendingChunks.empty(), "Stale request recovery");
        require(discardedChunks > 0, "Obsolete CPU results discarded");
        // Render while actually crossing multiple boundaries; include GPU completion
        // in timing, but do not mistake this local benchmark for a minimum spec.
        player = {0, 0, 13};
        cameraTarget = {0, 0, 12};
        DrainStreaming();
        std::vector<double> frameTimes;
        frameTimes.reserve(200);

        for (int i = 0; i < 200; i++)
        {
            auto start = std::chrono::steady_clock::now();
            size_t before = generatedChunks;
            Update(.05f, 0, 1);
            Draw();
            glFinish();
            require(generatedChunks - before <= 1, "Per-frame upload budget");
            require(pendingChunks.size() <= MaxChunkJobs && chunks.size() <= 49,
                    "Streaming memory bound");
            require(initialized && glGetError() == GL_NO_ERROR, "Streaming render frame");
            frameTimes.push_back(
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start)
                    .count());
        }

        require(player.z > 52.f, "Continuous collision-safe travel");
        std::sort(frameTimes.begin(), frameTimes.end());
        std::cout << "STREAM BENCHMARK (200 frames, 1600x900): median " << frameTimes[100]
                  << " ms, p95 " << frameTimes[190] << " ms, max " << frameTimes.back() << " ms\n";
        Command('r');
        DrainStreaming();
        int ow = width, oh = height;
        Resize(801, 601);
        Draw();
        require(glGetError() == GL_NO_ERROR, "Resize render");
        Resize(ow, oh);

        for (unsigned char c : {'j', 'k', 'l', 'r', 'f', 'b', 'g'})
        {
            Command(c);
            Update(.05f, 0, 0);
            Draw();
            require(glGetError() == GL_NO_ERROR, "Animation and effect render");
        }

        Command('f');
        Command('b');
        Command('g');
        Command('r');
        clock = 2.3f;
        Draw();
        // Verify actual rendered values, not only successful shader compilation.
        GLint format = 0;
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, sceneColor);
        glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_INTERNAL_FORMAT, &format);
        require(format == GL_RGBA16F, "Floating-point HDR target");
        std::vector<float> hdr(size_t(width) * height * 4);
        glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_FLOAT, hdr.data());
        float peak = 0;

        for (size_t i = 0; i < hdr.size(); i++)
        {
            require(std::isfinite(hdr[i]) && hdr[i] >= 0, "Finite HDR pixels");

            if (i % 4 != 3)
            {
                peak = std::max(peak, hdr[i]);
            }
        }

        require(peak > 2.f, "Unclipped emissive HDR highlights");
        auto pixels = [&]()
        {
            Draw();
            std::vector<unsigned char> rgb(size_t(width) * height * 3);
            glPixelStorei(GL_PACK_ALIGNMENT, 1);
            glReadBuffer(GL_BACK);
            glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, rgb.data());
            glPixelStorei(GL_PACK_ALIGNMENT, 4);

            return rgb;
        };
        SetPostComparison(true);
        auto reference = pixels();

        for (unsigned char key : {'f', 'b', 'h', 'v'})
        {
            Command(key);
            auto changed = pixels();
            double diff = 0, centerDiff = 0, edgeDiff = 0;
            size_t centerN = 0, edgeN = 0;

            for (int y = 0; y < height; y++)
            {
                for (int x = 0; x < width; x++)
                {
                    float nx = (float(x) / width - .5f) * 2, ny = (float(y) / height - .5f) * 2;
                    float radius = std::sqrt(nx * nx + ny * ny);

                    for (int c = 0; c < 3; c++)
                    {
                        size_t i = (size_t(y) * width + x) * 3 + c;
                        double d = std::abs(int(reference[i]) - int(changed[i]));
                        diff += d;

                        if (radius < .09f)
                        {
                            centerDiff += d;
                            ++centerN;
                        }

                        if (radius > .85f)
                        {
                            edgeDiff += d;
                            ++edgeN;
                        }
                    }
                }
            }

            require(diff / reference.size() > .001, "Post effect changes rendered pixels");

            if (key == 'f' || key == 'b')
            {
                require(centerDiff / std::max(size_t(1), centerN) <
                            edgeDiff / std::max(size_t(1), edgeN),
                        "Player center remains clearer than edge");
            }

            std::cout << "POST EFFECT " << key << ": mean pixel delta " << diff / reference.size()
                      << "\n";
            Command(key);
        }

        exposure = .6f;
        auto darker = pixels();
        double luminanceDelta = 0;

        for (size_t i = 0; i < reference.size(); i++)
        {
            luminanceDelta += int(reference[i]) - int(darker[i]);
        }

        require(luminanceDelta > 0, "Exposure decreases output brightness");
        exposure = 1.f;
        Resize(1, 1);
        Draw();
        require(bloomWidth == 1 && bloomHeight == 1 && glGetError() == GL_NO_ERROR,
                "Minimum post target size");
        Resize(ow, oh);
        SetPostComparison(true);
        Draw();
        std::cout << "HDR POST TEST PASS: peak " << peak
                  << ", independent fog/blur/bloom/vignette, focus protection, exposure, 1x1 and "
                     "odd resize\n";
        require(glGetError() == GL_NO_ERROR, "Final OpenGL state");
        std::cout << "SELFTEST PASS: directions, prop collision, bridge height, deterministic "
                     "chunks, roof normals, movement, async streaming, cancellation, resize, "
                     "effects, animation, GL errors\n";

        return true;
    }
    catch (const std::exception& e)
    {
        std::cerr << "SELFTEST FAIL: " << e.what() << "\n";

        return false;
    }
}

bool Renderer::ShutdownTest()
{
    try
    {
        if (!CacheTest())
        {
            throw std::runtime_error("Mesh cache verification failed");
        }
        player = {500, 0, 500};
        Stream();

        if (pendingChunks.empty())
        {
            throw std::runtime_error("No worker available for shutdown check");
        }

        Shutdown();

        if (!pendingChunks.empty() || !chunks.empty() || !meshCache.empty() || cacheBytes != 0 ||
            glGetError() != GL_NO_ERROR)
        {
            throw std::runtime_error("Incomplete shutdown");
        }

        std::cout << "SHUTDOWN TEST PASS: outstanding CPU jobs joined, GPU resources released\n";

        return true;
    }
    catch (const std::exception& e)
    {
        std::cerr << "SHUTDOWN TEST FAIL: " << e.what() << "\n";

        return false;
    }
}

void Renderer::ResetLevel(uint32_t seed)
{
    // Retire workers before replacing their map; stale geometry must not enter the next run.
    for (auto& entry : pendingChunks)
    {
        entry.second.get();
    }
    pendingChunks.clear();
    const bool sameMap = game && game->map->seed == seed;
    for (auto& entry : chunks)
    {
        if (sameMap)
        {
            CacheMesh(entry.first, entry.second);
        }
        else
        {
            Release(entry.second);
        }
    }
    if (!sameMap)
    {
        ClearMeshCache();
    }
    chunks.clear();
    game->Reset(seed);
    player = game->Player().WorldPosition();
    cameraTarget = player + V3{0, 0, -1};
    action = 0;
    actionTime = walkTime = 0;
    facing = game->Player().facing;
    streamX = streamZ = 999999;
    DrainStreaming();
}

void Renderer::LevelOverlay()
{
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, 1600, 900, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    auto rect = [](float x, float y, float w, float h, V3 c)
    {
        glColor4f(c.x, c.y, c.z, 1);
        glBegin(GL_QUADS);
        glVertex2f(x, y);
        glVertex2f(x + w, y);
        glVertex2f(x + w, y + h);
        glVertex2f(x, y + h);
        glEnd();
    };
    auto bar = [&](float x, float y, float w, float h, float value, V3 color)
    {
        rect(x, y, w, h, {.12f, .15f, .14f});
        rect(x, y, w * std::clamp(value, 0.f, 1.f), h, color);
    };
    auto label = [this](float x, float y, const std::string& s, V3 c = V3{.84f, .85f, .75f})
    {
        glColor4f(c.x, c.y, c.z, 1);
        Text(x, y, s);
    };
    auto screen = [&](V3 p)
    {
        const auto& m = currentVP.v;
        return V3{(m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12] + 1) * 800,
                  (1 - m[1] * p.x - m[5] * p.y - m[9] * p.z - m[13]) * 450,
                  0};
    };
    for (const auto& e : game->Enemies())
    {
        if (e.boss || e.hp >= e.maxHp)
        {
            continue;
        }
        auto p = screen(e.WorldPosition() + V3{0, 2.8f, 0});
        bar(p.x - 19, p.y, 38, 4, e.hp / e.maxHp, {.75f, .32f, .28f});
    }
    Panel(26, 25, 370, 171, .89f);
    label(44, 49, "T H E   L A S T   L A N T E R N", {.84f, .68f, .40f});
    glColor4f(.96f, .90f, .72f, 1);
    Text(44, 77, "01 / THE ASHEN GROVE", 18);
    label(44,
          101,
          "LEVEL " + std::to_string(game->Player().level) + "     LANTERN +" +
              std::to_string(game->Player().weapon));
    bar(44, 114, 330, 11, game->Player().hp / game->MaxHp(), {.65f, .30f, .28f});
    label(44,
          142,
          "HP " + std::to_string(int(game->Player().hp)) + " / " +
              std::to_string(int(game->MaxHp())));
    label(218,
          142,
          "XP " + std::to_string(game->Player().xp) + " / " + std::to_string(game->NextXp()),
          {.49f, .79f, .81f});
    bar(44, 151, 330, 5, float(game->Player().xp) / game->NextXp(), {.35f, .69f, .73f});
    std::ostringstream numbers;
    numbers.precision(2);
    numbers << std::fixed;
    numbers << "DMG " << int(game->Damage()) << "   INTERVAL " << game->ShotInterval()
            << "s   RANGE 10m";
    label(44, 179, numbers.str());
    Panel(26, 210, 370, 97, .87f);
    label(44,
          234,
          "FARM THE SHADES  " + std::to_string(std::min(12, game->kills)) + " / 12",
          {.88f, .73f, .43f});
    std::string objective = game->kills < 1   ? "1. Approach a shade. Keep moving to evade."
                            : game->souls < 1 ? "2. Move near blue stones to collect XP."
                            : game->Player().weapon < 1
                                ? (game->kills < 4 ? "3. Defeat four shades for a weapon upgrade."
                                                   : "3. Collect the silver weapon upgrade.")
                            : game->kills < 12 ? "4. Gather loot and prepare for the warden."
                            : game->cleared    ? "The grove remembers its first light."
                                               : "5. Follow the road NORTH. Defeat the warden.";
    label(44, 260, objective);
    label(44,
          285,
          game->Player().autoFire ? "AUTO FIRE: ON  /  nearest visible enemy"
                                  : "AUTO FIRE: OFF  /  SPACE to enable",
          game->Player().autoFire ? V3{.52f, .75f, .59f} : V3{1, .46f, .31f});
    Panel(1360, 25, 214, 242, .86f);
    label(1378, 48, "NORTH  /  WARDEN'S REST");
    constexpr float tile = 4.f;
    float mx = 1385, my = 65;
    for (int z = 0; z < FarmingMap::Size; z++)
    {
        for (int x = 0; x < FarmingMap::Size; x++)
        {
            rect(mx + x * tile,
                 my + z * tile,
                 tile,
                 tile,
                 game->map->blocked[z * FarmingMap::Size + x] ? V3{.11f, .17f, .14f}
                                                              : V3{.32f, .35f, .25f});
        }
    }
    auto marker = [&](V3 p, V3 color, float size)
    {
        rect(mx + (p.x / 2 + 20) * tile + 2 - size / 2,
             my + (p.z / 2 + 20) * tile + 2 - size / 2,
             size,
             size,
             color);
    };
    marker(game->map->bossRoom, game->kills >= 12 ? V3{.96f, .34f, .25f} : V3{.52f, .39f, .28f}, 7);
    for (const auto& e : game->Enemies())
    {
        marker(e.WorldPosition(), {.8f, .34f, .26f}, 3);
    }
    marker(player, {.95f, .84f, .49f}, 6);
    label(1378, 249, "SEED " + std::to_string(game->map->seed));
    if (const auto* boss = game->Boss())
    {
        Panel(510, 25, 580, 76, .91f);
        label(530, 48, "THE HOLLOW WARDEN", {.96f, .72f, .58f});
        label(835,
              48,
              boss->hp < boss->maxHp * .5f ? "ENRAGED / FASTER STRIKES"
                                           : "Leave the red circle before impact");
        bar(530, 60, 540, 12, boss->hp / boss->maxHp, {.70f, .24f, .22f});
        label(530,
              88,
              "HP " + std::to_string(int(boss->hp)) + " / 420    DISTANCE " +
                  std::to_string(int(std::sqrt(
                      Dot(boss->WorldPosition() - player, boss->WorldPosition() - player)))) +
                  "m");
    }
    if (game->noticeTime > 0)
    {
        Panel(420, 753, 830, 39, .88f);
        label(440, 778, game->notice, {.93f, .81f, .53f});
    }
    Panel(26, 811, 1548, 64, .89f);
    label(44,
          834,
          "WASD / ARROWS  Move     SPACE  Auto fire on/off     C  Range rings     R  Retry seed    "
          " N  New map     +/-  Zoom     ESC  Exit");
    label(44,
          856,
          "BLUE: Soul stone / XP     RED: Heal (saved when HP is full)     SILVER: Weapon upgrade  "
          "   Walk near loot to attract it",
          {.55f, .73f, .71f});
    if (game->Player().dead || game->cleared)
    {
        Panel(515, 345, 570, 152, .95f);
        glColor4f(.94f, .78f, .51f, 1);
        Text(545, 387, game->Player().dead ? "THE LANTERN FADES" : "THE FIRST LIGHT RETURNS", 18);
        label(545,
              420,
              game->Player().dead ? "Learn the rhythm. A new attempt awaits."
                                  : "Level 1 complete. You have reclaimed the ashen grove.");
        label(545, 451, "R  Replay this seed       N  Explore a new grove");
        label(545,
              478,
              "LEVEL " + std::to_string(game->Player().level) + "  /  SHADES " +
                  std::to_string(game->kills) + "  /  LANTERN +" +
                  std::to_string(game->Player().weapon));
    }
    if (stats)
    {
        Panel(26, 323, 370, 57, .88f);
        label(44,
              346,
              "Chunks " + std::to_string(chunks.size()) + " / jobs " +
                  std::to_string(pendingChunks.size()) + " / " +
                  std::to_string(int(1 / std::max(.001f, frameSeconds))) + " fps");
        label(44, 367, "F fog / B blur / H bloom / V vignette / P all");
    }
}

bool Renderer::LevelTest()
{
    if (!game)
    {
        return false;
    }
    bool ok = LevelOne::SelfTest() && CacheTest() && SceneRenderTest() && BatchTest();
    auto seed = game->map->seed;
    for (int i = 0; i < 180; i++)
    {
        Update(.05f, 0, i < 100 ? -1.f : 0.f);
        if (i % 15 == 0)
        {
            Draw();
        }
        if (!game->map->CanStand(player) || !initialized)
        {
            ok = false;
        }
    }
    ResetLevel(seed);
    if (game->kills != 0 || game->Player().hp != 100 || !pendingChunks.empty())
    {
        ok = false;
    }
    Draw();
    ok = glGetError() == GL_NO_ERROR && ok;
    std::cout << "Level rendering / streaming / restart: " << (ok ? "PASS" : "FAIL") << "\n";
    return ok;
}

bool Renderer::PlayTest(const std::string& outputPrefix)
{
    if (!game)
    {
        return false;
    }
    bool lootCaptured = false, bossCaptured = false, capturesOk = true;
    for (int step = 0; step < 6000 && !game->Player().dead && !game->cleared; step++)
    {
        V3 input = game->VerificationInput();
        Update(.05f, input.x, input.z);
        if (step % 100 == 0)
        {
            DrainStreaming();
        }
        if (step % 20 == 0)
        {
            Draw();
        }
        if (!outputPrefix.empty() && !lootCaptured && game->kills >= 4 && !game->Loot().empty())
        {
            Draw();
            capturesOk = Capture(outputPrefix + "-farming.bmp") && capturesOk;
            lootCaptured = true;
        }
        if (!outputPrefix.empty() && !bossCaptured && game->Boss() && game->Boss()->windup > 0)
        {
            Draw();
            capturesOk = Capture(outputPrefix + "-boss.bmp") && capturesOk;
            bossCaptured = true;
        }
    }
    Draw();
    if (!outputPrefix.empty())
    {
        capturesOk = Capture(outputPrefix + "-result.bmp") && capturesOk;
    }
    bool ok = initialized && game->cleared && capturesOk && glGetError() == GL_NO_ERROR;
    std::cout << "PLAYTEST " << (ok ? "PASS" : "FAIL") << " seed=" << game->map->seed
              << " time=" << game->elapsed << " kills=" << game->kills
              << " level=" << game->Player().level << " weapon=" << game->Player().weapon
              << " HP=" << game->Player().hp << "\n";
    return ok;
}

void Renderer::ClearMeshCache()
{
    for (auto& entry : meshCache)
    {
        Release(entry.second.mesh);
    }

    meshCache.clear();
    cacheBytes = 0;
}

void Renderer::CacheMesh(std::pair<int, int> key, Mesh& mesh)
{
    if (auto* root = scene->Find(mesh.actor))
    {
        root->active = false;
    }
    size_t bytes = size_t(mesh.count) * sizeof(Vertex);

    if (bytes > MaxCacheBytes)
    {
        Release(mesh);
        return;
    }

    auto existing = meshCache.find(key);
    if (existing != meshCache.end())
    {
        cacheBytes -= size_t(existing->second.mesh.count) * sizeof(Vertex);
        Release(existing->second.mesh);
        meshCache.erase(existing);
    }

    while (!meshCache.empty() &&
           (meshCache.size() >= MaxCachedMeshes || cacheBytes + bytes > MaxCacheBytes))
    {
        auto oldest = std::min_element(meshCache.begin(),
                                       meshCache.end(),
                                       [](const auto& a, const auto& b)
                                       {
                                           return a.second.used < b.second.used;
                                       });
        cacheBytes -= size_t(oldest->second.mesh.count) * sizeof(Vertex);
        Release(oldest->second.mesh);
        meshCache.erase(oldest);
    }

    meshCache.emplace(key, CachedMesh{std::move(mesh), ++cacheClock});
    mesh = {};
    cacheBytes += bytes;
}

bool Renderer::CacheTest()
{
    V3 original = player;
    DrainStreaming();
    std::map<std::pair<int, int>, GLuint> buffers;
    for (const auto& entry : chunks)
    {
        buffers.emplace(entry.first, entry.second.vbo);
    }
    size_t hitsBefore = cacheHits;
    player.x += ChunkSize;
    DrainStreaming();
    size_t generatedBeforeReturn = generatedChunks;
    player = original;
    DrainStreaming();
    bool ok = generatedChunks == generatedBeforeReturn && cacheHits > hitsBefore;
    for (const auto& entry : buffers)
    {
        auto found = chunks.find(entry.first);
        ok = found != chunks.end() && found->second.vbo == entry.second && ok;
    }

    // Empty meshes still consume GL handles: count limit must evict and delete the oldest.
    ClearMeshCache();
    Mesh first = Upload({});
    GLuint oldestVbo = first.vbo;
    CacheMesh({100000, 100000}, first);
    for (size_t i = 0; i < MaxCachedMeshes; i++)
    {
        Mesh m = Upload({});
        CacheMesh({100001 + int(i), 100000}, m);
    }
    ok = meshCache.size() == MaxCachedMeshes && !glIsBuffer(oldestVbo) && ok;
    ClearMeshCache();
    if (game)
    {
        size_t generatedBeforeReset = generatedChunks;
        ResetLevel(game->map->seed);
        ok = generatedBeforeReset == generatedChunks && ok;
        uint32_t seed = game->map->seed;
        ResetLevel(seed ^ 7919u);
        ok = game->map->seed != seed && generatedChunks > generatedBeforeReset && ok;
        ResetLevel(seed);
    }
    ok = cacheBytes <= MaxCacheBytes && meshCache.size() <= MaxCachedMeshes &&
         glGetError() == GL_NO_ERROR && ok;
    std::cout
        << "MESH CACHE " << (ok ? "PASS" : "FAIL")
        << ": identical GPU buffers on revisit, no reupload, LRU eviction, seed invalidation\n";
    return ok;
}

void Renderer::AttachChunkActors(Mesh& mesh, const ChunkData& data, std::pair<int, int> key)
{
    mesh.actor = scene
                     ->Spawn<Actor>(
                         0, "Chunk " + std::to_string(key.first) + "," + std::to_string(key.second))
                     .Id();
    if (data.objects.empty() && mesh.count > 0)
    {
        scene->Spawn<MeshActor>(mesh.actor, "Terrain", mesh.vao, 0, size_t(mesh.count));
        return;
    }
    for (const auto& object : data.objects)
    {
        if (object.model)
        {
            auto& actor = scene->Spawn<ModelActor>(mesh.actor, object.name, object.model);
            actor.position = object.origin;
            actor.scale = object.scale;
            actor.rotationY = object.rotation;
            continue;
        }
        auto& actor =
            scene->Spawn<MeshActor>(mesh.actor, object.name, mesh.vao, object.first, object.count);
        actor.position = object.origin;
        actor.meshOrigin = object.origin;
        if (game && object.count > 0)
        {
            auto low = data.vertices[object.first].p;
            auto high = low;
            for (size_t i = object.first; i < object.first + object.count; ++i)
            {
                V3 p = data.vertices[i].p;
                low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)};
                high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)};
            }
            actor.minimum = low - object.origin;
            actor.maximum = high - object.origin;
            actor.canOcclude = high.y - low.y > .85f;
        }
    }
}

bool Renderer::SceneRenderTest()
{
    MeshActor* lantern = nullptr;
    for (auto& actor : scene->Query<MeshActor>())
    {
        if (actor.Name() == "Lantern")
        {
            lantern = &actor;
            break;
        }
    }
    if (!lantern)
    {
        return false;
    }
    auto pixels = [&]()
    {
        Draw();
        std::vector<unsigned char> rgb(size_t(width) * height * 3);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadBuffer(GL_BACK);
        glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, rgb.data());
        glPixelStorei(GL_PACK_ALIGNMENT, 4);
        return rgb;
    };
    auto reference = pixels();
    auto uploads = generatedChunks;
    GLuint buffer = lantern->buffer;
    auto original = lantern->position;
    lantern->position.x += 4;
    auto moved = pixels();
    lantern->position = original;
    lantern->visible = false;
    auto hidden = pixels();
    lantern->visible = true;
    auto* parent = scene->Find(lantern->Parent());
    parent->visible = false;
    auto groupHidden = pixels();
    parent->visible = true;
    auto restored = pixels();
    bool ok = reference != moved && reference != hidden && reference != groupHidden &&
              reference == restored && uploads == generatedChunks && glIsVertexArray(buffer) &&
              glGetError() == GL_NO_ERROR;
    std::cout << "SCENE RENDER " << (ok ? "PASS" : "FAIL")
              << ": independent object transform/visibility, inherited visibility, unchanged "
                 "cached GPU mesh\n";
    return ok;
}
