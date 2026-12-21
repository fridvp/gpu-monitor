#include <cstdio>
#include <memory>

#include <GLFW/glfw3.h>
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include "implot.h"

#include "AppConfig.h"
#include "GpuMonitorFactory.h"
#include "MainWindow.h"
#include "OverlayWindow.h"
#include "ProcessProfiler.h"
#include "TelemetryCollector.h"

static void glfwErrorCallback(int error, const char* description) {
    std::fprintf(stderr, "GLFW Error %d: %s\n", error, description);
}

int main() {
    glfwSetErrorCallback(glfwErrorCallback);

    #ifdef __linux__
    // Wayland ignores GLFW_FLOATING (always-on-top) and window positioning for regular windows.
    // Prefer X11/XWayland so the transparent borderless overlay works reliably.
    if (glfwPlatformSupported(GLFW_PLATFORM_X11)) {
        glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_X11);
    }
    #endif

    if (!glfwInit()) {
        return 1;
    }

    // OpenGL 3.3 Core
    const char* glslVersion = "#version 330";
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(1100, 820, "GPU Telemetry Monitor", nullptr, nullptr);
    if (!window) {
        glfwTerminate();
        return 1;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1); // VSync

    // Initialize ImGui and ImPlot
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImPlot::CreateContext();

    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    ImGui::StyleColorsDark();

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init(glslVersion);

    // Initialize application state, profiler, overlay, and telemetry collector
    AppConfig config;
    MainWindow mainWindow;
    OverlayWindow overlayWindow;
    ProcessProfiler profiler;

    TelemetryCollector collector(300);
    auto discoveredMonitors = GpuMonitorFactory::discoverMonitors();
    for (auto& mon : discoveredMonitors) {
        collector.addMonitor(std::move(mon));
    }
    collector.setProfiler(&profiler);
    collector.setPollingIntervalMs(config.pollingIntervalMs);
    collector.start();

    // Main loop
    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();

        // Render main window
        glfwMakeContextCurrent(window);
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        mainWindow.render(collector, profiler, config);

        ImGui::Render();
        int displayW, displayH;
        glfwGetFramebufferSize(window, &displayW, &displayH);
        glViewport(0, 0, displayW, displayH);
        glClearColor(0.10f, 0.10f, 0.12f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(window);

        // Render transparent always-on-top overlay (if enabled)
        overlayWindow.update(collector, profiler, config);
    }

    // Cleanup
    overlayWindow.destroy();
    collector.stop();

    glfwMakeContextCurrent(window);
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImPlot::DestroyContext();
    ImGui::DestroyContext();

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
