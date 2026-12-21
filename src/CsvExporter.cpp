#include "CsvExporter.h"

#include <chrono>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>

std::string CsvExporter::makeTimestampString() {
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    std::tm tmBuf{};
    #ifdef _WIN32
    localtime_s(&tmBuf, &t);
    #else
    localtime_r(&t, &tmBuf);
    #endif
    std::ostringstream oss;
    oss << std::put_time(&tmBuf, "%Y%m%d_%H%M%S");
    return oss.str();
}

bool CsvExporter::exportTelemetryHistory(const GpuDeviceInfo& device,
                                         const std::vector<GpuMetrics>& history,
                                         std::string& outFilePath) {
    if (history.empty()) return false;

    outFilePath = "telemetry_" + makeTimestampString() + ".csv";
    std::ofstream file(outFilePath);
    if (!file.is_open()) return false;

    file << "gpu_name,vendor,timestamp_ms,rel_time_sec,gpu_util_pct,mem_ctrl_util_pct,"
    "vram_used_mb,vram_total_mb,temp_core_c,temp_hotspot_c,"
    "power_draw_w,power_limit_w,total_energy_j,core_clock_mhz,mem_clock_mhz,fan_speed\n";

    const uint64_t baseTs = history.front().timestampMs;
    file << std::fixed << std::setprecision(3);

    for (const auto& s : history) {
        const double relSec = static_cast<double>(s.timestampMs - baseTs) / 1000.0;
        file << "\"" << device.name << "\","
        << "\"" << device.vendor << "\","
        << s.timestampMs << ","
        << relSec << ","
        << s.gpuUtilPercent << ","
        << s.memCtrlUtilPercent << ","
        << s.vramUsedMB << ","
        << s.vramTotalMB << ","
        << s.tempCoreC << ","
        << s.tempHotspotC << ","
        << s.powerDrawW << ","
        << s.powerLimitW << ","
        << s.totalEnergyJ << ","
        << s.coreClockMHz << ","
        << s.memClockMHz << ","
        << s.fanSpeedRPM << "\n";
    }

    return file.good();
                                         }

                                         bool CsvExporter::exportProfilingSession(const GpuDeviceInfo& device,
                                                                                  const ProfilingSession& session,
                                                                                  std::string& outFilePath) {
                                             if (!session.hasData) return false;

                                             outFilePath = "profiling_sessions.csv";
                                             const bool fileExists = std::filesystem::exists(outFilePath);

                                             std::ofstream file(outFilePath, std::ios::app);
                                             if (!file.is_open()) return false;

                                             if (!fileExists) {
                                                 file << "saved_at,gpu_name,vendor,process_name,pid,duration_sec,"
                                                 "consumed_energy_j,avg_power_w,peak_gpu_util_pct,peak_vram_mb\n";
                                             }

                                             file << std::fixed << std::setprecision(3);
                                             file << makeTimestampString() << ","
                                             << "\"" << device.name << "\","
                                             << "\"" << device.vendor << "\","
                                             << "\"" << session.processName << "\","
                                             << session.targetPid << ","
                                             << (static_cast<double>(session.durationMs) / 1000.0) << ","
                                             << session.consumedEnergyJ << ","
                                             << session.avgPowerW << ","
                                             << session.peakGpuUtilPercent << ","
                                             << session.peakVramMB << "\n";

                                             return file.good();
                                                                                  }
