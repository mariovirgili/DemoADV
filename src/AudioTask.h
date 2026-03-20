// All comments in the code must always be in English.
#pragma once
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <vector>

extern SemaphoreHandle_t sdMutex;

namespace AudioTask {
    constexpr size_t WAVE_BUFFER_SIZE = 512;

    extern bool mp3Enabled;
    extern uint8_t mp3Volume; // 0-255
    extern std::vector<String> playlist;

    // --- Audio Visualization Data ---
    extern volatile int16_t waveBuffer[WAVE_BUFFER_SIZE];
    extern volatile int waveIndex;
    extern volatile uint16_t vuPeak;

    // Core functionality
    void begin();
    void playMP3(const char* path);
    void stop();
    bool isPlaying();
    void setMP3Volume(uint8_t vol); 
    
    // Playlist management
    void startPlaylist();
    void nextTrack();
    void prevTrack();
    String getCurrentTrackName();
}
