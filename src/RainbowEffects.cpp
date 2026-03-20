// All comments in the code must always be in English.
#include "RainbowEffects.h"

#include <arduinoFFT.h>
#include <math.h>
#include <string.h>

#include "AudioTask.h"

namespace {
    constexpr int kFftSamples = 256;
    constexpr int kNumBars = 48;
    constexpr float kRise = 0.40f;
    constexpr float kDecay = 0.08f;
    constexpr float kPeakDecay = 0.02f;
    constexpr int kPeakHoldFrames = 10;
    constexpr int kMatrixCols = 30;
    constexpr int kMatrixRows = 18;
    constexpr int kMatrixCharW = 8;
    constexpr int kMatrixCharH = 8;
    constexpr int kLissTrail = 180;
    constexpr int kMaxRockets = 20;
    constexpr int kMaxParticles = 20;
    constexpr int kKaleidoBlobs = 8;
    constexpr int kMaxPolys = 12;
    constexpr int kWaveLines = 20;
    constexpr int kWavePoints = 80;
    constexpr int kMaxRipples = 16;
    constexpr float kMaxRippleRadius = 155.0f;

    M5Canvas* sCanvas = nullptr;
    int sWidth = 240;
    int sHeight = 135;
    int sCenterX = 120;
    int sCenterY = 67;

    int16_t sAudioFrame[kFftSamples] = {0};
    double sFftReal[kFftSamples] = {0};
    double sFftImag[kFftSamples] = {0};
    ArduinoFFT<double> sFft(sFftReal, sFftImag, kFftSamples, 11025.0);

    float sBarHeights[kNumBars] = {0.0f};
    float sPeakHeights[kNumBars] = {0.0f};
    int sPeakTimers[kNumBars] = {0};
    float sAverageVolume = 0.0f;
    float sReactiveVolume = 0.0f;
    float sWavePhase = 0.0f;
    float sSensitivity = 0.60f;
    float sResponse = 1.00f;

    const char kMatrixCharset[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
        "0123456789"
        "!@#$%^&*()<>?/\\|[]{}~`";
    constexpr int kMatrixCharsetLen = sizeof(kMatrixCharset) - 1;

    int sMatrixHead[kMatrixCols] = {0};
    int sMatrixLength[kMatrixCols] = {0};
    float sMatrixSpeed[kMatrixCols] = {0.0f};
    float sMatrixSpeedInc[kMatrixCols] = {0.0f};
    char sMatrixChars[kMatrixCols][kMatrixRows] = {{0}};
    int sMatrixHue[kMatrixCols] = {0};
    bool sMatrixActive[kMatrixCols] = {false};

    struct LissPoint {
        int16_t x;
        int16_t y;
    };

    LissPoint sLissTrail[kLissTrail] = {};
    int sLissHead = 0;
    float sLissPhase = 0.0f;
    float sLissFreqX = 3.0f;
    float sLissFreqY = 2.0f;
    float sLissT = 0.0f;
    float sLissRotation = 0.0f;

    struct Particle {
        float x;
        float y;
        float vx;
        float vy;
        float life;
        float decay;
        uint16_t color;
        bool streak;
    };

    struct Rocket {
        float x;
        float y;
        float vy;
        float targetY;
        uint16_t color;
        bool active;
        bool exploded;
        Particle particles[kMaxParticles];
    };

    Rocket sRockets[kMaxRockets] = {};

    const float kBlobBaseHues[kKaleidoBlobs] = {0.0f, 45.0f, 90.0f, 135.0f, 180.0f, 225.0f, 270.0f, 315.0f};
    const int kBlobBands[kKaleidoBlobs] = {2, 6, 10, 16, 22, 30, 38, 44};

    struct Poly {
        float x;
        float y;
        float vx;
        float vy;
        float radius;
        float baseRadius;
        int sides;
        float rotation;
        float rotSpeed;
        float hue;
        float hueSpeed;
        int bandIdx;
        bool active;
    };

    Poly sPolys[kMaxPolys] = {};

    struct Ripple {
        float radius;
        float speed;
        float hue;
        float life;
        bool active;
    };

    Ripple sRipples[kMaxRipples] = {};
    float sRippleHue = 0.0f;
    float sRippleSpawnAccum = 0.0f;

    template <typename T>
    T clampValue(T value, T lower, T upper) {
        if (value < lower) {
            return lower;
        }
        if (value > upper) {
            return upper;
        }
        return value;
    }

    int activeMatrixRows() {
        return clampValue(sHeight / kMatrixCharH, 1, kMatrixRows);
    }

    uint16_t hueToColor(float hue) {
        float wrappedHue = fmodf(hue, 360.0f);
        if (wrappedHue < 0.0f) {
            wrappedHue += 360.0f;
        }

        float h = wrappedHue / 60.0f;
        int segment = (int)h;
        float fraction = h - segment;
        float inverse = 1.0f - fraction;
        float r = 0.0f;
        float g = 0.0f;
        float b = 0.0f;

        switch (segment % 6) {
            case 0: r = 1.0f; g = fraction; b = 0.0f; break;
            case 1: r = inverse; g = 1.0f; b = 0.0f; break;
            case 2: r = 0.0f; g = 1.0f; b = fraction; break;
            case 3: r = 0.0f; g = inverse; b = 1.0f; break;
            case 4: r = fraction; g = 0.0f; b = 1.0f; break;
            default: r = 1.0f; g = 0.0f; b = inverse; break;
        }

        return sCanvas->color565((uint8_t)(r * 255.0f), (uint8_t)(g * 255.0f), (uint8_t)(b * 255.0f));
    }

    uint16_t rainbowColor(int index, float timeCounter) {
        return hueToColor((360.0f * index / kNumBars) + timeCounter * 120.0f);
    }

    char randomMatrixChar() {
        return kMatrixCharset[random(kMatrixCharsetLen)];
    }

    void copyLatestSamples() {
        int writeIndex = AudioTask::waveIndex;
        int start = writeIndex - kFftSamples;
        while (start < 0) {
            start += (int)AudioTask::WAVE_BUFFER_SIZE;
        }

        for (int i = 0; i < kFftSamples; i++) {
            int sourceIndex = (start + i) % (int)AudioTask::WAVE_BUFFER_SIZE;
            sAudioFrame[i] = AudioTask::waveBuffer[sourceIndex];
        }
    }

    int binForBar(int bar) {
        if (bar <= 0) {
            return 1;
        }

        int maxBin = (kFftSamples / 2) - 1;
        if (bar >= kNumBars) {
            return maxBin;
        }

        float position = (float)bar / kNumBars;
        return clampValue((int)powf((float)maxBin, position), 1, maxBin);
    }

    void resetBars() {
        memset(sBarHeights, 0, sizeof(sBarHeights));
        memset(sPeakHeights, 0, sizeof(sPeakHeights));
        memset(sPeakTimers, 0, sizeof(sPeakTimers));
        sAverageVolume = 0.0f;
        sReactiveVolume = 0.0f;
    }

    void initMatrix();
    void initLissajous();
    void initFireworks();
    void initPolygons();
    void initRipples();
    void updateMatrix(float volume);
    void drawMatrix(float timeCounter);
    void updateLissajous(float volume, float timeCounter);
    void drawLissajous(float timeCounter);
    void updateFireworks(float volume);
    void drawFireworks();
    void drawMirror(float timeCounter);
    void drawKaleidoscope(float volume, float timeCounter);
    void updatePolygons(float volume);
    void drawPolygons();
    void updateRipples(float volume);
    void drawRipples(float timeCounter);
    void drawBars(float timeCounter);
    void drawWaveform(float timeCounter);
    void drawRadial();
    void drawDotMatrix(float timeCounter);
    void drawWaveGrid(float volume, float avgVolume, float timeCounter);
    void drawInverseBars(float timeCounter);
}

namespace {
    void initMatrixColumn(int column, float volume) {
        int rows = activeMatrixRows();
        sMatrixHead[column] = 0;
        sMatrixLength[column] = 4 + random(8) + (int)(volume * 8.0f);
        sMatrixSpeed[column] = 0.0f;
        sMatrixSpeedInc[column] = 0.3f + volume * 1.5f + (float)random(100) / 200.0f;
        sMatrixHue[column] = random(360);
        sMatrixActive[column] = true;
        for (int row = 0; row < rows; row++) {
            sMatrixChars[column][row] = randomMatrixChar();
        }
    }

