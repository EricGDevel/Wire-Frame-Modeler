# Technion Computer Graphic Skeleton

This project is what you'll use as a skeleton to build your homework assignments.
We'll use a **custom** modified version of [Raylib](www.raylib.com) as our platform abstraction layer.

## Building & Testing

The project uses a cross-platform `Makefile` (wrapped by the platform scripts `build-linux.sh`, `build-mac-arm.sh`, `build-mac-x64.sh`, and `build-windows.bat`).

```bash
make                  # Build ./cg (with -O2)
make debug            # Build ./cg with debug symbols (-O0 -ggdb3)
make test             # Compile and run all unit tests
make test-renderer    # Run a specific test suite (math, model, renderer, ui)
make test-zbuffer     # Run a single unit test binary
make clean            # Remove ./cg and build/
```

### Linux - `build-linux.sh`
Dependencies: `gcc`, `make`, `GL`, `X11`

If you have a version of glibc under 2.38 (check with `ld --version`), replace `lib/lib-linux/libraylib.a` with `lib/lib-linux/libraylib-glibc2.37.a`.

### macOS - `build-mac-arm.sh` / `build-mac-x64.sh`
Dependencies: Xcode Command Line Tools (`clang`, `make`), `GL`

### Windows - `build-windows.bat`
Dependencies: [Visual Studio 2022 Build Tools](https://aka.ms/vs/17/release/vs_buildtools.exe) with clang-cl ("Individual components" -> "C++ Clang Compiler for Windows" in the installation menu) and GNU Make.
Note that `VC_PATH` can be set in `build-windows.bat` if you choose a non-default Visual Studio installation location, or run the script through "x64 Native Tools Command Prompt for VS".

## Controls

Movement defaults to **Local / Facing Direction** (following the active camera or model's orientation) and can be toggled to **World Coordinates** with `G`.

### Keyboard
| Key | Action |
| --- | --- |
| `W` / `S` | Move forward / backward |
| `A` / `D` | Strafe left / right |
| `Space` / `Ctrl` | Move up / down |
| `Up` / `Down` | Pitch up / down |
| `Left` / `Right` | Yaw left / right |
| `Q` / `E` | Roll counter-clockwise / clockwise |
| `Shift` | Hold for 3× movement and rotation speed |
| `+` / `-` (or Numpad `+/-`) | Zoom camera (FOV / ortho bounds) or scale active model |
| `M` | Toggle controlling active Model vs. active Camera |
| `G` | Toggle Local / Facing Direction vs. World Coordinates movement |
| `F` | Focus active camera on active model |
| `` ` `` (Grave) | Show / hide Controls sidebar |
| `Tab` / `Shift+Tab` / `Escape` | Cycle or exit numeric input boxes |

### Mouse (Viewport)
| Input | Camera Mode | Model Mode (`M`) |
| --- | --- | --- |
| Left-drag / Middle-drag | Grab-to-pan (scene moves with cursor) | Drag model in the camera's screen plane |
| Right-drag | FPS look (pitch clamped to prevent flipping) | Trackball-style rotation following cursor |
| Scroll wheel | Dolly forward / backward along view axis | Pull model closer / push farther along view axis |

## Libraries
Some of the libraries contain modifications, make sure you use the versions provided in `lib/` and not the original ones from the internet.

### raylib.h
Raylib is a very rich platform layer and graphics library, built on top of OpenGL. It provides cross-platform window creation, file IO, memory operations, and other utilities. Read the comments inside `lib/include/raylib.h` to see how each function is defined.

### stb_ds.h
Sean Barrett's single-header dynamic array and hash table library, used for growing arrays (`arrput`, `arrdel`, `arrfree`, `arrlen`).

### raygui.h and gui_window_file_dialog.h
The user interface uses `raygui` (Raylib's GUI library) with additions for file dialogs and numeric edit boxes, implemented in `src/ui/interface.c`.

### rlgl.h (for HW3)
A wrapper over OpenGL functions, mainly to add logging and simplify recurring patterns.

## Project Layout

* `src/main.c` - Entry point: creates the window, allocates CPU/GPU render targets, and drives the main loop.
* `src/math/`
  * `math.h` - Linear algebra utilities (`Vec2/3/4`, `Vec2i/3i/4i`, `Mat2/3/4`, clamping, lerping, rotations, projections).
* `src/scene/`
  * `model.h` / `model.c` - `Model` and `Material` structs, OBJ loader, face vertex/normal/texture helpers, and model transforms.
  * `primitives.h` - Embedded primitive meshes (cube, sphere).
  * `scene.h` / `scene.c` - `Camera`, `LightSource`, and `Scene` structs and management helpers.
* `src/renderer/`
  * `renderer.h` / `renderer.c` - `Renderer` and `RenderSettings` structs, projection helpers, and main software render pass.
  * `wireframe.h` / `wireframe.c` - Bresenham line drawing, 4D Liang-Barsky clipping, camera markers, bounding boxes, and normal overlays.
  * `zbuffer.h` / `zbuffer.c` - Scanline triangle rasterizer, near-plane clipping, Z-buffer occlusion, and depth visualization.
  * `shading.h` / `shading.c` - Flat, Gouraud, and Phong lighting models and `ShadeVertex` interpolation.
  * `effects.h` / `effects.c` - Depth linearization (`NDCToWorldDepth`) and distance fog blending.
  * `renderer-gl.h` / `renderer-gl.c` - OpenGL hardware renderer (HW3).
* `src/ui/`
  * `interface.h` / `interface.c` - Raygui sidebar controls, color picker, file dialog, and keyboard/mouse camera & model controls.
* `tests/` - Standalone C unit tests grouped by component (`math/`, `model/`, `renderer/`, `ui/`).
* `scripts/` - Helper scripts for selective pre-commit tests (`run-relevant-tests.sh`), ASan/UBSan (`check-sanitizers.sh`), Valgrind (`check-valgrind.sh`), OBJ mesh generation/optimization (`gen-models.sh`, `optimize-obj.sh`), `compile_commands.json` generation (`gen-compile-commands.sh`), and submission packaging (`package-submission.sh`).
