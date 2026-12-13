#include "MainWindow.h"

#include <algorithm>
#include "imgui.h"
#include "implot.h"

void MainWindow::render(TelemetryCollector& collector, AppConfig& config) {
    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(io.DisplaySize);

    ImGuiWindowFlags flags = ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
    ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar;

    ImGui::Begin("GPU Telemetry Monitor", nullptr, flags);

    if (collector.getGpuCount() == 0) {
        ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "No supported GPUs detected.");
        ImGui::End();
        return;
    }

    if (config.selectedGpuIdx >= collector.getGpuCount()) {
        config.selectedGpuIdx = 0;
    }

    renderHeader(collector, config);
    ImGui::Separator();

    renderSettingsPanel(collector, config);
    ImGui::Separator();

    // Fetch history snapshot once per frame
    collector.getHistory(config.selectedGpuIdx, m_history);
    if (m_history.empty()) {
        ImGui::Text("Waiting for telemetry samples...");
        ImGui::End();
        return;
    }

    // Prepare contiguous float arrays for ImPlot (X-axis = relative seconds, e.g. -60s .. 0s)
    const size_t count = m_history.size();
    const uint64_t latestTs = m_history.back().timestampMs;

    m_timeRelSec.resize(count);
    m_gpuUtil.resize(count);
    m_memUtil.resize(count);
    m_tempCore.resize(count);
    m_powerDraw.resize(count);
    m_vramUsed.resize(count);

    for (size_t i = 0; i < count; ++i) {
        const auto& s = m_history[i];
        m_timeRelSec[i] = -static_cast<float>(latestTs - s.timestampMs) / 1000.0f;
        m_gpuUtil[i] = s.gpuUtilPercent;
        m_memUtil[i] = s.memCtrlUtilPercent;
        m_tempCore[i] = s.tempCoreC;
        m_powerDraw[i] = s.powerDrawW;
        m_vramUsed[i] = static_cast<float>(s.vramUsedMB);
    }

    const GpuMetrics& latest = m_history.back();
    renderLiveSummary(latest);
    ImGui::Separator();
    renderCharts(config, latest);

    ImGui::End();
}

void MainWindow::renderHeader(TelemetryCollector& collector, AppConfig& config) {
    GpuDeviceInfo info = collector.getDeviceInfo(config.selectedGpuIdx);

    // GPU selector (ready for multi-GPU setups)
    ImGui::SetNextItemWidth(320.0f);
    if (ImGui::BeginCombo("Active GPU", info.name.c_str())) {
        for (size_t i = 0; i < collector.getGpuCount(); ++i) {
            GpuDeviceInfo itemInfo = collector.getDeviceInfo(i);
            bool isSelected = (config.selectedGpuIdx == i);
            if (ImGui::Selectable(itemInfo.name.c_str(), isSelected)) {
                config.selectedGpuIdx = i;
            }
            if (isSelected) {
                ImGui::SetItemDefaultFocus();
            }
        }
        ImGui::EndCombo();
    }

    ImGui::SameLine();
    ImGui::TextDisabled("| Vendor: %s | Driver: %s | UI: %.0f FPS",
                        info.vendor.c_str(), info.driverVersion.c_str(),
                        ImGui::GetIO().Framerate);
}

void MainWindow::renderSettingsPanel(TelemetryCollector& collector, AppConfig& config) {
    int interval = static_cast<int>(config.pollingIntervalMs);
    ImGui::SetNextItemWidth(200.0f);
    if (ImGui::SliderInt("Polling Interval (ms)", &interval, 50, 2000)) {
        config.pollingIntervalMs = static_cast<uint32_t>(interval);
        collector.setPollingIntervalMs(config.pollingIntervalMs);
    }

    ImGui::SameLine(0.0f, 20.0f);
    ImGui::Checkbox("Utilization", &config.showUtilChart);
    ImGui::SameLine();
    ImGui::Checkbox("Temperature", &config.showTempChart);
    ImGui::SameLine();
    ImGui::Checkbox("Power", &config.showPowerChart);
    ImGui::SameLine();
    ImGui::Checkbox("VRAM", &config.showVramChart);
}

