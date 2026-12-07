#pragma once
#include "RenderTypes.h"
#include "World.h"
#include "LevelOne.h"
#include "CampaignWorld.h"
#include "SpriteUI.h"
#include "MonitorServer.h"
#include "LowPolyRender.h"
#include "TitleScreen.h"
#include <chrono>
#include "Dependencies/glew.h"
#include <map>
#include <string>
#include <future>
#include <fstream>

class Renderer
{
public:

    Renderer(int width,
             int height,
             bool levelMode = true,
             uint32_t seed = 1,
             bool campaignMode = false,
             bool persistence = false,
             bool freshCampaign = false,
             bool titleScreen = false);
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    bool IsInitialized() const
    {
        return initialized;
    }

    void Resize(int width, int height);
    void Zoom(double steps);
    void Update(float seconds, float dx, float dz);
    void Draw();

    uint64_t DrawCalls() const
    {
        return drawCalls;
    }

    void LogPerformance(const std::string& message);
    void Command(unsigned char key);
    bool Capture(const std::string& filename);
    bool PerformanceTest(const std::string& output);
    bool SelfTest();
    bool LevelTest();
    bool CampaignTest(const std::string& captures);
    bool TitleTest(const std::string& captures);
    bool ExpansionTest(const std::string& captures);
    bool CancelTitleDialog();

    bool OnTitleScreen() const
    {
        return bool(title);
    }

    void Click(int x, int y);
    void Pointer(int x, int y);
    void AttackButton(bool down);
    void SprintButton(bool down);
    void CancelInput();
    void InventoryOverlay();
    void JournalOverlay();
    bool JournalClick(float x, float y);
    bool PlayTest(const std::string& outputPrefix);
    bool ShutdownTest();
    void SetPostComparison(bool enabled);
    void Shutdown();
    void StartMonitoring(unsigned short port, bool openBrowser);
    void UpdateMonitoring();

    void MonitorPresentedFrame(double intervalMs, double swapMs)
    {
        ++monitorFrames;
        previousPresentMs = intervalMs;
        previousSwapMs = swapMs;
    }

private:

    std::unique_ptr<MonitorServer> monitor;
    std::chrono::steady_clock::time_point monitorSampleTime;
    uint64_t monitorSequence = 0, monitorFrames = 0;

    struct Mesh
    {
        GLuint vao = 0, vbo = 0;
        GLsizei count = 0;
        std::vector<proto::Obstacle> obstacles;
        proto::ActorId actor = 0;
        std::shared_ptr<const proto::Geometry> cpu;
    };

    Mesh Upload(const proto::Geometry& vertices, bool dynamic = false);
    void AttachChunkActors(Mesh& mesh, const proto::ChunkData& data, std::pair<int, int> key);
    void Release(Mesh& mesh);
    void CacheMesh(std::pair<int, int> key, Mesh& mesh);
    void ClearMeshCache();
    bool CacheTest();
    bool SceneRenderTest();
    bool BatchTest();

    struct CachedMesh
    {
        Mesh mesh;
        uint64_t used = 0;
    };

