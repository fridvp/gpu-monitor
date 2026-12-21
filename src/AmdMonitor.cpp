#include "AmdMonitor.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dxgi1_4.h>
#include <wrl/client.h>
#endif

namespace {
    uint64_t getCurrentTimestampMs() {
        using namespace std::chrono;
        return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
    }

    #ifdef __linux__
    bool readTextFile(const std::string& path, std::string& out) {
        std::ifstream file(path);
        if (!file.is_open()) return false;
        std::getline(file, out);
        return !out.empty();
    }

    bool readUint64File(const std::string& path, uint64_t& out) {
        std::ifstream file(path);
        if (!file.is_open()) return false;
        file >> out;
        return !file.fail();
    }

    std::string findHwmonDir(const std::string& devicePath) {
        namespace fs = std::filesystem;
        std::error_code ec;
        fs::path hwmonRoot = fs::path(devicePath) / "hwmon";
        if (!fs::exists(hwmonRoot, ec)) return "";

        for (const auto& entry : fs::directory_iterator(hwmonRoot, ec)) {
            if (entry.is_directory(ec)) {
                return entry.path().string();
            }
        }
        return "";
    }
    #endif
} // namespace

AmdMonitor::AmdMonitor(unsigned int deviceIndex)
: m_deviceIndex(deviceIndex) {}

bool AmdMonitor::init() {
    #ifdef __linux__
    namespace fs = std::filesystem;
    std::error_code ec;
    unsigned int foundIdx = 0;

    for (const auto& entry : fs::directory_iterator("/sys/class/drm", ec)) {
        std::string name = entry.path().filename().string();
        // Match card0, card1, ... (skip renderD* and card0-DP-1)
        if (name.rfind("card", 0) != 0 || name.find('-') != std::string::npos) {
            continue;
        }

        std::string devPath = (entry.path() / "device").string();
        std::string vendorHex;
        if (!readTextFile(devPath + "/vendor", vendorHex)) continue;

        // PCI Vendor ID for AMD is 0x1002
        if (vendorHex == "0x1002") {
            if (foundIdx == m_deviceIndex) {
                m_devicePath = devPath;
                m_hwmonPath = findHwmonDir(devPath);

                m_deviceInfo.id = "amd:" + std::to_string(m_deviceIndex);
                m_deviceInfo.vendor = "AMD";
                m_deviceInfo.name = "AMD Radeon GPU (" + name + ")";
                m_deviceInfo.driverVersion = "amdgpu (sysfs)";

                m_initialized = true;
                return true;
            }
            ++foundIdx;
        }
    }
    return false;
    #elif defined(_WIN32)
    using Microsoft::WRL::ComPtr;
    ComPtr<IDXGIFactory4> factory;
    if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) return false;

    ComPtr<IDXGIAdapter1> adapter;
    unsigned int foundIdx = 0;
    for (UINT i = 0; factory->EnumAdapters1(i, &adapter) != DXGI_ERROR_NOT_FOUND; ++i) {
        DXGI_ADAPTER_DESC1 desc{};
        adapter->GetDesc1(&desc);
        // PCI Vendor ID for AMD is 0x1002
        if (desc.VendorId == 0x1002 && !(desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)) {
            if (foundIdx == m_deviceIndex) {
                char nameBuf[128] = {};
                WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1, nameBuf, sizeof(nameBuf), nullptr, nullptr);
                m_deviceInfo.id = "amd:" + std::to_string(m_deviceIndex);
                m_deviceInfo.vendor = "AMD";
                m_deviceInfo.name = nameBuf;
                m_deviceInfo.driverVersion = "DXGI";
                m_initialized = true;
                return true;
            }
            ++foundIdx;
        }
        adapter.Reset();
    }
    return false;
    #else
    return false;
    #endif
}

