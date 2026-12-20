---
name: manage-monsters
description: >-
  Checklist and codebase guide for creating or modifying monsters, critters,
  bosses, summons, or mercenaries (stats, AI, spawns, 3D visuals, and Wiki/test
  verification) in mesa-adventure while conserving token context.
---

# Creating or Modifying Monsters (`mesa-adventure`)

Use this skill whenever adding or editing a monster, critter, destructible (`LootChest`), summon, or mercenary. For deep architectural reference, read `../mesa-adventure-docs/02-monsters-and-critters.md`.

## Per-Family Visual Package & Context Conservation
Monster 3D rigs are organized by runtime `Monster.family` inside `assets/monsters/visuals/`:
- `undead.py`, `beasts.py`, `humanoids.py`, `fiends.py`, `oozes.py`, `aquatic.py`, `critters.py`, `mercenaries.py`, `equipment.py` (3D held weapons/shields/armor), `props.py` (`LootChestVisual`), `_common.py` (`_CompactHumanoidVisual`, UI helpers), and `__init__.py` (`MONSTER_VISUAL_BUILDERS`).
- For >800-line family files (`humanoids.py`, `beasts.py`, `undead.py`, `fiends.py`), locate the target class with `Select-String -Path assets\monsters\visuals\*.py -Pattern 'class <Name>Visual'` and read only the needed slice.

## Creating a New Monster
1. **Species Class (`assets/monsters/<species_id>.py`):**
   - Subclass one of the 1-level taxonomy bases in `assets/monsters/base.py`: `Undead`, `Beast`, `Humanoid`, `Fiend`, `Ooze`, `Aquatic`, `Critter`, or `Mercenary` (`assets/monsters/mercenary.py`).
   - Accept the standard constructor signature so `spawn_monster(...)` and `wiki/export.py` can instantiate it:
     `(self, monster_id: str, x: float, z: float, y: float = 0.0, temperament: str = "aggressive", facing_deg: float = 0.0, seed: int = 0)`.
   - Define required properties `species_id` (`snake_case`), `name`, and `max_hp`, plus optional stats (`move_speed`, `wander_speed`, `sight_range`, `leash_range`, `attack_range`, `attack_damage`, `collision_radius`) and class traits (`family`, `indoor_allowed`, `aquatic`, `can_cast_magic`, `never_engages`, `native_biomes`).
2. **Registry (`assets/monsters/__init__.py`):**
   - Import the class, register `"<species_id>": <ClassName>` in `MONSTER_TYPES`, and add `<ClassName>` to `__all__`.
3. **3D Rig (`assets/monsters/visuals/<family>.py` & `__init__.py`):**
   - Implement `<ClassName>Visual` in the matching family module (`undead.py`, `beasts.py`, `humanoids.py`, `fiends.py`, `oozes.py`, `aquatic.py`, `critters.py`, or `mercenaries.py`).
   - Re-export `<ClassName>Visual` and register `"<species_id>": <ClassName>Visual` in `MONSTER_VISUAL_BUILDERS` inside `assets/monsters/visuals/__init__.py`.
   - Enforce zero Z-fighting (`>= 0.006u` face separation on overlapping colored boxes; `>= +0.012u` on headgear/hair over forehead; arm pivots outside torso half-width — follow the full 3D model checklist & coplanar verification test in [add-game-content](../add-game-content/SKILL.md)).
4. **Spawning:**
   - **Overworld:** Add spawns in `WorldData._populate_world()` (`world/overworld_data.py`) and set `native_biomes = ("<biome_id>",)` on the class.
   - **Dungeons:** Wire into theme room rosters in `world/tomb_dungeon.py` (ensure `indoor_allowed = True` if subclassing `Beast`/`Critter`).

## Modifying an Existing Monster & Key Invariants
- **`Monster.alive` is read-only (`self.hp > 0`).** To kill/despawn, set `m.hp = 0` and `m.removed = True` — never assign `m.alive = False`.
- **Player Allies (`is_player_ally = True`):** Friendly summons and hired mercenaries share the active monster list. Ensure they remain excluded from player melee/projectile/nova/hazard damage (`assets/combat/controller.py`) and tomb room clear barriers (`TombRoomSpec.remaining_combat_monsters` in `world/tomb_dungeon.py`).
- **AI Helpers (`assets/monsters/base.py`):** Staff-wielding casters use `is_magic_exhausted()` for melee fallback; fleeing/kiting foes use `step_flee_with_corner_guard()` to prevent corner-pin oscillation; physical non-spell projectiles use `try_ranged_attack()`.
- **Spell Links:** If adding/removing spells from a monster, update the spell's `casters` (or `target_monsters`) tuple in `assets/magic/spells.py` so Explorer's Guide showcases stay accurate.

## Verification
1. Rebuild Wiki bestiary & palette data:
   ```powershell
   cd c:\Users\sysop\.gemini\antigravity-ide\mesa-adventure; .venv\Scripts\python.exe -m wiki.export
   ```
2. Add/update unit tests in `tests/test_monsters_companions.py` and run targeted checks:
   ```powershell
   cd c:\Users\sysop\.gemini\antigravity-ide\mesa-adventure
   .venv\Scripts\python.exe -m unittest -q -f -b tests/test_monsters_companions.py
   .venv\Scripts\python.exe -m unittest -q -f -b -k undefined_names tests/test_living_world_tooling.py
   ```
   *(If modifying existing spawn counts, check `Select-String -Path tests\*.py -Pattern '<species_id>'`.)*
