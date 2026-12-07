// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: AGPL-3.0-or-later
#include "LiquidView.h"
#include <algorithm>
#include <cmath>

namespace {
uint16_t color(int r, int g, int b) { return uint16_t(((r & 248) << 8) | ((g & 252) << 3) | (b >> 3)); }
uint16_t blend(uint16_t source, uint16_t target, unsigned alpha) {
    const unsigned inverse = 255 - alpha;
    return uint16_t(((((source >> 11) * alpha + (target >> 11) * inverse + 127) / 255) << 11)
        | (((((source >> 5) & 63) * alpha + ((target >> 5) & 63) * inverse + 127) / 255) << 5)
        | (((source & 31) * alpha + (target & 31) * inverse + 127) / 255));
}
unsigned hash(unsigned x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; return x; }
}

void LiquidView::initialize() {
    const float base[3][3] = {{12, 92, 238}, {5, 184, 158}, {240, 91, 24}};
    const float ice[3] = {220, 238, 255};
    for (int layer = 0; layer < Layers; ++layer) {
        const float depth = layer / float(Layers - 1);
        const float radius = 1.65f + depth * 1.40f;
        for (int phase = 0; phase < Phases; ++phase) {
            const float fx = (phase & 1) ? 0.75f : 0.25f;
            const float fy = (phase & 2) ? 0.75f : 0.25f;
            for (int y = 0; y < Side; ++y) for (int x = 0; x < Side; ++x) {
                const int pixel = y * Side + x;
                int inside = 0;
                float diffuse = 0, specular = 0;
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
                    ++inside;
                }
                coverage_[layer][phase][pixel] = uint8_t(inside * 255 / 16);
                const float shadowX = (x - 3 - fx - 0.9f) / (radius + 0.5f);
                const float shadowY = (y - 3 - fy - 1.2f) / (radius + 0.5f);
                const float shadowFalloff = std::max(0.0f, 1 - shadowX * shadowX - shadowY * shadowY);
                shadows_[layer][phase][pixel] = uint8_t(shadowFalloff * (95 + 60 * depth));
                if (!inside) continue;
                diffuse /= inside; specular /= inside;
                for (int palette = 0; palette < 3; ++palette) for (int frost = 0; frost < 2; ++frost) {
                    const float mix = std::min(0.95f, depth * depth * 0.83f + frost * 0.14f);
                    const float lighting = (0.18f + 0.80f * diffuse) * (0.62f + 0.38f * depth);
                    int c[3];
                    for (int k = 0; k < 3; ++k) {
                        const float material = base[palette][k] * (1 - mix) + ice[k] * mix;
                        c[k] = std::min(255, int(material * lighting + 255 * specular * (0.5f + 0.5f * depth)));
                    }
                    sprites_[palette][layer][frost][phase][pixel] = color(c[0], c[1], c[2]);
                }
            }
        }
    }
    initialized_ = true;
}

void LiquidView::draw(M5Canvas& canvas, const Liquid& liquid, int palette, float tiltX, float tiltY) {
    if (!initialized_) initialize();
    palette = ((palette % 3) + 3) % 3;
    canvas.fillScreen(color(2, 5, 12));
    int16_t heads[Layers], next[Settings::MaxParticles];
    std::fill(heads, heads + Layers, int16_t(-1));
    for (int i = 0; i < liquid.count(); ++i) {
        const int layer = int(hash(unsigned(i) + 17) % Layers);
        next[i] = heads[layer]; heads[layer] = int16_t(i);
    }
    // Painter's order supplies stable occlusion. Depth is visual: the liquid
    // solver stays 2D, and the same bead never jumps between depth layers.
    for (int layer = 0; layer < Layers; ++layer) {
        const float parallax = (layer / float(Layers - 1) - 0.5f) * 2.2f;
        for (int pass = 0; pass < 2; ++pass) for (int i = heads[layer]; i >= 0; i = next[i]) {
            const auto& p = liquid.particle(i);
            const float px = p.x + tiltX * parallax, py = p.y + tiltY * parallax;
            const int cx = int(px), cy = int(py);
            const int phase = (px - cx >= 0.5f ? 1 : 0) | (py - cy >= 0.5f ? 2 : 0);
            const int frost = int((hash(unsigned(i) + 391) >> 12) & 1);
            const auto* sprite = sprites_[palette][layer][frost][phase];
            const auto* mask = pass == 0 ? shadows_[layer][phase] : coverage_[layer][phase];
            for (int y = 0; y < Side; ++y) for (int x = 0; x < Side; ++x) {
                const int pixel = y * Side + x;
                const unsigned alpha = mask[pixel];
                if (!alpha) continue;
                const int dx = cx + x - 3, dy = cy + y - 3;
                if (pass == 0) canvas.drawPixel(dx, dy, blend(0, canvas.readPixel(dx, dy), alpha));
                else if (alpha == 255) canvas.drawPixel(dx, dy, sprite[pixel]);
                else canvas.drawPixel(dx, dy, blend(sprite[pixel], canvas.readPixel(dx, dy), alpha));
            }
        }
    }
    canvas.drawRect(0, 0, liquid.width(), liquid.height(), color(13, 27, 44));
}