bool AmdMonitor::pollMetrics(GpuMetrics& out) {
    if (!m_initialized) return false;

    out = GpuMetrics{};
    out.timestampMs = getCurrentTimestampMs();

    #ifdef __linux__
    uint64_t val = 0;
    bool hasHwEnergy = false;

    if (readUint64File(m_devicePath + "/gpu_busy_percent", val)) {
        out.gpuUtilPercent = static_cast<float>(val);
    }
    if (readUint64File(m_devicePath + "/mem_busy_percent", val)) {
        out.memCtrlUtilPercent = static_cast<float>(val);
    }
    if (readUint64File(m_devicePath + "/mem_info_vram_used", val)) {
        out.vramUsedMB = val / (1024 * 1024);
    }
    if (readUint64File(m_devicePath + "/mem_info_vram_total", val)) {
        out.vramTotalMB = val / (1024 * 1024);
    }

    if (!m_hwmonPath.empty()) {
        // Temperature is reported in millidegrees Celsius
        if (readUint64File(m_hwmonPath + "/temp1_input", val)) {
            out.tempCoreC = static_cast<float>(val) / 1000.0f;
        }
        if (readUint64File(m_hwmonPath + "/temp2_input", val)) {
            out.tempHotspotC = static_cast<float>(val) / 1000.0f;
        }
        // Power is reported in microwatts
        if (readUint64File(m_hwmonPath + "/power1_average", val) ||
            readUint64File(m_hwmonPath + "/power1_input", val)) {
            out.powerDrawW = static_cast<float>(val) / 1000000.0f;
            }
            if (readUint64File(m_hwmonPath + "/power1_cap", val)) {
                out.powerLimitW = static_cast<float>(val) / 1000000.0f;
            }
            // Hardware energy counter in microjoules (if exposed by driver)
            if (readUint64File(m_hwmonPath + "/energy1_input", val)) {
                out.totalEnergyJ = static_cast<double>(val) / 1000000.0;
                hasHwEnergy = true;
            }
            // Frequencies are reported in Hz (freq1 = SCLK / core, freq2 = MCLK / memory)
            if (readUint64File(m_hwmonPath + "/freq1_input", val)) {
                out.coreClockMHz = static_cast<uint32_t>(val / 1000000);
            }
            if (readUint64File(m_hwmonPath + "/freq2_input", val)) {
                out.memClockMHz = static_cast<uint32_t>(val / 1000000);
            }
            if (readUint64File(m_hwmonPath + "/fan1_input", val)) {
                out.fanSpeedRPM = static_cast<uint32_t>(val);
            }
    }

    // Fallback: software energy integration (E += P * dt) if no hardware counter is available
    if (!hasHwEnergy) {
        if (m_lastPollTsMs > 0 && out.timestampMs > m_lastPollTsMs && out.powerDrawW > 0.0f) {
            const double dtSec = static_cast<double>(out.timestampMs - m_lastPollTsMs) / 1000.0;
            m_integratedEnergyJ += static_cast<double>(out.powerDrawW) * dtSec;
        }
        out.totalEnergyJ = m_integratedEnergyJ;
    }
    m_lastPollTsMs = out.timestampMs;

    return true;
    #elif defined(_WIN32)
    using Microsoft::WRL::ComPtr;
    ComPtr<IDXGIFactory4> factory;
    if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) return false;

    ComPtr<IDXGIAdapter1> adapter;
    unsigned int foundIdx = 0;
    for (UINT i = 0; factory->EnumAdapters1(i, &adapter) != DXGI_ERROR_NOT_FOUND; ++i) {
        DXGI_ADAPTER_DESC1 desc{};
        adapter->GetDesc1(&desc);
        if (desc.VendorId == 0x1002 && !(desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)) {
            if (foundIdx == m_deviceIndex) {
                out.vramTotalMB = desc.DedicatedVideoMemory / (1024 * 1024);
                ComPtr<IDXGIAdapter3> adapter3;
                if (SUCCEEDED(adapter.As(&adapter3))) {
                    DXGI_QUERY_VIDEO_MEMORY_INFO memInfo{};
                    if (SUCCEEDED(adapter3->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &memInfo))) {
                        out.vramUsedMB = memInfo.CurrentUsage / (1024 * 1024);
                    }
                }
                return true;
            }
            ++foundIdx;
        }
        adapter.Reset();
    }
    return false;
    #else
    return false;
    #endif
}

bool AmdMonitor::getActiveProcesses(std::vector<ProcessGpuInfo>& out) {
    out.clear();
    return m_initialized;
}
