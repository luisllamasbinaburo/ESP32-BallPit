# ESP32 Liquid Balls

A pocketful of liquid beads: tilt an M5StickC Plus to pour, splash and bounce 480 shaded particles around its screen.

<p align="center">
  <img src="docs/images/demo.gif" width="254" alt="Shaded liquid beads drop, slosh and turn over inside a simulated StickC Plus, changing from blue to turquoise, amber and silver">
</p>

<p align="center">
  <img src="https://img.shields.io/badge/platform-ESP32-orange" alt="ESP32">
  <img src="https://img.shields.io/badge/device-M5StickC_Plus-FF6A13" alt="M5StickC Plus">
  <img src="https://img.shields.io/badge/framework-Arduino-00979D" alt="Arduino">
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-AGPL--3.0-blue" alt="AGPL-3.0"></a>
</p>

The particles share pressure and momentum, so they move as a small body of liquid. Tip the device slowly to form a sloping surface, turn it over to break the liquid into sheets and droplets, or shake it to send beads bouncing off the walls. The accelerometer supplies gravity; the physics produces the motion.

The animation above is generated on a PC from the **actual sketch, solver and renderer**. The orange enclosure is an illustration, not a hardware recording.

## Features

- 480 shaded spheres in four palettes: Ocean, Lagoon, Amber and Mercury.
- Palette changes wash down the screen as a color front, with the palette name as a caption.
- Surface beads and flying spray turn to foam; beads inside the liquid keep a deep color.
- Six depth layers, a soft glow that joins the beads into one body, contact shadows and specular highlights.
- Double-density relaxation: local pressure, surface cohesion and viscosity.
- Bouncy walls on all four sides; a reset drops the liquid from above.
- Fixed 120 Hz physics step, independent of the display refresh.
- Neighbor grid, fixed-size arrays, no heap allocation per frame.
- Renders straight into an RGB565 framebuffer, pushed once per frame.
- Windows interactive simulator, reproducible GIF recorder and physics checks.

<p align="center">
  <img src="docs/images/palettes.png" width="720" alt="The same liquid in the four palettes: Ocean blue, Lagoon turquoise, Amber orange and Mercury silver">
</p>

## How it works

The solver uses a compact **double-density relaxation** scheme. Each particle carries a position and velocity. Two density estimates produce a liquid-like response without solving a global pressure system.

1. **Predict.** Apply accelerometer gravity and integrate velocity at a fixed 1/120 s interval.
2. **Find neighbors.** Put particles into 9-pixel grid cells. Visit only the surrounding 3 × 3 cells, checking each pair once per pass.
3. **Relax density.** For a neighbor at distance `d`, use `q = 1 - d / h`. Density accumulates `q²`; near-density accumulates `q³`. Ordinary pressure pushes crowded particles apart and weak negative pressure holds the surface together. Near-pressure resists local clumping.
4. **Recover momentum.** Rebuild velocity from the corrected positions and reflect outward velocity at the screen edges.
5. **Share motion.** Exchange a small, symmetric viscosity impulse between neighbors, so nearby beads flow together while splashes survive.

Each frame runs as many fixed steps as needed, up to six. After a long stall, the extra time is dropped rather than fed into one unstable step.

This is a visual particle-liquid approximation, not an engineering fluid solver. Its pressure relaxation is compressible and tuned for lively motion on a small screen.

### How it is drawn

The physics is 2D; the renderer adds **2.5D depth**. It draws four layers, from back to front:

<p align="center">
  <img src="docs/images/layers.png" width="640" alt="Four screens: plain beads; beads with contact shadows; with the liquid body glow; with the background gradient">
</p>

| Layer | What it adds |
| --- | --- |
| Beads | Each bead has a fixed depth layer. Back beads are smaller, darker and more saturated; front beads are larger and brighter. Drawing back to front makes front beads hide the ones behind. |
| Shadows | A soft contact shadow under each bead separates overlapping beads. |
| Body | A wide, faint disc of the palette color under every bead. Where beads crowd, the discs add up and fill the gaps, so the beads read as one body of liquid. |
| Background | A faint gradient tinted by the palette, lighter at the top. |

The color of each bead comes from the solver. Beads with few neighbors (low density) are on the surface and turn to foam, more so when they fly fast. The foam value is smoothed per bead so colors do not flicker. A small tilt-dependent parallax moves the depth layers apart as the device turns.

The spheres use diffuse light, a tight specular highlight and a faint rim of light bounced from the liquid below. A supersampled sprite atlas stores them for six depths, three foam tints, four palettes and four half-pixel offsets. It is built once at startup. Each frame then only copies and blends 8 × 8 sprites into the framebuffer: no per-pixel lighting math and no allocation.

## Hardware

No external components or wiring are required.

| Device | Status |
| --- | --- |
| M5StickC Plus, 135 × 240 | ✅ Tested on hardware |
| PC simulator, 135 × 240 | Verified with MSVC 19.44 / Visual Studio 2022 |

