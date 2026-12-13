#pragma once

#include "DynamicLibrary.h"
#include "IGpuMonitor.h" // Adjust include path if needed

class NvidiaMonitor : public IGpuMonitor {
public:
    explicit NvidiaMonitor(unsigned int deviceIndex = 0);
    ~NvidiaMonitor() override;

    bool init() override;
    bool isAvailable() const override { return m_initialized; }
    GpuDeviceInfo getDeviceInfo() const override { return m_deviceInfo; }
    bool pollMetrics(GpuMetrics& out) override;
    bool getActiveProcesses(std::vector<ProcessGpuInfo>& out) override;

private:
    unsigned int m_deviceIndex = 0;
    bool m_initialized = false;
    DynamicLibrary m_nvmlLib;
    void* m_deviceHandle = nullptr;
    GpuDeviceInfo m_deviceInfo;

    // Function pointers loaded dynamically from NVML
    int (*m_nvmlShutdown)() = nullptr;
    int (*m_nvmlDeviceGetUtilizationRates)(void*, void*) = nullptr;
    int (*m_nvmlDeviceGetMemoryInfo)(void*, void*) = nullptr;
    int (*m_nvmlDeviceGetTemperature)(void*, int, unsigned int*) = nullptr;
    int (*m_nvmlDeviceGetPowerUsage)(void*, unsigned int*) = nullptr;
    int (*m_nvmlDeviceGetEnforcedPowerLimit)(void*, unsigned int*) = nullptr;
    int (*m_nvmlDeviceGetTotalEnergyConsumption)(void*, unsigned long long*) = nullptr;
    int (*m_nvmlDeviceGetClockInfo)(void*, int, unsigned int*) = nullptr;
    int (*m_nvmlDeviceGetFanSpeed)(void*, unsigned int*) = nullptr;
};
