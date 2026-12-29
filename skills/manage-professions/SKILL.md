---
name: manage-professions
description: >-
  Checklist and codebase guide for creating or modifying discovery professions
  (Fishing, Mining, Herbalism, or a brand-new profession), specimen catalogs,
  3D shiny/silhouette visuals, world gathering nodes, and Catch Book tabs in
  mesa-adventure.
---

# Creating or Modifying Professions (`mesa-adventure`)

Use this skill whenever adding or modifying Fish, Mineral, or Herb specimens, world ore/herb spawns, profession progression mechanics, or introducing a brand-new discovery profession. For deep architectural reference, read `../mesa-adventure-docs/04-professions-inventory-and-currency.md`.

## Core Invariants (`assets/professions/core.py`)
- **Globally Unique Specimen IDs:** `PlayerProfile.catalog` is a single `dict[species_id, SpecimenRecord]` shared across **all** professions (`SpecimenRecord.best_cm` stores `cm` for fish, `ct` for minerals, and `g` for herbs). Every specimen `id` must be unique across `FISH_CATALOG`, `MINERAL_CATALOG`, `HERB_CATALOG`, and any future profession catalog.
- **Rarities & Naming:** Valid rarities are `("common", "uncommon", "rare", "mythic")`. Keep all specimen names and lore free of real-world country/state names.
- **Where to look:** spawn lists are in `world/overworld_data.py`, the Wiki loop is `_extract_professions` in `wiki/export.py`, and unit tests are in `tests/test_professions.py`.

## A. Adding or Modifying a Fish, Mineral, or Herb
`CatchBookUI`, `dialogue_grammar.py`, and `wiki/export.py` iterate the catalogs dynamically:
1. **Fish (`assets/professions/fishing.py` & `fishing_visuals.py`):**
   - Add/edit `FishSpecies` in `FISH_CATALOG` (check `roll_fish_catch` biome pool mapping and `preferred_phases` `("DAWN", "DAY", "SUNSET", "NIGHT")`). Note: fishing ray-scans water elevation via `find_cast_target` — there are no placed fish nodes.
   - *(Optional)* Add custom silhouette details (`elif sid == "<id>":`) in `create_fish_entity` (`fishing_visuals.py`).
2. **Mineral (`assets/professions/mining.py` & `mining_visuals.py`):**
   - *(Optional)* Add a rock outcrop style to `DEPOSIT_TYPES`.
   - Add/edit `MineralSpec` in `MINERAL_CATALOG` and optional custom geometry (`elif mid == "<id>":`) in `create_mineral_entity` (`mining_visuals.py`).
   - If introducing a new biome/deposit pairing, add `OreDeposit` entries in `world/overworld_data.py` (`overworld_nodes`) or `world/tomb_dungeon.py`.
3. **Herb (`assets/professions/herbalism.py` & `herbalism_visuals.py`):**
   - Add/edit `HerbSpec` in `HERB_CATALOG` (include Latin binomial `species` and base `shape`: `"bloom"` | `"fern"` | `"herb"` | `"berry"` | `"lotus"`).
   - *(Optional)* Add custom geometry (`elif hid == "<id>":`) in `create_herb_entity` (`herbalism_visuals.py`).
   - Add `HerbNode` spawn tuples to `overworld_herbs` in `world/overworld_data.py`.

## B. Creating a Brand-New Discovery Profession (8 Touchpoints)
1. **Logic (`assets/professions/<prof>.py`):** Frozen `<Spec>` dataclass + `<PROF>_CATALOG`, node dataclass, `find_nearby_*`, `tick_*`, and gather handler calling `profile.get_profession("<prof>").add_xp(...)` and `profile.get_record(spec.id).record_catch(...)`.
2. **3D Visuals (`assets/professions/<prof>_visuals.py`):** `create_<spec>_entity(spec, parent=None, scale=1.0, is_shiny=False, silhouette=False) -> tuple[Entity, list[Entity]]` (supporting normal, glowing shiny, and undiscovered dark silhouettes) + overworld node visual.
3. **Starter & Tiered Tools (`core/inventory.py`, `assets/items/catalog.py`, `assets/items/tool_catalog.py`, `ui/inventory_ui.py`):** Add the tool item (`category="profession"`), include starter gear in `default_starter_inventory()` and `Inventory.ensure_starter_items()`, and add its 2D icon in `_build_item_icon` (follow `manage-items` for pinned item counts).
4. **World Spawns (`world/overworld_data.py` & `world/overworld_scene.py`):** Populate nodes in `WorldData` and distance-culled visuals in `WorldScene`.
5. **Thought Bubble (`ui/thought_bubble.py`):** Add overhead icon quads to `ProfessionThoughtBubble`.
6. **App Loop (`main.py`):** Initialize `self.profile.get_profession("<prof>")`, tick nodes in `update()`, wire `[F]` in `_handle_contextual_action()`, and add proximity checks to `_compute_profession_thought()` and `_compute_contextual_hint()`.
7. **Catch Book (`ui/catch_book.py`, `assets/professions/core.py` & `main.py`):** Register in `PROFESSION_SPECS` and add a ribbon tab/hotkey in `CatchBookUI._TAB_GROUPS` (currently Gathering `[1]`–`[3]`, Crafting `[4]`–`[6]`, Collection `[7]`), catalog branch, and 3D specimen preview.
8. **Wiki (`wiki/export.py`, `wiki/app.js`, `wiki/index.html`):** Append catalog loop in `_extract_professions()` and add filter chip in Wiki UI.

## C. Secondary Crafting Professions (Alchemy & Forgecraft)
- **Alchemy:** New herbs need an entry in `HERB_ASPECTS` (`assets/professions/alchemy.py`; `tests/test_alchemy.py` fails if a herb is missing). New potions are `_p(...)` rows in `POTION_CATALOG`; `test_every_potion_is_brewable_from_real_ingredients` proves each is reachable. Potion/reagent items are lazy (`assets/items/alchemy_items.py`), never in `ITEM_CATALOG`. See `mesa-adventure-docs/04` §2.5.
- **Forgecraft & Gear Salvage:** Mined minerals land as lazy `min_<id>[_shiny]` items (`assets/items/forgecraft_items.py`). `FORGE_RECIPES` and `salvage_gear` live in `assets/professions/forgecraft.py` (3rd campfire tab, Mining level/XP, Catch Book `[6] Forge`, Wiki `Items > Professions > Forging`). Tests: `tests/test_forgecraft.py`, `tests/test_salvage.py`.

## Verification
1. Rebuild Wiki specimen data and run mechanics QA:
   ```powershell
   .venv\Scripts\python.exe -m wiki.export
   .venv\Scripts\python.exe tools\qa\run_all.py
   ```
2. Add/update tests in `tests/test_professions.py` and run targeted checks:
   ```powershell
   .venv\Scripts\python.exe -m unittest -q -f -b tests/test_professions.py
   .venv\Scripts\python.exe -m unittest -q -f -b -k undefined_names tests/test_living_world_tooling.py
   ```
