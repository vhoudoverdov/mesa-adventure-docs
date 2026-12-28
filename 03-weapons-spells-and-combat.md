# 03 — Weapons, Spells & Combat Pipeline

This chapter covers physical/ranged/arcane weapons (`assets/weapons/`), shields, ranked offensive and restorative spells (`assets/magic/`), active player buffs (`core/player_effects.py`), and how `CombatController` (`assets/combat/`) resolves hits, projectiles, and bouncing currency drops.

---

## 1. Weapons & Shields (`assets/weapons/base.py`)

### 1.1 Thin 1-Level Weapon Taxonomy

```mermaid
classDiagram
    class Weapon {
        <<abstract>>
        +str id*
        +str name*
        +int min_damage*
        +int max_damage*
        +str category = "melee"
        +str damage_type = "physical"
        +float reach = 2.6
        +float arc_half_deg = 75.0
        +float swing_duration = 0.26
        +float first_person_swing_scale = 1.5
        +float cooldown = 0.38
        +float knockback = 3.2
        +roll_damage(rng) int
        +can_hit(px, pz, facing_deg, tx, tz, target_radius) bool
    }
    class MeleeWeapon {
        +category = "melee"
        +damage_type = "physical"
    }
    class RangedWeapon {
        +category = "ranged"
        +damage_type = "physical"
        +reach = 12.0
        +projectile_speed = 14.0
    }
    class MagicWeapon {
        +category = "magic"
        +damage_type = "magic"
        +reach = 12.5
    }

    Weapon <|-- MeleeWeapon : ShortSword, Trident, Pickaxe, SmallClub, GreatSword, HugeClub, Cutlass
    Weapon <|-- RangedWeapon : (non-spell monster projectiles via try_ranged_attack, e.g. KeepSapper bombs)
    Weapon <|-- MagicWeapon : Magic Staves (Simple Wooden Staff, Cantor's Apprentice Stave, Magic/Renowned staves)
    MeleeWeapon <|-- InventoryMaceWeapon : 30 catalog maces (smite swing; beneficial + holy charged spells via Ctrl+LMB)
    MagicWeapon <|-- InventoryStaffWeapon : staves + 25 wands/distaves/divining rods/blasting rods (per-type melee fallback stats)
    RangedWeapon <|-- InventoryRangedWeapon : Crossbow + ammo (50-bolt bundles)
```

### 1.2 Weapon Parameters (`assets/weapons/base.py` L23–L104)

