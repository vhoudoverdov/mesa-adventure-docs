# 05 — World, Biomes, Roguelike Dungeons & Interiors

This chapter explains how the continuous 13-biome overworld is calculated and batched, how sky/fog lighting blends across borders, how the seven 25-room roguelike tombs generate, and how peaceful interiors (`The Pinecrest Inn`, `Crownwatch Library`, `Crownwatch Temple`, `Hollow Tree Fortress`) and tavern minigames work.

---

## 1. Overworld Geography & Biome Math (`world/overworld_data.py`)

The overworld spans `[-230, +230] × [-230, +230]` (`+X` East, `+Z` North). Unlike tile-grid RPGs, `mesa-adventure` uses **continuous Gaussian/radial weight blending** across 13 biome anchor centers:

| `biome_id` | Display Name | Anchor Constant `(X, Z)` | Water Level `Y` | Connected Tomb / Interior |
| :--- | :--- | :--- | :--- | :--- |
| `"mesa"` | Red-Rock Mesa | `(0.0, 2.0)` | `-0.88` | **Sunken Sun Tomb** (`theme="sun_tomb"`) |
| `"prairie"` | Golden Prairie | `(42.0, 52.0)` | `-0.52` | — |
| `"valley"` | Emerald Valley | `(-8.0, 124.0)` | `-0.38` | **The Pinecrest Inn** (`current_zone="tavern"`) |
| `"alpine"` | Alpine Peaks | `(118.0, 108.0)` | `-0.35` | — |
| `"taiga"` | Boreal Taiga | `(126.0, 18.0)` | `-0.36` | — |
| `"dwarven"` | Dwarven Mountains | `(-76.0, -72.0)` | `-1.15` | **Echoing Caverns** (`theme="echoing_caverns"`) |
| `"fen"` | Lantern Fen | `(-118.0, 114.0)` | `-0.18` | — |
| `"badlands"` | Petrified Badlands | `(-126.0, 8.0)` | `-0.95` | **Shattered Keep** (`theme="shattered_keep"`) |
| `"coast"` | Coral Cove | `(12.0, -118.0)` | `-0.22` | **Smuggler's Grotto** (`theme="smugglers_grotto"`) |
| `"hollow"` | Mushroom Hollow | `(122.0, -104.0)` | `-0.58` | **Sporecap Sanctum** (`theme="sporecap_sanctum"`) |
| `"caldera"` | Obsidian Caldera | `(-164.0, -158.0)` | `-1.25` | **Ancient Tech Vault** (`theme="ancient_vault"`) |
| `"dark_forest"` | Dark Forest | `(-64.0, 194.0)` | `-0.34` | **Hollow Tree Fortress** (`current_zone="fortress"`) & **Forsaken Chapel** (`theme="forsaken_chapel"`) |
| `"crownwatch"` | Crownwatch Village | `(128.0, 194.0)` | `-0.65` | **Crownwatch Library** & **Crownwatch Temple** |

### Core Terrain & Collision Functions (`overworld_data.py`)
- **`biome_weight_map(x, z) -> dict[str, float]`**: Computes normalized `[0..1]` weights summing to `1.0` for all 13 biomes at `(x, z)`.
- **`dominant_biome(x, z) -> str`**: Returns the `biome_id` with highest weight at `(x, z)`.
- **`sample_terrain_height(x, z)` / `sample_water_level(x, z)`**: Exact procedural math functions baked once at startup into a fast bilinear numpy grid (`sample_ground_fast(x, z)`) so runtime `world.sample_ground(x, z)` is **`O(1)`**!
- **Spatial Hash Collider Grid (`_col_grid`, `L1142`):** All `CircleCollider(x, z, radius)` instances are bucketed into `16×16` cells so `resolve_collisions` only checks the `3×3` neighboring cells (`O(1)` regardless of world size). When dynamically adding/removing colliders at runtime (like player camps), use `world_data.add_collider(x, z, r)` and `world_data.remove_collider(col)`.

---

## 2. Overworld 3D Scene & Atmosphere (`overworld_scene.py`, `atmosphere.py`)

### Spatial Chunk Streaming (`world/overworld_scene.py`)
- **Terrain & Water:** Divided into a `6×6` grid (`36` chunks across `[-234, +234]²`), vertex-colored by biome blend weights, and distance-culled at `TERRAIN_VIEW_RADIUS = 96.0u`.
- **Static Props (`_static_parent(x, z, emissive=False)`):** Any cube/cone/ellipsoid tree, cactus, flower, cabin, castle spire, or townhouse spawned during `_populate_props()` is parented into a `34×34` chunk (`CHUNK_SIZE = 34.0`) and merged via `_bake_static_chunks()` into a single GPU mesh per chunk, culled at `CHUNK_VIEW_RADIUS = 58.0u`.

