// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "Config.h"
#include <cstdint>

struct Particle {
    float x, y, vx, vy;
    float oldX, oldY, density, nearDensity;
    float dx, dy;
};

class Liquid {
public:
    void begin(int width, int height, int count = Settings::ParticleCount);
    // Drops the liquid as a block from the side opposite to gravity.
    void reset(float gravityY = 1);
    void update(float elapsed, float gravityX, float gravityY);
    void impulse(float x, float y);
    int count() const { return count_; }
    int width() const { return width_; }
    int height() const { return height_; }
    const Particle& particle(int index) const { return particles_[index]; }
    uint32_t candidateChecks() const { return checks_; }
    float droppedTime() const { return droppedTime_; }
private:
    static constexpr int MaxGrid = 48 * 48;
    Particle particles_[Settings::MaxParticles]{};
    int16_t heads_[MaxGrid]{}, next_[Settings::MaxParticles]{};
    int count_ = 0, width_ = 135, height_ = 240, columns_ = 0, rows_ = 0;
    float accumulator_ = 0, droppedTime_ = 0;
    uint32_t checks_ = 0;
    void grid();
    void step(float gx, float gy);
    void confine(Particle& p);
    template<class F> void pairs(F callback);
};
