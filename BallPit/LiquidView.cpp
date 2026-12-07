// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: AGPL-3.0-or-later
#include "LiquidView.h"
#include <algorithm>
#include <cmath>

namespace {
struct Rgb { float r, g, b; };
struct PaletteColors { const char* name; Rgb ramp[4]; };

// Speed ramp for each palette: still liquid, flowing, fast, spray. The last
// stop is only reached by drops thrown off a hard shake.
constexpr PaletteColors Colors[LiquidView::BallPit] = {
    {"OCEAN",   {{10, 45, 165},  {40, 125, 235},  {150, 205, 250}, {255, 255, 255}}},
    {"LAGOON",  {{4, 78, 86},    {12, 170, 150},  {140, 236, 214}, {250, 255, 252}}},
    {"AMBER",   {{130, 34, 6},   {236, 104, 22},  {255, 192, 92},  {255, 250, 228}}},
    {"MERCURY", {{54, 60, 72},   {128, 136, 150}, {198, 205, 216}, {255, 255, 255}}},
};
// Ball pit: plastic balls in the usual colors, one per bead.
constexpr Rgb Balls[LiquidView::BallColors] = {
    {232, 30, 42}, {255, 204, 18}, {28, 96, 232}, {36, 182, 64}, {255, 122, 18}, {156, 62, 208},
};
const char* const Names[LiquidView::Palettes] = {"OCEAN", "LAGOON", "AMBER", "MERCURY", "BALL PIT"};

// A fixed, well mixed color for each bead. Beads start in a lattice, so the
// index is hashed rather than used directly.
inline int ballColor(int index) {
    return int(((uint32_t(index) * 2654435761u) >> 16) % LiquidView::BallColors);
}

uint16_t color(float r, float g, float b) {
    const int ri = std::min(255, std::max(0, int(r))), gi = std::min(255, std::max(0, int(g)));
    const int bi = std::min(255, std::max(0, int(b)));
    return uint16_t(((ri & 248) << 8) | ((gi & 252) << 3) | (bi >> 3));
}
// M5GFX keeps 16-bit sprites in display byte order (big-endian RGB565).
inline uint16_t swap(uint16_t c) { return uint16_t((c >> 8) | (c << 8)); }
// RGB565 blend with alpha 0..32. Spreading the channels over 32 bits lets one
// multiply blend all three of them.
inline uint16_t blend(uint16_t source, uint16_t target, uint32_t alpha) {
    const uint32_t s = (source | (uint32_t(source) << 16)) & 0x07E0F81Fu;
    const uint32_t t = (target | (uint32_t(target) << 16)) & 0x07E0F81Fu;
    const uint32_t r = ((((s - t) * alpha) >> 5) + t) & 0x07E0F81Fu;
    return uint16_t(r | (r >> 16));
}
Rgb ramp(const PaletteColors& p, float t) {
    // Stops at 0, 0.45, 0.78 and 1: most of the range is spent on blues.
    static constexpr float At[4] = {0, 0.45f, 0.78f, 1};
    t = std::min(1.0f, std::max(0.0f, t));
    int s = 0;
    while (s < 2 && t > At[s + 1]) ++s;
    const float f = (t - At[s]) / (At[s + 1] - At[s]);
    const Rgb& a = p.ramp[s]; const Rgb& b = p.ramp[s + 1];
    return {a.r + (b.r - a.r) * f, a.g + (b.g - a.g) * f, a.b + (b.b - a.b) * f};
}
// Perspective scale of a point z pixels behind the glass.
inline float scaleAt(float z) { return Settings::Focal / (Settings::Focal + z); }
}

const char* LiquidView::paletteName(int palette) {
    return Names[((palette % Palettes) + Palettes) % Palettes];
}

void LiquidView::nextPalette() {
    previous_ = palette_;
    palette_ = (palette_ + 1) % Palettes;
    sweep_ = 0;
    showLabel(Names[palette_]);
}

void LiquidView::showLabel(const char* text, float seconds) {
    label_ = text; labelTime_ = 0; labelLength_ = std::max(0.3f, seconds);
}

