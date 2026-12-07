// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

namespace Settings {
constexpr int ParticleCount = 480;
constexpr int MaxParticles = 640;
constexpr float Radius = 2.15f;
constexpr float SmoothingRadius = 9.0f;
constexpr float RestDensity = 3.2f;
constexpr float Pressure = 18000.0f;
constexpr float NearPressure = 45000.0f;
constexpr float Viscosity = 2.0f;
constexpr float Gravity = 760.0f;
constexpr float Restitution = 0.28f;
constexpr float MaxSpeed = 420.0f;
constexpr float Step = 1.0f / 120.0f;
constexpr int MaxStepsPerFrame = 6;
constexpr unsigned FrameMicros = 16667;
constexpr int Rotation = 0;
// Portrait StickC mapping. Flip either sign if your mounting differs.
constexpr float ImuXSign = -1.0f;
constexpr float ImuYSign = 1.0f;
constexpr bool ShowStats = false;
static_assert(ParticleCount > 0 && ParticleCount <= MaxParticles, "Invalid particle count");
}
