#include "TelemetryCollector.h"

#include <algorithm>
#include <chrono>

TelemetryCollector::TelemetryCollector(size_t historyCapacity)
: m_historyCapacity(historyCapacity) {}

TelemetryCollector::~TelemetryCollector() {
    stop();
}

void TelemetryCollector::addMonitor(std::unique_ptr<IGpuMonitor> monitor) {
    if (!monitor || !monitor->isAvailable()) return;
    m_monitors.push_back(std::move(monitor));
    m_buffers.push_back(std::make_unique<RingBuffer<GpuMetrics>>(m_historyCapacity));
}

void TelemetryCollector::setProfiler(ProcessProfiler* profiler) {
    m_profiler = profiler;
}

void TelemetryCollector::setProfiledGpuIndex(size_t gpuIdx) {
    m_profiledGpuIdx.store(gpuIdx);
}

void TelemetryCollector::start() {
    if (m_worker.joinable()) return;
    m_worker = std::jthread([this](std::stop_token st) { workerLoop(st); });
}

void TelemetryCollector::stop() {
    if (m_worker.joinable()) {
        m_worker.request_stop();
        m_cv.notify_all();
        m_worker.join();
    }
}

void TelemetryCollector::setPollingIntervalMs(uint32_t intervalMs) {
    // Clamp to a safe range (50 ms - 5000 ms)
    uint32_t clamped = std::clamp(intervalMs, 50u, 5000u);
    m_intervalMs.store(clamped);
    m_cv.notify_all();
}

GpuDeviceInfo TelemetryCollector::getDeviceInfo(size_t gpuIdx) const {
    if (gpuIdx >= m_monitors.size()) return {};
    return m_monitors[gpuIdx]->getDeviceInfo();
}

void TelemetryCollector::getHistory(size_t gpuIdx, std::vector<GpuMetrics>& out) const {
    if (gpuIdx >= m_buffers.size()) {
        out.clear();
        return;
    }
    m_buffers[gpuIdx]->getSnapshot(out);
}

std::optional<GpuMetrics> TelemetryCollector::getLatest(size_t gpuIdx) const {
    if (gpuIdx >= m_buffers.size()) return std::nullopt;
    return m_buffers[gpuIdx]->getLatest();
}

void TelemetryCollector::workerLoop(std::stop_token stopToken) {
    GpuMetrics sample{};

    while (!stopToken.stop_requested()) {
        const size_t targetGpu = m_profiledGpuIdx.load();

        for (size_t i = 0; i < m_monitors.size(); ++i) {
            if (m_monitors[i]->pollMetrics(sample)) {
                m_buffers[i]->push(sample);
                if (m_profiler && i == targetGpu) {
                    m_profiler->update(sample);
                }
            }
        }

        auto sleepDuration = std::chrono::milliseconds(m_intervalMs.load());
        std::unique_lock<std::mutex> lock(m_waitMutex);
        m_cv.wait_for(lock, stopToken, sleepDuration, []() { return false; });
    }
}
