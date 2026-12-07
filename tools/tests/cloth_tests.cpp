// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: AGPL-3.0-or-later
#include "Cloth.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <utility>

static void Require(bool ok, const char* message) {
    if (!ok) { std::fprintf(stderr, "%s\n", message); std::exit(1); }
}

static void Validate(const Cloth& cloth, float w, float h) {
    for (const auto& p : cloth.Particles()) {
        Require(std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z), "Non-finite particle position");
        Require(std::fabs(p.z) <= w * 0.4f + 0.01f, "Particle outside depth bounds");
        Require(p.x >= 1.99f && p.x <= w - 2.99f, "Particle outside horizontal bounds");
        Require(p.y >= h * 0.11f - 0.01f && p.y <= h * 0.88f + 0.01f, "Particle outside vertical bounds");
        if (p.pinned) Require(p.x == p.homeX && p.y == p.homeY && p.z == p.homeZ, "Pinned particle moved");
    }
}

int main() {
    for (const auto& size : {std::pair<float, float>{135.0f, 240.0f}, {80.0f, 160.0f}, {320.0f, 240.0f}}) {
        for (int mode = 0; mode < 3; ++mode) {
            Cloth cloth;
            cloth.Begin(size.first, size.second, static_cast<Cloth::Pins>(mode));
            int pinned = 0;
            for (const auto& p : cloth.Particles()) pinned += p.pinned;
            Require(pinned == (mode == 0 ? 2 : mode == 1 ? Config::Columns : 1), "Wrong pin count");
            // Settle, tilt through several complete turns, release and collect on the floor.
            for (int tick = 0; tick < 3000; ++tick) {
                const float angle = tick < 500 ? 0.0f : (tick - 500) * 0.006f;
                cloth.Step(std::sin(angle) * size.second * 2.8f, std::cos(angle) * size.second * 2.8f);
                Validate(cloth, size.first, size.second);
                if (tick == 499) {
                    std::printf("%gx%g mode %d settled stretch: %.3f\n", size.first, size.second, mode, cloth.MaxStretch());
                    Require(cloth.MaxStretch() < 1.25f, "Structural links stretched too far at rest");
                }
                if (tick == 2000) cloth.Release();
            }
            Require(cloth.Released(), "Release did not change state");
            for (const auto& p : cloth.Particles()) Require(!p.pinned, "Release left a pinned particle");
            for (int tick = 0; tick < 1500; ++tick) cloth.Step(0, size.second * 2.8f);
            Validate(cloth, size.first, size.second);
            float meanY = 0;
            for (const auto& p : cloth.Particles()) meanY += p.y / cloth.Particles().size();
            Require(meanY > size.second * 0.65f, "Released fabric did not fall towards the floor");
        }
    }
    std::puts("Cloth stability, pins, release, floor contact and screen scaling passed.");
}