### Atmosphere & Lighting (`world/atmosphere.py`)
- `_SKY_KEYS` (`L32`) defines 9 keyframed hours across `0.0..24.0` for zenith, mid-sky, horizon, sun RGB, ambient RGB, fog RGB, star alpha, and night amount.
- `_BIOME_MODS` (`L48`) multiplies sky/sun/ambient/fog RGBs and interpolates `(fog_near, fog_far)` smoothly using `biome_weight_map(px, pz)`—so walking from sunny Golden Prairie into shaded Dark Forest (`fog_range = (24, 82)`) gradually dims the canopy and pulls in woodland mist without any pop!

---

## 3. 25-Room Roguelike Dungeons (`world/tomb_dungeon.py`, `tomb_scene.py`)

All seven dungeons share **one** procedural generator (`TombDungeon.generate(num_rooms=25, seed=..., theme=...)`) and **one** 3D room renderer (`TombScene`):

```mermaid
flowchart LR
    R0["Room 00: Entry Vestibule\n(South Door -> OVERWORLD_EXIT_ID = -1)"] --- R1["23 Interconnected Rooms\n(1-4 Cardinal Doors N/S/E/W)"]
    R1 --- RC["1 Random Mid-Room:\nCompass Chest (special_item='tomb_compass')"]
    R1 --- RS["Deepest BFS Room:\nGrand Sanctum (Idol + LootChest + Return Portal)"]
    RS -. "Return Portal [F]" .-> R0
```

