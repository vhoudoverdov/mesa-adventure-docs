# 01 — Architecture, Coordinate System & Game Loop

This chapter explains how `mesa-adventure` is structured on disk, how coordinates and angles work in 3D and 2D UI space, how `MesaUrsinaApp` orchestrates zones and inputs, and the performance invariants that keep the overworld and interiors smooth.

---

## 1. Repository Directory Map

![Architectural Layer Dependency Graph](diagrams/architecture/layer-dependency-graph.svg)

```text
mesa-adventure/
├── main.py                          # Entry point & MesaUrsinaApp coordinator (game loop, inputs, zone transitions)
├── pyproject.toml                   # Package metadata (Python >=3.10, ursina>=7.0.0, numpy>=1.24)
├── requirements.lock                # Exact pinned wheel versions for reproducible installs
├── Play Mesa Adventure.bat          # One-click Windows launcher (auto-creates .venv on first run)
├── Play Mesa Adventure.command      # One-click macOS/Linux launcher
│
├── assets/                          # Modular game content (Logic + 3D Visuals)
│   ├── colors.py                    # PaintColor enum (miniature-paint names + RGB perceptual matcher)
│   ├── items/                       # Full RPG item hierarchy, randomization & 355-item catalog
│   │   ├── base.py                  # Item ABC, ItemRarity (Common/Magic/Renowned/Sacred), Armor/Trinket/Consumable bases
│   │   ├── item_models_3d.py        # Engine-agnostic zero-coplanar 3D builders (bows, daggers, focuses, tools, trinkets, gems, wiki familiars)
│   │   ├── rolls.py                 # StatRollSpec, SpellPoolEntry, doubly-random affixes & dynamic pricing
│   │   ├── catalog.py               # ITEM_CATALOG aggregator, Swords, Paired Daggers, Crossbows, Staves, Tools, make_inventory_item()
│   │   ├── armor_catalog.py         # 80 Common medieval armor items across 8 categories (head/chest/legs)
│   │   ├── handfoot_catalog.py      # 56 gloves/boots (Caster/Leather/Fighter; Common+Magic+Renowned+Sacred) as ArmorSpec/MagicArmorSpec data with pinned icon variant + RGB tint
│   │   ├── shield_catalog.py        # 22 medieval shields (Common/Magic/Renowned/Sacred) + Forestman's Shield, 5 vendor-stocked
│   │   ├── mace_catalog.py          # 32 maces (Common/Magic/Renowned/Sacred); magic+ maces roll beneficial or holy spell charges
│   │   ├── trinket_catalog.py       # 20 Common necklaces & charms (10 + 10) inspired by historical amulets; pet_catalog.py = 6 click-to-summon cosmetic familiar charms (1 drop-only, 3 rare vendor)
│   │   ├── magic_catalog.py         # 92 Magic/Renowned/Sacred staves, wands/distaves/rods, armor, trinkets & swords with rolled affixes
│   │   ├── cooking_items.py         # IngredientItem + dish items (COOKING_ITEM_CATALOG, looked up lazily — NOT in ITEM_CATALOG)
│   │   ├── alchemy_items.py         # ReagentItem + PotionBrewItem (pot_*/rg_* ids, lazy like cooking items; vendor reagents added to the apothecary stock)
│   │   ├── hide_items.py            # HideItem + HIDE_DROPS / HIDE_SHAPES (hide_* ids, lazy)
│   │   └── quest_items.py           # QuestItem story items (quest_* ids, lazy) + the Charm of the Last Light reward; is_quest_item()
│   ├── weapons/
│   │   ├── base.py                  # Weapon ABC -> MeleeWeapon / RangedWeapon / MagicWeapon + Shield + WEAPON_CATALOG
│   │   └── __init__.py
│   ├── magic/
│   │   ├── spells.py                # SpellRank (Apprentice→Wizard), MagicProjectile, GroundHazard, ChanneledBeam, Summon/Morph/Lock/Affliction/Song spells, 100 spells, SpellSlot
│   │   ├── arsenal.py               # Frost/Earth/Shadow/Arcane lines, heals, support spells, extra wards
│   │   └── __init__.py
│   ├── monsters/
│   │   ├── base.py                  # Monster ABC -> Undead / Beast / Humanoid / Fiend / Ooze / Aquatic / Critter
│   │   ├── __init__.py              # MONSTER_TYPES registry (100 species) & spawn_monster() factory
│   │   ├── loadouts.py              # Extra spell charges per species (enemy casters)
│   │   ├── <species>.py             # Pure-Python monster/fiend/ooze/critter/chest subclasses
│   │   ├── mercenary.py             # Hireable Mercenary base + Torvald (Barbarian), Vex (Rogue), Fennick (Hedge-Mage)
│   │   └── visuals/                 # Articulated 3D Ursina rigs split by family (+ mercenaries.py) & MONSTER_VISUAL_TYPES registry
│   ├── combat/
│   │   ├── controller.py            # CombatController, CombatEvent, projectile/hazard/beam/loot-drop physics
│   │   └── visuals.py               # CombatVisualManager (equipped 3D weapons/staves, slash arc, ground drops, tethered stat panes)
│   ├── professions/
│   │   ├── core.py                  # ProfessionProgress, SpecimenRecord, PlayerProfile, rarity/XP tables
│   │   ├── fishing.py               # FishSpecies, FISH_CATALOG (24) + POND_CATALOG (6 hybrids), FishingSession state machine
│   │   ├── fishing_visuals.py       # create_fish_entity() + FishingVisuals (rod, line, bobber, splash)
│   │   ├── mining.py                # DepositTypeInfo, MineralSpec, MINERAL_CATALOG (24), OreDeposit, MiningSession
│   │   ├── mining_visuals.py        # create_mineral_entity() + OreDepositNodeVisual + MiningVisuals
│   │   ├── herbalism.py             # HerbSpec, HERB_CATALOG (24), HerbNode, gather_herb_node()
│   │   ├── herbalism_visuals.py     # create_herb_entity() + HerbNodeVisual
│   │   ├── cooking.py               # 4th (secondary) profession: DishSpec, DISH_CATALOG (50), match_recipe(), cook()
│   │   ├── cooking_visuals.py       # 3D dish/steam visuals (wispy steam, per-dish Masterwork palettes)
│   │   ├── alchemy.py               # 5th (secondary) profession: aspects, 43 PotionSpecs, match_potion(), brew(), make_effect()
│   │   └── alchemy_visuals.py       # 3D potion flasks for the Catch Book/Wiki (Quintessence glow + motes)
│   ├── npcs/
│   │   ├── mmo_sim.py               # WandererProfile (35), SimulatedPlayer, MMOSimulator, ChatMessage
│   │   ├── mmo_visuals.py           # 3D explorer rigs, overhead speech bubbles, scrollable draggable Chat panel
│   │   ├── townsfolk.py             # TownsfolkNPC (Librarians, Cleric, 6 Faire Merchants, Old Halvar, Old Wick, Bog-Witch Maren, Gallowmere necromancers)
│   │   └── townsfolk_visual.py      # Robed & swamp-hag 3D Townsfolk rigs (books, scepter, lantern, toadstool stave)
│   ├── tavern_dice.py               # Pure-Python 5-die Poker Dice state machine & AI
│   └── tavern_darts.py              # Pure-Python 301/high-score Darts physics & scoring
│
├── core/                            # Engine-agnostic player/world state & persistence
│   ├── player.py                    # ExplorerController (physics + 3D equipped-armor rig) & CameraRig (isometric-only, indoor room framing)
│   ├── stats.py                     # 4-stat CharacterStats (Strength, Dexterity, Magic, Vitality), allocated points & innate perk resolver
│   ├── leveling.py                  # Levels 1-99 XP curve, MONSTER_LEVEL_XP table & scaled_monster_xp() fade-out
│   ├── quests.py                    # Quest, QuestObjective & QuestLog (accept → progress → turn in; persisted)
│   ├── far_shore.py                 # Southern Chart state: owed / found / voyage unlocked
│   ├── story_quests.py              # One-time 15-quest chain: specs, pickup sites, NPC story notes, trade / step / turn-in rules
│   ├── elements.py                  # Spell elements, FAMILY_AFFINITY / SPECIES_AFFINITY weaknesses & resistances, apply_elemental_hit() (Turn Undead / Banish Fiends)
│   ├── merc_wages.py                # Weekly mercenary wage amounts, countdown settlement & departure lines
│   ├── ko_pose.py                   # Procedural KO collapse poses ("kneel" / "fallback") shared by the player and mercenary rigs
│   ├── blocking.py                  # Active shield blocking: raise timing, 75° arc & Dexterity-scaled block_chance()
│   ├── spellbook.py                 # Spellbook: learned spells, charges, refill, Spell Page odds & bad-luck protection
│   ├── action_bar.py                # ActionBar: five hotkey slots holding "spell:<id>" or "item:<id>"
│   ├── spell_targeting.py           # PendingSpellTarget & spell target selection (Ctrl+LMB staffs, action-bar right-click, pack items)
│   ├── chat_commands.py             # Slash command registry (/sit, /bow, /wave, /worldevent) parsed from the chat input
│   ├── icon_variants.py             # 20 stable per-item 2D icon variants (`<base>@<n>` keys)
│   ├── player_effects.py            # ActiveSpellEffect & PlayerEffectManager (player buffs/wards/debuffs/regen)
│   ├── inventory.py                 # InventoryItem (rolled affixes, charges), InventoryBag (25 slots), Inventory & equip slots
│   ├── currency.py                  # Currency (100:1 copper->silver->gold->platinum), CoinDrop
│   ├── economy.py                   # Central value model: item appraisal, vendor buy/sell spread, income & service prices
│   ├── emergence.py                 # EmergenceManager (moods, pantry, records, arcs, pulses, notices, ecosystem, world events)
│   ├── world_events.py              # Reusable hourly WorldEventSim & WorldEventSpec registry (rotating weekly world bosses: Ogre Warlord, Yeti Patriarch)
│   ├── dialogue_grammar.py          # Recursive #slot# context-free grammar dialogue generator
│   ├── history.py                   # WorldCalendar (100d/yr, 24h/d) & WorldHistory Chronicle
│   ├── save_data.py                 # Atomic compact-JSON load_profile() / save_profile(); copies an unreadable save aside (~/.mesa-adventure/save.json)
│   ├── diagnostics.py               # note_swallowed(): print the traceback of a deliberately ignored exception once per call site
│   ├── entity_updates.py            # run_entity_updates(): per-frame entity pass that skips script-less entities before walking parents
│   ├── interactions.py              # Unified priority-ordered contextual [F] interaction resolver (frame-cached; includes `garden_gate` / `garden` / `pond` kinds; DUNGEON_EXIT_BIOME_LABELS derived from DUNGEON_SPECS)
│   ├── garden_plot.py               # GardenPlot: rented herb bed beside the inn (growth, season rent)
│   ├── season_lease.py              # Season rent shared by the inn's player plots (garden bed, fish pond)
│   ├── fish_pond.py                 # FishPond: stock wild fish, wait, fish out the bred batch (pure logic)
│   ├── pond_site.py                 # Dependency-free fish pond footprint & reach
│   ├── zone_manager.py              # ZoneSpec (scene_factory, display_name, loading_label, no_map_toast, on_enter/on_exit, sun_rgb/ambient_rgb), ZoneRegistry & resolve_overworld_map_coords()
│   ├── ursina_headless_shim.py      # Standalone headless Ursina/Panda3D shim (ShimEntity, install_ursina_shim, patch_ursina) shared by wiki/export.py & headless tests
│   └── updater.py                   # ManualUpdater ([F5] git fetch/pull) & spawn_restarted_game() ([F8])
│
├── world/                           # Overworld math, dungeons, interiors, lighting & modular prop libraries
│   ├── overworld_data.py            # 14 biomes, heightfields, bridges, colliders, landmarks, ore/herb/monster spawns
│   ├── farshore_data.py / farshore_props.py  # The Far Shore region (chapter 09): heightfield, ground colours, scenery, jetty, sailboats
│   ├── cemetery_data.py / cemetery_props.py      # Gallowmere Cemetery layout, terrain blend, colliders & gate / static geometry
│   ├── story_props.py               # Small 3D story pickups with a bobbing glint
│   ├── overworld_scene.py           # 6x6 terrain chunks, 34u prop batching, distance culling, Faire, camps, clouds
│   ├── atmosphere.py                # SkyState keyframe & biome-weighted sky/fog/sun/campfire light controller
│   ├── tomb_dungeon.py              # 25-room Roguelike graph generator, 9 dungeon themes, TombRoomWorldData & interactives
│   ├── tomb_layouts.py              # Pure-Python procedural room-layout generator (10 templates, 4 shapes, floor zones, wall features, interactives, BFS connectivity)
│   ├── tomb_scene.py                # Batched 3D tomb room builder, doors/boss arches, braziers/sconces, ruin dressing, floor zones, return portal
│   ├── tomb_exteriors.py            # Shared 3D dungeon portal exterior emitters (overworld + wiki)
│   ├── mesh_utils.py                # Zero-copy O(subtree) static combiner (batch_static_bucket), per-bone rig batching (batch_rig_static_bones), packed buffers & light/entity pruning
│   ├── hall_collision.py            # resolve_hall_collisions(): shared walls/AABB/NPC push-out for the hall interiors
│   ├── terrain_shader.py            # Soft-tonal procedural ground shader + animated water shader (replaces checkerboards)
│   ├── season_palette.py            # Season recolouring of baked prop & ground vertex colours; winter critter shelter
│   ├── mushroom_props.py            # Faceted Mushroom Hollow toadstools & ground mushrooms
│   ├── fish_pond_visuals.py         # Stone-ringed inn fish pond & ripe-fish shadows
│   ├── painted_art.py               # Vectorized oil-painting & Roman-mosaic renderers with zlib disk cache (~/.mesa-adventure/cache/art_*/)
│   ├── door_props.py / window_props.py / elevator.py  # Shared planked-door, Pinecrest leaded-casement window & shaft-elevator builders
│   ├── castle_data.py / _scene.py / _royals.py   # Crownwatch Castle exterior + split-level interior; _royals = King, Queen, guards, dais, braziers
│   ├── fog_gate.py                  # Procedural domain-warped swirling fog gate & glyph monolith textures
│   ├── candle_props.py              # Reusable melted votive candle clusters (5 variants) & The Waxen Monolith
│   ├── bottle_props.py              # Reusable 10-style stoppered glass bottle, potion vial & decanter library
│   ├── statue_props.py              # Reusable Orthodox polychrome sanctuary statues (5 variants x 4 stained-glass palettes)
│   ├── cross_stitch_art.py          # Procedural woven-linen + raised X-stitch country sampler textures & frames
│   ├── tavern_data.py / _scene.py   # Two-story Pinecrest Inn, rooms, doors, NPCs, hearth fire, 3-tier back-bar, cross-stitch art
│   ├── tavern_dice_visuals.py       # First-person tabletop dice cup & dice 3D visuals
│   ├── tavern_cards_visuals.py      # Elevated-camera 3D tabletop Bestiary Cards (Pinecrest Inn & overworld makeshift camp tables)
│   ├── tavern_darts_visuals.py      # First-person dartboard & flying dart 3D visuals
│   ├── library_data.py / _scene.py  # Crownwatch Library hall, Chronicle lectern, 4 Librarians
│   ├── temple_data.py / _scene.py   # Crownwatch Temple sanctuary, stained glass, pews, altar, Town Cleric
│   ├── fortress_data.py / _scene.py # Dark Forest Hollow Tree Fortress interior, treasure chest & explorer notes
│   └── bell_shrine_data.py / _scene.py # Half-submerged Sunken Bell-Shrine, 20s granite shaft elevator & Sunken Undercroft
│
├── ui/                              # Native Ursina camera.ui overlays
│   ├── theme.py                     # Shared leather/parchment palette, ThemedText & single canonical ui_layer(ent, order) draw-bin helper
│   ├── padlock_widget.py            # PadlockToggleButton + CloseToggleButton (locked/unlocked shackle icon for draggable panes)
│   ├── modal_manager.py             # ModalSpec & ModalManager (movement/chat/hint gating, .visible support, is_item_window hit-testing, close_all)
│   ├── merchant_shop_ui.py          # Side-by-side Merchant bartering UI, NPC purse, staff recharge & Ctrl-to-Compare
│   ├── fortress_ui.py               # Hollow Tree Fortress explorer-note & chest inspection UI
│   ├── buff_bar_ui.py               # PlayerHealthBarUI (draggable), ActiveBuffBarUI, PlayerSpellAuraVisual, ClericDialogUI
│   ├── character_screens.py         # CharacterTabStrip + Equipment / Stats (point allocation) / Quest Log pages
│   ├── mercenary_ui.py              # Hire cards (3 mercenaries), draggable merc HP bar & merc inventory window
│   ├── cooking_ui.py                # Campfire Cooking + Alchemy + Forge window (5 slots; Tab cycles its modes)
│   ├── alchemy_icons.py             # 2D icons for potions/reagents (alch_potion:/alch_reagent: keys)
│   ├── status_icons.py              # 10x10 pixel-art 2D HUD icons for all buffs/debuffs (shared by BuffBar, monster HUD, merc stats)
│   ├── split_stack_modal.py         # Stack-splitting modal & cross-inventory placement
│   ├── game_cursor.py               # Zero-cost OS hardware cursors (steel gauntlet / spell-target reticle)
│   ├── ingredient_icons.py / item_icon_variants.py  # Per-species fish/herb icons & 20-variant armor/staff/necklace/charm icons
│   ├── world_plate.py               # Depth-tested world-space nameplates (hidden behind buildings/tents)
│   ├── spell_fx_shapes.py          # SINGLE SOURCE OF TRUTH for spell FX geometry/animation shared by player auras & monster auras (fervor cross, arrows, rising rings, orbit motes, frozen clock)
│   ├── map_ui.py                    # FullMapOverlay, OverworldMiniMap (draggable), TombBlockMiniMap (draggable) & zone/clock pill (`IndoorClockPill`), `next_map_mode`
│   ├── story_note_ui.py             # StoryNoteUI: story offer / turn-in / trade window
│   ├── letter_ui.py                 # LetterUI: full-size reading view for story letters and notes
│   ├── tab_focus.py                 # TabFocus: which tabbed window [Tab] drives (engine-agnostic)
│   ├── inventory_ui.py              # InventoryUI (draggable 5x5 grid, equip slots, rarity borders, Ctrl-to-Compare)
│   ├── catch_book.py                # CatchBookUI (underground studio stage at Y=-240 + 3-row Gathering [1-3] / Crafting [4-6] / Collection [7 Pets] tabs)
│   ├── tavern_lodging_ui.py         # InnLodgingUI, PersonalStashUI, TavernNoticeBoardUI
│   ├── history_book_ui.py           # HistoryBookUI (scrollable parchment Chronicle: shared `CloseToggleButton` + `PadlockToggleButton` on the top-right edge, unlock to drag the book; quest-log-style scrollbar with arrows and draggable thumb, driven from `tick`)
│   ├── spellbook_ui.py / spell_art.py # [L] parchment spellbook spread; spell glyph & scroll icon textures
│   ├── spell_bar_ui.py              # SpellBarUI: draggable 5-slot action bar; owns spell and slot dragging
│   └── thought_bubble.py            # ProfessionThoughtBubble (floating rod/pickaxe/leaf icon over player)
│
├── tools/                           # Headless diagnostic simulators & stress-test profilers
│   ├── sim_economy.py / sim_emergent_systems.py  # Multi-run market & full-year living-world emergence simulators
│   ├── render_world_map.py                       # Draws the wiki World Atlas voxel diorama (run by hand)
│   ├── audit_spells.py                           # Ad hoc spell directionality & damage-ladder audit
│   ├── sim_combat.py / sim_loot_crafting.py      # 10,000-fight 20 Hz arena meta simulator & L1-L99 loot/crafting Monte Carlo
│   ├── sim_emergence_10yr.py / fuzz_state_persistence.py  # 1,000-day adversarial emergence & 50,000-op save/load state fuzzer
│   ├── qa/                                       # Game-mechanics audits (run_all.py); quick forms run in the unit suite
│   ├── sim_story_quests.py          # Headless story-chain playthrough with random misbehaviour (run by hand)
│   ├── make_app_icon.py / make_shortcut.ps1      # Redraw the app icon; Windows shortcut to the .bat with that icon
│   ├── sim_war_table.py             # War Table balance report: practice and real-raid win rates and costs
│   └── profile_3d_scenes.py         # Offscreen OpenGL 34-zone GeomNode draw-call & 5-cycle teardown leak profiler
├── wiki/                            # Auto-generated GitHub Pages 3D Explorer's Guide
│   ├── export.py                    # Headless exporter (via core/ursina_headless_shim.py) -> wiki/data.json
│   ├── data.json                    # Serialized 3D primitive trees, palettes, stats for all content
│   ├── index.html / app.js / styles.css / world-map.jpg / world-map-regions.js
└── tests/
    ├── _mesa_base.py                # Cached headless fixtures (clone_world_data, get_wiki_data, cached_dungeon, shared year sim)
    ├── test_mesa.py                 # Auto-discovers 66 headless unit suites (`test_*.py` excluding `*_smoke.py`) via `load_tests` — 954 unit tests
    └── test_smoke.py                # Unified `--no-save` offscreen Panda3D/Ursina runner (30 smoke tests; excludes `test_story_quests_smoke.py`)
```

