#pragma once

#include <GLFW/glfw3.h>
#include "imgui.h"

#include "AppConfig.h"
#include "ProcessProfiler.h"
#include "TelemetryCollector.h"

class OverlayWindow {
public:
    OverlayWindow() = default;
    ~OverlayWindow();

    OverlayWindow(const OverlayWindow&) = delete;
    OverlayWindow& operator=(const OverlayWindow&) = delete;

    // Creates, updates, or destroys the overlay window based on AppConfig
    void update(TelemetryCollector& collector, const ProcessProfiler& profiler, AppConfig& config);
    void destroy();

private:
    bool create(const AppConfig& config);
    void handleDragging(const AppConfig& config);
    void renderContent(TelemetryCollector& collector, const ProcessProfiler& profiler, const AppConfig& config);

    GLFWwindow* m_window = nullptr;
    ImGuiContext* m_imguiCtx = nullptr;
    bool m_clickThrough = false;

    // Native GLFW drag state
    bool m_isDragging = false;
    double m_dragOffsetX = 0.0;
    double m_dragOffsetY = 0.0;
};
