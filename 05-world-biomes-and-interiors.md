# 05 — World, Biomes, Roguelike Dungeons & Interiors

This chapter explains how the continuous 13-biome overworld is calculated and batched, how sky/fog lighting blends across borders, how the **nine** 25-room roguelike dungeons generate (including the extensible procedural room-layout system), how **five** peaceful interiors (`The Pinecrest Inn`, `Crownwatch Library`, `Crownwatch Temple`, `Hollow Tree Fortress`, `Sunken Bell-Shrine`) and tavern minigames work, and how the **6 modular procedural prop & texture libraries** are structured.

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
| `"fen"` | Lantern Fen | `(-118.0, 114.0)` | `-0.18` | **Sunken Bell-Shrine** (`current_zone="bell_shrine"`) → 20s Shaft Elevator → Sunken Undercroft → **Desecrated Fane** (`theme="desecrated_fane"`), plus Old Wick, Bog-Witch Maren & **Gallowmere Cemetery** |
| `"badlands"` | Petrified Badlands | `(-126.0, 8.0)` | `-0.95` | **The Ossuary** (`theme="the_ossuary"`, guarded by Ogres) |
| `"coast"` | Coral Cove | `(12.0, -118.0)` | `-0.22` | **Smuggler's Grotto** (`theme="smugglers_grotto"`, tidewater) |
| `"hollow"` | Mushroom Hollow | `(122.0, -104.0)` | `-0.58` | **Astral Realm** (`theme="astral_realm"`, floating glyph monoliths) |
| `"caldera"` | Obsidian Caldera | `(-164.0, -158.0)` | `-1.25` | **Shattered Keep** (`theme="shattered_keep"`, open-sky volcanic siege camp) |
| `"dark_forest"` | Dark Forest | `(-64.0, 194.0)` | `-0.34` | **Hollow Tree Fortress** (`current_zone="fortress"`) & **Forsaken Chapel** (`theme="forsaken_chapel"`) |
| `"crownwatch"` | Crownwatch Village | `(128.0, 194.0)` | `-0.65` | **Crownwatch Library**, **Crownwatch Temple**, **Crownwatch Castle** (`current_zone="castle"`, spired exterior + placeholder stone-hall interior) & **Grand Merchant Faire** (`(62, 195)`) |
| `"cinderstead"` | Cinderstead | `(-188.0, -60.0)` | `6.05` | **Cinderstead Crater** (Wyrdstone comet spire, hovering rubble, 6 blast-tilted Mordheim ruins scattered unevenly with fires inside four (`CINDERSTEAD_RUIN_SPECS` drives both colliders and 3D build), NW Cracked Cistern) & **Cinderstead Outskirts** (`(-156, -52)` — Apothecary Morwen Grim, Silas Knell, Watchman Malachi) |