---

## 2. Coordinate Systems & Angle Conventions

Understanding Ursina/Panda3D's coordinate space avoids 90% of spatial bugs when placing props, doors, or UI elements:

### 3D World Space (`scene`)
- **`+X` = East**, **`-X` = West**
- **`+Y` = Up** (vertical elevation; water level is roughly `-1.25` to `-0.18` depending on biome; indoor floors are `Y = 0.0`)
- **`+Z` = North**, **`-Z` = South**
- **World Bounds:** Overworld spans `X ∈ [-230, +230]`, `Z ∈ [-230, +230]` (`WORLD_BOUND = 230.0` in `world/overworld_data.py` L24).
- **Heading / Yaw (`facing_deg` / `rotation_y`):**
  - `0°` faces **`+Z` (North)**. That means when building a 3D monster, weapon, or NPC rig in local space, **its front/face/eyes should point toward `+Z`**, its right hand is at `+X` (or `-X` depending on rig, check parent pivots), and its back/backpack is at `-Z`.
  - `+90°` faces **`+X` (East)** (`dx = sin(rad)`, `dz = cos(rad)`).
  - `±180°` faces **`-Z` (South)**.
  - `-90°` faces **`-X` (West)**.
  - Formula used everywhere (`core/player.py`, `assets/monsters/base.py`):
    ```python
    facing_deg = math.degrees(math.atan2(dx, dz))
    ```

