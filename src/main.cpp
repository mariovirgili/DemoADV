// All comments in the code must always be in English.
#include <M5Cardputer.h>
#include <M5Unified.h>
#include <math.h>
#include <SPI.h>
#include <SD.h>

// Include existing assets
#include "CasualADV_logo.h"
#include "tunnel_texture.h"
#include "AudioTask.h" // Include the MP3 Engine
#include "RainbowEffects.h"
#include "startup_splash_jpg.h"

// Initialize canvas for off-screen rendering
M5Canvas canvas(&M5.Display);

// Define screen dimensions
const int width = 240;
const int height = 135;

// Text offset array for baseline structure
int textOffsets[] = {43, 43, 45, 43, 43};

// Global variables for effects and speed
uint16_t palette[256];
int currentEffect = 6; // Starts on Visualizer (index 6)
constexpr int EFFECT_AUDIO_START = 6;
constexpr int EFFECT_RAINBOW_START = 7;
const int TOTAL_EFFECTS = EFFECT_RAINBOW_START + RainbowEffects::MODE_COUNT;
constexpr uint32_t UI_SHOW_MS = 2000;
float time_counter = 0;
float speed_step = 0.05f;

// Parameters can be modified with E/Z and A/D, plus legacy punctuation keys.
float paramA = 1.0f;
float paramB = 1.0f;
bool helpVisible = false;
bool startupVisible = true;
uint32_t uiVisibleUntil = 0;

const char* effectNames[] = {
    "Plasma", "Moire", "Metaballs", "Rotozoom", "Fire", "Tunnel", "Visualizer",
    "R Bars", "R Wave", "R Radial", "R Dots", "R Matrix", "R Liss", "R Firewrk",
    "R Mirror", "R Kaleido", "R Poly", "R Grid", "R Ripple", "R Inverse"
};

// --- Fire Variables ---
uint8_t fireScreen[(width * (height + 2)) + 2] = {0};
uint16_t firePalette[256];

// Function declarations
void initPlasma();
void initFire();
void renderPlasma();
void renderMoire();
void renderMetaballs();
void renderRotozoom();
void renderFire();
void renderTunnel();
void renderVisualizer(); // Audio Visualizer
void drawUI();
void renderHelp();
void renderStartupSplash();
void scanMusicFolder();
void onEffectChanged();

void setup() {
    auto cfg = M5.config();
    M5Cardputer.begin(cfg, true);
    
    M5.Display.setRotation(1);
    M5.Display.setBrightness(100);
    
    // Initialize Audio Engine and Mutex
    M5Cardputer.Speaker.setVolume(200); 
    AudioTask::begin();

    // Initialize SD Card
    SPI.begin(40, 39, 14, 12); 
    if (SD.begin(12, SPI, 15000000)) {
        if (xSemaphoreTake(sdMutex, portMAX_DELAY)) {
            if (!SD.exists("/CasualADV")) SD.mkdir("/CasualADV");
            if (!SD.exists("/CasualADV/music")) SD.mkdir("/CasualADV/music");
            xSemaphoreGive(sdMutex);
        }
        scanMusicFolder();
    }

    // Start playing music automatically if files were found
    AudioTask::setMP3Volume(AudioTask::mp3Volume);
    if (AudioTask::playlist.size() > 0) {
        AudioTask::mp3Enabled = true;
        AudioTask::startPlaylist();
    }
    
    // Allocate sprite in internal RAM if possible for max speed
    canvas.createSprite(width, height);
    
    initPlasma();
    initFire();
    RainbowEffects::begin(&canvas, width, height);
    renderStartupSplash();
    canvas.pushSprite(0, 0);
}

