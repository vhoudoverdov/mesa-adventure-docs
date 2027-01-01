---
name: run-tests
description: >-
  Token-conserving test execution guide for mesa-adventure: running split
  per-subsystem test modules (-q -f -b), Wiki export synchronization, AST/count
  guard tests, and the full pre-PR verification pipeline (test_mesa.py +
  offscreen OpenGL test_smoke.py) before running prm.
---

# Running Tests in `mesa-adventure`

`mesa-adventure` uses the built-in `unittest` inside `.venv` (`pytest` is **not** installed). Run commands from the repo root on Windows PowerShell 5.1 (`;`, never `&&`).

## 1. Subsystem Tests During Iteration
Unit tests are one module per subsystem (`tests/test_*.py`). During edit loops, run **only** the module you touched (add `-k <pattern>` to narrow to one method):

```powershell
.venv\Scripts\python.exe -m unittest -q -f -b tests/test_<subsystem>.py
.venv\Scripts\python.exe -m unittest -q -f -b -k undefined_names tests/test_living_world_tooling.py
```

The second command is the repo-wide AST undefined-name check. Module names follow their subsystem (`Get-ChildItem tests\test_*.py`); the broad ones are `test_world_biomes`, `test_dungeons_interiors`, `test_monsters_companions`, `test_combat_spells`, `test_items_economy`, `test_professions` and `test_living_world_tooling`.

## 2. Pre-PR Verification Pipeline (Required Before `prm`)
Run these in order (skip for `mesa-adventure-docs`-only PRs):

1. **Rebuild Wiki data & run mechanics QA** if monsters, spells, biomes, items, professions, recipes, zones, or 3D models changed. Headless tests check `wiki/data.json` parity, palettes, counts, and connected 3D item meshes, so a stale export gives false results:
   ```powershell
   .venv\Scripts\python.exe -m wiki.export
   .venv\Scripts\python.exe tools\qa\run_all.py
   ```
2. **Full headless suite** (about 1.5 minutes). `tests/test_mesa.py` auto-discovers every `test_*.py` except `*smoke.py`; pass it as a path, because under `unittest discover` it adds nothing:
   ```powershell
   .venv\Scripts\python.exe -m unittest -q -b tests/test_mesa.py
   ```
3. **Off-screen OpenGL smoke suite.** `tests/test_smoke.py` boots a real `MesaUrsinaApp` and also runs every `tests/test_*_smoke.py` in the same app instance, except `test_story_quests_smoke.py` (run that one by itself after quest changes). CI runs only the headless suite, so this step is the only render check:
   ```powershell
   .venv\Scripts\python.exe -m unittest -q -b tests/test_smoke.py
   ```
4. **UI modal probe** when you add or edit a modal the smoke suite does not exercise: call `.show()` / `.refresh()` / `.close()` in an off-screen Ursina snippet, or extend `tests/test_smoke.py`.