    std::map<std::pair<int, int>, CachedMesh> meshCache;
    static constexpr size_t MaxCachedMeshes = 128;
    static constexpr size_t MaxCacheBytes = 128 * 1024 * 1024;
    size_t cacheBytes = 0, cacheHits = 0;
    uint64_t cacheClock = 0;
    void Stream();
    void DrainStreaming();
    bool CanMove(float x, float z) const;
    void Actors();
    bool GatherModel(const proto::GeometryActor& actor);
    std::unique_ptr<proto::LowPolyBatch> modelBatch;
    GLuint modelProgram = 0, modelShadowProgram = 0;
    uint64_t modelCalls = 0, modelUploadBytes = 0;
    void DrawMeshes(GLuint program);
    bool OccludesPlayer(const proto::M4& transform, proto::V3 low, proto::V3 high) const;
    static constexpr size_t MaxOccluders = 16;
    std::array<GLint, MaxOccluders> fadeStarts{};
    std::array<GLsizei, MaxOccluders> fadeCounts{};
    GLsizei fadeCount = 0;
    void CollectOcclusionRanges(GLuint program);
    void DrawTranslucentWorld();
    void DrawArrays(GLenum mode, GLint first, GLsizei count);
    uint64_t drawCalls = 0;
    GLuint legacyFonts[2] = {};
    void Text(float x, float y, const std::string& text, int pixels = 12);
    void Overlay();
    void LevelOverlay();
    void CampaignOverlay();
    void SyncCampaignScene();
    proto::CampaignWorld* Campaign() const;
    std::unique_ptr<SpriteUI> ui;
    std::unique_ptr<TitleScreen> title;
    uint32_t campaignSeed = 911;
    unsigned short deferredMonitorPort = 0;
    bool deferredOpenMonitor = false;
    void StartTitleAction(TitleScreen::Action action);
    void ClearCampaignScene();
    int sceneRevision = 0;
    uint64_t uiCalls = 0;
    void ResetLevel(uint32_t seed);
    std::shared_ptr<proto::SceneGraph> scene = std::make_shared<proto::SceneGraph>();
    std::unique_ptr<proto::LevelOne> game;
    proto::ActorId previewPlayer = 0;
    proto::M4 currentVP{};
    int pointerX = 800, pointerY = 450;
    bool showRange = true;
    GLuint Program(const char* vs, const char* fs);
    bool Targets();
    void DestroyTargets();
    void UniformMatrix(GLuint p, const char* name, const proto::M4& m);
    std::map<std::pair<int, int>, Mesh> chunks;
    std::map<std::pair<int, int>, std::future<proto::ChunkData>> pendingChunks;
    static constexpr size_t MaxChunkJobs = 2;
    size_t generatedChunks = 0, discardedChunks = 0;
    Mesh actors;
    Mesh ringPrimitive, staticBatch;
    GLuint instanceBuffers[2] = {};
    proto::RenderInstances frameInstances, spriteInstances, ringInstances;

    struct BatchEntry
    {
        GLuint buffer;
        size_t first, count, batchOffset;
        proto::M4 model;
    };

    struct StaticDependency
    {
        proto::MeshActor* actor;
        proto::ActorId id;
        uint64_t version = 0;
        bool visible = false;
        uint32_t buffer = 0;
        size_t first = 0, count = 0, batchOffset = 0;
        proto::V3 origin{};
    };

    uint64_t staticSceneRevision = UINT64_MAX;
    std::vector<StaticDependency> staticDependencies;

    struct StaticGroup
    {
        size_t first = 0, capacity = 0, count = 0;
    };

    std::map<GLuint, StaticGroup> staticGroups;
    std::vector<std::pair<size_t, size_t>> staticFreeRanges;
    std::vector<GLint> staticStarts;
    std::vector<GLsizei> staticCounts;
    size_t staticTail = 0, staticCapacity = 0;
    uint64_t staticCopyBytes = 0;
    void ResizeStaticPool(bool compact);
    void InitializeBatches();
    void InitializeEnvironmentArt();
    void PrepareStaticBatch();
    void UploadInstances(Mesh& mesh, GLuint buffer, const proto::RenderInstances& instances);
    uint64_t batchRebuilds = 0, staticUploadBytes = 0, instanceUploadBytes = 0;
    uint64_t profileFrame = 0, shadowCalls = 0, worldCalls = 0;
    double prepareMs = 0, updateMs = 0, streamMs = 0, staticPrepareMs = 0, instancesMs = 0,
           uiMs = 0;
    double monitorMs = 0, previousPresentMs = 0, previousSwapMs = 0;
    std::ofstream profileLog;
    std::ofstream frameLog;
    GLuint worldProgram = 0, shadowProgram = 0, postProgram = 0, atmosphereProgram = 0,
           bloomProgram = 0, atlas = 0;
    GLuint houseAtlas = 0, groundAtlas = 0;
    GLuint sceneFbo = 0, sceneColor = 0, sceneDepth = 0, shadowFbo = 0, shadowDepth = 0,
           emptyVao = 0;
    GLuint atmosphereFbo = 0, atmosphereColor = 0, bloomFbo[2] = {}, bloomColor[2] = {};
    int bloomWidth = 1, bloomHeight = 1;
    int width = 1600, height = 900, streamX = 999999, streamZ = 999999;
    proto::V3 player{0, 0, 1}, cameraTarget{0, 0, 0};
    int facing = 0, action = 0;
    float clock = 0, actionTime = 0, walkTime = 0, frameSeconds = .016f;
    float viewSpan = 14.5f;
    float exposure = 1.0f;
    bool bloom = true, vignette = true;
    bool initialized = false, moving = false, fog = true, blur = true, stats = false,
         gallery = false;
};