void loop() {
    M5Cardputer.update();

    if (startupVisible) {
        if (M5Cardputer.Keyboard.isChange() && M5Cardputer.Keyboard.isPressed()) {
            Keyboard_Class::KeysState s = M5Cardputer.Keyboard.keysState();
            for (auto c : s.word) {
                if (tolower(c) == 'h') {
                    helpVisible = true;
                }
                startupVisible = false;
                uiVisibleUntil = millis() + UI_SHOW_MS;
                canvas.fillSprite(TFT_BLACK);
                canvas.pushSprite(0, 0);
                return;
            }
        }
        return;
    }
    
    if (M5Cardputer.Keyboard.isChange() && M5Cardputer.Keyboard.isPressed()) {
        Keyboard_Class::KeysState s = M5Cardputer.Keyboard.keysState();
        bool refreshUI = false;
        for (auto c : s.word) {
            char lowerC = tolower(c);
            bool handled = true;
            
            // Speed and Parameter Controls
            if (lowerC == 'h') {
                helpVisible = !helpVisible;
            }
            else if (lowerC == '[' && !helpVisible) { speed_step -= 0.01f; refreshUI = true; }
            else if (lowerC == ']' && !helpVisible) { speed_step += 0.01f; refreshUI = true; }
            else if ((lowerC == ';' || lowerC == 'e') && !helpVisible) { paramA += 0.1f; refreshUI = true; }
            else if ((lowerC == '.' || lowerC == 'z') && !helpVisible) { paramA -= 0.1f; refreshUI = true; }
            else if (lowerC == 'a' && !helpVisible) {
                paramB -= 0.1f;
                refreshUI = true;
            }
            else if (lowerC == 'd' && !helpVisible) {
                paramB += 0.1f;
                refreshUI = true;
            }
            else if (lowerC == ',') {
                if (currentEffect >= EFFECT_AUDIO_START) { // If an audio effect is active, skip to Previous track
                    if (AudioTask::mp3Enabled) { AudioTask::prevTrack(); M5Cardputer.Speaker.tone(1000, 20); refreshUI = true; }
                } else if (!helpVisible) {
                    paramB -= 0.1f;
                    refreshUI = true;
                }
            }
            else if (lowerC == '/') {
                if (currentEffect >= EFFECT_AUDIO_START) { // If an audio effect is active, skip to Next track
                    if (AudioTask::mp3Enabled) { AudioTask::nextTrack(); M5Cardputer.Speaker.tone(1000, 20); refreshUI = true; }
                } else if (!helpVisible) {
                    paramB += 0.1f;
                    refreshUI = true;
                }
            }
            
            // MP3 Player Controls
            else if (lowerC == 'p') {
                if (AudioTask::isPlaying()) {
                    AudioTask::mp3Enabled = false;
                    AudioTask::stop();
                } else {
                    AudioTask::mp3Enabled = true;
                    if(AudioTask::playlist.size() > 0) AudioTask::startPlaylist();
                }
                refreshUI = true;
            }
            else if (lowerC == 's') {
                AudioTask::mp3Enabled = false;
                AudioTask::stop();
                refreshUI = true;
            }
            else if (lowerC == '=' || lowerC == '+') { // Volume Up
                int v = AudioTask::mp3Volume + 25;
                if (v > 255) v = 255;
                AudioTask::mp3Volume = v;
                AudioTask::setMP3Volume(v);
                refreshUI = true;
            }
            else if (lowerC == '-' || lowerC == '_') { // Volume Down
                int v = (int)AudioTask::mp3Volume - 25;
                if (v < 0) v = 0;
                AudioTask::mp3Volume = v;
                AudioTask::setMP3Volume(v);
                refreshUI = true;
            }
            // Cycle Effect (avoids triggering if the pressed key was handled above)
            else {
                handled = false;
            }

            if (!handled && !helpVisible) {
                currentEffect = (currentEffect + 1) % TOTAL_EFFECTS;
                onEffectChanged();
            }
        }
        if (speed_step < 0.005f) speed_step = 0.005f;
        if (currentEffect >= EFFECT_RAINBOW_START) {
            paramA = constrain(paramA, 0.2f, 2.5f);
            paramB = constrain(paramB, 0.2f, 2.5f);
        } else {
            paramA = constrain(paramA, 0.1f, 4.0f);
            paramB = constrain(paramB, 0.1f, 4.0f);
        }
        if (refreshUI) {
            uiVisibleUntil = millis() + UI_SHOW_MS;
        }
    }

    time_counter += speed_step;

    if (currentEffect >= EFFECT_RAINBOW_START) {
        RainbowEffects::setControls(paramA, paramB);
        RainbowEffects::updateAudioData();
    }

    if (helpVisible) {
        renderHelp();
    } else {
        switch (currentEffect) {
            case 0: renderPlasma(); break;
            case 1: renderMoire(); break;
            case 2: renderMetaballs(); break;
            case 3: renderRotozoom(); break;
            case 4: renderFire(); break;
            case 5: renderTunnel(); break;
            case 6: renderVisualizer(); break;
            default: RainbowEffects::render(currentEffect - EFFECT_RAINBOW_START, time_counter); break;
        }

        if ((int32_t)(uiVisibleUntil - millis()) > 0) {
            drawUI();
        }
    }
    canvas.pushSprite(0, 0);
}

