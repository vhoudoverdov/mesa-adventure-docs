# mesa-adventure — Developer Handbook & Manual Extension Guide

Welcome to the living architectural handbook for **`mesa-adventure`** (Ursina Engine / Panda3D).

This repository (`mesa-adventure-docs`) is designed to help you immediately understand how every system in mesa-adventure fits together, understand every parameter and schema field control, and confidently build new monsters, items, randomized affixes, spells, professions, biomes, dungeons, interiors, procedural props, and emergent NPC behaviors.

**[Searchable Web Edition](https://vhoudoverdov.github.io/mesa-adventure-docs/)** is automatically updated and synced with every change to this repository.

---

## Quick Navigation

| Chapter | What It Covers | Manual Cookbook Recipes Included |
| :--- | :--- | :--- |
| **[01 — Architecture & Game Loop](01-architecture-and-loop.md)** | Core design philosophy (decoupled pure-Python logic vs. Ursina 3D visuals), coordinate conventions, full directory map, `MesaUrsinaApp` lifecycle, 60 FPS frame loop, zone state machine (including nested interiors & fast-travel unwind), input routing, Z-fighting discipline, and performance rules. | • Adding a new hotkey<br>• Adding a CLI launch flag |
| **[02 — Monsters & Critters](02-monsters-and-critters.md)** | `Monster` abstract base class, every stat/timer/AI parameter, thin 1-level taxonomy (`Undead`, `Beast`, `Humanoid`, `Fiend`, `Ooze`, `Aquatic`, `Critter`, `LootChest`) across **100 species** (incl. 4 hireable **mercenaries**: Torvald, Vex, Fennick, **Lirael**; the rotating weekly **Ogre Warlord** & **Yeti Patriarch** world bosses; **Runeforge Sentinel** Dwarven construct; magic-reflecting Cobalt Demon; 6 Cinderstead comet-ruin species incl. the demon-summoning **Cultist**; and Ember Savannah wildlife), level/XP/slow hooks, novel AI behaviors (melee fallback, corner-flee guard, Hierophant mercy kneel, Sconce-Crawler ambush, Candelabra Wraith candle-snuffing, ranged physical bomb throw), articulated 3D rigs (`visuals.py`), and `PaintColor` swatches. | • Creating a new Overworld Monster<br>• Creating a new Critter<br>• Spawning a Monster inside a Roguelike Tomb |
| **[03 — Weapons, Spells & Combat](03-weapons-spells-and-combat.md)** | `Weapon` hierarchy (`MeleeWeapon`, `RangedWeapon` + ammo, `MagicWeapon` / `Staff`, maces, wands), active **Shield blocking** (`core/blocking.py`), `MagicAttack` & `SpellRank` taxonomy (`Apprentice` → `Wizard` across **100 spells** with Fire, Frost, Earth, Shadow & Arcane lines, incl. 4 persistent Bardic Songs, 8 affliction spells, Morph Werebear & Morph Cheetah shapeshifts, summons, time and lock magic), **learnable spells** (Spell Pages & the spellbook), beneficial-spell targeting, `SpellSlot` charges, non-spell ranged physical attacks, `PlayerEffectManager`, room-entry grace, campfire regen, and `CombatController` damage/loot pipeline. | • Creating a new Melee Weapon<br>• Creating a new Projectile Attack Spell<br>• Creating a new Restorative / Buff Spell & giving it to a Monster or NPC |
| **[04 — Professions, Inventory & Currency](04-professions-inventory-and-currency.md)** | Shared RPG progression (`ProfessionProgress`, `SpecimenRecord` + `best_metric`, `ProfessionSpec` / `PROFESSION_SPECS`, `PlayerProfile`), Fishing (`FishSpecies`, `FishingSession`), Mining (`DepositTypeInfo`, `MineralSpec`, `OreDeposit`, `MiningSession`), Herbalism (`HerbSpec`, `HerbNode`), **Tier 1–4 Profession Tools & Resource Tool-Tier Gating** (`assets/items/tool_catalog.py`), **Cooking** (campfire stews, 50 dishes, Masterwork rolls, regional Well-Fed buffs & merc feeding), **Alchemy** (48 hybrid-aspect potions incl. `Lapidary Flux` & 3 Cinderstead regional brews, Quintessence rolls), **Forgecraft, Gear Salvage & Disenchanting** (stashable minerals, 36 forge recipes incl. tiered elemental/tactical ammo, gem faceting & essence-bound treatments, gear smelting, magic essences), 2-row Gathering/Crafting **Catch Book** (`[1]`–`[6]`), **character levels 1–99 / XP / stat points** (`core/leveling.py`), the **Quest system** (`core/quests.py`, incl. `record_craft`) and the 15-quest **story chain** (`core/story_quests.py`), `Inventory` (5×5 bags, paper-doll gear, drag-to-socket gems, stack splitting & Ctrl-to-Compare), `Currency` (`100:1` copper→platinum), and `ProfessionThoughtBubble`. | • Adding a new Fish, Mineral/Ore, or Herb<br>• Building a brand-new Profession end-to-end (Cooking is the secondary-profession reference) |
| **[05 — World, Biomes & Interiors](05-world-biomes-and-interiors.md)** | Continuous heightfield & biome-weight blending (`overworld_data.py`), 34u GPU chunk batching, persistent `~/.mesa-adventure/cache/` chunk & procedural-art disk caches, & culling (`overworld_scene.py`, `painted_art.py`), sky/fog/lighting interpolation (`atmosphere.py`), 25-room Roguelike `TombDungeon` generator & **9 dungeon themes** (`DungeonSpec` metadata + extensible procedural room layouts in `world/tomb_layouts.py`: 10 templates, 4 room shapes, elevation zones, doorless-wall features, vignettes, `[F]` interactives, and BFS connectivity), locked & trapped chests, **12 peaceful interiors** (`Tavern`, `Library`, `Temple`, `Hollow Tree Fortress`, `Sunken Bell-Shrine` with 20s shaft elevator, `Crownwatch Castle`, `Crownwatch Auction House`, `Crownwatch Bank`, and **4 specialty shops**: Tailor, Tanner, Trapper's Lodge, Deepforge) + 9 weekly jester stops, **Gallowmere Cemetery**, lazy interior loading & shared-mesh memory optimizations, soft-tonal terrain/water shaders, staggered 3D surface relief, and **7 modular procedural prop & texture libraries** (`candle_props`, `bottle_props`, `statue_props`, `cross_stitch_art`, `fog_gate`, `tomb_exteriors`, `window_props`). | • Adding static props & landmarks<br>• Creating a new Overworld Biome<br>• Creating a new 25-Room Roguelike Dungeon Theme<br>• Creating a new Peaceful Enterable Building |
| **[06 — Living World, NPCs & Emergence](06-living-world-and-emergence.md)** | Simulated MMO explorers (`WandererProfile`, 5-slot `ExplorerGear`, proximity-streamed `WandererVisual`, `MMOSimulator`), stationary civic, faire & specialty `TownsfolkNPC`s (Librarians, Town Cleric, Faire & Specialty Shop Vendors, travelling jester Quill Marrowmere, Auctioneer Perrin Vale & 3 gallery bidders, Captain Vane, Old Halvar, Old Wick, Bog-Witch Maren), `EmergenceManager` (`NPCMentalState`, `InnPantry`, `TavernRecords`, `NPCRelationship`, `NPCMiniArc`, `WorldPulseCondition`, `TavernNotice` → Notice Board `Quest`s, guilds/Moots, living dungeons, auction/vendor hooks, background economy loops: Work Orders, Delve Consignment, Inn Stations, Caravans, reusable **World Events / World Boss** director `WorldEventSim` + `WorldEventSpec` rotating weekly between **Ogre Warlord** and **Yeti Patriarch**, and **Blood Moon** `core/blood_moon.py`), frontier forts with garrisons, hired workers and the turn-based **War Table** (`core/war_table.py`), recursive `#slot#` CFG dialogue engine (`dialogue_grammar.py`), and `WorldHistory` Chronicle (`WorldCalendar`, `HistoryEntry`). | • Adding a roaming Overworld Explorer<br>• Adding a stationary Townsfolk NPC<br>• Extending Dialogue Grammar atoms & templates<br>• Adding a World Pulse condition or Tavern Notice<br>• Adding a new World Event / World Boss |
| **[07 — UI, Persistence, Wiki & Testing](07-ui-persistence-wiki-and-tooling.md)** | Native `camera.ui` fixed draw-bin conventions (`ui.theme.ui_layer`), lazy `_ensure_built()` modal subtrees, dirty-checked `Text` updates, `PadlockToggleButton` draggable panes, pixel-art 2D HUD buff/debuff icons (`ui/status_icons.py`), the `[L]` spellbook & 5-slot action bar, dynamic-width & Ctrl-to-Compare tooltips, Escape Exit Confirmation modal, `[Tab]` window-tab cycling, the letter reading view, multi-tab Character window (Equipment / Stats / Quest Log), `AuctionHouseUI`, depth-tested world nameplates (with interior teardown cleanup), 20-variant item icons, scrollable chat, atomic JSON saves (`~/.mesa-adventure/save.json`, incl. `merc_roster`), `[F5]` manual Git updater & `[F8]` instant dev restart, headless 3D `wiki/export.py` pipeline (`core/ursina_headless_shim.py`; Professions nested under Items > Professions), the hourly-hosted Live Realm spectator world (`tools/live_realm/run_realm.py`, `wiki/realm.html`), headless diagnostic & stress-testing simulators (`tools/sim_economy.py`, `tools/sim_emergent_systems.py`, `tools/sim_combat.py`, `tools/sim_loot_crafting.py`, `tools/sim_emergence_10yr.py`, `tools/fuzz_state_persistence.py`, `tools/profile_3d_scenes.py`, `tools/sim_story_quests.py`, `tools/sim_war_table.py`), and the two-tier test suite (`tests/test_mesa.py` auto-discovering **970 headless unit tests** across 67 modular subsystem suites + `tests/test_smoke.py` running **30 offscreen OpenGL smoke tests** in ~35s), plus the `[Y]` **Bestiary Card Binder** & 2D/3D tabletop match UI (`ui/card_game_ui.py`, `ui/card_art.py`, `world/tavern_cards_visuals.py`), **Fort Command** (`ui/fort_command_ui.py`, `ui/troop_icons.py`), the **War Table** (`ui/war_table_ui.py`), and **Ledger of Holdings** (`ui/holdings_ledger_ui.py`). | • Building a new Draggable HUD Pane with Padlock<br>• Adding a persisted field to `save.json`<br>• Regenerating & verifying the 3D Explorer's Guide Wiki<br>• Writing fast headless unit tests<br>• Running the Live Realm locally |
| **[08 — Items, Randomization, Stats & Economy](08-items-randomization-and-economy.md)** | Full `Item` taxonomy across **441 catalog items** (`ITEM_CATALOG`; `Weapon` incl. swords, **32 maces**, **12 daggers**, **10 two-handed bows**, wands, crossbows & slingshots; **17 elemental/tactical ranged ammo tiers**; `Armor` incl. **15 caster legs**, **22 shields**, **56 hands/feet pieces**, **4 Bard leather pieces** & the 5-piece **Vermilion Knight Regalia** set; `Trinket` incl. **5 Bard-only Musical Instruments** & **click-to-summon cosmetic familiar charms** (2 in `ITEM_CATALOG`, plus 1 drop-only and 3 rare vendor); `Consumable`; **Tier 1–4 `ProfessionTool`**; **8 socketable `Gem`** items), shared zero-coplanar 3D item/weapon geometry builders (`assets/items/item_models_3d.py`), `ItemRarity` (`Common` → `Sacred` across all 9 paper-doll slots up to `L80`), Diablo II-inspired doubly-random stat/affix/spell rolling + **rare 1–3 Gem Sockets** (`assets/items/rolls.py`), **Item Sets** (`core/item_sets.py` with **Forestman's Greenwood Attire** & **Vermilion Knight Regalia**), dynamic rarity-weighted pricing, **4-stat character system** (`Strength`, `Dexterity`, `Magic`, `Vitality`, finesse DEX scaling & diminishing physical `Armor` mitigation in `core/stats.py`), innate item perks, profile-driven **rotating vendor stock & per-vendor pricing** (`assets/npcs/vendors.py`), the **Crownwatch Auction House** (`core/auction_house.py`), Grand Merchant Faire bartering (`MerchantShopUI`), staff recharging, and tomb chest floor loot with 3D tethered stat callouts. | • Adding a new Randomized Magic or Renowned Item<br>• Adding a new Affix or Innate Stat Perk<br>• Adding a new Vendor / Specialty Shop |
| **[09 — The Far Shore](09-second-world.md)** | The expansion region Navigator Orlan sails to (`world/farshore_data.py`, `world/farshore_props.py`), the lost chart that unlocks the voyage (`core/far_shore.py`), and the earlier separate-world sketch. | • Adding to the Far Shore region or voyage |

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

# 5. Syntax-check edited files & run the 970-test headless suite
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