### 2D Screen UI Space (`camera.ui`)
- Origin `(0.0, 0.0)` is the **exact center of the window**.
- Vertical `Y` spans **`[-0.5, +0.5]`** from bottom edge to top edge regardless of resolution.
- Horizontal `X` spans **`[-0.5 * window.aspect_ratio, +0.5 * window.aspect_ratio]`** (on a `16:9` window, `aspect_ratio ≈ 1.778`, so `X ∈ [-0.889, +0.889]`).
- All 2D UI elements **must** pass through `ui.theme.ui_layer(entity, draw_order)` (`setBin("fixed", order)`, `setDepthTest(False)`, `setDepthWrite(False)`) so overlapping quads and `Text` never Z-fight.

---

## 3. Zone State Machine & World Duck-Typing

`MesaUrsinaApp.current_zone` is one of **fifteen** registered zone IDs (`overworld`, `tomb`, `tavern`, `library`, `temple`, `fortress`, `bell_shrine`, `castle`, `cinder_city`, `auction_hall`, `shop_tailor`, `shop_tanner`, `shop_lodge`, `shop_forge`, `shop_bank`) managed by `ZoneRegistry` (`core/zone_manager.py`):

![Zone Lifecycle State Machine](diagrams/architecture/zone-lifecycle-state-machine.svg)

