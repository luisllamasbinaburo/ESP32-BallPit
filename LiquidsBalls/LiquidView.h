// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <M5Unified.h>
#include "Liquid.h"

class LiquidView {
public:
    void draw(M5Canvas& canvas, const Liquid& liquid, int palette = 0, float tiltX = 0, float tiltY = 0);
private:
    static constexpr int Layers = 6, Phases = 4, Side = 8, Pixels = Side * Side;
    // Sphere lighting and subpixel coverage are computed once at startup.
    uint16_t sprites_[3][Layers][2][Phases][Pixels]{};
    uint8_t coverage_[Layers][Phases][Pixels]{};
    uint8_t shadows_[Layers][Phases][Pixels]{};
    bool initialized_ = false;
    void initialize();
};