    void initMatrix() {
        int rows = activeMatrixRows();
        for (int column = 0; column < kMatrixCols; column++) {
            sMatrixActive[column] = false;
            sMatrixHead[column] = -1;
            for (int row = 0; row < rows; row++) {
                sMatrixChars[column][row] = randomMatrixChar();
            }
        }
    }

    void updateMatrix(float volume) {
        int rows = activeMatrixRows();
        float spawnChance = 0.05f + volume * 0.4f;

        for (int column = 0; column < kMatrixCols; column++) {
            if (!sMatrixActive[column] && ((float)random(1000) / 1000.0f) < spawnChance) {
                initMatrixColumn(column, volume);
            }
        }

        for (int column = 0; column < kMatrixCols; column++) {
            if (!sMatrixActive[column]) {
                continue;
            }

            sMatrixSpeed[column] += sMatrixSpeedInc[column] * (1.0f + volume * 2.0f);
            while (sMatrixSpeed[column] >= 1.0f) {
                sMatrixSpeed[column] -= 1.0f;
                sMatrixHead[column]++;
                int trailRow = sMatrixHead[column] - random(sMatrixLength[column]);
                if (trailRow >= 0 && trailRow < rows) {
                    sMatrixChars[column][trailRow] = randomMatrixChar();
                }
                if (sMatrixHead[column] >= rows + sMatrixLength[column]) {
                    sMatrixActive[column] = false;
                }
            }
        }
    }

    void drawMatrix(float timeCounter) {
        int rows = activeMatrixRows();
        sCanvas->fillSprite(TFT_BLACK);
        sCanvas->setTextSize(1);

        for (int column = 0; column < kMatrixCols; column++) {
            if (!sMatrixActive[column]) {
                continue;
            }

            int x = column * kMatrixCharW;
            for (int row = 0; row < rows; row++) {
                int distanceFromHead = sMatrixHead[column] - row;
                if (distanceFromHead < 0 || distanceFromHead >= sMatrixLength[column]) {
                    continue;
                }

                int y = row * kMatrixCharH;
                if (distanceFromHead == 0) {
                    sCanvas->setTextColor(TFT_WHITE, TFT_BLACK);
                } else {
                    float brightness = 1.0f - ((float)distanceFromHead / sMatrixLength[column]);
                    uint16_t baseColor = hueToColor(sMatrixHue[column] + timeCounter * 150.0f);
                    uint8_t red = ((baseColor >> 11) & 0x1F) << 3;
                    uint8_t green = ((baseColor >> 5) & 0x3F) << 2;
                    uint8_t blue = (baseColor & 0x1F) << 3;
                    sCanvas->setTextColor(sCanvas->color565(
                        (uint8_t)(red * brightness),
                        (uint8_t)(green * brightness),
                        (uint8_t)(blue * brightness)
                    ), TFT_BLACK);
                }
                sCanvas->setCursor(x, y);
                sCanvas->print(sMatrixChars[column][row]);
            }
        }
    }