```mermaid
stateDiagram-v2
    [*] --> overworld
    overworld --> tomb : "[F] at any of 7 overworld dungeon portals\nenter_tomb(theme=...)"
    tomb --> overworld : "[F] at Room 0 South exit\nexit_tomb()"
    overworld --> tavern : "[F] at Pinecrest Inn door\nenter_tavern()"
    tavern --> overworld : "[F] at Inn front door\nexit_tavern()"
    overworld --> library : "[F] at Crownwatch Library\nenter_interior('library')"
    library --> overworld : "[F] at Library south door"
    overworld --> temple : "[F] at Crownwatch Temple\nenter_interior('temple')"
    temple --> overworld : "[F] at Temple south door"
    overworld --> fortress : "[F] at Hollow Tree Fortress\nenter_interior('fortress')"
    fortress --> overworld : "[F] at Fortress exit"
    overworld --> bell_shrine : "[F] at Sunken Bell-Shrine\nenter_interior('bell_shrine')"
    bell_shrine --> overworld : "[F] at Upper Belfry exit"
    bell_shrine --> tomb : "[F] in Sunken Undercroft\nenter_tomb(theme='desecrated_fane')"
    tomb --> bell_shrine : "[F] at Desecrated Fane Room 0 exit\nreturns to Sunken Undercroft"
    overworld --> castle : "[F] at Crownwatch Castle gate\nenter_interior('castle')"
    castle --> overworld : "[F] at castle exit\n(camera re-faces the player's front)"
    overworld --> auction_hall : "[F] at Crownwatch Auction House\nenter_interior('auction_hall')"
    auction_hall --> overworld : "[F] at hall south door"
    overworld --> shop_zone : "[F] at tailor/tanner/lodge/forge/bank\nenter_interior('shop_<key>')"
    shop_zone --> overworld : "[F] at shop south door"
```

