# `mesa-adventure-docs` Agent Guide

Instructions for keeping the **`mesa-adventure-docs`** developer handbook synchronized with the sibling game repository (`../mesa-adventure`).

This handbook exists so a human developer can open `mesa-adventure` in any standard editor (VS Code, Vim, PyCharm) **with zero AI assistance**, understand every atomic concept, taxonomy, schema field, and engine invariant, and manually extend the game via copy-pasteable cookbooks.

---

## 1. Repository Boundaries & Sync Policy

- **Ad-Hoc Updates Only:** Do **not** proactively edit `mesa-adventure-docs` during routine `mesa-adventure` feature work. Only update this documentation repository when the user explicitly asks to sync or update the docs.
- **Treat `../mesa-adventure` as Read-Only:** Never modify, stage, commit, or revert files inside `../mesa-adventure` while performing a documentation update — the user actively develops there in parallel and may have uncommitted work in progress.
- **Preserve `refactor/` Experiments:** Keep portability prototypes under `refactor/` (e.g., `refactor/cpp/raylib/`) untouched during handbook syncs unless explicitly requested.
- **Ad-Hoc Diagram & Chart Generation (`tools/generate_diagrams.py`):** Do **not** regenerate `diagrams/` on every routine Markdown chapter sync. Refresh them only when explicitly requested or when major architectural boundaries, combat/zone pipelines, or emergent economy baselines change:
  ```powershell
  ..\mesa-adventure\.venv\Scripts\python.exe tools\generate_diagrams.py [--only architecture|emergence|charts] [--run-sims]
  ```
- **Shell Environment:** Windows PowerShell 5.1 — chain commands with `;` (never `&&` or `||`), and always invoke Python via `..\mesa-adventure\.venv\Scripts\python.exe`.

---

## 2. Sync Baseline Tracking ("Changes Since the Last Change")

To ensure incremental updates capture **every** architectural and content change without re-auditing the entire codebase from scratch, this file tracks the exact `../mesa-adventure` commit currently reflected by the handbook.

