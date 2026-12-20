#include "OverlayWindow.h"

#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

OverlayWindow::~OverlayWindow() {
    destroy();
}

bool OverlayWindow::create(const AppConfig& config) {
    if (m_window) return true;

    GLFWwindow* prevWindow = glfwGetCurrentContext();
    ImGuiContext* prevCtx = ImGui::GetCurrentContext();

    glfwDefaultWindowHints();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    // Transparent, borderless, always-on-top overlay hints
    glfwWindowHint(GLFW_TRANSPARENT_FRAMEBUFFER, GLFW_TRUE);
    glfwWindowHint(GLFW_DECORATED, GLFW_FALSE);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);
    glfwWindowHint(GLFW_FLOATING, GLFW_TRUE);
    glfwWindowHint(GLFW_FOCUS_ON_SHOW, GLFW_FALSE);
    glfwWindowHint(GLFW_MOUSE_PASSTHROUGH, config.overlayClickThrough ? GLFW_TRUE : GLFW_FALSE);

    m_window = glfwCreateWindow(280, 155, "GPU Overlay", nullptr, nullptr);
    if (!m_window) {
        glfwMakeContextCurrent(prevWindow);
        return false;
    }

    // Explicitly enforce borderless and always-on-top attributes after creation
    glfwSetWindowAttrib(m_window, GLFW_DECORATED, GLFW_FALSE);
    glfwSetWindowAttrib(m_window, GLFW_FLOATING, GLFW_TRUE);
    glfwSetWindowPos(m_window, 24, 24);
    m_clickThrough = config.overlayClickThrough;
    m_isDragging = false;

    glfwMakeContextCurrent(m_window);
    // VSync is already handled by the main window; disable here to avoid halving framerate
    glfwSwapInterval(0);

    m_imguiCtx = ImGui::CreateContext();
    ImGui::SetCurrentContext(m_imguiCtx);
    ImGui::StyleColorsDark();

    ImGui_ImplGlfw_InitForOpenGL(m_window, true);
    ImGui_ImplOpenGL3_Init("#version 330");

    // Restore main window context
    ImGui::SetCurrentContext(prevCtx);
    glfwMakeContextCurrent(prevWindow);
    return true;
}

void OverlayWindow::destroy() {
    if (!m_window) return;

    GLFWwindow* prevWindow = glfwGetCurrentContext();
    ImGuiContext* prevCtx = ImGui::GetCurrentContext();

    glfwMakeContextCurrent(m_window);
    ImGui::SetCurrentContext(m_imguiCtx);

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext(m_imguiCtx);
    m_imguiCtx = nullptr;

    glfwDestroyWindow(m_window);
    m_window = nullptr;
    m_isDragging = false;

    ImGui::SetCurrentContext(prevCtx);
    glfwMakeContextCurrent(prevWindow);
}

void OverlayWindow::handleDragging(const AppConfig& config) {
    if (config.overlayClickThrough) {
        m_isDragging = false;
        return;
    }

    const bool leftPressed = (glfwGetMouseButton(m_window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS);
    if (leftPressed) {
        double cursorX = 0.0, cursorY = 0.0;
        glfwGetCursorPos(m_window, &cursorX, &cursorY);

        if (!m_isDragging) {
            // Start dragging from the grabbed point inside the overlay
            m_isDragging = true;
            m_dragOffsetX = cursorX;
            m_dragOffsetY = cursorY;
        } else {
            int winX = 0, winY = 0;
            glfwGetWindowPos(m_window, &winX, &winY);
            const int newX = winX + static_cast<int>(cursorX - m_dragOffsetX);
            const int newY = winY + static_cast<int>(cursorY - m_dragOffsetY);
            glfwSetWindowPos(m_window, newX, newY);
        }
    } else {
        m_isDragging = false;
    }
}

void OverlayWindow::update(TelemetryCollector& collector, const ProcessProfiler& profiler, AppConfig& config) {
    if (config.overlayEnabled && !m_window) {
        if (!create(config)) {
            config.overlayEnabled = false;
            return;
        }
    } else if (!config.overlayEnabled && m_window) {
        destroy();
        return;
    }

    if (!m_window) return;

    if (glfwWindowShouldClose(m_window)) {
        config.overlayEnabled = false;
        destroy();
        return;
    }

    // Update click-through attribute dynamically
    if (m_clickThrough != config.overlayClickThrough) {
        m_clickThrough = config.overlayClickThrough;
        glfwSetWindowAttrib(m_window, GLFW_MOUSE_PASSTHROUGH, m_clickThrough ? GLFW_TRUE : GLFW_FALSE);
    }

    handleDragging(config);

    GLFWwindow* prevWindow = glfwGetCurrentContext();
    ImGuiContext* prevCtx = ImGui::GetCurrentContext();

    glfwMakeContextCurrent(m_window);
    ImGui::SetCurrentContext(m_imguiCtx);

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    renderContent(collector, profiler, config);

    ImGui::Render();
    int displayW, displayH;
    glfwGetFramebufferSize(m_window, &displayW, &displayH);
    glViewport(0, 0, displayW, displayH);
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f); // Fully transparent framebuffer
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

    glfwSwapBuffers(m_window);

    // Restore main window context
    ImGui::SetCurrentContext(prevCtx);
    glfwMakeContextCurrent(prevWindow);
}

void OverlayWindow::renderContent(TelemetryCollector& collector, const ProcessProfiler& profiler, const AppConfig& config) {
    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(io.DisplaySize);
    ImGui::SetNextWindowBgAlpha(config.overlayOpacity);

    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
    ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing;

    ImGui::Begin("##GpuOverlayHud", nullptr, flags);

    if (auto latest = collector.getLatest(config.selectedGpuIdx)) {
        GpuDeviceInfo info = collector.getDeviceInfo(config.selectedGpuIdx);
        ImGui::TextColored(ImVec4(0.4f, 0.85f, 1.0f, 1.0f), "%s", info.name.c_str());
        ImGui::Separator();

        ImGui::Text("GPU:  %.0f%%  |  Temp: %.0f C", latest->gpuUtilPercent, latest->tempCoreC);
        ImGui::Text("VRAM: %llu / %llu MB",
                    static_cast<unsigned long long>(latest->vramUsedMB),
                    static_cast<unsigned long long>(latest->vramTotalMB));
        ImGui::Text("Power: %.1f W  |  Clock: %u MHz", latest->powerDrawW, latest->coreClockMHz);
    } else {
        ImGui::Text("No GPU telemetry");
    }

    // Show active/last profiling session energy in Joules
    ProfilingSession session = profiler.getSessionSummary();
    if (session.hasData) {
        ImGui::Separator();
        const ImVec4 color = session.isRunning ? ImVec4(0.3f, 1.0f, 0.4f, 1.0f) : ImVec4(0.9f, 0.85f, 0.3f, 1.0f);
        ImGui::TextColored(color, "%s: %.2f J (%.1fs)",
                           session.processName.c_str(),
                           session.consumedEnergyJ,
                           static_cast<double>(session.durationMs) / 1000.0);
    }

    ImGui::End();
}
