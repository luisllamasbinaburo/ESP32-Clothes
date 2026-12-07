// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: AGPL-3.0-or-later
#include "Cloth.h"
#include <algorithm>
#include <cmath>

void Cloth::Begin(float width, float height, Pins pins) {
    _width = width;
    _height = height;
    _pins = pins;
    _released = false;
    _time = 0;
    const float left = width * (1 - Config::ClothWidth) / 2;
    const float top = height * 0.16f;
    const float dx = width * Config::ClothWidth / (Config::Columns - 1);
    const float dy = height * Config::ClothHeight / (Config::Rows - 1);
    for (int row = 0; row < Config::Rows; ++row) {
        for (int col = 0; col < Config::Columns; ++col) {
            Particle& p = _particles[row * Config::Columns + col];
            p.x = p.oldX = p.homeX = left + col * dx;
            p.y = p.oldY = p.homeY = top + row * dy;
            p.pinned = row == 0 && (col == 0 || pins == Pins::TopEdge ||
                       (pins == Pins::Corners && col == Config::Columns - 1));
            // A tiny initial ripple breaks the symmetry of a perfectly flat sheet.
            p.z = p.oldZ = p.homeZ = p.pinned ? 0 : width * 0.012f * std::sin(col * 0.8f + row * 0.6f);
        }
    }
    _links.clear();
    _links.reserve(Config::Columns * Config::Rows * 6);
    for (int row = 0; row < Config::Rows; ++row) {
        for (int col = 0; col < Config::Columns; ++col) {
            const int i = row * Config::Columns + col;
            if (col + 1 < Config::Columns) AddLink(i, i + 1, 1);
            if (row + 1 < Config::Rows) AddLink(i, i + Config::Columns, 1);
            // Both diagonals keep the grid from collapsing like a net of hinges.
            if (col + 1 < Config::Columns && row + 1 < Config::Rows) {
                AddLink(i, i + Config::Columns + 1, Config::ShearStiffness);
                AddLink(i + 1, i + Config::Columns, Config::ShearStiffness);
            }
            // Soft two-hop constraints resist sharp folds without making the cloth rigid.
            if (col + 2 < Config::Columns) AddLink(i, i + 2, Config::BendStiffness);
            if (row + 2 < Config::Rows) AddLink(i, i + 2 * Config::Columns, Config::BendStiffness);
        }
    }
}

void Cloth::AddLink(int a, int b, float stiffness) {
    const float dx = _particles[b].x - _particles[a].x;
    const float dy = _particles[b].y - _particles[a].y;
    const float dz = _particles[b].z - _particles[a].z;
    _links.push_back({a, b, std::sqrt(dx * dx + dy * dy + dz * dz), stiffness});
}

void Cloth::Release() {
    _released = true;
    for (Particle& p : _particles) p.pinned = false;
}

void Cloth::Step(float gx, float gy) {
    constexpr float dt = Config::StepMs / 1000.0f;
    _time += dt;
    const float wind = Config::Wind * _height * (0.65f * std::sin(_time * 1.7f) + 0.35f * std::sin(_time * 3.1f));
    for (Particle& p : _particles) {
        if (p.pinned) continue;
        const float vx = (p.x - p.oldX) * Config::Damping;
        const float vy = (p.y - p.oldY) * Config::Damping;
        const float vz = (p.z - p.oldZ) * Config::Damping;
        p.oldX = p.x;
        p.oldY = p.y;
        p.oldZ = p.z;
        p.x += vx + gx * dt * dt;
        p.y += vy + gy * dt * dt;
        const float ripple = 0.7f + 0.3f * std::sin(p.homeX * 0.07f + p.homeY * 0.04f + _time * 2);
        p.z += vz + wind * ripple * dt * dt;
        Constrain(p, true);
    }
    for (int pass = 0; pass < Config::SolverPasses; ++pass) {
        // Alternating traversal reduces the directional bias of sequential relaxation.
        if (pass & 1) {
            for (auto it = _links.rbegin(); it != _links.rend(); ++it) Solve(*it);
        } else {
            for (const Link& link : _links) Solve(link);
        }
        for (Particle& p : _particles) {
            if (p.pinned) {
                p.x = p.oldX = p.homeX;
                p.y = p.oldY = p.homeY;
                p.z = p.oldZ = p.homeZ;
            } else Constrain(p, false);
        }
    }
}

void Cloth::Solve(const Link& link) {
    Particle& a = _particles[link.a];
    Particle& b = _particles[link.b];
    const float wa = a.pinned ? 0.0f : 1.0f;
    const float wb = b.pinned ? 0.0f : 1.0f;
    if (wa + wb == 0) return;
    const float dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
    const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (d < 0.00001f) return;
    const float k = (d - link.rest) / d * link.stiffness / (wa + wb);
    a.x += dx * k * wa; a.y += dy * k * wa;
    a.z += dz * k * wa;
    b.x -= dx * k * wb; b.y -= dy * k * wb;
    b.z -= dz * k * wb;
}

void Cloth::Constrain(Particle& p, bool friction) {
    const float x = std::max(2.0f, std::min(p.x, _width - 3));
    const float y = std::max(_height * 0.11f, std::min(p.y, _height * 0.88f));
    const float z = std::max(-_width * 0.4f, std::min(p.z, _width * 0.4f));
    if (friction) {
        // Cancel velocity into a wall and dissipate tangential motion on contact.
        if (x != p.x) { p.oldX = x; p.oldY = p.y - (p.y - p.oldY) * 0.8f; }
        if (y != p.y) { p.oldY = y; p.oldX = p.x - (p.x - p.oldX) * 0.8f; }
        if (z != p.z) p.oldZ = z;
    }
    p.x = x; p.y = y; p.z = z;
}

float Cloth::MaxStretch() const {
    float maximum = 1;
    for (const Link& link : _links) {
        if (link.stiffness != 1) continue;
        const float dx = _particles[link.a].x - _particles[link.b].x;
        const float dy = _particles[link.a].y - _particles[link.b].y;
        const float dz = _particles[link.a].z - _particles[link.b].z;
        maximum = std::max(maximum, std::sqrt(dx * dx + dy * dy + dz * dz) / link.rest);
    }
    return maximum;
}
