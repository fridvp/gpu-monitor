#pragma once

#include <vector>
#include "GpuData.h"

class IGpuMonitor {
public:
    virtual ~IGpuMonitor() = default;

    virtual bool init() = 0;
    virtual bool isAvailable() const = 0;
    virtual GpuDeviceInfo getDeviceInfo() const = 0;
    virtual bool pollMetrics(GpuMetrics& out) = 0;
    virtual bool getActiveProcesses(std::vector<ProcessGpuInfo>& out) = 0;
};