### Core Terrain & Collision Functions (`overworld_data.py`)
- **`biome_weight_map(x, z) -> dict[str, float]`**: Computes normalized `[0..1]` weights summing to `1.0` for all 14 biomes at `(x, z)`.
- **`dominant_biome(x, z) -> str`**: Returns the `biome_id` with highest weight at `(x, z)`.
- **`sample_terrain_height(x, z)` / `sample_water_level(x, z)`**: Exact procedural math functions baked once at startup into a fast bilinear numpy grid (`sample_ground_fast(x, z)`) so runtime `world.sample_ground(x, z)` is **`O(1)`**!
- **Stray-puddle fill (PR #499):** `sample_terrain_height` returns the raw biome landforms (`_landform_height`) with tiny bodies of water filled in. On first use `_get_puddle_mask()` flood-fills the world's water on a `0.5u` grid (about half a second), and any body under `PUDDLE_MAX_AREA` (`25` sq units) is raised `0.06` above the water level, along with a `1u` strip of shore that never overlaps a larger body. An intended pool must therefore be bigger than that; `StrayPuddleTests` (`tests/test_world_biomes.py`) enforces it.
- **Water chunk meshing (`_build_single_water_chunk`, `world/overworld_scene.py`):** the translucent, static water plane (only the fragment colour ripples; there is no vertex bobbing) is emitted for a lattice cell only when its lowest terrain corner is at least `0.03` *below* the cell's water level (`cell_min_y < cell_wy - 0.03`). The old `+ 0.08` slack meshed land up to 8 cm above the surface and left a quad ~1 cm under the grass that z-fought with the terrain (a puddle flickering in and out, e.g. at `-86, 194`); real pools and shorelines keep their quads, pools shallower than 3 cm no longer render.
- **Spatial Hash Collider Grid (`_col_grid`, `L1142`):** All `CircleCollider(x, z, radius)` instances are bucketed into `16×16` cells so `resolve_collisions` only checks the `3×3` neighboring cells (`O(1)` regardless of world size). When dynamically adding/removing colliders at runtime (like player camps), use `world_data.add_collider(x, z, r)` and `world_data.remove_collider(col)`.
- **The Far Shore (PR #507):** a second region east of `SPLIT_X = 1000`, outside the realm's bounds and biome table. The terrain, water, ground, clamp and biome queries above hand off to `world/farshore_data.py` by `x`, so a query array must not straddle the split. Its biomes (`farshore`, `savannah`) are in `farshore.BIOME_IDS`, not `BIOME_IDS`. See chapter 09.

---

## 2. Overworld 3D Scene & Atmosphere (`overworld_scene.py`, `atmosphere.py`)

### Spatial Chunk Streaming (`world/overworld_scene.py`)
- **Terrain & Water:** Divided into a `6×6` grid (`36` chunks across `[-234, +234]²`), vertex-colored by biome blend weights, and distance-culled at `TERRAIN_VIEW_RADIUS = 96.0u`.
- **Static Props & Persistent Content-Addressed Chunk Cache (`_static_parent(x, z, emissive=False)`):** Any cube/cone/ellipsoid tree, cactus, flower, cabin, castle spire, townhouse, or permanent campfire stone/log ring spawned during `_populate_props()` is parented into a `34×34` chunk (`CHUNK_SIZE = 34.0`), merged via `batch_static_bucket` (`world/mesh_utils.py`, $O(\text{subtree})$ NumPy transform combiner) into 1 lit + 1 unlit GPU mesh per chunk, and culled at `CHUNK_VIEW_RADIUS = 58.0u`. Packed `(N, 10)` float32 chunk buffers **and static prop colliders** (`manifest.json` `{"chunks", "colliders"}`) are persisted under `~/.mesa-adventure/cache/prop_chunks_<sha256[:16]>/` (`prop_chunks_v2`, hashed across all static-prop builder modules + `data.seed`); warm startups load chunk `GeomNode`s and prop colliders directly from disk and run `_build_dynamic_overworld_fx()` (`_campfire_fx`, `_ore_visuals`, `_fountains`, `_tomb_flames`, `_astral_*`, `_dark_forest_night_lanterns`, `_crystal_ball_swirls`) without invoking `_populate_props()` at all (~`3.05 s` warm boot). Overworld monster spawn heights are vectorized in `WorldData._populate_world()`, cone and ellipsoid props share cached unit templates (`_unit_cone_mesh`, `_unit_ellipsoid_mesh`), bridge heights query a spatial `_bridge_grid` in `world/overworld_data.py`, and cold prop-chunk bakes / distant chunk unloads invoke `flush_panda_state_caches()` (`world/mesh_utils.py`, PR #453) to reclaim dead Panda3D `TransformState`/`RenderState` entries.

- **Soft-Tonal Ground, Shoreline & Water Shaders (`world/terrain_shader.py`):** the old checkerboard terrain/water is replaced by a hue-aware world-space value-noise shader (broad soft patches + fine distance-fading grain + normal-aware shoreline sand/wet-bank transitions; per-entity `detail_strength` via `set_shader_input`) for terrain, roads and dungeon floors, plus an animated soft-tonal water shader. No textures/UVs are required.
- **Lazy Memory Management (PR #260/#261/#275):** the overworld scene keeps terrain/prop chunks streamed and frees packed vertex buffers after baking (`world/mesh_utils.release_static_mesh_buffers`); monster visuals are evicted when their monster is removed (`_evict_monster_visual`); ore/herb culling and the snow-biome check are throttled to 10 Hz; herb and ore nodes share **one mesh per species/deposit type** attached with `instanceTo`. Interiors/dungeons are built on entry and unloaded on exit (chapter 01 §6).
- **Removed Primitive Dressing:** early primitive plant props (shrubs, cactus variants, agave, ferns, tufts, bushes), Lantern Fen mist sheets and Petrified Badlands amber resin pillars were deleted from the overworld; gatherable herbs and the shared-mesh nodes now carry the plant life.
- **Locked Test Chest & Sandstone Arch:** a guaranteed locked trapped `LootChest` sits near the Petrified Badlands spawn for lockpicking tests, and the Mesa sandstone arch was relocated so both piers stand on river banks.
- **Longhorn Skulls (PR #464):** `WorldScene._add_longhorn_skull(sx, sz, rot_deg, with_ribs)` places seven hand-spaced, sun-bleached skulls (some with half-buried ribcages) across Red-Rock Mesa. They are walk-over scenery with no collider, built from `_bone_beam` segments into the static chunk cache.
- **Ground smoothing (PRs #487, #489):** terrain colours and normals are computed per grid vertex, so biome borders, cliffs, snow lines and two-material patches blend instead of stepping along triangles. The Grand Merchant Faire road is painted by the terrain shader (`road_distance`), not built from slabs.
- **Dark Forest trees (PR #491):** `_add_dark_forest_tree` builds a flared trunk, forked boughs and a crown of faceted ellipsoid puffs, matching the other broadleaves.
- **Mushroom Hollow (`world/mushroom_props.py`, PR #494):** caps are flat-shaded surfaces of revolution. Giants are dome, bell or parasol (`giant_shape`), some with a young one (`has_young`); only rim, gills and spots glow. Small ground mushrooms glow all over and stay very low-poly.

### Seasons (`world/season_palette.py`, PRs #491–#492)
The overworld follows `WorldCalendar.season`; `--season` previews a look without changing the calendar.
- **Recolouring only:** baked vertex colours are remapped when a chunk loads, so there are no extra draw calls and the disk cache is untouched. `WorldScene.set_season` then rebuilds loaded chunks one per frame.
- **Looks:** spring is as built; summer deepens leaves; autumn turns broadleaves gold and dries grass; winter bares broadleaf limbs, drops wildflowers, snows the ground and upper evergreen boughs, and shows prairie dry-grass blades.
- **Critters:** `shelter_for_season` takes butterflies out of the roster in winter and puts them back after.
- **Invariant:** foliage is recognised by exact colour. Add new foliage colours to the `Foliage` tuples in `overworld_scene.py`. No weather particles or puddles.

### Atmosphere & Lighting (`world/atmosphere.py`)
- `_SKY_KEYS` (`L32`) defines 9 keyframed hours across `0.0..24.0` for zenith, mid-sky, horizon, sun RGB, ambient RGB, fog RGB, star alpha, and night amount.
- `_BIOME_MODS` (`L48`) multiplies sky/sun/ambient/fog RGBs and interpolates `(fog_near, fog_far)` smoothly using `biome_weight_map(px, pz)`—so walking from sunny Golden Prairie into shaded Dark Forest (`fog_range = (24, 82)`) gradually dims the canopy and pulls in woodland mist without any pop!
- **Sun shadows (PRs #496–#498, `[F2]` toggle #502):** `AtmosphereController.set_shadows()` applies the saved `PlayerProfile.sun_shadows` setting; indoor zones have no shadow caster either way. When on, a `44u` frustum (`SHADOW_FILM_SIZE`) over a `512px` map (`SHADOW_MAP_SIZE`) follows the player. To keep edges from crawling, `snap_to_shadow_texels` moves it in whole light-space texels and `quantize_light_dir` turns the light in `SHADOW_SUN_STEP_DEG` (`1°`) steps; the lit shader offsets its lookup along the normal against striped self-shadowing. `sun_light` is a `_SunLight`, which ignores Ursina's delayed `.shadows` write.

---

## 3. 25-Room Roguelike Dungeons (`world/tomb_dungeon.py`, `tomb_scene.py`)

All **nine** dungeons share **one** procedural generator (`TombDungeon.generate(num_rooms=25, seed=..., theme=...)`), **one** pure-Python room-layout library (`world/tomb_layouts.py`), and **one** 3D room renderer (`TombScene`):

| Theme ID | Display Name | Location | Signature Visuals & Roster |
| :--- | :--- | :--- | :--- |
| `"sun_tomb"` | Sunken Sun Tomb | Red-Rock Mesa | Sandstone vaults, sun-idol sanctum; `Skeleton`, `Zombie`, `Mummy`, `Ghost`, `Mage`, `UndeadCleric`; usually one extra per ordinary chamber, and two `Lich` in the sanctum. Sanctum boss: **Sun Pharaoh**. |
| `"echoing_caverns"` | Sunken Runeforge Hold (`echoing_caverns`) | Dwarven Mountains | **Overhauled in PR #417:** `7.8–8.4u` vaulted ceilings, lore room progression (`Ironpeak Haulage Gate` → `Vault of the Eternal Anvil`), static-batched narrow-gauge iron minecart rails & oak sleepers, hammered-bronze glowing cyan runic wall friezes within `WALL_BAND`, recessed smelter forge-hearths with horned anvils, azure/amethyst geode clusters, Eternal Runeforge Anvil & Levitating Mithril Gyro-Hammer sanctum centerpiece (plus Runic Seam-Monolith, Thane's Tomb-Bier, Bronze Cog-Wheel Medallion, Mithril-Quench Cistern), and exterior bronze anvil pediment crest, coal-braziers & loaded spur ore-cart; `ZombieDwarf`, `DwarvenMiner`, `SconceCrawler`, `KeepSapper`, `CobaltDemon`, and elite `RuneforgeSentinel` sanctum guardians. Sanctum boss: **Anvil Warden**. |
| `"the_ossuary"` | The Ossuary | Petrified Badlands | Bone-sandstone columns with glowing amber resin fissures & Petrified Titan's Heart sanctum; `PetrifiedGolem`, `DreadSkull` (`Entropic Decay`), `Ogre`, `OgreMage`. Sanctum boss: **Petrified Titan**. |
| `"shattered_keep"` | Shattered Keep | Obsidian Caldera | Open-sky ruined volcanic keep with live outdoor sky lighting & tattered banners; `BannerShaman`, `KeepSapper`, `Orc`, `Goblin`. Sanctum boss: **Shattered Sentinel**. |
| `"smugglers_grotto"` | Smuggler's Grotto | Coral Cove | Animated tidewater sea-caves & driftwood props; `BarnacledHulk`, `SeaHag`, `DrownedDeckhand`, `Pirate`, `Seaweed`. Sanctum boss: **Drowned Captain**. |
| `"astral_realm"` | Astral Realm | Mushroom Hollow | Metallic starship circuitry walls, spaceport viewports, twinkling LEDs, ancient glyph columns; `Tesseract`, `ArchTesseract`, `EchoShade`, `Overseer`, `Quicksilver`, `CosmicTear`. |
| `"forsaken_chapel"` | Forsaken Chapel | Dark Forest | Cracked stained glass, polychrome **Orthodox Sanctuary Statues** (`statue_props.py`), **The Waxen Monolith** (`candle_props.py`), flickering votive stands; `Acolyte`, `Hierophant` (kneels for mercy), `CenserBearer`, `CandelabraWraith`, `SconceCrawler`, `ChapelGuardian`, `BrimstoneImp`, `SootImp`, `Seer`, `ChurchMouse`. Sanctum boss: **Profaned Seraph**. |
| `"crownwatch_catacombs"` | Crownwatch Catacombs | Crownwatch Castle Undercroft (`castle`) | Royal crypt behind the West-wall gate of the Castle Undercroft (`SEALED_DOOR_POS`; `[F] Enter the Crownwatch Catacombs` -> `enter_dungeon`). Soot-black ashlar palettes; **Dwellers**, acid-vial-throwing **Embalmed** star-sniping **Gravesteppers** and form-shifting neon **Ectoplasm** oozes are the common enemies (each room is one species or a mix, via a dedicated RNG) (mixed groups of 1-5; 3-5 in the sanctum; none in room 0). Exits back into `castle` at `CATACOMBS_RETURN_SPAWN`; fast travel blocked while inside. Seed offset 8000. Sanctum boss: **Last Dweller**. |
| `"desecrated_fane"` | Desecrated Fane | Beneath Sunken Undercroft (`bell_shrine`) | Flooded stone belfry monument (no stained glass), blind iron-grated arches, dangling chains, floating inverted bronze bells, obsidian Astral shards, **Sanctum of the Drowned Star**. A `Revenant` attends the sanctum and appears in about 30% of other rooms. Exits back into `bell_shrine` (`level="lower"`); fast travel blocked while inside. Sanctum boss: **Drowned Abbot**. |

- **Sanctum bosses (PR #504):** `TombDungeon._spawn_sanctum_boss()` runs after the sanctum roster and hoard are placed, picking the candidate spot farthest from monsters, pillars and the return portal and clear of doors. It draws no random numbers, so existing seeded layouts do not shift. Species and stats are in chapter 02.
- **Locked & Trapped Chests:** dungeon `LootChest`s may spawn `is_locked=True`; they cannot be broken and carry a `ChestTrap` (default Chrono-Nova: `archmage_stop` then `archmage_nova`). Open them with a mercenary rogue/hedge-mage, `Adept's Fiddle` (10%) or `Wizard's Disengage` (100%) — see chapters 02 and 03.
- **Mesh Hygiene in Dungeons:** `TombScene` and every interior scene release their static buffers and destroy their lights on unload.
- **Persistent Tomb Compass, Landmark Pips & Floor Loot:** The tomb minimap tracks visited rooms, displays the persistent compass, and renders corner landmark pips via `tomb_room_landmark_tags(rm)` in `ui/map_ui.py` (gold TR = return portal, amber TL = unopened chest, cyan BR = unactivated `[F]` room interactive). Breaking `LootChest` spawns 3D ground item drops with rarity-colored tethered stat callouts.

### 3.1 Extensible Procedural Room-Layout System (`world/tomb_layouts.py`, `tomb_dungeon.py`, `tomb_scene.py`)
To eliminate the repetitive "4 symmetric pillars + 2 diagonal braziers + dead-center centerpiece" room silhouette across all 9 tomb themes without adding any per-frame GPU/CPU overhead, every room's interior architecture is generated once in pure Python (`world/tomb_layouts.py`) and batched into `TombScene`'s existing static meshes (`lit_b`, `unlit_b`, `_ground_b`):

- **Zero-Runtime-Cost & Seed-Isolation Guarantees:**
  - `TombDungeon.generate()` uses a dedicated layout RNG (seeded from `(seed, room_id, theme)`) so room shapes and layouts never perturb existing seeded monster, chest, or graph rolls.
  - All structural geometry, ruin dressing, floor zones, wall niches, vignettes, boss doorway framing, and floor runners bake into the existing static buckets (zero extra GPU draw calls).
  - Live flame emitters are capped at `<= 6` per room (`0` in `astral_realm`). Wall-sconce flames are tracked in `TombScene._wall_sconce_flames[wall_dir]` and hidden/shown alongside `walls_down` inside `update_cutaway()`.
- **Room Shapes & Depth Pacing (`choose_room_shape()`, `SHAPE_PROFILES`):**
  - Non-entry, non-sanctum rooms (outside `smugglers_grotto`'s corridor cadence) roll one of 4 proportion profiles: `square`, `wide_hall`, `long_corridor` (aligned to primary doors), or `cramped_crypt`.
  - Room shape and layout weights shift with graph depth (`depth / max_depth` across the 25 rooms): shallow rooms stay approachable, mid-depth rooms emphasize tactical ruins/pits/crypts, and deep pre-sanctum rooms favor grand ceremonial halls.
- **10 Weighted Layout Templates (`LAYOUT_IDS`, `THEME_LAYOUT_WEIGHTS`):**
  - Every theme can roll all 10 templates with per-theme weights: `classic_vault`, `split_lane_ruin`, `shattered_stumps`, `colonnade_nave`, `rotunda_ring`, `twin_flanks`, `open_arena`, `canal_bridge`, `sunken_arena`, and `split_terrace`.
- **Structural Primitives Stored on `TombRoomSpec`:**
  - `pillars: tuple[PillarSpec, ...]` — `PillarSpec(x, z, state="intact"|"stump"|"toppled", fall_deg, fall_len, has_torch)` with `fallen_segments()`. Only `"intact"` pillars are exported to `pillar_coords` so `world/indoor_cutaway.py` hides standing columns normally while stumps and toppled shafts stay permanently visible with theme-specific ruin dressing.
  - `focal_features: tuple[FocalFeatureSpec, ...]` — `FocalFeatureSpec(kind, x, z, rot_deg, scale)` supporting `0`, `1` centered, `1` off-center/wall-hugging, or `2` twin flanking features, plus 4 static-batched vignettes (`fallen_statue`, `explorer_camp`, `ritual_sigil`, `floor_grate`).
  - `wall_sconces: tuple[WallSconceSpec, ...]` & `lighting_style` / `light_mult` — 5 `LIGHTING_STYLES` (`standard`, `wall_sconces`, `single_hearth`, `ruined_dim`, `oculus_shaft`) scaled by `LIGHTING_INTENSITY`.
  - `floor_zones: tuple[FloorZoneSpec, ...]` & `sample_floor_zones(x, z, zones)` — sunken canals + plank/stone bridges (`canal_bridge`), recessed central pit at `y = -0.42` with outer walkway rim flush at `y = 0.0` doorways (`sunken_arena`), and elevated `y = +0.48` terraces on doorless sides with 4-step stairs (`split_terrace`). `TombRoomWorldData.sample_ground()` and room prop/monster placement query `sample_floor_zones` so entities stand flush on stepped geometry.
  - `wall_features: tuple[WallFeatureSpec, ...]` — architectural reliefs (`burial_niches`, `wall_breach`, `crypt_grate`, `blind_arcade`) placed on doorless perimeter walls within `indoor_cutaway.WALL_BAND` so they automatically batch into `"N"/"S"/"E"/"W"` cutaway wall meshes. `wall_breach` also emits damp/moss floor bleed patches into `_ground_b`.
  - `interactives: list[RoomInteractiveSpec]` — lightweight, event-driven `[F]` props (`camp_journal`, `cold_shrine`, `alcove_lever`) with zero per-frame polling. Resolved via `TombRoomWorldData.find_nearby_interactive()` → `core/interactions.py` (`kind="tomb_interactive"`) → `TombDungeon.activate_room_interactive()` (e.g. `camp_journal` calls `sanctum_direction_hint(room_id)` to give a compass bearing toward the sanctum; `cold_shrine` restores health/buffs; `alcove_lever` opens/triggers room rewards).
- **Door-Connectivity Guarantee & Architectural Framing:**
  - `collect_layout_colliders()` + coarse-grid BFS `verify_doors_connected()` validate every generated room so fallen pillar shafts or off-center focal pieces can never soft-lock traversal between doors.
  - `TombScene._build_room_geometry()` frames doorways leading into `sun_sanctum` with ornate stepped boss-threshold arches, adds iron portcullis teeth / cracked keystones in ruined rooms, and lays processional floor runners in `colonnade_nave` and `split_terrace` rooms.

---

## 4. Peaceful Interiors, Elevator Illusion & Modular Prop Libraries

| Interior | Data Module | Scene Module | Key Features |
| :--- | :--- | :--- | :--- |
| **The Pinecrest Inn** | `world/tavern_data.py` | `world/tavern_scene.py`, `world/tavern_bar_visuals.py` | **2 floors**, Z-fighting-free red tartan carpets, upgraded **stone hearth** with running-bond masonry & mounted **moose antlers** (iron andirons, crisscrossed charred logs, pulsing embers, 9 layered flame tongues, rising sparks), **3-tier back-bar beverage display** (26 stoppered bottles behind Bramwell), **bar seating & warm pine cider** (`assets/tavern_bar.py` `TavernBarSession`: 4 sips, 5c cost, `sip_anim`), **6 procedural cross-stitch country samplers**, Notice Board, Darts, Poker Dice, 6 upstairs rooms with doors/windows/curtains/beds/personal stash. Rigid dynamic subtrees (hinged doors, window frames/landscapes/clouds/stars/walkers, and NPC torso/head assemblies) batch via `batch_static_bucket()` and free vertex buffers via `release_static_mesh_buffers()` on teardown (PR #430, `<300` visible `GeomNode`s). |
| **Crownwatch Library** | `world/library_data.py` | `world/library_scene.py` | Archive hall, Chronicle lectern (`HistoryBookUI`), flickering votive candle clusters on tables & brass lectern stands, day/night north window, 4 Librarians. |
| **Crownwatch Temple** | `world/temple_data.py` | `world/temple_scene.py` | Stained-glass sanctuary (Wizard's Portal lands the party mid-aisle at `TEMPLE_PORTAL_SPAWN` via `enter_interior("temple", spawn_override=...)`), golden votive altar candle clusters, oak pews, Brother Aldric (`ClericDialogUI`). |
| **Hollow Tree Fortress** | `world/fortress_data.py` | `world/fortress_scene.py` | Dark Forest hollow-bark hideout, treasure chest, explorer notes (`ui/fortress_ui.py`), planning-table votive candles, and a night-only crate table mid-floor on the rug between the door and the chest where the **Greenwood Fence** thieves (Vex-style cowled rogues, `_FENCE_THIEVES` / `FortressScene._build_fence_thief`) trade (`FORTRESS_FENCE_POS`, `is_near_fence`; see chapter 06 Recipe N). |
| **Sunken Bell-Shrine** | `world/bell_shrine_data.py` | `world/bell_shrine_scene.py` | Half-submerged tilted Romanesque tower in murky Lantern Fen swamp water. Features an eerie 28-candle melted votive altar in the Upper Belfry and a **20-second bare granite shaft elevator** (scrolling 12-ring shaft sleeve + streaking mist motes conveying immense subterranean depth without deep-world geometry) descending to the root-choked **Sunken Undercroft** and the **Desecrated Fane** portal. |
| **Crownwatch Castle** | `world/castle_data.py` | `world/castle_scene.py` | Spired overworld exterior (staggered ashlar masonry, quoins, slate roofs, stepped chimney bases, and walkable `BridgeDeck`s on the West-facing stone causeway & approach ramp) and the split-level interior (entry hall, grand stair, barracks, tavern, market, undercroft). The raised Throne Gallery holds a shared two-tier dais with the seated **King** (broad crimson-and-gold throne; red robe with blue stole/hem covering body and legs, ermine collar, golden crown, sceptre), the **Queen** (slender silver lancet throne, violet gown, long auburn hair, silver crown), two plumed palace guards with spear and shield at the far sides, and two braziers flanking the dais front. All of it is pure box geometry in `world/castle_royals.py` (`build_throne_room(span, fy, add_flame)`; spots/footprints live in `castle_data.py`: `KING_THRONE_X`, `QUEEN_THRONE_X`, `GUARD_SPOTS`, `BRAZIER_SPOTS`, `OBSTACLES`). A test (`test_crownwatch_throne_room_royals_have_no_z_fighting`) rejects any coplanar same-facing overlap, so new dais dressing must stay >= 0.012u off sibling faces. The Undercroft's West gate (slab, jamb pillars, black archway; wall pilasters are skipped within 3.6u of it so they cannot z-fight the left jamb) opens into the Crownwatch Catacombs. Entered via `enter_interior('castle')`; `world_data.castle_exit_pos` returns the player outside with the camera re-facing their front. |
| **Crownwatch Auction House** | `world/auction_hall_data.py` | `world/auction_hall_scene.py` | Zone `auction_hall`, entered from Crownwatch townhouse 0 (`is_near_auction_house_entrance`; exterior sign + lot board from `overworld_scene._add_auction_house_dressing`, board collider in `overworld_data`). Single timber-and-plaster salesroom (`HALL_HALF_X = 7.0`, `HALL_HALF_Z = 9.5`, `HALL_CEIL_Y = 14.6`): gallery benches facing a rostrum with **Auctioneer Perrin Vale**, three named gallery bidders (**Master Garrick**, **Vespera**, **Toren**), display plinths whose gems tint live from active listings, and a west-wall lot board (`[F]` opens `ui/auction_house_ui.py` directly). |
| **4 Specialty Shops** (`shop_tailor`, `shop_tanner`, `shop_lodge`, `shop_forge`) | `world/shop_sites.py`, `world/shop_hall_data.py` | `world/shop_hall_scene.py` | Four enterable specialty shops sharing one generic interior (`HALL_HALF_X = 5.2`, `HALL_HALF_Z = 6.2`, `HALL_CEIL_Y = 13.0`: south door, central counter, side display racks, themed with Faire-style props per `theme` in `"tudor_cloth"` — cloth bolts, tailor mannequins, tapestries, spool shelf & baskets; `"tudor_leather"` — rolled hides, stepped boots, bows/quivers, leather armor stands, framed wall hides & saddle horse; `"lodge"` — glowing balm flasks, field tools, strapped pelts, antler plaques & hearth; `"forge"` — Great Helm, ingots, plate armor stands, maces/pickaxes, heraldic wall shields, anvil & forge hearth): **Odalys' Needle & Thread** (Crownwatch townhouse 1), **Hobb's Tannery** (Crownwatch townhouse 3), **Kask Trapper's Lodge** (existing Boreal Trapper's Cabin, `rot_deg=204.0`), and **Brokk's Deepforge** (Dwarven Mountains). Door checks use `WorldData.shop_site_at`. |

> **Interior NPC Nameplate Cleanup & Prop Standoff Colliders (PR #386, #473):** Interior NPC nameplates are parented to the 3D scene (not the interior's `ui_root`). Every interior scene with NPCs (`auction_hall_scene.py`, `shop_hall_scene.py`, `castle_scene.py`, `library_scene.py`, `temple_scene.py`) explicitly frees its nameplates on teardown so leaving a building never leaves phantom plates floating in the next interior. All peaceful interiors, specialty shops (`shop_hall_data.py`), and dungeon rooms (`tomb_dungeon.py`) define tight AABB/circle prop and doorway jamb standoff colliders so players and allies cannot clip into counters, racks, altars, or door frames.

### Travelling Jester Stops (`world/shop_sites.py`)
`JESTER_STOPS` defines **9** flat clearings near biome fast-travel arrivals (Red-Rock Mesa, Emerald Valley, Alpine Peaks, Boreal Taiga, Golden Prairie, the Badlands, Coral Cove, Mushroom Hollow, Crownwatch Square). Each realm week, `WorldData.set_jester_week` relocates **Quill Marrowmere** using `jester_stop(week)` (never the same stop two weeks running).

### 3D Surface Relief (`texture-surfaces` conventions)
Flat walls, roofs and floors across Crownwatch houses, walkways, Castle, Temple, Pinecrest Inn, Forsaken Chapel, Lantern Fen, Cinderstead ruins & Scavenger Wagon (plus 3 crater-rim fires and 8 fires inside the burning ruins), Dwarven Mountains / Echoing Caverns slabs, Sunken Sun Tomb surrounding rock, doors, tombs and fish are built from **staggered running-bond tiles** (ashlar masonry, brick, shingle/slate, flagstone, planking, coarse sedimentary rock) with recessed shadow/mortar cores and interlocking quoins/trim, still obeying `>= 0.006u` face separation and merged into the chunk/bucket batches so relief costs zero extra draw calls. Player-pitched camps (`overworld_scene.spawn_player_camp`) batch their tent plus compact Cooking kettle, Forgecraft travel anvil, and Alchemy field alembic props into 2 static `GeomNode`s under `piv` (reclaimed on `remove_player_camp`, prompted via `"[F] Use Campfire"` in `core/interactions.py`). `world/door_props.emit_planked_door()` is the shared door builder, and `world/window_props.emit_pinecrest_window()` is the shared Z-fighting-free leaded-casement window builder across `tavern_scene.py`, `auction_hall_scene.py`, and `shop_hall_scene.py` (PR #387); Pinecrest Inn samplers are impasto oil paintings and Roman mosaics (`world/painted_art.py`, rendering vectorized `cross_stitch_art` subject grids onto zlib-cached Panda3D textures under `~/.mesa-adventure/cache/art_<hash[:14]>/`—pruning superseded `art_*` folders on first init just like `prop_chunks_*`—with matching Z-fighting-free frames).

### Modular Procedural Prop & Texture Libraries (`world/`)
To avoid one-off blocky geometry and keep draw calls batched at zero runtime cost, reusable 3D art lives in dedicated modules:
- **`world/candle_props.py`**: 5 compact 2–4 taper votive cluster variants (`duo_lean`, `trio_huddle`, `trio_stub`, `quartet_altar`, `duo_tall`), shared upright flickering flames (`spawn_candle_flames`, `animate_candle_flames`), and **The Waxen Monolith** (`add_waxen_monolith`, 8-hue amalgamated wax pillar with 22 fused ribs & 28 tapers).
- **`world/bottle_props.py`**: 10 stoppered glass vessel styles (`round_elixir`, `tall_wine`, `squat_jug`, `slender_vial`, `broad_flask`, `teardrop_draught`, `crystal_decanter`, `gourd_pot`, `apothecary_jar`, `tall_flagon`) deployed to the Grand Merchant Faire & Pinecrest Inn back-bar.
- **`world/statue_props.py`**: 5 Orthodox polychrome sanctuary statue varieties (`hierarch_blessing`, `monk_scroll`, `martyr_cross`, `seraph_orans`, `censer_deacon`) × 4 stained-glass church palettes (`crimson`, `sapphire`, `emerald`, `ochre`), ~`1.5u` tall with gilded halos.
- **`world/cross_stitch_art.py`**: 6 procedural woven-Aida-linen + raised `X`-stitch country samplers (`fruit_bowl`, `country_cottage`, `woodland_birds`, `meadow_pasture`, `orchard_harvest`, `songbird_wreath`) mounted on single quads inside 4-rail carved oak frames for zero Z-fighting.
- **`world/fog_gate.py`** & **`world/tomb_exteriors.py`**: Shared swirling fog-gate / glyph-monolith Panda3D textures and reusable dungeon portal exteriors shared between `overworld_scene.py` and `wiki/export.py`.
- **`world/fountain_props.py`**: reusable two-half stone fountain: `emit_fountain_stone(box, ...)` bakes the static basin into the scene's batched chunks, while a small animated water rig (unlit shader, cheap bobbing/ripple Entities) is spawned and culled separately. Authored at scale 1.0 (~2.8u basin) and scaled uniformly; variants include two-tier, single-tier and a wall-mounted lion-mask fountain.
- **`world/castle_garden.py`**: Crownwatch's sealed, purely scenic Royal Garden behind the castle's rear (+X) facade (gravel terrace, topiary, rose arbour, fountain plaza, parterres with pink-blossom trees, yew hedges, lion-mask wall fountain, iron-grille side windows; updated in PR #375). `emit_castle_garden(box, ...)` emits static geometry through a `box()` callback and returns the fountain specs for `fountain_props`; one solid `BoxCollider` (`garden_collider`, with `garden_core_collider`) keeps the player out. The keep's oak postern door is a placeholder; there is no interior access yet.
- **Badlands Bone Props (`world/overworld_scene.py`):** Blocky mesa/badlands spires were replaced with scattered fossilized **bone props** (PR #373, #376) and mirrored in `wiki/export.py`. PR #470 removed the fallen fossilized logs; their loop still draws from the shared `rng` so later biomes keep their placement.
  The brown slabs under them were removed (PR #490), so bones sit on the sand.
- **Caldera Lava Crags (PR #460):** the purple obsidian spires are now stepped basalt crags with molten craters, every third one an Orc lookout (mirrored in `wiki/export.py`). `FAST_TRAVEL_SPOTS["caldera"]` lands at `(-140, -122)`, and no crag is built within 6u of it.
- **`world/door_props.py`** & **`world/window_props.py`**: Shared planked-door builder (`emit_planked_door`) and Pinecrest leaded-casement window builder (`emit_pinecrest_window`, stepped `>= 0.012u` along wall normal with side shutters `0.015u` clear of casing) reused across `tavern_scene.py`, `auction_hall_scene.py`, and `shop_hall_scene.py`.
- **`world/book_rows.py`**: Crownwatch Library shelves use ONE textured quad per row of books instead of per-volume entities (was ~7.8k Entities and a multi-second `combine()`). `get_book_atlas()` caches a process-wide procedurally painted spine atlas (`ROW_VARIANTS` = 16 rows), `pick_row_window()` deterministically picks a variant/window snapped to a book boundary, and `BookRowMeshBuilder` accumulates all rows into a single static `Mesh` (calling `release_static_mesh_buffers()`). Valid because the camera is isometric-only.
- **`world/story_props.py`**: `build_story_prop(kind, rgb)` builds the story-chain pickups (satchel, journal, chart, shard, page, reliquary, heart). `main._update_story_props()` creates and destroys them as the quest log, pack, stash and zone change.
- **`world/indoor_cutaway.py`** (pure math, engine-free): cutaway camera for tomb rooms. When `world.camera_cutaway` is true `CameraRig` uses `CUTAWAY_FOV` (34°) / `CUTAWAY_DIST` and may sit up to `CUTAWAY_MARGIN` outside the room box. `classify_box` tags static boxes at build time (`"C"` ceiling, `"N"/"S"/"E"/"W"` wall, `"P<i>"` pillar, `None` always visible), the scene batches one mesh per tag, and at runtime only `.hide()/.show()` flip (camera-facing walls drop to `WALL_LOW_SCALE` rims, ceiling hidden, pillars between camera and player hidden), throttled to visible-set changes.

---

### Gallowmere Cemetery (`world/cemetery_data.py`, `cemetery_props.py`, PR #469)
A fenced graveyard on a raised plot in the far-west Lantern Fen (`CEMETERY_CENTER = (-178, 90)`), with varied headstones, a mausoleum, a ritual altar, dead trees and three exiled necromancers (dialogue only, apart from their story-quest parts).
- **One layout source:** `cemetery_data.py` feeds terrain (`cemetery_blend` levels the plot to `CEMETERY_GROUND_Y` and tints the ground), colliders (`add_cemetery_colliders`) and geometry (`build_cemetery`). It must not import `world.overworld_data`, which imports it.
- **Gate:** `[F]` toggles it (`WorldData.set_cemetery_gate`, which swaps box colliders through `add_box_collider` / `remove_box_collider`); `CemeteryGateVisual` eases the two live leaves. It will not close on someone inside the swing, and it is not saved (it stands open on load).

### Herb Garden (`world/garden_fence.py`, `garden_plot_visuals.py`)
A split-rail fenced bed in a sandy Emerald Valley clearing southeast of the inn (`BED_SITES[0] = (18, 122)`).
- **One layout source:** `garden_fence.py` (pure Python) feeds colliders (`add_fence_colliders`), the `GardenFenceVisual` geometry and `in_clearing`, which keeps scattered valley trees off the plot (checked after the scale draw so other trees do not move).
- **Gate:** the cemetery's mechanic turned to face west (`WorldData.set_garden_gate`, `gate_leaf_yaw`). It starts shut, is not saved and will not close on someone inside the swing.
- **Crop:** `WorldScene.sync_garden` rebuilds the plant only when the herb or growth stage changes.

---

## 5. Recipes

### Recipe A: Adding Static Props or a Landmark to an Existing Biome
1. **Visual Geometry (`world/overworld_scene.py`):** Inside the matching `WorldScene._props_<biome>()` method (called in order by `_populate_props()`), fetch the chunk batch parent via `lit = self._static_parent(px, pz, emissive=False)` (and `unlit = self._static_parent(px, pz, emissive=True)` for glowing lanterns/windows) and spawn `Entity(parent=lit, model="cube", position=..., scale=..., color=color.rgb32(...))`. It will automatically bake into 1 GPU draw call!
2. **Solid Collision (`world/overworld_data.py`):** If the player shouldn't walk through the prop, append `self.colliders.append(CircleCollider(px, pz, radius))` in `WorldData._populate_world()` **before** `self._rebuild_collider_grid()` runs.
3. **Discovery Banner & Map Pin (`world/overworld_data.py`):** Append `self.landmarks.append(Landmark("unique_id", "Display Name", "biome_id", px, pz, trigger_radius))` so approaching it awards landmark discovery and shows it on the map and Explorer's Guide!

---

### Recipe B: Creating a Brand-New Overworld Biome
Touch these 6 files in order:
1. **`world/overworld_data.py`**:
   - Define `NEWBIOME_CENTER = (x, z)` (pick coordinates within `[-200, +200]²` with ~60–80u spacing from neighbors) and `WATER_LEVEL_NEWBIOME`.
   - Append `"newbiome"` to `BIOME_IDS` (`L56`), `BIOME_DISPLAY_NAMES` (`L238`), and `FAST_TRAVEL_SPOTS` (`L118`).
   - Add its Gaussian weight lobe in `biome_weight_map(x, z)`, its terrain elevation term in `_landform_height(x, z)`, and its water height blend in `sample_water_level(x, z)`.
   - Add landmarks, colliders, `overworld_nodes` (ores), `overworld_herbs`, and `overworld_monsters` in `WorldData._populate_world()`.
2. **`world/overworld_scene.py`**:
   - Add terrain vertex color blending for `w["newbiome"]` inside `_build_terrain_chunks()`.
   - Populate signature trees/structures around `NEWBIOME_CENTER` in a new `_props_<biome>()` method called from `_populate_props()`.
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
1. **Create `world/<building>_data.py`:** Implement `<Building>WorldData` with `sample_ground(x, z)`, `resolve_collisions(x, z, player_radius)` (rectangular halls call `resolve_hall_collisions` in `world/hall_collision.py`), `is_near_exit(x, z)`, `find_nearby_npc(x, z)`, and `camera_bounds_for_pos(x, y, z)`.
2. **Create `world/<building>_scene.py`:** Build static walls/floor/roof into `lit_b` and `unlit_b`, call `_batch_bucket(...)` (2 draw calls total!), implement `update(time_s, time_of_day, show_ui)` and `set_active(active: bool)`.
3. **Place Exterior & Door Trigger in `world/overworld_data.py` & `overworld_scene.py`:** Add `<BUILDING>_EXTERIOR_CENTER`, exterior colliders + landmark, `is_near_<building>_entrance(px, pz)`, `<building>_exit_pos()`, and build the exterior façade in `WorldScene._populate_props()`.
4. **Wire into `main.py`:**
   - Instantiate `self.<building>_data` and `self.<building>_scene` in `MesaUrsinaApp.__init__`.
   - Add `"<building>"` to `is_indoor_safe_zone` (`L281`) and `active_world` (`L284`).
   - Add `enter_<building>()` and `exit_<building>()` (copy `enter_temple` / `exit_temple` at `L683–L731`).
   - Add `[F]` door checks in `_handle_contextual_action()` and `_compute_contextual_hint()`, plus a `_tick_zone_<building>` method dispatched from `_tick_zone()`.