    void initLissajous() {
        memset(sLissTrail, 0, sizeof(sLissTrail));
        sLissHead = 0;
        sLissPhase = 0.0f;
        sLissFreqX = 3.0f;
        sLissFreqY = 2.0f;
        sLissT = 0.0f;
        sLissRotation = 0.0f;
    }

    void updateLissajous(float volume, float timeCounter) {
        float speed = 0.04f + volume * 0.18f;
        float radius = (float)((sWidth < sHeight ? sWidth : sHeight) / 2 - 10) * (0.7f + volume * 0.3f);
        sLissFreqX = 3.0f + sinf(timeCounter * 0.6f);
        sLissFreqY = 2.0f + cosf(timeCounter * 0.8f);
        sLissPhase += 0.002f + volume * 0.008f;
        sLissT += speed;
        sLissRotation += volume * 0.08f;

        float rawX = radius * sinf(sLissFreqX * sLissT + sLissPhase);
        float rawY = radius * cosf(sLissFreqY * sLissT);
        float cosRotation = cosf(sLissRotation);
        float sinRotation = sinf(sLissRotation);
        int x = clampValue((int)(sCenterX + rawX * cosRotation - rawY * sinRotation), 0, sWidth - 1);
        int y = clampValue((int)(sCenterY + rawX * sinRotation + rawY * cosRotation), 0, sHeight - 1);

        sLissTrail[sLissHead] = {(int16_t)x, (int16_t)y};
        sLissHead = (sLissHead + 1) % kLissTrail;
    }

    void drawLissajous(float timeCounter) {
        sCanvas->fillSprite(TFT_BLACK);
        for (int i = 0; i < kLissTrail; i++) {
            int index = (sLissHead + i) % kLissTrail;
            float fade = (float)i / kLissTrail;
            uint16_t color = hueToColor(((float)i / kLissTrail * 360.0f) + timeCounter * 120.0f);
            uint8_t red = ((color >> 11) & 0x1F) << 3;
            uint8_t green = ((color >> 5) & 0x3F) << 2;
            uint8_t blue = (color & 0x1F) << 3;
            uint16_t fadedColor = sCanvas->color565(
                (uint8_t)(red * fade),
                (uint8_t)(green * fade),
                (uint8_t)(blue * fade)
            );
            if (i > (int)(kLissTrail * 0.85f)) {
                sCanvas->fillCircle(sLissTrail[index].x, sLissTrail[index].y, 2, fadedColor);
            } else {
                sCanvas->drawPixel(sLissTrail[index].x, sLissTrail[index].y, fadedColor);
            }
        }
    }

    void initFireworks() {
        for (int i = 0; i < kMaxRockets; i++) {
            sRockets[i].active = false;
        }
    }

    void explodeRocket(Rocket& rocket, float volume) {
        rocket.exploded = true;
        int particleCount = 8 + random(kMaxParticles - 8);
        for (int particleIndex = 0; particleIndex < particleCount; particleIndex++) {
            float angle = ((float)particleIndex / particleCount) * 2.0f * M_PI;
            float speed = 0.5f + volume * 2.0f + (float)random(200) / 100.0f;
            rocket.particles[particleIndex] = {
                rocket.x,
                rocket.y,
                cosf(angle) * speed,
                sinf(angle) * speed,
                1.0f,
                0.025f + (float)random(100) / 2000.0f,
                hueToColor((float)random(360)),
                (particleIndex % 3) == 0
            };
        }

        for (int particleIndex = particleCount; particleIndex < kMaxParticles; particleIndex++) {
            rocket.particles[particleIndex].life = 0.0f;
        }
    }

    void launchRocket(float volume) {
        for (int rocketIndex = 0; rocketIndex < kMaxRockets; rocketIndex++) {
            if (sRockets[rocketIndex].active) {
                continue;
            }

            Rocket& rocket = sRockets[rocketIndex];
            rocket.x = 10 + random(sWidth - 20);
            rocket.y = sHeight - 1;
            rocket.vy = -(6.0f + (float)random(20) / 10.0f + volume * 8.0f);
            rocket.targetY = 10 + random(sHeight / 2);
            rocket.color = hueToColor((float)random(360));
            rocket.active = true;
            rocket.exploded = false;
            for (int particleIndex = 0; particleIndex < kMaxParticles; particleIndex++) {
                rocket.particles[particleIndex].life = 0.0f;
            }
            break;
        }
    }

