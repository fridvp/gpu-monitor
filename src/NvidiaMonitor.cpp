#include "NvidiaMonitor.h"

#include <chrono>

namespace {
    // Minimal NVML C-API definitions (avoids requiring CUDA Toolkit headers at build time)
    constexpr int NVML_SUCCESS = 0;
    constexpr int NVML_TEMPERATURE_GPU = 0;
    constexpr int NVML_CLOCK_GRAPHICS = 0;
    constexpr int NVML_CLOCK_MEM = 2;

    struct NvmlUtilization {
        unsigned int gpu;
        unsigned int memory;
    };

    struct NvmlMemory {
        unsigned long long total;
        unsigned long long free;
        unsigned long long used;
    };

    uint64_t getCurrentTimestampMs() {
        using namespace std::chrono;
        return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
    }
} // namespace

NvidiaMonitor::NvidiaMonitor(unsigned int deviceIndex)
: m_deviceIndex(deviceIndex) {}

NvidiaMonitor::~NvidiaMonitor() {
    if (m_initialized && m_nvmlShutdown) {
        m_nvmlShutdown();
    }
}

bool NvidiaMonitor::init() {
    #ifdef _WIN32
    if (!m_nvmlLib.load("nvml.dll")) return false;
    #else
    if (!m_nvmlLib.load("libnvidia-ml.so.1")) {
        if (!m_nvmlLib.load("libnvidia-ml.so")) return false;
    }
    #endif

    // Load core lifecycle symbols
    using InitFn = int (*)();
    using GetHandleFn = int (*)(unsigned int, void**);
    using GetNameFn = int (*)(void*, char*, unsigned int);
    using GetDriverFn = int (*)(char*, unsigned int);

    auto nvmlInit = m_nvmlLib.getSymbol<InitFn>("nvmlInit_v2");
    m_nvmlShutdown = m_nvmlLib.getSymbol<InitFn>("nvmlShutdown");
    auto getHandle = m_nvmlLib.getSymbol<GetHandleFn>("nvmlDeviceGetHandleByIndex_v2");
    auto getName = m_nvmlLib.getSymbol<GetNameFn>("nvmlDeviceGetName");
    auto getDriver = m_nvmlLib.getSymbol<GetDriverFn>("nvmlSystemGetDriverVersion");

    if (!nvmlInit || !m_nvmlShutdown || !getHandle) {
        return false;
    }

    if (nvmlInit() != NVML_SUCCESS) {
        return false;
    }

    if (getHandle(m_deviceIndex, &m_deviceHandle) != NVML_SUCCESS) {
        m_nvmlShutdown();
        return false;
    }

    // Load telemetry symbols (optional ones can remain nullptr if unsupported)
    m_nvmlDeviceGetUtilizationRates = m_nvmlLib.getSymbol<int (*)(void*, void*)>("nvmlDeviceGetUtilizationRates");
    m_nvmlDeviceGetMemoryInfo = m_nvmlLib.getSymbol<int (*)(void*, void*)>("nvmlDeviceGetMemoryInfo");
    m_nvmlDeviceGetTemperature = m_nvmlLib.getSymbol<int (*)(void*, int, unsigned int*)>("nvmlDeviceGetTemperature");
    m_nvmlDeviceGetPowerUsage = m_nvmlLib.getSymbol<int (*)(void*, unsigned int*)>("nvmlDeviceGetPowerUsage");
    m_nvmlDeviceGetEnforcedPowerLimit = m_nvmlLib.getSymbol<int (*)(void*, unsigned int*)>("nvmlDeviceGetEnforcedPowerLimit");
    m_nvmlDeviceGetTotalEnergyConsumption = m_nvmlLib.getSymbol<int (*)(void*, unsigned long long*)>("nvmlDeviceGetTotalEnergyConsumption");
    m_nvmlDeviceGetClockInfo = m_nvmlLib.getSymbol<int (*)(void*, int, unsigned int*)>("nvmlDeviceGetClockInfo");
    m_nvmlDeviceGetFanSpeed = m_nvmlLib.getSymbol<int (*)(void*, unsigned int*)>("nvmlDeviceGetFanSpeed");

    // Populate static device info
    m_deviceInfo.id = "nvidia:" + std::to_string(m_deviceIndex);
    m_deviceInfo.vendor = "NVIDIA";

    char nameBuf[96] = {};
    if (getName && getName(m_deviceHandle, nameBuf, sizeof(nameBuf)) == NVML_SUCCESS) {
        m_deviceInfo.name = nameBuf;
    }

    char driverBuf[80] = {};
    if (getDriver && getDriver(driverBuf, sizeof(driverBuf)) == NVML_SUCCESS) {
        m_deviceInfo.driverVersion = driverBuf;
    }

    m_initialized = true;
    return true;
}

