# 02 — Monsters, Critters & 3D Rig Builders

Everything hostile, neutral, or wildlife-related in `mesa-adventure`—from towering Badlands Ogres down to tiny blinking Fireflies and breakable Dungeon Loot Chests—subclasses `Monster`.

---

## 1. The Thin 1-Level Monster Taxonomy

Located in `assets/monsters/base.py` (L15–L428):

```mermaid
classDiagram
    class Monster {
        <<abstract>>
        +str family = "generic"
        +bool indoor_allowed = True
        +bool aquatic = False
        +bool can_cast_magic = False
        +bool never_engages = False
        +tuple native_biomes = ()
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

    Monster <|-- Undead : Skeleton, Zombie, Dweller, Rotten, Lich, Revenant, Embalmed, Gravestepper, Mummy, Ghost, Mage, UndeadCleric, Acolyte, Hierophant, CenserBearer, DreadSkull, CandelabraWraith, DrownedDeckhand
    Monster <|-- Beast : Badger, Hedgehog, Bear, BrownBear, Yeti, YetiPatriarch, SnowWolf, BrownHorse, Mushroom, RedSalamander, Goblin, KeepSapper, Orc, BannerShaman, GreenDragon
    Monster <|-- Humanoid : DwarvenMiner, ZombieDwarf, Ogre, OgreMage, OgreWarlord, Pirate, BarnacledHulk, SeaHag, PetrifiedGolem, ChapelGuardian, Forestman, CrownwatchGuard
    Monster <|-- Fiend : BrimstoneImp, SootImp, Seer, Overseer, Tesseract, ArchTesseract, EchoShade, SconceCrawler, MachineElf, CobaltDemon
    Monster <|-- Ooze : Ozone, InkBlot, Ectoplasm, Quicksilver, CosmicTear, Seaweed, Magma
    Monster <|-- Aquatic : (future water monsters)
    Humanoid <|-- Mercenary : Torvald (merc_barbarian), Vex (merc_rogue), Fennick (merc_hedge_mage), Lirael (merc_bard) — hireable player allies
    Monster <|-- Critter : Penguin, Butterfly, Squirrel, Stoat, Frog, LanternTurtle, Lizard, Crab, GlowMoth, Firefly, Snake, Sara, ChurchMouse, WyrdRat, ThreeEyedCrow
    Monster <|-- LootChest : Metal Loot Chest (drops 3D floor items & coins)
```

