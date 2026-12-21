cmake_minimum_required(VERSION 3.20)
project(GpuMonitor LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Optional sanitizer build for memory leak and UB detection (Linux GCC/Clang)
option(ENABLE_ASAN "Enable AddressSanitizer and LeakSanitizer" OFF)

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
    # Prevent <windows.h> min/max macros from breaking std::min/std::max
    target_compile_definitions(${PROJECT_NAME} PRIVATE
        NOMINMAX
        WIN32_LEAN_AND_MEAN
    )
endif()

if(MSVC)
    target_compile_options(${PROJECT_NAME} PRIVATE /W4 /utf-8)
    target_compile_definitions(${PROJECT_NAME} PRIVATE _CRT_SECURE_NO_WARNINGS)
    # Hide console window on Windows while keeping standard main() entry point
    target_link_options(${PROJECT_NAME} PRIVATE
        $<$<CONFIG:Release>:/SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup>
    )
else()
    target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra -Wpedantic)
    if(ENABLE_ASAN)
        target_compile_options(${PROJECT_NAME} PRIVATE -fsanitize=address,leak,undefined -fno-omit-frame-pointer -g)
        target_link_options(${PROJECT_NAME} PRIVATE -fsanitize=address,leak,undefined)
    elseif(CMAKE_BUILD_TYPE STREQUAL "Release")
        # Strip symbol table in Linux Release builds to reduce binary size
        target_link_options(${PROJECT_NAME} PRIVATE -s)
    endif()
endif()