    void updateFireworks(float volume) {
        if (volume > 0.01f && ((float)random(1000) / 1000.0f) < volume * 0.9f) {
            launchRocket(volume);
        }

        for (int rocketIndex = 0; rocketIndex < kMaxRockets; rocketIndex++) {
            Rocket& rocket = sRockets[rocketIndex];
            if (!rocket.active) {
                continue;
            }

            if (!rocket.exploded) {
                rocket.y += rocket.vy;
                rocket.vy *= 0.98f;
                if (rocket.y <= rocket.targetY) {
                    explodeRocket(rocket, volume);
                }
                continue;
            }

            bool hasLivingParticles = false;
            for (int particleIndex = 0; particleIndex < kMaxParticles; particleIndex++) {
                Particle& particle = rocket.particles[particleIndex];
                if (particle.life <= 0.0f) {
                    continue;
                }

                hasLivingParticles = true;
                particle.x += particle.vx;
                particle.y += particle.vy;
                particle.vy += 0.05f;
                particle.vx *= 0.97f;
                particle.life -= particle.decay;
            }

            if (!hasLivingParticles) {
                rocket.active = false;
            }
        }
    }

    void drawFireworks() {
        sCanvas->fillSprite(TFT_BLACK);
        for (int rocketIndex = 0; rocketIndex < kMaxRockets; rocketIndex++) {
            Rocket& rocket = sRockets[rocketIndex];
            if (!rocket.active) {
                continue;
            }

            if (!rocket.exploded) {
                int x = (int)rocket.x;
                int y = (int)rocket.y;
                sCanvas->drawPixel(x, y, TFT_WHITE);
                sCanvas->drawPixel(x, clampValue(y + 1, 0, sHeight - 1), 0x4208);
                sCanvas->drawPixel(x, clampValue(y + 2, 0, sHeight - 1), 0x2104);
                continue;
            }

            for (int particleIndex = 0; particleIndex < kMaxParticles; particleIndex++) {
                Particle& particle = rocket.particles[particleIndex];
                if (particle.life <= 0.0f) {
                    continue;
                }

                int x = (int)particle.x;
                int y = (int)particle.y;
                if (x < 0 || x >= sWidth || y < 0 || y >= sHeight) {
                    continue;
                }

                uint8_t red = (uint8_t)((((particle.color >> 11) & 0x1F) << 3) * particle.life);
                uint8_t green = (uint8_t)((((particle.color >> 5) & 0x3F) << 2) * particle.life);
                uint8_t blue = (uint8_t)(((particle.color & 0x1F) << 3) * particle.life);
                uint16_t fadedColor = sCanvas->color565(red, green, blue);

                if (particle.streak) {
                    int x2 = clampValue(x - (int)(particle.vx * 3.0f), 0, sWidth - 1);
                    int y2 = clampValue(y - (int)(particle.vy * 3.0f), 0, sHeight - 1);
                    sCanvas->drawLine(x, y, x2, y2, fadedColor);
                    if (x + 1 < sWidth) {
                        sCanvas->drawLine(x + 1, y, clampValue(x2 + 1, 0, sWidth - 1), y2, fadedColor);
                    }
                } else {
                    sCanvas->fillRect(x, y, 2, 2, fadedColor);
                }
            }
        }
    }
    void drawMirror(float timeCounter) {
        sCanvas->fillSprite(TFT_BLACK);
        int halfBars = kNumBars / 2;
        int halfWidth = sWidth / 2;
        int halfHeight = sHeight / 2;
        int barWidth = clampValue(halfWidth / halfBars, 1, halfWidth);

        for (int i = 0; i < halfBars; i++) {
            int barIndex = halfBars - 1 - i;
            int barHeight = (int)(sBarHeights[barIndex] * halfHeight);
            uint16_t color = hueToColor(240.0f - ((float)i / halfBars * 240.0f) + timeCounter * 120.0f);
            int leftX = halfWidth - (i + 1) * barWidth;
            int rightX = halfWidth + i * barWidth;
            if (barHeight <= 0) {
                continue;
            }
            sCanvas->fillRect(leftX, 0, barWidth - 1, barHeight, color);
            sCanvas->fillRect(rightX, 0, barWidth - 1, barHeight, color);
            sCanvas->fillRect(leftX, sHeight - barHeight, barWidth - 1, barHeight, color);
            sCanvas->fillRect(rightX, sHeight - barHeight, barWidth - 1, barHeight, color);
        }

        sCanvas->drawLine(halfWidth, 0, halfWidth, sHeight - 1, 0x2104);
        sCanvas->drawLine(0, halfHeight, sWidth - 1, halfHeight, 0x2104);
    }

    void drawBlob(int centerX, int centerY, float radius, float hue, float phase, float bandLevel) {
        if (radius < 2.0f) {
            return;
        }

        const int points = 24;
        int previousX = 0;
        int previousY = 0;
        uint16_t color = hueToColor(hue);

        for (int pointIndex = 0; pointIndex <= points; pointIndex++) {
            float angle = ((float)pointIndex / points) * 2.0f * M_PI;
            float wobble =
                1.0f +
                0.3f * sinf(3.0f * angle + phase) +
                0.2f * sinf(5.0f * angle - phase * 1.3f) +
                bandLevel * 0.5f * sinf(2.0f * angle + phase * 0.7f);
            float displacedRadius = radius * wobble;
            int x = clampValue(centerX + (int)(displacedRadius * cosf(angle)), 0, sWidth - 1);
            int y = clampValue(centerY + (int)(displacedRadius * sinf(angle)), 0, sHeight - 1);
            if (pointIndex > 0) {
                sCanvas->drawLine(previousX, previousY, x, y, color);
                sCanvas->drawLine(centerX, centerY, x, y, color);
            }
            previousX = x;
            previousY = y;
        }
    }