// Automatically loads all MP3s from the shared CasualADV music directory
void scanMusicFolder() {
    AudioTask::playlist.clear();
    if (xSemaphoreTake(sdMutex, portMAX_DELAY)) {
        File dir = SD.open("/CasualADV/music");
        if (dir && dir.isDirectory()) {
            File file = dir.openNextFile();
            while (file) {
                if (!file.isDirectory()) {
                    String name = file.name();
                    name.toLowerCase();
                    if (name.endsWith(".mp3")) {
                        AudioTask::playlist.push_back(String(file.name()));
                    }
                }
                file = dir.openNextFile();
            }
        }
        xSemaphoreGive(sdMutex);
    }
}

void drawUI() {
    canvas.setTextSize(1);
    canvas.setTextColor(TFT_WHITE, TFT_BLACK);
    canvas.setCursor(5, 5);
    canvas.printf("%s | Spd:%.2f", effectNames[currentEffect], speed_step);
    
    if (currentEffect >= EFFECT_RAINBOW_START) {
        canvas.setCursor(5, 15);
        canvas.printf("Sens:%.1f Dyn:%.1f", paramA, paramB);
    } else if (currentEffect < EFFECT_AUDIO_START) {
        canvas.setCursor(5, 15);
        canvas.printf("A:%.1f B:%.1f", paramA, paramB);
    }
    
    // MP3 UI display
    canvas.setCursor(5, 25);
    if (AudioTask::isPlaying()) {
        canvas.setTextColor(TFT_GREEN, TFT_BLACK);
        canvas.printf("MP3: Vol %d%%", (int)((AudioTask::mp3Volume / 255.0f) * 100));
    } else {
        canvas.setTextColor(TFT_DARKGRAY, TFT_BLACK);
        canvas.printf("MP3: Stopped");
    }
}

void renderHelp() {
    canvas.fillSprite(TFT_BLACK);
    canvas.drawRect(0, 0, width, height, TFT_CYAN);
    canvas.setTextSize(1);
    canvas.setTextColor(TFT_YELLOW, TFT_BLACK);
    canvas.drawCenterString("KEY HELP", width / 2, 6);

    canvas.setTextColor(TFT_WHITE, TFT_BLACK);
    int y = 18;
    canvas.setCursor(8, y); canvas.print("H   Toggle this help"); y += 9;
    canvas.setCursor(8, y); canvas.print("[ ] Speed -/+"); y += 9;
    canvas.setCursor(8, y); canvas.print("E/Z Param A or Sens"); y += 9;
    canvas.setCursor(8, y); canvas.print("A/D Param B or Dyn"); y += 9;
    canvas.setCursor(8, y); canvas.print(", / Prev/Next track"); y += 9;
    canvas.setCursor(8, y); canvas.print("P   Play/Pause MP3"); y += 9;
    canvas.setCursor(8, y); canvas.print("S   Stop MP3"); y += 9;
    canvas.setCursor(8, y); canvas.print("+/- MP3 volume"); y += 9;
    canvas.setCursor(8, y); canvas.print("MP3s in /CasualADV/music"); y += 9;
    canvas.setCursor(8, y); canvas.print("Any other key to cycle effect"); y += 11;

    canvas.setTextColor(TFT_GREEN, TFT_BLACK);
    canvas.setCursor(8, y);
    canvas.print("MP3 stays active while help is open");
}

void renderStartupSplash() {
    canvas.fillSprite(TFT_BLACK);
    constexpr int splashHeight = 112;
    bool drawn = canvas.drawJpg(startup_splash_jpg, startup_splash_jpg_len, 0, 0, width, splashHeight);
    if (!drawn) {
        canvas.setTextColor(TFT_WHITE, TFT_BLACK);
        canvas.drawCenterString("DemoADV", width / 2, 48);
        canvas.drawCenterString("Press any key", width / 2, 68);
        return;
    }

    canvas.fillRect(0, splashHeight, width, height - splashHeight, TFT_BLACK);
    canvas.setTextColor(TFT_WHITE, TFT_BLACK);
    canvas.drawCenterString("Press H for Help", width / 2, 116);
    canvas.setTextColor(TFT_CYAN, TFT_BLACK);
    canvas.drawCenterString("Press any key to start", width / 2, 126);
}

void onEffectChanged() {
    uiVisibleUntil = millis() + UI_SHOW_MS;
    if (currentEffect >= EFFECT_RAINBOW_START) {
        paramA = 1.0f;
        paramB = 1.0f;
        RainbowEffects::setControls(paramA, paramB);
    } else {
        paramA = 1.0f;
        paramB = 1.0f;
    }
    if (currentEffect == 4) memset(fireScreen, 0, sizeof(fireScreen));
    if (currentEffect >= EFFECT_RAINBOW_START) {
        RainbowEffects::resetMode(currentEffect - EFFECT_RAINBOW_START);
    }
}

