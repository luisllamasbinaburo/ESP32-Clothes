// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <stdint.h>

namespace Config {
constexpr int Columns = 13;
constexpr int Rows = 19;
constexpr int SolverPasses = 8;
constexpr uint32_t StepMs = 8;           // Fixed 125 Hz physics, independent of rendering.
constexpr uint32_t MaxCatchUpMs = 64;
constexpr uint32_t FrameMs = 20;         // Render at most 50 frames per second.
constexpr float Gravity = 2.8f;          // Screen heights per second squared at 1 g.
constexpr float ImuSmoothing = 0.18f;
constexpr float Damping = 0.994f;        // Velocity retained per physics step.
constexpr float ShearStiffness = 0.55f;
constexpr float BendStiffness = 0.015f;
constexpr float Wind = 0.45f;            // Screen heights per second squared, perpendicular to the screen.
constexpr float ClothWidth = 0.76f;      // Fraction of display width.
constexpr float ClothHeight = 0.55f;     // Fraction of display height.
}