    void drawKaleidoscope(float volume, float timeCounter) {
        sCanvas->fillSprite(TFT_BLACK);
        float scale = 0.2f + volume * 0.8f;
        float maxRadius = (float)(sWidth < sHeight ? sWidth : sHeight) * 0.22f * scale;

        for (int blobIndex = 0; blobIndex < kKaleidoBlobs; blobIndex++) {
            float angle = ((float)blobIndex / kKaleidoBlobs) * 2.0f * M_PI + timeCounter * 0.6f;
            float distance = volume * 35.0f;
            int x = sCenterX + (int)(distance * cosf(angle));
            int y = sCenterY + (int)(distance * sinf(angle));
            float bandLevel = sBarHeights[kBlobBands[blobIndex]];
            float radius = volume < 0.02f ? 0.0f : 8.0f + maxRadius * (0.3f + bandLevel * 0.7f);
            float phase = timeCounter * (1.0f + blobIndex * 0.3f) + bandLevel * 2.0f;
            float hue = kBlobBaseHues[blobIndex] + volume * 30.0f + timeCounter * 50.0f;
            drawBlob(x, y, radius, hue, phase, bandLevel);
            drawBlob(sCenterX - (x - sCenterX), sCenterY - (y - sCenterY), radius, hue, phase + M_PI, bandLevel);
        }

        sCanvas->fillCircle(sCenterX, sCenterY, (int)(3.0f + volume * 8.0f), hueToColor(timeCounter * 90.0f));
    }

    void initPolygon(int index) {
        Poly& polygon = sPolys[index];
        polygon.x = 20 + random(sWidth - 40);
        polygon.y = 20 + random(sHeight - 40);
        polygon.vx = (float)(random(200) - 100) / 100.0f;
        polygon.vy = (float)(random(200) - 100) / 100.0f;
        polygon.baseRadius = 8 + random(16);
        polygon.radius = polygon.baseRadius;
        polygon.sides = 3 + random(4);
        polygon.rotation = (float)random(360) * M_PI / 180.0f;
        polygon.rotSpeed = (float)(random(100) - 50) / 500.0f;
        polygon.hue = (float)random(360);
        polygon.hueSpeed = 0.5f + (float)random(200) / 100.0f;
        polygon.bandIdx = random(kNumBars);
        polygon.active = true;
    }

    void initPolygons() {
        for (int i = 0; i < kMaxPolys; i++) {
            initPolygon(i);
        }
    }

    void drawPolygon(float centerX, float centerY, float radius, int sides, float rotation, uint16_t color) {
        int previousX = 0;
        int previousY = 0;
        for (int side = 0; side <= sides; side++) {
            float angle = rotation + ((float)side / sides) * 2.0f * M_PI;
            int x = clampValue((int)(centerX + radius * cosf(angle)), 0, sWidth - 1);
            int y = clampValue((int)(centerY + radius * sinf(angle)), 0, sHeight - 1);
            if (side > 0) {
                sCanvas->drawLine(previousX, previousY, x, y, color);
            }
            previousX = x;
            previousY = y;
        }
    }

    bool polygonsCollide(const Poly& first, const Poly& second) {
        float dx = first.x - second.x;
        float dy = first.y - second.y;
        return sqrtf(dx * dx + dy * dy) < (first.radius + second.radius);
    }

    void updatePolygons(float volume) {
        float speedMultiplier = 1.0f + volume * 3.0f;

        for (int i = 0; i < kMaxPolys; i++) {
            Poly& polygon = sPolys[i];
            if (!polygon.active) {
                continue;
            }

            polygon.x += polygon.vx * speedMultiplier;
            polygon.y += polygon.vy * speedMultiplier;
            polygon.rotation += polygon.rotSpeed * speedMultiplier;
            polygon.hue = fmodf(polygon.hue + polygon.hueSpeed + volume * 2.0f, 360.0f);
            float bandLevel = sBarHeights[polygon.bandIdx];
            polygon.radius = polygon.baseRadius * (1.0f + bandLevel * 1.5f + volume * 0.5f);

            if (polygon.x - polygon.radius < 0.0f) {
                polygon.x = polygon.radius;
                polygon.vx = fabsf(polygon.vx);
            }
            if (polygon.x + polygon.radius > sWidth) {
                polygon.x = sWidth - polygon.radius;
                polygon.vx = -fabsf(polygon.vx);
            }
            if (polygon.y - polygon.radius < 0.0f) {
                polygon.y = polygon.radius;
                polygon.vy = fabsf(polygon.vy);
            }
            if (polygon.y + polygon.radius > sHeight) {
                polygon.y = sHeight - polygon.radius;
                polygon.vy = -fabsf(polygon.vy);
            }

            for (int j = i + 1; j < kMaxPolys; j++) {
                Poly& other = sPolys[j];
                if (!other.active || !polygonsCollide(polygon, other)) {
                    continue;
                }

                float tempVx = polygon.vx;
                float tempVy = polygon.vy;
                polygon.vx = other.vx;
                polygon.vy = other.vy;
                other.vx = tempVx;
                other.vy = tempVy;

                float dx = polygon.x - other.x;
                float dy = polygon.y - other.y;
                float distance = clampValue(sqrtf(dx * dx + dy * dy), 0.1f, 1000.0f);
                float overlap = (polygon.radius + other.radius - distance) / 2.0f;
                polygon.x += (dx / distance) * overlap;
                polygon.y += (dy / distance) * overlap;
                other.x -= (dx / distance) * overlap;
                other.y -= (dy / distance) * overlap;
                polygon.hue = fmodf(polygon.hue + 180.0f, 360.0f);
                other.hue = fmodf(other.hue + 180.0f, 360.0f);
            }
        }
    }

