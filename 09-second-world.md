# 09 — The Far Shore (Expansion)

> **Status:** the first slice (the voyage, the landing and its savannah) is built, and §D adds the first settlement. **The approach changed:** instead of a second world that loads and unloads, the Far Shore is a distant **region** of the existing world. §A and §B below are current. The numbered sections that follow are the earlier separate-world sketch, kept for reference.

## A. The Region Approach

- One world, one save, one economy. The Far Shore is a 300×300u rectangle centred on `x = 2000`; the realm spans `x = -230..230`. Nothing is computed between them and nobody can walk or swim across.
- Navigator Orlan sails the player both ways, once the lost chart is returned (§C). There is no level lock; the content is tuned for 60+. Fast travel and Wizard's Portal do not cross, camps offer no teleport, and the Blood Moon raises nothing there. A KO on the far side wakes you on the beach.
- The region has its own heightfield, water and ground colours (`world/farshore_data.py`). `overworld_data` terrain queries hand off to it by `x`, so existing callers are unchanged.
- Scenery, terrain and monster rigs already stream by distance, so nothing needs unloading. None of the region's scenery (grass, bones) is solid.

## B. Landscape: First Slice

```
 z=+150  ▲▲▲▲▲▲▲▲▲  red rim-rock bluffs (region edge)  ▲▲▲▲▲▲▲▲▲
         ▲                                                      ▲
         ▲        EMBER SAVANNAH: open dry gold grass and       ▲
         ▲        the bones of very large things                ▲
 z≈-10   ▲              🐉           🐉           🐉             ▲
         ▲                  (~40u inland of the landing)        ▲
 z≈-38   ▲ ~~~ dune crest ~~~                                   ▲
 z≈-50     . . . WYRMFALL STRAND: pale sand, bones, ★ landing . . .
 z≈-56   ≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈ jetty ║ ship ≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈
 z=-150  ≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈ open sea ≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈≈
```

**Scale:** this is a different category from the realm. Ordinary creatures here are giants. The first is the **Green Dragon** (level 63, about mid-boss strength by realm standards), which breathes a spread of fire. Three hold the ground just inland: visible on landing, and not hostile until approached.

## C. Lore and Quest: the Lost Chart

Orlan made the southern crossing once. They sent the only chart of the reef passage to the abbey, and the abbey went under the swamp with its abbot.

| Step | What happens |
| :--- | :--- |
| Learn of it | Coral Cove Orlan's dialogue names the chart, the abbey and the abbot. There is no quest-log entry. |
| Find it | The **Drowned Abbot** yields *Orlan's Southern Chart* (`quest_sea_chart`, readable). With a full pack it stays owed. |
| Existing saves | A save with no `far_shore` entry is owed the chart and receives it as soon as a slot is free (tried on load and when talking to Orlan). |
| Unlock | Talking to Orlan with the chart hands it over and offers passage. The unlock is permanent. |

State: `PlayerProfile.far_shore` (`core/far_shore.py`): `chart_owed`, `chart_found`, `unlocked`. Both shores have the same five-seat sailboat.

**Not saved:** position. Loading a save always starts in the realm.

**Later slices:** what lies past the savannah, more species, loot worthy of the level and quests. The first settlement is §D.

## D. The Hearthwind Camp and the Waterholes

The first people of the Far Shore live on the north-east edge of the Ember Savannah, as far from the landing as the grass goes. Arriving should feel like reaching a second world's first shelter: giants on the plain behind you, then smoke, felt and fur.

```
 z=+150  ▲▲▲▲▲▲▲▲▲▲▲▲▲▲▲▲▲▲▲▲▲▲▲▲▲▲▲▲▲▲▲▲▲▲▲▲▲▲▲▲▲▲▲▲▲
         ▲                                                ▲
         ▲     ○        ░░ tall grass ░░     ○   ⛺ ⛺     ▲  ⛺ Hearthwind Camp
         ▲          ○                            ⛺ ♨ ⛺   ▲
         ▲                      ○                         ▲
         ▲    ○                                   ○       ▲  ○  waterholes
         ▲              🐉      🐉    🐉                   ▲
         . . . . . . . . . . . . . ★ landing . . . . . . . .
```

