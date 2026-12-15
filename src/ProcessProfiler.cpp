#include "ProcessProfiler.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <tlhelp32.h>
#else
#include <cerrno>
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
    std::vector<std::string> splitArgs(const std::string& args) {
        std::vector<std::string> tokens;
        std::istringstream iss(args);
        std::string token;
        while (iss >> token) {
            tokens.push_back(token);
        }
        return tokens;
    }

    std::string extractFileName(const std::string& path) {
        try {
            return std::filesystem::path(path).filename().string();
        } catch (...) {
            return path;
        }
    }
} // namespace

bool ProcessProfiler::launchAndProfile(const std::string& exePath, const std::string& args) {
    if (exePath.empty()) return false;

    uint32_t pid = 0;

    #ifdef _WIN32
    std::string cmdLine = "\"" + exePath + "\"";
    if (!args.empty()) {
        cmdLine += " " + args;
    }

    STARTUPINFOA si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};

    std::vector<char> cmdBuf(cmdLine.begin(), cmdLine.end());
    cmdBuf.push_back('\0');

    if (!CreateProcessA(nullptr, cmdBuf.data(), nullptr, nullptr, FALSE,
        0, nullptr, nullptr, &si, &pi)) {
        return false;
        }

        pid = static_cast<uint32_t>(pi.dwProcessId);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    #else
    pid_t childPid = fork();
    if (childPid < 0) {
        return false;
    }

    if (childPid == 0) {
        // Child process
        std::vector<std::string> argTokens = splitArgs(args);
        std::vector<char*> argv;
        argv.push_back(const_cast<char*>(exePath.c_str()));
        for (auto& t : argTokens) {
            argv.push_back(t.data());
        }
        argv.push_back(nullptr);

        execvp(exePath.c_str(), argv.data());
        _exit(127);
    }

    pid = static_cast<uint32_t>(childPid);
    #endif

    std::lock_guard<std::mutex> lock(m_mutex);
    m_session = ProfilingSession{};
    m_session.targetPid = pid;
    m_session.processName = extractFileName(exePath);
    m_session.isRunning = true;
    m_session.hasData = true;
    m_launchedByUs = true;
    m_lastSampleTsMs = 0;
    m_lastHwEnergyJ = 0.0;
    return true;
}

bool ProcessProfiler::attachToPid(uint32_t pid, const std::string& processName) {
    if (pid == 0) return false;

    m_launchedByUs = false;
    if (!isProcessAlive(pid)) {
        return false;
    }

    std::lock_guard<std::mutex> lock(m_mutex);
    m_session = ProfilingSession{};
    m_session.targetPid = pid;
    m_session.processName = processName.empty() ? ("PID " + std::to_string(pid)) : processName;
    m_session.isRunning = true;
    m_session.hasData = true;
    m_lastSampleTsMs = 0;
    m_lastHwEnergyJ = 0.0;
    return true;
}

void ProcessProfiler::stopSession() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_session.isRunning = false;
}

void ProcessProfiler::update(const GpuMetrics& sample) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_session.isRunning) return;

    // Auto-stop if the profiled process has exited
    if (!isProcessAlive(m_session.targetPid)) {
        m_session.isRunning = false;
        return;
    }

    // First sample initializes the baseline timestamps and counters
    if (m_lastSampleTsMs == 0) {
        m_session.startTimeMs = sample.timestampMs;
        m_lastSampleTsMs = sample.timestampMs;
        m_lastHwEnergyJ = sample.totalEnergyJ;
        m_session.peakGpuUtilPercent = sample.gpuUtilPercent;
        m_session.peakVramMB = sample.vramUsedMB;
        return;
    }

    if (sample.timestampMs <= m_lastSampleTsMs) {
        return;
    }

    const double dtSec = static_cast<double>(sample.timestampMs - m_lastSampleTsMs) / 1000.0;
    m_lastSampleTsMs = sample.timestampMs;
    m_session.durationMs = sample.timestampMs - m_session.startTimeMs;

    // Prefer hardware energy counter delta (e.g. NVML); fallback to power integration
    double deltaJ = 0.0;
    if (sample.totalEnergyJ > 0.0 && m_lastHwEnergyJ > 0.0 && sample.totalEnergyJ >= m_lastHwEnergyJ) {
        deltaJ = sample.totalEnergyJ - m_lastHwEnergyJ;
    } else {
        deltaJ = static_cast<double>(sample.powerDrawW) * dtSec;
    }
    m_lastHwEnergyJ = sample.totalEnergyJ;

    m_session.consumedEnergyJ += deltaJ;

    const double totalSec = static_cast<double>(m_session.durationMs) / 1000.0;
    if (totalSec > 0.0) {
        m_session.avgPowerW = static_cast<float>(m_session.consumedEnergyJ / totalSec);
    }

    m_session.peakGpuUtilPercent = std::max(m_session.peakGpuUtilPercent, sample.gpuUtilPercent);
    m_session.peakVramMB = std::max(m_session.peakVramMB, sample.vramUsedMB);
}

ProfilingSession ProcessProfiler::getSessionSummary() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_session;
}

bool ProcessProfiler::isProcessAlive(uint32_t pid) {
    #ifdef _WIN32
    HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!hProc) return false;
    DWORD exitCode = 0;
    bool alive = (GetExitCodeProcess(hProc, &exitCode) && exitCode == STILL_ACTIVE);
    CloseHandle(hProc);
    return alive;
    #else
    if (m_launchedByUs) {
        int status = 0;
        pid_t res = waitpid(static_cast<pid_t>(pid), &status, WNOHANG);
        if (res == 0) return true;  // Still running
        return false;               // Exited or error
    }
    return (kill(static_cast<pid_t>(pid), 0) == 0 || errno == EPERM);
    #endif
}

std::vector<ProcessGpuInfo> ProcessProfiler::listRunningProcesses() {
    std::vector<ProcessGpuInfo> result;

    #ifdef _WIN32
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return result;

    PROCESSENTRY32 pe{};
    pe.dwSize = sizeof(pe);
    if (Process32First(snapshot, &pe)) {
        do {
            ProcessGpuInfo info{};
            info.pid = static_cast<uint32_t>(pe.th32ProcessID);
            info.processName = pe.szExeFile;
            info.isActive = true;
            if (info.pid != 0) {
                result.push_back(std::move(info));
            }
        } while (Process32Next(snapshot, &pe));
    }
    CloseHandle(snapshot);
    #else
    namespace fs = std::filesystem;
    std::error_code ec;
    for (const auto& entry : fs::directory_iterator("/proc", ec)) {
        if (!entry.is_directory(ec)) continue;
        std::string dirName = entry.path().filename().string();
        if (dirName.empty() || !std::all_of(dirName.begin(), dirName.end(), ::isdigit)) {
            continue;
        }

        ProcessGpuInfo info{};
        info.pid = static_cast<uint32_t>(std::stoul(dirName));
        info.isActive = true;

        std::ifstream commFile(entry.path() / "comm");
        if (commFile && std::getline(commFile, info.processName)) {
            result.push_back(std::move(info));
        }
    }
    #endif

    // Sort alphabetically by process name for easier UI selection
    std::sort(result.begin(), result.end(), [](const ProcessGpuInfo& a, const ProcessGpuInfo& b) {
        return a.processName < b.processName;
    });

    return result;
}
