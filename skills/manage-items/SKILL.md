---
name: manage-items
description: >-
  Checklist and codebase guide for creating or modifying items, weapons, magic
  staves, armor, trinkets, consumables, profession tools, rarity/affix rolls,
  vendor stock, and item count tests in mesa-adventure.
---

# Creating or Modifying Items & Equipment (`mesa-adventure`)

Use this skill whenever adding or modifying weapons (swords, daggers, axes, staves, shields), armor, trinkets, consumables, profession tools, procedural rolls, or Grand Merchant Faire stock. For deep architectural reference, read `../mesa-adventure-docs/08-items-randomization-and-economy.md` and `03-weapons-spells-and-combat.md`.

## Context Conservation & Naming Invariant
- Search large files (`ui/inventory_ui.py`, `assets/combat/visuals.py`, `wiki/export.py`, `tests/test_items_economy.py`) with `Select-String` before reading slices (`assets/monsters/visuals/equipment.py` is compact at ~307 lines).
- **No Real-World Geography:** Never put real-world country, state, or nationality names in item names or descriptions (enforced by `test_magic_and_renowned_item_rolls_pricing_and_no_real_countries` in `tests/test_items_economy.py`).

## Creating or Modifying an Item
1. **Catalog & Roll Definition (`assets/items/`):**
   - **Common Weapons / Tools / Consumables:** Subclass `SwordItem`, `DaggerItem`, `AxeItem`, `StaffItem`, `PotionItem`, or `ProfessionItem` in `assets/items/catalog.py`. Spec-driven swords, maces, and shields live in `sword_catalog.py`, `mace_catalog.py`, and `shield_catalog.py`.
   - **Common Armor (`head` | `chest` | `legs` | `hands` | `feet` × `cloth` | `leather` | `chain` | `plate`):** Update `ARMOR_SPECS` / `ARMOR_CATALOG` in `assets/items/armor_catalog.py` (or `handfoot_catalog.py` for hands/feet).
   - **Common Trinkets (`neck` | `ring` | `charm`):** Update `TRINKET_SPECS` / `TRINKET_CATALOG` in `assets/items/trinket_catalog.py`.
   - **Magic / Renowned / Sacred Gear:** Define in `assets/items/magic_catalog.py` (`MAGIC_ARMOR_CATALOG`, `MAGIC_STAFF_CATALOG`, `MAGIC_TRINKET_CATALOG`, `MAGIC_SWORD_CATALOG`, `MAGIC_ITEM_CATALOG`) using `StatRollSpec` and `SpellPoolEntry` (`assets/items/rolls.py`).
   - Register in `ITEM_CATALOG` (`assets/items/catalog.py`), ensure `make_inventory_item(item_id, rng=...)` constructs it cleanly, and export public classes/catalogs in `assets/items/__init__.py`.
2. **Weapon Combat Specs & Character Stats (if applicable):**
   - For equippable weapons/staves, register combat stats (`min_damage`, `max_damage`, `reach`, `cooldown`, `knockback`, `two_handed`) in `assets/weapons/base.py` (`WEAPON_CATALOG` / `_SWORD_COMBAT_SPECS` / `_STAFF_COMBAT_SPECS`). Remember 2H weapons enforce mutual exclusion with shields, and 0-charge Magic Staves fall back to physical melee swings.
   - If adding a new innate perk text format on gear, verify `_apply_innate_item_stats()` in `core/stats.py`.
3. **2D Icons, 3D Viewmodels, Vendor Stock & Wiki 3D Model:**
   - **2D Inventory Icon:** Add/check `icon_key` in `_build_item_icon` (`ui/inventory_ui.py`).
   - **3D Held Mesh (Weapons/Staves/Shields):** Add `elif weapon_id == "<id>":` in `assets/combat/visuals.py` (player viewmodel) and `assets/monsters/visuals/equipment.py` (`build_held_weapon_parts` / `is_staff_weapon_id` / `is_dual_wield_weapon_id` for mercenary/NPC held meshes).
   - **3D Wiki Model (Mandatory):** Verify `_build_item_3d_model` in `wiki/export.py` (around L1784) builds a **single connected** 3D mesh for the item (`test_all_item_3d_models_are_connected` fails on floating/disconnected parts!).
   - **Vendor Stock (Optional):** Vendor shelves are profile-driven via `VendorProfile` / `VENDOR_PROFILES` in `assets/npcs/vendors.py` (resolved by `get_merchant_stock(shop_id)` in `ui/merchant_shop_ui.py`; `get_merchant_pool` is the full-category list for wiki/tests).
   - **Pricing:** set only the RAW `value_copper` / `base_copper` (Common gear sketches ~10-255). `core/economy.py` scales it (x6 gear, x2.5 stackables, then rarity premium for Magic+) and vendors apply buy markup / sell ratio; never hand-multiply prices, never call `item.value_copper` for a shop price (use `vendor_buy_unit_price` / `vendor_sell_unit_price`). Historic items with weak stats just get a high raw base. Keep the rarity ladder ordering (`test_economy_value_ladder_vendor_spread_and_services`).
4. **Update Pinned Catalog & Stock Count Assertions (`tests/test_items_economy.py` & `tests/test_combat_spells.py`):**
   Locate all affected pinned count assertions with:
   ```powershell
   cd c:\Users\sysop\.gemini\antigravity-ide\mesa-adventure
   Select-String -Path tests\test_*.py -Pattern 'ITEM_CATALOG|ARMOR_CATALOG|TRINKET_CATALOG|get_merchant_stock|wiki_data\["items"\]|stock_ids|armor_wiki|trinket_wiki'
   ```
   Update only the counts impacted by your addition.

## Verification
1. Rebuild `wiki/data.json`:
   ```powershell
   cd c:\Users\sysop\.gemini\antigravity-ide\mesa-adventure; .venv\Scripts\python.exe -m wiki.export
   ```
2. Run the items/economy suite and undefined-name check:
   ```powershell
   cd c:\Users\sysop\.gemini\antigravity-ide\mesa-adventure
   .venv\Scripts\python.exe -m unittest -q -f -b tests/test_items_economy.py
   .venv\Scripts\python.exe -m unittest -q -f -b -k undefined_names tests/test_living_world_tooling.py
   ```
