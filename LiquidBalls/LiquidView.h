// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <M5Unified.h>
#include "Liquid.h"

class LiquidView {
public:
    // Render layers. The simulator draws them one at a time for the README.
    enum Layer : uint8_t { Background = 1, Body = 2, Shadows = 4, Beads = 8, Labels = 16, AllLayers = 31 };
    static constexpr int Palettes = 4;

    uint8_t layers = AllLayers;

    // Starts a color sweep towards the next palette and shows its name.
    void nextPalette();
    // Shows a short caption at the bottom of the screen.
    void showLabel(const char* text, float seconds = 1.4f);
    int palette() const { return palette_; }
    static const char* paletteName(int palette);

    void draw(M5Canvas& canvas, const Liquid& liquid, float elapsed, float tiltX = 0, float tiltY = 0);

private:
    static constexpr int Depths = 6, Tints = 3, Phases = 4, Side = 8, Pixels = Side * Side;
    static constexpr int BodySide = 12;
    // Sphere lighting and subpixel coverage are computed once, then reused.
    uint16_t sprites_[Palettes][Depths][Tints][Phases][Pixels]{};
    uint8_t coverage_[Depths][Phases][Pixels]{};   // alpha, 0..32
    uint8_t shadows_[Depths][Phases][Pixels]{};    // alpha, 0..32
    uint8_t body_[BodySide * BodySide]{};          // alpha, 0..32
    uint8_t foam_[Settings::MaxParticles]{};       // smoothed 0..255 per bead
    int palette_ = 0, previous_ = 0;
    float sweep_ = 1;                              // palette change progress, 0..1
    const char* label_ = nullptr;
    float labelTime_ = 0, labelLength_ = 1;
    bool initialized_ = false;
    void initialize();
    void updateFoam(const Liquid& liquid, float elapsed);
    void drawLabel(M5Canvas& canvas);
};
