# ESP32 Ball Pit

A small box of liquid behind the screen of an M5StickC Plus: 640 particles in a real 3D volume that pour, splash and spread as you tilt, turn or lay the device down. Every bead is a plastic ball of its own color, like a real ball pit; button A turns them into four liquids.

<p align="center">
  <img src="docs/images/demo.gif" width="254" alt="Multicolored balls drop, slosh, turn over and spread over the back wall inside a simulated StickC Plus, then change to blue, turquoise, amber and silver liquid and back to the ball pit">
</p>

<p align="center">
  <img src="https://img.shields.io/badge/platform-ESP32-orange" alt="ESP32">
  <img src="https://img.shields.io/badge/device-M5StickC_Plus-FF6A13" alt="M5StickC Plus">
  <img src="https://img.shields.io/badge/framework-Arduino-00979D" alt="Arduino">
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-AGPL--3.0-blue" alt="AGPL-3.0"></a>
</p>

The screen is the front glass of a thin box, 26 pixels deep. The particles live inside it in three dimensions and share pressure and momentum, so they move as one body of liquid. Tip the device to form a sloping surface, turn it over to break the liquid into sheets and droplets, or lay it face up and watch the liquid spread over the back wall. The accelerometer supplies gravity on all three axes; the physics produces the motion.

The animation above is generated on a PC from the **actual sketch, solver and renderer**. The orange enclosure is an illustration, not a hardware recording.

## Features

- 640 particles in a 3D box, drawn as lit beads with perspective.
- Depth you can see: far beads are smaller, darker and pulled towards the center.
- Color by speed: still liquid is deep, flowing liquid lighter, spray white.
- Ball Pit by default: every bead keeps its own color (red, yellow, blue, green, orange or purple), so you can see the pile mix.
- Four more palettes, liquids colored by speed: Ocean, Lagoon, Amber and Mercury. Palettes wash down the screen when you change them.
- Clavet double-density relaxation with viscosity: volume, surface cohesion and splashes.
- Bouncy walls on all six sides; a reset drops the liquid from above.
- Fixed physics step, independent of the display refresh.
- Neighbor grid, fixed-size arrays, no heap allocation per frame.
- Renders straight into an RGB565 framebuffer, pushed once per frame.
- Windows interactive simulator, reproducible GIF recorder and physics checks.

<p align="center">
  <img src="docs/images/palettes.png" width="720" alt="The same liquid in the five palettes: the multicolored Ball Pit, Ocean blue, Lagoon turquoise, Amber orange and Mercury silver">
</p>

## How it works

### The solver

The liquid is solved with **double-density relaxation** (Clavet, Beaudoin and Poulin, *Particle-based Viscoelastic Fluid Simulation*, 2005). It is position based: velocity is never integrated from forces but measured from how far each particle really moved. Any correction becomes real momentum, and nothing can blow up when you shake the device.

Each step, at a fixed 1/90 s:

1. **Predict.** Add accelerometer gravity to every velocity and move each particle.
2. **Find neighbors.** Sort the particles into a grid of 11.5-pixel cells, so a particle's neighbors can only be in the 3 × 3 × 3 cells around it.
3. **Density and viscosity.** For a neighbor at distance `d`, with `q = 1 - d / h`, density accumulates `q²` and near-density `q³`. In the same walk, neighbors that approach each other lose part of their closing speed (linear plus quadratic viscosity).
4. **Relax.** Pressure, proportional to density minus rest density, pushes crowded particles apart and pulls sparse ones together, which gives the surface its cohesion. Near-pressure stops particles clumping.
5. **Recover velocity.** Velocity is the corrected displacement over the step. Particles on a wall bounce and drag a little along it.

Rest density is not a tuning constant: it is computed at startup from a perfect lattice at the rest spacing, so the spacing and the radius can change without retuning. A wall-clamped particle lands a random hair inside the wall, so particles pushed into a corner never pile onto one point.

