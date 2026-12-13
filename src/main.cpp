#include <cmath>
#include <cstdio>
#include <vector>

#include <GLFW/glfw3.h>
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include "implot.h"

#include "IGpuMonitor.h"
#include "NvidiaMonitor.h"
#include "TelemetryCollector.h"
static void glfwErrorCallback(int error, const char* description) {
    std::fprintf(stderr, "GLFW Error %d: %s\n", error, description);
}

int main() {
    glfwSetErrorCallback(glfwErrorCallback);
    if (!glfwInit()) {
        return 1;
    }

    // OpenGL 3.3 Core
    const char* glslVersion = "#version 330";
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(1000, 650, "GPU Telemetry Monitor", nullptr, nullptr);
    if (!window) {
        glfwTerminate();
        return 1;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1); // VSync

    // Implot/gui init
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImPlot::CreateContext();

    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    ImGui::StyleColorsDark();

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init(glslVersion);

    // Testing data for ImPlot
    std::vector<float> xs(100), ys(100);
    for (int i = 0; i < 100; ++i) {
        xs[i] = static_cast<float>(i);
        ys[i] = 50.0f + 25.0f * std::sin(i * 0.15f);
    }
    TelemetryCollector collector(300); // Store last 300 samples
    auto nv = std::make_unique<NvidiaMonitor>(0);
    if (nv->init()) {
        collector.addMonitor(std::move(nv));
    }
    collector.setPollingIntervalMs(250);
    collector.start();
    // Main cycle
    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        // stretching the imgui window for the whole GLFW area
        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(io.DisplaySize);
        ImGui::Begin("GPU Telemetry Monitor", nullptr,
                     ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse);

        if (auto latest = collector.getLatest(0)) {
            ImGui::Text("GPU: %.0f%% | Temp: %.0f C | VRAM: %lu / %lu MB | Power: %.1f W",
                        latest->gpuUtilPercent, latest->tempCoreC,
                        latest->vramUsedMB, latest->vramTotalMB, latest->powerDrawW);
        }
        ImGui::Separator();

        if (ImPlot::BeginPlot("Test Signal (ImPlot Check)", ImVec2(-1, 300))) {
            ImPlot::SetupAxes("Time (ticks)", "Load (%)");
            ImPlot::SetupAxisLimits(ImAxis_Y1, 0, 100);
            ImPlot::PlotLine("Mock GPU", xs.data(), ys.data(), static_cast<int>(xs.size()));
            ImPlot::EndPlot();
        }

        ImGui::End();

        // Render
        ImGui::Render();
        int displayW, displayH;
        glfwGetFramebufferSize(window, &displayW, &displayH);
        glViewport(0, 0, displayW, displayH);
        glClearColor(0.10f, 0.10f, 0.12f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(window);
    }

    // Cleaning
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImPlot::DestroyContext();
    ImGui::DestroyContext();

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
