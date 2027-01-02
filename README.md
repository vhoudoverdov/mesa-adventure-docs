# mesa-adventure — Developer Handbook & Manual Extension Guide

Welcome to the living architectural handbook for **`mesa-adventure`** (Ursina Engine / Panda3D).

This repository (`mesa-adventure-docs`) explains how every system in `mesa-adventure` fits together, documents every schema field and invariant, and provides copy-pasteable cookbooks for adding monsters, items, randomized affixes, spells, professions, biomes, dungeons, interiors, procedural props, and emergent NPC behaviors.

**[Searchable Web Edition](https://vhoudoverdov.github.io/mesa-adventure-docs/)** — built and published automatically on every push to `main`.

---

## Quick Navigation

| Chapter | What It Covers | Manual Cookbook Recipes Included |
| :--- | :--- | :--- |
| **[01 — Architecture & Game Loop](01-architecture-and-loop.md)** | Core design philosophy (decoupled pure-Python logic vs. Ursina 3D visuals), coordinate conventions, full directory map, `MesaUrsinaApp` lifecycle, 60 FPS frame loop, `ZoneRegistry` state machine (overworld, Far Shore, Old Cinderstead, 12 interiors, **10 dungeon themes**), obstacle steering (`core/steering.py`, `core/fort_paths.py`), input routing, Z-fighting discipline, and performance rules. | • Adding a new hotkey<br>• Adding a CLI launch flag |
| **[02 — Monsters & Critters](02-monsters-and-critters.md)** | `Monster` abstract base class, stat/timer/AI hooks, 1-level taxonomy (`Undead`, `Beast`, `Humanoid`, `Fiend`, `Ooze`, `Aquatic`, `Critter`, `LootChest`) across **110 species** (4 hireable **mercenaries**: Torvald, Vex, Fennick, Lirael; stationary `FlameTotem` summon; weekly **Ogre Warlord** & **Yeti Patriarch** world bosses; 8 Tomb Sanctum bosses; magic-reflecting Cobalt Demon; Old Cinderstead, Catacombs, Ember Savannah, Primeval Jungle dinosaur & Drowning Flats rosters), obstacle-aware `Monster.steer`, articulated 3D rigs (`assets/monsters/visuals/`), and `PaintColor` swatches. | • Creating a new Overworld Monster<br>• Creating a new Critter<br>• Spawning a Monster inside a Roguelike Tomb |
| **[03 — Weapons, Spells & Combat](03-weapons-spells-and-combat.md)** | `Weapon` hierarchy (`MeleeWeapon`, `RangedWeapon` + 15 ammo bundles, `MagicWeapon` / `Staff`, 32 maces, 30 swords, 10 bows, daggers & wands), active **Shield blocking** (`core/blocking.py`), `MagicAttack` & `SpellRank` taxonomy (`Apprentice` → `Wizard` across **101 spells** / `103` `MAGIC_CATALOG` entries, incl. 4 Bardic Songs, 8 afflictions, Werebear & Cheetah morphs, summons incl. *Archwizard's Totem: Flame*, time and lock magic), **91 learnable spells** (`core/spellbook.py`), beneficial targeting, `PlayerEffectManager`, and `CombatController`. | • Creating a new Melee Weapon<br>• Creating a new Projectile Attack Spell<br>• Creating a new Restorative / Buff Spell & giving it to a Monster or NPC |
| **[04 — Professions, Inventory & Currency](04-professions-inventory-and-currency.md)** | Shared RPG progression (`ProfessionProgress`, `SpecimenRecord`, `PlayerProfile`), Fishing (`35` wild + `6` pond fish), Mining (`28` minerals across 7 deposits), Herbalism (`34` herbs), **Tier 1–4 Profession Tools** (`tool_catalog.py`), **Cooking** (`56` dishes & Masterwork buffs), **Alchemy** (`48` hybrid-aspect potions & Quintessence rolls), **Forgecraft, Salvage & Disenchanting** (`36` forge recipes, faceted gems, essences & Spell Pages), 7-tab **Catch Book** (`[1]`–`[7]`), Bramwell's Homestead, **Levels 1–99**, **QuestLog** & 15-quest **Story Chain**, `5×5` `Inventory` (9 paper-doll tiles, gem sockets, stack split, Ctrl-to-Compare), and `100:1` `Currency`. | • Adding a new Fish, Mineral/Ore, or Herb<br>• Building a brand-new Profession end-to-end |
| **[05 — World, Biomes & Interiors](05-world-biomes-and-interiors.md)** | Continuous **14-biome** heightfield & Gaussian blending (`overworld_data.py`), Taiga–Hollow transitional glade (`world/transitional_props.py`), `34u` GPU chunk batching & `~/.mesa-adventure/cache/` disk caches, atmosphere/fog interpolation, 25-room `TombDungeon` generator across **10 dungeon themes** (incl. **Valor** cathedral spire in Alpine Peaks, `world/valor_interior.py`) & 10 room layouts (`tomb_layouts.py`), **Old Cinderstead** (rebuilt from the Ward War on each visit), **6 walled Frontier Strongholds**, **12 peaceful interiors** (Inn, Library, Temple, Hollow Tree Fortress, Sunken Bell-Shrine, Castle, Auction House, Bank, and 4 specialty shops) + 9 weekly jester stops, lazy `ZoneSpec` loading, and modular procedural prop/art libraries. | • Adding static props & landmarks<br>• Creating a new Overworld Biome<br>• Creating a new 25-Room Roguelike Dungeon Theme<br>• Creating a new Peaceful Enterable Building |
| **[06 — Living World, NPCs & Emergence](06-living-world-and-emergence.md)** | **35 roaming MMO explorers** (`WandererProfile`, 5-slot `ExplorerGear`, live trading & trail card games) + 300 virtual explorers, civic/faire/specialty/Hearthwind `TownsfolkNPC`s, `EmergenceManager` (25+ hourly sims: markets, Auction House, Night Fence, `CardMarket` & seasonal Pinecrest Card Cup, 6 guilds/Moots, ecology, living dungeons, Work Orders, Inn Stations, Realm Mail, daily foraging, Caravans, weekly World Bosses, Blood Moon, Faction Standing, Explorer Careers, Far Shore Sim, Rumors, Festivals, World Scars, the **Ward War** of Old Cinderstead, **6 Frontier Outposts** with walled strongholds, chartered garrisons, hired workers, Fort Works, towers & Great Works, **Crownwatch Castle** as the forts' seat, supply wagons & the turn-based **War Table**, **the Host** war fleets & 4 Far Shore strongholds, the **Crown's Invasion** & Wyrmwatch beachhead, the **Tide of War** & rotating warlords, and passive holdings), CFG `#slot#` dialogue, and `WorldHistory` Chronicle. | • Adding a roaming Overworld Explorer<br>• Adding a stationary Townsfolk NPC<br>• Extending Dialogue Grammar atoms & templates<br>• Adding a World Pulse condition or Tavern Notice<br>• Adding a new World Event / World Boss |
| **[07 — UI, Persistence, Wiki & Testing](07-ui-persistence-wiki-and-tooling.md)** | Fixed `camera.ui` draw-bin bands (`ui.theme.ui_layer`), 36 `ModalManager` modals & lazy `_ensure_built()`, `PadlockToggleButton` draggable HUD strips & windows, pixel-art status icons, `[L]` Spellbook & 10-slot Action Bar, pixel-art **World Map** with Mainland / Far Shore tabs & click-to-travel (`ui/pixel_map.py`), `[H]` **Realm Almanac**, `[Y]` **Bestiary Card Binder** & 2D/3D tabletop match UI, **Fort Command**, **War Table**, **Castle Court** (incl. Invasion tab) & **Ledger of Holdings**, `[Tab]` window-tab cycling, depth-tested world nameplates, atomic `~/.mesa-adventure/save.json`, `[F5]`/`[F8]` lifecycle, headless 3D `wiki/export.py` & hosted **Live Realm**, diagnostic simulators & 9 mechanics QA checks (`tools/qa/`), and the two-tier test suite (**1229 headless unit tests** + offscreen OpenGL smoke tests). | • Building a new Draggable HUD Pane with Padlock<br>• Adding a persisted field to `save.json`<br>• Regenerating & verifying the 3D Explorer's Guide Wiki<br>• Writing fast headless unit tests<br>• Running the Live Realm locally |
| **[08 — Items, Randomization, Stats & Economy](08-items-randomization-and-economy.md)** | Full `Item` taxonomy across **441 catalog items** (`ITEM_CATALOG`) and **1449 all items** (`1008` lazy items across cooking, alchemy, forgecraft, spell pages, 220 Bestiary Cards, hides, timber, quest items & rare familiars), zero-coplanar 3D item/weapon builders (`item_models_3d.py`), `ItemRarity` (`Common` → `Sacred` across 9 paper-doll slots), Diablo-style affix/spell rolling + **1–3 Gem Sockets** & **8 Gems** (`rolls.py`), **2 Item Sets** (`item_sets.py`), **4-stat character sheet** (`core/stats.py`), **14 rotating `VendorProfile`s** (`assets/npcs/vendors.py`), the **Crownwatch Auction House**, Night Fence, and 3D tomb floor loot. | • Adding a new Randomized Magic or Renowned Item<br>• Adding a new Affix or Innate Stat Perk<br>• Adding a new Vendor / Specialty Shop |
| **[09 — The Far Shore](09-second-world.md)** | The high-level (`Lv 60+`) maritime continent across `SPLIT_X = 1000.0` (`world/farshore_data.py`, `world/farshore_props.py`, `world/hearthwind_props.py`, `world/jungle_props.py`), strict spatial isolation invariants (`farshore.is_far`), the Drowned Abbot's Southern Chart (`core/far_shore.py`), Navigator Orlan's voyage, Hearthwind Camp (`core/far_shore_life.py`), Ember Savannah wildlife & Green Dragons, and **Primeval Jungle** (dinosaurs, prehistoric flora, 5 Tier-4 herbs, 3 lagoon fish & 4 campfire dishes), and the tidal **Drowning Flats** (`world/flats_data.py`: a tide that follows the clock and five water hunters). | • Adding to the Far Shore region or voyage |

---

## Programmatic Diagrams & Baseline Charts (`diagrams/`)

Alongside the Markdown chapters, [`diagrams/`](diagrams/README.md) contains **ad-hoc, programmatically generated** `.svg` + `.mmd` architecture diagrams and living-world balance charts built read-only from `../mesa-adventure` via [`tools/generate_diagrams.py`](tools/generate_diagrams.py):

- **Architecture & UML (`diagrams/architecture/`):** [Package Dependency & Layer-Boundary UML](diagrams/architecture/layer-dependency-graph.svg) (AST-extracted), [60 FPS Frame & Hourly Tick Sequence](diagrams/architecture/frame-and-tick-sequence.svg), [Combat, Threat & Affliction Pipeline](diagrams/architecture/combat-threat-affliction-pipeline.svg), [Zone Lifecycle & Teardown State Machine](diagrams/architecture/zone-lifecycle-state-machine.svg), and [Item Catalogs & Pricing Dataflow](diagrams/architecture/item-pricing-dataflow.svg).
- **Emergence & Economy Baselines (`diagrams/emergence/`):** [EmergenceManager Causal Loop Map](diagrams/emergence/emergence-causal-loops.svg), [Economy Price-Index Baseline](diagrams/emergence/economy-price-index-baseline.svg), and [Emergent Systems Multi-Run Baseline](diagrams/emergence/emergent-systems-baseline.svg).

Refresh them ad-hoc when major architecture or economy baselines change:

```powershell
..\mesa-adventure\.venv\Scripts\python.exe tools\generate_diagrams.py
```

---

## Local Development Cheat Sheet (VS Code / Terminal)

Assuming `mesa-adventure` is cloned next to this documentation repo:

```powershell
# 1. Activate the pinned virtual environment
cd ..\mesa-adventure
.\.venv\Scripts\Activate.ps1

# 2. Launch the game normally
python main.py

# 3. Launch straight into a specific biome, time, interior, or dungeon for fast testing
python main.py --biome crownwatch --time 11.5
python main.py --biome prairie --season winter   # Preview a season's look
python main.py --biome farshore --no-save   # Launch on the Far Shore
python main.py --tavern
python main.py --tomb --tomb-seed 42
python main.py --fane        # Launch directly into Desecrated Fane
python main.py --cinder-city --no-save  # Launch directly into Old Cinderstead — The Cursed Ward
#    (also --caverns, --ossuary, --keep, --grotto, --sanctum; camera is isometric-only)
python main.py --no-save     # Sandbox run without touching ~/.mesa-adventure/save.json

# 4. While in-game: press [F8] after saving a .py edit in VS Code to hot-relaunch immediately!

# 5. Syntax-check edited files & run the 1229-test headless suite
python -m py_compile main.py
python -m unittest -q -b tests/test_mesa.py
#    ...or iterate on one subsystem: python -m unittest -q -f -b tests/test_combat_spells.py

#    ...and after content changes, run the game-mechanics audits
python tools/qa/run_all.py

# 6. Run every offscreen Ursina startup, scene-batching & gameplay smoke suite
python -m unittest -q -b tests/test_smoke.py

# 7. Regenerate the 3D Explorer's Guide JSON (headless, no GPU needed)
python wiki/export.py --out wiki/data.json
```

---

## The Golden Architectural Rule

Every feature in `mesa-adventure` is split into **two strictly separated layers**:

1. **Pure-Python Engine-Agnostic Logic** (`core/*` (incl. `leveling.py`, `quests.py`, `blocking.py`), `world/*_data.py`, `world/tomb_dungeon.py`, `world/tomb_layouts.py`, `assets/items/*.py`, `assets/monsters/*.py`, `assets/professions/fishing.py` / `cooking.py`, etc.)
   - **Never imports `ursina` or `panda3d`.**
   - Uses standard Python `dataclass`, `Enum`, `math`, `random`, and `numpy`.
   - Can be instantiated, ticked, and asserted in milliseconds inside `tests/test_mesa.py` and `wiki/export.py`.
2. **Ursina 3D Scene & UI Builders** (`main.py`, `world/*_scene.py`, `world/*_props.py`, `world/cross_stitch_art.py`, `assets/*/*_visuals.py`, `assets/monsters/visuals/*.py`, `ui/*.py`)
   - Reads state from the pure-Python objects every frame (`update()`) and translates coordinates, rotations, colors, and timers into Ursina `Entity` transforms and `camera.ui` overlays.
   - Exercised end-to-end headlessly by `tests/test_smoke.py` using Panda3D's `offscreen` window type.

Keeping this boundary clean is what makes the entire game unit-testable in seconds, smoke-testable without popping open a window, exportable to a web 3D wiki, and effortless to reason about manually.

---

## Author & License

Created and maintained by **Vasken Houdoverdov** ([@vhoudoverdov](https://github.com/vhoudoverdov)).

Released under the [MIT License](LICENSE).

