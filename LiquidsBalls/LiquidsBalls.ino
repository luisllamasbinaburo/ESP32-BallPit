// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: AGPL-3.0-or-later
#include <M5Unified.h>
#include "Config.h"
#include "Liquid.h"
#include "LiquidView.h"
#include <cmath>
#include <cstdio>

Liquid liquid;
LiquidView view;
M5Canvas canvas(&M5.Display);
uint32_t lastFrame = 0;
int currentPalette = 0;
bool displayReady = false;
float smoothX = 0, smoothY = 1;

void setup() {
    auto config = M5.config();
    M5.begin(config);
    M5.Display.setRotation(Settings::Rotation);
    M5.Display.setBrightness(160);
    canvas.setColorDepth(16);
    displayReady = canvas.createSprite(M5.Display.width(), M5.Display.height()) != nullptr;
    if (!displayReady) {
        M5.Display.fillScreen(0);
        M5.Display.setTextColor(0xFFFF);
        M5.Display.drawString("Framebuffer allocation failed", 2, 10);
        return;
    }
    liquid.begin(canvas.width(), canvas.height());
    lastFrame = micros();
}

void loop() {
    if (!displayReady) { delay(100); return; }
    const uint32_t now = micros();
    const uint32_t elapsed = now - lastFrame;
    if (elapsed < Settings::FrameMicros) { delay(1); return; }
    lastFrame = now;
    M5.update();
    if (M5.BtnA.wasPressed()) currentPalette = (currentPalette + 1) % 3;
    if (M5.BtnB.wasPressed()) liquid.reset();
    float ax = 0, ay = 0, az = 0;
    const float dt = elapsed * 0.000001f;
    if (M5.Imu.getAccel(&ax, &ay, &az) && std::isfinite(ax) && std::isfinite(ay)) {
        const float blend = 1.0f - std::exp(-dt * 22.0f);
        smoothX += (ax * Settings::ImuXSign - smoothX) * blend;
        smoothY += (ay * Settings::ImuYSign - smoothY) * blend;
    }
    liquid.update(dt, smoothX, smoothY);
    view.draw(canvas, liquid, currentPalette, smoothX, smoothY);
    if (Settings::ShowStats) {
        char text[32];
        std::snprintf(text, sizeof(text), "%d balls / %.0f fps", liquid.count(), 1.0f / dt);
        canvas.setTextColor(0xFFFF);
        canvas.drawString(text, 4, 4);
    }
    canvas.pushSprite(0, 0);
}
