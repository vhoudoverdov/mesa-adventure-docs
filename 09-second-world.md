# 09 — The Far Shore (Expansion Region)

The **Far Shore** is a high-level (`Lv 60+`) maritime expansion continent across the southern sea (`world/farshore_data.py`, `world/farshore_props.py`, `world/hearthwind_props.py`, `world/jungle_props.py`, `world/flats_data.py`, `world/flats_props.py`, `core/far_shore.py`, `core/far_shore_life.py`, `core/far_shore_sim.py`), integrated into the existing overworld and single-file save via strict `SPLIT_X = 1000.0` coordinate isolation.

---

## 1. Region Architecture & Spatial Isolation (`SPLIT_X = 1000.0`)

- **One World, One Save, One Economy:** The mainland Realm spans `X, Z ∈ [-230, +230]`, while the Far Shore occupies `X ∈ [1625, 2225]`, `Z ∈ [-150, +300]` around `(CENTER_X = 2000.0, CENTER_Z = 75.0)`; `WEST_EXTRA = 150.0` adds the Drowning Flats beyond the western ridge, so maps use `MAP_X` / `MAP_HALF_X` rather than the centre. Nothing is simulated or meshed in the sea gap between them, and no entity can walk or swim across `SPLIT_X = 1000.0`.
- **Transparent Terrain Dispatch:** `world/overworld_data.py` checks `farshore.is_far(x)` (`x > SPLIT_X`) on terrain height, water level, biome weights, dominant biome, and world-clamp queries, dispatching transparently to `world/farshore_data.py` (`BIOME_IDS = ("farshore", "savannah", "jungle", "flats")`).
- **Travel, Respawn & Realm Isolation:**
  - **Navigator Orlan's Sailboat** is the sole passage between Coral Cove and Wyrmfall Strand. Fast travel from the Full Map (across `SPLIT_X`) and `WizardPortal` are refused on the Far Shore, and loading a save always starts on the mainland (`--biome farshore` boots directly on the beach for development).
  - A player **KO** on the Far Shore respawns on Wyrmfall Strand's landing beach rather than Crownwatch Temple.
  - Realm-only ambient systems (`BloodMoonSim`, mainland `WeatherFronts` rain streaks, mainland `MMOSimulator` explorer patrols, and mainland `FullMapOverlay` / `OverworldMiniMap` layers) check `farshore.is_far(px)` so mainland events never leak across the sea.
- **Streaming & Colliders:** Terrain chunks, static prop chunks, and monster rigs stream and distance-cull automatically using the same `WorldScene` pipeline as the mainland. Open savannah grass tufts, bromeliads, ground ferns, and ribcage bones have no colliders; solid colliders are registered for the landing jetty, **Hearthwind Camp** yurts/tusk-gate/racks, and Primeval Jungle canopy tree trunks (`JUNGLE_TREES`), curved palms (`jungle_palm`), tree ferns (`tree_fern`), and rotated fallen logs (`mossy_log`).

---

## 2. Geography & Lv 60+ Wildlife (`world/farshore_data.py`, `visuals/savannah.py`, `visuals/dragons.py`)

```text
 z=+150  ▲▲▲▲▲▲▲▲▲▲▲▲▲▲  red rim-rock bluffs (region edge)  ▲▲▲▲▲▲▲▲▲▲▲▲▲▲
         ▲                                                               ▲
         ▲     ○        ░░ tall dry gold grass ░░     ○      ⛺ ⛺       ▲  ⛺ Hearthwind Camp
         ▲          ○                                       ⛺ ♨ ⛺      ▲  ○  6 Waterholes
         ▲                            ○                                 ▲
         ▲                     🐉         🐉         🐉                  ▲  🐉 Lv 60+ Giants
 z≈-38   ▲ ~~~~~~~~~~~~~~~~~~~~~~~ dune crest ~~~~~~~~~~~~~~~~~~~~~~~~~~ ▲
 z≈-50     . . . . . . WYRMFALL STRAND: pale sand, bones, ★ landing . . .
 z≈-56   ≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈ jetty ║ ship ≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈
 z=-150  ≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈ open sea ≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈
```

Five high-level savannah species (`farshore_data.WILDLIFE_SPAWNS`) roam inland of Wyrmfall Strand:
- **Green Dragon (`green_dragon`, Lv 63 elite `Beast`):** Giant apex predator rendered out to `100u` (`_GIANTS` in `assets/combat/visuals.py`), breathing sweeping cones of `dragon_fire` projectiles between `3.6u` and `13.0u`. Three hold the plain ~`40u` inland of the landing beach.
- **Ironhorn (`ironhorn`), Scavenger (`scavenger`), Ember Cobra (`ember_cobra`) & Grass Python (`grass_python`):** Migratory herd beasts, pack carrion-hunters, and venomous savannah serpents built in `assets/monsters/visuals/savannah.py`, clustering around waterholes and drifting across sectors with `FarShoreSim`.