### `TombRoomSpec` Fields (`tomb_dungeon.py` L260+)
- `room_id: int` (`0..24`), `grid_x: int`, `grid_z: int` (2D layout coordinates rendered on `TombBlockMiniMap`).
- `title: str`, `archetype: str` (`"entry_vestibule"` \| `"pillared_hall"` \| `"sunken_mosaic"` \| `"obelisk_chamber"` \| `"catacomb_vault"` \| `"oasis_grotto"` \| `"sun_sanctum"`).
- `half_x: float`, `half_z: float`, `ceil_y: float` — room interior half-extents and ceiling height.
- `doors: dict[str, int]` — maps `"N"`/`"S"`/`"E"`/`"W"` → connected `target_room_id` (bidirectional: if Room 3's `"N"` points to `7`, Room 7's `"S"` points to `3`; Room 0's `"S"` is `-1` = `OVERWORLD_EXIT_ID`).
- `palette: tuple[rgb_dark, rgb_mid, rgb_warm]` — chosen from the theme's palette table (`_TOMB_PALETTES`, `_CAVERN_PALETTES`, `_VAULT_PALETTES`, `_KEEP_PALETTES`, `_GROTTO_PALETTES`, `_SANCTUM_PALETTES`, `_CHAPEL_PALETTES` — desecrated white Crownwatch aesthetic with cracked stained glass & toppled candles, populated by `Acolyte`, `Hierophant`, `CenserBearer`, `BrimstoneImp`, `SootImp`, and `Seer`).
- `pillar_coords`, `brazier_coords`, `center_feature` (`"none"` \| `"obelisk"` \| `"sarcophagus"` \| `"mosaic"` \| `"oasis_pool"` \| `"idol_altar"`), `puzzle_slot`, `ore_deposits`, `monsters`, `return_portal_pos`, `visited: bool`.
- **Dungeon Compass Mechanic:** Breaking the `LootChest(special_item="tomb_compass")` sets `dungeon.has_compass = True` (`main.py`), which reveals the golden boss-room marker on `TombBlockMiniMap`!

---

## 4. Peaceful Interiors & Tavern Minigames

| Interior | Data Module | Scene Module | Key Features |
| :--- | :--- | :--- | :--- |
| **The Pinecrest Inn** | `world/tavern_data.py` | `world/tavern_scene.py` | **2 floors** (`sample_ground_3d` & staircase ramp!), cozy red patterned carpet, hearth, Notice Board, Darts corridor (`tavern_darts.py`), Poker Dice table (`tavern_dice.py`), Innkeeper Bramwell (`[R]` lodging/pantry), 6 upstairs rooms with interactive doors (`[F]`), day/night animated windows + curtains (`[F]`), bed sleep (`Well-Rested`), and `10g` permanent room chest (`PersonalStashUI`). |
| **Crownwatch Library** | `world/library_data.py` | `world/library_scene.py` | Peaceful long archive hall (`LIBRARY_ENTRY_SPAWN` stepped forward of south wall so camera never clips), central Chronicle lectern (`[F]` opens `HistoryBookUI`), day/night arched north window, and 4 stationary `TownsfolkNPC` Librarians. |
| **Crownwatch Temple** | `world/temple_data.py` | `world/temple_scene.py` | Limestone sanctuary with stained-glass windows, royal-blue & gold aisle runner, 6 oak pews (AABB collision), marble altar with candles, day/night north window, and Brother Aldric (`[F]` opens `ClericDialogUI` to cast `Apprentice's Bless`). |
| **Hollow Tree Fortress** | `world/fortress_data.py` | `world/fortress_scene.py` | Bolstered Dark Forest woodland stronghold with opaque entrance, timber interior, treasure chest, and dynamic explorer field notes (`ui/fortress_ui.py`). |

---

## 5. Recipes

### Recipe A: Adding Static Props or a Landmark to an Existing Biome
1. **Visual Geometry (`world/overworld_scene.py`):** Inside `WorldScene._populate_props()`, fetch the chunk batch parent via `lit = self._static_parent(px, pz, emissive=False)` (and `unlit = self._static_parent(px, pz, emissive=True)` for glowing lanterns/windows) and spawn `Entity(parent=lit, model="cube", position=..., scale=..., color=color.rgb32(...))`. It will automatically bake into 1 GPU draw call!
2. **Solid Collision (`world/overworld_data.py`):** If the player shouldn't walk through the prop, append `self.colliders.append(CircleCollider(px, pz, radius))` in `WorldData._populate_world()` **before** `self._rebuild_collider_grid()` runs.
3. **Discovery Banner & Map Pin (`world/overworld_data.py`):** Append `self.landmarks.append(Landmark("unique_id", "Display Name", "biome_id", px, pz, trigger_radius))` so approaching it awards landmark discovery and shows it on the map and Explorer's Guide!

---

### Recipe B: Creating a Brand-New Overworld Biome
Touch these 6 files in order:
1. **`world/overworld_data.py`**:
   - Define `NEWBIOME_CENTER = (x, z)` (pick coordinates within `[-200, +200]²` with ~60–80u spacing from neighbors) and `WATER_LEVEL_NEWBIOME`.
   - Append `"newbiome"` to `BIOME_IDS` (`L56`), `BIOME_DISPLAY_NAMES` (`L238`), and `FAST_TRAVEL_SPOTS` (`L118`).
   - Add its Gaussian weight lobe in `biome_weight_map(x, z)`, its terrain elevation term in `sample_terrain_height(x, z)`, and its water height blend in `sample_water_level(x, z)`.
   - Add landmarks, colliders, `overworld_nodes` (ores), `overworld_herbs`, and `overworld_monsters` in `WorldData._populate_world()`.
2. **`world/overworld_scene.py`**:
   - Add terrain vertex color blending for `w["newbiome"]` inside `_build_terrain_chunks()`.
   - Populate signature trees/structures around `NEWBIOME_CENTER` inside `_populate_props()`.
3. **`world/atmosphere.py`**:
   - Add `"newbiome": {"sky": ..., "sun": ..., "amb": ..., "fog": ..., "fog_range": (40.0, 135.0)}` to `_BIOME_MODS` (`L48`).
4. **`ui/map_ui.py`**:
   - Add `"newbiome"`'s map color swatch/label positioning in `FullMapOverlay` and `OverworldMiniMap` if custom biome tinting is listed there.
5. **`core/dialogue_grammar.py`**:
   - Add `"newbiome": "Pretty Name"` to `_BIOME_PRETTY` (`L26`).
6. **`wiki/export.py` & `tests/test_mesa.py`**:
   - Add `"newbiome"` metadata to `_BIOME_META` (`wiki/export.py` L602) and an `elif biome_id == "newbiome":` 3D diorama block in `_build_biome_diorama()` (`L719`) so the Explorer's Guide renders a custom miniature instead of the generic campfire fallback!
   - Add `"newbiome": NEWBIOME_CENTER` to `test_biome_regions_and_blending` in `tests/test_mesa.py` (`L104`).

---

### Recipe C: Creating a New Peaceful Enterable Building (Modeled on `Temple`)
 Crownwatch Temple (`world/temple_data.py` + `world/temple_scene.py`) is the cleanest reference (~290 lines total):
1. **Create `world/<building>_data.py`:** Implement `<Building>WorldData` with `sample_ground(x, z)`, `resolve_collisions(x, z, player_radius)`, `is_near_exit(x, z)`, `find_nearby_npc(x, z)`, and `camera_bounds_for_pos(x, y, z)`.
2. **Create `world/<building>_scene.py`:** Build static walls/floor/roof into `lit_b` and `unlit_b`, call `_batch_bucket(...)` (2 draw calls total!), implement `update(time_s, time_of_day, show_ui)` and `set_active(active: bool)`.
3. **Place Exterior & Door Trigger in `world/overworld_data.py` & `overworld_scene.py`:** Add `<BUILDING>_EXTERIOR_CENTER`, exterior colliders + landmark, `is_near_<building>_entrance(px, pz)`, `<building>_exit_pos()`, and build the exterior façade in `WorldScene._populate_props()`.
4. **Wire into `main.py`:**
   - Instantiate `self.<building>_data` and `self.<building>_scene` in `MesaUrsinaApp.__init__`.
   - Add `"<building>"` to `is_indoor_safe_zone` (`L281`) and `active_world` (`L284`).
   - Add `enter_<building>()` and `exit_<building>()` (copy `enter_temple` / `exit_temple` at `L683–L731`).
   - Add `[F]` door checks in `_handle_contextual_action()` and `_compute_contextual_hint()`, plus an `elif self.current_zone == "<building>":` render branch in `update()` (`L2102`).