    void drawPolygons() {
        sCanvas->fillSprite(TFT_BLACK);
        for (int i = 0; i < kMaxPolys; i++) {
            const Poly& polygon = sPolys[i];
            if (!polygon.active) {
                continue;
            }
            drawPolygon(polygon.x, polygon.y, polygon.radius, polygon.sides, polygon.rotation, hueToColor(polygon.hue));
            sCanvas->drawPixel((int)polygon.x, (int)polygon.y, TFT_WHITE);
        }
    }

    void initRipples() {
        for (int i = 0; i < kMaxRipples; i++) {
            sRipples[i].active = false;
        }
        sRippleHue = 0.0f;
        sRippleSpawnAccum = 0.0f;
    }

    void spawnRipple(float volume) {
        for (int i = 0; i < kMaxRipples; i++) {
            if (sRipples[i].active) {
                continue;
            }
            sRipples[i] = {2.0f, 1.5f + volume * 4.0f, sRippleHue, 1.0f, true};
            sRippleHue = fmodf(sRippleHue + 25.0f, 360.0f);
            break;
        }
    }

    void updateRipples(float volume) {
        if (volume > 0.02f) {
            sRippleSpawnAccum += volume * 0.4f;
            while (sRippleSpawnAccum >= 1.0f) {
                spawnRipple(volume);
                sRippleSpawnAccum -= 1.0f;
            }
        }

        for (int i = 0; i < kMaxRipples; i++) {
            if (!sRipples[i].active) {
                continue;
            }
            sRipples[i].radius += sRipples[i].speed;
            sRipples[i].life = 1.0f - (sRipples[i].radius / kMaxRippleRadius);
            if (sRipples[i].radius > kMaxRippleRadius) {
                sRipples[i].active = false;
            }
        }

        sRippleHue = fmodf(sRippleHue + 0.5f, 360.0f);
    }

    void drawRipples(float timeCounter) {
        sCanvas->fillSprite(TFT_BLACK);
        for (int i = 0; i < kMaxRipples; i++) {
            if (!sRipples[i].active) {
                continue;
            }

            float life = clampValue(sRipples[i].life, 0.0f, 1.0f);
            uint16_t color = hueToColor(sRipples[i].hue + timeCounter * 120.0f);
            uint8_t red = (uint8_t)((((color >> 11) & 0x1F) << 3) * life);
            uint8_t green = (uint8_t)((((color >> 5) & 0x3F) << 2) * life);
            uint8_t blue = (uint8_t)(((color & 0x1F) << 3) * life);
            uint16_t fadedColor = sCanvas->color565(red, green, blue);
            int radius = (int)sRipples[i].radius;
            sCanvas->drawCircle(sCenterX, sCenterY, radius, fadedColor);
            if (life > 0.5f) {
                sCanvas->drawCircle(sCenterX, sCenterY, radius + 1, fadedColor);
            }
        }

        sCanvas->fillCircle(sCenterX, sCenterY, 2, hueToColor(sRippleHue + timeCounter * 60.0f));
    }
    void drawBars(float timeCounter) {
        sCanvas->fillSprite(TFT_BLACK);
        int barWidth = clampValue(sWidth / kNumBars, 1, sWidth);
        int maxHeight = sHeight - 2;

        for (int i = 0; i < kNumBars; i++) {
            int x = i * barWidth;
            int filledHeight = (int)(sBarHeights[i] * maxHeight);
            if (filledHeight > 0) {
                sCanvas->fillRect(x, sHeight - filledHeight, barWidth - 1, filledHeight, rainbowColor(i, timeCounter));
            }
            if (sPeakHeights[i] > 0.01f) {
                int peakY = sHeight - 1 - (int)(sPeakHeights[i] * maxHeight);
                sCanvas->fillRect(x, peakY, barWidth - 1, 1, TFT_WHITE);
            }
        }
    }

    void drawWaveform(float timeCounter) {
        sCanvas->fillSprite(TFT_BLACK);
        sCanvas->drawLine(0, sCenterY, sWidth - 1, sCenterY, 0x2104);
        float amplitudeScale = 0.55f + (sResponse * 0.45f);

        int previousY = sCenterY;
        for (int x = 0; x < sWidth; x++) {
            int sampleIndex = (x * (kFftSamples - 1)) / (sWidth - 1);
            float sample = (float)sAudioFrame[sampleIndex] / 32768.0f;
            int y = clampValue((int)(sCenterY - sample * (sHeight * 0.45f) * 2.2f * amplitudeScale), 0, sHeight - 1);
            uint16_t color = hueToColor(((float)x / sWidth) * 360.0f + timeCounter * 120.0f);
            if (x > 0) {
                sCanvas->drawLine(x - 1, previousY, x, y, color);
                if (y + 1 < sHeight) {
                    sCanvas->drawLine(x - 1, clampValue(previousY + 1, 0, sHeight - 1), x, y + 1, color);
                }
            }
            previousY = y;
        }
    }