Each frame runs the steps it owes, up to three. After a long stall, the extra time is dropped rather than fed into one unstable step.

This is a visual particle liquid, not an engineering fluid solver.

### How it is drawn

Nothing is drawn but the beads: no box, no walls, no background. The box shows in how the liquid piles up against it. Four cheap cues make the depth readable on a flat screen:

<p align="center">
  <img src="docs/images/depth.png" width="640" alt="Four screens of the same liquid: flat discs; with perspective; with depth shading; with speed color and lighting">
</p>

| Cue | What it does |
| --- | --- |
| Perspective | A pinhole camera: a bead at depth `z` is scaled by `f / (f + z)`, so beads at the back are about 75% the size of those at the glass and pulled towards the center. Beads are drawn back to front, so near beads hide far ones. |
| Depth shading | Brightness falls to 42% at the back wall. |
| Speed color | Each palette is a ramp: deep color at rest, lighter in motion, white only for spray. Speed is smoothed per bead so colors flow rather than flicker. In the Ball Pit palette each bead keeps its own color instead, so you can follow how the pile mixes. |
| Lighting | Every bead is lit from the top left, with a specular highlight, so the whole body of liquid looks rounded. |

All of it is precomputed at startup: a color table for every palette, depth, speed and light level (and for every ball color and depth in the Ball Pit), and a bead mask for every depth and half-pixel offset, with antialiased edges. Drawing a frame is then only table lookups and copies.

The 3D box, the perspective, depth shading and speed-colored ramp follow V4C38's [esp32-fluidbox](https://github.com/V4C38/esp32-fluidbox) (MIT), a fluid for the ESP32-S3 AMOLED board. This project reimplements the ideas for the StickC Plus, in Arduino and M5Unified.

## Hardware

No external components or wiring are required.

| Device | Status |
| --- | --- |
| M5StickC Plus, 135 × 240 | 🟡 Compiles; the 3D version is not yet tested on hardware |
| PC simulator, 135 × 240 | Verified with MSVC 19.44 / Visual Studio 2022 |

M5Unified handles the screen, buttons and IMU. Other M5Stack devices should work through M5Unified, but they have not been compiled or tested.

## Controls

| Input | Action |
| --- | --- |
| Tilt / turn / shake | Change gravity and move the liquid |
| Lay it face up | Gravity points into the screen: the liquid spreads over the back wall |
| Button A (front, M5) | Next palette: Ball Pit → Ocean → Lagoon → Amber → Mercury |
| Button B (side) | Drop the liquid again from the top |

When held upright, gravity points down the screen. If the IMU cannot supply a reading, the sketch keeps its last gravity vector, initially downward.

## Getting started — Arduino IDE

Verified toolchain: **Arduino-ESP32 4.0.0**, **M5Unified 0.3.1** and **M5GFX 0.3.1**. The StickC Plus build uses 583,191 bytes of flash and 101,692 bytes of static RAM; the 64,800-byte framebuffer is allocated at startup.

1. Install the Arduino IDE.
2. In **File → Preferences → Additional boards manager URLs**, add:

   ```text
   https://espressif.github.io/arduino-esp32/package_esp32_index.json
   ```

3. In Boards Manager, install **esp32 by Espressif Systems**, version **4.0.0**.
4. In Library Manager, install **M5Unified 0.3.1** and **M5GFX 0.3.1**. These are the versions used for verification; earlier versions have not been checked.
5. Select **Tools → Board → esp32 → M5StickCPlus**, then select its serial port.
6. Open [`BallPit/BallPit.ino`](BallPit/BallPit.ino) and upload it.

For Arduino CLI, from the repository root:

```powershell
arduino-cli compile --fqbn esp32:esp32:m5stack_stickc_plus BallPit
```

## Configuration and performance

Edit [`BallPit/Config.h`](BallPit/Config.h).