**The people.** The Hearthwind clans are hunters and herders who never built in stone, because the herds move and they move with them. Round felt yurts, hide lean-tos, one great fire, racks of drying meat, stretched pelts, and horn-and-bone posts. Everyone wears animal pelts, bare-headed and bare-armed in the savannah heat. It is deliberately far less developed than Crownwatch: no paving, no shop fronts, no library.

| Resident | Who they are | What they point the player to |
| :--- | :--- | :--- |
| Hearthmother Tavra | Keeps the fire and speaks for the camp | The camp, the dragons, the manners of guests |
| Korrun Longstride | Spear hunter | Ironhorns, scavenger packs, the grass snakes |
| Nim Reedfoot | Young angler | The three waterhole fish and the rod they take |
| Old Peshka | Hide-worker and gatherer | The tools needed for herbs and stone out here |

**Waterholes.** Water is scarce, so each pond matters: a sunken bowl with a damp rim and reeds. Animals nearby walk down to drink, which makes a pond both a fishing spot and a place to be careful.

**Masterwork gathering.** Everything gathered on the Far Shore needs the fourth and highest tool tier.

| Fish | Rarity | Needs |
| :--- | :--- | :--- |
| Dustwallow Lungfish | Uncommon | Starweave Deep-Water Rod |
| Redtusk Tigerfish | Rare | Starweave Deep-Water Rod |
| Sunwell Sovereign | Mythic | Starweave Deep-Water Rod |

Ore veins take the Sunstone Masterwork Pickaxe and herbs the Sunstone Botanist's Sickle. The plants and minerals are realm species for now; species native to the Far Shore are a later slice.

