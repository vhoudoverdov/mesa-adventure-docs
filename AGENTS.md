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
- **Last Synced `mesa-adventure` Commit:** `5f7730c` (`PR #531`, 2026-12-27). **Fort Charters, Garrison Troops & Passive Income Holdings** (`PR #531`: Warden's Charters, per-fort treasuries & road tolls, 8 tier-gated garrison troop types in `core/fort_garrison.py` with weekly treasury-funded wages, desertion, sapper raids, forfeit-on-fall, live 3D skirmish troops in `MMOSimulator.troops`, `FortCommandUI` + `ui/troop_icons.py`; plus `core/passive_holdings.py` & `HoldingsLedgerUI` for Trade Charters, Guild Stakes, Counting House deposits, Sponsored Explorers, and Bramwell's Kitchen Contract), plus **Visible Emergent Effects, Richer Seasons & Truthful Dialogue** (`PR #530`: `world/living_marks_visuals.py` rain/puddles/battlefield scars/festival garlands, `core/far_shore_life.py` live herd migration & clan staple barter, `SNOW_CATCH_ALPHA` winter snow drifts & spring blossoms, `DUNGEON_DENIZENS` truthful dialogue binding, and silent-coupling fixes) — **883 unit tests, 101 monsters, 100 spells, 441 catalog / 1390 all items, 14 biomes**.

> **Rule:** Every time you complete a documentation sync, **update `Last Synced mesa-adventure Commit` above** to the newly documented `HEAD` SHA, PR `#`, date, and summary of `../mesa-adventure` in the same PR. Replace the previous entry; git history keeps earlier syncs.

---

## 3. Incremental Sync Workflow

Follow these steps in order whenever asked to update `mesa-adventure-docs`:

### Step 1 — Compute the Git Delta in `../mesa-adventure`
Run the zero-maintenance drift auditor to compute commits since the baseline SHA above, auto-map changed files to chapters from the table below, diff live catalog/test counts, and check skills mirror parity (strictly read-only on `../mesa-adventure`):

```powershell
..\mesa-adventure\.venv\Scripts\python.exe tools\check_drift.py
```

*(Flags: `--json`, `--no-live-counts`, `--sync-skills`, `--fail-on-drift`.)*

- Document committed `main` architecture by default (check `git status -sb` only for awareness unless the user explicitly asks to document uncommitted changes).
- If the baseline SHA is ever missing or unreachable, fall back to comparing the author timestamp of the last handbook commit (`git log -1 --format="%ai" -- README.md`) against `git -C ..\mesa-adventure log --format="%h %ai %s"`.

### Step 2 — Map Changed Game Files to Handbook Chapters
Use the `diff --stat` output and the matrix below to identify every chapter affected by the delta:

