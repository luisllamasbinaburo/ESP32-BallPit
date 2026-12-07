// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: AGPL-3.0-or-later
#include "Liquid.h"
#include <algorithm>
#include <cmath>

namespace {
float clamp(float x, float low, float high) { return std::max(low, std::min(high, x)); }
}

void Liquid::begin(int width, int height, int count) {
    // The bounded grid supports displays up to 432 pixels on either axis.
    width_ = std::max(32, std::min(432, width));
    height_ = std::max(32, std::min(432, height));
    columns_ = int(std::ceil(width_ / Settings::SmoothingRadius));
    rows_ = int(std::ceil(height_ / Settings::SmoothingRadius));
    const int capacity = int((width_ - 8) / 4.7f) * int((height_ - 8) / 4.1f);
    count_ = std::max(1, std::min({count, Settings::MaxParticles, capacity}));
    reset();
}

void Liquid::reset(float gravityY) {
    const int columns = std::max(1, int((width_ - 10) / 4.7f));
    const bool fromTop = !(gravityY < 0);
    for (int i = 0; i < count_; ++i) {
        auto& p = particles_[i];
        p = {};
        const int row = i / columns;
        // A small deterministic jitter breaks up the initial lattice, so the
        // falling block splashes instead of landing as a rigid grid.
        p.x = 5.0f + (i % columns) * 4.7f + (row & 1) * 1.9f + std::sin(i * 7.13f) * 0.6f;
        p.y = fromTop ? 5.0f + row * 4.1f : height_ - 5.0f - row * 4.1f;
        p.vx = std::sin(i * 1.7f) * 8.0f;
        confine(p);
    }
    accumulator_ = droppedTime_ = 0;
}

void Liquid::grid() {
    std::fill(heads_, heads_ + columns_ * rows_, int16_t(-1));
    for (int i = 0; i < count_; ++i) {
        const auto& p = particles_[i];
        const int x = std::max(0, std::min(columns_ - 1, int(p.x / Settings::SmoothingRadius)));
        const int y = std::max(0, std::min(rows_ - 1, int(p.y / Settings::SmoothingRadius)));
        const int cell = y * columns_ + x;
        next_[i] = heads_[cell];
        heads_[cell] = int16_t(i);
    }
}

template<class F> void Liquid::pairs(F callback) {
    const float h = Settings::SmoothingRadius;
    for (int i = 0; i < count_; ++i) {
        const auto& a = particles_[i];
        const int cx = std::max(0, std::min(columns_ - 1, int(a.x / h)));
        const int cy = std::max(0, std::min(rows_ - 1, int(a.y / h)));
        for (int y = std::max(0, cy - 1); y <= std::min(rows_ - 1, cy + 1); ++y)
            for (int x = std::max(0, cx - 1); x <= std::min(columns_ - 1, cx + 1); ++x)
                for (int j = heads_[y * columns_ + x]; j >= 0; j = next_[j]) {
                    if (j <= i) continue;
                    ++checks_;
                    const float dx = particles_[j].x - a.x, dy = particles_[j].y - a.y;
                    const float d2 = dx * dx + dy * dy;
                    if (d2 >= h * h) continue;
                    // Coincident centers get a deterministic separating normal.
                    if (d2 < 0.000001f) callback(i, j, 1.0f, 0.0f, 0.999f);
                    else {
                        const float distance = std::sqrt(d2);
                        callback(i, j, dx / distance, dy / distance, 1.0f - distance / h);
                    }
                }
    }
}

void Liquid::confine(Particle& p) {
    const float r = Settings::Radius + 1;
    p.x = clamp(p.x, r, width_ - r - 1);
    p.y = clamp(p.y, r, height_ - r - 1);
}