**Living-world layer (`core/far_shore_sim.py`, `core/far_shore_life.py`, `core/factions.py`, PR #521, #530):** `EmergenceManager.far_shore_sim` runs a zero-GPU hourly Ember Savannah simulation (`waterhole_level` wet/dry cycle, nomadic `herd_sector` drift, dragon restlessness, and cross-sea maritime demand multipliers), while `FactionStandingSim` tracks `hearthwind` clan standing (`Hostile` → `Sworn`) and feeds `#far_shore_rumor#` / `#faction_rumor#` into NPC speech. `core/far_shore_life.py` wires the sim onto the live savannah: `sync_wildlife()` migrates Ironhorn herds to `farshore.HERD_HOMES[herd_sector]` and updates Green Dragon restlessness, while `staple_offer()` / `barter_staple()` let Hearthwind clans buy realm staples at `hearthwind_staple_demand`.

**Far Shore Frontier Footholds (`core/frontier_outposts_site.py`, `world/farshore_data.py`, PR #544):** Two level 60+ footholds — `wyrmfall_beachhead` `(1954, -22)` and `ember_redoubt` `(2068, 28)` (`FAR_SHORE_OUTPOST_SITES`, scenery kept clear via `in_outpost_clearing`) — extend the frontier tug-of-war overseas without altering near-side `frontline_counts()`. Chartering them requires a **Marshal's Commission** (2+ near-side T5 Citadels or a Grand Siege victory); veteran regiments can be shipped across the sea from chartered near-side forts (`ship_regiment()`), and if both footholds sit as unsabotaged Monster T5 Bastions they drive up `dragon_restlessness` and depress `crownwatch_exotic_demand`.

**Not in this slice:** physical Hearthwind vendors, quests, hides and fur armour, a place to rest, and fast travel to the camp. Each is a natural next step.

---

# Earlier Sketch: A Separate World

## 1. Goal

Late in the game, the player sails with **Navigator Orlan** from Coral Cove to a second, self-contained world.

| Requirement | Meaning |
| :--- | :--- |
| **End-game** | Sailing is earned, not available from the start. |
| **One world loaded** | Departing releases the old world's scene and data, so memory stays close to a single-world game. |
| **No gameplay cost** | A world you are not in is never rendered and costs nothing per frame. |
| **Any number of worlds** | Adding a third world is registration plus content, with no new branches in `main.py`. |

Non-goals: seeing one world from the other, a playable sea between them, and loading two worlds at once.

## 2. Where the Game Stands Today

The game assumes exactly one world. These are the blockers.

| Area | Today | Why it matters |
| :--- | :--- | :--- |
| **Overworld lifetime** | `main.py` builds `WorldData` and `WorldScene` once. The `"overworld"` `ZoneSpec` has no `scene_factory` and never unloads. | Nothing can release it. |
| **Scene teardown** | `WorldScene` has no `destroy()`. `ZoneRegistry.unload_scene` would only disable its root. | This has to be written and tested. |
| **Screen-space leftovers** | NPC nameplates hang from `camera.ui` (`WorldScene._npc_ui_root`), not from the scene root. | Destroying the root alone leaks them. |
| **World data lifetime** | `unload_scene` deliberately keeps `*WorldData`. Interior data objects and `self._dungeons` are held on the app. | A world switch must drop all of it. |
| **Terrain** | `sample_terrain_height`, `sample_water_level`, `biome_weights` and `dominant_biome` are module functions in `world/overworld_data.py` over fixed biome constants, with module-level puddle and ground caches. Monsters, combat, the player, the map and the scene call them directly. | A second landmass needs its own answers to the same calls. |
| **Prop disk cache** | `_resolve_prop_cache_dir` deletes every other `prop_chunks_*` directory. | Two worlds would evict each other and rebake on every voyage. |
| **Saves** | `PlayerProfile` has no current world. Camps are bare coordinates, and the game starts at `--biome`. | A save cannot say which world you are in. |
| **Living world** | One `EmergenceManager`, built around this realm's biomes, NPCs and roster. | Each world needs a decision about what runs while you are away. |
| **Defeat** | Outside tombs, a KO wakes you in Crownwatch Temple. | World 2 needs its own respawn point. |

## 3. Proposed Shape

### 3.1 Player state and world state

The player keeps one `PlayerProfile`. Everything tied to a place moves behind a world boundary.

| Travels with the player | Stays with its world |
| :--- | :--- |
| Level, XP, stats, spellbook, action bar | `WorldData`, `WorldScene`, interiors, dungeons |
| Inventory, currency | NPCs, shop keepers, NPC purses |
| Professions, Catch Book | `EmergenceManager` (markets, ecology, guilds, events) |
| Mercenary and roster, familiar | Camps, discovered landmarks, garden, pond |
| Quest log | Inn room and stash |

### 3.2 One object owns a loaded world

```python
@dataclass(frozen=True)
class WorldSpec:                    # pure Python, cheap, always registered
    world_id: str                   # "realm", "southern"
    load: Callable[[], "LoadedWorld"]
    arrival_spawn: tuple[float, float, float]
    respawn_zone: str

class LoadedWorld:                  # exactly one alive at a time
    data: WorldData
    zones: ZoneRegistry             # overworld + this world's interiors and dungeons
    atmosphere: AtmosphereController
    def destroy(self) -> None: ...
```

The rule that makes reclamation work: **anything world-specific is reachable only through `app.world`.** Dropping that one reference drops the world. Each extra reference (a cached NPC list, a callback, a module global) is a leak.

`"overworld"` keeps meaning "the outdoor zone of the current world". `world_id` is a separate axis, so existing `current_zone == "overworld"` checks and saves keep working.

### 3.3 Terrain

Keep the existing call sites. Turn the module functions into a thin facade that delegates to the active world's terrain provider. Each provider owns its biome table, heightfield and caches, and releases them on `destroy()`. Threading a world argument through every caller is the alternative, and it is a much larger change for no gameplay benefit while only one world is ever loaded.

### 3.4 Voyage sequence

1. **Gate.** Refuse while a merc errand is out, during a timed effect such as Archmage's Stop, or away from Orlan.
2. **Confirm**, then raise an opaque voyage screen.
3. **Settle** the departing world: close modals, cancel fishing and mining, clear projectiles, leave interiors, save.
4. **Unhook** what points into the world: the `set_active_*` providers, market purse bindings, vendor hooks, story props, the map texture, combat targets.
5. **Destroy** the old world, then `gc.collect()` and `flush_panda_state_caches(flush_geom_cache=True)`.
6. **Build** the destination, rebind providers, place the player and mercenary.
7. **Save** `current_world` and lower the screen.

The old world is destroyed **before** the new one is built, so peak memory does not double. A failed build must fall back to reloading the departed world.

### 3.5 Time passing while away

Recommended default: **freeze, then catch up**. An absent world records the game-hour you left. On return it advances its sims by the elapsed time, capped (for example at one in-game week). This costs nothing while away, scales to any number of worlds, and needs no world data in memory. The voyage screen hides the catch-up.

### 3.6 Saves

```json
{
  "current_world": "realm",
  "worlds": { "southern": { "left_at_hour": 0, "emergence": {}, "npc_purses": {}, "player_camps": [] } }
}
```

The first world's fields stay where they are at the top level, so existing saves load with no migration. A missing `current_world` means `"realm"`. An **older build** would drop `worlds` on its next save, erasing second-world progress.

## 4. Build Order

Each phase is shippable, and the first three need no new content.

| Phase | Work | Done when |
| :--- | :--- | :--- |
| **0. Measure** | Record process memory and entity counts for a normal session. | There is a baseline number. |
| **1. Boundary** | Introduce `LoadedWorld` with only the current world. | No behaviour change; tests pass. |
| **2. Teardown** | Write `destroy()`, then add a debug command that unloads and reloads the current world. | A weakref to the old `WorldData` dies, entity counts return to baseline, and memory plateaus over ten reloads. |
| **3. Second terrain** | Terrain facade, per-world prop cache directories (`prop_chunks_<world>_<hash>`). | A second provider loads without rebaking the first. |
| **4. Passage** | Stub second world (one small island), Orlan's dialogue and voyage, save fields, return trip, respawn point. | Sail out, save, restart, sail back. |
| **5. Content** | Biomes, monsters, NPCs, story. | — |

Phase 2 carries the most risk and is testable with today's world, so it goes before any content.

The other large item is `world/overworld_scene.py` (about 8,900 lines, specific to this realm). Its chunk streaming, baking and culling need to be separated from its props before a second scene can reuse them.

## 5. Also Affected

- **Tooling:** `wiki/export.py`, `tools/qa/`, `tools/live_realm/`, `tools/profile_3d_scenes.py`, `ui/map_ui.py` and `ui/catch_book.py` all assume one world.
- **Fast travel and Wizard's Portal:** current world only, so sailing stays the one way across.
- **Shared registries:** monsters, items and spells stay global code; only spawns and vendor stock are per world.

## 6. Open Questions

| Question | Default until decided |
| :--- | :--- |
| What unlocks the voyage? | A final story chain picking up Orlan's southern-driftwood epilogue (`docs/story_quest_plan.md`), plus a level floor. |
| Can the player return freely? | Yes, from a counterpart navigator at the arrival shore. |
| Do absent worlds keep living? | Freeze and catch up (§3.5). |
| Is the stash reachable from world 2? | No. It stays at the Pinecrest Inn. |
| Same currency and prices? | Same copper, separate markets. |
| What is the second world's theme? | Open. Orlan's lines mention due south, warm cedar smoke and unfamiliar seabirds. |
