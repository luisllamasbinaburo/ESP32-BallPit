// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: AGPL-3.0-or-later
#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif
#include "Arduino.h"
#include "M5Unified.h"
#include "../../LiquidsBalls/LiquidsBalls.ino"
#include "GifWriter.h"
#include "PngWriter.h"
#include "Palette.h"
#include <chrono>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace {
constexpr int ImageW = 163, ImageH = 310;
constexpr int ScreenX = 14, ScreenY = 19;
uint32_t rgb(uint16_t c) {
    return ((c >> 11) * 255 / 31 << 16) | (((c >> 5) & 63) * 255 / 63 << 8) | ((c & 31) * 255 / 31);
}
bool rounded(int x, int y, int left, int top, int w, int h, int r) {
    if (x < left || y < top || x >= left + w || y >= top + h) return false;
    const int dx = x - std::max(left + r, std::min(left + w - r - 1, x));
    const int dy = y - std::max(top + r, std::min(top + h - r - 1, y));
    return dx * dx + dy * dy <= r * r;
}
std::vector<uint32_t> compose() {
    std::vector<uint32_t> image(ImageW * ImageH, 0x0d1117);
    for (int y = 0; y < ImageH; ++y) for (int x = 0; x < ImageW; ++x) {
        uint32_t c = 0x0d1117;
        if (rounded(x, y, 0, 0, ImageW, ImageH, 18)) c = 0xb94409;
        if (rounded(x, y, 2, 2, ImageW - 4, ImageH - 4, 16)) c = 0xff6a13;
        if (rounded(x, y, 9, 14, 145, 250, 6)) c = 0x080c12;
        if (rounded(x, y, 57, 280, 49, 16, 5)) c = 0x252a30;
        image[y * ImageW + x] = c;
    }
    for (int y = 0; y < 240; ++y) for (int x = 0; x < 135; ++x)
        image[(y + ScreenY) * ImageW + x + ScreenX] = rgb(M5.Display.readPixel(x, y));
    return image;
}

// Repeated tilt cycle, then an inversion and a short shake. No animation paths
// are assigned to particles: all motion comes from the actual firmware loop.
void scriptedInput(float t) {
    float angle = 0.95f * std::sin(t * 1.65f);
    if (t > 2.8f && t < 4.8f) angle = 1.7f + 1.15f * std::sin((t - 2.8f) * 2.4f);
    if (t >= 4.8f) angle = 1.3f * std::sin(t * 2.8f);
    M5.Imu.ax = -std::sin(angle);
    M5.Imu.ay = std::cos(angle);
    M5.Imu.az = 0;
}
int record(const std::string& output) {
    std::filesystem::create_directories(output);
    setup();
    // Let the initial bed settle before recording.
    for (int i = 0; i < 80; ++i) { M5.Imu.ay = 1; SimAdvance(17); loop(); }
    std::vector<std::vector<uint32_t>> frames;
    double physicsMs = 0, maxMs = 0;
    uint64_t checks = 0;
    constexpr int ticks = 360;
    for (int tick = 0; tick < ticks; ++tick) {
        scriptedInput(tick / 60.0f);
        SimAdvance(17);
        auto before = std::chrono::steady_clock::now();
        loop();
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - before).count();
        physicsMs += ms; maxMs = std::max(maxMs, ms); checks += liquid.candidateChecks();
        if (tick % 5 == 0 || tick % 5 == 2) frames.push_back(compose());
        if (tick == 75) WritePng(output + "/wave.png", compose(), ImageW, ImageH);
        if (tick == 225) WritePng(output + "/splash.png", compose(), ImageW, ImageH);
    }
    std::vector<uint32_t> colors;
    const auto indices = MakePalette(frames, colors);
    GifWriter gif;
    if (!gif.Open((output + "/demo.gif").c_str(), ImageW, ImageH, 2, colors)) return 1;
    std::vector<uint8_t> pixels(ImageW * ImageH);
    for (size_t i = 0; i < frames.size(); ++i) {
        for (size_t p = 0; p < pixels.size(); ++p) pixels[p] = indices.at(frames[i][p]);
        // 24 fps: six frames take 25 centiseconds.
        gif.AddFrame(pixels, i % 6 == 5 ? 5 : 4);
    }
    gif.Close();
    std::printf("Recorded %zu frames, %zu colors, %d particles.\n", frames.size(), colors.size(), liquid.count());
    std::printf("PC sketch loop: mean %.3f ms, max %.3f ms; %.0f candidate checks/frame (not ESP32 timings).\n",
                physicsMs / ticks, maxMs, double(checks) / ticks);
    return 0;
}