    void drawRadial() {
        sCanvas->fillSprite(TFT_BLACK);
        const int minRadius = 20;
        const int maxRadius = 62;
        sCanvas->drawCircle(sCenterX, sCenterY, minRadius, 0x2104);

        for (int i = 0; i < kNumBars; i++) {
            float angle = ((float)i / kNumBars) * 2.0f * M_PI - (M_PI / 2.0f);
            float barLength = sBarHeights[i] * (maxRadius - minRadius);
            int x0 = sCenterX + (int)(minRadius * cosf(angle));
            int y0 = sCenterY + (int)(minRadius * sinf(angle));
            int x1 = sCenterX + (int)((minRadius + barLength) * cosf(angle));
            int y1 = sCenterY + (int)((minRadius + barLength) * sinf(angle));
            sCanvas->drawLine(x0, y0, x1, y1, hueToColor(((float)i / kNumBars) * 360.0f));
            if (sPeakHeights[i] > 0.01f) {
                float peakLength = sPeakHeights[i] * (maxRadius - minRadius);
                sCanvas->drawPixel(
                    sCenterX + (int)((minRadius + peakLength) * cosf(angle)),
                    sCenterY + (int)((minRadius + peakLength) * sinf(angle)),
                    TFT_WHITE
                );
            }
        }
    }

    void drawDotMatrix(float timeCounter) {
        sCanvas->fillSprite(TFT_BLACK);
        const int dotRows = 16;
        int dotWidth = clampValue(sWidth / kNumBars, 1, sWidth);
        int dotHeight = clampValue(sHeight / dotRows, 1, sHeight);
        int innerWidth = clampValue(dotWidth - 2, 1, dotWidth);
        int innerHeight = clampValue(dotHeight - 2, 1, dotHeight);

        for (int column = 0; column < kNumBars; column++) {
            int litRows = (int)(sBarHeights[column] * dotRows);
            uint16_t color = hueToColor(((float)column / kNumBars) * 360.0f + timeCounter * 90.0f);
            for (int row = 0; row < dotRows; row++) {
                int x = column * dotWidth;
                int y = sHeight - ((row + 1) * dotHeight);
                sCanvas->fillRect(x + 1, y + 1, innerWidth, innerHeight, row < litRows ? color : (uint16_t)0x1082);
            }
            if (sPeakHeights[column] > 0.01f) {
                int peakRow = clampValue((int)(sPeakHeights[column] * dotRows), 0, dotRows - 1);
                int x = column * dotWidth;
                int y = sHeight - ((peakRow + 1) * dotHeight);
                sCanvas->fillRect(x + 1, y + 1, innerWidth, innerHeight, TFT_WHITE);
            }
        }
    }

    void drawWaveGrid(float volume, float avgVolume, float timeCounter) {
        sCanvas->fillSprite(TFT_BLACK);
        float baseHue = 240.0f + avgVolume * 120.0f;
        float amplitude = 0.5f + volume * (sHeight / (kWaveLines * 1.2f));
        sWavePhase += 0.05f + volume * 0.25f;

        for (int lineIndex = 0; lineIndex < kWaveLines; lineIndex++) {
            float lineY = ((float)lineIndex + 0.5f) / kWaveLines * sHeight;
            float frequency = 2.0f + ((float)lineIndex / kWaveLines) * 2.0f;
            float linePhase = sWavePhase + ((float)lineIndex / kWaveLines) * M_PI * 2.0f;
            float brightness = 0.6f + 0.4f * ((float)lineIndex / kWaveLines);
            uint16_t color = hueToColor(baseHue + ((float)lineIndex / kWaveLines) * 30.0f + timeCounter * 15.0f);
            uint8_t red = (uint8_t)((((color >> 11) & 0x1F) << 3) * brightness);
            uint8_t green = (uint8_t)((((color >> 5) & 0x3F) << 2) * brightness);
            uint8_t blue = (uint8_t)(((color & 0x1F) << 3) * brightness);
            uint16_t lineColor = sCanvas->color565(red, green, blue);

            int previousX = -1;
            int previousY = -1;
            for (int pointIndex = 0; pointIndex <= kWavePoints; pointIndex++) {
                float t = (float)pointIndex / kWavePoints;
                int x = (int)(t * sWidth);
                int y = clampValue((int)(lineY + amplitude * sinf(frequency * t * 2.0f * M_PI + linePhase)), 0, sHeight - 1);
                if (previousX >= 0) {
                    sCanvas->drawLine(previousX, previousY, x, y, lineColor);
                }
                previousX = x;
                previousY = y;
            }
        }
    }

