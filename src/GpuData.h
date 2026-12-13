#pragma once

#include <cstdint>
#include <string>

struct GpuMetrics {
    uint64_t timestampMs = 0;
    float gpuUtilPercent = 0.0f;
    float memCtrlUtilPercent = 0.0f;
    uint64_t vramUsedMB = 0;
    uint64_t vramTotalMB = 0;
    float tempCoreC = 0.0f;
    float tempHotspotC = 0.0f;
    float powerDrawW = 0.0f;
    float powerLimitW = 0.0f;
    double totalEnergyJ = 0.0;
    uint32_t coreClockMHz = 0;
    uint32_t memClockMHz = 0;
    uint32_t fanSpeedRPM = 0;
};

struct GpuDeviceInfo {
    std::string id;
    std::string name;
    std::string vendor;
    std::string driverVersion;
};

struct ProcessGpuInfo {
    uint32_t pid = 0;
    std::string processName;
    uint64_t vramUsedMB = 0;
    bool isActive = false;
};
