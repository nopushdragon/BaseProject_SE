#pragma once
#include <chrono>

namespace proto
{
    using PerfClock = std::chrono::steady_clock;

    inline double Milliseconds(PerfClock::time_point start)
    {
        return std::chrono::duration<double, std::milli>(PerfClock::now() - start).count();
    }

    class CpuSample
    {
    public:

        explicit CpuSample(double& output) : output(output), started(PerfClock::now())
        {
        }

        ~CpuSample()
        {
            output = Milliseconds(started);
        }

    private:

        double& output;
        PerfClock::time_point started;
    };

    struct SimulationMetrics
    {
        double flowMs = 0, projectilesMs = 0, enemiesMs = 0, residentsMs = 0;
    };
} // namespace proto