| `../mesa-adventure` Source Paths | Target Doc File(s) | What Must Stay Current |
| :--- | :--- | :--- |
| *Cross-cutting counts, new zones, new CLI flags* | `README.md` | Quick Navigation table summaries, live catalog/test counts, CLI cheat sheet, Golden Architectural Rule |
| `main.py`, `core/player.py`, `core/chat_commands.py`, `core/interactions.py`, `core/zone_manager.py`, `core/ursina_headless_shim.py`, `core/entity_updates.py`, `core/diagnostics.py`, `world/mesh_utils.py`, `world/hall_collision.py` | `01-architecture-and-loop.md` | Directory map, lazy zone build/unload & memory rules, coordinate rules, `MesaUrsinaApp` 60 FPS `update()` flow, zone state machine & transitions, hotkey/slash-command tables, CLI flags, Z-fighting & GPU batching invariants |
| `assets/monsters/*.py` (incl. `mercenary.py`, `visuals/`), `core/pets.py`, `assets/pets/*.py`, `assets/colors.py`, `core/merc_roster.py`, `core/merc_errand.py`, `core/merc_wages.py`, `core/ko_pose.py`, `core/monster_effects.py` | `02-monsters-and-critters.md` | `Monster` ABC parameters/properties (`alive`, `is_player_ally`, `level`/`xp_reward`, slow, shield, `reflects_magic`, `status_slots`), mercenary roster/revive & characteristics, locked chests, 1-level taxonomy (`Undead`, `Beast`, `Humanoid`, `Fiend`, `Ooze`, `Aquatic`, `Critter`, `LootChest`), mercenaries/summons, novel AI hooks, `MONSTER_VISUAL_BUILDERS` 3D rigs, `PaintColor` swatches, manual creation recipes |
| `assets/weapons/*.py`, `assets/magic/*.py`, `assets/monsters/loadouts.py`, `assets/combat/*.py`, `core/blocking.py`, `core/elements.py`, `core/player_effects.py`, `core/spell_targeting.py`, `core/spellbook.py`, `core/status_effects.py`, `core/threat.py`, `core/thrust_pose.py` | `03-weapons-spells-and-combat.md` | `Weapon` hierarchy, grips & dual-wielding, `Shield` block math, `MagicAttack` & `SpellRank` (`Apprentice` → `Wizard`), affliction/summoning/time/ward/restorative spells, `SpellSlot` charges, ranged physical attacks, `PlayerEffectManager`, ally friendly-fire exclusions, regen/grace rules, `CombatController` pipeline |
| `assets/professions/*.py` (incl. `cooking.py`, `alchemy.py`, `forgecraft.py`), `core/inventory.py`, `core/currency.py`, `core/leveling.py`, `core/quests.py`, `core/story_quests.py`, `core/garden_plot.py`, `core/fish_pond.py`, `core/pond_site.py`, `core/season_lease.py` | `04-professions-inventory-and-currency.md` | Character level/XP/stat points, `QuestLog`, Cooking, Alchemy, Forgecraft & Salvage, `ProfessionProgress`, Fishing/Mining/Herbalism specs & sessions, 3D specimen builders, `5×5` bag `Inventory` (`active_bag.slots`, `equipped` flag), `100:1` `Currency`, `ProfessionThoughtBubble`, 4th-profession recipe |
| `world/*.py` (`*_data.py`, `*_scene.py`, `tomb_dungeon.py`, `atmosphere.py`, `*_props.py`, `window_props.py`, `cross_stitch_art.py`, `painted_art.py`, `fog_gate.py`, `tomb_exteriors.py`, `tavern_bar_visuals.py`, `auction_hall_*.py`, `shop_sites.py`, `shop_hall_*.py`), `assets/tavern_bar.py`, `assets/tavern_darts.py`, `assets/tavern_dice.py` | `05-world-biomes-and-interiors.md` | 14-biome heightfield & Gaussian blending, `34u` chunk batching & disk caches, cross-zone weather/atmosphere, 25-room `TombDungeon` themes & room clear rules, peaceful interiors (incl. Auction House & 4 specialty shops) & multi-stage structures (elevators/undercrofts/bar seating), travelling jester stops, interior nameplate cleanup, modular procedural prop & texture libraries |
| `assets/npcs/*.py` (incl. Captain Vane recruiter, `explorer_gear.py`), `core/emergence.py` (Notice Board quests), `core/world_events.py`, `core/blood_moon.py`, `core/ecology.py`, `core/explorer_roster.py`, `core/virtual_explorers.py`, `core/guilds.py`, `core/living_dungeons.py`, `core/astral.py`, `core/weather_fronts.py`, `core/explorer_trade.py`, `core/work_orders.py`, `core/inn_stations.py`, `core/inn_stations_site.py`, `core/caravans.py`, `core/black_market.py`, `core/vendor_services.py`, `core/dialogue_grammar.py`, `core/history.py`, `core/card_game.py`, `core/card_market.py`, `core/factions.py`, `core/explorer_careers.py`, `core/far_shore_sim.py`, `core/rumors.py`, `core/festivals.py`, `core/world_scars.py`, `core/frontier_outposts.py`, `core/frontier_outposts_site.py`, `core/frontier_skirmish.py`, `core/fort_garrison.py` | `06-living-world-and-emergence.md` | `WandererProfile` explorers & catalog gear, peer-to-peer trading, `TownsfolkNPC`s, `EmergenceManager` (mental state, pantry, arcs, causal world pulse, notices, guilds/Moots & champion perks, living dungeons & infestation spillover, astral tides, weather fronts, ecology, work orders/consignment/inn stations/caravans, reusable world events / world bosses, Blood Moon, **Bestiary Cards & `CardMarket`**, **Faction Standing**, **Named Explorer Careers**, **Far Shore Sim**, **Spatial Rumors**, **Seasonal Festivals**, **World Scars**, **Frontier Outposts & Contested Roads**, and **Wood & Woodcutting**), recursive `#slot#` CFG dialogue & rumors, `WorldHistory` Chronicle |
| `ui/*.py` (Character window, cooking, mercenary, split-stack, `status_icons.py`, `npc_context_menu_ui.py`, `auction_house_ui.py`, `history_book_ui.py`, `modal_manager.py`, `letter_ui.py`, `tab_focus.py`, `theme.py`, world plates), `core/icon_variants.py`, `core/action_bar.py`, `core/save_data.py`, `core/updater.py`, `core/ursina_headless_shim.py`, `wiki/export.py`, `wiki/arsenal_fx.py`, `tools/render_world_map.py`, `tools/sim_economy.py`, `tools/sim_emergent_systems.py`, `tools/sim_combat.py`, `tools/sim_loot_crafting.py`, `tools/sim_emergence_10yr.py`, `tools/sim_story_quests.py`, `tools/audit_spells.py`, `tools/qa/*.py`, `tools/fuzz_state_persistence.py`, `tools/profile_3d_scenes.py`, `tools/live_realm/*.py`, `tools/exe-builder/launcher.py`, `tests/*.py` | `07-ui-persistence-wiki-and-tooling.md` | `camera.ui` draw-bin bands (`ui.theme.ui_layer`), lazy `_ensure_built()` modals & `ModalManager`, dirty-checked `Text`, `PadlockToggleButton` draggable HUD panes, pixel-art 2D status icons, unified NPC context menu, Auction House UI, Chronicle tabs/scrollbar, tooltips & modals, `save.json` schema/migrations, `[F5]`/`[F8]` lifecycle, headless `ShimEntity` 3D Wiki exporter, economy/combat/loot/emergence/fuzzer/3D-profiler diagnostic simulators, two-tier test suite, hosted Live Realm (workflow, `realm-data` branch, `wiki/realm.html`) |
| `assets/items/*.py` (incl. `shield_catalog`, `mace_catalog`, `sword_catalog`, `handfoot_catalog`, `cooking_items`, `alchemy_items`, `card_items`), `assets/npcs/vendors.py`, `core/stats.py`, `core/item_requirements.py`, `core/item_sets.py`, `core/economy.py`, `core/market.py`, `core/item_market.py`, `core/auction_house.py`, `core/passive_holdings.py`, `core/card_catalog.py`, `core/card_collection.py`, `core/card_sprites/*.py`, `ui/merchant_shop_ui.py` | `08-items-randomization-and-economy.md` | `Item` subclasses & catalog breakdown, `ItemRarity` (`Common` → `Sacred`), Diablo-style stat/affix/spell rolling (`rolls.py`), 4-stat character sheet (`Strength`, `Dexterity`, `Magic`, `Vitality`), innate perks, vendor profiles & per-vendor pricing, living market & Treasure Ledger, Crownwatch Auction House, **Bestiary Cards catalog & Holo valuation**, vendor bartering & recharging, 3D tomb floor loot |
| `core/far_shore.py`, `core/far_shore_life.py`, `world/farshore_data.py`, `world/farshore_props.py` | `09-second-world.md` | Far Shore region terrain & scenery, Orlan's voyage, the Southern Chart quest and save state |

