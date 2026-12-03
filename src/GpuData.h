#pragma once
#include <string>
struct GpuMetrics {
    uint64_t timestampMs;
    float gpuUtilPercent;
    float memCtrlUtilPercent;
    uint64_t vramUsedMB;
    uint64_t vramTotalMB;
    float tempCoreC;
    float tempHotspotC;
    float powerDrawW;
    float powerLimitW;
    uint32_t coreClockMhz;
    uint32_t memClockMhz;
    uint32_t fanSpeedRPM;
};
struct GpuDeviceInfo{
    std::string id;
    std::string name;
    std::string vendor;
    std::string driverVersion;
};