void Liquid::step(float gx, float gy) {
    constexpr float dt = Settings::Step;
    for (int i = 0; i < count_; ++i) {
        auto& p = particles_[i];
        p.oldX = p.x; p.oldY = p.y;
        p.vx = (p.vx + gx * Settings::Gravity * dt) * 0.9997f;
        p.vy = (p.vy + gy * Settings::Gravity * dt) * 0.9997f;
        const float speed2 = p.vx * p.vx + p.vy * p.vy;
        if (speed2 > Settings::MaxSpeed * Settings::MaxSpeed) {
            const float scale = Settings::MaxSpeed / std::sqrt(speed2);
            p.vx *= scale; p.vy *= scale;
        }
        p.x += p.vx * dt; p.y += p.vy * dt;
        confine(p);
        p.density = p.nearDensity = p.dx = p.dy = 0;
    }
    grid();
    pairs([&](int i, int j, float, float, float q) {
        const float q2 = q * q;
        particles_[i].density += q2; particles_[j].density += q2;
        particles_[i].nearDensity += q2 * q; particles_[j].nearDensity += q2 * q;
    });
    // Double-density relaxation: pressure preserves volume; near-pressure
    // prevents clumping, while weak negative pressure gives surface cohesion.
    pairs([&](int i, int j, float nx, float ny, float q) {
        auto& a = particles_[i]; auto& b = particles_[j];
        const float pressure = Settings::Pressure * (a.density + b.density - 2 * Settings::RestDensity);
        const float near = Settings::NearPressure * (a.nearDensity + b.nearDensity);
        const float displacement = clamp((pressure * q + near * q * q) * dt * dt * 0.5f, -0.22f, 0.65f);
        a.dx -= nx * displacement; a.dy -= ny * displacement;
        b.dx += nx * displacement; b.dy += ny * displacement;
    });
    for (int i = 0; i < count_; ++i) {
        auto& p = particles_[i];
        // Bound each correction independently of neighborhood density.
        p.x += clamp(p.dx, -1.2f, 1.2f); p.y += clamp(p.dy, -1.2f, 1.2f);
        confine(p);
        const float incomingX = p.vx, incomingY = p.vy;
        p.vx = (p.x - p.oldX) / dt; p.vy = (p.y - p.oldY) / dt;
        const float r = Settings::Radius + 1;
        // Reflect the incoming velocity, rather than the clamped displacement.
        if (p.x <= r + 0.001f && (p.vx < 0 || incomingX < 0))
            p.vx = std::max(std::fabs(p.vx), std::fabs(incomingX)) * Settings::Restitution;
        if (p.x >= width_ - r - 1.001f && (p.vx > 0 || incomingX > 0))
            p.vx = -std::max(std::fabs(p.vx), std::fabs(incomingX)) * Settings::Restitution;
        if (p.y <= r + 0.001f && (p.vy < 0 || incomingY < 0))
            p.vy = std::max(std::fabs(p.vy), std::fabs(incomingY)) * Settings::Restitution;
        if (p.y >= height_ - r - 1.001f && (p.vy > 0 || incomingY > 0))
            p.vy = -std::max(std::fabs(p.vy), std::fabs(incomingY)) * Settings::Restitution;
        p.dx = p.dy = 0;
    }
    // Rebuild after relaxation so viscosity never uses stale cell membership.
    grid();
    pairs([&](int i, int j, float, float, float q) {
        auto& a = particles_[i]; auto& b = particles_[j];
        const float weight = Settings::Viscosity * dt * q * q;
        const float dx = (b.vx - a.vx) * weight, dy = (b.vy - a.vy) * weight;
        a.dx += dx; a.dy += dy; b.dx -= dx; b.dy -= dy;
    });
    for (int i = 0; i < count_; ++i) {
        particles_[i].vx += particles_[i].dx; particles_[i].vy += particles_[i].dy;
    }
}

void Liquid::update(float elapsed, float gx, float gy) {
    if (!std::isfinite(elapsed) || elapsed <= 0 || !std::isfinite(gx) || !std::isfinite(gy)) return;
    gx = clamp(gx, -2, 2); gy = clamp(gy, -2, 2);
    // Drop excess time after a stall: the solver never takes a giant time step.
    const float accepted = std::min(elapsed, Settings::Step * Settings::MaxStepsPerFrame);
    droppedTime_ += elapsed - accepted;
    accumulator_ += accepted;
    checks_ = 0;
    int steps = 0;
    while (accumulator_ + 0.0000001f >= Settings::Step && steps < Settings::MaxStepsPerFrame) {
        step(gx, gy); accumulator_ -= Settings::Step; ++steps;
    }
    accumulator_ = std::max(0.0f, accumulator_);
}

void Liquid::impulse(float x, float y) {
    for (int i = 0; i < count_; ++i) {
        particles_[i].vx += x; particles_[i].vy += y;
    }
}