### Current Handbook Baseline
- **Last Synced `mesa-adventure` Commit:** `1c52bc8` (`PR #437` — *feat: NPC eyes, camp crafting props, themed shop interiors & world polish*, 2026-12-20). Covers PRs `#435`–`#437`: added reusable Windows `--onedir` `.exe` builder (`tools/exe-builder/build_exe.ps1` + `launcher.py`, PR `#435`), pinned `requirements.lock` in CI Headless Unit Tests (PR `#436`), upgraded primitive black-cube eyes to layered sclera/iris/brow visuals across Townsfolk, Jester, Tavern NPCs, Torvald, guards & Castle Royals (`resolve_eye_rgb`), added batched mini Cooking kettle / travel anvil / field alembic stations to player camps (`[F] Use Campfire`), dressed all 4 specialty shop interiors with Faire-inspired props and fixed `forge`/`lodge` cabin door orientation, added textured relief to Cinderstead ruins/wagon (+ 7 smoldering crater fires), Dwarven/Echoing Caverns slabs & Sunken Sun Tomb surrounding rock, added **Navigator Orlan** in Coral Cove `(43, 0, -157)`, registered walkable Crownwatch Castle causeway `BridgeDeck`s, darkened Sunken Bell-Shrine doorway, fixed Forestman's Hideout canopy Z-fighting, and removed Petrified Badlands steam cubes — **515 unit tests, 80 monsters, 48 spells, 425 catalog / 1019 all items, 14 biomes**.
- **Corresponding `mesa-adventure-docs` Commit:** the squash-merge of this sync PR (previous baseline: `a182e28` / PR #434).

> **Rule:** Every time you complete a documentation sync, **update `Last Synced mesa-adventure Commit` above** to the newly documented `HEAD` SHA, PR `#`, date, and summary of `../mesa-adventure` in the same PR.

---

## 3. Incremental Sync Workflow

Follow these steps in order whenever asked to update `mesa-adventure-docs`:

### Step 1 — Compute the Git Delta in `../mesa-adventure`
Run the zero-maintenance drift auditor to compute commits since the baseline SHA above, auto-map changed files to chapters from the table below, diff live catalog/test counts, and check skills mirror parity (strictly read-only on `../mesa-adventure`):

```powershell
..\mesa-adventure\.venv\Scripts\python.exe tools\check_drift.py
```

*(Flags: `--json`, `--no-live-counts`, `--sync-skills`, `--fail-on-drift`.)*

Or inspect the raw git delta manually:

```powershell
$base = "<sha>"   # Replace with the current Last Synced SHA above
git -C ..\mesa-adventure status -sb
git -C ..\mesa-adventure log --oneline "$base..HEAD"
git -C ..\mesa-adventure diff --stat "$base..HEAD"
```

- Document committed `main` architecture by default (check `git status -sb` only for awareness unless the user explicitly asks to document uncommitted changes).
- If the baseline SHA is ever missing or unreachable, fall back to comparing the author timestamp of the last handbook commit (`git log -1 --format="%ai" -- README.md`) against `git -C ..\mesa-adventure log --format="%h %ai %s"`.

### Step 2 — Map Changed Game Files to Handbook Chapters
Use the `diff --stat` output and the matrix below to identify every chapter affected by the delta:

| `../mesa-adventure` Source Paths | Target Doc File(s) | What Must Stay Current |
| :--- | :--- | :--- |
| *Cross-cutting counts, new zones, new CLI flags* | `README.md` | Quick Navigation table summaries, live catalog/test counts, CLI cheat sheet, Golden Architectural Rule |
| `main.py`, `core/player.py`, `core/chat_commands.py`, `core/interactions.py`, `core/zone_manager.py`, `core/ursina_headless_shim.py`, `world/mesh_utils.py` | `01-architecture-and-loop.md` | Directory map, lazy zone build/unload & memory rules, coordinate rules, `MesaUrsinaApp` 60 FPS `update()` flow, zone state machine & transitions, hotkey/slash-command tables, CLI flags, Z-fighting & GPU batching invariants |
| `assets/monsters/*.py` (incl. `mercenary.py`, `visuals/`), `assets/colors.py`, `core/merc_roster.py`, `core/merc_errand.py`, `core/ko_pose.py`, `core/monster_effects.py` | `02-monsters-and-critters.md` | `Monster` ABC parameters/properties (`alive`, `is_player_ally`, `level`/`xp_reward`, slow, shield, `reflects_magic`, `status_slots`), mercenary roster/revive & characteristics, locked chests, 1-level taxonomy (`Undead`, `Beast`, `Humanoid`, `Fiend`, `Ooze`, `Aquatic`, `Critter`, `LootChest`), mercenaries/summons, novel AI hooks, `MONSTER_VISUAL_BUILDERS` 3D rigs, `PaintColor` swatches, manual creation recipes |
| `assets/weapons/*.py`, `assets/magic/*.py`, `assets/combat/*.py`, `core/blocking.py`, `core/elements.py`, `core/player_effects.py`, `core/spell_targeting.py`, `core/status_effects.py`, `core/threat.py`, `core/thrust_pose.py` | `03-weapons-spells-and-combat.md` | `Weapon` hierarchy, grips & dual-wielding, `Shield` block math, `MagicAttack` & `SpellRank` (`Apprentice` → `Wizard`), affliction/summoning/time/ward/restorative spells, `SpellSlot` charges, ranged physical attacks, `PlayerEffectManager`, ally friendly-fire exclusions, regen/grace rules, `CombatController` pipeline |
| `assets/professions/*.py` (incl. `cooking.py`, `alchemy.py`, `forgecraft.py`), `core/inventory.py`, `core/currency.py`, `core/leveling.py`, `core/quests.py` | `04-professions-inventory-and-currency.md` | Character level/XP/stat points, `QuestLog`, Cooking, Alchemy, Forgecraft & Salvage, `ProfessionProgress`, Fishing/Mining/Herbalism specs & sessions, 3D specimen builders, `5×5` bag `Inventory` (`active_bag.slots`, `equipped` flag), `100:1` `Currency`, `ProfessionThoughtBubble`, 4th-profession recipe |
| `world/*.py` (`*_data.py`, `*_scene.py`, `tomb_dungeon.py`, `atmosphere.py`, `*_props.py`, `window_props.py`, `cross_stitch_art.py`, `painted_art.py`, `fog_gate.py`, `tomb_exteriors.py`, `tavern_bar_visuals.py`, `auction_hall_*.py`, `shop_sites.py`, `shop_hall_*.py`), `assets/tavern_bar.py`, `assets/tavern_darts.py`, `assets/tavern_dice.py` | `05-world-biomes-and-interiors.md` | 14-biome heightfield & Gaussian blending, `34u` chunk batching & disk caches, cross-zone weather/atmosphere, 25-room `TombDungeon` themes & room clear rules, peaceful interiors (incl. Auction House & 4 specialty shops) & multi-stage structures (elevators/undercrofts/bar seating), travelling jester stops, interior nameplate cleanup, modular procedural prop & texture libraries |
| `assets/npcs/*.py` (incl. Captain Vane recruiter, `explorer_gear.py`), `core/emergence.py` (Notice Board quests), `core/world_events.py`, `core/blood_moon.py`, `core/ecology.py`, `core/explorer_roster.py`, `core/virtual_explorers.py`, `core/guilds.py`, `core/living_dungeons.py`, `core/astral.py`, `core/weather_fronts.py`, `core/explorer_trade.py`, `core/work_orders.py`, `core/inn_stations.py`, `core/caravans.py`, `core/dialogue_grammar.py`, `core/history.py` | `06-living-world-and-emergence.md` | `WandererProfile` explorers & catalog gear, peer-to-peer trading, `TownsfolkNPC`s, `EmergenceManager` (mental state, pantry, arcs, world pulse, notices, guilds/Moots, living dungeons, astral tides, weather fronts, ecology, work orders/consignment/inn stations/caravans, reusable world events / world bosses, Blood Moon), recursive `#slot#` CFG dialogue & rumors, `WorldHistory` Chronicle |
| `ui/*.py` (Character window, cooking, mercenary, split-stack, `status_icons.py`, `npc_context_menu_ui.py`, `auction_house_ui.py`, `history_book_ui.py`, `modal_manager.py`, `theme.py`, world plates), `core/icon_variants.py`, `core/save_data.py`, `core/updater.py`, `core/ursina_headless_shim.py`, `wiki/export.py`, `tools/sim_economy.py`, `tools/sim_emergent_systems.py`, `tools/sim_combat.py`, `tools/sim_loot_crafting.py`, `tools/sim_emergence_10yr.py`, `tools/fuzz_state_persistence.py`, `tools/profile_3d_scenes.py`, `tools/exe-builder/launcher.py`, `tests/*.py` | `07-ui-persistence-wiki-and-tooling.md` | `camera.ui` draw-bin bands (`ui.theme.ui_layer`), lazy `_ensure_built()` modals & `ModalManager`, dirty-checked `Text`, `PadlockToggleButton` draggable HUD panes, pixel-art 2D status icons, unified NPC context menu, Auction House UI, Chronicle tabs/scrollbar, tooltips & modals, `save.json` schema/migrations, `[F5]`/`[F8]` lifecycle, headless `ShimEntity` 3D Wiki exporter, economy/combat/loot/emergence/fuzzer/3D-profiler diagnostic simulators, two-tier test suite |
| `assets/items/*.py` (incl. `shield_catalog`, `mace_catalog`, `sword_catalog`, `handfoot_catalog`, `cooking_items`, `alchemy_items`), `assets/npcs/vendors.py`, `core/stats.py`, `core/item_requirements.py`, `core/item_sets.py`, `core/economy.py`, `core/market.py`, `core/item_market.py`, `core/auction_house.py`, `ui/merchant_shop_ui.py` | `08-items-randomization-and-economy.md` | `Item` subclasses & catalog breakdown, `ItemRarity` (`Common` → `Sacred`), Diablo-style stat/affix/spell rolling (`rolls.py`), 4-stat character sheet (`Strength`, `Dexterity`, `Magic`, `Vitality`), innate perks, vendor profiles & per-vendor pricing, living market & Treasure Ledger, Crownwatch Auction House, vendor bartering & recharging, 3D tomb floor loot |

**When to create a new chapter (`09-<topic>.md`):** Only split out a new numbered chapter when an entirely new top-level domain lands (as `08-items-randomization-and-economy.md` did for the RPG economy & stat engine). Otherwise, expand the existing `01`–`08` chapters and update `README.md` navigation.

### Step 3 — Read Actual Source Definitions & Query Live Counts
Never rely on commit messages alone. Read the changed Python modules in `../mesa-adventure` (`git -C ..\mesa-adventure show <sha>` or direct file reads) to verify exact field names, types, defaults, and method signatures.

Run a headless query against `../mesa-adventure`'s virtual environment so catalog and test counts in `README.md` and chapter headings are 100% authoritative:

```powershell
..\mesa-adventure\.venv\Scripts\python.exe -c "import sys; sys.path.insert(0, r'..\mesa-adventure'); from assets.monsters import MONSTER_TYPES; from assets.magic.spells import SPELL_CATALOG; from assets.items.catalog import ITEM_CATALOG; from world.overworld_data import BIOME_IDS; import unittest; suite = unittest.defaultTestLoader.discover(r'..\mesa-adventure\tests', pattern='test_mesa.py'); print(f'monsters={len(MONSTER_TYPES)} spells={len(SPELL_CATALOG)} items={len(ITEM_CATALOG)} biomes={len(BIOME_IDS)} unit_tests={suite.countTestCases()}')"
```

### Step 4 — Audit Cross-Chapter Ripple Effects & Cookbooks
Before finishing edits, check for downstream ripple effects across the handbook:
1. **`README.md` Sync:** Any change to total monster species, spells, items, dungeon themes, peaceful interiors, prop libraries, CLI launch flags, or unit test counts **must** be updated in `README.md` as well as the domain chapter.
2. **Manual Extension Cookbooks & Pitfalls Checklists:** If a base class `__init__`, registry dictionary, `wiki/export.py` serializer hook, Z-fighting offset rule, or count-assertion test in `tests/test_mesa.py` changed, update the step-by-step `"How to Add a New ..."` recipe in that chapter so manual VS Code workflows never break.
3. **Architectural Invariants:** Clearly preserve the boundary between **Pure-Python Engine-Agnostic Logic** (zero `ursina`/`panda3d` imports) and **Ursina 3D Scene & UI Builders**. Field units: `1u ≈ 1m`, degrees with `0° = +Z` North and `+90° = +X` East, `0–255` RGB tuples via `color.rgba32`, currency in integer copper. Code-level invariants (read-only `Monster.alive`, Z-fighting offsets, `ui_layer` bins) live in `mesa-adventure/AGENTS.md` and the `add-game-content` / `manage-*` skills — document them in chapters but do not restate them here.
4. **Markdown & Mermaid Hygiene:** Use standard GitHub-Flavored Markdown tables and supported `mermaid` diagrams (`flowchart`, `sequenceDiagram`, `stateDiagram-v2`, `classDiagram`). Always quote Mermaid node labels containing parentheses or special characters (e.g., `id["Update Loop (60 FPS)"]`).

### Step 5 — Advance the Sync Baseline
Update **Section 2 (`Current Handbook Baseline`)** in this `AGENTS.md` file with the latest `../mesa-adventure` commit SHA, PR `#`, date, and summary covered by your edits (and note any newly added chapter in the mapping table if applicable).

---

## 4. Commit, PR & Squash-Merge (`prm`)

Follow the workspace `prm` workflow (`../.agents/skills/prm/SKILL.md`; `skills/` in this repo mirrors `../.agents/skills/`) for `vhoudoverdov/mesa-adventure-docs`:

1. **Skip Python test suites** if only `mesa-adventure-docs` was modified.
2. **Branch, commit & push** (never commit directly to `main`):
   ```powershell
   git checkout -b docs/<slug>; git add -A; git commit -m "docs: <concise summary>"; git push -u origin docs/<slug>
   ```
3. **Open PR, squash-merge & clean up via `gh`** (use the installed, authenticated `gh` CLI (`gh pr create`, then `gh pr merge --squash --delete-branch`), then `git checkout main; git pull --ff-only origin main; git branch -D docs/<slug>; git push origin --delete docs/<slug>`).
4. **Report** the PR URL, squash-merge commit SHA, and a concise summary of updated chapters (plus the new `mesa-adventure` baseline SHA) to the user.