void MainWindow::renderLiveSummary(const GpuMetrics& latest) {
    if (ImGui::BeginTable("LiveMetricsTable", 4, ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingStretchSame)) {
        ImGui::TableNextRow();

        ImGui::TableSetColumnIndex(0);
        ImGui::Text("GPU Core: %.0f%%", latest.gpuUtilPercent);
        ImGui::Text("Mem Ctrl: %.0f%%", latest.memCtrlUtilPercent);

        ImGui::TableSetColumnIndex(1);
        ImGui::Text("Temp: %.0f C", latest.tempCoreC);
        ImGui::Text("Fan: %u%%", latest.fanSpeedRPM);

        ImGui::TableSetColumnIndex(2);
        ImGui::Text("VRAM: %llu / %llu MB",
                    static_cast<unsigned long long>(latest.vramUsedMB),
                    static_cast<unsigned long long>(latest.vramTotalMB));
        ImGui::Text("Clocks: %u / %u MHz", latest.coreClockMHz, latest.memClockMHz);

        ImGui::TableSetColumnIndex(3);
        ImGui::Text("Power: %.1f / %.0f W", latest.powerDrawW, latest.powerLimitW);
        ImGui::Text("Total Energy: %.1f J", latest.totalEnergyJ);

        ImGui::EndTable();
    }
}

void MainWindow::renderCharts(const AppConfig& config, const GpuMetrics& latest) {
    const int n = static_cast<int>(m_timeRelSec.size());
    const float xMin = std::min(-10.0f, m_timeRelSec.front());
    const float plotHeight = 190.0f;

    if (config.showUtilChart) {
        if (ImPlot::BeginPlot("GPU & Memory Utilization (%)", ImVec2(-1, plotHeight))) {
            ImPlot::SetupAxes("Time (s)", "%", ImPlotAxisFlags_None, ImPlotAxisFlags_Lock);
            ImPlot::SetupAxisLimits(ImAxis_X1, xMin, 0.0f, ImGuiCond_Always);
            ImPlot::SetupAxisLimits(ImAxis_Y1, 0.0f, 105.0f, ImGuiCond_Always);
            ImPlot::PlotLine("GPU Core", m_timeRelSec.data(), m_gpuUtil.data(), n);
            ImPlot::PlotLine("Mem Ctrl", m_timeRelSec.data(), m_memUtil.data(), n);
            ImPlot::EndPlot();
        }
    }

    if (config.showTempChart) {
        if (ImPlot::BeginPlot("Temperature (C)", ImVec2(-1, plotHeight))) {
            ImPlot::SetupAxes("Time (s)", "C");
            ImPlot::SetupAxisLimits(ImAxis_X1, xMin, 0.0f, ImGuiCond_Always);
            ImPlot::SetupAxisLimits(ImAxis_Y1, 20.0f, 100.0f, ImGuiCond_Once);
            ImPlot::PlotLine("Core Temp", m_timeRelSec.data(), m_tempCore.data(), n);
            ImPlot::EndPlot();
        }
    }

    if (config.showPowerChart) {
        if (ImPlot::BeginPlot("Power Draw (W)", ImVec2(-1, plotHeight))) {
            ImPlot::SetupAxes("Time (s)", "Watts");
            ImPlot::SetupAxisLimits(ImAxis_X1, xMin, 0.0f, ImGuiCond_Always);
            const float yMax = (latest.powerLimitW > 10.0f) ? (latest.powerLimitW * 1.1f) : 350.0f;
            ImPlot::SetupAxisLimits(ImAxis_Y1, 0.0f, yMax, ImGuiCond_Once);
            ImPlot::PlotLine("Power (W)", m_timeRelSec.data(), m_powerDraw.data(), n);
            ImPlot::EndPlot();
        }
    }

    if (config.showVramChart) {
        if (ImPlot::BeginPlot("VRAM Usage (MB)", ImVec2(-1, plotHeight))) {
            ImPlot::SetupAxes("Time (s)", "MB");
            ImPlot::SetupAxisLimits(ImAxis_X1, xMin, 0.0f, ImGuiCond_Always);
            const float vramMax = (latest.vramTotalMB > 0) ? static_cast<float>(latest.vramTotalMB) : 16384.0f;
            ImPlot::SetupAxisLimits(ImAxis_Y1, 0.0f, vramMax, ImGuiCond_Once);
            ImPlot::PlotLine("VRAM Used", m_timeRelSec.data(), m_vramUsed.data(), n);
            ImPlot::EndPlot();
        }
    }
}
