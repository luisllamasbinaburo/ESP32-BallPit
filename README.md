# ESP32 Liquid Balls

A pocketful of liquid beads: tilt an M5StickC Plus to pour, splash and bounce 480 particles around its screen.

<p align="center">
  <img src="docs/images/demo.gif" width="245" alt="Blue and white liquid beads forming waves and splashes as gravity rotates inside a simulated StickC Plus">
</p>

<p align="center">
  <img src="https://img.shields.io/badge/platform-ESP32-orange" alt="ESP32">
  <img src="https://img.shields.io/badge/device-M5StickC_Plus-FF6A13" alt="M5StickC Plus">
  <img src="https://img.shields.io/badge/framework-Arduino-00979D" alt="Arduino">
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-AGPL--3.0-blue" alt="AGPL-3.0"></a>
</p>

The particles share pressure and momentum, so they move as a small body of liquid. Tip the device slowly to form a sloping free surface, turn it over to break the liquid into sheets and droplets, or shake it to send beads bouncing off the walls. The accelerometer supplies gravity; the physics produces the motion.

The animation above is generated on a PC from the **actual sketch, solver and renderer**. The orange enclosure is an illustration. It is not a hardware recording.

## Features

- 480 shaded spheres, with blue/ice, turquoise and amber palettes.
- Six visual depth layers, soft contact shadows, specular highlights and tilt parallax.
- Double-density relaxation, local pressure, surface cohesion and viscosity.
- Bouncing boundaries on all four sides, with inelastic impacts.
- A fixed 120 Hz physics step, independent of display refresh.
- A uniform neighbor grid, fixed-capacity arrays and no heap allocation inside the solver.
- An RGB565 framebuffer pushed once per frame to avoid visible partial drawing.
- Windows interactive simulator, reproducible GIF recorder and native physics checks.

| Wave | Splash |
| :---: | :---: |
| <img src="docs/images/wave.png" width="200" alt="Liquid forming a sloping surface"> | <img src="docs/images/splash.png" width="200" alt="A sheet of liquid breaking into droplets"> |

## How it works

The solver uses a compact **double-density relaxation** scheme. Each particle carries a position and velocity. Two density estimates produce a liquid-like response without solving a global pressure system.

1. **Predict.** Apply accelerometer gravity and integrate velocity at a fixed 1/120 s interval.
2. **Find neighbors.** Put particles into 9-pixel grid cells. Visit only the surrounding 3 × 3 cells, checking each pair once per pass.
3. **Relax density.** For a neighbor at distance `d`, use `q = 1 - d / h`. Density accumulates `q²`; near-density accumulates `q³`. Ordinary pressure pushes crowded particles apart and weak negative pressure holds the surface together. Near-pressure resists local clumping.
4. **Recover momentum.** Reconstruct velocity from the corrected positions and reflect outward velocity at the screen boundaries.
5. **Share motion.** Exchange a small, symmetric viscosity impulse between neighbors. This makes nearby beads flow together while retaining splashes.

Every frame advances as many fixed steps as needed, up to six. After a long stall, excess elapsed time is discarded rather than fed into one unstable physics step. The grid is rebuilt after positional relaxation before viscosity is applied.

This is a visual particle-liquid approximation, not an engineering fluid solver. Its pressure relaxation is compressible; it is tuned for lively motion on a small display.

### Where the depth comes from

The physics is 2D; the renderer adds **2.5D depth cues**. Every bead has a stable visual depth layer. Back beads are smaller, darker and more saturated; front beads are larger and closer to ice white. A back-to-front drawing order makes foreground beads occlude the layers behind them. Soft contact shadows darken nearby beads, and a small tilt-dependent parallax separates the layers in motion.

The spheres use directional diffuse lighting and a tight specular highlight. A supersampled atlas stores that lighting for six depths, two surface tints, three palettes and four half-pixel phases. It is built once, then reused. Frame rendering needs no square roots or specular powers, and does not allocate memory. This gives a sense of thickness without paying for a 3D fluid solver.

## Hardware

No external components or wiring are required.

| Device | Status |
| --- | --- |
| M5StickC Plus, 135 × 240 | 🟡 Compiles; not tested on hardware |
| PC simulator, 135 × 240 | Verified with MSVC 19.44 / Visual Studio 2022 |

M5Unified handles the screen and IMU. Only the StickC Plus is a firmware validation target in this project. The portrait axis signs are configurable and still require a physical tilt check.

## Controls

| Input | Action |
| --- | --- |
| Tilt / turn / shake | Change gravity and move the liquid |
| Button A | Cycle blue/ice → turquoise → amber |
| Button B | Reset the particles |

