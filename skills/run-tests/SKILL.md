---
name: run-tests
description: >-
  Token-conserving test execution guide for mesa-adventure: running split
  per-subsystem test modules (-q -f -b), Wiki export synchronization, AST/count
  guard tests, and the full pre-PR verification pipeline (test_mesa.py +
  offscreen OpenGL test_smoke.py) before running prm.
---

# Running Tests in `mesa-adventure`

`mesa-adventure` uses Python 3.11's built-in `unittest` inside `.venv` (`pytest` is **not** installed). Always run commands from `c:\Users\sysop\.gemini\antigravity-ide\mesa-adventure` on Windows PowerShell 5.1 (`;`, never `&&`).

## 1. Fast Subsystem Tests During Iteration (~0.2–0.7s, 3-line output)
Unit tests are split across modular subsystem modules (`tests/test_*.py`), with `tests/test_mesa.py` auto-discovering every headless suite (excluding `*_smoke.py`) via `load_tests` (**515** tests total). During edit loops, open and run **only** the subsystem module you touched (plus `-k <pattern>` if narrowing to one method, and `-k undefined_names` for a `<0.4s` repo-wide AST symbol check):

```powershell
cd c:\Users\sysop\.gemini\antigravity-ide\mesa-adventure
.venv\Scripts\python.exe -m unittest -q -f -b tests/test_<subsystem>.py
.venv\Scripts\python.exe -m unittest -q -f -b -k undefined_names tests/test_living_world_tooling.py
```

### Subsystem Test Module Map (`tests/`)
| Module | Scope & Key Guard Tests |
| :--- | :--- |
| `tests/test_world_biomes.py` | 14-biome Gaussian blending, bridges, day/night sky, camps & decay, camera, landmarks, Bell-Shrine world links |
| `tests/test_dungeons_interiors.py` | All 9 roguelike 25-room dungeons, door barriers, Pinecrest Inn minigames/2g 50s stash, Library, Temple, Fortress |
| `tests/test_monsters_companions.py` | Monster/critter families, `test_all_monsters_smoke_tick_unengaged_and_engaged`, flee, mounts, mercenaries & 3D gear |
| `tests/test_combat_spells.py` | Weapons, staves & charges, `SpellRank`/casters, restoratives, summons, Entropic Decay, Time Stop & Unwind |
| `tests/test_items_economy.py` | Inventory/stack-split, currency, Faire shops, armor/trinket/magic rolls, 4-stat sheet, `test_all_item_3d_models_are_connected`, no-real-countries |
| `tests/test_professions.py` | Fishing, Mining, Herbalism, global specimen ID uniqueness, shiny variants, node regrowth, `assets/monsters/visuals` nameplate check |
| `tests/test_living_world_tooling.py` | MMO sim, procedural dialogue, emergence/pulses/history, chat UI/slash commands, Wiki palettes, `test_no_undefined_names_across_codebase` |
| `tests/test_mesa.py` | Auto-discovering headless aggregator importing all `test_*.py` modules except `*_smoke.py` (`515` tests total) |
| `tests/test_smoke.py` | Unified ~15–23s off-screen OpenGL Ursina `MesaUrsinaApp` runner auto-discovering all 6 `*_smoke.py` suites in one shared app instance |

## 2. Pre-PR Verification Pipeline (Required Before `prm`)
Run these steps in order before committing and opening a pull request for `mesa-adventure` (skip Python tests only for `mesa-adventure-docs`-only PRs):

1. **Rebuild Wiki Data (if monsters, spells, biomes, items, professions, or 3D models changed):**
   ```powershell
   cd c:\Users\sysop\.gemini\antigravity-ide\mesa-adventure; .venv\Scripts\python.exe -m wiki.export
   ```
   *Why:* Headless tests validate `wiki/data.json` parity, palette uniqueness (`test_paint_color_enum_and_wiki_palettes`), catalog counts, and connected 3D item meshes (`test_all_item_3d_models_are_connected`).

2. **Full Headless Unit & Static-Analysis Suite (~4.5s):**
   ```powershell
   cd c:\Users\sysop\.gemini\antigravity-ide\mesa-adventure; .venv\Scripts\python.exe -m unittest -q -b tests/test_mesa.py
   ```
   *What it verifies:* Runs all headless subsystem suites (515 tests), including repo-wide AST undefined-name checks across `main.py`, `core/`, `world/`, `assets/`, `ui/`, `wiki/`, and `tests/`.

3. **Off-Screen OpenGL Ursina Startup & Rendering Smoke Suite (~15–23s):**
   ```powershell
   cd c:\Users\sysop\.gemini\antigravity-ide\mesa-adventure; .venv\Scripts\python.exe -m unittest -q -b tests/test_smoke.py
   ```
   *What it verifies:* Boots real `Ursina(window_type="offscreen")` and `MesaUrsinaApp` to catch Panda3D/Ursina entity, shader, color, parenting, and input bugs across the overworld, all 5 Faire vendor shops + Ctrl-Compare tooltips, 3D staff/sword viewmodels, roguelike dungeons, Bell-Shrine 20s elevator + Desecrated Fane, Astral Realm Time Stop/Unwind, and Exit modal.

4. **Off-Screen UI Modal Probe (when adding/editing a UI modal not exercised by `test_smoke.py`):**
   Exercise `.show()` / `.refresh()` / `.close()` in a brief off-screen Ursina one-liner (or extend `tests/test_smoke.py`) to verify `color.rgba32(...)` and `_ui_layer(...)` execute cleanly.
