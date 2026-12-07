// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: AGPL-3.0-or-later
// Verlet integration and distance constraints, extended from ESP32-VerletRope.
#pragma once
#include "Config.h"
#include <array>
#include <vector>

class Cloth {
public:
    enum class Pins { Corners, TopEdge, OneCorner };
    struct Particle {
        float x = 0, y = 0, z = 0, oldX = 0, oldY = 0, oldZ = 0;
        float homeX = 0, homeY = 0, homeZ = 0;
        bool pinned = false;
    };
    struct Link { int a, b; float rest, stiffness; };

    void Begin(float width, float height, Pins pins = Pins::Corners);
    void Step(float gx, float gy);
    void Release();
    bool Released() const { return _released; }
    Pins PinMode() const { return _pins; }
    const Particle& At(int column, int row) const { return _particles[row * Config::Columns + column]; }
    const std::array<Particle, Config::Columns * Config::Rows>& Particles() const { return _particles; }
    const std::vector<Link>& Links() const { return _links; }
    float MaxStretch() const;

private:
    void AddLink(int a, int b, float stiffness);
    void Solve(const Link& link);
    void Constrain(Particle& p, bool friction);
    std::array<Particle, Config::Columns * Config::Rows> _particles{};
    std::vector<Link> _links;
    float _width = 0, _height = 0;
    float _time = 0;
    Pins _pins = Pins::Corners;
    bool _released = false;
};
