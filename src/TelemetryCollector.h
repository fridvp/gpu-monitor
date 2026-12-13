#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>

#include "GpuData.h"
#include "IGpuMonitor.h"
#include "RingBuffer.h"

class TelemetryCollector {
public:
    explicit TelemetryCollector(size_t historyCapacity = 300);
    ~TelemetryCollector();

    // Register a monitor before calling start()
    void addMonitor(std::unique_ptr<IGpuMonitor> monitor);

    void start();
    void stop();

    void setPollingIntervalMs(uint32_t intervalMs);
    uint32_t getPollingIntervalMs() const noexcept { return m_intervalMs.load(); }

    size_t getGpuCount() const noexcept { return m_monitors.size(); }
    GpuDeviceInfo getDeviceInfo(size_t gpuIdx) const;

    void getHistory(size_t gpuIdx, std::vector<GpuMetrics>& out) const;
    std::optional<GpuMetrics> getLatest(size_t gpuIdx) const;

private:
    void workerLoop(std::stop_token stopToken);

    size_t m_historyCapacity;
    std::vector<std::unique_ptr<IGpuMonitor>> m_monitors;
    std::vector<std::unique_ptr<RingBuffer<GpuMetrics>>> m_buffers;

    std::jthread m_worker;
    std::atomic<uint32_t> m_intervalMs{500};
    std::mutex m_waitMutex;
    std::condition_variable_any m_cv;
};