void LiquidView::initialize() {
    // Colors: palette x depth x speed x shade. Shades 0..5 are diffuse light,
    // 6 and 7 the specular highlight, lifted towards white.
    auto shadeRamp = [](Rgb c, float dim, uint16_t* out) {
        for (int k = 0; k < Shades; ++k) {
            Rgb lit;
            if (k <= 5) {
                const float light = 0.34f + 0.66f * k / 5;
                lit = {c.r * light, c.g * light, c.b * light};
            } else {
                const float lift = k == 6 ? 0.4f : 0.75f;
                lit = {c.r + (255 - c.r) * lift, c.g + (255 - c.g) * lift, c.b + (255 - c.b) * lift};
            }
            out[k] = swap(color(lit.r * dim, lit.g * dim, lit.b * dim));
        }
    };
    for (int d = 0; d < Depths; ++d) {
        const float dim = 1 - (1 - Settings::BackBrightness) * d / float(Depths - 1);
        for (int p = 0; p < BallPit; ++p) for (int s = 0; s < Speeds; ++s)
            // A gamma below 1 shows color changes in gentle motion too.
            shadeRamp(ramp(Colors[p], std::pow(s / float(Speeds - 1), 0.6f)), dim, colors_[p][d][s]);
        // Ball colors do not change with speed: each ball stays itself.
        for (int b = 0; b < BallColors; ++b) shadeRamp(Balls[b], dim, balls_[b][d]);
    }
    // Bead masks: one size per depth level, four half-pixel offsets each.
    for (int d = 0; d < Depths; ++d) {
        const float z = (d + 0.5f) / Depths * Settings::BoxDepth;
        const float radius = Settings::BeadRadius * scaleAt(z);
        for (int phase = 0; phase < Phases; ++phase) {
            const float cx = Side / 2 + ((phase & 1) ? 0.75f : 0.25f);
            const float cy = Side / 2 + ((phase & 2) ? 0.75f : 0.25f);
            for (int y = 0; y < Side; ++y) for (int x = 0; x < Side; ++x) {
                int inside = 0;
                // Coverage is supersampled 4x4 for smooth edges.
                for (int sy = 0; sy < 4; ++sy) for (int sx = 0; sx < 4; ++sx) {
                    const float dx = x + (sx + 0.5f) / 4 - cx, dy = y + (sy + 0.5f) / 4 - cy;
                    inside += dx * dx + dy * dy < radius * radius;
                }
                const int k = y * Side + x;
                coverage_[d][phase][k] = uint8_t(inside * 2);
                // Light from the top left, as if from a window above the box.
                const float nx = std::max(-1.0f, std::min(1.0f, (x + 0.5f - cx) / radius));
                const float ny = std::max(-1.0f, std::min(1.0f, (y + 0.5f - cy) / radius));
                const float nz = std::sqrt(std::max(0.0f, 1 - nx * nx - ny * ny));
                const float diffuse = std::max(0.0f, -0.45f * nx - 0.5f * ny + 0.74f * nz);
                const float specular = std::pow(std::max(0.0f, -0.28f * nx - 0.33f * ny + 0.9f * nz), 24.0f);
                int shade = std::min(5, int((0.1f + 0.9f * diffuse) * 6));
                if (specular > 0.3f) shade = 6;
                if (specular > 0.7f) shade = 7;
                shade_[d][phase][k] = uint8_t(shade);
            }
        }
    }
    initialized_ = true;
}

