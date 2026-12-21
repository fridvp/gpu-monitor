#include "GpuMonitorFactory.h"

#include "AmdMonitor.h"
#include "IntelMonitor.h"
#include "NvidiaMonitor.h"

std::vector<std::unique_ptr<IGpuMonitor>> GpuMonitorFactory::discoverMonitors() {
    std::vector<std::unique_ptr<IGpuMonitor>> monitors;
    constexpr unsigned int kMaxDevicesPerVendor = 4;

    // 1. Discover NVIDIA GPUs
    for (unsigned int i = 0; i < kMaxDevicesPerVendor; ++i) {
        auto mon = std::make_unique<NvidiaMonitor>(i);
        if (!mon->init()) break;
        monitors.push_back(std::move(mon));
    }

    // 2. Discover AMD GPUs
    for (unsigned int i = 0; i < kMaxDevicesPerVendor; ++i) {
        auto mon = std::make_unique<AmdMonitor>(i);
        if (!mon->init()) break;
        monitors.push_back(std::move(mon));
    }

    // 3. Discover Intel GPUs
    for (unsigned int i = 0; i < kMaxDevicesPerVendor; ++i) {
        auto mon = std::make_unique<IntelMonitor>(i);
        if (!mon->init()) break;
        monitors.push_back(std::move(mon));
    }

    return monitors;
}