| Setting | Default | Effect |
| --- | --- | --- |
| `ParticleCount` | 640 | Amount of liquid, and most of the CPU cost; maximum 900 |
| `BoxDepth` | 26 | Depth of the box behind the screen, in pixels |
| `Spacing`, `SmoothingRadius` | 7 / 11.5 | Rest distance between particles and interaction radius (keep about 1.65×) |
| `Pressure`, `NearPressure` | 9000 / 18000 | Volume response and resistance to clumping |
| `ViscosityLinear`, `ViscosityQuadratic` | 0.05 / 0.00008 | Higher is thicker, more honey than water |
| `Gravity` | 900 | Acceleration in pixels/s² per g |
| `Restitution`, `WallFriction` | 0.3 / 0.04 | Wall bounce, and tangential drag per step on a wall |
| `Step`, `MaxStepsPerFrame` | 1/90 s / 3 | Physics step, and catch-up limit after a slow frame |
| `BeadRadius`, `Focal` | 3.4 / 80 | Bead size at the glass, and perspective strength (smaller is stronger) |
| `BackBrightness` | 0.42 | Brightness at the back of the box |
| `SpraySpeed` | 520 | Speed in px/s that turns a bead white |
| `FrameMicros` | 16667 | Display pacing target, about 60 frames/s |
| `ImuXSign`, `ImuYSign`, `ImuZSign` | −1 / +1 / +1 | Accelerometer mapping; flip one if the liquid moves the wrong way |
| `ShowStats` | false | Show particle count and measured frame rate |

Palette colors, including the six ball colors, live at the top of [`BallPit/LiquidView.cpp`](BallPit/LiquidView.cpp).

Memory is fixed: about 57 KiB for the solver, 16 KiB for the renderer tables and the 64,800-byte framebuffer. No PSRAM is needed. The solver supports screens up to 400 pixels per axis.

The frame pacing is a **target, not a measured ESP32 frame rate**. Enable `ShowStats` to measure it on the device; to gain headroom, lower `ParticleCount` first. The simulator prints timings of its own sketch loop, which exclude SPI transfers and I2C reads.

## Simulator

On Windows, install CMake and the Visual Studio 2022 C++ tools. From the repository root:

```powershell
powershell -ExecutionPolicy Bypass -File .\Simulate.ps1
```

**Drag** to point gravity toward the cursor, or use the **arrow keys**. Hold **F** to lay the device flat. **Space/A** changes the palette, **R/B** drops the liquid again and **Escape** exits. The simulator compiles and runs the same firmware loop as the device.

To regenerate the README images:

```powershell
powershell -ExecutionPolicy Bypass -File .\Simulate.ps1 -Render
```

The recorder also builds on Linux/macOS. See [the simulator documentation](tools/simulator/README.md) for portable build commands and details.

Run the checks:

```powershell
ctest --test-dir tools/simulator/build -C Release --output-on-failure
```

They cover a minute of shaking in 3D, gravity reversal, gravity into the screen, the reset drop, screen containment, energy bounds, wall bounce, frame-rate independence, long stalls, invalid inputs, grid capacity and a native-window render cycle.

## Project structure

```text
BallPit/              Arduino sketch
  BallPit.ino         setup/loop: IMU, buttons, frame pacing
  Config.h            tunable settings
  Liquid.h/.cpp       3D particle solver
  LiquidView.h/.cpp   renderer: perspective, color tables, palettes, captions
tools/simulator/      fake hardware, interactive viewer, recorder and checks
docs/images/          generated GIF and PNG images
Simulate.ps1          Windows build, play and record entry point
```

## License

Made by [Luis Llamas](https://www.luisllamas.es).

[AGPL-3.0-or-later](LICENSE). The simulator hardware shim and image writers are adapted from Luis Llamas's ESP32-BrickBreaker project under the same license. The simulator's Adafruit font keeps its BSD notice.