### Primeval Jungle (`jungle`, `Z ≈ 136..285`, `world/jungle_props.py`, `assets/monsters/dinosaurs.py`)
North of the Ember Savannah, dry golden grass blends smoothly across a `36u` ecotone (`jungle_weight`) into humid, jade-misted **Primeval Jungle** (`Mist Lagoon` landmark, 3 sunken jungle lagoons `JUNGLE_PONDS`, dark volcanic northern rim cliffs, 74 emergent 8-puff canopy giants with buttress roots and hanging vines, curved palms, two-tier tree ferns, bromeliad fern rosettes, mossy logs, and 1,100 ground ferns):
- **Four `Lv 64–68` Dinosaurs (`JUNGLE_SPAWNS`, `assets/monsters/visuals/dinosaurs.py`, `_GIANTS`):**
  - **Jungle Raptor (`raptor`, Lv 64 skirmisher):** Two-legged pack hunter with sickle claws and feathered crest; calls packmates, flanks, and leaps in with a pounce.
  - **Frilled Spitter (`spitter`, Lv 65 elite caster):** Crested bipedal dilophosaur that snaps open a bright neck frill before spitting venomous globs (`archmage_venom_mist`).
  - **Thornback (`thornback`, Lv 66 elite brute, passive):** Four-legged armored stegosaur with dorsal plates that coils and swings a four-spiked tail slam when provoked.
  - **Tyrant Rex (`tyrant_rex`, Lv 68 elite brute):** Towering bipedal apex predator patrolling the deep northern basin with a roaring windup before a crushing bite.
- **Botanicals, Lagoon Fish & Campfire Dishes (Tier 4 Masterwork Tools):**
  - **5 native jungle herbs** across 18 wild nodes (`giant_silver_fern`, `bloodleaf_ginger`, `amber_orchid`, `crimson_pitcher`, `moonvine_blossom`), wired into Alchemy `HERB_ASPECTS`, `core/ecology.py` (`herb:jungle`), and Far Shore maritime trade (`is_far_good`).
  - **3 native lagoon fish** (`amber_alligator_gar`, `primeval_arowana`, `fossil_dunkle`; `fish:jungle`) and **4 campfire dishes** (`amber_gar_fern_stew`, `arowana_ginger_pot`, `jungle_pitcher_bisque`, `primeval_dunkle_feast`).

### The Drowning Flats (`flats`, `world/flats_data.py`, `world/flats_props.py`, `assets/monsters/drowning_flats.py`)
A north-south basin of mud, coral and wrecks west of both the savannah and the jungle, entered through four low `PASSES` in the western ridge.

- **The tide keeps to the clock:** `tide_at(hour)` gives the water level, from `LOW_TIDE = -1.15` to `HIGH_TIDE = 0.0` (level with the open sea, so nothing outside the basin floods). `main` calls `flats.set_hour(time_of_day)` every frame, and `TIDE.level` is what terrain, water, fishing and mining read.

  | Hours | Phase | Ground |
  | :--- | :--- | :--- |
  | 10:00–14:00 | `low` | Bare mud; only the four pools and the Tidemother's pit hold water |
  | 14:00–17:00 | `rising` | Channels flood first |
  | 17:00–07:00 | `high` | Drowned, except seven rock `ISLANDS` and the wreck decks |
  | 07:00–10:00 | `falling` | Draining |

- **Reading it in play:** the minimap header shows the phase, and a toast announces each turn plus a warning in the last hour of low water (`tide_notice`).
- **Wreck decks and seams:** three wrecks carry locked chests on decks that only a water walker at high tide can reach. Seven pearl, silver and gold seams can be mined only while bare. Water Walking warns `15s` before it ends and lets the feet sink.
- **Hunters:** all are fast in water and slow on mud, and every special attack is announced.

  | Species | Level | Behaviour |
  | :--- | :---: | :--- |
  | Reef Lobster (`reef_lobster`) | 65 | Outpaces a wading sprint; grabs and holds for `1.5s` while others close in |
  | Mud Crayfish (`mud_crayfish`) | 63 | Waits in a burrow, bursts out, rams (shove), flicks away when struck, digs back in at home |
  | Sea Scorpion (`sea_scorpion`, elite) | 66 | Circles, then stabs; hunts only in water and crawls for its pool when stranded |
  | Trapjaw Worm (`trapjaw_worm`) | 64 | Buried; bites straight up where its prey stood, but not through rock or decking |
  | Old Tidemother (`tidemother`, boss) | 70 | Penned and armoured in her pit at low tide, free at high; sends a wave that islands block |