### Cosmetic Familiar & Wizard's Portal Hooks (`main.py`)
- **Pet (`PetManager`, `core/pets.py`; PR #444):** `MesaUrsinaApp.pets` / `_pet_vis` are created next to `PlayerEffectManager`. `_update_pet(dt)` runs once per frame right after `cam_rig.update` (movement-allowed branch only; the Catch Book early-return skips it and hides the rig). It lazily restores `profile.active_pet` on the first frame, checks about once per second that the charm is still in the pack (`owns_pet_item`; otherwise the pet quietly goes home), then steps `PetManager.update` with `_pet_ground` (`sample_ground_3d` / `sample_ground`) and `_pet_collide` (`resolve_collisions_3d` / `resolve_collisions`) of `active_world`. `zone_key=self.current_zone`, so any zone change or teleport snaps the pet beside the player. `InventoryUI.on_use_pet` (`_on_use_pet_item` -> `_set_active_pet`) is the only summon entry point; it never toasts (chat line only). See chapter 02.
- **World date persistence (PR #455):** `MesaUrsinaApp.persist()` writes the calendar into `PlayerProfile.world_history`, and closing the window also persists (`base.exitFunc` is wrapped). `--time` now defaults to `None`: the saved hour is used, else `17.5`; an explicit `--time` overrides only the hour.
- **Wizard's Portal (PR #443):** the `wizard_portal` staff spell emits a `CombatEvent(kind="portal")`; `main` pre-checks `portal_blocked_reason()` (reuses `fast_travel_blocked_reason`, refuses inside the Temple), spawns `CombatVisualManager.spawn_portal_swirl` and `_begin_portal_teleport()` starts the `PORTAL_TELEPORT_DELAY` (1.25 s) countdown. `_update_portal_teleport(dt)` then runs `_teleport_party_to_temple()`: close windows, clear projectiles, unwind tomb/interior, and `enter_interior("temple", spawn_override=TEMPLE_PORTAL_SPAWN)` (new optional `(x, z, facing)` argument that replaces the zone's door spawn). The mercenary and summons follow via `_sync_mercenary_to_active_zone` as for fast travel; KO cancels a pending portal.

### Fast-Travel Unwind & Deep-Underground Restriction
- `fast_travel(biome_key)` (`main.py`) cleanly unwinds **any** active zone before teleporting to `FAST_TRAVEL_SPOTS[biome_key]`: it first exits `"tomb"` if active, then exits `"tavern"` or any registered interior (`self.zones.get(self.current_zone) is not None`, resetting the bell-shrine elevator to `"upper"` if needed).
- `fast_travel_blocked_reason()` disallows fast travel (both opening `[U]` and calling `fast_travel()`) while deep underground in the **Sunken Undercroft** (`bell_shrine` with `level == "lower"` or while riding the shaft elevator) or inside the **Desecrated Fane** (`active_dungeon_theme == "desecrated_fane"`).
- It also refuses on the **Far Shore** (only Orlan's ship crosses, so Wizard's Portal is blocked too). `[--biome farshore]` starts there for testing; `START_SPOTS` (`world/overworld_data.py`) is the list of launch points, and `VOYAGE_SPOTS` the ship arrivals.

### The `World` Duck-Typed Interface
`ExplorerController`, `CameraRig`, `Monster.update_ai`, and `CombatController` do **not** hardcode `WorldData`. Instead, `MesaUrsinaApp.active_world` returns whichever zone data object is active (`WorldData`, `TombRoomWorldData`, `TavernWorldData`, `LibraryWorldData`, `TempleWorldData`, `FortressWorldData`, or `BellShrineWorldData`). Every zone data class implements the same minimal contract:

| Method / Attribute | Signature | Purpose |
| :--- | :--- | :--- |
| `sample_ground(x, z)` | `(float, float) -> tuple[float, bool]` | Returns `(floor_y, is_in_water)` at `(x, z)`. Multi-floor zones (`TavernWorldData`, `CastleWorldData`, `TombRoomWorldData`, etc.) also provide `sample_ground_3d(x, z, current_y)`, honored by the player, `PetManager`, `Monster.update_ai`, `sync_player_allies_to_zone`, and `CombatController` companions (with a `0.72u` sudden cliff step-up guard). |
| `resolve_collisions(x, z, player_radius=0.35)` | `(float, float, float) -> tuple[float, float]` | Pushes an entity out of walls/pillars/props and clamps inside room or world bounds. Multi-floor zones also provide `resolve_collisions_3d(x, y, z, radius)` for elevation-aware monster and companion movement. |
| `camera_bounds` or `camera_bounds_for_pos(x, y, z)` | `tuple[min_x, max_x, min_z, max_z, max_y]` | Optional indoor bounding box read by `CameraRig` so 3rd-person and isometric cameras never clip outside room walls or ceilings. |

When transitioning zones (`enter_tomb`, `enter_tavern`, `enter_library`, `enter_temple`), `MesaUrsinaApp`:
1. Cancels any active Fishing or Mining session and clears in-flight projectiles (`combat.clear_projectiles(currency)`).
2. Hides `world_scene.root.enabled = False` and `mmo_vis.set_world_visible(False)` so the entire overworld costs **zero** GPU draw calls while indoors.
3. Enables the target interior scene (`temple_scene.set_active(True)`), swaps `self.player.world = self.temple_data`, teleports the player to the interior spawn point, and snaps `self.cam_rig`.

---

## 4. Per-Frame Execution Order (`MesaUrsinaApp.update`)

Every frame Ursina calls `update()` in `main.py`, which delegates to `app.update()`. `dt` is clamped (`dt = max(1e-4, min(0.05, utime.dt))`) so window drags or alt-tabs never tunnel physics through walls. `update()` itself only dispatches to `_tick_world_clock`, `_tick_gameplay` (combat results go to `_handle_combat_events`), `_tick_player_effects`, `_tick_zone` (one `_tick_zone_<zone>` method per zone) and `_tick_hud`:

![Per-Frame & Multi-Rate Tick Sequence](diagrams/architecture/frame-and-tick-sequence.svg)

```mermaid
flowchart TD
    A["Frame Start: clamp dt <= 0.05s, update fps_ema"] --> B["Poll [F5] ManualUpdater & [F8] _pending_restart_timer"]
    B --> C["Tick OreDeposit & HerbNode respawn timers (overworld + active tomb)"]
    C --> D{"catch_book.is_open?"}
    D -- Yes --> E["Disable fog, apply_studio_lighting(), spin 3D specimen at Y=-240, return early"]
    D -- No --> F["Advance time_of_day, WorldHistory calendar, EmergenceManager hourly ticks, _update_world_event, Inn vacancy & Camp decay"]
    F --> G{"Modal UI or Minigame blocking movement?"}
    G -- No --> H["Read WASD/Shift -> tick Fishing/Mining -> ExplorerController.update_physics -> CameraRig.update"]
    H --> I["CombatController.update (monster AI within 68u, spells, projectiles, coin magnet) -> CombatVisualManager.update -> _check_landmarks()"]
    G -- Yes --> J["Tick NPC needs + AtmosphereController.update (sky/sun/fog)"]
    I --> J
    J --> K{"Branch by current_zone"}
    K -- overworld --> L["tick_local_ecosystem (2Hz) -> WorldScene.update (chunk culling) -> MMOSimulator.update -> MMOVisuals.update"]
    K -- tomb --> M["TombScene.update + chat-only UI"]
    K -- tavern --> N["Tick Dice/Darts minigames -> TavernData.update -> TavernScene.update"]
    K -- library --> O["LibraryScene.update + HistoryBookUI.update"]
    K -- temple --> P["TempleScene.update"]
    L & M & N & O & P --> Q["Tick PlayerEffectManager (Bless/Regen) -> ActiveBuffBarUI & PlayerSpellAuraVisual"]
    Q --> R["Refresh HUD (5Hz status line, HP bar, Minimap/FullMap, Bite/Strike banner, 10Hz proximity hint & ThoughtBubble, Inventory tooltip)"]
```

---

## 5. Complete Keybinding → Handler Reference

All discrete key events pass through `MesaUrsinaApp.handle_input(key)` (`main.py`). It offers the key to the `_input_*` handlers in priority order; each returns `True` once it has consumed it. Modal overlays (`_input_modals`), tavern games, screens, windows and targeting come before the gameplay keys in `_input_world`:

| Key(s) | Context | Handler / Effect in `main.py` |
| :--- | :--- | :--- |
| `F8` | Anywhere (top priority) | `trigger_quick_restart()` — saves profile and spawns a fresh Python process after `0.12s`. |
| `Esc` | Layered priority | Closes active minigame (`Darts`/`Dice`) → `HistoryBookUI` → `ClericDialogUI` → `InnLodgingUI` → `PersonalStashUI` → `NoticeBoardUI` → `FastTravel` → `CatchBook` → `FullMap` → `Inventory` → `Help` → shrinks `Expanded` Chat to `Compact` → saves & quits game. |
| `W` / `A` / `S` / `D` | Gameplay (`held_keys`) | Camera-relative movement in `update()` (`Shift` = sprint `7.2 u/s` vs walk `4.5 u/s`). Moving cancels active Fishing/Mining. Held keys are automatically zeroed while the game window loses foreground focus (PR #381) so Alt-Tab never leaves movement stuck. |
| `Arrow Keys` / `Right-Drag` | Gameplay | Rotates `CameraRig` yaw and pitch (clamped so view never inverts). |
| `+` / `-` / `Mouse Wheel` | Gameplay (or Scrollable UI) | Adjusts `CameraRig` zoom (`1.12x` steps) or scrolls `CatchBookUI` / `HistoryBookUI`. |
| `Space` | Gameplay / Professions | Reels fish during `BITE`, strikes vein during `STRIKE`, or jumps (`vy = 6.9`) when grounded. |
| `Left-Click` / `J` | Gameplay | `_handle_attack_button()` — swings equipped weapon (`CombatController.try_attack`), ignored if cursor is over any HUD pane. A press on the action bar is taken by `SpellBarUI.press()` first. |
| `Ctrl` + `Left-Click` | Gameplay | With an equipped staff, wand or charged mace, casts its spell at the clicked target (`try_cast_staff_spell`). |
| `Z` | Gameplay | `combat.toggle_sheath()` — draws or sheaths the player's 3D sword. |
| `F` | Contextual Interact | `_handle_contextual_action()` (`main.py` L1121) — enters/exits tombs & buildings, opens Chronicle book, talks to Cleric/Librarians/Tavern NPCs, toggles inn doors/curtains, opens stash/notice board, starts Darts, sleeps in owned/rented bed, gathers herbs, mines ore, packs up camp, or casts fishing line. |
| `R` | Pinecrest Inn (`tavern`) | Opens `InnLodgingUI` near Innkeeper Bramwell, or starts `TavernDiceSession` with a downstairs patron. |
| `B` | Overworld | `try_pitch_camp()` — validates dry, flat, non-colliding land (`validate_camp_spot`) and spawns a persistent Explorer Camp. |
| `U` | Overworld / Safe Zones | `toggle_fast_travel()` — opens modal 2-column biome picker (`WASD`/Arrows + `Enter` or mouse click). |
| `M` | Every zone with a map | `cycle_map_mode()` — cycles `Minimap` → `Full Map` → `Zone & Time pill` → `Off` (buildings skip the minimap). |
| `Tab` | Any tabbed window | `TabFocus.cycle()` — next tab of the last-used window, the player's own by default (chapter 07). |
| `I` | Anywhere | `toggle_inventory()` — toggles draggable 25-slot `InventoryUI` (`Right-Click` clears selection; on a letter or note it opens `LetterUI`). |
| `L` | Anywhere | `toggle_spellbook()` — opens the spellbook (calls `_close_all_windows()` first and re-shows a closed action bar). While open: wheel / arrows / `A` `D` turn pages, `1`–`5` put the hovered spell in that slot. |
| `1`–`5` | Gameplay | `_use_action_slot(n)` — casts the slot's spell at the pointer (heals and buffs fall back to the player; Dispel does so only when there is an affliction to remove) or consumes the slot's item. Empty slots and used-up items do nothing. Popups that read number keys consume them first. |
| `C` | Anywhere | `toggle_catch_book()` — toggles 3D `CatchBookUI` (`1`-`7` switch Fish/Mine/Herb/Cook/Brew/Forge/Pets tabs). Opening it first calls `_close_all_windows()`, closes fast-travel and hides `buff_bar_ui` / `summon_buff_bars_ui` (their `update()` is skipped while the book is open, so they would otherwise bleed through the full-screen stage). |
| `G` / `K` | Anywhere | `mmo_vis.cycle_chat_mode()` (`Compact` → `Expanded` → `Off`) / `mmo_vis.cycle_chat_tab()` (`All` → `Dialogue` → `Combat`). |
| `Y` | Anywhere | Waves to nearby simulated explorers or tavern patrons (triggers reactive wave + speech bubble). |
| `V` | Gameplay | `cam_rig.reframe(player)` — smooth re-frame of the isometric camera. The camera is **isometric-only** (`CameraRig.MODES = ("isometric",)`); indoors it uses raised ceilings and `indoor_isometric_pose()` room-entry framing. |
| `O` | Anywhere | `toggle_mercenary_inventory()` — opens the hired mercenary's equipment/inventory window (drag items between pack and merc). |
| `Right-Click` (hold) | Gameplay | With a shield equipped, raises it (`core/blocking.py`; Dexterity-scaled block chance). Weapons never cast on right-click. |
| `Right-Click` (action bar spell) | Gameplay | `_aim_action_slot()` enters target-selection mode for that spell (**Left-Click** a target, **Right-Click**/`Esc` cancels) without raising the shield. |
| `Right-Click` (UI) | Inventory / Equipment | On a charged non-weapon item or beneficial-spell staff or mace, invokes 1 spell charge; on a campfire cooking slot returns 1 ingredient. |
| Chat `/sit` `/bow` `/wave` | Chat input | Parsed by `core/chat_commands.py` into emote submissions (`/bow` sheathes the drawn weapon/shield, bows, then restores). |
| Chat `/worldevent` (`/we`) | Chat input | Dev/testing command (`spawn \| party \| status \| skip \| win \| wipe \| clear`) routed to `WorldEventSim.debug_command()` in `main.py`. |
| `N` / `T` | Gameplay | Jumps `time_of_day` to next preset (`Dawn`/`Noon`/`Sunset`/`Night`) / cycles clock speed (`Normal`, `Fast`, `Paused`). |
| `X` | Anywhere | Toggles `profile.show_enemy_health_bars` (persisted in `save.json`). |
| `H` / `?` / `/` | Anywhere | Toggles Controls Help modal (`self.help_root`). |
| `F1` | Anywhere | Toggles `self.hud_root` visibility for clean cinematic views. |
| `P` | Anywhere | `save_screenshot()` — saves timestamped PNG to `screenshots/mesa-YYYYMMDD-HHMMSS.png`. |
| `F2` | Anywhere | Toggles sun and moon shadows (`profile.sun_shadows`, saved); off skips the shadow-map pass and raises the frame rate. |
| `F5` | Anywhere | `trigger_manual_update()` — checks `origin/main`, fast-forwards if clean, and restarts if updated. |

---

**Number keys in popups (PR #449):** the explorer menu and mercenary hire window accept digit keys (`MercenaryHireUI.handle_key`: `1..N` picks a contract card; with the replace bar up, `1` confirms and `2` cancels). Yes/no popups (`DiscardConfirmModal`, `SideJobConfirmModal`, the merchant purchase confirm) accept `1` for yes and `2` for no.

## 6. Performance Rules (Why the Game Runs at 60 FPS)

Panda3D/Python's main bottleneck is **CPU per-Entity draw-call submission and Python scene-graph state changes**, NOT triangle count. Keep these six rules in mind whenever adding content:

1. **Batch Static Props & Articulated Limb Pivots (`world/mesh_utils.py`, PR #388/#389):**
   - Never leave hundreds of static cubes (trees, flowers, bricks, pews, multi-cube limb details) as separate `Entity` instances, and **never call Ursina's stock `entity.combine()`** (which scans global `scene.entities` in quadratic $O(|\text{scene.entities}|)$ time).
   - Use `batch_static_bucket(bucket, ...)` / `extract_bucket_packed_buffer(bucket)` (`world/mesh_utils.py`), which walks only `bucket.getChildren()` in $O(\text{subtree})$ via NumPy `4×4` transforms, writes directly into a zero-copy packed `(N, 10)` float32 Panda3D `GeomVertexData`, bulk-destroys subtree leaves, and calls `prune_scene_entities()`.
   - In the overworld, parent static props to `self._static_parent(x, z, emissive=...)` (`world/overworld_scene.py`), which merges every `34×34` chunk into **1 lit mesh + 1 unlit mesh** and persists packed chunk buffers **plus static prop colliders** (`manifest.json` `{"chunks", "colliders"}`) to a SHA-256 content-addressed disk cache under `~/.mesa-adventure/cache/prop_chunks_<hash[:16]>/` (`prop_chunks_v2`). Permanent world campfire stone/log rings bake directly into those spatial chunks while live dynamic FX build separately in `_build_dynamic_overworld_fx()`, so warm boots skip `_populate_props()` (and its per-biome `_props_<biome>` methods) completely (~`3.05 s` warm boot). `world/painted_art.py` likewise caches zlib-compressed procedural canvases under `~/.mesa-adventure/cache/art_<hash[:14]>/`.
   - For articulated character, townsfolk, wanderer, and opaque monster rigs, `batch_rig_static_bones(rig)` (plus `_BoneBatchTintProxy` for monster hit-flash/enrage tinting and `batch_entity_group_by_parent` / `batch_part_tuples_by_parent` for dynamic armor/weapon overlays) merges unreferenced static leaf cubes per bone pivot into 1 `GeomNode` (auto-no-oping in headless `ShimEntity` mode so Wiki exports and Z-fighting tests inspect individual unbatched boxes).
2. **Guard Hardware Cursor Mutations; `.enabled` Is Guarded For You:**
   - Stock Ursina runs Panda3D `show()` / `stash()` on every `enabled` assignment, even an unchanged one. `install_unchanged_enabled_skip()` (`world/mesh_utils.py`) patches the setter at startup to return early when nothing changes, so new code can assign `ent.enabled` directly (existing `_set_enabled` helpers are harmless). Cursor mutations still need their own guard (`GameCursorManager`).
3. **Dirty-Check `Text.text` Assignments:**
   - Setting `text_entity.text = same_string` every frame rebuilds Panda3D's text glyph geom and tanks FPS. Cache `self._last_label` and only assign `text_entity.text` when the string actually changes, or throttle HUD refreshes (e.g. `5 Hz` for status text, `10 Hz` for proximity hints).
4. **Never Add Raw `PointLight`s Directly to Props:**
   - Ursina's `lit_with_shadows_shader` binds a strict light budget (`AtmosphereController` manages `sun_light`, `ambient_light`, and a pooled nearest-campfire/shrine light). Use `shader=unlit_shader, unlit=True` with warm emissive colors `(255, 214, 96)` for candles, lanterns, gems, and spell cores—they look bright at zero shader cost!
5. **Respect Distance Culling Radii:**
   - Monster AI skips unengaged off-screen movement beyond **`68u`** (`CombatController._update_monster`).
   - Monster 3D rigs hide beyond **`56u`**, and overhead monster UI hides beyond **`22u–30u`**.
   - Overworld prop chunks cull beyond **`58u`** (`CHUNK_VIEW_RADIUS`), terrain chunks beyond **`96u`**.

- **Skip idle entities:** `install_idle_entity_skip_fix()` (`world/mesh_utils.py`) swaps in `core/entity_updates.run_entity_updates`, which asks whether an entity has anything to run before walking its parent chain.
- **Line of sight is asked last:** `Monster.try_cast_loadout` and the Overseer's channel take a `has_sight` callback and only call it once a spell is ready and in range. Cooldowns keep ticking while the target is occluded.
- **Disk writes are throttled:** `MesaUrsinaApp.persist()` syncs the profile immediately but writes `save.json` at most once per `SAVE_MIN_INTERVAL_S` (1 s). Quit, restart and update paths pass `flush=True`.

6. **Keep Memory Flat (~197 MB RSS / ~1,933 Post-Boot Entities): Asset-Folder Scope, Lazy Interiors, Lazy Modal UIs & Font/State GC (PR #260/#275/#389/#390/#453/#473):**
   - Before instantiating `Ursina()`, `configure_ursina_environment()` (`main.py`) points `application.asset_folder` at `assets/` (so uncached primitive/texture lookups never recursively glob `.venv/`), while `_get_model_triangles()` (`world/mesh_utils.py`) checks `application.internal_models_compressed_folder` first and `install_texture_del_fix()` initializes `Texture._cached_image = None` on `Texture(PandaTexture)` wrappers for clean GC teardown.
   - Interior and dungeon scenes are **not** built or imported at startup: `main.py` defers the 12 interior/dungeon/minigame scene module imports into its `_build_*_scene` factories (`TYPE_CHECKING` annotations only), `ZoneSpec` (`core/zone_manager.py`) declaratively carries `scene_factory`, `unload_on_exit`, `on_unload`, `loading_label`, `no_map_toast`, `on_enter`, `on_exit`, and static indoor `sun_rgb` / `ambient_rgb`; `ZoneRegistry.get_scene()` lazily builds a scene on first entry, `set_only_active_scene()` deactivates/unloads the others, and `unload_scene()` frees it. All **9** `TombDungeon` themes are likewise built on demand through `_get_dungeon(theme)` with entry/exit metadata (`seed_offset`, `landmark_id`, `return_zone`, `exit_label`, `exit_toast`, `outdoor_sky`) driven from `DUNGEON_SPECS` (`core/living_dungeons.py`), while `INTERIOR_EXIT_KINDS` unifies interior exit dispatch in `main.py`.
   - Dormant modals, dialogs, and overlays (`InventoryUI`, `MerchantShopUI`, `CatchBookUI`, `HistoryBookUI`, `CookingUI`, `MercenaryInventoryUI`, `MercenaryHireUI`, `AuctionHouseUI`, `ExplorerTradeUI`, `PersonalStashUI`, `InnLodgingUI`, `TavernNoticeBoardUI`, `NpcContextMenuUI`, `ExplorerContextMenuUI`, `MerchantDialogUI`, `ClericDialogUI`, `SplitStackModal`, `DiscardConfirmModal`, `DisenchantConfirmModal`, `SideJobConfirmModal`, `StoryNoteUI`, `LetterUI`, `ExplorerNotesModalUI`, `FenceDoorFeeUI`, `ForestmanTollUI`, `OverworldMiniMap`, `TombBlockMiniMap`, `FullMapOverlay`, `ActiveBuffBarUI`, `SummonBuffBarsUI`, `PlayerSpellAuraVisual`, plus `main.py`'s `help_root`, `ko_root`, `fast_travel_root`, and `exit_confirm_root`) defer construction via `_ensure_built()` / `_ensure_*_ui()` until first opened or active, and `CatchBookUI.close_book()` destroys `_specimen_root` on close.
   - `main.py` sets `OPENBLAS_NUM_THREADS=1` before importing `ursina`/`numpy` (saving ~480 MB of committed virtual memory on multi-core hosts) and calls `install_text_font_cache_fix()` (`world/mesh_utils.py`, PR #453) so Ursina's `Text.font` / `Text.resolution` setters only clear/reconfigure Panda3D's shared `DynamicTextFont` when `pixels_per_unit` actually changes—preventing orphaned 256×256 `DynamicTextPage` textures from leaking ~0.6–1.1 MB per zone visit.
   - `world/mesh_utils.py` provides packed vertex buffers (`pack_vertex_arrays`, `make_packed_geom_node`), `release_static_mesh_buffers(mesh)` (drops CPU-side copies after a mesh is generated/combined), `destroy_scene_light()` (clears Panda3D `LightAttrib` nodes on **both** `ursina.scene` and `builtins.render`, PR #416, and prunes `application.sequences` targeting the destroyed light, PR #453), and `flush_panda_state_caches(flush_geom_cache=...)` (runs `RenderState.garbageCollect()` / `TransformState.garbageCollect()` on `ZoneRegistry.unload_scene()`, cold prop-chunk bakes, and overworld chunk unloads), alongside `CombatVisualManager.clear_projectiles()` destroying transient `_nova_waves` and `_bolt_flashes` on zone exits.
   - Overworld ` cones` and `ellipsoids` clone shared unit-mesh templates (`_unit_cone_mesh`, `_unit_ellipsoid_mesh`), and herb nodes / ore deposits build **one unit-scale combined mesh per species / deposit type** attached via `instanceTo`.
   - Ore/herb distance culling and snow-biome checks run at **10 Hz**. Monster visuals are evicted via `_evict_monster_visual(mid)` on removal; stationary overworld NPC rigs stream at `64u` / `90u`, and simulated explorer `WandererVisual` rigs stream at `66u` / `92u` (`0.5 s` cadence in `MMOVisuals._sync_streamed_wanderers`) and evict completely when entering interiors or dungeons.

---

- **Never swallow an exception silently:** a deliberately ignored error in an `except Exception:` block calls `core/diagnostics.note_swallowed()`, which prints the traceback once per call site.

## 7. Recipes

### Recipe A: Adding a New Hotkey
1. Pick an unused key (check the table in Section 5 above).
2. Open `main.py` and locate `MesaUrsinaApp._input_world(self, key)` for gameplay keys. A key that must work while a window or modal is open belongs in the matching earlier handler (`_input_screens`, `_input_windows`, `_input_modals`).
3. Add an `elif key == "<your_key>":` branch:
   ```python
   elif key == "l":
       cal = self.world_history.calendar.format_full()
       self.set_toast(f"Realm Date: {cal}", 2.8)
   ```
4. Document the key in `HELP_TEXT` near the top of `main.py` (around L70–L108) so pressing `[H]` shows it in-game.

### Recipe B: Adding a CLI Flag for Quick Testing
1. Open `main.py` and locate `build_parser()` (around L2296).
2. Add your argument:
   ```python
   parser.add_argument("--temple", action="store_true", help="Spawn directly inside Crownwatch Temple")
   ```
3. At the bottom of `MesaUrsinaApp.__init__` (`main.py` L261–L276), handle the flag:
   ```python
   elif getattr(args, "temple", False):
       self.enter_temple()
   ```
