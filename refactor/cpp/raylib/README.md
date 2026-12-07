# Mesa-Adventure Python/Ursina → C++17/raylib Portability Study

This directory contains two progressive, standalone native **C++17 + raylib** proofs-of-concept built to empirically test the portability of *Mesa-Adventure*'s codebase and validate how well its decoupled **logic vs. presentation** architecture holds up when crossing both languages (Python → C++17) and 3D rendering paradigms (Panda3D/Ursina → OpenGL/raylib).

---

## Directory Structure

```text
refactor/cpp/raylib/
├── README.md                   # Architectural retrospective & lessons learned (this document)
├── crownwatch-temple-poc/      # Pass 1: Single-story sanctuary, stained glass, explorer & camera rig
│   ├── build.cmd / build.ps1
│   ├── src/logic/              # Engine-free IWorldData, TempleWorldData, ExplorerPhysics, CameraRigLogic
│   ├── src/render/             # coord_adapter, BoxBatchBuilder, GLSL 330 lit shader, TempleRenderer
│   └── tests/                  # Headless C++17 logic suite compiled WITHOUT raylib/OpenGL
└── pinecrest-inn-poc/          # Pass 2: Two-story Alpine Valley Inn, stairs, 6 rooms, vistas & occupants
    ├── build.cmd / build.ps1
    ├── src/logic/              # Reused physics/camera + floor-aware TavernWorldData & static roster
    ├── src/render/             # Rotated box batching, 2-story TavernRenderer, NPCs & Sara the cat
    └── tests/                  # Headless 2-story staircase & room-bounds test compiled WITHOUT raylib
```

Both folders share a single gitignored portable toolchain (`refactor/cpp/raylib/.toolchain/`, containing `w64devkit` GCC C++17 and `raylib 6.2`), which is bootstrapped automatically on first run if not already present:

```powershell
# Build & run Pass 1 (Crownwatch Temple)
cd crownwatch-temple-poc
.\build.cmd -Test -Run

# Build & run Pass 2 (The Pinecrest Inn)
cd ..\pinecrest-inn-poc
.\build.cmd -Test -Run
```

---

## Progressive Scope Comparison

| Dimension | Pass 1: `crownwatch-temple-poc` | Pass 2: `pinecrest-inn-poc` |
|---|---|---|
| **Original Python Source** | `world/temple_data.py`, `world/temple_scene.py`, `core/player.py` (~846 LOC) | `world/tavern_data.py`, `world/tavern_scene.py`, `SaraVisual`, darts/dice props (~2,100+ LOC) |
| **Verticality & Navigation** | Flat single-floor sanctuary (`y = 0.0`) | Two walkable stories (`y = 0.0` & `y = 4.2`) joined by a 14-step West staircase + under-stairs alcove |
| **Camera Clamping** | Single room ceiling & 4 outer walls | Dynamic per-position bounds: 1F ceiling clamp, 2F stair gallery, narrow 2F corridor, and 6 individual guest rooms |
| **Procedural Geometry** | ~450 axis-aligned boxes (limestone slabs, pews, altar, 9 stained-glass windows, daytime sun pools) | ~1,000 axis-aligned & Euler-rotated boxes (tartan carpets, bar/kegs, hearth, moose antlers, 12 curio shelves, 4 blocky paintings, dartboard, dice tray, 6 furnished guest rooms + 6 window vista dioramas) |
| **Characters & Critters** | Articulated 10-part player explorer | Player explorer + 9 static gender-aware townsfolk/guests (Innkeeper Bramwell, 5 patrons, 3 room guests) + 24-part tortoiseshell cat (**Sara**) |
| **Static GPU Draw Calls** | **2** (`lit_mesh_` + `unlit_mesh_`) | **2** (`lit_mesh_` + `unlit_mesh_`, ~23k vertices total) |
| **Standalone Binary Size** | ~1.84 MB (60 FPS locked) | ~1.97 MB (60 FPS locked) |

---

## Lessons Learned & Architectural Findings

### 1. The Logic/Presentation Split Paid Off Immediately
In the Python codebase, spatial layout and collision rules (`TempleWorldData`, `TavernWorldData`) were authored without importing `ursina` or `panda3d`. During both C++ ports:
- **Zero gameplay math had to be reinvented.** Constants, circle-vs-AABB push-out, staircase ramp interpolation, under-stairs darts corridor carve-outs, and room-aware camera bounds translated 1:1 from Python dataclasses/tuples to C++17 `constexpr` structs and `std::clamp` / `std::hypot`.
- **Compiler-enforced decoupling:** Both POCs compile a standalone `test_logic_headless.exe` binary linking **only** `src/logic/*.cpp` with no `-I raylib` or `-lraylib` flags, proving at compile time that world collision, staircase climbing, and camera math have zero graphics-engine coupling.

