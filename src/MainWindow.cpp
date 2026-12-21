#include "MainWindow.h"

#include <algorithm>
#include <cctype>
#include "imgui.h"
#include "implot.h"

#include "CsvExporter.h"

namespace {
    bool containsCaseInsensitive(const std::string& haystack, const std::string& needle) {
        if (needle.empty()) return true;
        auto it = std::search(
            haystack.begin(), haystack.end(),
                              needle.begin(), needle.end(),
                              [](char a, char b) {
                                  return std::tolower(static_cast<unsigned char>(a)) ==
                                  std::tolower(static_cast<unsigned char>(b));
                              });
        return it != haystack.end();
    }
} // namespace

void MainWindow::render(TelemetryCollector& collector, ProcessProfiler& profiler, AppConfig& config) {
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
    collector.setProfiledGpuIndex(config.selectedGpuIdx);

    renderHeader(collector, config);
    ImGui::Separator();

    renderSettingsPanel(collector, config);
    ImGui::Separator();

    renderProfilerPanel(collector, profiler, config);
    ImGui::Separator();

    // Fetch history snapshot once per frame
    collector.getHistory(config.selectedGpuIdx, m_history);
    if (m_history.empty()) {
        ImGui::Text("Waiting for telemetry samples...");
        ImGui::End();
        return;
    }

    // Prepare contiguous float arrays for ImPlot (X-axis = relative seconds)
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
    ImGui::SetNextItemWidth(180.0f);
    if (ImGui::SliderInt("Polling (ms)", &interval, 50, 2000)) {
        config.pollingIntervalMs = static_cast<uint32_t>(interval);
        collector.setPollingIntervalMs(config.pollingIntervalMs);
    }

    ImGui::SameLine(0.0f, 16.0f);
    ImGui::Checkbox("Util", &config.showUtilChart);
    ImGui::SameLine();
    ImGui::Checkbox("Temp", &config.showTempChart);
    ImGui::SameLine();
    ImGui::Checkbox("Power", &config.showPowerChart);
    ImGui::SameLine();
    ImGui::Checkbox("VRAM", &config.showVramChart);

    ImGui::SameLine(0.0f, 20.0f);
    if (ImGui::Button("Export History CSV")) {
        std::string savedPath;
        GpuDeviceInfo info = collector.getDeviceInfo(config.selectedGpuIdx);
        if (CsvExporter::exportTelemetryHistory(info, m_history, savedPath)) {
            m_exportStatus = "Saved history to: " + savedPath;
        } else {
            m_exportStatus = "Failed to export history CSV.";
        }
    }

    // Overlay controls
    ImGui::Checkbox("Enable Overlay HUD", &config.overlayEnabled);
    if (config.overlayEnabled) {
        ImGui::SameLine(0.0f, 16.0f);
        ImGui::Checkbox("Click-Through", &config.overlayClickThrough);
        ImGui::SameLine(0.0f, 16.0f);
        ImGui::SetNextItemWidth(120.0f);
        ImGui::SliderFloat("Opacity", &config.overlayOpacity, 0.15f, 1.0f, "%.2f");
    }

    if (!m_exportStatus.empty()) {
        ImGui::SameLine(0.0f, 16.0f);
        ImGui::TextColored(ImVec4(0.4f, 0.9f, 1.0f, 1.0f), "%s", m_exportStatus.c_str());
    }
}

