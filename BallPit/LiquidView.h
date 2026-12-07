// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <M5Unified.h>
#include "Liquid.h"

// Draws the 3D liquid as lit beads seen through the front glass of the box.
class LiquidView {
public:
    // Depth cues. The simulator switches them on one by one for the README.
    enum Effect : uint8_t {
        Perspective = 1,   // far beads are smaller and pulled to the center
        DepthShading = 2,  // far beads are darker
        SpeedColor = 4,    // still liquid is deep, moving liquid light, spray white
        Lighting = 8,      // diffuse shading and a specular highlight
        Labels = 16,
        AllEffects = 31
    };
    // Four liquid palettes and the ball pit, where every bead keeps its own
    // color. The ball pit is the default; button A then goes Ocean, Lagoon...
    static constexpr int Palettes = 5, BallPit = 4, BallColors = 6;

    uint8_t effects = AllEffects;

    // Starts a color sweep towards the next palette and shows its name.
    void nextPalette();
    // Shows a short caption at the top of the screen.
    void showLabel(const char* text, float seconds = 1.4f);
    int palette() const { return palette_; }
    static const char* paletteName(int palette);

    void draw(M5Canvas& canvas, const Liquid& liquid, float elapsed);

private:
    static constexpr int Depths = 8, Speeds = 16, Shades = 8, Phases = 4, Side = 9, Pixels = Side * Side;
    static constexpr int Buckets = 16;
    // Every color a bead pixel can take, precomputed in display byte order.
    uint16_t colors_[BallPit][Depths][Speeds][Shades]{};
    uint16_t balls_[BallColors][Depths][Shades]{};
    // Per depth (bead size) and half-pixel offset: shade index and coverage.
    uint8_t shade_[Depths][Phases][Pixels]{};
    uint8_t coverage_[Depths][Phases][Pixels]{};   // alpha, 0..32
    uint8_t speed_[Settings::MaxParticles]{};      // smoothed speed level, x16
    int16_t next_[Settings::MaxParticles]{};
    int palette_ = BallPit, previous_ = BallPit;   // the ball pit is the default
    float sweep_ = 1;                              // palette change progress, 0..1
    const char* label_ = nullptr;
    float labelTime_ = 0, labelLength_ = 1;
    bool initialized_ = false;
    void initialize();
    void drawLabel(M5Canvas& canvas);
};