> **Design Note (101 Registered Species):** `MONSTER_TYPES` (`assets/monsters/__init__.py`) registers **101 species** (including the four hireable `merc_*` mercenaries, the five Crownwatch Catacombs end-game mobs, six Cinderstead comet-ruin species incl. `cultist`, five Far Shore Ember Savannah species, the `ogre_warlord` and `yeti_patriarch` world bosses, the eight tomb sanctum bosses, the Dwarven `runeforge_sentinel` construct, `machine_elf`, and `cobalt_demon`) across 8 families (`Undead`, `Beast`, `Humanoid`, `Fiend`, `Ooze`, `Aquatic`, `Critter`, `LootChest`). Notable recent AI & visual mechanics:
> - **Cultist (PR #516):** `assets/monsters/cultist.py` (Lv 18 caster `Humanoid`, `native_biomes = ("cinderstead",)`). Tall (~2.38u) beige/tan-robed Old Cinderstead zealot with a stark square hood, pale bone mask, upright iron crook-staff with caged demonic censer, and off-hand grimoire. Intermittently summons hostile `BrimstoneImp` or `CobaltDemon` minions via `ArchmageSummonFiend` (`try_cast_summon`, 13.5s cooldown, capped at 2 active demons per Cultist).
> - **Ember Savannah Wildlife (PR #509):** `ember_cobra`, `grass_python`, `ironhorn`, and `scavenger` (`visuals/savannah.py`) populate the Far Shore alongside the strengthened `green_dragon`.
> - **Tomb Sanctum Bosses (PR #504):** `assets/monsters/tomb_bosses.py` adds one boss per tomb (the Astral Realm keeps `ArchTesseract`). Each subclasses `_SanctumBoss` ahead of a resident species (`class SunPharaoh(_SanctumBoss, Mummy)`), so it borrows that species' AI but sets `TOMB_BOSS = True`, `monster_rank = "boss"`, never flees, and enrages once at `<= 50%` HP (`second_phase`: +30% speed, +25% damage). `TOMB_BOSS_BY_THEME` drives spawning, `TOMB_BOSS_SPECIES` drives loot and Chronicle hooks.
- **Green Dragon (PR #507):** `assets/monsters/green_dragon.py`, the Far Shore's routine enemy (level 63 elite `Beast`, `native_biomes = ("savannah",)`). It stops to breathe a sweeping spread of `dragon_fire` between `3.6u` and `13u`. Its rig (`visuals/dragons.py`) is drawn out to `100u`, much farther than other monsters.
>
>   | Theme | Boss (`species_id`) | Level / HP | Behaviour from |
>   | :--- | :--- | :--- | :--- |
>   | `sun_tomb` | Sun Pharaoh (`sun_pharaoh`) | 10 / 90 | `Mummy` |
>   | `echoing_caverns` | Anvil Warden (`anvil_warden`) | 18 / 56 | `RuneforgeSentinel` |
>   | `shattered_keep` | Shattered Sentinel (`shattered_sentinel`) | 27 / 62 | `Orc` |
>   | `forsaken_chapel` | Profaned Seraph (`profaned_seraph`) | 28 / 66 | `ChapelGuardian` |
>   | `smugglers_grotto` | Drowned Captain (`drowned_captain`) | 33 / 68 | `DrownedDeckhand` |
>   | `the_ossuary` | Petrified Titan (`petrified_titan`) | 38 / 88 | `PetrifiedGolem` |
>   | `desecrated_fane` | Drowned Abbot (`drowned_abbot`) | 54 / 360 | `Revenant` |
>   | `crownwatch_catacombs` | Last Dweller (`last_dweller`) | 98 / 900 | `Dweller` |
>
>   Their rigs (`visuals/tomb_bosses.py`) share nothing with the parent rigs: each `_SanctumRig` subclass models itself in `_build()`, moves in `_animate()`, and adds second-phase parts to a `_reveal()` group.
> - **Depleted-Magic Staff Melee Fallback**: Staff-wielding casters (`SeaHag`, `DreadSkull`, `CandelabraWraith`) automatically transition to melee combat via `is_magic_exhausted()` once all spell slots are spent rather than standing idle.
> - **Rattlesnake (PR #464)**: `Rattlesnake` (`Critter`, `assets/monsters/rattlesnake.py`, 2 HP, `move_speed` 1.9, native to `mesa`) is harmless ambient wildlife with six passive spawns. Its visual shakes the rattle when an explorer comes close; ecology counts it in the `predators` pool with seasonal spawn weights, and it can drop `rg_spider_venom` (0.18).
> - **Magma (PR #490)**: `Magma` (`Ooze`, `assets/monsters/magma.py`, 14 HP, always aggressive, native to `caldera`) lobs Adept's Fireball (5 casts) from beyond melee reach and bites up close. It resists fire and is weak to water and lightning, has three Obsidian Caldera spawns and sometimes joins Shattered Keep rooms. Ooze rigs have no shadow slab or square base pad; their bodies sit on the floor.
> - **Corner-Pin Flee Stutter Guard**: `Monster.step_flee_with_corner_guard(world, away_x, away_z, step)` detects when a fleeing/kiting enemy (`KeepSapper`, `DreadSkull`, `CandelabraWraith`, `Gravestepper`) is backed against a wall or corner and cleanly returns `(halt, rx, rz, ...)` — committing either to halting or to a lateral escape tangent instead of oscillating left/right (callers pass normalized `(away_x, away_z)` and assign `self.x, self.z = rx, rz` when not halted).
> - **Ranged Non-Spell Physical Attacks (`is_magical=False`)**: `try_ranged_attack()` supports physical thrown weapons (`KeepSapper` bombs, `Embalmed` acid vials, `Gravestepper` throwing stars) by tagging spawned `MagicProjectile(..., is_magical=False)` so magic-reflecting foes never spell-reflect physical projectiles.
> - **Hierophant Kneeling-for-Mercy**: `Hierophant` sets `kneels_for_mercy = True`; instead of running away when alone, it halts, faces the player, drops to both knees (`kneel_progress: 0 -> 1`) with outstretched trembling hands, and logs `"Hierophant kneels and begs for mercy."`.
> - **Candle-Themed Chapel Enemies**: `CandelabraWraith` hovers with 5 spectral tapers whose flames visibly snuff out one by one (`lit_candle_count: 5 -> 0`) as it casts `AdeptMagicBolt`; `SconceCrawler` sits flush on flagstones `disguised = True` as an ordinary 3-candle votive dish (hiding its HP bar/nameplate) until approached within `6.2u` or struck, then unfolds 6 blackened-iron spider legs (`unfold_progress: 0 -> 1`) and scuttles into melee.
> - **Incorporeal Phase Evasion**: `Ghost` and `EchoShade` (`70%` physical phase) evade physical strikes with spectral phase feedback while remaining vulnerable to magic.
> - **Dweller (end-game zombie variant)**: `Dweller` (`Undead`, `assets/monsters/dweller.py`) is a much stronger, meaner, sturdier and slower `Zombie` (260 HP, 48 damage, `move_speed` 1.05, 2.4s swing cooldown, always aggressive; `MONSTER_LEVEL_XP["dweller"] = (90, 400)`) meant to one-shot new explorers. `DwellerVisual` subclasses `ZombieVisual` and overrides its class-level hooks (`PALETTE` green/gray skin + black shirt, `BODY_SCALE` 1.32, `EYE_ANGRY`/`EYE_CALM` red, `_build_extras()` for the ripped-shirt tatters), so new Zombie-rig variants should reuse those hooks rather than copy the rig. Spawned only in the **Crownwatch Catacombs** (groups of 1-5). Planned, not yet implemented: other mobs enraging Dwellers (the `is_enraged` / `enrage_speed_multiplier` plumbing already scales its `move_speed`).
> - **Lich-kin and Rotten (PR #458, #459):** `Lich` (`Undead`, `assets/monsters/lich.py`, 60 HP, level 8, `monster_rank="boss"`, `floats`) holds the Sunken Sun Tomb sanctum in a pair. `Revenant(Lich)` (130 HP, level 48, `"standard"`) roams the Desecrated Fane. Both raise five minions at once through `try_cast_summon(dt, world, monsters)` (`SUMMON_SPELL_ID`, 5 charges, no recharge) and carry finite affliction slots from their `AFFLICTIONS` tuple; the Revenant also opens `adept_void` hazards (`try_cast_ground_hazard`). `Rotten` (85 HP, 10 damage, level 48) is the step between `Zombie` and `Dweller`. Basic undead HP rose: Skeleton 8, Mage 8, Ghost 16, Zombie 18.
> - **Hedgehog Pikeman (curls against melee, PR #462)**: `Hedgehog` (`Beast`, `assets/monsters/hedgehog.py`, 9 HP, level 6, 1-4 damage at 2.7 reach, native to `valley` and `prairie`). The first melee blow on an open hedgehog lands in full and curls it for `CURL_SECONDS` = 4.0: it neither moves nor attacks, further melee blows do 1 damage and knockback is scaled by `CURL_KNOCKBACK_MULT` = 0.35. Ranged and spell hits are unaffected. It cannot curl again for `CURL_COOLDOWN` = 4.5s. It uses the `Monster.soften_melee(amount) -> int` hook (default: unchanged), which melee callers apply before `take_damage`; override it for any melee-only defense. `HedgehogVisual` subclasses `BadgerVisual` and shares its `_build_overlays`.
> - **Embalmed (end-game mummy variant, acid-vial thrower)**: `Embalmed` (`Undead`, `assets/monsters/embalmed.py`) is the Dweller's ranged counterpart (230 HP, `move_speed` 1.35, claw 16 damage / 1.8s at 2.0 range, always aggressive; `MONSTER_LEVEL_XP["embalmed"] = (90, 380)`; fire-weak, nature-resistant in `core/elements.py`). Its real attack is `try_ranged_attack()` (same non-spell path as `KeepSapper`): between `VIAL_MIN_RANGE` 3.2 and `VIAL_MAX_RANGE` 11.5, with line of sight, it plants its feet (`move_speed` returns 0 while `_holding`) and lobs a ballistic `MagicProjectile` every `VIAL_COOLDOWN` = 3.0s (first throw staggered per instance). Vials are an infinite built-in weapon, **not** alchemy potions: nothing is consumed or dropped. Each vial is `damage_type="nature"` (acid/poison, `VIAL_DAMAGE` 52, `is_explosive` with a 2.1 splash that also hits the player), enough to one-shot a fresh explorer, and has a random liquid colour carried in `spell_id` = `embalmed_vial_<green|red|blue|yellow|violet|orange>` (`VIAL_COLORS`); `assets/combat/visuals.py` maps each id in `_SPELL_PROJECTILE_PALETTES` and draws a tumbling cork-stoppered glass vial with a fume trail. Closer than 3.2 it falls back to clawing. Like every hostile ranged/spell attacker it aims at whichever party member (player, merc, companion or summon) `CombatController.update` picked as `target_ally`, and the splash also hurts nearby allies. `EmbalmedVisual` subclasses `MummyVisual` via its class-level hooks (`PALETTE` grimy wraps + near-black sockets + dim ember `eye`, `BODY_SCALE` 1.18, `PLATE_Y`, `_build_extras()` for stains, ragged swaying strips, brow, belt of vials and the hand vial, `_animate_extras()` for strip sway and the overhead throw keyed on `throw_anim_timer`). Spawned in the **Crownwatch Catacombs** alongside Dwellers (each room is Dweller-only 40%, Embalmed-only 25% or mixed 35%, via a dedicated RNG in `tomb_dungeon.py`).
> - **Gravestepper (end-game undead ninja, poison-star sniper)**: `Gravestepper` (`Undead`, `assets/monsters/gravestepper.py`) is the third Crownwatch Catacombs end-game mob (215 HP, `move_speed` 2.3, knife-hand 14 damage / 1.5s at 1.6 range, always aggressive; `MONSTER_LEVEL_XP["gravestepper"] = (90, 370)`; fire-weak, nature-resistant in `core/elements.py`). It is a pure *kiter*: via `try_ranged_attack()` it flings a straight (no gravity), fast (`STAR_SPEED` 17) `MagicProjectile` with `spell_id="gravestepper_star"` every `STAR_COOLDOWN` = 2.0s (first throw staggered per instance) from `STAR_MIN_RANGE` 6.0 to `STAR_MAX_RANGE` 14.0 with line of sight; closer than 6.0 it cannot throw and `update_ai` **backs away** (`_back_away`, `RETREAT_SPEED` 2.7, via `step_flee_with_corner_guard`; `move_speed` is 0 while `_holding`, i.e. planted or backing off) and only claws if cornered. Stars are infinite and never dropped. There is **no poison status yet**: the star is plain `damage_type="nature"`, `STAR_DAMAGE` 44, no splash (future hook: apply a DoT there). Like all hostile ranged attackers it aims at the `target_ally` `CombatController.update` picked. `GravestepperVisual` subclasses `ZombieVisual` for the shared death/flash/name-plate code but builds its own slim hooded ninja rig (Vex-style silhouette, blue-green rotting skin, near-black wraps, plum sash, yellow eyes, star pouch) and re-poses it after `super().update()` (crouched stalk, arm draw/snap keyed on `throw_anim_timer`, star hidden between release and re-arm). `assets/combat/visuals.py` draws the projectile as a flat spinning steel/venom-green four-point star with a venom trail. Spawned in the Catacombs next to Dwellers and Embalmed (see ch. 05).
> - **Ectoplasm (end-game form-shifting Ooze)**: `Ectoplasm` (`Ooze`, `assets/monsters/ectoplasm.py`) is the fourth Crownwatch Catacombs end-game mob (260 HP, `MONSTER_LEVEL_XP["ectoplasm"] = (90, 390)`, always aggressive; holy-weak, shadow/nature-resistant in `core/elements.py`). Its `form` toggles between `"mist"` and `"core"` via `shift_form()`, never faster than `FORM_COOLDOWN` = 3.0s (`form_timer`/`can_shift_form()`); after the cooldown `update_ai` rolls `SHIFT_CHANCE_PER_SEC` 0.30/s (doubled to prefer Core when the player is within 4.0 and Mist beyond 7.0). `form_blend` (0 mist, 1 core) eases at `BLEND_RATE` 4/s for the visual. **Mist** (`move_speed` 2.0, 24 damage, radius 0.7): `physical_phase_chance` 0.80, which the controller's melee and arrow paths already honour (the Echo Shade hook), and magic lands in full. **Core** (`move_speed` 1.25, 52 damage / 1.7s, radius 0.55): phase chance 0; every magic hit is routed through the optional monster hook `magic_hit_response(damage, damage_type) -> (damage, note)` that `core.elements.apply_elemental_hit` now calls (all player/ally spell paths, bolts, hazards and sword elemental edges go through it), which returns 1 chip damage and either bounces the hit or absorbs it and heals `CORE_HEAL_FRACTION` (3% max HP, min 3); `take_damage` with knockback >= `STAGGER_KNOCKBACK` 4.0 staggers it (`slow_timer` 0.9s at x0.25) and shoves it 1.35x farther, so heavy melee is the answer. `EctoplasmVisual` (`assets/monsters/visuals/oozes.py`) is *not* derived from any slime rig: 20 translucent unlit cubes (`_ECTO_BLOCKS`, a lumpy Swamp-Thing-like humanoid with no legs, heavy fists, moss tufts and dangling vines) plus an inner nucleus and two eyes. Every block carries the Mushroom Hollow Astral-portal swirl texture (`world/fog_gate.py` `get_swirling_fog_texture` + `swirling_fog_uv_offset`, counter-scrolling per block); Mist scatters/drifts/pulses them pale and see-through, Core pulls them into the dense saturated silhouette with flaring eyes and slamming fists. The texture import is guarded so the headless wiki export (which shims panda3d) still gets a model tree. Each shift queues "Ectoplasm morphs!" via `pop_notice()`, which `CombatController.update` emits as a `debuff` event (Combat log, no toast). Tests: `test_ectoplasm_shifts_between_mist_and_core_with_a_three_second_cooldown`.
> - **Crimson Congregation (stationary end-game buffer)**: `Congregation` (`Humanoid`, `assets/monsters/congregation.py`) is the fifth Crownwatch Catacombs end-game mob: five tiny acolytes whose hoods fully shroud their faces (crimson/maroon, no facial features), modelled on the Hierophant's kneeling mercy plea (`kneel_progress` fixed at 1.0, `MONSTER_LEVEL_XP["congregation"] = (90, 420)`, 260 HP, holy-resistant / shadow-weak). It never moves (`move_speed` 0, only turns to face the player) and has no attack (`attack_damage` 0). `try_cast_archmage_war_chant` delegates to the shared `Monster._cast_allied_war_chant(...)` helper (`assets/monsters/base.py`, shared with `BannerShaman`) to alternate `ArchmageEnrage` / `ArchmageHaste` slots (`max_uses=10**6`, so infinite supply) over every living, spell-targetable, non-critter ally within `CHANT_RANGE` 16, never itself, once an ally is engaged or the player is within sight, gated by `CHANT_RECHARGE_SECONDS = 14.0` (`chant_recharge_timer`, PR #416) so it cannot double-stack Enrage and Haste on consecutive frames and leaves a brief counterplay window between 12s hymns; both spells list it in `casters`. Spawning: `world/tomb_dungeon.py` rolls it on a dedicated RNG, at most one per room (20%, 50% in the sun sanctum, never room 0) and trims the room's Dwellers to 4 so a room never exceeds 5 monsters. `CongregationVisual` (`assets/monsters/visuals/humanoids.py`) scales five sub-rigs by 0.88 (all parts keep >= 0.02 local face gaps so the world Z-fight audit passes); each runs the plea (tremble, arm wave, head sway) constantly and lifts its arms/hood while `buff_cast_anim_timer` runs. Tests: `test_congregation_is_a_stationary_buffer_with_one_per_catacombs_room`.
> - **Runeforge Sentinel (Dwarven Runeforge Hold elite construct, PR #417)**: `RuneforgeSentinel` (`Humanoid`, `assets/monsters/runeforge_sentinel.py`, `MONSTER_TAXONOMY["runeforge_sentinel"]` = level 14, range 12–16, `role="brute"`, `rank="elite"`) is an ancient hammered-bronze and mithril-etched foundry automaton guarding the deep halls and sanctum of *The Sunken Runeforge Hold of Ironpeak* (`echoing_caverns`). Resists Fire and Lightning (`0.5×`) and is weak to Water and Time (`1.5×`, `SPECIES_AFFINITY` in `core/elements.py`), listed in `CombatController` `elite_ids`. At `<= 50%` HP (`furnace_overdrive` / `_triggered_overdrive`), its internal mithril furnace flares into **Runic Furnace Overdrive**, triggering a self-enrage (`+2` melee damage and `1.32×` move speed for `12s`). `RuneforgeSentinelVisual` (`assets/monsters/visuals/humanoids.py`) builds an articulated bronze-and-darksteel construct with a glowing cyan runic furnace core and heavy twin-face foundry maul (0 coplanar Z-fighting faces).
> - **Cobalt Demon (magic reflection)**: `CobaltDemon` (`Fiend`, Desecrated Fane; also the `Summon Fiend` summon) sets `reflects_magic = True`. `CombatController._try_reflect_magic()` bounces magical damage (spell bolts, novas, hazards, mace spells) back onto its caster while checking `CombatController._is_physical_projectile(bolt)` (`not bolt.is_magical`) so physical arrows/bolts and thrown monster weapons (`Embalmed`, `Gravestepper`, `KeepSapper`) are never spell-reflected; a caster who is gone/dead absorbs nothing. Hostile demons reflect onto the player/allies; player-allied demons reflect onto enemies. `MachineElf` carries the same flag (`False`) as an opt-in hook.
> - **Machine Elf**: diminutive spinning-polyhedra `Fiend` (`hollow`/`fen` biomes) that floats, hangs back from melee and casts `Archmage's Stop` up to 5 times.
> - **Scaled Ogres**: `Ogre` and `OgreMage` visuals are scaled to `0.55` (~`2.2u` tall) so they tower menacingly over the player without feeling giant-sized.
> - **Ogre Warlord (first World Boss, PR #408)**: `OgreWarlord` (`assets/monsters/ogre_warlord.py`, subclasses `Ogre`, `WORLD_BOSS = True`, `MONSTER_TAXONOMY["ogre_warlord"]` = level 37, range 36–40, `role="brute"`, `rank="boss"`) is the weekly Petrified Badlands world boss driven by `core/world_events.py` (see ch. 06 Recipe L). Stats: a party-scale `5200` HP (`WARLORD_MAX_HP`), `HugeClub` + 52 base damage (~57-61 per blow, `+18` `ENRAGED_DAMAGE_BONUS`), enrage below 35% HP, a flat `3` hide reduction on every hit, knockback x0.2, and out-of-combat regeneration (0.2%/s after 20s unhit); it tracks `player_damage` for event rewards, `move_speed` `2.6` (`x1.25` when enraged), `sight_range` `16.0`, `leash_range` `30.0`, `attack_range` `3.3`, `attack_cooldown` `1.9s` (`1.5s` enraged), `collision_radius` `0.86`. It is **never** placed in `WorldData` and has **no** `EcologySim` pool — `main._update_world_event` spawns and removes it strictly from `WorldEventSim.boss_alive`. `OgreWarlordVisual` (`assets/monsters/visuals/humanoids.py`) subclasses `OgreVisual` via class-level hooks (`BODY_SCALE = 0.72`, `PLATE_Y = 3.25`, `SHADOW_SCALE = 1.62`, `_RECOLOR` palette map from forged steel/crimson mohawk to blackened hide/ashen skin/bone-white mane) and adds bone necklace, trophy skull, spiked bone pauldrons, belt skulls, war paint, long tusks, curved horns, and a bone-studded club while reusing `OgreVisual`'s animation and enrage/hit-flash loop.
> - **Yeti Patriarch (second World Boss, PR #422)**: `YetiPatriarch` (`assets/monsters/yeti_patriarch.py`, subclasses `Yeti`, `WORLD_BOSS = True`, `MONSTER_TAXONOMY["yeti_patriarch"]` = level 38, range 37–41, `role="brute"`, `rank="boss"`) is the Alpine Snow Peaks world boss sharing the `core/world_events.py` rotation with Ogre Warlord. Stats: `5600` HP (`PATRIARCH_MAX_HP`), `Yeti` base + `56` + `0–6` roll (~61–67 per blow, `+18` `ENRAGED_DAMAGE_BONUS`), enrage below 35% HP, a flat `4` permafrost-hide reduction, knockback x0.15, and out-of-combat regeneration (0.2%/s after 20s unhit); tracks `player_damage`, `move_speed` `2.65` (`x1.25` enraged), `sight_range` `16.5`, `leash_range` `30.0`, `attack_range` `3.2`, `attack_cooldown` `1.85s` (`1.45s` enraged), `collision_radius` `0.88`. Never placed in `WorldData` and has no `EcologySim` pool. `YetiPatriarchVisual` (`assets/monsters/visuals/beasts.py`) subclasses `YetiVisual` via class-level hooks (`BODY_SCALE = 1.32`, `PLATE_Y = 3.35`, `SHADOW_SCALE = 1.82`, glacial sapphire/permafrost `_RECOLOR` map) and adds 34 zero-Z-fighting boss parts (60 total: curved ram horns, glowing shoulder/spine ice spires, frost-heart chest crest, frost-iron belt and forearm shackles, extra tusks).
> - **Cinderstead Mid-Game Roster (PR #427)**: Three aggressive mid-game monsters (`WyrdHound` Lv 14 `Beast`, `CinderFlagellant` Lv 16 `Humanoid`, and `PlagueScavenger` Lv 19 `Humanoid` using hit-and-run non-spell wyrd-flask throws via `try_ranged_attack()`) plus two passive critters (`WyrdRat`, `ThreeEyedCrow`) native to `"cinderstead"`, all dropping `rg_wyrd_dust` on combat kills and built with zero-Z-fighting 3D rigs (`WyrdHoundVisual`, `CinderFlagellantVisual`, `PlagueScavengerVisual`, `WyrdRatVisual`, `ThreeEyedCrowVisual`).
> - **3D Armor, Shared Item Builders & Multi-Floor Ally Collision (PR #426, #473)**: `assets/monsters/visuals/equipment.py`, `mercenaries.py`, `assets/npcs/mmo_visuals.py`, and `core/player.py` expand distinct 3D sword profiles and equipped humanoid armor visuals across players, mercenaries, and roaming explorers, while `assets/items/item_models_3d.py` supplies shared single-component, zero-coplanar 3D bows, daggers, staves/focuses, tools, trinkets, gems, and flattened Wiki familiars (`orientation="held"` vs `"wiki"`). On multi-level zones (`TavernWorldData`, `CastleWorldData`, `TombRoomWorldData`, etc.), `Monster.update_ai`, `sync_player_allies_to_zone`, and `CombatController` companion follow/combat nudges automatically use `resolve_collisions_3d` and `sample_ground_3d` with a `0.72u` vertical cliff step-up guard.

---

## 2. Atomic Parameters of `Monster`

### 2.1 Class-Level Trait Attributes (`assets/monsters/base.py` L18–L23)

| Attribute | Type | Base Default | What It Controls & What Reads It |
| :--- | :--- | :--- | :--- |
| `family` | `str` | `"generic"` | Taxonomic badge (`"undead"`, `"beast"`, `"humanoid"`, `"fiend"`, `"aquatic"`, `"critter"`, `"destructible"`). Read by `wiki/export.py` for Explorer's Guide family filters. |
| `indoor_allowed` | `bool` | `True` | `False` on `Beast`, `Aquatic`, `Critter`. Signals whether the creature may appear inside dungeons/tombs (enforced by unit tests & wiki traits). Override to `True` on dungeon-dwelling beasts. |
| `aquatic` | `bool` | `False` | Read by `Monster.update_ai` (L331): if `False`, water blocks movement; if `True`, **dry land** blocks movement so the monster stays in rivers/lakes! |
| `can_cast_magic` | `bool` | `False` | Set `True` on spellcasters (`Mage`, `OgreMage`, `Mushroom`, `UndeadCleric`, `Acolyte`, `Hierophant`, `BrimstoneImp`, `Seer`). Exported to wiki traits. |
| `never_engages` | `bool` | `False` | Set `True` on `Critter`. Forces `self.engaged = False` every frame even if struck, suppresses currency drops (`roll_monster_currency_drop`), and prevents `UndeadCleric`/`OgreMage` from buffing critters. |
| `native_biomes` | `tuple[str, ...]` | `()` | Biome IDs (e.g. `("valley",)` or `("dark_forest",)`). Read by `wiki/export.py` (`_extract_biomes`) to link monsters to biome pages even if dynamically spawned. |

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

### 2.3b Level, XP, Slow, Shield & Ally Hooks (added since the original handbook)

| Member | Where | What It Does |
| :--- | :--- | :--- |
| `level` / `xp_reward` *(properties)* | `base.py` → `core/leveling.monster_taxonomy_for()` | Looked up in the authoritative `MONSTER_LEVEL_XP` table (`species_id → (level, base_xp)`; e.g. Skeleton L2/10 XP, Ogre L10/20 XP). Unknown/custom species fall back to an HP/damage estimate; critters, loot chests and mercenaries grant **0 XP**. `CombatEvent.monster_xp_reward` carries it (forced to `0` for `is_player_ally`) and `main._award_monster_kill_xp()` applies `scaled_monster_xp()`. |
| `slow_timer`, `slow_speed_multiplier`, `is_slowed`, `slow_factor`, `apply_slow(duration=5.0, speed_multiplier=0.5)` | `base.py` | Timed **Adept's Slow**: halves ground speed for 5s, folded into the shared ground-speed factor (a stronger slow wins, duration refreshes — never stacks). Works from player staffs, allies and monster casters on anyone but the caster. |
| `shield_raise` (0..1), `guard_wants_up`, `tick_shield_guard()` | `base.py` + `core/blocking.py` | Shield-bearers (Forestman, Crownwatch Escort, mercenaries) raise their shield ~`75%` of the time, re-rolling every `1.5–3.0s`. A raised shield blocks frontal blows within `BLOCK_ARC_DEG = 75°` with `block_chance(dex) = 0.25 + 0.03 × (DEX − 10)` clamped to `0.10–0.85`. |
| `reflects_magic` | `base.py` / `cobalt_demon.py` | See Cobalt Demon above. |
| `is_player_ally`, `is_summoned`, `summoner_id`, `summon_lifetime`, `summon_materialize_timer`, `summon_dissipate_timer` | `base.py` | Summon/mercenary faction state. Allies are excluded from player damage, tomb room-clear counts and XP; summons materialize (reverse-Tesseract `0.05 → 1.0` scale) and dissipate when `summon_lifetime` ages out. |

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

---

**Extra spell charges:** a species listed in `assets/monsters/loadouts.py` also casts those spells (`Monster.try_cast_loadout`), with no subclass changes. `Monster` also has `element_wards`, barrier and stoneskin state (`apply_barrier`).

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
- **KO collapse (`core/ko_pose.py`):** the player and all three mercenaries randomly play `"kneel"` (sink to knees, then face-plant) or `"fallback"` (backward fall) via `compute_ko_pose` / `apply_ko_pose`; knocked-out player and mercenaries **drop their held weapon to the ground** alongside the body (PR #343). Any rig using it needs `body_pivot`, `leg_*` and `arm_*` pivots. The respawn prompt waits for `CombatController.ko_ready` (collapse duration + `KO_RESPAWN_PAUSE`); fallen mercenaries linger `MERC_CORPSE_LINGER` seconds before `removed`; slain summons use the existing `begin_summon_dissipate()` shrink instead.
- **Zone-entry remarks throttling:** mercenary arrival flavor (`enter_<zone>`, biome, tomb, fast-travel) goes through `main._schedule_zone_remark`, cutting trigger chance by `ZONE_REMARK_SCALE` (0.5) and delaying speech by 3–7 s (replaced if the player changes zones again). Other remarks still call `_maybe_mercenary_remark` directly.
- **Monster level taxonomy & anchor-relative scaling (`core/leveling.py`):** `MONSTER_TAXONOMY` maps each of the **101 species** to a `MonsterLevelSpec(base_level, level_range, role, rank)`. `LEVEL_TIERS` / `tier_for_level()` bucket species across L1–99 (plus ambient tier 0); `ROLE_MULTIPLIERS` and `RANK_MULTIPLIERS` (`minion`, `standard`, `elite`, `boss`) shape `monster_stat_budget()` and `monster_xp_for_level()`. `reference_hp(level) = 5.0 * 1.045**(level-1)` and `reference_damage(level) = 1.2 * 1.041**(level-1)` power `level_scale_factors(base_level, target_level)`, which returns exact `(1.0, 1.0)` when `base_level == target_level` so hand-tuned baselines never drift. `MONSTER_LEVEL_XP` is derived from `MONSTER_TAXONOMY`.
- **Cosmetic familiars - followers that are deliberately NOT monsters (`core/pets.py`, `assets/pets/visuals.py`, `assets/items/pet_catalog.py`; PR #444, #448):** a click-to-summon pet charm (`PetCharmItem`, `category="trinket"`, `subtype="pet"`, `equip_slot_key() -> None`) summons one purely cosmetic follower (one at a time). It is **never** in any monster list, so `core/threat.py`, `target_ally`/`_damage_party_ally`, AoE, afflictions, Bardic Song auras, ecology `sync_kills`, XP and `WorldData` saves cannot see it (it has no HP and no `take_damage`; `core/pets.py` imports nothing from `assets.monsters`, enforced by `tests/test_pets.py`). `PetSpec` (`PET_SPECS`: `pet_id`, `item_id`, `locomotion` `"ground"|"hover"`, `follow_dist`, `side_offset`, `walk_speed`, `hover_base`, `hover_amp`, RGBs, `visual_shape`) carries both item and movement data. `CosmeticPet.update` is the whole AI: chase an anchor behind/beside the player's smoothed travel direction (sprinting up to ~2.1x to catch up, easing in near it), sidestep when the player walks inside `PERSONAL_SPACE` (0.95 u), never enter water if on the ground, respect the player's `STEP_UP_LIMIT` (0.72 u), and `place_near`-snap beside the player beyond `SNAP_DISTANCE` (14 u) or on any zone change. Hover pets are clamped to `HOVER_MIN/MAX_ABOVE_GROUND` (0.55 / 1.25 u, about shoulder height); ground pets sit exactly on `sample_ground`. Roster: **Truffle Piglet** (ground; pink with black saddle, flank spot, ears, eye patch and hooves) and **Pocket Dragonling** (hover; red with cream belly, horns and flapping wings) and the drop-only **Azure Whelp** (hover; blue with silver trim, sharing the dragon rig through `DRAGON_PALETTES` plus `_add_silver_trim`; sources in chapter 08), plus three rare vendor familiars (PR #450): **Snowbell Chick** (ground; penguin chick that waddles, flaps when hurrying and flops on its belly when sitting), **Inkfeather Owlet** (hover; slow wingbeat and head tilts) and **Comet Wyrdling** (hover; one-eyed shard with three orbiting rocks). `PetSpec.nickname` is the creature name shown in the Catch Book and summon chat line. `main._maybe_drop_familiar` rolls on each kill's XP award and puts the charm in the pack, or on the ground if the pack is full. `PetRig` (`assets/pets/visuals.py`, +Z forward, lit cubes) merges its static cubes per pivot with `batch_rig_static_bones` (22 -> 10 and 24 -> 8 drawables; no-op headless) while legs/wings/tail/head/ears stay animated pivots; `PetVisual` adds the ground shadow and drives it from the `CosmeticPet`. Persistence: only `PlayerProfile.active_pet` and `pets_discovered` (sanitised against `PET_SPEC_BY_ID` on load). To add a pet: add a `PetSpec`, a rig branch in `PetRig`, an inventory icon `trinket_<visual_shape>` in `ui/inventory_ui.py`, and bump the pinned item/trinket counts in `tests/test_items_economy.py`.
- **Locked & trapped chests:** `LootChest(is_locked=True)` cannot be broken; it carries a `ChestTrap` (default `chrono_nova_trap`: `archmage_stop` then `archmage_nova` after `0.65s`). Vex (75%) and Fennick (55%) pick locks automatically out of combat; the player uses `Adept's Fiddle` / `Wizard's Disengage` (see chapter 03).

---

### 2.6 Cover & Line of Sight (PR #500)
Scene colliders (walls, rocks, trees, furniture) block blows as well as walking, and monsters work round them:
- A monster inside its reach but without sight keeps approaching (`Monster._has_sight`).
- An engaged fighter whose view stays blocked is stepped toward its target, sliding round the obstacle (`CombatController._seek_sight`; planted snipers move at `RETREAT_SPEED`).
- Summons that would land beyond a wall appear at the summoner.

A species with its own movement or ranged attack should test `has_line_of_sight` (`assets/combat/controller.py`); `tools/qa/audit_walls.py` and `audit_behaviour.py` sweep every species.

## 3. How 3D Monster Visuals Work (`assets/monsters/visuals/<family>.py`)

Every species in `MONSTER_TYPES` maps to a visual class in `MONSTER_VISUAL_BUILDERS` in `assets/monsters/visuals/__init__.py` (`MONSTER_VISUAL_BUILDERS`). Rigs themselves live in per-family modules: `undead.py`, `beasts.py`, `humanoids.py`, `fiends.py`, `oozes.py`, `aquatic.py`, `critters.py`, `mercenaries.py`, plus shared `_common.py`, `equipment.py` and `props.py`.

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
        base = 3.45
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
                _set_enabled(e, False)
            return

        dist2 = (m.x - px) ** 2 + (m.z - pz) ** 2
        in_view = dist2 <= (56.0 * 56.0)
        _set_enabled(self.root, in_view)
        _set_enabled(self.shadow, in_view and m.alive)
        if not in_view:
            for e in (self.hp_bg, self.hp_fill, self.label_text):
                _set_enabled(e, False)
            return

        self.root.position = (m.x, m.y, m.z)
        self.root.rotation_y = m.facing_deg
        self.shadow.position = (m.x, m.y + 0.03, m.z)

        if not m.alive:
            t = min(1.0, m.death_timer / 0.40)
            self.body_pivot.rotation_z = 88.0 * t
            self.body_pivot.y = -0.18 * t
            for e in (self.hp_bg, self.hp_fill, self.label_text):
                _set_enabled(e, False)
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
                _set_enabled(e, True)
        else:
            for e in (self.hp_bg, self.hp_fill, self.label_text):
                _set_enabled(e, False)
```

Then add `"sand_wolf": SandWolfVisual,` to `MONSTER_VISUAL_BUILDERS` (`assets/monsters/visuals/__init__.py`, import your class from its family module).

### Step 4A — Spawn in the Overworld (`world/overworld_data.py`)
Open `world/overworld_data.py` around L952 (`overworld_monsters = [...]`) and append tuple entries `(species_id, monster_id, x, z, temperament, facing_deg, seed)`:
```python
("sand_wolf", "mesa_wolf_1", 22.0, -16.0, "aggressive", -45.0, 1401),
("sand_wolf", "mesa_wolf_2", -20.5, 18.5, "passive", 120.0, 1402),
```
*(Keep aggressive spawns away from `FAST_TRAVEL_SPOTS["mesa"]` at `(2.3, -1.2)` so fast-traveling players aren't ambushed on arrival!)*

### Step 4B — (Alternative) Spawn Inside a Roguelike Tomb (`world/tomb_dungeon.py`)
If your monster is for a dungeon (ensure `indoor_allowed = True` on the class!):
1. Open `world/tomb_dungeon.py` around L790–L890 inside `TombDungeon.generate`, where `rm_monsters` is populated per `theme` (`"sun_tomb"`, `"echoing_caverns"`, `"ancient_vault"`, `"shattered_keep"`, `"smugglers_grotto"`, `"sporecap_sanctum"`).
2. Add your `species_id` to the theme's weighted species pool and call `spawn_monster(sp_choice, f"{theme}_r{rid:02d}_m{mi}", sx, sz, y=0.0, temperament=..., facing_deg=..., seed=...)`.

### Step 5 — If Creating a Tiny Critter
If subclassing `Critter` instead of `Beast`:
- Add its `species_id` to `_TINY_CRITTERS` in `assets/combat/visuals.py` (L134) if you never want an overhead HP bar or nameplate over it even when `[X]` is toggled on.
- Optionally add predator-flee or nocturnal speed rules in `EmergenceManager.tick_local_ecosystem` (`core/emergence.py` L1000+).

### Step 6 — Export Wiki & Run Unit Tests
Also run `tools\qa\run_all.py` (chapter 07): it sweeps the new species for walls, sides, immunities, leashing, getting stuck and never being placed.

```powershell
python wiki/export.py --out wiki/data.json
python -m unittest tests/test_mesa.py
```

---

## 5. Checklist & Common Pitfalls

- [ ] **Matching `species_id`:** `cls().species_id`, `MONSTER_TYPES[key]`, and `MONSTER_VISUAL_BUILDERS[key]` **must** all use the exact same string. `tests/test_mesa.py` automatically iterates `MONSTER_TYPES` and will fail if a visual builder is missing!
- [ ] **Constructor defaults:** Never require extra positional arguments in `__init__` beyond `(monster_id, x, z, ...)`. `wiki/export.py` instantiates every monster with test coordinates to inspect its stats and 3D model.
- [ ] **Super `init` attributes:** Always call `super().__init__(...)` first—forgetting it leaves `self._wander_x`, `self._rng`, or `self.bless_timer` undefined and crashes on the first frame.
- [ ] **Screen-edge UI projection:** Always check `if ui_pos is not None:` on `_world_to_ui(...)` before setting `.position` on `hp_bg`/`label_text` (otherwise looking away from the monster behind the camera crashes with `TypeError: cannot unpack None`).
- [ ] **Wiki immersion:** Check `cls.__doc__`—avoid Python class names, backticks, or implementation notes in the monster's docstring.