void MainWindow::renderProfilerPanel(TelemetryCollector& collector, ProcessProfiler& profiler, const AppConfig& config) {
    if (!ImGui::CollapsingHeader("Application Profiler (Energy in Joules)", ImGuiTreeNodeFlags_DefaultOpen)) {
        return;
    }

    ProfilingSession session = profiler.getSessionSummary();

    // --- Mode 1: Launch & Profile ---
    ImGui::SetNextItemWidth(280.0f);
    ImGui::InputTextWithHint("##ExePath", "Executable path (e.g. glxgears or app.exe)", m_exePathBuf, sizeof(m_exePathBuf));
    ImGui::SameLine();
    ImGui::SetNextItemWidth(160.0f);
    ImGui::InputTextWithHint("##ExeArgs", "Arguments (optional)", m_exeArgsBuf, sizeof(m_exeArgsBuf));
    ImGui::SameLine();
    if (ImGui::Button("Launch & Profile")) {
        if (profiler.launchAndProfile(m_exePathBuf, m_exeArgsBuf)) {
            m_profilerError.clear();
        } else {
            m_profilerError = "Failed to launch executable.";
        }
    }

    // --- Mode 2: Attach to running process ---
    if (ImGui::Button("Refresh Processes") || m_runningProcs.empty()) {
        m_runningProcs = ProcessProfiler::listRunningProcesses();
        m_selectedProcIdx = -1;
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(140.0f);
    ImGui::InputTextWithHint("##ProcFilter", "Filter...", m_procFilterBuf, sizeof(m_procFilterBuf));
    ImGui::SameLine();

    std::string preview = "Select running process...";
    if (m_selectedProcIdx >= 0 && m_selectedProcIdx < static_cast<int>(m_runningProcs.size())) {
        const auto& p = m_runningProcs[m_selectedProcIdx];
        preview = p.processName + " (PID: " + std::to_string(p.pid) + ")";
    }

    ImGui::SetNextItemWidth(260.0f);
    if (ImGui::BeginCombo("##ProcCombo", preview.c_str())) {
        std::string filterStr(m_procFilterBuf);
        for (int i = 0; i < static_cast<int>(m_runningProcs.size()); ++i) {
            const auto& p = m_runningProcs[i];
            if (!containsCaseInsensitive(p.processName, filterStr)) continue;

            std::string label = p.processName + " (PID: " + std::to_string(p.pid) + ")##" + std::to_string(i);
            bool isSelected = (m_selectedProcIdx == i);
            if (ImGui::Selectable(label.c_str(), isSelected)) {
                m_selectedProcIdx = i;
            }
        }
        ImGui::EndCombo();
    }

    ImGui::SameLine();
    if (ImGui::Button("Attach & Profile")) {
        if (m_selectedProcIdx >= 0 && m_selectedProcIdx < static_cast<int>(m_runningProcs.size())) {
            const auto& p = m_runningProcs[m_selectedProcIdx];
            if (profiler.attachToPid(p.pid, p.processName)) {
                m_profilerError.clear();
            } else {
                m_profilerError = "Process is no longer running.";
            }
        }
    }

    if (session.isRunning) {
        ImGui::SameLine();
        if (ImGui::Button("Stop Profiling")) {
            profiler.stopSession();
        }
    }

    if (!m_profilerError.empty()) {
        ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "%s", m_profilerError.c_str());
    }

    // --- Session Summary ---
    if (session.hasData) {
        ImGui::Spacing();
        const ImVec4 statusColor = session.isRunning ? ImVec4(0.3f, 1.0f, 0.4f, 1.0f) : ImVec4(0.8f, 0.8f, 0.3f, 1.0f);
        ImGui::TextColored(statusColor, "[%s]", session.isRunning ? "PROFILING" : "FINISHED");
        ImGui::SameLine();
        ImGui::Text("Target: %s (PID %u) | Duration: %.1f s | Energy: %.2f J | Avg Power: %.1f W | Peak GPU: %.0f%% | Peak VRAM: %llu MB",
                    session.processName.c_str(),
                    session.targetPid,
                    static_cast<double>(session.durationMs) / 1000.0,
                    session.consumedEnergyJ,
                    session.avgPowerW,
                    session.peakGpuUtilPercent,
                    static_cast<unsigned long long>(session.peakVramMB));

        ImGui::SameLine();
        if (ImGui::SmallButton("Save Session CSV")) {
            std::string savedPath;
            GpuDeviceInfo info = collector.getDeviceInfo(config.selectedGpuIdx);
            if (CsvExporter::exportProfilingSession(info, session, savedPath)) {
                m_exportStatus = "Appended session to: " + savedPath;
            } else {
                m_exportStatus = "Failed to save session CSV.";
            }
        }
    }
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
        if (latest.vramTotalMB > 0) {
            ImGui::Text("VRAM: %llu / %llu MB",
                        static_cast<unsigned long long>(latest.vramUsedMB),
                        static_cast<unsigned long long>(latest.vramTotalMB));
        } else {
            ImGui::Text("VRAM: N/A");
        }

        if (latest.memClockMHz > 0) {
            ImGui::Text("Clocks: %u / %u MHz", latest.coreClockMHz, latest.memClockMHz);
        } else if (latest.coreClockMHz > 0) {
            ImGui::Text("Core Clock: %u MHz", latest.coreClockMHz);
        } else {
            ImGui::Text("Clocks: N/A");
        }

        ImGui::TableSetColumnIndex(3);
        if (latest.powerLimitW > 0.0f) {
            ImGui::Text("Power: %.1f / %.0f W", latest.powerDrawW, latest.powerLimitW);
        } else {
            ImGui::Text("Power: %.1f W", latest.powerDrawW);
        }
        ImGui::Text("Total Energy: %.1f J", latest.totalEnergyJ);

        ImGui::EndTable();
    }
}

