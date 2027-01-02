# 02 — Monsters, Critters & 3D Rig Builders

Everything hostile, neutral, or wildlife-related in `mesa-adventure`—from towering Badlands Ogres down to tiny blinking Fireflies and breakable Dungeon Loot Chests—subclasses `Monster`.

---

## 1. The Thin 1-Level Monster Taxonomy

Located in `assets/monsters/base.py`:

```mermaid
classDiagram
    class Monster {
        <<abstract>>
        +str family = "generic"
        +bool indoor_allowed = True
        +bool aquatic = False
        +bool floats = False
        +bool can_cast_magic = False
        +bool never_engages = False
        +bool reflects_magic = False
        +tuple native_biomes = ()
        +steer(world, nx, nz, dt) bool
        +update_ai(dt, px, pz, world, player_alive) int
        +take_damage(amount, from_x, from_z, knockback) tuple
        +soften_melee(amount) int
    }
    class Undead {
        +family = "undead"
        +indoor_allowed = True
    }
    class Beast {
        +family = "beast"
        +indoor_allowed = False
        +can_cast_magic = False
    }
    class Humanoid {
        +family = "humanoid"
        +indoor_allowed = True
    }
    class Fiend {
        +family = "fiend"
        +indoor_allowed = True
    }
    class Ooze {
        +family = "ooze"
        +indoor_allowed = True
    }
    class Aquatic {
        +family = "aquatic"
        +indoor_allowed = False
        +aquatic = True
    }
    class Critter {
        +family = "critter"
        +indoor_allowed = False
        +never_engages = True
        +attack_damage = 0
    }
    class LootChest {
        +family = "destructible"
        +max_hp = 1
        +move_speed = 0.0
    }

    Monster <|-- Undead : Skeleton, Zombie, Rotten, Dweller, LastDweller, Lich, Revenant, Embalmed, Gravestepper, Mummy, SunPharaoh, Ghost, Mage, UndeadCleric,DreadSkull, CandelabraWraith, DrownedDeckhand, DrownedCaptain, DrownedAbbot, ZombieDwarf
    Monster <|-- Beast : Badger, Hedgehog, Bear, BrownBear, Yeti, YetiPatriarch, SnowWolf, BrownHorse, Mushroom, RedSalamander, Goblin, Orc, ShatteredSentinel, ChapelGuardian, ProfanedSeraph, WyrdHound, EmberCobra, GrassPython, Ironhorn, Scavenger, GreenDragon
    Monster <|-- Humanoid : Ogre, OgreMage, OgreWarlord, Pirate, SeaHag, Acolyte, Hierophant, CenserBearer, KeepSapper, BannerShaman, PetrifiedGolem, PetrifiedTitan, RuneforgeSentinel, AnvilWarden, Forestman, CrownwatchGuard, Cultist, CinderFlagellant, PlagueScavenger, Congregation
    Monster <|-- Fiend : BrimstoneImp, SootImp, Seer, Overseer, Tesseract, ArchTesseract, EchoShade, SconceCrawler, MachineElf, CobaltDemon
    Monster <|-- Ooze : Ozone, InkBlot, Ectoplasm, Quicksilver, CosmicTear, Seaweed, Magma
    Monster <|-- Aquatic : BarnacledHulk, ReefLobster, MudCrayfish, SeaScorpion, TrapjawWorm, OldTidemother
    Humanoid <|-- Mercenary : Torvald (merc_barbarian), Vex (merc_rogue), Fennick (merc_hedge_mage), Lirael (merc_bard)
    Monster <|-- Critter : Penguin, Butterfly, Squirrel, Stoat, Frog, LanternTurtle, Lizard, Rattlesnake, Crab, GlowMoth, Firefly, Snake, Sara, ChurchMouse, WyrdRat, ThreeEyedCrow
    Monster <|-- LootChest : Metal Loot Chest (drops 3D floor items & coins)
```

### 1.1 Notable Monster Archetypes & Reusable Hooks (`100` Registered Species)

`MONSTER_TYPES` (`assets/monsters/__init__.py`) registers **110 species** across 8 runtime `family` values (`undead`, `beast`, `humanoid` incl. 4 `Mercenary` subclasses and stationary `FlameTotem`, `fiend`, `ooze`, `aquatic`, `critter`, `destructible`):

- **Weekly World Bosses (`WORLD_BOSS = True`, `core/world_events.py`):**
  - **Ogre Warlord (`ogre_warlord`, Lv 37 `Humanoid` / `Ogre`):** `5,200` HP, `HugeClub + 52` base damage (`+18` enraged below 35% HP), flat `3` hide reduction, `0.2×` knockback, out-of-combat regen (`0.2%/s` after 20s unhit), and `player_damage` tracking in Petrified Badlands (`OgreWarlordVisual` at `BODY_SCALE = 0.72`).
  - **Yeti Patriarch (`yeti_patriarch`, Lv 38 `Beast` / `Yeti`):** `5,600` HP, `Yeti + 56` base damage (`+18` enraged below 35% HP), flat `4` permafrost-hide reduction, `0.15×` knockback, in Alpine Peaks (`YetiPatriarchVisual` at `BODY_SCALE = 1.32`).
  - Neither world boss is placed in `WorldData` or `EcologySim`; `main._update_world_event` spawns and removes them strictly from `WorldEventSim.boss_alive` (chapter 06 §5).
- **Tide hunters (`assets/monsters/drowning_flats.py`, `_TideHunter(Aquatic)`):** the five Drowning Flats species share tide sense (`depth`), `MUD_SPEED`, `is_submerged` / `is_lurking` (no nameplate or shadow), a reduced `damage_scale` while hidden, and announced wind-ups that leave them exposed. Roster and behaviour: chapter 09.
- **Tomb Sanctum Bosses (`TOMB_BOSS = True`, `assets/monsters/tomb_bosses.py`, `visuals/tomb_bosses.py`):** One boss per tomb theme (while `astral_realm` keeps `ArchTesseract`). Each inherits `_SanctumBoss` ahead of a resident species (`class SunPharaoh(_SanctumBoss, Mummy)`), sets `monster_rank = "boss"`, never flees, enrages once at `<= 50%` HP (`second_phase`: `+30%` speed, `+25%` damage), and builds a bespoke `_SanctumRig` with `_reveal()` second-phase geometry:

  | Theme | Boss (`species_id`) | Level / HP | Behaviour From |
  | :--- | :--- | :--- | :--- |
  | `sun_tomb` | Sun Pharaoh (`sun_pharaoh`) | 10 / 90 | `Mummy` |
  | `echoing_caverns` | Anvil Warden (`anvil_warden`) | 18 / 56 | `RuneforgeSentinel` |
  | `shattered_keep` | Shattered Sentinel (`shattered_sentinel`) | 27 / 62 | `Orc` |
  | `forsaken_chapel` | Profaned Seraph (`profaned_seraph`) | 28 / 66 | `ChapelGuardian` |
  | `smugglers_grotto` | Drowned Captain (`drowned_captain`) | 33 / 68 | `DrownedDeckhand` |
  | `the_ossuary` | Petrified Titan (`petrified_titan`) | 38 / 88 | `PetrifiedGolem` |
  | `desecrated_fane` | Drowned Abbot (`drowned_abbot`) | 54 / 360 | `Revenant` |
  | `crownwatch_catacombs` | Last Dweller (`last_dweller`) | 98 / 900 | `Dweller` |

