#pragma once

#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

#include "GpuData.h"

struct ProfilingSession {
    uint32_t targetPid = 0;
    std::string processName;
    uint64_t startTimeMs = 0;
    uint64_t durationMs = 0;
    double consumedEnergyJ = 0.0;
    float avgPowerW = 0.0f;
    float peakGpuUtilPercent = 0.0f;
    uint64_t peakVramMB = 0;
    bool isRunning = false;
    bool hasData = false;
};

class ProcessProfiler {
public:
    ProcessProfiler() = default;
    ~ProcessProfiler() = default;

    // Launch an executable and start profiling its PID
    bool launchAndProfile(const std::string& exePath, const std::string& args = "");

    // Attach to an already running process by PID
    bool attachToPid(uint32_t pid, const std::string& processName = "");

    // Manually stop the current profiling session
    void stopSession();

    // Called from TelemetryCollector worker thread on each sample
    void update(const GpuMetrics& sample);

    // Thread-safe copy of the current or last completed session
    ProfilingSession getSessionSummary() const;

    // Cross-platform list of currently running OS processes
    static std::vector<ProcessGpuInfo> listRunningProcesses();

private:
    bool isProcessAlive(uint32_t pid);

    mutable std::mutex m_mutex;
    ProfilingSession m_session;
    bool m_launchedByUs = false;

    uint64_t m_lastSampleTsMs = 0;
    double m_lastHwEnergyJ = 0.0;
};