| Property | Type | Base Default | Meaning & What Reads It |
| :--- | :--- | :--- | :--- |
| `id` *(abstract)* | `str` | — | Unique key in `WEAPON_CATALOG` (e.g. `"short_sword"`, `"trident"`). |
| `name` *(abstract)* | `str` | — | Display name used in Combat Log messages and Explorer's Guide equipment cards. |
| `min_damage`, `max_damage` *(abstract)* | `int` | — | Inclusive integer damage range rolled uniformly via `rng.randint(min_damage, max_damage)`. |
| `category` | `str` | `"melee"` | `"melee"` \| `"ranged"` \| `"magic"`. |
| `damage_type` | `str` | `"physical"` | `"physical"` \| `"magic"`. Passed into `CombatEvent.damage_type` (tints floating damage numbers). |
| `reach` | `float` | `2.6` | Max center-to-edge strike distance (`dist <= self.reach + target_radius`). |
| `arc_half_deg` | `float` | `75.0` | Half-angle of the horizontal cleave cone (`±75°` = `150°` total front arc). Targets closer than `0.55u` always connect regardless of facing. |
| `swing_duration` | `float` | `0.26` | Duration (`s`) of the 3D third-person sword slash animation (`CombatController.swing_timer`; legacy first-person viewmodel scaffolding was removed from `assets/combat/visuals.py` in PR #390 since the camera is strictly isometric). |
| `cooldown` | `float` | `0.38` | Minimum seconds between player swings (`CombatController.cooldown_timer`). |
| `knockback` | `float` | `3.2` | Impulse velocity (`u/s`) applied to struck monsters away from the attacker. |

### 1.2b Maces, Wands, Finesse Daggers & Ranged Weapons (inventory-backed weapons)
- **Maces (`assets/items/mace_catalog.py`, `InventoryMaceWeapon`):** **32 maces** (17 historical forms + 2 Sacred endgame relics) across Common/Magic/Renowned/Sacred. They play a downward priest-**smite** strike with occasional horizontal bludgeon sweeps. A Magic+ mace that rolls spell charges can **only roll beneficial or holy spells** (Heal, Regen, Bless, Haste, Fervor, Elemental Wards, plus the mace-only **Holy Bolts** and **Smite** — see §2.2); with a charged mace equipped, **left-click is always melee** and **Ctrl+LMB** casts the spell at the clicked target, as with a staff. Right-click never casts from a weapon.
- **Wands / Distaves / Divining Rods / Blasting Rods (`magic_catalog.py`):** 25 focus items (18 Magic + 7 Renowned, alongside 13 full-length Magic/Renowned/Sacred staves = 38 total in `MAGIC_STAFF_CATALOG`) built through `_focus(base_weapon, ...)`; when charges run out the melee fallback uses per-type stats (`Wand 1-3`, `Divining Rod 3-6`, `Blasting Rod 4-8`, staff default `2-5` Bludgeoning). Tier 2 Adept direct projectiles (`adept_magic_bolt` `4–6`, `adept_bolt` `4–6`, `adept_holy_bolt` `5–7`, PR #416) carry boosted base dice so direct-bolt staves stay competitive with DoT/hazard staves.
- **Ranged weapons & ammo (`InventoryRangedWeapon`):** `ammo_type` links a weapon to a stackable ammo item (e.g. `CrossbowBoltsItem`, sold in 50-bolt Faire bundles); 1H crossbows (`crossbow`, `gilded_windlass_crossbow`, `catacomb_siege_arbalest`) consume 1 Bolt per shot. Mercenaries read ammo from their own inventory (`has_ammo_for_equipped_weapon()`).
- **Grips, 2H Cadence & Finesse DEX Scaling (PR #416):** `1H`/`2H` and dual-wield (`twin_daggers`, `whispersteel_twin_dirks`, `eclipse_fang_daggers`) are resolved when equipping; a shield forces a one-handed main hand, swapping a 2H weapon in unequips the shield. Heavy two-handed blades use `InventorySwordWeapon.TWO_HANDED_SWORD_COOLDOWN_MULT = 1.10` (`TWO_HANDED_SWORD_SWING_MULT = 1.25`), giving 2H greatswords an offensive DPS edge over 1H + shield to offset lost block/offhand affixes. Light/DEX-gated melee weapons (`weapon.is_finesse == True`: paired daggers, rapiers, estoc, seax, shamshir) add `CharacterStats.finesse_damage_bonus` (`max(melee_damage_bonus, ranged_damage_bonus)`) instead of STR-only `melee_damage_bonus`. `/bow` and sheathing hide the drawn weapon/shield and restore them afterwards.

> **Inventory shields vs. this dataclass:** inventory shields are `Item > Armor > Shield` (off-hand armor, not weapons). `ShieldItem.taxonomy_category` is `"armor"` (drives `taxonomy_path` and the Wiki `category` filter) while the runtime `category` stays `"shield"`, so inventory/equip/sheath logic is unchanged.

### 1.2c Catalog Swords & Elemental Edges
`assets/items/sword_catalog.py` adds 30 spec-driven swords. Un-rolled (Common) swords take their fixed damage from the catalog entry in `weapon_from_inventory_item`; rolled ones use `rolled_min/max_damage`. Swords whose `Style` is `Thrusting` (rapiers) lunge like the Estoc. A sword may carry `stats["<Element> Damage"]`; `InventorySwordWeapon.roll_elemental_edges()` rolls them and `CombatController` adds each (scaled by `apply_elemental_hit`) to the player's melee damage. Mercenary melee does not use edges.

### 1.3 `Shield` Dataclass (`assets/weapons/base.py` L402–L409)
- Frozen dataclass `(id="iron_rimmed_shield", name="Iron-Rimmed Shield", block_reduction=1)`.
- Used by `Badger.take_damage` (`assets/monsters/badger.py` L88–L95): if the attacker is within `±75°` of `self.facing_deg`, incoming damage is reduced by `block_reduction` (minimum `1` damage) and knockback is multiplied by `0.75`.

### 1.4 Active Shield Blocking (`core/blocking.py`, PR #239/#240)
Shields are **off-hand armor** (`Item > Armor > Shield`, **22 catalog shields** in `assets/items/shield_catalog.py` incl. 2 Sacred endgame shields + the signature Forestman's Shield; 5 are vendor-stocked by Toren). A shield mitigates damage **only while raised**:
- **Player:** hold **right mouse** with a shield equipped; the left arm blends to `SHIELD_RAISED_ARM_POSE` over `SHIELD_RAISE_TIME = 0.20s`.
- **Mercenaries & shield-bearing enemies** (Forestman, Crownwatch Escort): re-roll a raise decision every `SHIELD_DECISION_INTERVAL = (1.5, 3.0)s`, raising `SHIELD_RAISE_CHANCE = 75%` of the time.
- **Block roll:** a raised shield intercepts blows inside `BLOCK_ARC_DEG = 75°` of facing with `block_chance(dex) = 0.25 + 0.03·(DEX − 10)`, clamped `0.10–0.85`; a successful block applies the shield's block reduction. Dexterity therefore scales defense (see chapter 08).

---

## 2. Spells, Ranks & Charges (`assets/magic/spells.py`)

Spells are a first-class taxonomy alongside Monsters, Biomes, and Professions—complete with their own animated **Spells** tab in the Explorer's Guide.

### 2.1 `SpellRank` Hierarchy (`spells.py` L15–L41)

| Enum Member | `id` | `label` | `tier` | Wiki Projectile Visual Scaling (`wiki/export.py` L1238) |
| :--- | :--- | :--- | :--- | :--- |
| `SpellRank.APPRENTICE` | `"apprentice"` | `"Apprentice"` | `1` | Compact modest orb (`0.15 * caster_scale`) + 2 tiny trailing sparks |
| `SpellRank.ADEPT` | `"adept"` | `"Adept"` | `2` | Larger radiant plasma core (`0.28 * caster_scale`) + 4 orbiting shards + 3-spark comet tail |
| `SpellRank.ARCHMAGE` | `"archmage"` | `"Archmage"` | `3` | Scaled up further (`0.35 * caster_scale`) + orbiting shards + comet tail |
| `SpellRank.WIZARD` | `"wizard"` | `"Wizard"` | `4` | Largest apex bolt (`0.42 * caster_scale`) + orbiting shards + comet tail |

### 2.2 Spell Class Hierarchy & Catalogs

```mermaid
classDiagram
    class MagicAttack {
        <<abstract>>
        +SpellRank rank = APPRENTICE
        +str school = "projectile"
        +str effect_type = "damage"
        +str target_type = "enemy"
        +can_cast_on(caster_faction, target_faction, is_manual_player) bool
        +cast(owner_id, owner_name, origin, target, seq, rng) list~MagicProjectile~
    }
    class MagicBolt {
        +school = "projectile"
        +effect_type = "damage"
    }
    class RestorativeSpell {
        +school = "restorative"
        +target_type = "self_or_allies"
    }
    class WardSpell {
        +school = "buff"
        +target_type = "any"
        +aura_style = "rising_rings"
        +int aura_ring_count = 1..3
    }

    MagicAttack <|-- MagicBolt
    MagicBolt <|-- ApprenticeMagicBolt : Mage, BrimstoneImp (1 dmg)
    MagicBolt <|-- AdeptMagicBolt : OgreMage, Acolyte (2-3 dmg)
    MagicBolt <|-- SporeBolt : Mushroom (1-2 dmg, yellow)
    MagicAttack <|-- AdeptBolt : Seer (2-3 dmg, downward yellow sky-strike)
    MagicAttack <|-- AdeptEnrage : OgreMage -> Ogre (+3 dmg, 1.12x spd, 7s)
    MagicAttack <|-- AdeptFervor : Hierophant -> other monsters (60s courage, red overhead cross)
    MagicAttack <|-- RestorativeSpell
    RestorativeSpell <|-- ApprenticeHeal : UndeadCleric (3-5 HP instant)
    RestorativeSpell <|-- ApprenticeBless : UndeadCleric & Town Cleric (+1 dmg, 1.15x spd, 600s)
    RestorativeSpell <|-- ApprenticeRegen : UndeadCleric (1 HP / 4s for 120s)
    MagicAttack <|-- WardSpell
    WardSpell <|-- ApprenticeWardFire/Water/Shadow : 1 rising ring (25% resist)
    WardSpell <|-- AdeptWardFire/Water/Shadow : 2 darker rising rings (Acolyte casts Shadow)
    WardSpell <|-- ArchmageWardFire/Water/Shadow : 3 even darker rising rings
```

**Two Dictionaries in `assets/magic/spells.py`:**
- **`SPELL_CATALOG` (100 canonical spells; the elemental and support lines are §2.2e):** Ranked spells exported to the Explorer's Guide **Spells** tab across `Apprentice`, `Adept`, `Archmage` and `Wizard` tiers:
  - **Damage / Projectiles / Beams / Hazards**: `apprentice_magic_bolt`, `apprentice_tidal_bolt` (`Seaweed` / `SeaHag`), `adept_magic_bolt`, `adept_bolt` (`Seer` sky-strike), `adept_void` (`InkBlot` pulsing shadow ground hazard), `archmage_nova` (`ChapelGuardian` / `Tesseract` AoE ring), `archmage_chain_lightning` (`Overseer` channeled beam with LOS pillar break), and `archmage_entropic_decay` (`DreadSkull` slow 20s homing shadow orb dealing 50% of current HP on contact and dissipating on obstacle hit or expiry).
  - **Holy mace spells (mace-only)**: `apprentice_holy_bolt` (small, 1–2 dmg) and `adept_holy_bolt` (moderate, 3–5 dmg) fire a faster, perfectly straight, spear-like bolt (`HolyBolt`, `projectile_style = "spear"`, 16/19 u/s, no spin or arc) of `damage_type = "holy"` — holy damage scales against Undead/Fiend affinities and *Turns* weak Undead / *Banishes* Fiends (see §2.2c). `archmage_smite` (display name *Archwizard's Smite*, `ArchmageSmite`) has a 50% chance (`KO_CHANCE`) to instantly KO a single small undead (`SMITE_TARGET_SPECIES`: Skeleton, Zombie, Zombie Dwarf, Mummy, Drowned Deckhand, Skeleton Mage, Ghost; allies and big undead such as the Dread Skull are never valid). They are listed in `MACE_ONLY_SPELL_IDS` (`assets/items/rolls.py`) and are rolled only by Magic+ maces through `MACE_BENEFICIAL_CHARGE_SPELL_POOL`; wands, staves, armor, trinkets and Fennick's grimoire exclude them. A mace casts through `CombatController.try_cast_staff_spell` on the clicked target (an invalid one fizzles without spending a charge); Smite emits a `smite` event (and a `kill` event + loot/XP on a KO). Visuals: spear in `_MagicProjectileVisual`; Smite is `_SmiteVisual` (large white cross over the head, then white light enveloping the body). The Wiki showcases each on an undead target (Skeleton/Zombie/Mummy) with fx `holy_spear` + `holy_flash` or `smite_cross` + `smite_glow`.
  - **Buffs / Debuffs / Restoratives**: `apprentice_heal`, `apprentice_bless`, `apprentice_regen`, `apprentice_haste`, `adept_enrage`, `adept_fervor`, `adept_slow` (`Ozone`), `archmage_enrage` & `archmage_haste` (`BannerShaman` multi-target buffs).
  - **Time Magic**: `archmage_stop` (freezes a target for **5s**; the player sees *STOPPED* and cannot act — it is also half of the default locked-chest trap) and `wizard_unwind` (rewinds the party to the previous dungeon chamber and resets the unwound room; fast-travel unwinds likewise).
  - **Wizard's Portal (`WizardPortal`, `wizard_portal`, PR #443)**: Wizard-rank, `effect_type="portal"`, `target_type="self"`, `max_uses=2`, no recharge. An instant self-cast: `CombatController` consumes a charge and emits `CombatEvent(kind="portal")` (no projectile), `_PortalSwirlVisual` (`aura_style="portal_swirl"`, 3 interleaved blue coil strands, 1.6 s) plays and about 1.25 s later `main._teleport_party_to_temple()` lands the whole party mid-aisle in Crownwatch Temple (`TEMPLE_PORTAL_SPAWN`). It honors the fast-travel gates (fizzles in the Sunken Undercroft, Desecrated Fane and Crownwatch Catacombs) and cannot be cast inside the Temple. Rolls on staves/trinkets via `SpellPoolEntry("wizard_portal", 0.7, 155)`; `SPELL_ELEMENT` maps it to `arcane`; the Wiki exports a `portal_swirl` preview (`wiki/export.py` `_fx_portal_swirl`, animated by `wiki/app.js`).
  - **Summons (9, `SummonSpell`)**: `apprentice_summon_skeleton`, `apprentice_summon_zombie`, `adept_summon_bear`, `adept_summon_gargoyle`, `archmage_summon_fiend` (`hostile_chance > 0`, rare `alt_summon_species` such as the **Cobalt Demon**, so the fiend may turn on you), `archmage_summon_stone_golem` and `wizard_summon_undead_cleric`. A summon is a player-allied instance of an existing `MONSTER_TYPES` species (`is_summoned`, `summon_duration_s` ~90–120s, materialize/dissipate shrink FX); spawn via `SummonSpell.spawn_summon(x, z, y)` → `(monster, is_hostile)`. Two are **monster-only** (`MONSTER_ONLY_SPELL_IDS`, never in gear pools or the Hedge-Mage's grimoire): `adept_bone_stir` (Lich, five Skeletons, 15s cooldown) and `archmage_shambling_wake` (Revenant, five Rotten, 20s cooldown); `SummonSpell.summon_count` sets the pack size.
  - **Shapeshift Morphs (2 spells, PR #522, #523, #527)**: `adept_morph_werebear` (*Adept's Morph Werebear*) and `adept_morph_cheetah` (*Adept's Morph Cheetah*) temporarily transform the player's articulated rig in `ExplorerController` (`core/player.py`, incl. Cheetah bounding gallop stride `CHEETAH_STRIDE_PHASE_SCALE = 0.58` and front-paw claw lunge).
  - **Lock Utility (`LockSpell`)**: `adept_fiddle` (10% chance to open a locked chest/door) and `wizard_disengage` (100%). They only target locked chests/doors, and every attempt springs a chest's trap.
  - **Adept's Slow** (`adept_slow`) now applies a real timed `Monster.apply_slow()` (50% speed, 5s) from player staffs, allies and monster casters alike (never on the caster).
  - **Elemental Wards (9 spells)**: `apprentice_`, `adept_`, and `archmage_` variants of `ward_fire`, `ward_water`, and `ward_shadow`.
  - **Afflictions & Dispel (8 spells, `core/status_effects.py`, PR #405)**: `apprentice_envenom`, `archmage_venom_mist`, `adept_hex_of_frailty`, `archmage_silence`, `adept_lullaby`, `adept_dread`, `archmage_charm`, and `apprentice_dispel` (`SPELL_STATUS_KIND`). Instant spells cast via `CombatController._cast_affliction_spell` (branch 4b of `try_cast_staff_spell`); hostile casters hold them in `Monster.status_slots` (`try_cast_status` -> `_monster_status_casts`), and mercs/Fennick use `_merc_status_cast`. On monsters: `apply_poison/frailty/silence/sleep/dread/charm` (sleep reuses `is_stopped`, Charm flips `is_player_ally`, undead are immune to poison/sleep/dread, bosses (world bosses included)/mercs/critters cannot be charmed). PR #466: enemy Dispel (`hostile=True`) strips a companion's buffs instead of cleansing it; Silence blocks spells but not ranged or thrown weapons; Dread makes monsters flee; a passive monster calms down when Charm ends; venom arrows poison living targets (2/s for 5s). On the player: `apply_status_to_player` (poison = non-lethal `drain_hp`, `vulnerability`, `silenced`, sleep = `is_time_stop` + `wakes_on_damage`). Shared 3D aura glyphs live in `ui/spell_fx_shapes.py` (`build_status_glyph`/`pose_status_glyph`) and export to the Wiki via `_wiki_status_fx`. Tests: `tests/test_status_effects.py`.
  - **Bardic Song Spells (4 persistent party auras, `SongSpell`, `SONG_SPELL_IDS`, PR #438)**: `apprentice_song_vigor` (*Apprentice's Song of Vigor*: +2 STR/DEX, +10% elemental resist, +1 dmg), `adept_song_harmony` (*Adept's Song of Harmony*: +2 all stats, +20% elemental resist, +1 dmg, Sleep immunity), `archmage_song_peace` (*Archwizard's Song of Peace*: +3 MAG/VIT, +30% elemental resist, Charm/Dread/Sleep immunity), and `wizard_song_triumph` (*Wizard's Song of Triumph*: +4 all stats, +35% elemental resist, +2 dmg, Charm/Dread/Sleep/Poison immunity). Rolled exclusively on Bard-only Musical Instrument trinkets (never on wands, staves, or Fennick's grimoire). Unlike timed Wards, only one Song can be active at a time (`PlayerEffectManager.apply_song()` with `is_persistent=True, is_song=True`, `clear_songs()`, `is_immune_to()`), synced every tick by `BardMercenary.sync_party_song()` across the player and **every** living `is_player_ally` (companions, summons, mercenaries) the same way (`Monster.apply_song_aura()` / `clear_song_aura()` store `song_resist_bonus`, `song_damage_bonus`, `song_immunities` and `song_stat_deltas`; `core/status_effects.py` `is_status_immune()`). Allies get the player's benefits: `Monster.song_damage_for("melee"|"ranged"|"spell")` = flat Song damage + 1 per +3 of STR/DEX/MAG (the `CharacterStats` rule) in the generic ally melee hit and the ranged/hedge-mage/bolt paths; hostile elemental hits on allies go through `core/elements.py` `scale_incoming_elemental()` (species affinity, then Song resist over `SONG_RESIST_ELEMENTS` = fire/water/shadow/nature/lightning, shared with the player's `resist_mods`; capped at 75%). Song Vitality is player-only (monster `max_hp` is a level-scaled property). The Song never touches `time_affinity`. It is cleared immediately if Lirael falls, is dismissed, or unequips his instrument. Renders as a golden `"song"` 2D pixel icon with `"Song"` label and two gentle staggered floating eighth-notes in `PlayerSpellAuraVisual`; every singing ally shows the same notes via `CombatVisualManager._sync_song_notes` (Lirael's rig draws her own; notes lift on larger bodies and are cleaned up in `_evict_monster_visual`).
  - **Light (2 spells)**: `apprentice_candlelight` (*Apprentice's Candlelight*) and `adept_illuminate` (*Adept's Illuminate*), see §2.2d.
- **`MAGIC_CATALOG`:** Superset containing generic `magic_bolt`, creature-specific `spore_bolt`, plus `**SPELL_CATALOG`.

### 2.2a Beneficial Spell Targeting (`core/spell_targeting.py`)
Beneficial spells whose `target_type` is `self_or_allies`, `allies` or `any` (Bless, Heal, Regen, Haste, Enrage, Fervor, Wards) can be aimed at companions. Only Dispel may also be aimed at a foe: `is_valid_beneficial_target` limits wards and every other `any` spell to yourself and allies. Right-clicking a charged item (Inventory/Equipment) or a spell on the action bar builds a `PendingSpellTarget(source_kind="inventory_slot" | "action_bar", ...)` and enters target-selection mode (target-reticle cursor from `ui/game_cursor.py`; **Left-Click** a target, **Right-Click/Esc** cancels, `cast_range = 16u`). `spell_requires_target_selection(spell)` decides whether an item use enters that mode (the action bar aims any spell); candidate picking is screen-space and effect application to `Monster`/companions is pure and headless-testable.

### 2.2c Elements & Monster Affinities (`core/elements.py`)
- **Spell element:** every spell exposes `.element`, derived from `damage_type` (`"water"`, `"holy"`, `"lightning"`, `"shadow"`, `"nature"`, ...). `SPELL_ELEMENT_OVERRIDES` (`assets/magic/spells.py`) covers buffs, wards, summons and time magic. `fire`, `frost` and `earth` are elements too. Plain `"magic"` is the neutral **Arcane** element and is never weak/resisted; physical damage types have no element. Mapping examples: Tidal = water; Holy Bolt/Smite = holy; Void/Entropic Decay = shadow; Chain Lightning/Nova/Adept's Bolt = lightning; Spore Bolt = nature.
- **Monster affinities:** `FAMILY_AFFINITY[family]` layered under per-species `SPECIES_AFFINITY[species_id]` (a species entry replaces the family entry for any element it names). Multipliers: weak 1.5, very weak 2.0, resist 0.5, near-immune 0.25; a monster may have zero or more.
- **Combat hook:** `CombatController._elemental_scale` calls `apply_elemental_hit()` at the bolt, nova, void-hazard and ally-nova damage sites (player and ally spells). `CombatController._scale_hit_on(victim, ...)` extends the same scaling to the chest-trap Nova, `from_trap` hazard ticks and reflected magic (`_try_reflect_magic`), routing party allies to `scale_incoming_elemental()` and hostiles to `_elemental_scale`. Hostile elemental hits on **allies** (`_damage_party_ally` for novas/hazards/beams/splash and the single-bolt ally hit) also use `scale_incoming_elemental()`, so a summoned Gargoyle takes extra Shadow and less Holy damage from enemies. Holy additionally *Turns* weak Undead (60% chance to flee for 3.5 s through `Monster.apply_turn`; bosses are exempt, `is_boss_monster`) and *Banishes* Fiends (strips enrage/haste/bless/wards and slows).
- **Time:** Time affinity deals no damage; `Monster.time_affinity` scales Stop duration and Slow duration + strength (Unwind and buffs ignore it).
- **Adding content:** a new damaging spell sets `damage_type` to an element word; a new species gets affinity rows. The Wiki exports `element`, `weaknesses` and `resistances`.

### 2.2b Combat Safeguards, Staff Charges & 4-Stat Scaling
- **Room-Entry Grace Period (`0.95s`)**: Entering any dungeon room grants `room_entry_grace_timer = 0.95` so monsters never land unfair frame-1 hits on room transitions.
- **Player channeled tether (PR #477):** a `school == "channeled"` spell cast by the player (`archmage_chain_lightning`) spawns a `ChanneledBeam` with `from_player=True` and `target_id`. While it lives, `CombatController.is_channeling` roots the player and blocks attacks and casts; `_tick_player_beam` ends it on KO, Stop, a lost or out-of-range target, or broken line of sight.
- **Speed multipliers:** Bless 1.05x, Enrage 1.12x, Haste 1.15x, Archmage Enrage 1.18x, Archmage Haste 1.25x; speed potions 1.08–1.15x.
- **Spell Charges & Staff Melee Fallback**: Equipped staffs, wands and charged maces cast their bound spell with Ctrl+LMB; charged Trinkets cast on right-click in the pack or equipment (`use_charge`), scaling damage & charge refresh with the player's **Magic** stat (`core/stats.py`, see [Chapter 08](08-items-randomization-and-economy.md)). At `0` charges, a Magic Staff swings as a physical melee weapon until recharged.
- **Experience & Mercy Flags on Combat Events:** each `CombatEvent` carries `monster_xp_reward` (0 for allies, critters and chests) and `is_mercy: bool = False` (set when a monster kneels for mercy rather than substring-matching log text). `main._award_monster_kill_xp()` converts XP with `core.leveling.scaled_monster_xp(base_xp, monster_level, player_level)`: full XP until the player is `8–12` levels above the monster, then a linear 10-level fade to 0. See chapter 04 for the level curve.
- **Spell Cooldowns & Cast GCD:** the player has a spell recovery timer (`CombatController.spell_cd_timer`, set from the spell's `cooldown` capped at `PLAYER_SPELL_CD_CAP = 3.0s`); casting while it is running is refused with a "Spell recovering" message. Hostile monsters share a per-monster global cast cooldown (`m.cast_gcd`): on first tick `_gcd_bound` stamps every `SpellSlot` on the monster with `gcd_owner`, so a monster cannot fire several spells at once. Player allies are excluded.
- **Thrust Pose (`core/thrust_pose.py`):** pure-math fencing lunge for thrusting weapons (Estoc). `compute_thrust_pose(progress)` returns a `ThrustPose` (extension, body_fwd, body_drop, body_pitch, leg/arm angles); `CombatVisualManager` publishes swing progress on `player.thrust_t` and `ExplorerController._sync_transforms` applies it while the sword visual tracks the hand.
- **Reflected Magic vs. Physical Projectiles:** `MagicProjectile` carries `is_magical: bool = True` (`False` on bow/crossbow/slingshot shots and thrown physical monster weapons such as `Embalmed` vials, `Gravestepper` stars, and `KeepSapper` bombs). `CombatController._try_reflect_magic()` bounces magical damage onto the caster when the victim has `reflects_magic` (Cobalt Demon), while `CombatController._is_physical_projectile(bolt)` ensures non-magical projectiles are never spell-reflected.
- **Currency drops** from one kill are unified into a single coin-drop unit and reported in a readable combat log line.
- **Campfire Regen**: Standing near any lit overworld campfire gently restores player HP over time.

### 2.3 Atomic `MagicAttack` Parameters (`spells.py` L66–L255)

| Property | Type | Default | Purpose |
| :--- | :--- | :--- | :--- |
| `id`, `name` | `str` | *(abstract)* | Registry key (e.g. `"apprentice_bless"`) and UI/Wiki display name (`"Apprentice's Bless"`). |
| `rank` | `SpellRank` | `APPRENTICE` | Tier enum (`APPRENTICE`, `ADEPT`, `ARCHMAGE`, `WIZARD`). |
| `school` | `str` | `"projectile"` | `"projectile"` \| `"buff"` \| `"restorative"`. Controls whether `wiki/export.py` renders a flying bolt or 8 orbiting vertical aura bars! |
| `effect_type` | `str` | `"damage"` | `"damage"` \| `"buff"` \| `"healing"` \| `"regen"`. Selects HUD buff icon style (`blue_cross`, `green_cross`, `red_orb`) and combat log wording. |
| `target_type` | `str` | `"enemy"` | `"enemy"` \| `"allies"` \| `"self"` \| `"self_or_allies"`. When `"allies"` + `target_monsters` is non-empty, `wiki/export.py` showcases the buffed target monster (e.g. crimson-tinted enraged Ogre)! |
| `casters` | `tuple[str, ...]` | `()` | Ordered tuple of monster `species_id`s that cast this spell (`casters[0]` is used as the 3D showcase model in the Explorer's Guide; enforced against live monster instances by `tests/test_combat_spells.py`). |
| `target_monsters` | `tuple[str, ...]` | `()` | Monster `species_id`s used internally by `wiki/export.py` to select a 3D showcase target (e.g. `("ogre",)` on `AdeptEnrage`); not displayed as wiki caster chips. |
| `wiki_showcase_mode` | `str` | derived | `"caster"` \| `"target"` \| `"summon"` \| `"lock"`. Tells `wiki/export.py` how to frame the 3D spell preview without hardcoded `aura_style` lists. |
| `min_damage`, `max_damage` | `int` | *(abstract)* | Projectile damage range (`0` on restorative/buff spells). |
| `healing_min`, `healing_max` | `int` | `0` | Instant HP restored by `roll_healing(rng)`. |
| `regen_tick_hp`, `regen_tick_interval` | `int`, `float` | `0`, `0.0` | Periodic HoT tick amount and interval in seconds (e.g. `1` HP every `4.0s`). |
| `damage_bonus`, `speed_multiplier` | `int`, `float` | `0`, `1.0` | Flat melee bonus damage and movement multiplier while active. |
| `buff_duration` | `float` | `0.0` | Duration in seconds (`600.0` = 10 min for Bless, `120.0` = 2 min for Regen, `7.0` for Enrage). |
| `cast_fx_duration` | `float` | `1.6` | Duration (`s`) of transient cast-time aura bars for instant heals (`ApprenticeHeal`). |
| `persistent_fx` | `bool` | `False` | `True` when orbiting aura bars stay visible for the entire `buff_duration`. |
| `cast_range`, `cooldown` | `float` | `12.5`, `1.95` | Max targeting distance (`u`) and per-cast cooldown (`s`). |
| `projectile_speed`, `projectile_radius`, `max_age` | `float` | `9.5`, `0.28`, `2.6` | Flight speed (`u/s`), collision sphere radius (`u`), and lifetime (`s`) of spawned `MagicProjectile`s. |
| `max_uses`, `recharge_seconds` | `int`, `float \| None` | `6`, `10.0` | Per-spell charge pool (instead of a shared mana bar) managed by `SpellSlot`. `None` disables passive recharge until rest (`SpellSlot.restore()`). |
| `color_rgb`, `core_rgb` | `tuple[int,int,int]` | Purple/White | Outer glow RGB and bright inner core RGB (`0..255`) for projectiles, auras, and wiki paint swatches. |
| `description` | `str` | `""` | Lore/mechanics summary displayed in the Explorer's Guide. |

### 2.4 Faction Targeting & "Refresh, Never Stack" Rule
- **`can_cast_on(caster_faction, target_faction, is_manual_player=False)` (`spells.py` L217):**
  - AI monsters (`caster_faction="monster"`) only cast restorative/buff spells on `"monster"` targets—never on players or explorers.
  - Friendly NPCs (`Town Cleric`, explorers) never cast restorative spells on monsters.
  - Manual player casts (`is_manual_player=True`) can target anyone for harm and Dispel; wards and utility (`SupportSpell`) spells no longer override this rule, so they never cross sides.
  - AI buffers (`Quicksilver` Haste, `Tesseract` ward) skip `never_engages` creatures.
- **Entropic Decay (HP-fraction orb):** `ArchmageEntropicDecay.arm()` sets `current_hp_pct = 0.5`. A monster's orb chases the party member it was cast at (`MagicProjectile.homing_target_id`, `""` = the player) and takes half a companion's current HP; player and mercenary casts take half a foe's HP, capped at `FOE_DAMAGE_CAP = 40`.
- **Damage ladder audit (`tools/audit_spells.py`):** ad hoc check that every spell hurts only foes and helps only friends, that damage scales by rank (outliers warn), and that no song is learnable. Run it after adding or retuning a spell (chapter 07).
- **Multi-Buff Aura Cycling & Right-Click Removal (`ui/buff_bar_ui.py`):**
  - When the player has multiple active buffs, `PlayerSpellAuraVisual` cycles cleanly through each buff's aura in cast order (`2.2s` per buff) so rings and bars never overlap into visual clutter.
  - Right-clicking a beneficial buff icon in `ActiveBuffBarUI` dismisses it immediately (with a debuff guard preventing dismissal of negative effects).
- **Single Source of Truth for Spell FX (`ui/spell_fx_shapes.py`):**
  - The same spell must look identical whether a monster or the player is affected. Both `PlayerSpellAuraVisual` (`ui/buff_bar_ui.py`) and `CombatVisualManager` (`assets/combat/visuals.py`) build and animate auras exclusively through this module: `build_fervor_cross`/`pose_fervor_cross` (Adept's Fervor `overhead_cross`), `build_arrow_glyph` (haste up / falling-arrow down), `pose_rising_ring` + `make_rising_ring_mesh` (wards, Greenwood), `style_orbit_bar`/`pose_orbit_bar` (heal/regen/bless/enrage motes), and `build_frozen_analog_clock` (Time Stop).
  - A new `aura_style` must be implemented as a builder + pose function here and consumed by BOTH renderers; otherwise `PlayerSpellAuraVisual._classify_aura` silently falls back to the generic bless-style orbiting bars (this is why Fervor once showed bars on the player but a red cross on monsters).
- **Refresh, Never Stack:**
  - On the player (`PlayerEffectManager.apply_spell` in `core/player_effects.py` L50): `self.active` is a `dict[spell_id, ActiveSpellEffect]`. Re-casting `apprentice_bless` overwrites `self.active["apprentice_bless"]` back to full `600.0s` duration—it **never** stacks duplicate icons or double-counts `+damage_bonus`.
  - On monsters (`Monster.apply_bless` / `apply_regen` in `assets/monsters/base.py` L149–L174): `self.bless_timer = max(self.bless_timer, duration)` refreshes the timer cleanly without stacking multipliers.

---

### 2.2d Light Spells (`ApprenticeCandlelight`, `AdeptIlluminate`, `ui/candlelight.py`)

A golden orb floats above the caster's right shoulder for **300s** and lights the surroundings. Self-only, holy element, no combat stats, no monster casters.

| Spell | Rank | Light radius | Light |
| :--- | :--- | :---: | :--- |
| Apprentice's Candlelight | Apprentice | 12u | warm gold |
| Adept's Illuminate | Adept | 20u | brighter, larger orb |

- **One light at a time:** `PlayerEffectManager.apply_spell` removes the other `aura_style == "candlelight"` effect; recasting refreshes the timer.
- **Rendering:** `CandlelightOrbVisual` (driven from `main.update`) draws the orb, flickers it and gutters over the last 8s. The light is an extra term in the fixed lit fragment shader (`world/atmosphere.py`, inherited by the terrain and water shaders) fed by the `candle_pos` / `candle_light` inputs set on `scene`. It is never a Panda `PointLight`, which would take over the sun's light slot. It is strongest in darkness and only tints daylight.
- **HUD:** excluded from the cycling buff aura; icons `candlelight` / `illuminate` in `ui/status_icons.py`.
- **Gear:** every wand, distaff and rod (`FULL_SPELL_LIBRARY`); the Rowan Ward-Staff, Litany Ash Stave, Tidecaller's Driftwood Staff and Quicksilver-Ferrule Staff; and trinkets only among non-weapons (`TRINKET_CHARGE_SPELL_POOL`; Magic-rarity trinkets have a 15% chance of a light charge). Armor and maces never roll them. Fennick's grimoire excludes them.

### 2.2e Elemental & Support Spell Lines (`assets/magic/arsenal.py`, PR #480)

`ARSENAL` is a data-driven set merged into `SPELL_CATALOG`; the Fire line sits in `spells.py` itself.

**Damage lines** follow one formula. Bolts and bursts are instant (no element implies damage over time); fields and walls are `GroundHazard`s that hurt only while a body stands in them.

| Element | Apprentice bolt | Adept burst | Archmage field | Wizard wall |
| :--- | :--- | :--- | :--- | :--- |
| Fire | `apprentice_ember_bolt` | `adept_fireball` | `archmage_flame_field` | `wizard_flame_wall` |
| Frost | `apprentice_ice_shard` | `adept_frost_burst` | `archmage_frost_field` | `wizard_ice_wall` |
| Earth | `apprentice_stone_shard` | `adept_boulder` | `archmage_quake` | `wizard_spike_wall` |
| Shadow | `apprentice_shadow_bolt` | `adept_shadow_burst` | `archmage_umbral_field` | `wizard_shadow_wall` |
| Arcane | (the Magic Bolts) | `adept_arcane_burst` | `archmage_arcane_field` | `wizard_arcane_wall` |

- **Walls:** a `GroundHazard` with `half_length > 0` is a strip across the caster's line of sight (`half_width`, `yaw_deg`, `covers()`), ticking each victim on its own clock (`victim_timers`).
- **Arcane Wall** (`ShieldWall`) deals nothing. Its hazard has `blocks=True`; hostile missiles, ground spells and magic whose path `crosses()` it are stopped (`CombatController._warded`).
- **Support:** `adept_heal`, `archmage_heal`, `adept_healing_circle`, `archmage_chain_heal` (`PowerHeal`); `adept_life_drain` (heals the caster by the damage dealt); `adept_barrier` / `archmage_barrier` (absorb 10 / 24); `adept_stoneskin` (2 off each physical hit); `adept_blink`, `adept_leap`, `apprentice_water_walking`, `adept_invisibility`, `apprentice_detect`; and three ranks each of lightning, nature and holy wards.
- **Dispatch:** `SupportSpell` and `PowerHeal` carry a `support` tag handled by `CombatController._cast_support_spell`. `player_only` spells are never learned by Fennick.
- **Enemy casters:** `assets/monsters/loadouts.py` (`LOADOUTS`) hands existing species non-refilling charges, cast through `Monster.try_cast_loadout` with a line-of-sight check.
- **Gear:** `THEMED_SPELLS` (`assets/items/magic_catalog.py`) adds lore-matched spells to 36 staves and wands; see chapter 08.

### 2.5 Learned Spells & the Spellbook (`core/spellbook.py`, PR #465)

The player can learn spells and cast them with no staff, wand or charged item.

- **Learning:** disenchanting gear that carries a spell can drop a **Spell Page** (`page_<spell_id>`, chapter 04 §2.6). Using the page from the pack teaches the spell (`main._read_spell_page`); a known spell is refused before the page is consumed, so spares can be sold.
- **Learnable set (`LEARNABLE_SPELL_IDS`, 88):** every `SPELL_CATALOG` entry except `MONSTER_ONLY_SPELL_IDS` and the `Wizard` rank, of which only the five walls (`LEARNABLE_WIZARD_SPELL_IDS`) are learnable. Bard songs (`is_song`) are excluded too: only a Bard holding an instrument can sustain one.

| Rank | Max charges | Magic required | Seconds per charge | Page odds (base + per miss) |
| :--- | :---: | :---: | :---: | :---: |
| Apprentice | 6 | 12 | 60 | 35% + 25% |
| Adept | 4 | 18 | 90 | 20% + 20% |
| Archmage | 3 | 26 | 150 | 10% + 15% |
| Wizard (walls) | 2 | 34 | 240 | 7% + 10% |

- **Casting:** a learned spell is a synthetic `InventoryItem` (`category="spell"`, `subtype="learned_spell"`) that never enters a bag. `CombatController.cast_learned_spell()` checks Magic and charges, swaps in a temporary `InventoryStaffWeapon`, reuses `try_cast_staff_spell()` and restores the equipped weapon, so targeting, cooldowns and effects match staff casting.
- **Charges:** refill over time (`Spellbook.tick`, driven from `main`) and fully on an inn rest (`restore_all`).
- **Persistence:** `PlayerProfile.spellbook` → `save.json` `spellbook` (`known` charges and `page_misses`).
- **Scope:** player only; mercenaries do not learn spells. Tests: `tests/test_spellbook.py`, `tests/test_spellbook_smoke.py`.

## 3. Player Combat & Currency Drops (`assets/combat/controller.py`)

**Nothing hurts through a wall (PR #500).** `has_line_of_sight(world, x0, z0, x1, z1)` gates player, companion and monster melee, aimed hostile spells (a blocked cast fizzles before spending a charge), novas, splash damage and ground hazards. Projectiles advance in hops of at most `0.30u`, so they cannot tunnel. New damage paths must use the same check. Heights and floors are not tested.

**Giants (PR #507).** Species in `_GIANTS` (`assets/combat/visuals.py`) are culled at `100u` and evicted at `130u`, so they read from far off. A monster breath is a stream of ordinary hostile projectiles; `dragon_fire` has its own flame visual.

![Combat, Threat & Affliction Pipeline](diagrams/architecture/combat-threat-affliction-pipeline.svg)

1. **Attacking (`CombatController.try_attack` L101):**
   - Triggered by `Left-Click` or `[J]`. Auto-unsheaths weapon if sheathed.
   - Tests every alive monster in `active_monsters` with `self.weapon.can_hit(px, pz, facing_deg, m.x, m.z, target_radius=m.collision_radius)`. (Multiple monsters in the cleave cone can be hit by one swing!)
   - Calls `m.take_damage(m.soften_melee(dmg), px, pz, knockback=...)`. Player melee, mercenary/ally melee and whirlwind all pass through `Monster.soften_melee`; projectiles and spells do not (chapter 02, Hedgehog Pikeman).
   - On kill (`species_id != "loot_chest"`): increments `total_defeated` and calls `roll_monster_currency_drop(m)` (`core/currency.py` L128):
     - Passive monsters & Critters: **`0c`**
     - Aggressive standard monsters: **`72%` chance of `4–60c`** (legacy `1–15c` × `INCOME_SCALE` 4, `core/economy.py`)
     - Aggressive Ogres / Ogre Mages: **`72%` chance of `60–100c`**
     - Spawns `1–3` physical bouncing `CoinDrop` entities (`_spawn_coin_burst`) that arc upward, bounce once on the floor, and after `0.48s` magnetically zip into the player!
2. **Incoming Damage, Physical Armor Mitigation & Graceful Recovery (`_apply_player_damage`, PR #416):**
   - `hurt_grace_timer = 0.65s` prevents instant multi-hit frame-shredding.
   - **Physical mitigation chain:** On physical/slashing/piercing/bludgeoning hits, `CombatController._apply_player_damage` first shaves diminishing `CharacterStats.physical_armor_mitigation(dmg_in)` (`round(dmg * (armor_rating / (armor_rating + 40)) * 0.35)`, never reducing below `1`), then checks active `shield_raised` `roll_block(dex)` (`-shield_block_reduction`), then rolls `glancing_dodge_chance` (`glancing_dodge_reduction(dmg_in) = max(1, round(dmg * 0.30) + max(0, gear_dex // 12))`, scaling cleanly into Tier VIII encounters).
   - **Ward & Over-Heal Absorb Shield (`PlayerEffectManager.mitigate_damage`):** After gear resistances (chapter 08 §3.0), elemental Ward spells, Alchemy resist potions, Frailty, and Lullaby wake bonuses, any active temporary absorb barrier (`ActiveSpellEffect.ward_shield_hp > 0`, such as the 10s Vitality Ward granted by excess Tier 3 / Quintessence restorative elixir healing) absorbs remaining damage point-for-point and expires once depleted.
   - **Tomb sanctum bosses (PR #504):** `TOMB_BOSS_SPECIES` joins `CombatController`'s `apex_ids`, so a kill always drops gear. Their extra charges are in `assets/monsters/loadouts.py` (the spell's `casters` must list them), and each copies its parent species' `SPECIES_AFFINITY` in `core/elements.py`. `main` records the kill in the Chronicle and as an emergence event, toasts it and saves.
   - **Sacred Monster & Sanctum Chest Drops (`spawn_monster_item_drop` / `spawn_tomb_chest_items`):** Apex bosses (`8%` weight), L75+ / Crownwatch Catacombs horrors (`24%` drop rate, `4%` Sacred weight), and elite monsters (`1.5%` Sacred weight, incl. `runeforge_sentinel`) can drop `ItemRarity.SACRED` gear directly; lead chest rolls in `crownwatch_catacombs` (`45%`) and `astral_realm`/`desecrated_fane` (`25%`) bias toward `Renowned`/`Sacred` equipment.
   - If player `hp` reaches `0`, the player is **knocked out** (never permadeath): HP restores to `max_hp` (`20`), all monsters disengage, and `main.py` teleports the player to Room 01 (if in a tomb) to Crownwatch Temple (if outdoors), or to the landing beach (on the Far Shore).
   - Out of combat (no `engaged` monsters), the player passively regenerates `+1 HP` every `3.5s` (`L386–L390`).

---

### 3.1 Threat / Aggro Targeting (`core/threat.py`)

Hostile monsters and party allies (mercs, companions, summons) pick targets by **threat**, not pure proximity. The module is pure and duck-typed; all state lives in lazy attributes on the entity (`_threat` dict, `_tid` target id, `_tt` eval timer, `_tl` switch lock) - nothing per frame, nothing persisted.

- **Tables:** `m._threat: dict[id -> float]`, ~1-6 entries (cap `MAX_ENTRIES`=12, lowest evicted). The player is the sentinel id `"player"`. Decay is `0.88/s` (~0.94 per 0.5 s) applied at evaluation time; entries under `MIN_THREAT` are pruned.
- **Sources (`note_*`):** `note_damage(victim, src_id, dmg, src)` scales by role (`ROLE_THREAT_MULT`: tank 1.5, melee 1.0, ranged 0.9, caster 0.8, support 0.5) and shares 50% with a summon's owner (`summoner_id`); `note_heal` adds 0.5x the heal to the healer on every hostile that already has the healed entity in its table; `note_cc` (flat 30) for Stop effects; `note_hit_on(attacker, victim_id)` is a small stickiness bonus for a monster that just hit that ally.
- **Roles:** `entity.threat_role` or inferred in `role_of` (`heal_spell`/`try_cast_restorative` -> support, `tick_arcane`/`try_cast_spell` -> caster, equipped ranged weapon -> ranged, else melee).
- **Selection (`choose_party_target`, monsters; `choose_enemy`, allies):** re-evaluated every 0.75-1.5 s (jittered, so evaluations stagger across frames); between evaluations the cached id is resolved with a tiny scan. Score = `(threat + proximity seed) * range_factor * role_bias * (1 +/- 15% noise)`; with an empty table the seed makes the pick the nearest party member (the pre-threat behaviour). A challenger must beat the current target by 10% (melee reach) / 30% (ranged) to steal it; `threat_stubbornness` (default 0.12) skips a switch, `threat_fickleness` (0.10) picks a random runner-up, and a real switch locks the choice 1.5-3 s. Monsters may set `threat_bias` (role -> attractiveness), e.g. `Gravestepper` hunts support/casters, `Ectoplasm` is stubborn. Ally picks score `monster_danger` (level, damage, priority for healers/casters/channelers, x1.25 if it is attacking us) over distance.
- **Edge cases:** a dead/invalid/stealthed target forces an immediate re-pick; stealthed allies are untargetable and purged (`forget`); a fleeing monster `clear()`s its table; `CombatController.respawn` forgets the player on every monster; a monster with an active beam (`m._channeling`) will not swap targets mid-channel.
- **Hooks in `assets/combat/controller.py`:** player melee/spell/projectile damage, ally melee/whirlwind/projectile, Stop effects, heals on the player, and monster hits on allies. `_damage_party_ally(..., src=<monster or owner_id>, hostiles=<list>)` resolves the attacker (nova passes the monster, bolts/hazards pass `owner_id` plus `hostile_monsters`, chain-lightning passes the owner) and calls `note_hit_on` so a monster blasting an ally via nova/splash/hazard/beam stays attached to it. Chest-trap novas deliberately add no threat (no party/monster source).
- **Cost:** O(1) per damage event, ~20-40 small evaluations/s with 30 engaged monsters, no allocations per frame. Tests: `tests/test_threat.py`.

## 4. Recipes

### Recipe A: Adding a New Melee Weapon (`Warhammer`)
1. **Define the class & register in `assets/weapons/base.py`:**
   ```python
   class Warhammer(MeleeWeapon):
       """Heavy rune-stamped iron warhammer with high knockback."""

       @property
       def id(self) -> str:
           return "warhammer"

       @property
       def name(self) -> str:
           return "Warhammer"

       @property
       def min_damage(self) -> int:
           return 3

       @property
       def max_damage(self) -> int:
           return 7

       @property
       def reach(self) -> float:
           return 2.65

       @property
       def arc_half_deg(self) -> float:
           return 70.0

       @property
       def cooldown(self) -> float:
           return 0.68

       @property
       def knockback(self) -> float:
           return 4.8
   ```
   Add `"warhammer": Warhammer()` to `WEAPON_CATALOG` at the bottom of `assets/weapons/base.py` and re-export `Warhammer` in `assets/weapons/__init__.py`.
2. **Equip on a Monster:** In your monster's `__init__`, set `self.weapon = Warhammer()` and return `self.weapon.roll_damage(self._rng)` from `attack_damage`. (`wiki/export.py` automatically inspects `inst.weapon` and displays its name and `3–7` damage range!)
3. **(Optional) Make it an Inventory Item:** Add an `InventoryItem(item_id="warhammer", name="Warhammer", category="weapon", icon_key="warhammer", ...)` helper in `core/inventory.py` and add an `elif icon_key == "warhammer":` 2D quad icon block in `_build_item_icon` (`ui/inventory_ui.py` L20).

---

### Recipe B: Adding a New Projectile Attack Spell (`ArchmageFrostbolt`)
1. **Subclass `MagicBolt` in `assets/magic/spells.py`:**
   ```python
   class ArchmageFrostbolt(MagicBolt):
       """Piercing glacial shard of Archmage rank."""

       @property
       def id(self) -> str:
           return "archmage_frostbolt"

       @property
       def name(self) -> str:
           return "Archmage's Frostbolt"

       @property
       def rank(self) -> SpellRank:
           return SpellRank.ARCHMAGE

       @property
       def min_damage(self) -> int:
           return 6

       @property
       def max_damage(self) -> int:
           return 9

       @property
       def cast_range(self) -> float:
           return 15.0

       @property
       def projectile_speed(self) -> float:
           return 11.5

       @property
       def max_uses(self) -> int:
           return 8

       @property
       def color_rgb(self) -> tuple[int, int, int]:
           return (74, 212, 255)

       @property
       def core_rgb(self) -> tuple[int, int, int]:
           return (226, 252, 255)

       @property
       def casters(self) -> tuple[str, ...]:
           return ("mage",)  # species_id of primary caster for wiki 3D showcase

       @property
       def description(self) -> str:
           return "Hurls a crystalline shard of glacial frost that shatters upon impact."
   ```
2. **Register in `SPELL_CATALOG` (`assets/magic/spells.py` L730)** (which automatically merges into `MAGIC_CATALOG`) and export in `assets/magic/__init__.py`.
3. **Add In-Game Projectile Colors in `assets/combat/visuals.py` (L23):**
   Add `"archmage_frostbolt": ((226, 252, 255), (74, 212, 255), (44, 148, 224))` (`(core_rgb, aura_rgb, tail_rgb)`) to `_SPELL_PROJECTILE_PALETTES`! *(Important: `MagicBolt.cast` sets `MagicProjectile.spell_id = self.id`; without an entry in `_SPELL_PROJECTILE_PALETTES`, in-flight bolts fall back to default purple).*
4. **Equip on a Monster with `SpellSlot`:**
   ```python
   self.spell_slot = SpellSlot(ArchmageFrostbolt())
   # Inside update_ai(dt, px, pz, world):
   self.spell_slot.tick(dt)
   if self.engaged and dist_p <= self.spell_slot.attack.cast_range and self.spell_slot.can_cast:
       bolts = self.spell_slot.try_cast(
           owner_id=self.id,
           owner_name=self.name,
           origin=(self.x, self.y + 1.25, self.z),
           target=(px, world.sample_ground(px, pz)[0] + 0.95, pz),
           rng=self._rng,
       )
       self._pending_projectiles.extend(bolts)
   ```

---

A spell the combat controller resolves itself (buffs, beams, hazards, utility) subclasses `NonProjectileSpell`, whose `cast` launches nothing; do not write an empty `cast`.

### Recipe C: Giving a Restorative / Buff Spell to a Friendly NPC or Monster
- **Friendly Town NPC → Player (like Brother Aldric in Crownwatch Temple, `main.py` L733):**
  ```python
  spell = SPELL_CATALOG["apprentice_bless"]
  if spell.can_cast_on("friendly", "player"):
      self.player_effects.apply_spell(spell, caster_name=npc.name)
      self.set_toast(f"{npc.name} cast {spell.name} on you!", 3.2)
  ```
  `PlayerEffectManager`, `ActiveBuffBarUI`, and `PlayerSpellAuraVisual` automatically render the countdown icon above the HP bar and orbit glowing bars around the player!
- **Monster → Allied Monsters (like `UndeadCleric`, `assets/monsters/undead_cleric.py` L84):**
  Implement `try_cast_restorative(self, dt: float, monsters: list[Monster])` on the monster class calling `target.apply_heal(...)`, `target.apply_bless(...)`, or `target.apply_regen(...)`. `CombatController.update` (L270) automatically detects `hasattr(m, "try_cast_restorative")` and logs casts to the Combat tab!


> **Mercenary ranged standoff & melee swap:** Hired mercenaries wielding a ranged weapon (crossbow/bow, needing ammo in their own inventory) or a magic staff with charges of a ranged offensive spell (Magic Bolt family, Adept's Bolt) stay back at firing range (`Mercenary.ranged_standoff_range()`) instead of closing to melee. When ammo or staff charges run out and a melee weapon is carried, `Mercenary.swap_to_melee_weapon()` sheathes the ranged weapon and equips the best carried melee weapon (`CombatController._update_player_ally` emits an alert), after which the mercenary behaves like any melee mercenary. With no melee weapon carried the mercenary stays unarmed-idle (no melee fallback). Once ammo is restocked or the staff recharges, `Mercenary.try_resume_ranged_weapon()` re-draws the stowed ranged weapon (skipped if the player re-equipped gear in the meantime).
