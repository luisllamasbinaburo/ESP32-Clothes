// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "Cloth.h"
#include <M5Unified.h>

class ClothApp {
public:
    bool Begin();
    void Update(uint32_t now, float ax, float ay, bool release, bool nextPins);
    void Draw();
    const Cloth& Simulation() const { return _cloth; }
private:
    void Reset();
    void Triangle(const Cloth::Particle& a, const Cloth::Particle& b,
                  const Cloth::Particle& c, uint16_t color);
    Cloth _cloth;
    M5Canvas _canvas{&M5.Display};
    Cloth::Pins _pins = Cloth::Pins::Corners;
    float _gx = 0, _gy = 1;
    uint32_t _last = 0, _pending = 0;
};
