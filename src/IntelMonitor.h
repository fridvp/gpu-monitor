#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "IGpuMonitor.h"

class IntelMonitor : public IGpuMonitor {
public:
    explicit IntelMonitor(unsigned int deviceIndex = 0);
    ~IntelMonitor() override = default;

    bool init() override;
    bool isAvailable() const override { return m_initialized; }
    GpuDeviceInfo getDeviceInfo() const override { return m_deviceInfo; }
    bool pollMetrics(GpuMetrics& out) override;
    bool getActiveProcesses(std::vector<ProcessGpuInfo>& out) override;

private:
    unsigned int m_deviceIndex = 0;
    bool m_initialized = false;
    GpuDeviceInfo m_deviceInfo;

    // Software energy integration fallback (when no hardware energy counter is exposed)
    uint64_t m_lastPollTsMs = 0;
    double m_integratedEnergyJ = 0.0;

    #ifdef __linux__
    std::string m_cardPath;
    std::string m_devicePath;
    std::string m_hwmonPath;
    #endif
};