**When to create a new chapter (`10-<topic>.md`):** Only split out a new numbered chapter when an entirely new top-level domain lands (as `08-items-randomization-and-economy.md` did for the RPG economy & stat engine). Otherwise, expand the existing `01`–`09` chapters and update `README.md` navigation.

### Step 3 — Read Actual Source Definitions & Query Live Counts
Never rely on commit messages alone. Read the changed Python modules in `../mesa-adventure` (`git -C ..\mesa-adventure show <sha>` or direct file reads) to verify exact field names, types, defaults, and method signatures.

Run a headless query against `../mesa-adventure`'s virtual environment so catalog and test counts in `README.md` and chapter headings are 100% authoritative:

```powershell
..\mesa-adventure\.venv\Scripts\python.exe -c "import sys; sys.path.insert(0, r'..\mesa-adventure'); from assets.monsters import MONSTER_TYPES; from assets.magic.spells import SPELL_CATALOG; from assets.items.catalog import ITEM_CATALOG; from world.overworld_data import BIOME_IDS; import unittest; suite = unittest.defaultTestLoader.loadTestsFromName('tests.test_mesa'); print(f'monsters={len(MONSTER_TYPES)} spells={len(SPELL_CATALOG)} items={len(ITEM_CATALOG)} biomes={len(BIOME_IDS)} unit_tests={suite.countTestCases()}')"
```

