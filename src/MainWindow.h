#pragma once

#include <vector>

#include "AppConfig.h"
#include "GpuData.h"
#include "TelemetryCollector.h"

class MainWindow {
public:
    void render(TelemetryCollector& collector, AppConfig& config);

private:
    void renderHeader(TelemetryCollector& collector, AppConfig& config);
    void renderSettingsPanel(TelemetryCollector& collector, AppConfig& config);
    void renderLiveSummary(const GpuMetrics& latest);
    void renderCharts(const AppConfig& config, const GpuMetrics& latest);

    // Reusable buffers to avoid per-frame heap allocations
    std::vector<GpuMetrics> m_history;
    std::vector<float> m_timeRelSec;
    std::vector<float> m_gpuUtil;
    std::vector<float> m_memUtil;
    std::vector<float> m_tempCore;
    std::vector<float> m_powerDraw;
    std::vector<float> m_vramUsed;
};