- **Crownwatch Catacombs End-Game Specialists (Lv 90):**
  - **Dweller (`dweller`, `Undead`):** `260` HP, `48` melee damage, slow heavy striker (`ZombieVisual` subclass overriding `PALETTE`, `BODY_SCALE = 1.32`, `_build_extras()`).
  - **Embalmed (`embalmed`, `Undead`):** `230` HP ranged counterpart; plants feet between `3.2u` and `11.5u` with line of sight to lob explosive `nature`-damage acid vials (`VIAL_DAMAGE = 52`, `2.1u` splash, 6 liquid colors) via `try_ranged_attack()`.
  - **Gravestepper (`gravestepper`, `Undead`):** `215` HP hooded ninja kiter; flings straight fast throwing stars (`STAR_DAMAGE = 44`, plain `nature` damage, no splash or poison DoT) from `6.0–14.0u` and backs away via `step_flee_with_corner_guard` when closed on.
  - **Ectoplasm (`ectoplasm`, `Ooze`):** `260` HP form-shifter toggling every `>= 3.0s` (`shift_form()`) between **Mist** (`80%` `physical_phase_chance`, vulnerable to magic) and **Core** (`0%` phase, heavy melee `52` dmg, routes incoming magic through `magic_hit_response(damage, damage_type)` to take `1` chip damage and bounce or absorb-heal `3%` max HP; heavy knockback `>= 4.0` staggers it).
  - **Crimson Congregation (`congregation`, `Humanoid`):** `260` HP stationary choir (`move_speed = 0`, `attack_damage = 0`) alternating `ArchmageEnrage` and `ArchmageHaste` across nearby non-critter allies every `14.0s` via `_cast_allied_war_chant()`.
- **Regional Rosters (Cinderstead, Runeforge & Far Shore):**
  - **Cinderstead Comet-Ruin Roster:** `Cultist` (Lv 18 caster `Humanoid` summoning `BrimstoneImp` / `CobaltDemon` minions via `ArchmageSummonFiend`, capped at 2 active demons), `WyrdHound` (Lv 14 `Beast`), `CinderFlagellant` (Lv 16 `Humanoid`), `PlagueScavenger` (Lv 19 `Humanoid`, thrown wyrd-flasks), plus critters `WyrdRat` and `ThreeEyedCrow` (combat kills drop `rg_wyrd_dust`).
  - **Runeforge & Caldera:** `RuneforgeSentinel` (Lv 14 elite construct in `echoing_caverns` triggering **Runic Furnace Overdrive** below 50% HP: `+2` melee damage, `1.32×` speed for `12s`), `Magma` (`Ooze` lobbing `AdeptFireball` in `caldera` / `shattered_keep`), and `Lich` / `Revenant` (5-minion pack summoners via `adept_bone_stir` / `archmage_shambling_wake`).
  - **Far Shore Savannah (`Lv 60+`):** `GreenDragon` (Lv 63 elite `Beast` rendered out to `100u`, breathing `dragon_fire` cones from `3.6–13.0u`), `Ironhorn`, `Scavenger`, `EmberCobra`, and `GrassPython` (`visuals/dragons.py`, `visuals/savannah.py`).
- **Reusable Defense, Movement & Ambush Hooks (`assets/monsters/base.py`):**
  - **`soften_melee(amount)` (`Hedgehog`):** Melee-only defense hook; first melee hit lands in full and curls `Hedgehog` for `4.0s` (subsequent melee hits deal `1` damage at `0.35×` knockback; ranged and magic unaffected).
  - **`reflects_magic = True` (`CobaltDemon`):** `CombatController._try_reflect_magic()` bounces magical damage back onto its caster while skipping non-magical projectiles (`not bolt.is_magical`, e.g. arrows/bolts and thrown monster bombs/vials/stars).
  - **`physical_phase_chance` (`Ghost`, `EchoShade`, `Ectoplasm` Mist):** `70–80%` chance to phase through physical strikes while taking full magic damage.
  - **`is_magic_exhausted()`:** Staff-wielding casters (`SeaHag`, `DreadSkull`, `CandelabraWraith`) transition to melee once spell slots empty.
  - **`step_flee_with_corner_guard(world, away_x, away_z, step)`:** Commits cornered kiters/fleers to halting or escaping laterally instead of oscillating in corners.
  - **Bespoke Chapel & Wildlife Hooks:** `Hierophant` (`kneels_for_mercy = True` when alone), `CandelabraWraith` (`lit_candle_count: 5 -> 0` per cast), `SconceCrawler` (`disguised = True` as a 3-candle floor dish until approached within `6.2u` or struck), and `Rattlesnake` (mesa critter shaking its tail rattle near explorers and dropping `rg_spider_venom`).

---

## 2. Atomic Parameters of `Monster`

### 2.1 Class-Level Trait Attributes (`assets/monsters/base.py`)

| Attribute | Type | Base Default | What It Controls & What Reads It |
| :--- | :--- | :--- | :--- |
| `family` | `str` | `"generic"` | Taxonomic badge (`"undead"`, `"beast"`, `"humanoid"`, `"fiend"`, `"ooze"`, `"aquatic"`, `"critter"`, `"destructible"`). Drives elemental affinities (`core/elements.py`), undead status immunities (`core/status_effects.py`), and Explorer's Guide filters. |
| `indoor_allowed` | `bool` | `True` | `False` on `Beast`, `Aquatic`, `Critter`. Signals whether the creature may appear inside dungeons/tombs (enforced by unit tests & wiki traits). Override to `True` on dungeon-dwelling beasts. |
| `aquatic` | `bool` | `False` | Read by `Monster.update_ai`: if `False`, deep water blocks movement; if `True`, **dry land** blocks movement so the monster stays in rivers/lakes. |
| `floats` | `bool` | `False` | Allows hovering casters (`Lich`, `MachineElf`, `DreadSkull`, `CandelabraWraith`) to cross water unhindered. |
| `can_cast_magic` | `bool` | `False` | Set `True` on spellcasters (`Mage`, `OgreMage`, `Mushroom`, `UndeadCleric`, `Acolyte`, `Hierophant`, `BrimstoneImp`, `Seer`, `Cultist`). Exported to wiki traits. |
| `never_engages` | `bool` | `False` | Set `True` on `Critter`. Forces `self.engaged = False` every frame even if struck, suppresses currency drops, and prevents enemy buffers from targeting critters. |
| `reflects_magic` | `bool` | `False` | Set `True` on `CobaltDemon` to reflect incoming magical damage onto the caster. |
| `native_biomes` | `tuple[str, ...]` | `()` | Biome IDs (e.g. `("valley",)` or `("dark_forest",)`). Read by `wiki/export.py` (`_extract_biomes`) to link monsters to biome pages. |

### 2.2 Constructor (`__init__`) Arguments (`base.py` L25–L34)

Every monster registered in `MONSTER_TYPES` **must** accept these standard keyword arguments so `spawn_monster(...)` and `wiki/export.py` can instantiate it cleanly:

| Parameter | Type | Default | Meaning |
| :--- | :--- | :--- | :--- |
| `monster_id` | `str` | *(required)* | Unique instance identifier in the zone (e.g. `"valley_badger_guard"` or `"sun_tomb_r04_m1"`). Keys `CombatVisualManager._monster_visuals` and seeds `self._rng`. |
| `x`, `z` | `float` | *(required)* | Spawn world coordinates (`home_x`, `home_z`). Used as the center of idle wandering (`1.2–4.2u` radius) and leash tethered distance (`leash_range * 1.4`). |
| `y` | `float` | `0.0` | Initial ground elevation (`sample_terrain_height(x, z)` outdoors, `0.0` in tombs). Updated every AI tick. |
| `temperament` | `str` | `"aggressive"` | Must be `"passive"` or `"aggressive"` (`ValueError` otherwise).<br>• `"aggressive"`: auto-engages when player enters `sight_range`, and drops coins (`72%` chance) when defeated.<br>• `"passive"`: wanders peacefully until struck via `take_damage()`, then turns `engaged = True` until leashed; never drops currency (`roll_monster_currency_drop`). Note: some subclasses like `ZombieDwarf`, `Pirate`, `Goblin`, `Orc`, `RedSalamander` force `temperament="aggressive"` in `super().__init__`, while `Critter` forces `"passive"`. |
| `facing_deg` | `float` | `0.0` | Initial yaw (`0° = +Z North`). Also used for directional mechanics like `Badger`'s `±75°` frontal shield block! |
| `seed` | `int` | `0` | Cross-process deterministic RNG seed (`seed ^ zlib.crc32(str(monster_id).encode("utf-8"))`, independent of `PYTHONHASHSEED`) for idle wander points, shield-raise decisions, damage rolls, and visual variants (`Butterfly.color_index`). |

