#pragma once

#include <cstddef>
#include <cstdint>

struct AppConfig {
    uint32_t pollingIntervalMs = 250;
    size_t selectedGpuIdx = 0;

    // Visibility toggles for charts
    bool showUtilChart = true;
    bool showTempChart = true;
    bool showPowerChart = true;
    bool showVramChart = true;

    // Desktop transparent overlay settings
    bool overlayEnabled = false;
    bool overlayClickThrough = false;
    float overlayOpacity = 0.65f;
};
