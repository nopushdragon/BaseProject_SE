#pragma once
#include <memory>
#include <string>
#include <cstdint>

// Serves immutable snapshots only. The network thread never touches the scene graph.
class MonitorServer
{
public:

    explicit MonitorServer(unsigned short port);
    ~MonitorServer();
    bool Running() const;
    void Publish(std::string json);
    MonitorServer(const MonitorServer&) = delete;
    MonitorServer& operator=(const MonitorServer&) = delete;

private:

    struct Impl;
    std::unique_ptr<Impl> impl;
};

namespace proto
{
    class CampaignWorld;

    struct MonitorMetrics
    {
        double fps = 0, prepareMs = 0;
        uint64_t drawCalls = 0, loadedChunks = 0, cachedChunks = 0;
    };

    std::string CampaignSnapshot(const CampaignWorld& world,
                                 uint64_t sequence,
                                 const MonitorMetrics& metrics = {});
} // namespace proto
