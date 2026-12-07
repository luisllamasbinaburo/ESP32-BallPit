// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: AGPL-3.0-or-later
#include "LiquidView.h"
#include <algorithm>
#include <cmath>

namespace {
struct Rgb { float r, g, b; };
struct PaletteColors { const char* name; Rgb base, foam, body; };

// Base: saturated bead color. Foam: color of spray and surface beads.
// Body: the tinted glow that fills the gaps between beads.
constexpr PaletteColors Colors[LiquidView::Palettes] = {
    {"OCEAN",   {12, 92, 238},  {220, 238, 255}, {18, 70, 190}},
    {"LAGOON",  {5, 184, 158},  {214, 255, 244}, {6, 112, 118}},
    {"AMBER",   {240, 91, 24},  {255, 236, 186}, {160, 52, 12}},
    {"MERCURY", {118, 128, 142}, {248, 250, 255}, {66, 74, 90}},
};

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
inline unsigned hash(unsigned x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; return x; }
// Bead i always lives in the same visual depth layer.
inline int depthOf(int i) { return int(hash(unsigned(i) + 17) % 6); }

// Fills one row of the background: a faint vertical gradient tinted by the
// palette, lighter at the top, so the liquid seems to sit in a lit glass.
void backgroundRow(uint16_t* row, int width, int palette, int y, int height) {
    const Rgb& body = Colors[palette].body;
    const float t = 1.0f - float(y) / float(height);
    const float k = 0.03f + 0.10f * t * t;
    std::fill(row, row + width, swap(color(2 + body.r * k, 3 + body.g * k, 8 + body.b * k)));
}
}

const char* LiquidView::paletteName(int palette) {
    return Colors[((palette % Palettes) + Palettes) % Palettes].name;
}

void LiquidView::nextPalette() {
    previous_ = palette_;
    palette_ = (palette_ + 1) % Palettes;
    sweep_ = 0;
    showLabel(Colors[palette_].name);
}

void LiquidView::showLabel(const char* text, float seconds) {
    label_ = text; labelTime_ = 0; labelLength_ = std::max(0.3f, seconds);
}

void LiquidView::initialize() {
    for (int depth = 0; depth < Depths; ++depth) {
        const float z = depth / float(Depths - 1);       // 0 = back, 1 = front
        const float radius = 1.65f + z * 1.40f;
        for (int phase = 0; phase < Phases; ++phase) {
            const float fx = (phase & 1) ? 0.75f : 0.25f;
            const float fy = (phase & 2) ? 0.75f : 0.25f;
            for (int y = 0; y < Side; ++y) for (int x = 0; x < Side; ++x) {
                const int pixel = y * Side + x;
                int inside = 0;
                float diffuse = 0, specular = 0, rim = 0;
                // Supersampling is only used to build the tiny sprite atlas.
                for (int sy = 0; sy < 4; ++sy) for (int sx = 0; sx < 4; ++sx) {
                    const float nx = (x - 3 + (sx + 0.5f) * 0.25f - 0.5f - fx) / radius;
                    const float ny = (y - 3 + (sy + 0.5f) * 0.25f - 0.5f - fy) / radius;
                    const float d2 = nx * nx + ny * ny;
                    if (d2 >= 1) continue;
                    const float nz = std::sqrt(1 - d2);
                    diffuse += std::max(0.0f, -0.42f * nx - 0.48f * ny + 0.77f * nz);
                    const float highlight = std::max(0.0f, -0.25f * nx - 0.29f * ny + 0.923f * nz);
                    specular += std::pow(highlight, 28.0f);
                    // Light bounced up from the liquid below catches the lower rim.
                    rim += std::pow(1 - nz, 3.0f) * std::max(0.0f, ny);
                    ++inside;
                }
                coverage_[depth][phase][pixel] = uint8_t(inside * 2);
                const float shadowX = (x - 3 - fx - 0.9f) / (radius + 0.5f);
                const float shadowY = (y - 3 - fy - 1.2f) / (radius + 0.5f);
                const float falloff = std::max(0.0f, 1 - shadowX * shadowX - shadowY * shadowY);
                shadows_[depth][phase][pixel] = uint8_t(falloff * (12 + 7 * z) + 0.5f);
                if (!inside) continue;
                diffuse /= inside; specular /= inside; rim /= inside;
                for (int p = 0; p < Palettes; ++p) for (int tint = 0; tint < Tints; ++tint) {
                    const auto& c = Colors[p];
                    // Back beads are darker and more saturated; foam beads whiter.
                    const float mix = std::min(0.9f, z * z * 0.2f + tint * 0.36f);
                    const float lighting = (0.16f + 0.80f * diffuse) * (0.58f + 0.42f * z);
                    const float shine = 255 * specular * (0.55f + 0.45f * z);
                    const float bounce = rim * 0.9f;
                    const float r = c.base.r * (1 - mix) + c.foam.r * mix;
                    const float g = c.base.g * (1 - mix) + c.foam.g * mix;
                    const float b = c.base.b * (1 - mix) + c.foam.b * mix;
                    sprites_[p][depth][tint][phase][pixel] = color(
                        r * lighting + shine + c.base.r * bounce,
                        g * lighting + shine + c.base.g * bounce,
                        b * lighting + shine + c.base.b * bounce);
                }
            }
        }
    }
    // Wide, faint disc stamped under every bead. Where beads crowd together the
    // stamps add up and fill the gaps, so the beads read as one body of liquid.
    for (int y = 0; y < BodySide; ++y) for (int x = 0; x < BodySide; ++x) {
        const float dx = x - BodySide / 2 + 0.5f, dy = y - BodySide / 2 + 0.5f;
        const float w = std::max(0.0f, 1 - (dx * dx + dy * dy) / 36.0f);
        body_[y * BodySide + x] = uint8_t(w * w * 7 + 0.5f);
    }
    initialized_ = true;
}