M5Unified handles the screen, buttons and IMU. Other M5Stack devices should work through M5Unified, but they have not been compiled or tested.

## Controls

| Input | Action |
| --- | --- |
| Tilt / turn / shake | Change gravity and move the liquid |
| Button A (front, M5) | Next palette: Ocean → Lagoon → Amber → Mercury |
| Button B (side) | Drop the liquid again from the top |

When held upright, gravity points down the screen. Laying the device face-up removes most in-plane gravity. If the IMU cannot supply a reading, the sketch keeps its last gravity vector, initially downward.

## Getting started — Arduino IDE

Verified toolchain: **Arduino-ESP32 4.0.0**, **M5Unified 0.3.1** and **M5GFX 0.3.1**. The StickC Plus build uses 584,519 bytes of flash and 100,044 bytes of static RAM; the 64,800-byte framebuffer is allocated at startup.

1. Install the Arduino IDE.
2. In **File → Preferences → Additional boards manager URLs**, add:

   ```text
   https://espressif.github.io/arduino-esp32/package_esp32_index.json
   ```

3. In Boards Manager, install **esp32 by Espressif Systems**, version **4.0.0**.
4. In Library Manager, install **M5Unified 0.3.1** and **M5GFX 0.3.1**. These are the versions used for verification; earlier versions have not been checked.
5. Select **Tools → Board → esp32 → M5StickCPlus**, then select its serial port.
6. Open [`LiquidBalls/LiquidBalls.ino`](LiquidBalls/LiquidBalls.ino) and upload it.

For Arduino CLI, from the repository root:

```powershell
arduino-cli compile --fqbn esp32:esp32:m5stack_stickc_plus LiquidBalls
```

## Configuration and performance

Edit [`LiquidBalls/Config.h`](LiquidBalls/Config.h).

| Setting | Default | Effect |
| --- | --- | --- |
| `ParticleCount` | 480 | Lower to reduce physics and rendering work; maximum 640 |
| `RestDensity` | 3.2 | Equilibrium local density / packing |
| `Pressure`, `NearPressure` | 18000 / 45000 | Volume response and resistance to local clumping |
| `Viscosity` | 2.0 | How strongly nearby beads share velocity |
| `Gravity` | 760 | Acceleration in pixels/s² per g |
| `Restitution` | 0.28 | Fraction of outward speed kept in a wall bounce |
| `Step` | 1/120 s | Physics step; pressure tuning assumes this interval |
| `MaxStepsPerFrame` | 6 | Limits catch-up work after a slow frame |
| `FrameMicros` | 16667 | Display pacing target, about 60 frames/s |
| `ImuXSign`, `ImuYSign` | −1 / +1 | Accelerometer mapping; flip one if the liquid moves the wrong way |
| `ShowStats` | false | Show particle count and measured frame rate |

Palette colors live at the top of [`LiquidBalls/LiquidView.cpp`](LiquidBalls/LiquidView.cpp).

Memory is fixed: about 32 KiB for the solver, 40 KiB for the sprite atlas and the 64,800-byte framebuffer. No PSRAM is needed. The grid supports screens up to 432 pixels per axis.

The frame pacing is a **target, not a measured ESP32 frame rate**. Enable `ShowStats` to measure it on the device; to gain headroom, lower `ParticleCount` first. The simulator prints timings of its own sketch loop, which exclude SPI transfers and I2C reads.

## Simulator

On Windows, install CMake and the Visual Studio 2022 C++ tools. From the repository root:

```powershell
powershell -ExecutionPolicy Bypass -File .\Simulate.ps1
```

**Drag** to point gravity toward the cursor, or use the **arrow keys**. **Space/A** changes the palette, **R/B** drops the liquid again and **Escape** exits. The simulator compiles and runs the same firmware loop as the device.

To regenerate the README images:

```powershell
powershell -ExecutionPolicy Bypass -File .\Simulate.ps1 -Render
```

The recorder also builds on Linux/macOS. See [the simulator documentation](tools/simulator/README.md) for portable build commands and details.

Run the checks:

```powershell
ctest --test-dir tools/simulator/build -C Release --output-on-failure
```

They cover a minute of shaking, gravity reversal, the reset drop, screen containment, energy bounds, wall bounce, frame-rate independence, long stalls, invalid inputs, grid capacity and a native-window render cycle.

## Project structure

```text
LiquidBalls/          Arduino sketch
  LiquidBalls.ino     setup/loop: IMU, buttons, frame pacing
  Config.h            tunable settings
  Liquid.h/.cpp       particle solver
  LiquidView.h/.cpp   renderer: sprite atlas, layers, palettes, captions
tools/simulator/      fake hardware, interactive viewer, recorder and checks
docs/images/          generated GIF and PNG images
Simulate.ps1          Windows build, play and record entry point
```

## License

Made by [Luis Llamas](https://www.luisllamas.es).

[AGPL-3.0-or-later](LICENSE). The simulator hardware shim and image writers are adapted from Luis Llamas's ESP32-BrickBreaker project under the same license. The simulator's Adafruit font keeps its BSD notice.