void initPlasma() {
    for (int i = 0; i < 256; i++) {
        uint8_t r = (uint8_t)(128.0f + 127.0f * sinf(M_PI * i / 32.0f));
        uint8_t g = (uint8_t)(128.0f + 127.0f * sinf(M_PI * i / 64.0f));
        uint8_t b = (uint8_t)(128.0f + 127.0f * sinf(M_PI * i / 128.0f));
        palette[i] = canvas.color565(r, g, b);
    }
}

void initFire() {
    for (int v = 0; v < 256; v++) {
        uint8_t r = (v * 2 > 255) ? 255 : (v * 2);       
        uint8_t g = (v > 128) ? (v - 128) * 2 : 0;       
        uint8_t b = (v > 192) ? (v - 192) * 4 : 0;       
        firePalette[v] = canvas.color565(r, g, b);
    }
}

void renderPlasma() {
    constexpr int plasmaBlock = 2;
    float invA = 1.0f / (16.0f * paramA);
    float invB = 1.0f / (8.0f * paramB);
    float t = time_counter;

    for (int y = 0; y < height; y += plasmaBlock) {
        float rowWave = sinf(y * invB + t);
        float diagonalBase = (y * 0.0625f) + t;
        int blockHeight = (y + plasmaBlock <= height) ? plasmaBlock : (height - y);

        for (int x = 0; x < width; x += plasmaBlock) {
            float value = sinf(x * invA + t) + rowWave + sinf(x * 0.0625f + diagonalBase);
            int colorIndex = (int)((value + 3.0f) * 42.0f);
            uint16_t color = palette[colorIndex & 0xFF];
            int blockWidth = (x + plasmaBlock <= width) ? plasmaBlock : (width - x);
            canvas.fillRect(x, y, blockWidth, blockHeight, color);
        }
    }
}

void renderMoire() {
    float cx1 = sinf(time_counter * 0.5f) * 80.0f + 120.0f;
    float cy1 = sinf(time_counter * 0.25f) * 45.0f + 67.0f;
    float cx2 = cosf(time_counter * 0.33f) * 80.0f + 120.0f;
    float cy2 = cosf(time_counter) * 45.0f + 67.0f;
    
    for (int y = 0; y < height; y++) {
        float dy1_sq = (y - cy1) * (y - cy1);
        float dy2_sq = (y - cy2) * (y - cy2);
        for (int x = 0; x < width; x++) {
            float dx1 = x - cx1;
            float dx2 = x - cx2;
            int dist1 = (int)sqrtf(dx1 * dx1 + dy1_sq);
            int dist2 = (int)sqrtf(dx2 * dx2 + dy2_sq);
            uint16_t color = (((int)(dist1 * paramA) ^ (int)(dist2 * paramB)) & 0x10) ? TFT_WHITE : TFT_BLACK;
            canvas.drawPixel(x, y, color);
        }
    }
}

void renderMetaballs() {
    canvas.fillSprite(TFT_BLACK);
    float t1 = time_counter * paramA;
    float t2 = time_counter * 1.2f;
    float t3 = time_counter * paramB;
    
    float mb[3][2] = {
        {120.0f + 60.0f * sinf(t1), 67.0f + 40.0f * cosf(time_counter)},
        {120.0f + 50.0f * cosf(t2), 67.0f + 50.0f * sinf(t2 * 1.08f)},
        {120.0f + 70.0f * sinf(t3 * 0.8f), 67.0f + 30.0f * cosf(t3 * 1.5f)}
    };

    for (int y = 0; y < height; y += 2) { // Render every 2nd pixel for speed
        for (int x = 0; x < width; x += 2) {
            float sum = 0;
            for (int i = 0; i < 3; i++) {
                float dx = x - mb[i][0];
                float dy = y - mb[i][1];
                sum += 1500.0f / (dx * dx + dy * dy + 1.0f);
            }
            if (sum > 1.5f) {
                uint16_t c = (sum > 2.5f) ? TFT_RED : TFT_ORANGE;
                canvas.fillRect(x, y, 2, 2, c);
            }
        }
    }
}