#ifdef _WIN32
bool running = true, dragging = false;
int mouseX = 0, mouseY = 0;
LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_CLOSE: DestroyWindow(window); return 0;
    case WM_DESTROY: running = false; PostQuitMessage(0); return 0;
    case WM_LBUTTONDOWN: dragging = true; SetCapture(window); return 0;
    case WM_LBUTTONUP: dragging = false; ReleaseCapture(); return 0;
    case WM_MOUSEMOVE:
        mouseX = int(short(LOWORD(lParam))); mouseY = int(short(HIWORD(lParam))); return 0;
    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE) DestroyWindow(window);
        if (wParam == 'A' || wParam == VK_SPACE) currentPalette = (currentPalette + 1) % 3;
        if (wParam == 'R' || wParam == 'B') liquid.reset();
        return 0;
    }
    return DefWindowProc(window, message, wParam, lParam);
}
int interactive(bool smokeTest = false) {
    HINSTANCE instance = GetModuleHandle(nullptr);
    WNDCLASSW cls{};
    cls.lpfnWndProc = windowProc; cls.hInstance = instance;
    cls.lpszClassName = L"LiquidBallsSimulator"; cls.hCursor = LoadCursor(nullptr, IDC_ARROW);
    if (!RegisterClassW(&cls)) return 1;
    RECT rect{0, 0, ImageW * 3, ImageH * 3};
    AdjustWindowRect(&rect, WS_OVERLAPPEDWINDOW, FALSE);
    HWND window = CreateWindowW(cls.lpszClassName, L"Liquid Balls | drag / arrows: tilt | Space: color | R: reset",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, rect.right - rect.left, rect.bottom - rect.top,
        nullptr, nullptr, instance, nullptr);
    if (!window) return 1;
    ShowWindow(window, smokeTest ? SW_HIDE : SW_SHOW);
    setup();
    auto last = std::chrono::steady_clock::now();
    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = ImageW; bmi.bmiHeader.biHeight = -ImageH;
    bmi.bmiHeader.biPlanes = 1; bmi.bmiHeader.biBitCount = 32; bmi.bmiHeader.biCompression = BI_RGB;
    int rendered = 0;
    while (running) {
        MSG msg;
        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessage(&msg); }
        if (!running) break;
        auto now = std::chrono::steady_clock::now();
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now - last).count();
        if (ms < 17) { Sleep(1); continue; }
        last = now;
        RECT client; GetClientRect(window, &client);
        float gx = 0, gy = 0.9f;
        if (dragging) {
            gx = std::max(-1.5f, std::min(1.5f, (mouseX - client.right * 0.5f) / (client.right * 0.35f)));
            gy = std::max(-1.5f, std::min(1.5f, (mouseY - client.bottom * 0.5f) / (client.bottom * 0.35f)));
        }
        if (GetAsyncKeyState(VK_LEFT) & 0x8000) gx -= 1.2f;
        if (GetAsyncKeyState(VK_RIGHT) & 0x8000) gx += 1.2f;
        if (GetAsyncKeyState(VK_UP) & 0x8000) gy = -1.2f;
        if (GetAsyncKeyState(VK_DOWN) & 0x8000) gy = 1.2f;
        M5.Imu.ax = -gx; M5.Imu.ay = gy;
        SimAdvance(uint32_t(ms)); loop();
        const auto image = compose();
        HDC dc = GetDC(window);
        StretchDIBits(dc, 0, 0, client.right, client.bottom, 0, 0, ImageW, ImageH,
                     image.data(), &bmi, DIB_RGB_COLORS, SRCCOPY);
        ReleaseDC(window, dc);
        if (smokeTest && ++rendered == 8) DestroyWindow(window);
    }
    if (smokeTest) std::puts("PASS: native window created, rendered eight frames and closed.");
    return 0;
}
#endif
}

int main(int argc, char** argv) {
    if (argc > 1 && (std::string(argv[1]) == "--interactive" || std::string(argv[1]) == "--check-window")) {
#ifdef _WIN32
        return interactive(std::string(argv[1]) == "--check-window");
#else
        std::fprintf(stderr, "Interactive mode requires Windows. Recording works on all platforms.\n"); return 1;
#endif
    }
    return record(argc > 1 ? argv[1] : "docs/images");
}
