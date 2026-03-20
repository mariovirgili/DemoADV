// All comments in the code must always be in English.
#pragma once

#include <M5Unified.h>

namespace RainbowEffects {
    constexpr int MODE_COUNT = 13;

    void begin(M5Canvas* targetCanvas, int canvasWidth, int canvasHeight);
    void reset();
    void resetMode(int modeIndex);
    void setControls(float sensitivity, float response);
    void updateAudioData();
    void render(int modeIndex, float timeCounter);
}