void renderRotozoom() {
    float angle = time_counter * 0.5f * paramA;
    float scale = (1.0f + 0.5f * sinf(time_counter)) * paramB;
    float s = sinf(angle) * scale; 
    float c = cosf(angle) * scale;
    
    for (int y = 0; y < height; y++) {
        float dy = y - 67;
        float s_dy = dy * s;
        float c_dy = dy * c;
        for (int x = 0; x < width; x++) {
            float dx = x - 120;
            int u = (int)(dx * c - s_dy) + 90;
            int v = (int)(dx * s + c_dy) + 35;
            // Faster indexing
            uint16_t color = casualadv_logo[(abs(v) % 70) * 180 + (abs(u) % 180)];
            canvas.drawPixel(x, y, color);
        }
    }
}

void renderFire() {
    int pA = (int)paramA;
    // Optimized fire: process rows from bottom
    for (int y = 1; y < height; y++) {
        int row = y * width;
        int next_row = (y + 1) * width;
        for (int x = 1; x < width - 1; x++) {
            int val = (fireScreen[next_row + x] + fireScreen[next_row + x - 1] + fireScreen[next_row + x + 1] + fireScreen[next_row + width + x]) >> 2;
            if (val > pA) val -= pA; else val = 0;
            fireScreen[row + x] = val;
            canvas.drawPixel(x, y, firePalette[val]);
        }
    }
    // Bottom line intensity
    int last_row = (height - 1) * width;
    int intensity = (int)(255 * paramB);
    for (int x = 0; x < width; x++) {
        fireScreen[last_row + x] = (random(100) > 50) ? intensity : 0;
    }
}

void renderTunnel() {
    float shiftx = 256.0f * time_counter * paramA;
    float shifty = 64.0f * time_counter * paramB;
    
    for (int y = 0; y < height; y++) {
        float dy = y - 67.5f;
        float dy_sq = dy * dy;
        for (int x = 0; x < width; x++) {
            float dx = x - 120.0f;
            float dist = sqrtf(dx * dx + dy_sq);
            if (dist < 1.0f) dist = 1.0f;
            
            int u = (int)(8192.0f / dist + shiftx) & 0xFF;
            int v = (int)(128.0f * atan2f(dy, dx) / M_PI + shifty) & 0xFF;
            
            canvas.drawPixel(x, y, tunnel_texture[(v << 8) | u]);
        }
    }
}

void renderVisualizer() {
    canvas.fillSprite(TFT_BLACK);
    
    // --- 1. Draw Oscilloscope (Scrolling Waveform) ---
    // Amplitude multiplier controlled by paramA
    float waveScale = (50.0f / 32768.0f) * paramA; 
    
    // Grab the current index snapshot to draw a contiguous wave
    int startIdx = AudioTask::waveIndex - width;
    while (startIdx < 0) {
        startIdx += AudioTask::WAVE_BUFFER_SIZE;
    }
    int prevY = 60; // Center of screen roughly
    
    for (int x = 0; x < width; x++) {
        int idx = (startIdx + x) % AudioTask::WAVE_BUFFER_SIZE;
        int16_t sample = AudioTask::waveBuffer[idx];
        
        int y = 60 - (int)(sample * waveScale);
        
        // Clamp to avoid drawing outside bounds
        if (y < 0) y = 0;
        if (y > 100) y = 100;
        
        if (x > 0) {
            canvas.drawLine(x - 1, prevY, x, y, TFT_CYAN);
        }
        prevY = y;
    }
    
    // --- 2. Draw VU Meter ---
    // Max value is theoretically 32768. Map it to max width of 200px.
    int vuWidth = (AudioTask::vuPeak * 200) / 32768;
    vuWidth = (int)(vuWidth * paramB);
    if (vuWidth > 200) vuWidth = 200;
    
    // Shifted Y up to make room for track name
    canvas.drawRect(20, 100, 200, 15, TFT_WHITE);
    
    for (int i = 0; i < vuWidth; i++) {
        uint16_t color = TFT_GREEN;
        if (i > 100) color = TFT_YELLOW;
        if (i > 160) color = TFT_RED;
        canvas.drawFastVLine(20 + i, 101, 13, color);
    }
    
    AudioTask::vuPeak = (uint16_t)(AudioTask::vuPeak * 0.85f); 

    // --- 3. Draw Now Playing Info ---
    canvas.setTextColor(TFT_YELLOW, TFT_BLACK);
    String trackName = AudioTask::isPlaying() ? AudioTask::getCurrentTrackName() : "Stopped";
    if (trackName.length() > 35) trackName = trackName.substring(0, 33) + "..";
    canvas.drawCenterString(trackName, width / 2, 120);
}
