# Mesa Adventure — December 2026 full C++17 / raylib port

A complete, playable native port of *Mesa Adventure*, based on `mesa-adventure` at the state documented by
`mesa-adventure-docs@861fed6`. Earlier passes (`../crownwatch-temple-poc`, `../pinecrest-inn-poc`) each ported one
building by hand. This build ports **the whole game**: the overworld, its 13 biomes, every interior and tomb,
monsters, combat, spells, items, professions, merchants, mercenaries, the UI and saving.

The main lesson from the earlier passes was that the Python game already splits logic from presentation. So this
port does not re-type any geometry or data tables by hand. Both are **extracted from the running Python game** by two
offline tools, and C++ only re-implements behaviour.

```text
              mesa-adventure (Python 3 / Ursina)                     dec-2026-build (C++17 / raylib 6.2)
 ┌────────────────────────────────────────────────┐        ┌──────────────────────────────────────────────────┐
 │ catalogs, constants, spawns, terrain functions │─export─▶ data/game/*.json, terrain.bin, interior_*.bin    │
 │ real scene builders (props, rooms, rigs)       │─bake──▶ data/art/*.msb + rigs.json + art_meta.json     │
 │ core/* formulas, random.Random                 │─golden▶ data/golden/golden.json                         │
 └────────────────────────────────────────────────┘        │ src/core   engine-free rules + simulation (no GL) │
                                                           │ src/render raylib: bundles, rigs, GLSL 330 shader │
                                                           │ src/ui     immediate-mode HUD + all panels        │
                                                           │ src/app    window, input → Game::update → draw    │
                                                           │ tests      headless parity + gameplay tests       │
                                                           └──────────────────────────────────────────────────┘
```

## Build, test, run

From this folder, in PowerShell (the scripts download a portable w64devkit GCC and raylib 6.2 into `../.toolchain`
the first time, and reuse them after that):

```powershell
.\build.ps1 -Test        # builds the core with no raylib, runs tests/test_core.cpp (4,248 checks), then builds the game
.\build.ps1 -Run         # builds and runs build\mesa_adventure.exe
.\build.ps1 -Smoke       # scripted tour of every zone kind; writes build\smoke_*.png and a save/load check
```

`build.cmd` passes its arguments to `build.ps1`. The game reads `data/` relative to the working directory.
`--data <dir>` and `--art <dir>` override the paths.

### Regenerating the data (optional; `data/` is checked in so the game builds without Python)

Run these from the `mesa-adventure` repository root, with its virtual environment:

```powershell
.venv\Scripts\python.exe ..\mesa-adventure-docs\refactor\cpp\raylib\dec-2026-build\tools\export_data.py
```

```powershell
.venv\Scripts\python.exe ..\mesa-adventure-docs\refactor\cpp\raylib\dec-2026-build\tools\bake_art.py
```

```powershell
.venv\Scripts\python.exe ..\mesa-adventure-docs\refactor\cpp\raylib\dec-2026-build\tools\bake_ui.py
```

```powershell
.venv\Scripts\python.exe ..\mesa-adventure-docs\refactor\cpp\raylib\dec-2026-build\tools\golden.py
```

| Tool | What it does |
| :--- | :--- |
| `tools/export_data.py` | Imports the real catalogs and constants and writes JSON: items with their requirements and 48 pre-rolled variants each, 67 monsters with their class attributes, 42 spells, professions, NPCs and wanderers, every overworld spawn, collider and portal, and the tables from `core/*`. It also samples the vectorised terrain functions into `terrain.bin` (512² height and water grids, 256² biome grid) and each interior's floor and collision fields into `interior_*.bin`. `--only items,monsters` re-exports a subset. |
| `tools/bake_art.py` + `mesa_shim.py` + `geom.py` | Runs the game's **own** scene builders under a headless Ursina/Panda3D shim. The shim records every `Entity` (model, colour, transform, parent) without opening a window. The baker then flattens the recorded entities into deflate-compressed `.msb` vertex bundles: the overworld (terrain and water chunks, batched props), 6 interiors, 32 tomb layouts (8 themes × 4 seeds), and 638 rigs in `rigs.json`: 135 animated characters (node hierarchies with baked idle, walk, attack, cast and KO clips), 32 gathering nodes, 111 held weapons and 20 shields (`build_held_*_parts`), and 372 Catch Book specimens (`create_fish/mineral/herb/dish_entity`, each normal, shiny and silhouette). `--only rigs` re-bakes just these. |
| `tools/bake_ui.py` | Captures the original UI art so the port draws the same pictures: 1,214 item icons and the 4 Character-window tab icons as flat shape lists (`ui_shapes.json`), and the overworld map texture with its biome centres (`minimap_256.rgba`, `map_meta.json`). The UI font is the original's `VeraMono.ttf`. |
| `tools/golden.py` | Writes reference values computed by the Python game. `test_core.cpp` asserts the C++ reproduces them. |
| `tools/msb_info.py` | Prints a summary of the meshes in a bundle. |

