# Pinecrest Inn — C++17 + raylib Two-Story POC

Standalone native **C++17 + raylib** port of **The Pinecrest Inn** (`world/tavern_data.py` & `world/tavern_scene.py`), the two-story Alpine Valley traveler's tavern in *Mesa-Adventure*.

Includes both walkable stories, the 14-step West timber staircase, the under-stairs darts corridor props, the tabletop green-felt dice tray, all 6 upstairs guest rooms (Rooms 101–106) with distinct recessed exterior window dioramas, pub wall curiosities/paintings, 9 static placeholder townsfolk/guests, and **Sara** the tortoiseshell inn cat.

## Build & Run (Windows x64)

No pre-installed compiler is required — on first run, `build.ps1` downloads a portable C++17 toolchain (`w64devkit` + `raylib 6.2`) into `../.toolchain/` (shared with `crownwatch-temple-poc`).

```powershell
# Compile and launch The Pinecrest Inn
.\build.cmd -Run

# Run the headless C++17 logic unit test (compiled without raylib/OpenGL) + build binary
.\build.cmd -Test
```

## Controls

| Input | Action |
|---|---|
| `W / A / S / D` | Move explorer (walk up the West staircase to Floor 2 and into all 6 rooms) |
| `Shift` | Sprint |
| `Space` | Jump |
| `Q / E`, `Arrow Keys`, or `Right-Mouse Drag` | Orbit camera |
| `Mouse Wheel` | Zoom in / out |
| `V` or `C` | Cycle camera (`3RD-PERSON` → `1ST-PERSON` → `ISOMETRIC`) |
| `F` | Quick-hop between Floor 1 entrance and Floor 2 stair gallery |
| `N` | Toggle floating occupant nameplates |
| `T` | Toggle Daytime (`14:00`) / Night (`22:00`) lighting |
| `R` | Reset explorer to Floor 1 entrance |
| `F12` | Save screenshot (`pinecrest_inn_poc_capture.png`) |