void LiquidView::updateFoam(const Liquid& liquid, float elapsed) {
    // Surface beads have fewer neighbors (low density) and turn white, more so
    // when they fly fast (spray). Smoothing stops beads flickering between tints.
    const float follow = 1 - std::exp(-elapsed * 14);
    for (int i = 0; i < liquid.count(); ++i) {
        const auto& p = liquid.particle(i);
        const float surface = (Settings::RestDensity * 0.95f - p.density) / (Settings::RestDensity * 0.55f);
        const float speed = (std::sqrt(p.vx * p.vx + p.vy * p.vy) - 110) / 220;
        const float jitter = ((hash(unsigned(i) + 391) & 255) / 255.0f - 0.5f) * 0.3f;
        const float spray = speed * std::min(1.0f, std::max(0.0f, surface * 2));
        const float target = std::min(1.0f, std::max(0.0f, std::max(surface, spray) + jitter));
        foam_[i] = uint8_t(foam_[i] + (target * 255 - foam_[i]) * follow + 0.5f);
    }
}

void LiquidView::draw(M5Canvas& canvas, const Liquid& liquid, float elapsed, float tiltX, float tiltY) {
    if (!initialized_) initialize();
    if (!std::isfinite(elapsed) || elapsed < 0) elapsed = 0;
    auto* pixels = static_cast<uint16_t*>(canvas.getBuffer());
    const int width = canvas.width(), height = canvas.height();
    if (!pixels || width <= 0 || height <= 0) return;

    sweep_ = std::min(1.0f, sweep_ + elapsed / 0.7f);
    labelTime_ += elapsed;
    updateFoam(liquid, elapsed);
    // The new palette washes down the screen; above this line it is in use.
    const float front = sweep_ >= 1 ? 1e9f : sweep_ * (height + 24) - 12;
    auto paletteAt = [&](float y) { return y < front ? palette_ : previous_; };

    if (layers & Background) {
        for (int y = 0; y < height; ++y) backgroundRow(pixels + y * width, width, paletteAt(float(y)), y, height);
    } else {
        std::fill(pixels, pixels + width * height, uint16_t(0));
    }

    if (layers & Body) {
        for (int i = 0; i < liquid.count(); ++i) {
            const auto& p = liquid.particle(i);
            const Rgb& body = Colors[paletteAt(p.y)].body;
            const uint16_t tone = color(body.r, body.g, body.b);
            const int left = int(p.x) - BodySide / 2, top = int(p.y) - BodySide / 2;
            const int x0 = std::max(0, -left), x1 = std::min(BodySide, width - left);
            const int y0 = std::max(0, -top), y1 = std::min(BodySide, height - top);
            for (int y = y0; y < y1; ++y) {
                uint16_t* row = pixels + (top + y) * width + left;
                const uint8_t* weights = body_ + y * BodySide;
                for (int x = x0; x < x1; ++x)
                    if (weights[x]) row[x] = swap(blend(tone, swap(row[x]), weights[x]));
            }
        }
    }

    // Bucket the beads by depth: painter's order gives stable occlusion. Depth
    // is purely visual; the solver stays 2D.
    int16_t heads[Depths], next[Settings::MaxParticles];
    std::fill(heads, heads + Depths, int16_t(-1));
    for (int i = 0; i < liquid.count(); ++i) {
        const int depth = depthOf(i);
        next[i] = heads[depth]; heads[depth] = int16_t(i);
    }
    for (int depth = 0; depth < Depths; ++depth) {
        const float parallax = (depth / float(Depths - 1) - 0.5f) * 2.2f;
        for (int pass = 0; pass < 2; ++pass) {
            if (pass == 0 && !(layers & Shadows)) continue;
            if (pass == 1 && !(layers & Beads)) continue;
            for (int i = heads[depth]; i >= 0; i = next[i]) {
                const auto& p = liquid.particle(i);
                const float px = p.x + tiltX * parallax, py = p.y + tiltY * parallax;
                const int cx = int(std::floor(px)), cy = int(std::floor(py));
                const int phase = (px - cx >= 0.5f ? 1 : 0) | (py - cy >= 0.5f ? 2 : 0);
                const int left = cx - 3, top = cy - 3;
                const int x0 = std::max(0, -left), x1 = std::min(Side, width - left);
                const int y0 = std::max(0, -top), y1 = std::min(Side, height - top);
                if (pass == 0) {
                    const uint8_t* mask = shadows_[depth][phase];
                    for (int y = y0; y < y1; ++y) {
                        uint16_t* row = pixels + (top + y) * width + left;
                        for (int x = x0; x < x1; ++x) {
                            const uint8_t a = mask[y * Side + x];
                            if (a) row[x] = swap(blend(0, swap(row[x]), a));
                        }
                    }
                    continue;
                }
                // Beads just behind the color front light up as it passes.
                int tint = foam_[i] > 170 ? 2 : foam_[i] > 85 ? 1 : 0;
                if (py < front && py > front - 10) tint = 2;
                const uint16_t* sprite = sprites_[paletteAt(py)][depth][tint][phase];
                const uint8_t* mask = coverage_[depth][phase];
                for (int y = y0; y < y1; ++y) {
                    uint16_t* row = pixels + (top + y) * width + left;
                    for (int x = x0; x < x1; ++x) {
                        const int k = y * Side + x;
                        const uint8_t a = mask[k];
                        if (a >= 32) row[x] = swap(sprite[k]);
                        else if (a) row[x] = swap(blend(sprite[k], swap(row[x]), a));
                    }
                }
            }
        }
    }
    if (layers & Labels) drawLabel(canvas);
}

void LiquidView::drawLabel(M5Canvas& canvas) {
    if (!label_ || labelTime_ >= labelLength_) return;
    // Fade in quickly, hold, fade out. The caption sits at the top, where the
    // liquid usually is not, with a dark drop shadow for contrast.
    const float fade = std::min({1.0f, labelTime_ * 6, (labelLength_ - labelTime_) * 3});
    const int x = canvas.width() / 2, y = 14;
    canvas.setTextSize(1);
    canvas.setTextDatum(textdatum_t::middle_center);
    canvas.setTextColor(blend(0, swap(static_cast<uint16_t*>(canvas.getBuffer())[y * canvas.width() + 2]),
                              uint32_t(fade * 32)));
    canvas.drawString(label_, x + 1, y + 1);
    canvas.setTextColor(blend(0xFFFF, swap(static_cast<uint16_t*>(canvas.getBuffer())[y * canvas.width() + 2]),
                              uint32_t(fade * 32)));
    canvas.drawString(label_, x, y);
}
