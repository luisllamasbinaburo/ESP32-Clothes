// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: AGPL-3.0-or-later
#include "ClothApp.h"
#include <algorithm>
#include <cmath>
#include <cstring>

bool ClothApp::Begin() {
    _canvas.setColorDepth(16);
    if (!_canvas.createSprite(M5.Display.width(), M5.Display.height())) return false;
    _canvas.setTextSize(1);
    _last = millis();
    _pending = 0;
    _gx = 0; _gy = 1;
    _pins = Cloth::Pins::Corners;
    Reset();
    return true;
}

void ClothApp::Reset() {
    _cloth.Begin(_canvas.width(), _canvas.height(), _pins);
    _pending = 0;
}

void ClothApp::Update(uint32_t now, float ax, float ay, bool release, bool nextPins) {
    // Portrait StickC Plus axes. Missing IMU readings are handled by the sketch.
    const uint32_t elapsed = now - _last;  // Unsigned subtraction also handles millis() rollover.
    const float smoothing = 1 - std::pow(1 - Config::ImuSmoothing,
        std::min(elapsed, Config::MaxCatchUpMs) / 20.0f);
    _gx += (std::max(-1.5f, std::min(-ax, 1.5f)) - _gx) * smoothing;
    _gy += (std::max(-1.5f, std::min(ay, 1.5f)) - _gy) * smoothing;
    if (nextPins) {
        _pins = static_cast<Cloth::Pins>((static_cast<int>(_pins) + 1) % 3);
        Reset();
    } else if (release) {
        if (_cloth.Released()) Reset();
        else _cloth.Release();
    }
    _last = now;
    _pending += std::min(elapsed, Config::MaxCatchUpMs);
    _pending = std::min(_pending, Config::MaxCatchUpMs);
    const float g = Config::Gravity * _canvas.height();
    while (_pending >= Config::StepMs) {
        _cloth.Step(_gx * g, _gy * g);
        _pending -= Config::StepMs;
    }
}

// Scan conversion shared by hardware and simulator, so both rasterize the fabric identically.
void ClothApp::Triangle(const Cloth::Particle& a, const Cloth::Particle& b,
                        const Cloth::Particle& c, uint16_t color) {
    const Cloth::Particle* v[] = {&a, &b, &c};
    const int first = std::max(0, static_cast<int>(std::ceil(std::min({a.y, b.y, c.y}))));
    const int last = std::min(static_cast<int>(_canvas.height()) - 1,
                              static_cast<int>(std::floor(std::max({a.y, b.y, c.y}))));
    for (int y = first; y <= last; ++y) {
        float hits[3];
        int count = 0;
        for (int e = 0; e < 3; ++e) {
            const auto& p = *v[e]; const auto& q = *v[(e + 1) % 3];
            if ((p.y <= y && q.y > y) || (q.y <= y && p.y > y))
                hits[count++] = p.x + (q.x - p.x) * (y - p.y) / (q.y - p.y);
        }
        if (count < 2) continue;
        const int left = static_cast<int>(std::ceil(std::min(hits[0], hits[1])));
        const int right = static_cast<int>(std::floor(std::max(hits[0], hits[1])));
        if (right >= left) _canvas.drawFastHLine(left, y, right - left + 1, color);
    }
}

void ClothApp::Draw() {
    const uint16_t background = _canvas.color565(10, 17, 27);
    const uint16_t grid = _canvas.color565(19, 30, 43);
    const uint16_t thread = _canvas.color565(64, 194, 205);
    const uint16_t white = _canvas.color565(225, 238, 241);
    _canvas.fillScreen(background);
    for (int x = 8; x < _canvas.width(); x += 16)
        for (int y = 28; y < _canvas.height() * 0.88f; y += 16) _canvas.drawPixel(x, y, grid);
    for (int row = 0; row + 1 < Config::Rows; ++row) {
        for (int col = 0; col + 1 < Config::Columns; ++col) {
            const auto& a = _cloth.At(col, row); const auto& b = _cloth.At(col + 1, row);
            const auto& c = _cloth.At(col + 1, row + 1); const auto& d = _cloth.At(col, row + 1);
            // A woven checker pattern follows the particles; folds remain visible as it deforms.
            const bool light = ((row / 2 + col / 2) & 1) != 0;
            const float ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z;
            const float vx = d.x - a.x, vy = d.y - a.y, vz = d.z - a.z;
            const float nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
            const float length = std::sqrt(nx * nx + ny * ny + nz * nz);
            const float lighting = length > 0.0001f ? std::fabs((-0.2f * nx - 0.3f * ny + 0.93f * nz) / length) : 0;
            const int shade = std::min(7, static_cast<int>(lighting * 8));
            const float brightness = 0.38f + shade * 0.085f;
            const uint16_t face = _canvas.color565(
                static_cast<uint8_t>((light ? 36 : 22) * brightness),
                static_cast<uint8_t>((light ? 166 : 105) * brightness),
                static_cast<uint8_t>((light ? 186 : 145) * brightness));
            Triangle(a, b, c, face); Triangle(a, c, d, face);
        }
    }
    for (int row = 0; row < Config::Rows; ++row) {
        for (int col = 0; col < Config::Columns; ++col) {
            const auto& a = _cloth.At(col, row);
            auto line = [&](const Cloth::Particle& b, uint16_t color) {
                _canvas.drawLine(std::lround(a.x), std::lround(a.y), std::lround(b.x), std::lround(b.y), color);
            };
            if (col + 1 < Config::Columns) line(_cloth.At(col + 1, row), row % 2 == 0 ? thread : grid);
            if (row + 1 < Config::Rows) line(_cloth.At(col, row + 1), col % 2 == 0 ? thread : grid);
        }
    }
    for (const auto& p : _cloth.Particles()) if (p.pinned) {
        _canvas.fillCircle(std::lround(p.x), std::lround(p.y), 3, _canvas.color565(255, 170, 72));
        _canvas.drawPixel(std::lround(p.x), std::lround(p.y), white);
    }
    const int floor = static_cast<int>(_canvas.height() * 0.88f) + 2;
    _canvas.drawFastHLine(2, floor, _canvas.width() - 4, thread);
    _canvas.setTextColor(white);
    _canvas.drawString("CLOTH", 6, 8);
    const char* mode = _cloth.Released() ? "FREE" :
        _pins == Cloth::Pins::Corners ? "2 PINS" : _pins == Cloth::Pins::TopEdge ? "EDGE" : "1 PIN";
    _canvas.setTextColor(thread);
    _canvas.drawString(mode, _canvas.width() - 6 - static_cast<int>(std::strlen(mode)) * 6, 8);
    _canvas.setTextColor(white);
    _canvas.drawString(_cloth.Released() ? "A RESET" : "A DROP", 6, _canvas.height() - 16);
    _canvas.drawString("B PINS", _canvas.width() - 42, _canvas.height() - 16);
    _canvas.pushSprite(0, 0);
}
