cmake_minimum_required(VERSION 3.20)
project(GpuMonitor LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

# --- 1. GLFW ---
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG        3.4
    GIT_SHALLOW    TRUE
)

# --- 2. Dear ImGui ---
FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG        v1.90.9
    GIT_SHALLOW    TRUE
)

# --- 3. ImPlot ---
FetchContent_Declare(
    implot
    GIT_REPOSITORY https://github.com/epezent/implot.git
    GIT_TAG        v0.16
    GIT_SHALLOW    TRUE
)

FetchContent_MakeAvailable(glfw imgui implot)

# --- Static library for ImGui + ImPlot ---
add_library(imgui_implot STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
    ${implot_SOURCE_DIR}/implot.cpp
    ${implot_SOURCE_DIR}/implot_items.cpp
)

target_include_directories(imgui_implot PUBLIC
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
    ${implot_SOURCE_DIR}
)

find_package(OpenGL REQUIRED)
find_package(Threads REQUIRED)

target_link_libraries(imgui_implot PUBLIC
    glfw
    OpenGL::GL
)

# --- Main executable ---
add_executable(${PROJECT_NAME}
    src/main.cpp
    src/DynamicLibrary.cpp
    src/NvidiaMonitor.cpp
    src/AmdMonitor.cpp
    src/IntelMonitor.cpp
    src/GpuMonitorFactory.cpp
    src/TelemetryCollector.cpp
    src/ProcessProfiler.cpp
    src/CsvExporter.cpp
    src/MainWindow.cpp
    src/OverlayWindow.cpp
)

target_link_libraries(${PROJECT_NAME} PRIVATE
    imgui_implot
    Threads::Threads
    ${CMAKE_DL_LIBS}
)

if(WIN32)
    target_link_libraries(${PROJECT_NAME} PRIVATE dxgi)
endif()

if(MSVC)
    target_compile_options(${PROJECT_NAME} PRIVATE /W4)
else()
    target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra -Wpedantic)
endif()