## Controls

The controls are the original's, key for key: `src/ui/ui.cpp` `Ui::handle_key` follows `main.py` `input()` in the
same order (exit confirmation, KO, chat line, cooking, inventory, merchant dialog, shop, Esc chain, then the hotkeys),
and the in-game help (H) is the original's text verbatim.

| Key | Action |
| :--- | :--- |
| W / A / S / D, Shift, Space | Walk relative to the camera, sprint, jump (or reel in a fish) |
| Left mouse / J | Attack with the equipped weapon (draws a sheathed weapon) |
| Right mouse tap / hold | Tap: cast the equipped staff's or charged item's spell. Hold: orbit the camera and raise a shield |
| Q / E, Left / Right, Up / Down | Rotate and tilt the camera (Left / Right also spin the Catch Book specimen) |
| + / - / mouse wheel | Zoom |
| Z | Sheath or draw the weapon |
| F | Interact: talk, trade, fish, mine, gather, cook at a campfire, enter or leave a dungeon |
| B | Pitch an Explorer Camp, or pack up your camp when standing next to it |
| M / Tab | Cycle the map: full map, then minimap, then off (tombs: full map) |
| C | Catch Book (1–4 tabs, Up / Down browse, Tab shiny or masterwork) |
| I | Character window: Inventory, Equipment, Stats and Quests tabs (click, drag, double-click, shift-click split) |
| O | Mercenary panel |
| Y / G | Wave to nearby explorers / cycle the chat panel size |
| Enter, K | Type in chat (`/wave`, `/sit`, `/dance`, `/bow`, `/cheer`), cycle chat tabs |
| V | Re-frame the camera |
| U | Fast-travel picker (click, or Up / Down and Enter) |
| N / T | Cycle sky preset / day-night clock speed |
| X | Toggle enemy health bars |
| P | Save a PNG screenshot to `screenshots/` |
| H / ? | Controls overlay |
| F1 | Hide the HUD |
| F5 | Save (the original's git-pull updater has no equivalent in a compiled build) |
| Esc | Close the top overlay, or ask to save and quit |

The game autosaves to `save/mesa_save.json` on exit and loads it on start.

## Source map

| Path | Lines | Contents |
| :--- | ---: | :--- |
| `src/core/json.*` | 414 | An ordered JSON DOM with a parser and writer. It has no dependencies, so the core needs none. |
| `src/core/pyrandom.*` | 163 | A bit-exact CPython `random.Random` (MT19937, `init_by_array` seeding, `_randbelow`, `choice`, `shuffle`, `choices`). Golden-tested. |
| `src/core/rules.*` | 682 | Ports of `core/leveling` (XP table, monster XP scaling), `core/stats` (allocation curves, `StatAccumulator`), `core/economy`, `core/elements` (affinities, elemental edges), `core/blocking`, and `core/currency`. |
| `src/core/world.*` | 752 | `IWorld`, `TerrainGrid`, `OverworldWorld` (colliders, bridges, portals, fast travel, campfires), `InteriorWorld` (sampled floors, walls and camera bounds), and the tomb rooms (`TombRoomWorld` with doors, pillars, the tide, and the return portal). |
| `src/core/player.*` | 405 | `Explorer` physics (slopes, water wading, jumps, sprint, emotes, pivot poses) and the isometric `CameraRig`, with indoor camera bounds and room-entry framing. Carried over from the earlier passes. |
| `src/core/items.*` | 923 | `InventoryItem`, requirements, `ItemDB`, `InventoryBag` and `Inventory`: equip rules (two-handed versus off-hand, dual wield, paper-doll slots, requirement gating), ammo, staff charges, and stat computation. |
| `src/core/spells.*` | 452 | `SpellDB` and `cast_spell`: projectiles, homing decay, hazards and novas, chained beams, summons, wards, buffs, debuffs, time stop, and `SpellSlot` and `PlayerEffects`. |
| `src/core/monsters.*` | 646 | `MonsterDB` and `Monster` with six AI archetypes, statuses, fleeing, knockback, death, summon lifetime, and ally follow formations. |
| `src/core/game*` | 2,798 | `Game`, the whole simulation: zoning, combat resolution, loot, KO and respawn, regeneration, professions, shops, slot cooking, mercenaries, the day clock, camps, sheathing, chat channels and saves. Driven only by `InputFrame`. `game_actions.cpp` holds the hotkey actions with the original's messages. |
| `src/render/*` | 1,205 | `Bundle` (MSB → raylib meshes, flat normals, opaque and transparent split), the rig animator, a GLSL 330 shader (sun and ambient lighting matching Ursina's, fog, water waves, ground noise, tint flashes, indoor cut-away), and `scene.cpp`, which draws a `Game`, including held weapons and shields at the original's pivots and pitched camps. |
| `src/ui/*` | 2,850 | `ugui` draws in Ursina's UI units (y from -0.5 to 0.5, text scale as em) so every panel uses the original's positions, sizes and colours. `ui.cpp` is the key dispatcher and the HUD (HP bar, buffs, chat panel with All, Dialogue and Combat tabs, toasts, nameplates, help, fast travel, exit confirmation, KO). `ui_panels.cpp` holds the Character window, merchant dialog and shop, cooking, Catch Book, maps and the mercenary panel. |
| `src/app/main.cpp` | 282 | The window and the loop: raylib events → Ursina key names → `Ui::handle_key`, held keys → `InputFrame` → `Game::update` → world → UI. Also the `--smoke` tour. |
| `tests/test_core.cpp` | 421 | Headless tests. They link no raylib. |

The C++ is about 12,000 lines (`src/` and `tests/`); the Python tools are about 2,550 lines.

## Verification

`.\build.ps1 -Test` runs 16 suites and 4,248 checks, compiled without raylib or OpenGL:

* **Golden parity with Python:** the XP table and monster XP scaling; item values, vendor buy and sell prices,
  staff recharge cost and currency formatting; elemental affinities and block chance; CPython `random` streams for
  six seeds; and terrain at 400 random off-grid points. Terrain error is 0.021 mean and 0.28 worst case, with 99.2%
  biome agreement and 100% water agreement.
* **Data integrity:** every spawn references a known species, every recipe produces a known item, and every
  offensive spell produces effects. All 32 tomb layouts have mirrored doors, every room is reachable, and there is
  an exit to the overworld. All six interiors load with a ground floor and camera bounds.
* **Gameplay, driven through `Game::update`:**
  * equip rules, requirement gating and consumables
  * a melee duel to the kill, with XP awarded
  * a wolf pack knocking out an idle player, then respawning
  * staff projectile combat
  * tomb door sealing and unsealing, and the way back
  * walking through every overworld portal
  * every shop's stock, buying and selling, and hiring a mercenary
  * herb gathering with profession XP
  * a save and load round trip

`.\build.ps1 -Smoke` walks the valley, enters a tomb and its next room, the tavern, the library and the temple,
opens the Character window tabs, full map, minimap, Catch Book, fast travel, help and exit confirmation through the
same key dispatcher a player uses, then fights a goblin camp. It saves screenshots of each step and checks that a
save loads back. A frame takes about 3 ms on the development machine. The UI screenshots were compared against
captures of the Python game at the same resolution.

## Fidelity notes and deliberate trade-offs

What is exact: catalogs, stats, formulas, spawn tables and all baked geometry (taken from the Python game, not
re-typed); the random number streams; the item equip rules; the XP and economy curves; and damage resolution order.
The melee arc and reach, phase and miss chances, shield blocks, glancing dodges, magic resist, wards, knockback,
smite and decay all match.

Simplifications, each chosen to keep the port data-driven instead of hand-copying special cases:

1. **Tombs use pre-baked seeds.** Python generates a new dungeon on every visit. The baker records 4 seeds for each
   of the 8 themes, and the port picks one at random on entry. Adding seeds is a single loop bound in `bake_art.py`.
2. **Tomb puzzles are simplified.** Glyph locks, rolling boulders, pressure plates and mirror beams become a
   mechanism you activate with F at the room's centre. Doors still follow Python's seal rule: a door is sealed if
   its target is unvisited and the room is unsolved.
3. **Item affixes are pre-rolled.** Each rollable item has 48 variants generated by the real roll code at export
   time. A drop or a shop slot picks one of them; affixes are not rolled live.
4. **Bespoke monster AI is mapped to archetypes.** 44 species use the generic Python AI, which is ported exactly
   (melee, kiting caster, chasing caster, support, critter, static). The 23 species that override `update_ai` are
   mapped to the closest archetype: ghost, mage, acolyte, hierophant, the imps, seer, overseer, both tesseracts,
   machine elf, mushroom, both ogres, sea hag, keep sapper, banner shaman, dread skull, candelabra wraith, sconce
   crawler, seaweed, Sara the cat and the loot chest. Their stats, spells, phase and miss chances, and elemental
   affinities still come from the data.
5. **Professions are simplified.** Fishing is cast, wait for a bite, then F within the bite window (there is no
   reeling minigame). Mining and herbalism timings are approximate. Species tables, rarity weights, shiny chances,
   level scaling and profession XP all match Python.
6. **Some background systems are not ported.** These are the living market sim (`core/market.py`), so vendor prices
   use a market multiplier of 1.0; quests (the Quests tab shows the original's empty state); MMO party behaviour
   beyond waypoint walks and per-biome idle chat in the chat panel; the Wiki exporter; and mercenary outfitting (the
   O panel shows the mercenary's level and health only).
7. **Visuals are static where Python animated them.** Flames, clouds and particles are baked as static meshes.
   Water waves, ground noise, a day and night cycle (one game hour per real minute) and a cut-away that hides upper
   storeys and walls between the camera and the player are done in the shader.
8. **Saves use a JSON format of this port's own.** It is not compatible with Python save files.
9. **A few UI pictures are flat.** The Catch Book's display board is drawn in 2D behind the real 3D specimen, and it
   does not sway with it; the fish tail does not wag; shiny sparkles are not drawn. The camp is a simple tent and
   fire rather than the original's full camp model.

## Lessons from this pass

* **Extract data, don't re-type it.** Running the real scene builders under a 680-line headless shim produced all
  135 rigs and every room with no transcription errors. This was the largest time sink in the earlier passes.
* **Use one `InputFrame` → `Game::update` boundary.** It lets the same simulation run inside the window, in the
  `--smoke` tour and in the headless tests. Every gameplay test above is a script of input frames.
* **Bit-exact `random.Random` pays off.** With it, golden tests can compare whole sequences instead of
  distributions.
* **Watch for engine-level gotchas.** These cost real time:
  * A 2-D sky gradient skips raylib's `ClearBackground`, which also clears the depth buffer, so the terrain
    disappeared.
  * Interior spawns must probe the floor from just above the ground storey, not from the sky; the tavern
    otherwise spawned the player on its roof.
  * PowerShell unrolls a one-element array returned from a function, which broke the link step.
  * The headless shim answered every unknown attribute, including private ones such as `_guard_base_pos`. That
    collapsed the explorer's left-arm pivot and left the hand hanging below the body. Unknown names that start with
    `_` now raise `AttributeError`, as on a real `Entity`.
  * Ursina's text scale is the em size; raylib sizes fonts by ascent minus descent (1.164 em for VeraMono) and keeps
    glyph advances as whole pixels, which made text up to 20% narrower. Text is now laid out with the exact
    fractional monospace advance.
  * raylib applies `rlDisableBackfaceCulling` at once but draws batched triangles later, so 2-D triangles (the map
    arrow) were culled unless the batch is flushed before culling is re-enabled.
* **Parity needs the original's screens side by side.** The first pass reproduced the systems but invented its own
  key map and windows. Capturing reference screenshots of the Python game and reading `main.py`'s input handler in
  order was what made the controls and panels match.
