#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "IGpuMonitor.h"

#ifdef _WIN32
#include "DynamicLibrary.h"
#endif

class AmdMonitor : public IGpuMonitor {
public:
    explicit AmdMonitor(unsigned int deviceIndex = 0);
    ~AmdMonitor() override;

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
    std::string m_devicePath;
    std::string m_hwmonPath;
    #elif defined(_WIN32)
    bool initAdl();
    void shutdownAdl();

    DynamicLibrary m_adlLib;
    void* m_adlContext = nullptr;
    int m_adlAdapterIndex = -1;
    bool m_adlAvailable = false;

    using FnAdl2Destroy = int (*)(void*);
    using FnAdl2QueryPmLog = int (*)(void*, int, void*);

    FnAdl2Destroy m_fnAdl2Destroy = nullptr;
    FnAdl2QueryPmLog m_fnAdl2QueryPmLog = nullptr;
    #endif
};