### 2. Compound Reuse Accelerated Pass 2 Dramatically
In Python, `core/player.py` was one of the few files that mixed pure math (`update_physics`, `indoor_isometric_pose`, exponential-damped `CameraRig`) with Ursina (`Entity`, `held_keys`, `mouse`, `camera`).
- Once Pass 1 cleanly split `ExplorerPhysics` and `CameraRigLogic` into `src/logic/player_physics.*` against the 3-method `IWorldData` interface (`sample_ground`, `resolve_collisions`, `camera_bounds_for_pos`), **Pass 2 reused the entire movement, stride animation, and 3-mode camera system untouched**.
- Even though The Pinecrest Inn is ~5× more geometrically complex than Crownwatch Temple (two stories, 14-step stairs, stairwell guardrails, and 6 enclosed upstairs rooms), climbing the stairs and transitioning camera bounds from the common hall into narrow upstairs rooms worked on the **very first compile**.

### 3. Coordinate Handedness Is the #1 Seam — and One Thin Adapter Solved It
- **The mismatch:** Panda3D/Ursina uses a **left-handed** world view (`+X` East/Right, `+Y` Up, `+Z` North/Forward into the screen), whereas OpenGL/raylib is **right-handed** (`+X` Right, `+Y` Up, `-Z` Forward into the screen). Leaving `(x, y, z)` unflipped in OpenGL mirrors rooms left-to-right and inverts `A`/`D` strafing.
- **The clean fix:** Keeping 100% of `src/logic/` in Mesa's logical coordinates (`+Z` North) and isolating the reflection `S = diag(1, 1, -1)` inside `src/render/coord_adapter.hpp` (`to_rl_pos(x, y, z) = {x, y, -z}`) preserved every world coordinate verbatim.
- **3D Euler rotations under reflection:** In Pass 2, rotated props (sweeping moose antlers, tilted hearth logs, octagonal dartboard rings, hinged doors, and Sara's ears/tail) required mapping Ursina Euler rotations `(rx, ry, rz)` into OpenGL. Applying the similarity transform `S * R * S⁻¹` yields `(-rx, -ry, +rz)` — negating rotations in planes involving `Z` (`YZ` pitch and `XZ` yaw) while preserving XY-plane roll (`+rz`).

### 4. Subtle Engine & Low-Level Graphics Differences Where Port Time Actually Goes
While pure game logic translated mechanically, four presentation-layer details required careful engineering and visual verification:
1. **Horizontal vs. Vertical Camera FOV:** Ursina's `camera.fov = 64` sets Panda3D's *horizontal* FOV (`~38.7°` vertical at 16:9), whereas raylib's `Camera3D.fovy` expects *vertical* FOV. Converting via `2 * atan(tan(hfov / 2) / aspect)` matched Ursina's exact lens framing across all three camera modes (`64°`, `72°`, and `48°` isometric).
2. **Replacing Ursina's High-Level `Entity` & `combine()`:** Ursina provides hierarchical scene-graph pivots and 1-line mesh batching (`bucket.combine()`). In C++ + raylib, a ~180-line `BoxBatchBuilder` replaced `combine()` (baking ~1,000 architectural boxes into 2 GPU VBOs well within raylib's 16-bit `65,535`-vertex index limit), while articulated limbs used explicit `raymath.h` matrix chains (noting that `raymath`'s `MatrixMultiply(A, B)` applies `A` first and `B` second).
3. **Shader Lighting Parity:** Porting the exact half-wrap directional + ambient equation (`amb * 0.55 + sun * (0.40 + 0.60 * NdotL)`) from `world/atmosphere.py` into a 20-line GLSL 330 shader immediately reproduced the original's soft storybook limestone, warm plaster, and candlelit oak palette without needing Panda3D's shader generator.
4. **Depth-Buffer Coplanarity & 2D Overlay Occlusion:** OpenGL's 24-bit depth buffer exposed slight shimmer where longitudinal gold tartan carpet stripes shared the exact same top-face Y (`+0.015`) as transverse green bands (fixed by staggering stripe heights by `0.003u`), and 2D screen-projected occupant nameplates needed a quick room/doorway visibility check so upstairs guest labels wouldn't show through solid room partition walls.

### 5. Takeaway for Any Future Full-Scale Port
- **No external 3D asset conversion bottleneck exists:** Because *Mesa-Adventure*'s visual identity is 100% procedural box/quad geometry + vertex colors, a native port never gets bogged down converting `.bam`/`.egg`/`.gltf` rigs or UV animations.
- **Best pre-port investment in Python:** Finishing the extraction of engine-free orchestration out of `main.py` (just as we extracted `ExplorerPhysics` and `CameraRigLogic` out of `core/player.py`) makes porting new zones and systems largely an exercise in clean data translation plus reusable batching primitives.