When held upright in portrait orientation, gravity should point down the screen. Laying the screen face-up removes most in-plane gravity. If the IMU cannot supply a reading, the sketch retains its last gravity vector, initially downward.

## Getting started — Arduino IDE

Verified toolchain: **Arduino-ESP32 4.0.0**, **M5Unified 0.3.1** and **M5GFX 0.3.1**. The StickC Plus build uses 541,495 bytes of flash and 80,796 bytes of static RAM. The framebuffer is allocated separately at startup. Hardware motion and frame rate still need to be checked on the device.

1. Install Arduino IDE.
2. In **File → Preferences → Additional boards manager URLs**, add:

   ```text
   https://espressif.github.io/arduino-esp32/package_esp32_index.json
   ```

3. In Boards Manager, install **esp32 by Espressif Systems**, version **4.0.0**.
4. In Library Manager, install **M5Unified 0.3.1** and **M5GFX 0.3.1**. These are the versions used for verification; earlier versions have not been checked.
5. Select **Tools → Board → esp32 → M5StickCPlus**, then select its serial port.
6. Open [`LiquidsBalls/LiquidsBalls.ino`](LiquidsBalls/LiquidsBalls.ino) and upload it.

For Arduino CLI, from the repository root:

```powershell
arduino-cli compile --fqbn esp32:esp32:m5stack_stickc_plus LiquidsBalls
```

## Configuration and performance

Edit [`LiquidsBalls/Config.h`](LiquidsBalls/Config.h).

| Setting | Default | Effect |
| --- | --- | --- |
| `ParticleCount` | 480 | Lower to reduce physics and rendering work; maximum 640 |
| `RestDensity` | 3.2 | Equilibrium local density / packing |
| `Pressure`, `NearPressure` | 18000 / 45000 | Volume response and resistance to local clumping |
| `Viscosity` | 2.0 | How strongly nearby beads share velocity |
| `Gravity` | 760 | Acceleration in pixels/s² per g |
| `Restitution` | 0.28 | Fraction of outward speed retained in a wall bounce |
| `Step` | 1/120 s | Physics step; pressure tuning assumes this interval |
| `MaxStepsPerFrame` | 6 | Limits recovery work after a slow frame |
| `FrameMicros` | 16667 | Display pacing target, approximately 60 frames/s |
| `ImuXSign`, `ImuYSign` | −1 / +1 | Portrait accelerometer mapping |
| `ShowStats` | false | Show particle count and measured frame rate |

The solver keeps roughly 32 KiB of fixed storage; the sphere atlas uses another 21 KiB. A 135 × 240 RGB565 framebuffer requires 64,800 bytes. No external RAM is required for these buffers. The grid supports dimensions up to 432 pixels per axis; larger displays are outside this solver's configured range.

Grid lookup avoids scanning every particle for every other particle. Its cost still rises with local crowding; it does not guarantee linear time in a collapsed cluster. The renderer uses precomputed sphere sprites, integer RGB565 edge blending and a fixed six-bucket drawing order.

The frame pacing is a **target, not a measured ESP32 frame rate**. Enable `ShowStats` to measure the actual device. For more headroom, reduce `ParticleCount` first. The desktop recorder prints timings for its own full sketch loop; those numbers exclude real SPI transfers and I2C reads.

## Simulator

On Windows, install CMake and the Visual Studio 2022 C++ tools. From the repository root:

```powershell
powershell -ExecutionPolicy Bypass -File .\Simulate.ps1
```

**Drag** to point gravity toward the cursor, or use **arrow keys**. **Space/A** changes the palette, **R/B** resets and **Escape** exits. The simulator compiles and executes the same firmware loop as the device.

To regenerate the README images:

```powershell
powershell -ExecutionPolicy Bypass -File .\Simulate.ps1 -Render
```

The scripted recorder also builds on Linux/macOS. See [the simulator documentation](tools/simulator/README.md) for portable build commands and details.

Run the checks:

```powershell
ctest --test-dir tools/simulator/build -C Release --output-on-failure
```

The checks cover a minute of shaking, gravity reversal, screen containment, energy bounds, wall bounce, frame-rate independence, long stalls, invalid inputs, grid capacity and a native-window render cycle.

## Project structure

```text
LiquidsBalls/          Arduino sketch, configuration, physics and renderer
tools/simulator/      Fake hardware, native viewer, recorder and physics checks
docs/images/          Reproducible GIF and PNG captures
Simulate.ps1          Windows build, play and record entry point
```

## License

Made by [Luis Llamas](https://www.luisllamas.es).

[AGPL-3.0-or-later](LICENSE). The simulator hardware shim and image writers are adapted from Luis Llamas's ESP32-BrickBreaker project under the same license. The simulator's Adafruit font retains its BSD notice.
