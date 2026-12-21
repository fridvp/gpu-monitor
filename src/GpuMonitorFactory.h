#pragma once

#include <memory>
#include <vector>

#include "IGpuMonitor.h"

class GpuMonitorFactory {
public:
    // Probes all supported vendor backends and returns initialized monitors
    static std::vector<std::unique_ptr<IGpuMonitor>> discoverMonitors();
};