void MainWindow::renderCharts(const AppConfig& config, const GpuMetrics& latest) {
    const int n = static_cast<int>(m_timeRelSec.size());
    const float xMin = std::min(-10.0f, m_timeRelSec.front());
    const float plotHeight = 180.0f;

    // Disable plot mouse interactions so zooming is locked and scroll wheel scrolls the parent window
    const ImPlotFlags plotFlags = ImPlotFlags_NoInputs;
    const ImPlotAxisFlags axisFlags = ImPlotAxisFlags_Lock;

    if (config.showUtilChart) {
        if (ImPlot::BeginPlot("GPU & Memory Utilization (%)", ImVec2(-1, plotHeight), plotFlags)) {
            ImPlot::SetupAxes("Time (s)", "%", axisFlags, axisFlags);
            ImPlot::SetupAxisLimits(ImAxis_X1, xMin, 0.0f, ImGuiCond_Always);
            ImPlot::SetupAxisLimits(ImAxis_Y1, 0.0f, 105.0f, ImGuiCond_Always);
            ImPlot::PlotLine("GPU Core", m_timeRelSec.data(), m_gpuUtil.data(), n);
            ImPlot::PlotLine("Mem Ctrl", m_timeRelSec.data(), m_memUtil.data(), n);
            ImPlot::EndPlot();
        }
    }

    if (config.showTempChart) {
        if (ImPlot::BeginPlot("Temperature (C)", ImVec2(-1, plotHeight), plotFlags)) {
            ImPlot::SetupAxes("Time (s)", "C", axisFlags, axisFlags);
            ImPlot::SetupAxisLimits(ImAxis_X1, xMin, 0.0f, ImGuiCond_Always);
            ImPlot::SetupAxisLimits(ImAxis_Y1, 20.0f, 100.0f, ImGuiCond_Always);
            ImPlot::PlotLine("Core Temp", m_timeRelSec.data(), m_tempCore.data(), n);
            ImPlot::EndPlot();
        }
    }

    if (config.showPowerChart) {
        if (ImPlot::BeginPlot("Power Draw (W)", ImVec2(-1, plotHeight), plotFlags)) {
            ImPlot::SetupAxes("Time (s)", "Watts", axisFlags, axisFlags);
            ImPlot::SetupAxisLimits(ImAxis_X1, xMin, 0.0f, ImGuiCond_Always);
            const float yMax = (latest.powerLimitW > 10.0f) ? (latest.powerLimitW * 1.1f) : 350.0f;
            ImPlot::SetupAxisLimits(ImAxis_Y1, 0.0f, yMax, ImGuiCond_Always);
            ImPlot::PlotLine("Power (W)", m_timeRelSec.data(), m_powerDraw.data(), n);
            ImPlot::EndPlot();
        }
    }

    if (config.showVramChart) {
        if (ImPlot::BeginPlot("VRAM Usage (MB)", ImVec2(-1, plotHeight), plotFlags)) {
            ImPlot::SetupAxes("Time (s)", "MB", axisFlags, axisFlags);
            ImPlot::SetupAxisLimits(ImAxis_X1, xMin, 0.0f, ImGuiCond_Always);
            const float vramMax = (latest.vramTotalMB > 0) ? static_cast<float>(latest.vramTotalMB) : 16384.0f;
            ImPlot::SetupAxisLimits(ImAxis_Y1, 0.0f, vramMax, ImGuiCond_Always);
            ImPlot::PlotLine("VRAM Used", m_timeRelSec.data(), m_vramUsed.data(), n);
            ImPlot::EndPlot();
        }
    }
}
