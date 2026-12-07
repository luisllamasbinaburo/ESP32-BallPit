# Liquid Balls PC simulator

Runs the actual `LiquidsBalls.ino`, `Liquid.cpp` and `LiquidView.cpp`. A small fake Arduino/M5Unified layer provides the framebuffer, accelerometer, buttons and deterministic time. No ESP32 or display is needed.

## Interactive mode (Windows)

From the repository root, with CMake and Visual Studio 2022 C++ tools installed:

```powershell
.\Simulate.ps1
```

Drag the mouse while holding the left button to point gravity toward the cursor. Arrow keys also tilt the screen. Space or A changes color; R or B resets the liquid; Escape closes the window. Resizing the window scales the view; physics stays at 135 × 240.

## Build and record

```powershell
cmake -S tools/simulator -B tools/simulator/build
cmake --build tools/simulator/build --config Release
ctest --test-dir tools/simulator/build -C Release --output-on-failure
.\tools\simulator\build\Release\liquid_sim.exe docs/images
```

The recording mode also builds on Linux/macOS with a C++17 compiler. Run `tools/simulator/build/liquid_sim docs/images` there. Interactive mode uses Win32.

`Simulate.ps1 -Render` or `bash tools/simulator/make_images.sh` builds and records, then compresses the images if ImageMagick is available.

| File | Content |
| --- | --- |
| `docs/images/demo.gif` | Six seconds of tilting, inversion and splashing, at 24 recorded frames/s |
| `docs/images/wave.png` | A sloping free surface |
| `docs/images/splash.png` | A breaking sheet during inversion |

The recorder advances firmware time by 17 ms per tick and stores two out of every five frames. GIF playback is about 2% faster than simulated time. PNG captures retain the full RGB565 output. The GIF uses a weighted median-cut palette for the shaded spheres, preserving the main enclosure/background colors. The device frame is an illustration, not a photograph.

## Verification

The physics test exercises a minute of shaking, all four boundaries, finite positions and bounded speed, gravity reversal, fixed-step timing, a five-second stall, invalid input, maximum grid size and the local neighbor search. The native window test creates a hidden window, paints eight frames and closes it.

The printed benchmark measures the desktop firmware loop, including drawing. It does not estimate ESP32 frame rate, I2C latency or SPI transfer time.

The fake hardware layer, GIF writer and PNG writer were adapted from Luis Llamas's ESP32-BrickBreaker simulator. The font includes its original Adafruit BSD license notice.
