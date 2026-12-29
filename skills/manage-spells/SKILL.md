---
name: manage-spells
description: >-
  Checklist and codebase guide for creating or modifying spells, projectiles,
  channeled beams, ground hazards, wards, buffs/debuffs, restoratives, summons,
  or time magic in mesa-adventure while conserving token context.
---

# Creating or Modifying Spells (`mesa-adventure`)

Use this skill whenever adding or updating spells, monster/player magic attacks, active buffs/debuffs, or staff/trinket spell pools. For deep architectural reference, read `../mesa-adventure-docs/03-weapons-spells-and-combat.md`.

## Finding Definitions
```powershell
Select-String -Path assets\magic\spells.py -Pattern 'class \w+|SPELL_CATALOG\s*='
```

## Creating or Modifying a Spell
1. **Spell Definition (`assets/magic/spells.py`):**
   - Subclass `MagicBolt` (projectiles), `RestorativeSpell` (heals/bless/regen), `WardSpell` (rising elemental resist rings), `SummonSpell` (ally/enemy summons), `SongSpell` (Bardic instrument songs), `MorphSpell` (shapeshifts), or `MagicAttack` / `NonProjectileSpell` (beams, AoE novas, ground hazards, afflictions, time/utility magic).
   - Assign `rank` (`SpellRank.APPRENTICE`, `ADEPT`, `ARCHMAGE`, or `WIZARD`), `id`, `name`, `school` (`"projectile"` | `"channeled"` | `"hazard"` | `"nova"` | `"buff"` | `"restorative"` | `"summon"` | `"affliction"` | `"song"` | `"morph"` | `"utility"`), `effect_type`, `target_type` (`"enemy"` | `"allies"` | `"self"` | `"self_or_allies"`), `casters` (`tuple[str, ...]` of monster `species_id`s — `casters[0]` drives the 3D Wiki showcase), `target_monsters`, charge pool (`max_uses`, `recharge_seconds`), and `color_rgb` / `core_rgb`.
2. **Catalogs, Spellbook & Package Exports:**
   - Register ranked Explorer's Guide spells in `SPELL_CATALOG` and ensure inclusion in `MAGIC_CATALOG` (`spells.py`). Verify learnability exclusions in `core/spellbook.py` (`MONSTER_ONLY_SPELL_IDS` / `LEARNABLE_SPELL_IDS`) if the spell is monster-only or non-learnable.
   - Import and add the class to `__all__` in `assets/magic/__init__.py`.
3. **Combat Resolution & Buff/Effect Wiring:**
   - **Projectiles / `GroundHazard` / `ChanneledBeam` / Novas (`assets/combat/controller.py`):** Verify player casts scale with `CharacterStats` Magic (`core/stats.py`), exclude `is_player_ally` from friendly fire, and respect `room_entry_grace_timer`.
   - **Summons:** `SummonSpell.spawn_summon(x, z, y)` takes `(x, z, y)` and returns `(monster, is_hostile)`.
   - **Buffs, Debuffs & Afflictions (`core/player_effects.py`, `core/status_effects.py`, `assets/monsters/base.py`, `ui/buff_bar_ui.py`, `ui/status_icons.py`):**
     - Enforce **"Refresh, Never Stack"**: `PlayerEffectManager.apply_spell` keys `self.active` by `spell_id` (resetting duration rather than stacking icons or multipliers); monster timers use `max(timer, duration)`.
     - Verify faction targeting in `MagicAttack.can_cast_on(caster_faction, target_faction, is_manual_player)`.
     - Affliction spells map through `SPELL_STATUS_KIND` (`core/status_effects.py`), render shared 3D auras via `ui/spell_fx_shapes.py` (`build_status_glyph`), and resolve 10×10 pixel-art 2D HUD icons via `ui/status_icons.py` (`resolve_icon_art`, shared by buff bar, monster HUD, and merc stats; check debuff right-click dismissal guard in `ui/buff_bar_ui.py`).
   - **Gear Spell Pools (Optional):** To allow Magic Staves or Trinkets to roll the spell, add a `SpellPoolEntry` in `assets/items/magic_catalog.py` (`assets/items/rolls.py`).
4. **Wiki Exporter (`wiki/export.py`):**
   - Check `_extract_spells` (find line with `Select-String -Path wiki\export.py -Pattern 'def _extract_spells'`) if the spell introduces a custom visual silhouette beyond standard rank projectiles or orbiting aura bars.

## Verification
1. Rebuild Wiki spell data and run mechanics/spell audits:
   ```powershell
   .venv\Scripts\python.exe -m wiki.export
   .venv\Scripts\python.exe tools\qa\run_all.py
   ```
2. Add/update spell tests in `tests/test_combat_spells.py` and run targeted checks:
   ```powershell
   .venv\Scripts\python.exe -m unittest -q -f -b tests/test_combat_spells.py
   .venv\Scripts\python.exe -m unittest -q -f -b -k undefined_names tests/test_living_world_tooling.py
   ```
