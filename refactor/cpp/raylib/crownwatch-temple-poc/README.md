# Mesa-Adventure C++17 + raylib Portability POC (Crownwatch Temple)

Standalone native **C++17 + raylib** proof-of-concept porting the **Crownwatch Temple** interior, spatial collision data, player movement/jump physics, 10-part articulated explorer avatar, and 3-mode camera rig from Python + Ursina/Panda3D.

This slice was built to validate how cleanly Mesa-Adventure's decoupled logic/presentation architecture ports across both language (Python → C++17) and 3D coordinate/rendering conventions (left-handed Panda3D → right-handed OpenGL).

---

## Quick Start (Windows x64)

No pre-installed compiler or SDK is required — on first run, `build.ps1` automatically downloads a local gitignored portable toolchain (`w64devkit` GCC + `raylib 6.2`) into `.toolchain/`.

```powershell
# Compile and launch Crownwatch Temple
.\build.cmd -Run

# Run the headless logic unit test (compiled WITHOUT raylib/OpenGL) + build binary
.\build.cmd -Test
```

---

## Controls

| Input | Action |
|---|---|
| `W / A / S / D` | Move explorer |
| `Shift` | Sprint |
| `Space` | Jump |
| `Q / E`, `Arrow Keys`, or `Right-Mouse Drag` | Orbit camera |
| `Mouse Wheel` | Zoom in / out |
| `V` or `C` | Cycle camera mode (`3RD-PERSON` → `1ST-PERSON` → `ISOMETRIC`) |
| `T` | Toggle Daytime (`12:00`, stained-glass floor sun pools) / Night (`22:00`) |
| `R` | Reset explorer to Temple entrance |
| `F12` | Capture screenshot (`temple_poc_capture.png`) |

---

## Architecture & Portability Notes

```text
refactor/cpp/raylib/
├── src/
│   ├── logic/                  # Zero <raylib.h> or OpenGL dependencies
│   │   ├── world_interface.hpp # Pure IWorldData spatial contract
│   │   ├── temple_data.*       # Port of world/temple_data.py (AABBs, collision, bounds)
│   │   └── player_physics.*    # Port of core/player.py movement, stride & CameraRig math
│   ├── render/                 # Raylib / OpenGL presentation layer
│   │   ├── coord_adapter.hpp   # Left-handed (+Z North) -> Right-handed (-Z North) + FOV adapter
│   │   ├── box_batch.*         # CPU VBO combiner (replaces Entity.combine) + GLSL 330 lit shader
│   │   └── temple_renderer.*   # Port of world/temple_scene.py + articulated explorer meshes
│   └── main.cpp                # Window loop, input polling, and HUD overlay
└── tests/
    └── test_logic_headless.cpp # Compiler-verified headless test of src/logic/
```

### Key Takeaways from the Port

1. **Pure data & collision modules translated 1:1:** `TempleWorldData` and extracted `ExplorerPhysics` / `CameraRigLogic` ported directly to C++17 value types without altering any gameplay constants, acceleration curves, or indoor ceiling/wall camera clamping.
2. **Single-point coordinate handedness boundary:** Keeping `src/logic/` in Mesa's logical frame (`+X` East, `+Y` Up, `+Z` North) allowed the entire Panda3D-to-OpenGL handedness change (`z -> -z` and right-hand angle negation) to live inside the 45-line `coord_adapter.hpp`.
3. **Engine conveniences replaced explicitly:** Ursina's `bucket.combine()` and hierarchical `Entity` limb pivots mapped to a ~140-line `BoxBatchBuilder` (2 static GPU VBO draw calls for all ~450 temple & stained-glass boxes) plus explicit `raymath` transform chains for the explorer's swinging arms and legs.
4. **Shader lighting parity:** Porting the half-wrap diffuse equation (`amb * 0.55 + sun * (0.40 + 0.60 * NdotL)`) from `world/atmosphere.py` into a compact GLSL 330 shader preserved the exact limestone, oak, and stained-glass palette.