### Step 4 — Audit Cross-Chapter Ripple Effects & Cookbooks
Before finishing edits, check for downstream ripple effects across the handbook:
1. **`README.md` Sync:** Any change to total monster species, spells, items, dungeon themes, peaceful interiors, prop libraries, CLI launch flags, or unit test counts **must** be updated in `README.md` as well as the domain chapter.
2. **Manual Extension Cookbooks & Pitfalls Checklists:** If a base class `__init__`, registry dictionary, `wiki/export.py` serializer hook, Z-fighting offset rule, or count-assertion test in `tests/test_mesa.py` changed, update the step-by-step `"How to Add a New ..."` recipe in that chapter so manual VS Code workflows never break.
3. **Architectural Invariants:** Clearly preserve the boundary between **Pure-Python Engine-Agnostic Logic** (zero `ursina`/`panda3d` imports) and **Ursina 3D Scene & UI Builders**. Field units: `1u ≈ 1m`, degrees with `0° = +Z` North and `+90° = +X` East, `0–255` RGB tuples via `color.rgba32`, currency in integer copper. Code-level invariants (`mesa-adventure/AGENTS.md`; Z-fighting offsets and `ui_layer` bins in `add-game-content`; read-only `Monster.alive` in `manage-monsters`) are documented in chapters but not restated here.
4. **Markdown & Mermaid Hygiene:** Use standard GitHub-Flavored Markdown tables and supported `mermaid` diagrams (`flowchart`, `sequenceDiagram`, `stateDiagram-v2`, `classDiagram`). Always quote Mermaid node labels containing parentheses or special characters (e.g., `id["Update Loop (60 FPS)"]`).

### Step 5 — Advance the Sync Baseline
Update **Section 2 (`Current Handbook Baseline`)** in this `AGENTS.md` file with the latest `../mesa-adventure` commit SHA, PR `#`, date, and summary covered by your edits (and note any newly added chapter in the mapping table if applicable).

---

## 4. Commit, PR & Squash-Merge (`prm`)

Follow the workspace [`prm` skill](../.agents/skills/prm/SKILL.md) for `vhoudoverdov/mesa-adventure-docs` on a `docs/<slug>` branch (`skills/` in this repo mirrors `../.agents/skills/`). Skip the Python test suites if only this repo changed. Report the PR URL, merge SHA, updated chapters and the new baseline SHA.