bool NvidiaMonitor::pollMetrics(GpuMetrics& out) {
    if (!m_initialized) return false;

    out = GpuMetrics{};
    out.timestampMs = getCurrentTimestampMs();

    NvmlUtilization util{};
    if (m_nvmlDeviceGetUtilizationRates &&
        m_nvmlDeviceGetUtilizationRates(m_deviceHandle, &util) == NVML_SUCCESS) {
        out.gpuUtilPercent = static_cast<float>(util.gpu);
    out.memCtrlUtilPercent = static_cast<float>(util.memory);
        }

        NvmlMemory mem{};
        if (m_nvmlDeviceGetMemoryInfo &&
            m_nvmlDeviceGetMemoryInfo(m_deviceHandle, &mem) == NVML_SUCCESS) {
            out.vramUsedMB = mem.used / (1024 * 1024);
        out.vramTotalMB = mem.total / (1024 * 1024);
            }

            unsigned int temp = 0;
            if (m_nvmlDeviceGetTemperature &&
                m_nvmlDeviceGetTemperature(m_deviceHandle, NVML_TEMPERATURE_GPU, &temp) == NVML_SUCCESS) {
                out.tempCoreC = static_cast<float>(temp);
                }

                unsigned int powerMw = 0;
            if (m_nvmlDeviceGetPowerUsage &&
                m_nvmlDeviceGetPowerUsage(m_deviceHandle, &powerMw) == NVML_SUCCESS) {
                out.powerDrawW = static_cast<float>(powerMw) / 1000.0f;
                }

                unsigned int limitMw = 0;
            if (m_nvmlDeviceGetEnforcedPowerLimit &&
                m_nvmlDeviceGetEnforcedPowerLimit(m_deviceHandle, &limitMw) == NVML_SUCCESS) {
                out.powerLimitW = static_cast<float>(limitMw) / 1000.0f;
                }

                unsigned long long energyMj = 0;
            if (m_nvmlDeviceGetTotalEnergyConsumption &&
                m_nvmlDeviceGetTotalEnergyConsumption(m_deviceHandle, &energyMj) == NVML_SUCCESS) {
                out.totalEnergyJ = static_cast<double>(energyMj) / 1000.0;
                }

                unsigned int clockMHz = 0;
            if (m_nvmlDeviceGetClockInfo) {
                if (m_nvmlDeviceGetClockInfo(m_deviceHandle, NVML_CLOCK_GRAPHICS, &clockMHz) == NVML_SUCCESS) {
                    out.coreClockMHz = clockMHz;
                }
                if (m_nvmlDeviceGetClockInfo(m_deviceHandle, NVML_CLOCK_MEM, &clockMHz) == NVML_SUCCESS) {
                    out.memClockMHz = clockMHz;
                }
            }

            unsigned int fanPercent = 0;
            if (m_nvmlDeviceGetFanSpeed &&
                m_nvmlDeviceGetFanSpeed(m_deviceHandle, &fanPercent) == NVML_SUCCESS) {
                // Note: NVML returns fan speed in % (0-100)
                out.fanSpeedRPM = fanPercent;
                }

                return true;
}

bool NvidiaMonitor::getActiveProcesses(std::vector<ProcessGpuInfo>& out) {
    out.clear();
    // Will be implemented in Step 5 (Process Profiler)
    return m_initialized;
}