### 2.3 Stat Properties (Override in Subclasses, `base.py` L76–L122)

| Property | Type | Default (`Monster`) | Meaning & Gameplay Impact |
| :--- | :--- | :--- | :--- |
| `species_id` *(abstract)* | `str` | — | Lowercase snake_case registry key (e.g. `"red_salamander"`). **Must** match its key in `MONSTER_TYPES` and `MONSTER_VISUAL_BUILDERS`. |
| `name` *(abstract)* | `str` | — | Human-readable display name shown above the HP bar, in the Combat Log, and in the Explorer's Guide. |
| `max_hp` *(abstract)* | `int` | — | Starting/maximum hit points (`1` for critters/chests, `8–18` for basic undead, `26–32` for Ogres). |
| `move_speed` | `float` | `2.75` | Chase speed (`u/s`) when `engaged == True`. (Compare player walk `4.5 u/s`, sprint `7.2 u/s`.) Multiply by `self.bless_speed_multiplier` if supporting Bless! |
| `wander_speed` | `float` | `1.25` | Relaxed patrol speed (`u/s`) when unengaged. |
| `sight_range` | `float` | `11.5` | Aggro detection radius (`u`) for `"aggressive"` monsters. |
| `leash_range` | `float` | `20.0` | Monster disengages (`engaged = False`) if player exceeds `leash_range` from monster OR monster exceeds `leash_range * 1.4` from `(home_x, home_z)`. A species that overrides `update_ai` without calling `super()` must do the same check itself (`CandelabraWraith`, `DreadSkull`). |
| `attack_range` | `float` | `1.85` | Melee strike reach (`u`). Monster stops advancing at `attack_range * 0.86` so it doesn't overlap inside the player. |
| `attack_damage` | `int` | `1` | Damage dealt per melee swing. If holding `self.weapon`, return `self.weapon.roll_damage(self._rng)`. |
| `attack_cooldown` | `float` | `1.35` | Seconds between consecutive melee attacks. |
| `collision_radius` | `float` | `0.42` | Horizontal radius (`u`) used both for world wall/prop collision AND for widening the player's weapon hit check (`dist <= weapon.reach + m.collision_radius`). Make larger for big monsters (e.g. `Ogre` uses `0.85`). |

### 2.3b Level, XP, Slow, Shield & Ally Hooks

| Member | Where | What It Does |
| :--- | :--- | :--- |
| `level` / `xp_reward` *(properties)* | `base.py` → `core/leveling.monster_taxonomy_for()` | Looked up in `MONSTER_LEVEL_XP` (`species_id → (level, base_xp)`). Unknown/custom species fall back to an HP/damage estimate; critters, loot chests and mercenaries grant **0 XP**. `CombatEvent.monster_xp_reward` carries it (forced to `0` for `is_player_ally`) and `main._award_monster_kill_xp()` applies `scaled_monster_xp()`. |
| `slow_timer`, `slow_speed_multiplier`, `is_slowed`, `slow_factor`, `apply_slow(duration=5.0, speed_multiplier=0.5)` | `base.py` | Timed **Adept's Slow**: scales ground speed (a stronger slow wins, duration refreshes — never stacks). Works from player staffs, allies and monster casters on anyone except the caster. |
| `shield_raise` (0..1), `guard_wants_up`, `tick_shield_guard()` | `base.py` + `core/blocking.py` | Shield-bearers (Forestman, Crownwatch Guard, mercenaries) raise their shield ~`75%` of the time, re-rolling every `1.5–3.0s`, using the shared `BLOCK_ARC_DEG = 75°` and `block_chance(dex)` math (chapter 03 §1.4). |
| `reflects_magic` | `base.py` / `cobalt_demon.py` | Reflects magical damage back onto the caster (`CobaltDemon`; see §1.1). |
| `is_player_ally`, `is_summoned`, `summoner_id`, `summon_lifetime`, `summon_materialize_timer`, `summon_dissipate_timer` | `base.py` | Summon/mercenary faction state. Allies are excluded from player damage, tomb room-clear counts and XP; summons materialize (`0.05 → 1.0` scale) and dissipate when `summon_lifetime` expires. |

### 2.4 Runtime State & AI Hooks

- **Timers & Flags on every `Monster`:**
  - `hp: int`, `alive: bool`, `engaged: bool`
  - `walk_phase: float`, `speed_ratio: float` (`0..1`) — read by the 3D Visual class to swing legs/arms proportionally to movement speed.
  - `hit_flash_timer: float` (`0.24s` on hit) — read by the Visual class to flash body parts coral-red `(255, 118, 102)`.
  - `attack_swing_timer: float` (`0.30s` on melee strike) — read by the Visual class to animate a weapon/claw swing.
  - `death_timer: float` — counts up once `hp <= 0`; at `1.25s`, `self.removed = True` (unless a subclass like overworld monsters or chests overrides behavior).
  - `heal_fx_timer`, `bless_timer`, `regen_timer`, `shadow_ward_timer`, `fervor_timer`, `flee_timer` — ticked by `CombatController` via `m.tick_restorative_effects(dt)` / `update_ai(dt)` and rendered as orbiting aura bars, rising ward rings, or hovering overhead red crosses by `CombatVisualManager` (all aura geometry/animation comes from the shared `ui/spell_fx_shapes.py`, also used by the player aura).
  - **Afflictions (`core/status_effects.py`):** `Monster.apply_poison/frailty/silence/sleep/dread/charm` (ticked by `tick_status_effects`; sleep reuses `is_stopped`, Charm flips `is_player_ally`, undead are immune to poison/sleep/dread, bosses/mercs/critters cannot be charmed). Hostile casters hold affliction slots in `Monster.status_slots` and dispatch via `try_cast_status`.
