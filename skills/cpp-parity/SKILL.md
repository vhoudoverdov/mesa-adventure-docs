---
name: cpp-parity
description: >-
  Bring the native C++17/raylib port (mesa-adventure-cpp) back to parity with
  the Python game (mesa-adventure) after new features land there. One way only,
  Python to C++; features listed in CPP_ONLY.md are kept as they are. Find the
  baseline, regenerate tables and goldens, hand-port logic, wire app/UI/VFX,
  verify, then sync mesa-adventure-cpp-docs and its diagrams. Use when the user
  asks to port, sync or catch up the C++ version with Python.
---

# `cpp-parity` — Catch the C++ Port Up with Python

Python is the source of truth for everything except the entries in `mesa-adventure-cpp/CPP_ONLY.md`. Only touch `mesa-adventure-cpp` when the user asks for it by name. Read `mesa-adventure/AGENTS.md` and `mesa-adventure-cpp-docs/AGENTS.md` first, then only the chapters you need.

**Parity state:** ported through Python `5a201db` (#559, 2026-12-30), C++ `2a7a0ba`. **Update this line at the end of every run**; it is the next run's baseline.

## C++-only features
Parity means everything in Python is also in C++, **not** that the two are identical. `mesa-adventure-cpp/CPP_ONLY.md` lists the intended differences. Read it before scoping.
- Port one way, Python → C++. Never remove, "correct" or port back a listed feature, and don't report it as a gap.
- If a Python change overlaps with an entry (Python gets visible fog, say), stop on that item and ask the user how the two should fit together. Port the rest meanwhile.
- A difference that is *not* listed is a porting bug. Fix it, or ask if it looks deliberate; add an entry only when the user accepts it.
- This job adds no C++-only features of its own.

## 1. Scope the gap
1. `git status` in all four repos. Port **committed Python HEAD only**. Uncommitted edits (in any repo) that you did not make belong to someone else: leave them alone and tell the user they are not ported.
2. List the work from the baseline above:
   ```powershell
   git -C ..\mesa-adventure log --oneline <baseline>..HEAD
   git -C ..\mesa-adventure diff --stat <baseline> HEAD -- . ":!tests" ":!wiki"
   ```
   If the baseline is unknown, export candidate commits to a scratch folder (`git archive`), run an emitter against each, and pick the commit whose output matches the checked-in `gen_*.cpp`.
3. Read the **net diff per file**, not each PR in turn. Later PRs often rework earlier ones (outposts changed in three consecutive PRs).
4. Sort every change into: data table, headless rule/simulation, save field, app wiring, UI, 3D/VFX, not applicable (wiki export, Ursina-only fixes), overlaps with `CPP_ONLY.md` (ask).

## 2. Regenerate before you hand-write
```powershell
cd ..\mesa-adventure-cpp
$env:PYTHONHASHSEED = "0"
..\mesa-adventure\.venv\Scripts\python.exe tools\codegen\emit_m2_catalogs.py   # one emitter per table family
..\mesa-adventure\.venv\Scripts\python.exe tools\parity\dump_m7_golden.py      # matching golden fixture
```
Then run the tests. **The failing goldens are your to-do list.**
- First run an emitter on the *old* baseline and confirm it reproduces the checked-in file. If it doesn't, someone corrected the table by hand: move the correction into the emitter, or it is lost.
- Diff every regenerated file. Unrelated churn means set ordering (`PYTHONHASHSEED`) or a date-dependent value.
- New tuning numbers go into a small generated spec table (e.g. `kPodMorphs`), not literals in the logic.
- Box-built visuals: generate them too (`emit_frontier_visuals.py` runs the Python builders). Translating hundreds of boxes by hand is slow and wrong.
- The emitters import the **working tree**. If Python has uncommitted edits, point them at a `git archive` export of HEAD.

## 3. Port the logic, core first
Order: `src/core` rules and sims → save/load → `emergence_manager` → `main.cpp` wiring → UI → rigs and VFX.
- **Hard rules:** no raylib or `<windows.h>` in `src/core/**`; C++17 only (no `std::erase_if`, no designated initialisers); `crc32_utf8` / `PyRandom`, never `std::hash`; `Monster::alive()` is read-only; lazy items stay out of `item_catalog_ids()`; +Z North flips only in `render/coord_adapter.hpp`; emergence sims never toast.
- **Same seed, same draws.** Keep the order and number of RNG calls identical, including short-circuits (`a and rng.random() < p`) and iteration order. Python dicts keep insertion order; `std::map` sorts, so use `OrderedMap` wherever a loop draws rolls.
- **Python details that bite:** `round()` is banker's rounding (`py_round`); `str.capitalize()` lowercases the rest; `//` and `%` floor for negatives; `sorted` is stable (`std::stable_sort`); `random.sample` draws differently for large lists (`PyRandom::sample` handles it).
- **Port what Python does, not what it seems to intend.** `getattr(x, "y", default)` and `hasattr` guards often hide dead code. Run the line in Python before porting it; keep the behaviour and report the bug to the user rather than fixing it in one version only.
- The C++ combat layer is structured differently. Map behaviour to its branches; don't transliterate line by line.
- A finished core feature is not a playable one. Trace each new input, prompt, menu entry, save field and draw call through `main.cpp`. A field nobody sets compiles fine and does nothing.
- Never keep a pointer into a list the game may rebuild (monsters, explorers); look up by id each step.

## 4. Prove it
| Check | Catches |
| :--- | :--- |
| New `tools/parity/dump_mNN_golden.py` + `tests/test_core_mNN.cpp`: hour-by-hour traces of seeded sims, several seeds, hundreds of hours | The exact hour where the RNG order diverges |
| `.\build.ps1 -Test -Filter "mNN"` while working; `.\build.ps1 -Test -QA -Smoke` at the end | Regressions, money loops, walls, dead ends |
| `tools\parity\compare_emergence.py` (~40 s, 12 worlds) | Sims that each match but drift when coupled |
| `mesa_adventure.exe --smoke --time 23.5 --smoke-shots build\shots`, then **look at the PNGs** | Missing, hidden or misplaced visuals no test sees |

- A smoke stop that silently does nothing still passes. Assert that the action happened (did the player arrive?) and look at its PNG; this is how a dead Far Shore voyage went unnoticed.
- Add a smoke stop for every new visual or screen. The tour advances the clock 12 h, so `23.5` gives daylight; check the camera isn't behind a roof.
- Compare a screenshot with the Python game when unsure about a look, with "Enhanced visuals" (`[F3]`) off. Differences listed in `CPP_ONLY.md` are expected.
- New content can trip a QA audit on purpose (a buff meant to survive zoning). Exempt that one id with a reason; never loosen the audit.
- Colliders added by a scene are not in the base-`WorldData` golden; test them separately.

## 5. Sync the docs, after the code is final
`mesa-adventure-cpp-docs` treats the C++ repo as read-only. Follow its `skills/docupdate`, plus:
```powershell
cd ..\mesa-adventure-cpp-docs
..\mesa-adventure\.venv\Scripts\python.exe tools\check_drift.py
..\mesa-adventure\.venv\Scripts\python.exe tools\generate_diagrams.py --refresh-report
```
- Update the chapters, `README.md`, and in `AGENTS.md` the counts and the file-to-chapter table (new files must be listed).
- `check_drift.py` only compares a few counts. Also search for old numbers in prose and in `generate_diagrams.py`, whose box texts are hand-written.
- Charts must come from measured data (`diagrams/emergence/emergence-report.json`), never invented curves. Open the SVGs in a browser and look for overlapping text.
- The baseline SHA and diagram stamps can only advance once the C++ work is committed. Commit C++ first, then update the SHA, regenerate and commit the docs.
- Ship with the `prm` skill in `mesa-adventure-cpp-docs/skills/`: C++ repo first, handbook second.
- `mesa-adventure-docs` (the Python handbook) is not part of this job.

## 6. Working tips
- PowerShell 5.1 shows a native program's stderr as an error even on success. Judge `build.ps1` by its exit code and the `0 failures` lines.
- Many small edits to large files: use a script that does exact replacements and stops unless each anchor matches exactly once.
- Build, tests, QA and smoke are independent once compiled; run them in parallel.
- Don't edit `gen_*.cpp` by hand.

## Definition of done
- [ ] Every commit since the baseline is ported or listed as not applicable, with the reason
- [ ] Every `CPP_ONLY.md` entry still works, and overlaps with Python changes were put to the user
- [ ] Tests, QA and smoke pass; `compare_emergence.py` says `PARITY OK`; screenshots checked
- [ ] C++ `README.md` and handbook updated; diagrams regenerated and viewed; `check_drift.py` clean
- [ ] **Parity state** line above advanced, in this file and its copy in `mesa-adventure-cpp-docs/skills/cpp-parity/`
- [ ] User told about: Python bugs kept as they are, known gaps, unported uncommitted work, what is not committed
