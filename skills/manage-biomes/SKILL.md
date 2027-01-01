---
name: manage-biomes
description: >-
  Checklist and codebase guide for creating or modifying overworld biomes,
  terrain/water blending, atmospheric fog/lighting, landmarks, chunked 3D props,
  or biome-connected dungeons and interiors in mesa-adventure.
---

# Creating or Modifying Biomes & World Zones (`mesa-adventure`)

Use this skill whenever adding a new overworld biome, modifying biome terrain/props/lighting/landmarks, or wiring a biome's peaceful interior or 25-room dungeon. For deep architectural reference, read `../mesa-adventure-docs/05-world-biomes-and-interiors.md`.

## Creating a Brand-New Overworld Biome (6 Touchpoints)
1. **Geography, Blending & Spawns (`world/overworld_data.py`):**
   - Define `<BIOME>_CENTER = (x, z)` (spaced ~60–80u from neighboring anchors inside `[-200, +200]²`) and `WATER_LEVEL_<BIOME>`.
   - Append `"<biome_id>"` to `BIOME_IDS`, `BIOME_DISPLAY_NAMES`, and `FAST_TRAVEL_SPOTS`.
   - Add its Gaussian weight lobe in `biome_weight_map(x, z)`, terrain height term in `sample_terrain_height(x, z)`, and water blend in `sample_water_level(x, z)`.
   - In `WorldData._register_layout()`, add `Landmark`s, `CircleCollider`s (before `self._rebuild_collider_grid()`; use `add_collider`/`remove_collider` at runtime), `OreDeposit`s, `HerbNode`s, and monster spawns.
2. **Terrain Colors & Chunked Static Props (`world/overworld_scene.py`):**
   - Add vertex color weight blending for `w["<biome_id>"]` in `_build_single_terrain_chunk()`.
   - In `_populate_props()`, parent static geometry to `self._static_parent(px, pz, emissive=False)` (or `emissive=True` for glowing windows/lanterns) so chunks merge into 1 GPU draw call. Reuse `world/candle_props.py`, `bottle_props.py`, `statue_props.py`, `cross_stitch_art.py`, `fog_gate.py`, and `tomb_exteriors.py` where appropriate, keeping `>= 0.006u` face separation to prevent Z-fighting.
3. **Atmosphere & Fog (`world/atmosphere.py`):**
   - Add `"<biome_id>": {"sky": ..., "sun": ..., "amb": ..., "fog": ..., "fog_range": (near, far)}` to `_BIOME_MODS`.
4. **World Map (`ui/pixel_map.py`, `ui/map_ui.py`, `tools/render_world_map.py`):** one painter draws both the `[M]` full map and the wiki's world map.
   - In `ui/pixel_map.py` add `"<biome_id>"` to `GROUND` (three ground colours), `PROP_GROUPS` (sprite, clusters, props per cluster; keep it sparse) and `OVERWORLD_LABELS` (name, and an `x, z` inside the biome clear of forts and landmarks). Add a `_TINTS` row only if its sprites need their own colours. Far Shore biomes use `farshore_labels()` and need a branch in `farshore_region()`.
   - List every new or renamed `Landmark` in `LANDMARK_ICONS` or `HIDDEN_LANDMARKS`.
   - Check the minimap colours in `OverworldMiniMap` (`ui/map_ui.py`).
   - Run `.venv\Scripts\python.exe tools\render_world_map.py`, look at `wiki/world-map.webp`, and commit it with `wiki/world-map-regions.js`. Do the same after moving a biome, landmark, fort or road.
5. **Dialogue Grammar (`core/dialogue_grammar.py`):**
   - Add `"<biome_id>": "Display Name"` to `_BIOME_PRETTY`.
6. **Wiki Diorama & Pinned Test Assertions (`wiki/export.py`, `tests/test_world_biomes.py`):**
   - Add `"<biome_id>"` to `_BIOME_META` and an `elif biome_id == "<biome_id>":` miniature block in `_build_biome_diorama()` (`wiki/export.py`).
   - Update `test_biome_regions_and_blending` and, if `Landmark` count changed, update `assertEqual(len(self.world.landmarks), ...)` in `tests/test_world_biomes.py` (find with `Select-String -Path tests\test_world_biomes.py -Pattern 'world\.landmarks|BIOME_IDS'`).

## Modifying an Existing Biome or Connecting an Interior / Dungeon
- **Adding a Landmark, Building, or Prop:** Consult [construct-buildings](../construct-buildings/SKILL.md) for pitched roof/awning rotation signs and gable alignment. Add geometry via `self._static_parent(...)` in `overworld_scene.py`, `CircleCollider` + `Landmark` in `overworld_data.py`, put the landmark on the map (step 4), and update any pinned `len(self.world.landmarks)` test assertion.
- **Peaceful Interior:** Model on `world/temple_data.py` + `world/temple_scene.py` (or `world/shop_sites.py` + `world/shop_hall_scene.py` for single-hall storefronts). Batch static geometry into `lit_b` and `unlit_b`, register lazily via `self.zones.register(ZoneSpec(..., unload_on_exit=True, is_safe_zone=True))` in `main.py`, release buffers/lights via `world/mesh_utils.py`, and destroy interior NPC nameplates on teardown.
- **25-Room Roguelike Dungeon:** Add a new `theme` to `TombDungeon.generate` (`world/tomb_dungeon.py`), `DUNGEON_SPECS` (`core/living_dungeons.py`), `TombScene` (`world/tomb_scene.py`), and portal exterior in `world/tomb_exteriors.py`.

## Verification
1. Rebuild Wiki biome dioramas and run mechanics QA:
   ```powershell
   .venv\Scripts\python.exe -m wiki.export
   .venv\Scripts\python.exe tools\qa\run_all.py
   ```
2. Run targeted biome & interior/dungeon tests:
   ```powershell
   .venv\Scripts\python.exe -m unittest -q -f -b tests/test_world_biomes.py tests/test_pixel_map.py tests/test_wiki_world_map.py
   .venv\Scripts\python.exe -m unittest -q -f -b -k undefined_names tests/test_living_world_tooling.py
   ```
   *(If modifying interiors or 25-room dungeons, also run `.venv\Scripts\python.exe -m unittest -q -f -b tests/test_dungeons_interiors.py`.)*
