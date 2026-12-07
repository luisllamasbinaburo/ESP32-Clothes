# Clothes simulator

This program compiles the real `Clothes.ino`, `Cloth.cpp` and `ClothApp.cpp` against a small M5Unified substitute. The same simulation, controls and fabric renderer run on the ESP32 and PC.

## Windows interactive viewer

Requirements: CMake and Visual Studio 2022 with **Desktop development with C++** and a Windows SDK.

Double-click `Simulate.cmd` in the project root, or run:

```powershell
.\tools\simulator\run.ps1
```

| Key | Action |
|---|---|
| Left / Right | Rotate simulated gravity while held |
| Up | Return upright |
| Down | Turn upside down |
| A | Release the fabric; press again to rebuild it |
| B | Cycle two corners, top edge and one corner; rebuild the fabric |
| R | Restart with two corners and upright gravity |
| Space | Pause / resume |
| Esc | Close |

The viewer must have keyboard focus. The device frame stays upright while the simulated gravity direction changes. The title bar lists the controls. The viewer uses Win32/GDI and has no additional runtime dependencies.

## Build manually

From the project root:

```powershell
cmake -S tools/simulator -B tools/simulator/build
cmake --build tools/simulator/build --config Release
ctest --test-dir tools/simulator/build -C Release --output-on-failure
.\tools\simulator\build\Release\clothes_sim.exe --interactive
```

On Linux/macOS, build and run `tools/simulator/build/clothes_sim docs/images` to export images. The interactive viewer is Windows-only; export and physics checks use portable C++17.

## Regenerate README images

```powershell
.\tools\simulator\run.ps1 -ExportImages -Check
```

Alternatively, run `bash tools/simulator/make_images.sh` with CMake and a C++17 compiler available. ImageMagick is optional and compresses the PNG files when installed. The exporter itself writes valid PNG and GIF files without external libraries.

| Output in `docs/images` | Content |
|---|---|
| `demo.gif` | 12 seconds at 25 fps: tilt, drop, reset, change pins |
| `corners.png` | Two pinned corners |
| `edge.png` | Entire top edge pinned |
| `one-corner.png` | Fabric hanging from one corner |
| `released.png` | Released fabric after falling |

The fake clock advances only in the driver. Inputs and wind are deterministic, so unoptimized exports are byte-identical across repeated runs of the same executable. The simulated screen is 135 x 240 RGB565 pixels; the exported image displays it at 2x scale inside an illustrative orange case. These are software renderings, not photographs or an ESP32 performance measurement.

## Checks

- `cloth_physics`: three screen sizes, all pin modes, gravity rotation, pinned positions, finite coordinates, bounds, stretch and release/floor contact.
- `cloth_controls`: executes the real sketch to check button edges, mode cycling, release/reset, catch-up limits and clock rollover.

For a viewer smoke check, `clothes_sim --interactive 1000` opens the window and closes after one second.

The font in `fake/glcdfont.h` comes from Adafruit GFX and retains its BSD license. The simulator scaffolding and image writers are adapted from Luis Llamas's ESP32-VerletRope and ESP32-BrickBreaker projects under AGPL-3.0-or-later.