- **Catches and dishes (Tier 4 rod):** `mudbank_flounder`, `ripcurrent_barracuda` and `drowned_king_eel`; `black_tide_pearl` and `saltglass_silver`; `low_water_flounder` and `drowned_king_chowder`.
- **Development:** `--biome flats` boots there. Tests: `tests/test_drowning_flats.py`.

---

## 3. Orlan's Southern Chart & Voyage (`core/far_shore.py`)

Navigator Orlan (`coral_navigator_orlan`, Coral Cove shoreline `(43.0, 0.01, -157.0)`) sailed the southern reef passage once before losing the chart when the Lantern Fen abbey sank.

| Step | Behavior |
| :--- | :--- |
| **Discovery** | Orlan's dialogue names the lost chart, the sunken abbey, and its abbot (no quest-log clutter). |
| **Chart Drop** | Defeating **The Drowned Abbot** (Sanctum boss of **Desecrated Fane** beneath Sunken Bell-Shrine) grants *Orlan's Southern Chart* (`quest_sea_chart`, readable via right-click `LetterUI`). If the pack is full, `chart_owed = True` holds it until a slot frees up. |
| **Save Compatibility** | Saves predating `far_shore` start with `chart_owed = True` and receive the chart automatically on load or when speaking to Orlan with a free pack slot. |
| **Permanent Passage** | Talking to Orlan with `quest_sea_chart` hands over the chart, sets `unlocked = True` permanently in `PlayerProfile.far_shore` (`chart_owed`, `chart_found`, `unlocked`), and enables round-trip voyages between Coral Cove and Wyrmfall Strand (`VOYAGE_SPOTS`). |

---

## 4. Hearthwind Camp & Waterholes

### Hearthwind Camp (`world/hearthwind_props.py`, `core/far_shore_life.py`)
On the north-east edge of the Ember Savannah live the nomadic **Hearthwind clans** — round felt yurts, hide lean-tos, drying racks, horn-and-bone totems, and a central communal fire, with zero stone masonry or Crownwatch storefronts:

| Resident | Role | Guidance & Interaction |
| :--- | :--- | :--- |
| **Hearthmother Tavra** | Clan speaker & fire-keeper | Welcomes guests, explains savannah customs and dragon territories, and barters for realm staples (`staple_offer` / `barter_staple`) |
| **Korrun Longstride** | Spear hunter | Tracks Ironhorn herds, Scavenger packs, and savannah serpents |
| **Nim Reedfoot** | Waterhole angler | Points anglers to the three native waterhole fish and Tier 4 rod requirement |
| **Old Peshka** | Hide-worker & gatherer | Explains Tier 4 Masterwork pickaxe and sickle requirements out on the plain |

### Masterwork Gathering & Waterholes
Every Far Shore resource requires a **Tier 4 Masterwork tool** (`Starweave Deep-Water Rod`, `Sunstone War-Pickaxe`, `Sunstone Botanist's Sickle`):
- **Six Savannah Waterholes:** Sunken reed-rimmed ponds where nearby wildlife gathers to drink and anglers catch three native species: **Dustwallow Lungfish** (`uncommon`), **Redtusk Tigerfish** (`rare`), and **Sunwell Sovereign** (`mythic`).
- **Minerals & Botanicals:** High-tier ore veins (`ORE_NODES`) and herb spawns (`HERB_NODES`) scattered across the bluffs and plain.

### Living Savannah (`core/far_shore_sim.py`)
- **Hourly Savannah Simulation (`EmergenceManager.far_shore_sim`):** Tracks `waterhole_level` wet/dry cycles, nomadic `herd_sector` drift (`core/far_shore_life.py` `sync_wildlife()` shifts live Ironhorn home anchors across `HERD_HOMES`), `dragon_restlessness`, and cross-sea trade multipliers (`hearthwind_staple_demand`, `crownwatch_exotic_demand`), coupled with `hearthwind` standing in `FactionStandingSim`.

---

## 5. Extension Cookbook & Guardrails

When adding terrain features, props, spawns, or mechanics touching the Far Shore:
1. **Never Straddle `SPLIT_X = 1000.0`:** Vectorized NumPy height/biome queries in `world/overworld_data.py` dispatch once per call on `x > SPLIT_X`; keep mainland (`[-230, +230]`) and Far Shore (`[1625, 2225]`) sample arrays strictly separate.
2. **Guard Player-Centered Realm Systems:** Any overworld spawner, weather effect, teleport, or HUD map layer acting around `(px, pz)` must check `farshore.is_far(px)` (`world/farshore_data.py`).
3. **Maintain Lv 60+ & Tier-4 Tuning:** Tune new Far Shore monsters for `Lv 60+` (`core/leveling.py`) and gate new gathering nodes at `required_tool_tier = 4`, then run `.venv\Scripts\python.exe tools\qa\run_all.py` and `.venv\Scripts\python.exe -m unittest -q -b tests/test_far_shore.py`.