    void drawInverseBars(float timeCounter) {
        sCanvas->fillSprite(TFT_BLACK);
        int barWidth = clampValue(sWidth / kNumBars, 1, sWidth);
        int maxHeight = sHeight - 2;

        for (int i = 0; i < kNumBars; i++) {
            int x = i * barWidth;
            int filledHeight = (int)(sBarHeights[i] * maxHeight);
            int emptyHeight = maxHeight - filledHeight;
            if (emptyHeight > 0) {
                sCanvas->fillRect(x, 0, barWidth - 1, emptyHeight, rainbowColor(i, timeCounter));
            }
            if (filledHeight > 0) {
                sCanvas->fillRect(x, emptyHeight, barWidth - 1, filledHeight, TFT_BLACK);
            }
            if (sPeakHeights[i] > 0.01f) {
                int peakY = sHeight - 1 - (int)(sPeakHeights[i] * maxHeight);
                sCanvas->fillRect(x, peakY, barWidth - 1, 1, TFT_WHITE);
            }
        }
    }
}

namespace RainbowEffects {
    void begin(M5Canvas* targetCanvas, int canvasWidth, int canvasHeight) {
        sCanvas = targetCanvas;
        sWidth = canvasWidth;
        sHeight = canvasHeight;
        sCenterX = sWidth / 2;
        sCenterY = sHeight / 2;
        reset();
    }

    void reset() {
        resetBars();
        initMatrix();
        initLissajous();
        initFireworks();
        initPolygons();
        initRipples();
        sWavePhase = 0.0f;
    }

    void resetMode(int modeIndex) {
        switch (modeIndex) {
            case 4: initMatrix(); break;
            case 5: initLissajous(); break;
            case 6: initFireworks(); break;
            case 9: initPolygons(); break;
            case 11: initRipples(); break;
            default: break;
        }
    }

    void setControls(float sensitivity, float response) {
        sSensitivity = clampValue(sensitivity, 0.20f, 2.50f);
        sResponse = clampValue(response, 0.20f, 2.50f);
    }

    void updateAudioData() {
        if (!sCanvas) {
            return;
        }

        if (AudioTask::isPlaying()) {
            copyLatestSamples();
        } else {
            memset(sAudioFrame, 0, sizeof(sAudioFrame));
        }

        double sumSquares = 0.0;
        for (int i = 0; i < kFftSamples; i++) {
            float normalized = (float)sAudioFrame[i] / 32768.0f;
            sumSquares += normalized * normalized;
            sFftReal[i] = (double)sAudioFrame[i];
            sFftImag[i] = 0.0;
        }

        sAverageVolume = clampValue((float)sqrt(sumSquares / kFftSamples) * (2.1f * sSensitivity), 0.0f, 1.0f);
        float vuVolume = clampValue((float)AudioTask::vuPeak / 32768.0f * (1.1f * sSensitivity), 0.0f, 1.0f);
        float mixedVolume = clampValue((sAverageVolume * 0.75f) + (vuVolume * 0.25f), 0.0f, 1.0f);
        sReactiveVolume = clampValue(mixedVolume * (0.55f + sResponse * 0.45f), 0.0f, 1.0f);

        sFft.windowing(FFTWindow::Hamming, FFTDirection::Forward);
        sFft.compute(FFTDirection::Forward);
        sFft.complexToMagnitude();

        for (int barIndex = 0; barIndex < kNumBars; barIndex++) {
            int binStart = binForBar(barIndex);
            int binEnd = binForBar(barIndex + 1);
            if (binEnd <= binStart) {
                binEnd = binStart + 1;
            }

            double magnitude = 0.0;
            for (int bin = binStart; bin < binEnd; bin++) {
                magnitude += sFftReal[bin];
            }
            magnitude /= (binEnd - binStart);

            float level = clampValue(log1pf((float)magnitude * (0.0024f * sSensitivity)) * 0.24f, 0.0f, 1.0f);
            level = clampValue(level * (0.28f + sReactiveVolume * 0.55f), 0.0f, 1.0f);

            if (level > sBarHeights[barIndex]) {
                sBarHeights[barIndex] += (level - sBarHeights[barIndex]) * kRise;
            } else {
                sBarHeights[barIndex] = clampValue(sBarHeights[barIndex] - kDecay, 0.0f, 1.0f);
            }

            if (level >= sPeakHeights[barIndex]) {
                sPeakHeights[barIndex] = level;
                sPeakTimers[barIndex] = kPeakHoldFrames;
            } else if (sPeakTimers[barIndex] > 0) {
                sPeakTimers[barIndex]--;
            } else {
                sPeakHeights[barIndex] = clampValue(sPeakHeights[barIndex] - kPeakDecay, 0.0f, 1.0f);
            }
        }
    }

    void render(int modeIndex, float timeCounter) {
        if (!sCanvas) {
            return;
        }

        switch (modeIndex) {
            case 0: drawBars(timeCounter); break;
            case 1: drawWaveform(timeCounter); break;
            case 2: drawRadial(); break;
            case 3: drawDotMatrix(timeCounter); break;
            case 4: updateMatrix(sReactiveVolume); drawMatrix(timeCounter); break;
            case 5: updateLissajous(sAverageVolume, timeCounter); drawLissajous(timeCounter); break;
            case 6: updateFireworks(sReactiveVolume); drawFireworks(); break;
            case 7: drawMirror(timeCounter); break;
            case 8: drawKaleidoscope(sReactiveVolume, timeCounter); break;
            case 9: updatePolygons(sReactiveVolume); drawPolygons(); break;
            case 10: drawWaveGrid(sReactiveVolume, sAverageVolume, timeCounter); break;
            case 11: updateRipples(sReactiveVolume); drawRipples(timeCounter); break;
            case 12: drawInverseBars(timeCounter); break;
            default: drawBars(timeCounter); break;
        }
    }
}
