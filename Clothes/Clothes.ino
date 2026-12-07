// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: AGPL-3.0-or-later
// Tilt the device to move the fabric. A: release/reset. B: next pin arrangement.
#include <M5Unified.h>
#include "ClothApp.h"

ClothApp app;
bool ready = false;
uint32_t lastFrame = 0;
float accelX = 0, accelY = 1;

void setup() {
    auto cfg = M5.config();
    M5.begin(cfg);
    M5.Display.setRotation(0);
    ready = app.Begin();
    if (!ready) {
        M5.Display.fillScreen(0);
        M5.Display.setTextColor(0xFFFF);
        M5.Display.drawString("Canvas allocation failed", 0, 0);
    }
    lastFrame = millis();
    if (ready) app.Draw();
}

void loop() {
    if (!ready) { delay(100); return; }
    M5.update();
    float ax, ay, az;
    if (M5.Imu.getAccel(&ax, &ay, &az)) { accelX = ax; accelY = ay; }
    const uint32_t now = millis();
    app.Update(now, accelX, accelY, M5.BtnA.wasPressed(), M5.BtnB.wasPressed());
    if (now - lastFrame >= Config::FrameMs) {
        app.Draw();
        lastFrame = now;
    }
    delay(1);
}