void LiquidView::draw(M5Canvas& canvas, const Liquid& liquid, float elapsed) {
    if (!initialized_) initialize();
    if (!std::isfinite(elapsed) || elapsed < 0) elapsed = 0;
    auto* pixels = static_cast<uint16_t*>(canvas.getBuffer());
    const int width = canvas.width(), height = canvas.height();
    if (!pixels || width <= 0 || height <= 0) return;

    sweep_ = std::min(1.0f, sweep_ + elapsed / 0.7f);
    labelTime_ += elapsed;
    // The new palette washes down the screen; above this line it is in use.
    const float front = sweep_ >= 1 ? 1e9f : sweep_ * (height + 24) - 12;

    // Nothing is drawn but the liquid: the box shows in how the beads pile up.
    std::fill(pixels, pixels + width * height, uint16_t(0));

    // Bucket the beads by depth and draw the far ones first, so near beads
    // cover them.
    int16_t heads[Buckets];
    std::fill(heads, heads + Buckets, int16_t(-1));
    const float depth = liquid.depth();
    const float follow = 1 - std::exp(-elapsed * 12);
    for (int i = 0; i < liquid.count(); ++i) {
        const auto& p = liquid.particle(i);
        const int bucket = std::max(0, std::min(Buckets - 1, int(p.z / depth * Buckets)));
        next_[i] = heads[bucket]; heads[bucket] = int16_t(i);
        // Speed is smoothed so the colors flow rather than flicker.
        const float speed = std::sqrt(p.vx * p.vx + p.vy * p.vy + p.vz * p.vz);
        const float target = std::min(1.0f, speed / Settings::SpraySpeed) * (Speeds - 1) * 16;
        speed_[i] = uint8_t(std::min(255.0f, speed_[i] + (target - speed_[i]) * follow + 0.5f));
    }
    const float centerX = width * 0.5f, centerY = height * 0.5f;
    for (int bucket = Buckets - 1; bucket >= 0; --bucket) {
        for (int i = heads[bucket]; i >= 0; i = next_[i]) {
            const auto& p = liquid.particle(i);
            float px = p.x, py = p.y;
            int d = std::max(0, std::min(Depths - 1, int(p.z / depth * Depths)));
            if (effects & Perspective) {
                const float s = scaleAt(p.z);
                px = centerX + (p.x - centerX) * s;
                py = centerY + (p.y - centerY) * s;
            }
            const int maskDepth = (effects & Perspective) ? d : 0;
            const int colorDepth = (effects & DepthShading) ? d : 0;
            const int speed = (effects & SpeedColor) ? speed_[i] >> 4 : 3;
            const int palette = py < front ? palette_ : previous_;
            const uint16_t* shades = palette == BallPit ? balls_[ballColor(i)][colorDepth]
                                                        : colors_[palette][colorDepth][speed];
            const int cx = int(std::floor(px)), cy = int(std::floor(py));
            const int phase = (px - cx >= 0.5f ? 1 : 0) | (py - cy >= 0.5f ? 2 : 0);
            const uint8_t* shade = shade_[maskDepth][phase];
            const uint8_t* mask = coverage_[maskDepth][phase];
            const int left = cx - Side / 2, top = cy - Side / 2;
            const int x0 = std::max(0, -left), x1 = std::min(Side, width - left);
            const int y0 = std::max(0, -top), y1 = std::min(Side, height - top);
            for (int y = y0; y < y1; ++y) {
                uint16_t* row = pixels + (top + y) * width + left;
                for (int x = x0; x < x1; ++x) {
                    const int k = y * Side + x;
                    const uint8_t a = mask[k];
                    if (!a) continue;
                    const uint16_t c = shades[(effects & Lighting) ? shade[k] : 5];
                    row[x] = a >= 32 ? c : swap(blend(swap(c), swap(row[x]), a));
                }
            }
        }
    }
    if (effects & Labels) drawLabel(canvas);
}

void LiquidView::drawLabel(M5Canvas& canvas) {
    if (!label_ || labelTime_ >= labelLength_) return;
    // Fade in quickly, hold, fade out. The caption sits at the top, where the
    // liquid usually is not, with a drop shadow for contrast.
    const float fade = std::min({1.0f, labelTime_ * 6, (labelLength_ - labelTime_) * 3});
    const int x = canvas.width() / 2, y = 14;
    canvas.setTextSize(1);
    canvas.setTextDatum(textdatum_t::middle_center);
    canvas.setTextColor(0);
    canvas.drawString(label_, x + 1, y + 1);
    canvas.setTextColor(blend(0xFFFF, 0, uint32_t(fade * 32)));
    canvas.drawString(label_, x, y);
}
