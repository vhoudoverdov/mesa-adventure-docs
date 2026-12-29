# 09 — The Far Shore (Expansion Region)

The **Far Shore** is a high-level (`Lv 60+`) maritime expansion continent across the southern sea (`world/farshore_data.py`, `world/farshore_props.py`, `world/hearthwind_props.py`, `core/far_shore.py`, `core/far_shore_life.py`, `core/far_shore_sim.py`), integrated into the existing overworld and single-file save via strict `SPLIT_X = 1000.0` coordinate isolation.

---

## 1. Region Architecture & Spatial Isolation (`SPLIT_X = 1000.0`)

- **One World, One Save, One Economy:** The mainland Realm spans `X, Z ∈ [-230, +230]`, while the Far Shore occupies a `300 × 300u` expanse centered at `CENTER_X = 2000.0` (`X ∈ [1850, 2150]`, `Z ∈ [-150, +150]`). Nothing is simulated or meshed in the sea gap between them, and no entity can walk or swim across `SPLIT_X = 1000.0`.
- **Transparent Terrain Dispatch:** `world/overworld_data.py` checks `farshore.is_far(x)` (`x > SPLIT_X`) on terrain height, water level, biome weights, dominant biome, and world-clamp queries, dispatching transparently to `world/farshore_data.py` (`BIOME_IDS = ("farshore", "savannah")`).
- **Travel, Respawn & Realm Isolation:**
  - **Navigator Orlan's Sailboat** is the sole passage between Coral Cove and Wyrmfall Strand. `[U]` Fast Travel (across `SPLIT_X`) and `WizardPortal` are refused on the Far Shore, and loading a save always starts on the mainland (`--biome farshore` boots directly on the beach for development).
  - A player **KO** on the Far Shore respawns on Wyrmfall Strand's landing beach rather than Crownwatch Temple.
  - Realm-only ambient systems (`BloodMoonSim`, mainland `WeatherFronts` rain streaks, mainland `MMOSimulator` explorer patrols, and mainland `FullMapOverlay` / `OverworldMiniMap` layers) check `farshore.is_far(px)` so mainland events never leak across the sea.
- **Streaming & Colliders:** Terrain chunks, static prop chunks, and monster rigs stream and distance-cull automatically using the same `WorldScene` pipeline as the mainland. Open savannah grass tufts and ribcage bones have no colliders; solid colliders are registered for the landing jetty, **Hearthwind Camp** yurts/tusk-gate/racks, and the two **Far Shore Frontier Footholds** (`wyrmfall_beachhead`, `ember_redoubt`).

---

## 2. Geography & Lv 60+ Wildlife (`world/farshore_data.py`, `visuals/savannah.py`, `visuals/dragons.py`)

```text
 z=+150  ▲▲▲▲▲▲▲▲▲▲▲▲▲▲  red rim-rock bluffs (region edge)  ▲▲▲▲▲▲▲▲▲▲▲▲▲▲
         ▲                                                               ▲
         ▲     ○        ░░ tall dry gold grass ░░     ○      ⛺ ⛺       ▲  ⛺ Hearthwind Camp
         ▲          ○                                       ⛺ ♨ ⛺      ▲  ○  6 Waterholes
         ▲   ⚔ Wyrmfall               ○                  ⚔ Ember        ▲  ⚔  2 Frontier Forts
         ▲     Beachhead       🐉         🐉         🐉    Redoubt       ▲  🐉 Lv 60+ Giants
 z≈-38   ▲ ~~~~~~~~~~~~~~~~~~~~~~~ dune crest ~~~~~~~~~~~~~~~~~~~~~~~~~~ ▲
 z≈-50     . . . . . . WYRMFALL STRAND: pale sand, bones, ★ landing . . .
 z≈-56   ≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈ jetty ║ ship ≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈
 z=-150  ≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈ open sea ≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈
```

Five high-level savannah species (`farshore_data.WILDLIFE_SPAWNS`) roam inland of Wyrmfall Strand:
- **Green Dragon (`green_dragon`, Lv 63 elite `Beast`):** Giant apex predator rendered out to `100u` (`_GIANTS` in `assets/combat/visuals.py`), breathing sweeping cones of `dragon_fire` projectiles between `3.6u` and `13.0u`. Three hold the plain ~`40u` inland of the landing beach.
- **Ironhorn (`ironhorn`), Scavenger (`scavenger`), Ember Cobra (`ember_cobra`) & Grass Python (`grass_python`):** Migratory herd beasts, pack carrion-hunters, and venomous savannah serpents built in `assets/monsters/visuals/savannah.py`, clustering around waterholes and drifting across sectors with `FarShoreSim`.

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

## 4. Hearthwind Camp, Waterholes & Far Shore Footholds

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

### Living Savannah & Overseas Frontier Footholds (`core/far_shore_sim.py`, `core/frontier_outposts_site.py`)
- **Hourly Savannah Simulation (`EmergenceManager.far_shore_sim`):** Tracks `waterhole_level` wet/dry cycles, nomadic `herd_sector` drift (`core/far_shore_life.py` `sync_wildlife()` shifts live Ironhorn home anchors across `HERD_HOMES`), `dragon_restlessness`, and cross-sea trade multipliers (`hearthwind_staple_demand`, `crownwatch_exotic_demand`), coupled with `hearthwind` standing in `FactionStandingSim`.
- **Two Far Shore Frontier Footholds (`FAR_SHORE_OUTPOST_SITES`):** **Wyrmfall Beachhead** `(1954, -22)` and **Ember Redoubt** `(2068, 28)` extend the 5-tier frontier struggle overseas (`ALL_OUTPOST_SITES = 8`, keeping `clear_half_x = clear_half_z = 8.9` free of savannah props via `in_outpost_clearing`). They build the same T2–T5 `FortEnclosure` palisades, gates, stone/dread towers, and `FortPaths` gate routing as mainland forts (with no campfires), require a **Marshal's Commission** (2+ mainland T5 Citadels or a Grand Siege win) to charter, accept overseas regiment transfers (`ship_regiment()`), and project `"wyrm"` pressure into `dragon_restlessness` when held as unsabotaged Monster T5 Bastions.

---

## 5. Extension Cookbook & Guardrails

When adding terrain features, props, spawns, or mechanics touching the Far Shore:
1. **Never Straddle `SPLIT_X = 1000.0`:** Vectorized NumPy height/biome queries in `world/overworld_data.py` dispatch once per call on `x > SPLIT_X`; keep mainland (`[-230, +230]`) and Far Shore (`[1850, 2150]`) sample arrays strictly separate.
2. **Guard Player-Centered Realm Systems:** Any overworld spawner, weather effect, teleport, or HUD map layer acting around `(px, pz)` must check `farshore.is_far(px)` (`world/farshore_data.py`).
3. **Keep Fort Clearings Open:** Check `in_outpost_clearing(x, z)` when scattering savannah grass, bones, or rocks so props never clip into `wyrmfall_beachhead` or `ember_redoubt` walls and gates.
4. **Maintain Lv 60+ & Tier-4 Tuning:** Tune new Far Shore monsters for `Lv 60+` (`core/leveling.py`) and gate new gathering nodes at `required_tool_tier = 4`, then run `.venv\Scripts\python.exe tools\qa\run_all.py` and `.venv\Scripts\python.exe -m unittest -q -b tests/test_far_shore.py`.
