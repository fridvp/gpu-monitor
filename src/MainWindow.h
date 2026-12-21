#pragma once

#include <string>
#include <vector>

#include "AppConfig.h"
#include "GpuData.h"
#include "ProcessProfiler.h"
#include "TelemetryCollector.h"

class MainWindow {
public:
    void render(TelemetryCollector& collector, ProcessProfiler& profiler, AppConfig& config);

private:
    void renderHeader(TelemetryCollector& collector, AppConfig& config);
    void renderSettingsPanel(TelemetryCollector& collector, AppConfig& config);
    void renderProfilerPanel(TelemetryCollector& collector, ProcessProfiler& profiler, const AppConfig& config);
    void renderLiveSummary(const GpuMetrics& latest);
    void renderCharts(const AppConfig& config, const GpuMetrics& latest);

    // Profiler UI state
    char m_exePathBuf[512] = "";
    char m_exeArgsBuf[256] = "";
    char m_procFilterBuf[128] = "";
    std::vector<ProcessGpuInfo> m_runningProcs;
    int m_selectedProcIdx = -1;
    std::string m_profilerError;
    std::string m_exportStatus;

    // Reusable buffers to avoid per-frame heap allocations
    std::vector<GpuMetrics> m_history;
    std::vector<float> m_timeRelSec;
    std::vector<float> m_gpuUtil;
    std::vector<float> m_memUtil;
    std::vector<float> m_tempCore;
    std::vector<float> m_powerDraw;
    std::vector<float> m_vramUsed;
};
