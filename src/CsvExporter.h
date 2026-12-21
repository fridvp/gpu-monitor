#pragma once

#include <string>
#include <vector>

#include "GpuData.h"
#include "ProcessProfiler.h"

class CsvExporter {
public:
    // Exports telemetry ring buffer history to a timestamped CSV file
    static bool exportTelemetryHistory(const GpuDeviceInfo& device,
                                       const std::vector<GpuMetrics>& history,
                                       std::string& outFilePath);

    // Appends a profiling session summary row to profiling_sessions.csv
    static bool exportProfilingSession(const GpuDeviceInfo& device,
                                       const ProfilingSession& session,
                                       std::string& outFilePath);

private:
    static std::string makeTimestampString();
};