- **Optional Special AI Methods Checked by `CombatController._update_monster` (`assets/combat/controller.py`):**
  1. **Ranged Projectiles:** Queue `MagicProjectile` instances into `self._pending_projectiles` inside `update_ai(...)` (see `mage.py`, `mushroom.py`, `brimstone_imp.py`, or `seer.py` for vertical sky-strikes). `CombatController` drains them every frame via `m.pop_projectiles()`.
  - **Status-effect hooks (PR #466):** a species that overrides `move_speed` multiplies by `self.enrage_factor`. Silence mutes every `SpellSlot` the monster owns (`_bind_silence`), never thrown or physical attacks; custom support casting must check `is_silenced`. A monster under Dread (`is_dreading`) or Turn Undead (`is_turned`, `apply_turn`) runs `step_terror` instead of its species AI, so nothing re-engages until the timer ends, and it stops at deep water or a drop. `WORLD_BOSS` monsters cannot be charmed.
  - **Water in custom `update_ai` movement:** test each step with `self.is_water_blocked(world, gy, in_water)`, never bare `in_water`: walkers may wade shallows (down to `-0.35`, or any depth at a grotto's high tide), floaters go anywhere and aquatic species stay in. Multiply the speed by `self.water_speed_multiplier(world, self.x, self.z)`, which also carries Slow and Banish. `self.pick_wander_spot(world, min_r, max_r)` picks an idle target with no deep water on the way. A species that takes over combat movement should still delegate to `super().update_ai(..., player_alive=False)` while idle, or it never wanders (`DreadSkull`, `CandelabraWraith`).
  2. **Ally Enrage Buffs:** Implement `try_cast_ally_buff(self, dt: float, monsters: list[Monster]) -> list[Monster]` (see `assets/monsters/ogre_mage.py`).
  3. **Restorative / Blessing Spells:** Implement `try_cast_restorative(self, dt: float, monsters: list[Monster]) -> list[tuple[MagicAttack, Monster, int]]` (see `assets/monsters/undead_cleric.py`).
  4. **Ward & Fervor Spells:** Implement `try_cast_ward(self, dt, monsters)` (see `assets/monsters/acolyte.py` — casts `Adept's Ward: Shadow`) or `try_cast_fervor(self, dt, monsters)` (see `assets/monsters/hierophant.py` — casts `Adept's Fervor` on other room allies, never self).
  5. **Extra Loadout Charges (`assets/monsters/loadouts.py`):** Any species listed in `LOADOUTS` automatically casts those extra spells via `Monster.try_cast_loadout` (with line-of-sight gating), alongside `element_wards`, barrier, and stoneskin state (`apply_barrier`).
  6. **Obstacle-Aware Walking (`Monster.steer`, `core/steering.py`):** Every walking step in `update_ai` (including subclasses with custom movement) **must** call `self.steer(world, nx, nz, dt)` — never bare `world.resolve_collisions[_3d]`. Engaged walkers pass `detour=True` and `face_detour(self)`, probing `55°/90°/125°` lateral feelers after `0.45s` of `< 30%` progress and scaling `self.speed_ratio` by `nav_of(self).pace` so blocked legs never march in place; unengaged strollers pass `detour=False` and call `self.reroute_wander(world)` when `nav.stuck` triggers (zero RNG draws in `steer_step`).

---

### 2.5 Hireable Mercenaries (`assets/monsters/mercenary.py`, `ui/mercenary_ui.py`)

`Mercenary(Humanoid, ABC)` is the permanent hired-companion base: it owns a personal `Inventory` (equipment drives `damage`, `defense`, `max_hp` via `sync_gear_stats()`), `temperament="passive"` until combat, `maybe_speak()` situational dialogue (distinct orange in chat, zone/biome/tomb pools via `merc_dialogue_key_for_*`), and `to_save_dict()` / `from_save_dict()` persistence (`PlayerProfile.mercenary_data`). Roster is `MERCENARY_CATALOG`; each entry carries `cost_copper`, `class_label`, a `summary` and a tuple of `MercenaryCharacteristic(id, name, description, value)` from `MERCENARY_CHARACTERISTICS`. Only one is hired at a time (the hire option is hidden for the current hire).

| Mercenary | `species_id` | Cost | Innate Capabilities |
| :--- | :--- | :--- | :--- |
| **Torvald the Barbarian** | `merc_barbarian` | 2,500 cp | `whirlwind_cleave` (`try_whirlwind()`: periodic 360° axe spin hitting all nearby foes), `northern_brawn` (28 base HP, 2H mastery) and the **Scrounge** passive (`roll_scrounge_trigger()`: after combat ends 5% to rummage a fallen foe, 10% to find loot/potion; driven by `CombatController._update_torvald_scrounge`). Dual-wields Twin Daggers or 2H Gothic Axe with dynamic 3D gear. |
| **Vex the Shadow-Rogue** | `merc_rogue` | 2,500 cp | `shadow_phase` (25% of incoming hits phased through while in shadow-stealth), `lockpicking` (75% to open locked chests out of combat — failure springs the trap) and town "lay-low" stealth (`trigger_town_phase`, `tick_stealth`). |
| **Fennick the Prodigy** | `merc_hedge_mage` | 3,000 cp | `self_taught_grimoire` (knows every Apprentice/Adept spell, never Archmage- or Wizard-rank, Bardic Songs, `player_only` support spells or the light spells (the orb only follows the player), each with its own slowly refilling charge pool; offense is the focus and wards are sporadic: only ~12% of support rolls consider a ward, with a 35–60 s ward cooldown, so buffs/bolts dominate), `streak_of_brilliance` (every 4th cast or when the party is in trouble lands a clean Adept spell), `scatterbrained` (~31% of casts miscast: fizzle, forgotten incantation, wrong-rank spell or extra charge burn — planned as an `ArcaneCastPlan` via `hedge_mage_spell_kind()`; the miscast/brilliance log lines and speech bubbles are occasional flavor only — throttled by `take_log_flavor()` (~30–55 s) and a ~45–80 s speech gap, plus a 25 s / 60% remark cooldown in `main.py`; the spell mechanics are unchanged), and Adept's Fiddle chest-opening (55%). |
| **Lirael the Bard** | `merc_bard` | 2,750 cp | `bardic_repertoire` (the only class with `inventory.can_equip_instruments = True`; equips Bard-only Musical Instrument trinkets in his Charm slot to perform one persistent party-wide `SongSpell` aura across the player and all friendly companions via `sync_party_song()` while alive and present) and `crossbow_skirmisher` (starts with `crossbow`, `50` `bolts`, and a rolled `travelers_lyre`). 3D rig `BardMercenaryVisual` blends Forestman green tunic & feathered cap with Quill Marrowmere's crimson/gold flair, slung back-lyre, and occasional fluttering musical notes (face boxes audited for coplanar Z-fighting; no sideburns). While a Song plays, every living ally also flutters the same notes (`CombatVisualManager._sync_song_notes`) and gains the Song's damage/stat benefits (`Monster.song_damage_for()`). |

- **Lirael's rig (`BardMercenaryVisual`, `assets/monsters/visuals/mercenaries.py`):** the torso spans y 0.61-1.23, so the hose mesh reaches up to 0.62 under the belt and `head_pivot` sits at y 1.26 (no floating head/legs; foot overlays and `_apply_merc_ko(hip_h=0.52)` still assume the 0.52 leg pivot). The face is built from flat cubes on distinct z-planes to avoid Z-fighting (eye white .188 < iris .200 < pupil .206 < highlight .2105): large eyes with pupils/highlights, level brows, a shaded nose, ears, sideburns, blush cheeks and a closed smile. Head armor goes through `build_head_armor_overlays(overlay, eq_head, self.head_pivot, "bard")`, sized by `HEAD_RIG_SPECS["bard"]` in `visuals/equipment.py`; a new rig with its own head size needs its own entry (PR #486).
- **Ranged Standoff & Weapon Swapping:** ranged-weapon / charged-staff mercenaries hold `ranged_standoff_range()`; out of ammo or charges they `swap_to_melee_weapon()` and later `try_resume_ranged_weapon()` (logic in `CombatController._update_player_ally`).
- **Shield blocking:** `has_shield_equipped()` / `block_dexterity()` feed `core/blocking.py`; mercenaries raise shields like shield-bearing enemies.
- **Faction rules:** `is_player_ally = True` excludes mercenaries from player damage, room-clear counts and XP (their `MONSTER_LEVEL_XP` entries grant 0).
- **Leveling & stat points:** each mercenary owns a `progress` (`core.leveling.CharacterProgression`) mirroring `PlayerProfile` (same XP curve, 1 point/level) but spends its own points automatically via `auto_spend()` on `MERC_STAT_FOCUS` (Torvald STR/VIT, Vex DEX/VIT, Fennick MAG/VIT, Lirael DEX/MAG; least-allocated first). Hires and pre-leveling saves start at `MERC_START_LEVEL = 5`. `compute_character_stats(inventory, None, allocated_stats=...)` feeds HP/damage/speed exactly like the player. Use `merc.char_level` (`Monster.level` remains the XP difficulty tier), `award_xp()` (called from `main._award_mercenary_kill_xp` on every kill) and `set_char_level()`. `to_save_dict()` adds `level`/`xp`/`unspent_stat_points`/`allocated_stats`; a missing `level` key loads as level 5. The `[O]` window shows `HP · Lv · STR DEX MAG VIT` (no Atk/Def); the hire card shows level and focus stats.
- **UI:** `[O]` opens ONLY the merc inventory (`MercenaryInventoryUI`, left); `[I]` independently opens the player's full inventory (right, tab strip intact) before or after. Three tab buttons under the merc panel (Inventory, Equipment, Character - same order and icons as the player's) swap between an `EquipmentPage` (paper-doll of the merc's equipped gear; double-click unequips), a `StatsPage` identical to the player's Character tab (Level/XP bar, attributes, Combat incl. the merc's real Max HP, and Active Effects fed by `core.monster_effects.MonsterEffectsView`, which maps the merc's buff/debuff timers to icons). HP/level/attributes appear only there; no "Traits" text appears anywhere (hire cards included). Items can be dragged from the pack onto the window; the HP bar is draggable and orange. Hire cards render one per catalog entry (four now), and Captain Vane's context menu reads **Hire** instead of **Trade**.
- **Quest errand (turn-in service):** `core/merc_errand.py` + `main.py` (`_start_merc_errand`, `_update_merc_errand`). A button on the Quest Log page (`QuestLogPage.set_errand`, shown with >=1 ready quest, enabled only outdoors i.e. `current_zone == "overworld"` and out of combat, `merc_errand.in_combat`) charges `errand_fee` (25% of each reward, min 20c/quest), turns in all ready quests for the player (XP included) and sends the merc away: `MercErrand` states `leaving` (1.4s stealth-style ghost-out to full invisibility, Vex-like shimmer via `Monster.errand_fade` + `_apply_errand_fade` in `assets/combat/visuals.py`) -> `away` (60s + 30s per extra quest, cap 300s) -> `waiting` (timer done while the player is indoors/in a tomb; holds until they exit) -> `returning` (fade in 1.4s next to the player). While away `Game.active_mercenary` is None, the model is detached from all monster lists, `[O]` does nothing and hiring is refused; `MercenaryHealthBarUI.update_errand` swaps the orange bar for a blue one with a pixel hourglass and countdown. Persisted as `PlayerProfile.merc_errand` (timer/state) alongside `mercenary_data` (the merc itself); fades save as `away`/`waiting`. Tests: `tests/test_merc_errand.py`, `tests/test_merc_errand_smoke.py`.
- **Rent errand:** the same `MercErrand` with `kind="rent"` pays every due inn plot season, garden and fish pond (ch. 04 §2.3.1–2.3.2). A second Quest Log button (`QuestLogPage.set_rent_errand`) uses the same outdoors and combat rules, charges the rents plus `errand_fee` on them, and lasts as long as a one-quest trip. `kind` is persisted in `merc_errand`.
- **Weekly wages (`core/merc_wages.py`, PR #446, #447):** the hire fee covers `WAGE_PERIOD_DAYS = 7` in-game days; after that `weekly_wage` = 10% of `cost_copper` (`WAGE_HIRE_FRACTION`), +5% of that per level above `MERC_START_LEVEL` (`WAGE_LEVEL_STEP`). `Game._update_merc_wages` settles only while outdoors with the merc present (not on an errand), with no back pay. If the purse cannot cover it the merc speaks its `DEPARTURE_LINES` entry and `MercErrand.depart(merc)` fades it out one way (`departing=True`, never saved as an errand): level, gear and bag stay in `merc_roster` and re-hiring from Captain Vane costs the normal fee. The hire card shows the wage above the Hire button. `PlayerProfile.merc_wage_hours_left` holds the in-game hours left on the week: hiring sets it to `WAGE_PERIOD_HOURS` (168), the world clock in `Game.update` runs it down via `merc_wages.tick`, and it survives save/reload (the calendar itself restarts at day 0, so no calendar date is stored). A save without it gets a free week. Tests: `tests/test_merc_wages.py`, `tests/test_merc_errand_smoke.py`.
- **Persistent Merc Roster & Revive (`core/merc_roster.py`, PR #407):** `PlayerProfile.merc_roster` (`species_id -> save dict + fallen`) preserves every mercenary's level, gear, and bag across dismissal, re-hire, and death (nothing drops on death). `hire_mercenary(..., roster=)` stores the previous hire and restores a known merc at full HP (hire fee applies, except via Revive which rejoins free); a fallen merc cannot be hired. `Game._on_merc_fallen` marks death, and Brother Aldric's **Revive** submenu (`ClericDialogUI.open_revive`, `Game._open_revive_menu`/`_revive_merc`) charges `revive_cost(level)` (`150 * L * (1 + ln L)^2`) and crowns the revived mercenary with the player's 3 s respawn halo (`CombatVisualManager.show_revive_halo`; a rig overrides `REVIVE_HALO_Y` to clear tall headgear). Tests: `tests/test_merc_roster.py`.
- **KO collapse (`core/ko_pose.py`):** the player and all four mercenaries randomly play `"kneel"` (sink to knees, then face-plant) or `"fallback"` (backward fall) via `compute_ko_pose` / `apply_ko_pose`, dropping their held weapon alongside the body. Any rig using it needs `body_pivot`, `leg_*` and `arm_*` pivots. The respawn prompt waits for `CombatController.ko_ready` (collapse duration + `KO_RESPAWN_PAUSE`); fallen mercenaries linger `MERC_CORPSE_LINGER` seconds before `removed`; slain summons use `begin_summon_dissipate()` shrink instead.
- **Zone-entry remarks throttling:** mercenary arrival flavor (`enter_<zone>`, biome, tomb, fast-travel) goes through `main._schedule_zone_remark`, cutting trigger chance by `ZONE_REMARK_SCALE` (0.5) and delaying speech by 3–7 s (replaced if the player changes zones again). Other remarks still call `_maybe_mercenary_remark` directly.
- **Monster level taxonomy & anchor-relative scaling (`core/leveling.py`):** `MONSTER_TAXONOMY` maps each of the **110 species** to a `MonsterLevelSpec(base_level, level_range, role, rank)`. `LEVEL_TIERS` / `tier_for_level()` bucket species across L1–99 (plus ambient tier 0); `ROLE_MULTIPLIERS` and `RANK_MULTIPLIERS` (`minion`, `standard`, `elite`, `boss`) shape `monster_stat_budget()` and `monster_xp_for_level()`. `reference_hp(level) = 5.0 * 1.045**(level-1)` and `reference_damage(level) = 1.2 * 1.041**(level-1)` power `level_scale_factors(base_level, target_level)`, which returns exact `(1.0, 1.0)` when `base_level == target_level` so hand-tuned baselines never drift. `MONSTER_LEVEL_XP` is derived from `MONSTER_TAXONOMY`.
- **Stationary Totem Summons (`assets/monsters/flame_totem.py`, PR #574):** `FlameTotem` (`flame_totem`, `is_totem = True`, `is_stationary_summon = True`, `max_hp = 6`, `move_speed = 0`) is planted by *Archwizard's Totem: Flame* (`archmage_totem_flame`), ignores knockback, and lobs `AdeptFireball` on cooldown (`2.8s`) for its 5-minute duration with no charge cap.
- **Companions left behind (`CombatController._regroup_ally_if_left_behind`):** a companion more than `22u` from the player (`30u` while fighting) is put back in formation beside them, on the player's floor. Height never prevents it. Only a world's `is_isolated_location` may keep the two apart (tomb ledges, closed grates, Old Cinderstead's leap lofts). When an ally changes zone, `player_y` picks its floor.
- **Cosmetic familiars - followers that are deliberately NOT monsters (`core/pets.py`, `assets/pets/visuals.py`, `assets/items/pet_catalog.py`; PR #444, #448):** a click-to-summon pet charm (`PetCharmItem`, `category="trinket"`, `subtype="pet"`, `equip_slot_key() -> None`) summons one purely cosmetic follower (one at a time). It is **never** in any monster list, so `core/threat.py`, `target_ally`/`_damage_party_ally`, AoE, afflictions, Bardic Song auras, ecology `sync_kills`, XP and `WorldData` saves cannot see it (it has no HP and no `take_damage`; `core/pets.py` imports nothing from `assets.monsters`, enforced by `tests/test_pets.py`). `PetSpec` (`PET_SPECS`: `pet_id`, `item_id`, `locomotion` `"ground"|"hover"`, `follow_dist`, `side_offset`, `walk_speed`, `hover_base`, `hover_amp`, RGBs, `visual_shape`) carries both item and movement data. `CosmeticPet.update` is the whole AI: chase an anchor behind/beside the player's smoothed travel direction (sprinting up to ~2.1x to catch up, easing in near it), sidestep when the player walks inside `PERSONAL_SPACE` (0.95 u), never enter water if on the ground, respect the player's `STEP_UP_LIMIT` (0.72 u), and `place_near`-snap beside the player beyond `SNAP_DISTANCE` (14 u) or on any zone change. Hover pets are clamped to `HOVER_MIN/MAX_ABOVE_GROUND` (0.55 / 1.25 u, about shoulder height); ground pets sit exactly on `sample_ground`. Roster: **Truffle Piglet** (ground; pink with black saddle, flank spot, ears, eye patch and hooves) and **Pocket Dragonling** (hover; red with cream belly, horns and flapping wings) and the drop-only **Azure Whelp** (hover; blue with silver trim, sharing the dragon rig through `DRAGON_PALETTES` plus `_add_silver_trim`; sources in chapter 08), plus three rare vendor familiars (PR #450): **Snowbell Chick** (ground; penguin chick that waddles, flaps when hurrying and flops on its belly when sitting), **Inkfeather Owlet** (hover; slow wingbeat and head tilts) and **Comet Wyrdling** (hover; one-eyed shard with three orbiting rocks). `PetSpec.nickname` is the creature name shown in the Catch Book and summon chat line. `main._maybe_drop_familiar` rolls on each kill's XP award and puts the charm in the pack, or on the ground if the pack is full. `PetRig` (`assets/pets/visuals.py`, +Z forward, lit cubes) merges its static cubes per pivot with `batch_rig_static_bones` (22 -> 10 and 24 -> 8 drawables; no-op headless) while legs/wings/tail/head/ears stay animated pivots; `PetVisual` adds the ground shadow and drives it from the `CosmeticPet`. Persistence: only `PlayerProfile.active_pet` and `pets_discovered` (sanitised against `PET_SPEC_BY_ID` on load). To add a pet: add a `PetSpec`, a rig branch in `PetRig`, and an inventory icon `trinket_<visual_shape>` in `ui/inventory_ui.py` (only common vendor pets in `PET_CATALOG` enter `ITEM_CATALOG`; drop-only and rare-vendor pets are lazy and excluded from `ITEM_CATALOG`).
- **Locked & trapped chests:** `LootChest(is_locked=True)` cannot be broken; it carries a `ChestTrap` (default `chrono_nova_trap`: `archmage_stop` then `archmage_nova` after `0.65s`). Vex (75%) and Fennick (55%) pick locks automatically out of combat; the player uses `Adept's Fiddle` / `Wizard's Disengage` (see chapter 03).

---

### 2.6 Cover, Line of Sight & Obstacle Detours (`core/steering.py`)
Scene colliders (walls, rocks, trees, furniture) block blows as well as walking, and monsters work round them:
- A monster inside its reach without line of sight keeps approaching (`Monster._has_sight`), using `self.steer(world, nx, nz, dt)` to detour around props rather than walking on the spot.
- An engaged fighter whose view stays blocked while its own AI stands still (e.g. a planted sniper) is nudged toward sight via `CombatController._seek_sight` (`steer_step` + `face_detour` at `RETREAT_SPEED`); catching-up companions and fighting allies in `_update_player_ally` use `steer_step` the same way.
- Summons that would land beyond a wall appear at the summoner.

A species with custom movement or ranged attacks must route walking through `self.steer` and test `has_line_of_sight` (`assets/combat/controller.py`); `tools/qa/audit_walls.py` and `audit_behaviour.py` sweep every species.

## 3. How 3D Monster Visuals Work (`assets/monsters/visuals/<family>.py`)

Every species in `MONSTER_TYPES` maps to a visual class in `MONSTER_VISUAL_BUILDERS` (`assets/monsters/visuals/__init__.py`). Rigs live in per-family modules: `undead.py`, `beasts.py`, `humanoids.py`, `fiends.py`, `oozes.py`, `aquatic.py`, `critters.py`, `mercenaries.py`, `dragons.py`, `savannah.py`, and `tomb_bosses.py`, plus shared `_common.py`, `equipment.py`, and `props.py`.

- **Hands / feet equipment overlays:** `build_hand_foot_overlays(overlay, eq_hands, eq_feet, arm_pivots, leg_pivots, rig)` in `assets/monsters/visuals/equipment.py` parents mitten/boot cubes to the arm and leg pivots of the four mercenary rigs (barbarian/rogue/mage/bard, with Lirael reusing the `"rogue"` sizes) and the player's explorer rig (`core/player.py` `set_equipped_armor(..., hands_item, feet_item)`, fed by `main._sync_equipped_gear`). `HAND_FOOT_BOXES` holds per-rig sizes, each >= 0.02 proud of the baked default hands/boots to stay clear of the 0.006 Z-fight audit. Style follows the armor class (robe = cuff band, plate = knuckle/toe plate, leather = strap/cuff; boots get an accent sole). `_merc_equip_snapshot` is a 7-tuple (adds hands, feet) so rigs rebuild when either changes; the player's sitting-pose boots are tracked in `_sit_boot_parts` and recolored.

### Required Visual Class Interface
```python
class MyMonsterVisual:
    def __init__(self, monster: Monster, world_root: Entity, ui_root: Entity) -> None: ...
    def update(self, time_s: float, px: float, pz: float, show_ui: bool) -> None: ...
    def destroy_all(self) -> None: ...
```

### Anatomy of a Blocky Articulated Rig
1. **Hierarchy:**
   - `self.root = Entity(parent=world_root, position=(monster.x, monster.y, monster.z))` — follows world position and `rotation_y = monster.facing_deg`.
   - `self.body_pivot = Entity(parent=self.root)` — used for walk bobbing (`y = abs(sin(walk_phase)) * 0.05 * speed_ratio`) and death toppling (`rotation_x = -86.0 * t`).
   - Limb pivots (`self.leg_l`, `self.leg_r`, `self.arm_l`, `self.arm_r`, `self.head_pivot`, `self.tail_pivot`) positioned at hip/shoulder/neck joints so setting `leg_l.rotation_x = stride` swings the whole limb naturally around the joint!
   - `self.shadow` — flat translucent unlit cube parented to `world_root` at `(m.x, m.y + 0.03, m.z)`.
   - `self.hp_bg`, `self.hp_fill`, `self.label_text` — overhead `camera.ui` elements parented to `ui_root` using `ui.theme.ui_layer(..., 6/7/8)`, **except** for tiny critters listed in `_TINY_CRITTERS` (`assets/combat/visuals.py`), where `show_ui` is suppressed automatically.
2. **Colors, Per-Bone Batching & Model-Paint Swatches (`assets/colors.py`, `world/mesh_utils.py`):**
   - Pass RGB `0..255` tuples via `color.rgb32(r, g, b)`.
   - Track non-emissive body parts in `self._parts: list[tuple[Entity, tuple[int, int, int]]]` so hit-flashing can tint them red/white and restore their original RGB cleanly. At runtime in OpenGL mode, `CombatVisualManager` automatically runs `batch_rig_static_bones(rig)` on opaque non-mercenary monster rigs, replacing batched bone parts in `self._parts` with `_BoneBatchTintProxy` so hit-flash and enrage tinting work identically at a fraction of the draw calls.
   - When `wiki/export.py` runs (via `core/ursina_headless_shim.py`), `batch_rig_static_bones` no-ops so the exporter walks every individual child primitive and maps each RGB color through `nearest_paint(rgb)` (`PaintColor` in `assets/colors.py`) to build the miniature-paint swatch bar automatically!

---

## 4. Complete Recipe: Creating a New Monster Manually

> Code holding a `Monster` reads its attributes directly (`m.alive`, `m.is_player_ally`), so a test stand-in must be a real monster or define every field the path reads. Visual rigs that build boxes through `self._part` inherit `_PartBuilder` (`assets/monsters/visuals/_common.py`).

Let's walk through adding a brand-new Beast monster called **`SandWolf`** (`species_id = "sand_wolf"`) armed with a bite melee attack, roaming the **Red-Rock Mesa** (and optionally spawning inside a dungeon).

### Step 1 — Create `assets/monsters/sand_wolf.py`
Create a pure-Python file (no `ursina` imports!):

```python
"""Sand Wolf monster definition (outdoors Beast roaming Red-Rock Mesa)."""
from __future__ import annotations

from assets.monsters.base import Beast


class SandWolf(Beast):
    """Lean tawny desert wolf with amber eyes that stalks the outer sandstone washes of Red-Rock Mesa."""

    # Class-level traits (read by AI, tests, and wiki/export.py)
    native_biomes: tuple[str, ...] = ("mesa",)
    # Set indoor_allowed = True ONLY if you also plan to spawn this monster in a TombDungeon!
    indoor_allowed: bool = False

    @property
    def species_id(self) -> str:
        return "sand_wolf"

    @property
    def name(self) -> str:
        return "Sand Wolf"

    @property
    def max_hp(self) -> int:
        return 7

    @property
    def move_speed(self) -> float:
        base = 3.45 * self.enrage_factor
        return base * self.bless_speed_multiplier if self.is_blessed else base

    @property
    def wander_speed(self) -> float:
        return 1.40

    @property
    def sight_range(self) -> float:
        return 12.0

    @property
    def attack_range(self) -> float:
        return 1.80

    @property
    def attack_damage(self) -> int:
        return 2 + (self.bless_damage_bonus if self.is_blessed else 0)

    @property
    def attack_cooldown(self) -> float:
        return 1.15

    @property
    def collision_radius(self) -> float:
        return 0.46
```

> **Tip:** Notice the clean class docstring! `wiki/export.py` extracts `cls.__doc__` directly as the Explorer's Guide lore description—keep it immersive and free of code jargon (never write *"Subclasses `Beast`"* in the docstring).

### Step 2 — Register in `assets/monsters/__init__.py`
1. Import `SandWolf`:
   ```python
   from assets.monsters.sand_wolf import SandWolf
   ```
2. Add `"sand_wolf": SandWolf` to `MONSTER_TYPES` (`assets/monsters/__init__.py` L40–L69).
3. Add `"SandWolf"` to `__all__`.

### Step 3 — Build the 3D Rig in `assets/monsters/visuals/<family>.py` (e.g. `beasts.py`)
Add `SandWolfVisual` above `MONSTER_VISUAL_BUILDERS` and register `"sand_wolf": SandWolfVisual`:

```python
class SandWolfVisual:
    """Articulated blocky 4-legged Sand Wolf with snout, ears, bushy tail, and glowing amber eyes."""

    def __init__(self, monster: Monster, world_root: Entity, ui_root: Entity) -> None:
        self.monster = monster
        self.root = Entity(parent=world_root, position=(monster.x, monster.y, monster.z))
        self.body_pivot = Entity(parent=self.root)
        self._parts: list[tuple[Entity, tuple[int, int, int]]] = []

        coat = (196, 152, 98)       # Buckskin Tan
        coat_dark = (138, 96, 64)   # Timber Umber
        belly = (232, 212, 154)     # Sandstone Buff
        nose_dark = (30, 26, 26)
        eye_amber = (250, 206, 66)

        def part(pos, sc, rgb, par=None, emissive=False, rot=(0, 0, 0)) -> Entity:
            e = Entity(
                parent=par or self.body_pivot,
                model="cube",
                position=pos,
                scale=sc,
                rotation=rot,
                color=color.rgb32(*rgb),
                shader=unlit_shader if emissive else lit_with_shadows_shader,
                unlit=emissive,
            )
            if not emissive and rgb != nose_dark:
                self._parts.append((e, rgb))
            return e

        # Torso + lighter underbelly (+Z is forward!)
        part((0.0, 0.52, 0.0), (0.42, 0.34, 0.86), coat)
        part((0.0, 0.38, 0.02), (0.36, 0.10, 0.76), belly)
        part((0.0, 0.58, 0.24), (0.46, 0.38, 0.38), coat_dark)  # shoulder ruff

        # 4 articulated leg pivots
        self.leg_fl = Entity(parent=self.body_pivot, position=(-0.15, 0.38, 0.28))
        part((0.0, -0.19, 0.0), (0.12, 0.38, 0.12), coat, par=self.leg_fl)
        self.leg_fr = Entity(parent=self.body_pivot, position=(0.15, 0.38, 0.28))
        part((0.0, -0.19, 0.0), (0.12, 0.38, 0.12), coat, par=self.leg_fr)
        self.leg_bl = Entity(parent=self.body_pivot, position=(-0.15, 0.38, -0.28))
        part((0.0, -0.19, 0.0), (0.12, 0.38, 0.12), coat_dark, par=self.leg_bl)
        self.leg_br = Entity(parent=self.body_pivot, position=(0.15, 0.38, -0.28))
        part((0.0, -0.19, 0.0), (0.12, 0.38, 0.12), coat_dark, par=self.leg_br)

        # Head + snout + pointed ears + glowing eyes
        self.head_pivot = Entity(parent=self.body_pivot, position=(0.0, 0.68, 0.44))
        part((0.0, 0.06, 0.10), (0.34, 0.30, 0.32), coat, par=self.head_pivot)
        part((0.0, -0.02, 0.32), (0.20, 0.16, 0.24), belly, par=self.head_pivot)
        part((0.0, 0.03, 0.44), (0.08, 0.07, 0.06), nose_dark, par=self.head_pivot)
        part((-0.11, 0.26, 0.06), (0.09, 0.14, 0.08), coat_dark, par=self.head_pivot)
        part((0.11, 0.26, 0.06), (0.09, 0.14, 0.08), coat_dark, par=self.head_pivot)
        part((-0.10, 0.10, 0.265), (0.05, 0.05, 0.03), eye_amber, par=self.head_pivot, emissive=True)
        part((0.10, 0.10, 0.265), (0.05, 0.05, 0.03), eye_amber, par=self.head_pivot, emissive=True)

        # Bushy tail pivot
        self.tail_pivot = Entity(parent=self.body_pivot, position=(0.0, 0.56, -0.44))
        part((0.0, -0.06, -0.20), (0.14, 0.14, 0.42), coat_dark, par=self.tail_pivot, rot=(-25, 0, 0))

        self.shadow = Entity(
            parent=world_root,
            model="cube",
            scale=(0.68, 0.03, 0.92),
            color=color.rgba32(12, 14, 22, 105),
            shader=unlit_shader,
            unlit=True,
        )
        self.hp_bg = ui_layer(Entity(parent=ui_root, model="quad", scale=(0.14, 0.014), color=color.rgba32(14, 16, 24, 210), enabled=False), 6)
        self.hp_fill = ui_layer(Entity(parent=ui_root, model="quad", scale=(0.13, 0.009), color=color.rgb32(236, 78, 66), enabled=False), 7)
        self.label_text = ui_layer(Text(parent=ui_root, text="", origin=(0, 0), scale=0.58, color=color.rgb32(246, 238, 222), use_tags=False, enabled=False), 8)
        self._last_label: str = ""
        self._was_flashing: bool = False

    def destroy_all(self) -> None:
        destroy(self.root)
        destroy(self.shadow)
        destroy(self.hp_bg)
        destroy(self.hp_fill)
        destroy(self.label_text)

    def update(self, time_s: float, px: float, pz: float, show_ui: bool) -> None:
        m = self.monster
        if m.removed:
            for e in (self.root, self.shadow, self.hp_bg, self.hp_fill, self.label_text):
                e.enabled = False
            return

        dist2 = (m.x - px) ** 2 + (m.z - pz) ** 2
        in_view = dist2 <= (56.0 * 56.0)
        self.root.enabled = in_view
        self.shadow.enabled = in_view and m.alive
        if not in_view:
            for e in (self.hp_bg, self.hp_fill, self.label_text):
                e.enabled = False
            return

        self.root.position = (m.x, m.y, m.z)
        self.root.rotation_y = m.facing_deg
        self.shadow.position = (m.x, m.y + 0.03, m.z)

        if not m.alive:
            t = min(1.0, m.death_timer / 0.40)
            self.body_pivot.rotation_z = 88.0 * t
            self.body_pivot.y = -0.18 * t
            for e in (self.hp_bg, self.hp_fill, self.label_text):
                e.enabled = False
            return

        self.body_pivot.rotation_z = 0.0
        stride = math.sin(m.walk_phase) * 32.0 * m.speed_ratio
        self.leg_fl.rotation_x = stride
        self.leg_br.rotation_x = stride
        self.leg_fr.rotation_x = -stride
        self.leg_bl.rotation_x = -stride
        self.body_pivot.y = abs(math.sin(m.walk_phase)) * 0.05 * m.speed_ratio
        self.tail_pivot.rotation_y = math.sin(time_s * 4.2 + m.x) * 14.0
        self.head_pivot.rotation_x = -24.0 * math.sin((m.attack_swing_timer / 0.30) * math.pi) if m.attack_swing_timer > 0.0 else 0.0

        flashing = m.hit_flash_timer > 0.0
        if flashing != self._was_flashing:
            self._was_flashing = flashing
            for e, base_rgb in self._parts:
                e.color = color.rgb32(255, 118, 102) if flashing else color.rgb32(*base_rgb)

        ui_pos = _world_to_ui(Vec3(m.x, m.y + 1.35, m.z)) if show_ui else None
        if ui_pos is not None and dist2 <= (26.0 * 26.0):
            ux, uy = ui_pos
            ratio = max(0.0, min(1.0, m.hp / max(1, m.max_hp)))
            self.hp_bg.position = (ux, uy, 0.0)
            self.hp_fill.scale_x = 0.13 * ratio
            self.hp_fill.position = (ux - 0.065 * (1.0 - ratio), uy, 0.0)
            self.label_text.position = (ux, uy + 0.022, 0.0)
            lbl = f"{m.name} [{m.hp}/{m.max_hp}]"
            if self._last_label != lbl:
                self._last_label = lbl
                self.label_text.text = lbl
            for e in (self.hp_bg, self.hp_fill, self.label_text):
                e.enabled = True
        else:
            for e in (self.hp_bg, self.hp_fill, self.label_text):
                e.enabled = False
```

Then add `"sand_wolf": SandWolfVisual,` to `MONSTER_VISUAL_BUILDERS` (`assets/monsters/visuals/__init__.py`, import your class from its family module), and add its Bestiary Card entry (`_SPECIES_DATA` in `core/card_catalog.py`) plus `20×20` Style C2 woodblock sprite (`core/card_sprites/beasts_critters.py`).

### Step 4A — Spawn in the Overworld (`world/overworld_data.py`)
Open `world/overworld_data.py` (`overworld_monsters = [...]`) and append tuple entries `(species_id, monster_id, x, z, temperament, facing_deg, seed)`:
```python
("sand_wolf", "mesa_wolf_1", 22.0, -16.0, "aggressive", -45.0, 1401),
("sand_wolf", "mesa_wolf_2", -20.5, 18.5, "passive", 120.0, 1402),
```
*(Keep aggressive spawns away from `FAST_TRAVEL_SPOTS["mesa"]` at `(2.3, -1.2)` so fast-traveling players aren't ambushed on arrival!)*

### Step 4B — (Alternative) Spawn Inside a Roguelike Tomb (`world/tomb_dungeon.py`)
If your monster is for a dungeon (ensure `indoor_allowed = True` on the class!):
1. Open `world/tomb_dungeon.py` inside `TombDungeon.generate`, where `rm_monsters` is populated per `theme` (`"sun_tomb"`, `"echoing_caverns"`, `"smugglers_grotto"`, `"the_ossuary"`, `"forsaken_chapel"`, `"shattered_keep"`, `"desecrated_fane"`, `"astral_realm"`, `"crownwatch_catacombs"`).
2. Add your `species_id` to the theme's weighted species pool and call `spawn_monster(sp_choice, f"{theme}_r{rid:02d}_m{mi}", sx, sz, y=0.0, temperament=..., facing_deg=..., seed=...)`.

### Step 5 — If Creating a Tiny Critter
If subclassing `Critter` instead of `Beast`:
- Add its `species_id` to `_TINY_CRITTERS` in `assets/combat/visuals.py` if you never want an overhead HP bar or nameplate over it even when `[X]` is toggled on.
- Optionally add predator-flee or nocturnal speed rules in `EmergenceManager.tick_local_ecosystem` (`core/emergence.py`).

### Step 6 — Export Wiki, Run QA Audits & Unit Tests
```powershell
.venv\Scripts\python.exe -m wiki.export
.venv\Scripts\python.exe tools\qa\run_all.py
.venv\Scripts\python.exe -m unittest -q -b tests/test_monsters_companions.py tests/test_card_game.py
```

---

## 5. Checklist & Common Pitfalls

- [ ] **Matching `species_id`:** `cls().species_id`, `MONSTER_TYPES[key]`, and `MONSTER_VISUAL_BUILDERS[key]` **must** all use the exact same string. `tests/test_mesa.py` automatically iterates `MONSTER_TYPES` and will fail if a visual builder is missing!
- [ ] **Constructor defaults:** Never require extra positional arguments in `__init__` beyond `(monster_id, x, z, ...)`. `wiki/export.py` instantiates every monster with test coordinates to inspect its stats and 3D model.
- [ ] **Super `init` attributes:** Always call `super().__init__(...)` first—forgetting it leaves `self._wander_x`, `self._rng`, or `self.bless_timer` undefined and crashes on the first frame.
- [ ] **Screen-edge UI projection:** Always check `if ui_pos is not None:` on `_world_to_ui(...)` before setting `.position` on `hp_bg`/`label_text` (otherwise looking away from the monster behind the camera crashes with `TypeError: cannot unpack None`).
- [ ] **Wiki immersion:** Check `cls.__doc__`—avoid Python class names, backticks, or implementation notes in the monster's docstring.
