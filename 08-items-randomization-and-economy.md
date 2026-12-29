# 08 — Items, Randomization, Character Stats & Economy

This chapter documents the RPG item taxonomy (`assets/items/`), Diablo II-inspired doubly-random stat/affix/spell rolling (`assets/items/rolls.py`), the 4-stat character sheet (`core/stats.py`), Grand Merchant Faire bartering (`ui/merchant_shop_ui.py`), and 3D tomb-chest floor loot.

---

## 1. Item Taxonomy & 441-Item Catalog

All items inherit from `Item` (`assets/items/base.py`) and are aggregated into `ITEM_CATALOG` (`assets/items/catalog.py`):

```mermaid
classDiagram
    class Item {
        <<abstract>>
        +item_id: str
        +name: str
        +category: str
        +subtype: str
        +rarity: ItemRarity
        +value_copper: int
        +stats: dict[str, str]
        +stackable: bool
    }
    class WeaponItem {
        +damage_min: int
        +damage_max: int
        +two_handed: bool
        +spell_id: str
        +max_charges: int
    }
    class ArmorItem {
        +equip_slot: str  %% head | chest | legs | hands | feet
        +armor_class: str %% cloth | leather | chain | plate
        +armor_rating: int
    }
    class TrinketItem {
        +equip_slot: str  %% neck | ring | charm
        +spell_id: str
        +max_charges: int
    }
    class ConsumableItem {
        +stackable = True
        +heal_hp: int
        +liquid_rgb: tuple
        +stopper_rgb: tuple
    }
    class ProfessionToolItem {
        +profession: str  %% fishing | mining
    }

    Item <|-- WeaponItem
    Item <|-- ArmorItem
    Item <|-- TrinketItem
    Item <|-- ConsumableItem
    Item <|-- ProfessionToolItem
```

### Live Catalog Breakdown (`441` `ITEM_CATALOG` items / `1390` `all_items_catalog()` total)
| Module | Contents | Count |
| :--- | :--- | :---: |
| `assets/items/catalog.py` | Historical 1H/2H Swords (Short Sword, Estoc, Falchion, Tulwar, Shamshir, Longsword, Claymore, Zweihander), Tundra Gothic Axe, **Paired Finesse Daggers** (`TwinDaggersItem` + Renowned `Whispersteel Twin Dirks` & Sacred `Eclipse-Fang Twin Daggers`), **1H Crossbows & Slingshot + 50-round Ammo bundles** (`ExplorerCrossbowItem`, Renowned `Gilded Windlass Crossbow`, Sacred `Catacomb Siege Arbalest`, `HedgerowSlingshotItem`, `CrossbowBoltsItem`, `SlingshotPelletsItem`), Simple Wooden Staff, Cantor's Apprentice Stave, Profession Tools (Pickaxe, Fishing Rod), `FragmentOfDeadStarItem` | 23 |
| `assets/items/shield_catalog.py` | **22 medieval shields** across Common/Magic/Renowned/Sacred incl. signature Forestman's Shield & 2 Sacred endgame bulwarks (`Item > Armor > Shield`; off-hand armor, not weapons); 5 vendor-stocked by Toren | 22 |
| `assets/items/sword_catalog.py` | 30 spec-driven swords from medieval forms (10 Common, 10 Magic, 6 Renowned, 4 Sacred); each pins level + stat requirements (`CatalogSwordItem.requirements`) and a parametric `SwordVisual` (icon, held mesh and Wiki diorama are generated, no per-sword art). Common + Magic are vendor-sold; Renowned/Sacred are drop-only. A minority can roll an **elemental edge** (see below) | 30 |
| `assets/items/mace_catalog.py` | **32 maces** (Common/Magic/Renowned/Sacred) from 17 historical forms + 2 Sacred clerical/bastion relics; 12 vendor-eligible (Garrick stocks 5 at a time); magic+ maces roll **beneficial or holy** (Holy Bolts, Smite) spell charges | 32 |
| `assets/items/armor_catalog.py` | 85 foundational Common medieval armor pieces across 8 categories (Caster/Leather/Fighter × Head/Chest/Legs) plus the 5-piece **Vermilion Knight Regalia** set (PR #512) | 85 |
| `assets/items/trinket_catalog.py` | 10 necklaces + 10 charms inspired by historical amulets | 20 |
| `assets/items/pet_catalog.py` | **6 cosmetic familiar charms** (`PetCharmItem`, `subtype="pet"`): two Common vendor charms, Truffle Piglet Figurine (60c) and Pocket Dragonling Scale (220c). Click-to-summon, never equipped (`equip_slot_key` returns `None`, so they never take a charm slot, roll affixes or sockets). Merchant Vespera keeps both on the shelf (`always=`); Quill Marrowmere's `subtypes` include `"pet"`; the Cinderstead Fence can roll them. The third, the **Azure Whelp Scale** (Sacred as prestige only: no affix or socket rolls), is `drop_only` and lives in `DROP_ONLY_PET_CATALOG`, outside `ITEM_CATALOG` (in `all_items_catalog()`, so `get_item` resolves it). Its only sources are a kill drop (`core.pets.roll_familiar_drop`, 1 in `FAMILIAR_DROP_ODDS = 2000` XP-awarding kills, never chests) and a rare Auction House listing (`AuctionHouse._maybe_list_familiar`, 1 in `FAMILIAR_LIST_ODDS = 400` per hour, one at a time, buyout 1.5x value). It never becomes a ledger treasure, reaches the Fence or a vendor's finds. Three **rare vendor familiars** (`PetSpec.vendor_odds > 0`, `RARE_PET_CATALOG`, also outside `ITEM_CATALOG`): Snowbell Charm (1 in 8), Inkfeather Quill (1 in 10) and Wyrdstone Sliver (1 in 25, Sacred). Behaviour lives in `core/pets.py` (chapter 02) | 2 vendor + 1 drop-only + 3 rare vendor |
| `assets/items/magic_catalog.py` | **107 Magic, Renowned & Sacred items** (`59` Magic + `34` Renowned + `14` Sacred, spanning up to `L80`): **38 magic staves** (incl. 25 wands/distaves/divining & blasting rods + Tier V–VIII Renowned/Sacred staves), **50 magic/renowned/sacred armors** (incl. 4 Bard-themed leather pieces: *Feathered Minstrel Cap*, *Troubadour's Brigandine*, *Merry Outlaw's Hose*, *Silver-Tongued Doublet*), **16 magic/renowned/sacred trinkets** (incl. 5 Bard-only **Musical Instruments** — *Traveler's Lyre*, *Woodland Panpipes*, *Minstrel's Lute*, *Silver-Strung Cittern*, *Gilded Court Harp* — occupying the `trinket:charm` slot, rolling Song spells exclusively, and sold sparingly at Merchant Vespera with a 1-per-rotation cap), and **3 Arcane Edge swords** (vendor-sold Magic & Tier V–VI Renowned Masterwork gold sinks; Sacred relics are drop & Auction House exclusive) | 107 |
| `assets/items/cooking_items.py` | 222 ingredient/dish items (including plain and shiny pond hybrids) (`cooking_item_catalog()`) merged lazily into `all_items_catalog()` (`get_item()`); deliberately **excluded** from `ITEM_CATALOG` so vendor/loot pools and pinned counts are unaffected | *(lazy: 210)* |
| `assets/items/alchemy_items.py` | 308 reagent/potion items (`alchemy_item_catalog()`; `pot_*`, `rg_*`) merged lazily into `all_items_catalog()`; excluded from `ITEM_CATALOG`. Vendor reagents (`VENDOR_REAGENT_IDS`) are appended to apothecary stock; the three essences are never sold | *(lazy: 308)* |
| `assets/items/forgecraft_items.py` | 94 stashable minerals & forged consumables (`forgecraft_item_catalog()`; `min_*`, `forge_*`) merged lazily into `all_items_catalog()`; excluded from `ITEM_CATALOG` | *(lazy: 94)* |
| `assets/items/spell_pages.py` | 90 Spell Pages (`SpellPageItem`, `page_<spell_id>`, raw value 20 / 45 / 90 / 180c by rank), merged lazily into `all_items_catalog()`; disenchant-only, never in shops, chests or loot | *(lazy: 90)* |
| `assets/items/card_items.py` | **200 Bestiary Cards** (`MonsterCardItem`, `card_<species_id>` & `card_<species_id>_holo` for every monster species except `LootChest`, plus the Dwarven Miner, who is now a townsperson (`_NPC_CARDS` in `core/card_catalog.py`: traded and won, never dropped); Holographic editions worth `25×` base trade value, scaled by live `CardMarket` demand), merged lazily into `all_items_catalog()`; excluded from `ITEM_CATALOG` and general vendor shelves, withdrawn from the `[Y]` Card Binder (`Move a copy to Inventory`) for Explorer Trade / Auction House / sell-back, double-click in pack to bind | *(lazy: 200)* |
| `assets/items/hide_items.py` | 3 animal hides (`HideItem`, `hide_small_pelt` / `hide_wolf_pelt` / `hide_bear`, `category="material"`, `subtype="hide"`, raw value 16 / 40 / 60c), merged lazily into `all_items_catalog()`; from beast kills, leather salvage, supply runs and explorer barter, never in shops or chests | *(lazy: 3)* |
| `assets/items/wood_items.py` | 3 cut timber items (`WoodItem`, `wood_pine` / `wood_oak` / `wood_ironwood`, `category="material"`, `subtype="wood"`, raw value 16 / 36 / 58c), merged lazily into `all_items_catalog()`; from raider drops, wooden gear salvage (bows/crossbows/slings/staves/wands), supply runs and woodcutter explorer barter, never in shops or chests | *(lazy: 3)* |
| `assets/items/quest_items.py` | 17 story quest items (`QuestItem`, `quest_*`, `category="quest"`, no coin value), Orlan's Southern Chart (`quest_sea_chart`, chapter 09) and the **Charm of the Last Light** quest reward (Renowned charm, never vendor-sold), merged lazily into `all_items_catalog()`; never in shops, chests or loot (chapter 04) | *(lazy: 19)* |
| `assets/items/handfoot_catalog.py` | **56 hands/feet armor pieces** (28 gloves + 28 boots; per slot 16 Common, 6 Magic, 3 Renowned, 3 Sacred across Caster/Leather/Fighter) as `ArmorSpec`/`MagicArmorSpec` data with pinned icon variant + RGB tint | 56 |
| **`ITEM_CATALOG` total** (`all_items_catalog()` = **`1390`**) | | **441** |

> **Icon variants:** armor class/slot, staves, necklaces and charms each pick one of 20 2D icon variants from a stable hash of the item id (`core/icon_variants.py`). Items may instead **pin** a variant and carry an RGB tint: `with_icon_pinned_variant(icon_key, variant, tint)` emits `<base>@<n>!<rrggbb><rrggbb>` (primary + accent, 12 hex digits; `split_icon_tint()` / `split_icon_variant()` parse it). The hands/feet catalog uses this (`icon_variant = 1 + (idx*7+2) % 19`, `icon_tint = (primary_rgb, accent_rgb)`) so 50 items get distinct 2D art from the 20 `armor_<class>_<hands|feet>` silhouettes.

> **Hands / Feet armor:** `armor:hands` and `armor:feet` join head/chest/legs as paper-doll slots (`core/inventory.py` `ARMOR_SLOT_NAMES`; `equip_slot_key` accepts Slot stat `hands`/`feet` or subtype keywords glove/gauntlet/mitt and boot/sabaton/shoe/sandal/slipper). Subtypes are `caster_gloves|caster_boots|leather_gloves|leather_boots|fighter_gauntlets|fighter_sabatons`; requirements derive from the class keyword (magic/dexterity/strength). They are `category == "armor"` entries in `ITEM_CATALOG`, so loot, vendors, `core/market.py`, `core/item_market.py`, stat/affix rolls and tattooed affixes need no extra wiring. Balance numbers (armor, price, stat ranges) are first-pass values scaled from leg armor.

> **Shared 3D Item & Weapon Builders (`assets/items/item_models_3d.py`, PR #473):** Engine-agnostic `PartEmitter` builders (`emit_bow_3d`, `emit_dagger_3d`, `emit_arcane_focus_3d`, `emit_profession_tool_3d`, `emit_trinket_3d`, `emit_gem_3d`, `emit_familiar_for_wiki`) emit single-component connected primitive trees with `>= 0.010u` coplanar face separation for both in-game rigs (`orientation="held"`, extending `+Z` from grip in `assets/monsters/visuals/equipment.py`) and the 3D Explorer's Guide (`orientation="wiki"`, standing upright along `+Y` in `wiki/export.py`).

### `ItemRarity` Tiers
| Tier | Enum | Color RGB | Roll Behavior |
| :--- | :--- | :--- | :--- |
| **Common** | `ItemRarity.COMMON` | `(226, 232, 240)` | Deterministic base stats & fixed `value_copper` (raw × 6 gear / × 2.5 commodity) |
| **Magic** | `ItemRarity.MAGIC` | `(96, 178, 255)` | 1 random core-stat affix (`+N Stat`), optional spell pool roll, band `0.85×–1.45×`, rarity premium `×2.5` |
| **Renowned** | `ItemRarity.RENOWNED` | `(186, 112, 255)` | 3–5 distinct affixes (core stats + secondary affixes), band `1.15×–1.85×`, rarity premium `×4` |
| **Sacred** | `ItemRarity.SACRED` | `(248, 198, 66)` | 4–7 distinct affixes, band `1.40×–2.30×`, rarity premium `×7` |

Inventory and Merchant slots outline each item with its `ItemRarity` color and display concise `+N Stat` affix labels in hover tooltips.

---

## 2. Procedural Affix & Spell Randomization (`assets/items/rolls.py`)

When `make_inventory_item(item_id, rng=...)` creates an `InventoryItem` instance, non-Common items run through `assets/items/rolls.py`:

1. **`StatRollSpec(label, min_val, max_val, fmt="+{v}", unit_copper=8)`**:
   - `roll_stat_specs()` rolls each range independently, computes normalized quality `quality_01 ∈ [0.0, 1.0]`, and accumulates per-point `extra_copper`.
2. **Doubly-Random Tattooed Affixes**:
   - **Core Stat Pool (`_CORE_STAT_POOL`)**: `Strength`, `Dexterity`, `Magic`, `Vitality`.
   - **Secondary Affix Pool (`_EXTRA_AFFIX_POOL`)**: `Fire Resistance`, `Water Resistance`, `Shadow Resistance` (internal keys remain `fire_ward` etc. so saves and market state keep working), `Coin Find %`, `Charge Refresh %`.
   - Item tooltips carry no flavor-only attributes; older saves drop `Trait` / `Tradition` and unread perks, shrink old speed and utility numbers, and rename gear wards on load (`InventoryItem.from_dict`, `stat_rev`).
   - `Magic` items roll 1 distinct core-stat affix; `Renowned` roll 3–5; `Sacred` roll 4–7.
3. **Weighted Spell Pool Rolling (`SpellPoolEntry`)**:
   - Magic Staves and enchanted Trinkets may roll an active spell from weighted `SPELL_CATALOG` pools (`pick_weighted_spell()`), with `Archmage` spells weighted exceedingly rare and carrying high `value_bonus_copper`. `THEMED_SPELLS` appends lore-matched elemental and support spells to 36 staff/wand specs; maces can roll the new heals, barriers, Stoneskin and holy wards.
   - Charges are cast with **Ctrl+LMB** (equipped staffs, wands and maces) or **right-click** in the pack or equipment (spell-charged trinkets); when a Magic Staff reaches `0` charges, it seamlessly falls back to a physical melee striking weapon until recharged at **Cantor Orin** or via passive charge refresh.
4. **Dynamic Appraisal (`compute_rolled_value_copper` → `core.economy.rolled_item_value`)**:
   - `value = (base_copper × band(quality_01 ^ 1.5) + extra_copper) × 6 × rarity premium`. `base_copper` is the item's RAW catalog value and `extra_copper` the legacy-scale worth of rolled stat points/charges/damage, so each point is worth more on rarer tiers and strong rolls are priced convexly. Details in §5.
5. **Rare Random Gem Sockets & Socketable Gems (`assets/items/rolls.py`, `assets/items/gem_catalog.py`, PR #418)**:
   - `maybe_roll_sockets()` rarely rolls **1, 2, or 3 gem sockets** (`SOCKET_ROLL_CHANCE`: Common 6%, Magic 12%, Renowned 18%, Sacred 24%; counts weighted 1: 55%, 2: 32%, 3: 13%) strictly on **chests, helmets, pants, weapons, and shields** (`SOCKETABLE_SLOT_KEYS` — never charms/trinkets or hands/feet).
   - **8 Socketable Gems (`GEM_CATALOG`):** `gem_ember_ruby`, `gem_frost_sapphire`, `gem_venom_emerald`, `gem_gilded_topaz`, `gem_ward_diamond`, `gem_astral_amethyst`, `gem_blood_garnet`, and `gem_wyrdstone` (**Cut Wyrdstone**, faceted from Cinderstead's `wyrdstone` veins). Gems provide modest, latent bonuses (small stat/resistance/armor/coin-find/focus bumps) folded into `compute_character_stats()`, drop rarely from monsters (`spawn_monster_item_drop`), and can be faceted in Forgecraft using mined minerals + Alchemy's **Lapidary Flux**.
   - **UI Differentiation:** Socketed items render **1–3 vertical diamond pips along the left edge** of every 2D slot icon (`_attach_socket_pips` in `ui/inventory_ui.py` at `x = -0.032`, `y = +0.011 / -0.004 / -0.019`, clear of merchant prices, stack counts, and corner badges): dark hollows for empty sockets, gem-tinted diamonds when filled. Dragging a gem onto a socketed item in the backpack sockets it directly.
6. **Item Sets & Forestman's Greenwood Attire (`core/item_sets.py`, PR #418)**:
   - Items declaring `set_id` (e.g., `"forestman"`) count toward progressive piece thresholds via `active_set_bonuses(inventory)` and fold directly into `CharacterStats` (including `coin_find_pct`, which scales `_spawn_coin_burst` coin drops in `CombatController`).
   - **Forestman's Greenwood Attire (6 pieces):** `forestmans_shield`, `forestmans_longbow`, `forestmans_hood`, `forestmans_jerkin`, `forestmans_breeches`, and `forestmans_boots` (dropped by `forestman` enemies and stocked across specialty/weapon vendors), granting cumulative 2/3/4/5-piece bonuses centered on **Coin Find** (`+10%` → `+83%` listed, applied up to the 60% cap), Dexterity, Stride, Swiftness, All Resistances, and Regen.
7. **Ranged & Finesse Catalog Expansion (`assets/items/ranged_dagger_catalog.py`, PR #418)**:
   - Added 14 new **caster legs** (8 Common + 6 Magic/Renowned/Sacred; 15 total), 9 **daggers** (12 total), 10 **two-handed bows** (`BowItem`, firing `arrows`), and **15 elemental/tactical ranged ammo tiers** (`steel_broadhead_arrows`, `barbed_bolts`, `iron_shot_pellets`, `silvered_*` with Undead bonus damage, `ember_*`, `frost_arrows` with slow chance, `venom_arrows` with poison chance, `voltaic_bolts`, and `sunstone_*` with armor pierce) sold by vendors and progressively craftable in Forgecraft.

---

## 3. 4-Stat Character System (`core/stats.py`)

`mesa-adventure` uses a **gear-, buff- and level-driven 4-stat system** (`CharacterStats`). Character level (1–99, chapter 04) grants one **unspent stat point** per level, spent permanently on any stat in the Character window (`PlayerProfile.allocated_stats`, folded in by `compute_character_stats(..., allocated_stats)`). All four core stats start at `BASE_STAT_VALUE = 10` (`BASE_MAX_HP = 20`) and are recomputed dynamically from equipped gear (including innate signature perks parsed by `_apply_innate_item_stats()`) plus active `PlayerEffectManager` buffs/debuffs:

| Stat | Short | Gameplay Effects |
| :--- | :---: | :--- |
| **Strength** | `STR` | Gear/buff STR: `+1` melee damage per `+3` above 10 (`-1` per `-4` below); spent points add `ALLOC_DAMAGE` melee damage (3.1); knockback multiplier `1.0 + delta * 0.03` (`[0.75, 1.45]`). |
| **Dexterity** | `DEX` | **Shield block chance** `0.25 + 0.03·delta` (`[0.10, 0.85]`, `core/blocking.block_chance`); **finesse melee scaling** (`finesse_damage_bonus = max(melee_damage_bonus, ranged_damage_bonus)` on paired daggers, rapiers, estoc, seax, shamshir, PR #416); gear/buff move speed `1.0 + delta * 0.001` (`DEX_MOVE_SPEED_PER_POINT`; `[0.75, 1.20]`, `MOVE_SPEED_CAP`); attack cooldown `1.0 - delta * 0.0025` (`DEX_COOLDOWN_PER_POINT`; `[0.75, 1.25]`, `COOLDOWN_FLOOR`); spent points add `ALLOC_DAMAGE` ranged/finesse damage and `ALLOC_ATTACK_SPEED` cooldown reduction; glancing dodge chance `delta * 1.2%` (up to `25%`, shaving `glancing_dodge_reduction(dmg) = max(1, round(0.30·dmg) + max(0, delta // 12))`). |
| **Magic** | `MAG` | Gear/buff MAG: `+1` staff spell damage per `+3` above 10 (+ Spell Focus, see 3.0), spent points add `ALLOC_DAMAGE` spell damage and `ALLOC_CHARGE_REFRESH` recharge speed; passive charge refresh `1.0 + delta * 0.03` (`[0.70, 2.20]`); flat resist against every non-physical hit `delta // 6` (+ All Resistances). |
| **Vitality** | `VIT` | `Max HP = max(10, 20 + gear/buff VIT delta + ALLOC_MAX_HP(spent) + bonus_max_hp)`; spent points add move speed only past `MOVE_SPEED_VIT_THRESHOLD` (40) via `ALLOC_MOVE_SPEED`; regen speed multiplier `1.0 + delta * 0.025` (`[0.75, 2.00]`). |

### 3.0 Resistances & Capped Utility Bonuses

- **Elemental resistance:** `Fire` / `Water` / `Shadow Resistance` removes 1 damage per point from hits of that `damage_type` only (`CharacterStats.resist_against`). `All Resistances` and the Magic bonus apply to every non-physical hit. A hit always does at least 1 before ward *spells*, which stay percentage-based and element-specific. Mercenary gear resistances are not applied to mercenary damage.
- **Spell Focus** (and `Ward Potency`) is a rating, not a percentage: `+1` spell damage per full 15 (`SPELL_FOCUS_PCT_PER_DAMAGE`), at most `+8`. It does not affect healing.
- **Coin Find / Charge Refresh:** listed percentages apply in full, each capped at 60%. Coin Find scales monster and chest coin drops; Charge Refresh is player-only.
- **Speed grows very slowly (PR #477):** `Stride` / `Swiftness` / `Quick-Cast` rolls are small and both totals are capped (3.). Keep new speed bonuses in the 1–5% range.
- **No dead attributes:** an item stat must be read by `core/stats.py` or combat, or be a plain description; `Poise`, `Block Stability`, `Arcane Sight` and similar unread perks were removed.
- Effect objects take fractions (`0.10` = 10%); Forgecraft recipes declare whole percents and `ForgeItem.build_effect` divides by 100.

### 3.1 Level-Up Point Scaling (`alloc_curve`)

Spent stat points (max 98 at level 99) are **not** worth a flat `+1` stat. Each one follows a concave curve `ceiling * (1 - exp(-n / k))` (`alloc_curve(points, (ceiling, k))`), so early points count slightly more, later ones less, and every effect has a hard ceiling well below what gear and buffs can add. Gear/buff stat points keep the flat per-point formulas above and stack on top; `CharacterStats` splits them via `allocated_bonuses`. Only the mapped stat benefits: DEX points no longer add move speed/dodge, STR points no longer add knockback, and VIT points no longer add regen speed.

| Stat spent | Effect (constant `(ceiling, k)`) | 10 pts | 30 pts | 98 pts |
| :--- | :--- | :---: | :---: | :---: |
| **STR** | melee damage (`ALLOC_DAMAGE` `(12, 60)`) | +2 | +5 | +10 |
| **DEX** | ranged damage (`ALLOC_DAMAGE`) | +2 | +5 | +10 |
| **DEX** | attack cooldown (`ALLOC_ATTACK_SPEED` `(0.06, 55)`) | -1% | -3% | -5% |
| **VIT** | max HP (`ALLOC_MAX_HP` `(120, 100)`) | +11 | +31 | +75 |
| **VIT** | move speed (`ALLOC_MOVE_SPEED` `(0.06, 60)`, only points above 40) | 0% | 0% | +3.7% |
| **MAG** | spell damage (`ALLOC_DAMAGE`) | +2 | +5 | +10 |
| **MAG** | staff charge refresh (`ALLOC_CHARGE_REFRESH` `(0.20, 55)`) | +3% | +9% | +17% |

Values are for all points in one stat. Locked in by `test_allocated_stat_points_scale_gradually_and_map_to_spec` (`tests/test_items_economy.py`).

> **Physical `Armor` Mitigation (`CharacterStats.armor_rating`, PR #416):** `_apply_innate_item_stats()` sums `Armor: +X Physical` across all equipped `armor` pieces (all 5 armor slots) `shield`/`offhand` pieces and weapons (mace `Armor +N`) into `CharacterStats.armor_rating`, which feeds `physical_armor_mitigation(dmg_in) = round(dmg_in * (armor_rating / (armor_rating + 40.0)) * 0.35)` (never reducing a hit below `1`) in `CombatController._apply_player_damage`.

### Item Level & Stat Requirements (`core/item_requirements.py`)
Requirements are **derived** from an `InventoryItem` (never stored → no save migration) by `get_item_requirements(item) -> ItemRequirements(level, strength, dexterity, magic, vitality)`; `EXPLICIT_REQUIREMENTS` pins signature items (Zweihander L5/15 STR, Estoc L3/13 DEX, Tundra Gothic Axe L4/12 STR, Twin Daggers L2/12 DEX, ...), and spec-driven Tier V–VIII items pin `(req_level, req_stats)` directly on `.requirements` (`CatalogSwordItem`, `MagicArmorItem`, `MagicStaffItem`, `MagicTrinketItem`, `CatalogShieldItem`, `CatalogMaceItem`, `RolledDaggerPairItem`, `RolledCrossbowItem`).
- **Level:** rarity floor Common 1–5 / Magic 5+ / Renowned 10+ (Masterworks `L32–L48`) / Sacred 20+ (Endgame Relics `L56–L80` across all 9 equipment slots, PR #416), raised by power (max weapon damage, armor value) and, for staves/maces, the rolled `spell_id` rank (`_MAX_ARMOR_STAT_EXCESS = 56`).
- **Stats:** required total = `10 + excess`, excess ≈ `0.85×level` (weapons) / `0.8×level` (armor, shields). STR: swords/axes/shields/fighter armor; DEX: daggers, estoc, shamshir, crossbows, leather; MAG: staves/wands, caster cloth. Maces need STR + MAG; Arcane Edge swords STR + MAG; two-handers +1 STR. Trinkets need level only; profession tools, consumables and ammo are trivial.
- **Check:** `Inventory.unmet_requirements(item, ignoring=...)` compares against `owner_level_and_stats()` = baseline + allocated points + *other* equipped gear (the gear being swapped out is excluded; temporary buffs never count). Already-equipped gear is never force-unequipped.
- **Display:** `format_item_tooltip_lines(..., owner_inventory=inv)` adds `Requires Level N` / `Requires N Strength` lines (unmet flagged `(!)`); the wiki adds a `Requires` stat row.
- **Tests:** `test_item_level_and_stat_requirements_gate_equipping` (`tests/test_items_economy.py`), `test_mercenary_leveling_stat_points_and_requirements` (`tests/test_monsters_companions.py`).


---

## 4. Grand Merchant Faire, Bartering & Tomb Floor Loot

### Grand Merchant Faire (`FAIRE_CENTER = (62.0, 195.0)`)
Located on the trade road between Crownwatch Village and Dark Forest, the Faire houses **6 specialized vendors** (plus **Captain Vane**, the Mercenary Recruiter, chapter 06):
- **Master Garrick** — Weapons Pavilion (1H/2H swords, 1H crossbow & bolt bundles, 5 rotating maces; 2H weapons enforce mutual exclusion with shields).
- **Toren** — Armor Marquee (Caster, Leather, Fighter across head/chest/legs) and a fixed 5-shield stock (`VENDOR_SHIELD_IDS`).
- **Vespera** — Trinket Pavilion (Necklaces, rings, amulets, charms).
- **Mireille** — Apothecary & Curio Pavilion (Healing Potions & stoppered vessels).
- **Cantor Orin** — Magic Weapons Pavilion (Magic Staves, wands & rods + **Staff Recharge** service).
- **Madame Sybil** — Conical Fortune Teller Tent (animated spherical crystal ball & fortunes).

### Vendor Profiles & Specialty Shops (`assets/npcs/vendors.py`)
Rare familiars (PR #450): a profile with `familiar_pool` (Vespera and Quill) rolls each charm weekly in `rare_familiars_in_stock` (1 in `PetSpec.vendor_odds`, SHA-256 of vendor, item and week because `crc32` is linear across consecutive weeks). A hit replaces a rotating line, so the shelf does not grow.

`VendorProfile` (`VENDOR_PROFILES`, `PROFILE_BY_SHOP`) replaces "a shop sells its whole category" with curated, **weekly rotating** shelves using zero saved state:
- Each vendor declares `categories`, `armor_classes`, `slots`, `subtypes`, `stock_size`, `rotating`, optional `always` IDs, `reagents`, and `taste` selection weights.
- `ui/merchant_shop_ui.get_merchant_stock` derives the shelf via a group-stratified exponential race seeded with `crc32(vendor|item|epoch)` (never `hash()`): core stock stays fixed (`epoch 0`) while `rotating` slots turn over each realm week (`WEEK_DAYS = 7`, `stock_epoch` installed in `main.py` from the calendar). `get_merchant_pool` keeps the legacy full-category list for the wiki and tests.
- **Per-vendor pricing (`core/economy.py`):** `set_active_vendor(vendor_id)` and `set_vendor_factor_provider(provider)` apply each vendor's `markup` and `buy_bias` while their shop window is open. A flip guard clamps `vendor_sell_unit_price` strictly below `vendor_buy_unit_price`.
- **Emergence integration:** Vendors with `craft_rate > 0` auto-join `core.market.CRAFTERS`; vendors with `estate > 0` auto-join `core.item_market.PATRONS` (so they bid at the Auction House and consign won pieces to their shelves via `AuctionHouse.vendor_finds`, max 3 one-off items per vendor, persisted). A vendor's `guild` loyalty eases prices by `-2%` when their guild leads the current Moot (`+2%` in last place). `vendor_remark` feeds `_npc_talk_line`.

| Vendor (`npc_id`) | Location / Zone | Stock / Rotating | Specialty & Role |
| :--- | :--- | :--- | :--- |
| **Garrick** (`merchant_garrick`) | Grand Merchant Faire | 22 / 6 | Weapons & ammo (swords, bows, crossbows, daggers, axes, maces; `bolts`/`pellets` always stocked) |
| **Toren** (`merchant_toren`) | Grand Merchant Faire | 40 / 8 | Mixed plate, hide, cloth armor & shields |
| **Vespera** (`merchant_vespera`) | Grand Merchant Faire | 16 / 5 | Trinkets (amulets, pocket charms & sparse Bardic musical instruments capped at 1 per weekly rotation, and both common familiar charms always stocked, plus the rare familiars on lucky weeks; `markup=1.04`, `buy_bias=1.06`) |
| **Cantor Orin** (`merchant_orin`) | Grand Merchant Faire | 16 / 5 | Staves & focuses + **Staff Recharge** |
| **Mireille** (`merchant_mireille`) | Grand Merchant Faire | All / 0 | Consumables & alchemy reagents |
| **Old Halvar** (`hermit_halvar`) | Alpine Peaks | 8 / 3 | Hardy mountain supplies & reagents (`markup=1.10`) |
| **Odalys** (`crown_tailor_odalys`) | Crownwatch (`shop_tailor`) | 26 / 6 | Caster armor (robes, cowls, mitts, slippers; `estate=210k`, crafts `armor` from herbs) |
| **Hobb** (`crown_tanner_hobb`) | Crownwatch (`shop_tanner`) | 26 / 6 | Leather armor & ranged kit (`estate=190k`, crafts `armor` from herbs+ore) |
| **Ysolde Kask** (`taiga_trapper_ysolde`) | Boreal Taiga (`shop_lodge`) | 18 / 5 | Trapper furs (hands/feet/legs), daggers, rods, pickaxes, balms (`estate=150k`, `markup=0.97`) |
| **Brokk Ironvein** (`dwarven_forgemaster_brokk`) | Dwarven Mountains (`shop_forge`) | 28 / 6 | Fighter plate, shields & maces (`estate=270k`, `markup=1.05`, `buy_bias=1.10`) |
| **Quill Marrowmere** (`wandering_jester_quill`) | Overworld (`JESTER_STOPS`) | 12 / 12 | Weekly-roaming jester selling curios, staves, charms, reagents and, on lucky weeks, rare familiars (`markup=1.18`, `buy_bias=1.12`, `estate=180k`) |

### Side-by-Side Bartering & Ctrl-to-Compare (`ui/merchant_shop_ui.py`, `ui/inventory_ui.py`)
- **Selling:** vendors buy **whole stacks** in one transaction (split stacks first to sell part), at the vendor sell ratio (§5), and trade notices land in chat. Shop tooltips show the vendor buy price; inventory tooltips show fair value.
- Opening any merchant opens `MerchantShopUI` side-by-side with the player's inventory; each merchant carries a tracked **NPC purse** and rotates randomized stock.
- **Ctrl-to-Compare**: While hovering over any unequipped gear item in either `InventoryUI` or `MerchantShopUI`, holding **`Ctrl`** pops a side-by-side **`CURRENTLY EQUIPPED`** comparison tooltip for that exact equipment slot (`Inventory.get_equipped_for_item()`).

### Tomb Chest Floor Loot (`assets/combat/controller.py`, `assets/combat/visuals.py`)
- Breaking a `LootChest` inside any roguelike dungeon arcs physical **3D ground item drops** (`spawn_tomb_chest_items()`) onto the chamber floor.
- Landed drops display a floating **tethered stat callout pane** color-coded by `ItemRarity`, and are picked up with `[F]`.
- **Hide drops (PR #468):** `HIDE_DROPS` (`assets/items/hide_items.py`) maps species to `(hide_id, chance, min, max)`: stoat and squirrel give a Small Pelt half the time, a snow wolf 1-2 Wolf Pelts, bears 2-3 Bear Hides. `spawn_monster_item_drop` rolls it before the `critter` early return. Horses, badgers and hedgehogs give none. `HIDE_SHAPES` holds one flat silhouette per hide, shared by the pack icon (`ui/ingredient_icons.py`, `hide:<id>`) and the ground model (`_build_hide_drop` in `assets/combat/visuals.py`).

---

## 5. Economy & Value Model (`core/economy.py`)

![Item Appraisal & Dynamic Pricing Dataflow](diagrams/architecture/item-pricing-dataflow.svg)

Everything is in copper. `InventoryItem.value_copper` is an item's **fair appraised value**; vendors never trade at exactly that.

| Concept | Rule |
| :--- | :--- |
| **Common appraisal** | `common_item_value(raw)`: raw catalog value × `GEAR_VALUE_SCALE` (6), or × `COMMODITY_VALUE_SCALE` (2.5) for stackables (potions, ammo, ingredients). Applied in `Item.to_inventory_item`. |
| **Rolled appraisal** | `rolled_item_value(base, rarity, quality, extra)` (§2). MAGIC+ items keep the raw base in `to_inventory_item` until their roll recomputes the value, so the scale is never applied twice. |
| **Vendor buy price** | `vendor_buy_unit_price(item)`: value × `GEAR_BUY_MARKUP` 1.25 (gear) / `COMMODITY_BUY_MARKUP` 1.10, rounded up. Bundles (e.g. 50 bolts) multiply by `vendor_bundle_size`. |
| **Vendor sell price** | `vendor_sell_unit_price(item)`: value × `GEAR_SELL_RATIO` 0.35 (gear) / `COMMODITY_SELL_RATIO` 0.50, so buy/sell round trips always lose coin. Potions brewable from shop reagents are further capped by `potion_sell_cap` (0.8x brewing cost, 1.2x for Quintessence), applied after market and vendor factors; caps are computed at neutral prices. |
| **Income** | `INCOME_SCALE` 4 via `scale_income()`: monster coin, quest rewards, pantry payouts. Tavern wagers are `0/20/60/200`. Merchant purses × `NPC_PURSE_SCALE` 4. |
| **Services** | Night's rest `60c`, permanent room `25,000c`, Forestman toll `60c`, mercenaries `2,500c / 2,500c / 3,000c` (`MERCENARY_COST_SCALE` 10 over legacy hire prices), weekly mercenary wages at 10% of the hire fee +5% per level gained (`core/merc_wages.py`, chapter 02 §2.5), staff recharge `staff_recharge_cost_per_charge` (full refill ≈ 5% of stave value, min 4c/charge). |
| **Display** | `catalog_display_value(item)` feeds the wiki: Common exact, rolled tiers at median roll. |

**Price ladder (typical):** Common gear ≈ 100c–1.5k; Magic ≈ 2k–6k; permanent room 25k and mercenaries 2.5k–3k sit between top Common and Renowned (≈ 13k–24k). Renowned/historic pieces that are valuable without big stat rolls should simply carry a high raw `base_copper` (no dedicated lore-premium field exists yet).

**Save migration:** `PlayerProfile.to_dict()` stores `economy_version` (`ECONOMY_VERSION` 2). Older saves are repriced once on load (`migrate_legacy_inventory`: Common items take canonical values, rolled items scale by 6 × rarity premium) and `npc_purses` are multiplied by `NPC_PURSE_SCALE`. Mercenary inventories inside `mercenary_data` are not repriced.

**Tests:** `test_economy_value_ladder_vendor_spread_and_services`, `test_legacy_save_reprices_gear_and_scales_merchant_purses_once` (`tests/test_items_economy.py`).

---

## 5b. Living Market (`core/market.py`)
A background NPC trade simulation layered over the section-5 value model. Zero GPU/entities: `EmergenceManager.tick_game_hours` feeds `MarketSim.tick_hours`, which runs whole in-game-hour steps (a few dozen float ops; sleeping 8h = 8 steps, capped at 72).

![Living Market 100-Day Price Index Baseline](diagrams/emergence/economy-price-index-baseline.svg)

* **Goods (12):** `ore, herbs, fish, hides, wood` (raw; herbs/fish/meals spoil, hides/wood do not) -> `steel, tonics, elixirs, meals` -> `arms, armor, charms`. `good_for_item(item)` maps weapon/ammo -> arms, armor/shield -> armor, trinket -> charms, dish -> meals, alchemy potions and reagents -> elixirs, other consumables -> tonics, ingredients -> fish/herbs, `subtype="hide"` -> hides, `subtype="wood"` -> wood.
* **Actors (no new entities):** `GATHERERS` (explorer handles gather raw goods virtually), `CRAFTERS` (smiths, Garrick, Toren, Vespera, Mireille, Sable, Bramwell, Tomas, baker_marta convert inputs to outputs). Hunters `taiga_tor`, `watch_garrick`, `wyrd_gideon`, `dusty_marisol` and `summit_kofi` gather `hides` (consumed by Hobb and Ysolde); woodcutters `forest_rowan`, `pine_lofi`, `thornwood_maeve` and `ashen_tobias` gather `wood` (consumed by Garrick, Toren and Bramwell). Producers respond to price, the population buys less when goods are dear, so the loop self-corrects. When you add a gatherer, scale the other rates for that good down so its total supply stays the same (`tests/test_market.py` pins the per-good totals).
* **Purses:** Faire merchants' real `TownsfolkNPC.purse` is bound with `bind_purse` (main.py); everyone else uses `NPCMentalState.purse_copper`. Input costs come out of purses (a broke crafter makes less), revenue goes in, purses mean-revert toward their baseline (a merchant you drained restocks over days) and are capped at 2.5x baseline.
* **Raw yield (PR #446, #527):** `RAW_YIELD` (`ore 1.1`, `herbs 1.32`, `fish 1.06`, `hides 1.15`, `wood 1.15`) multiplies the stock each raw gather delivers (purses and ecology draw are unaffected); the two townsfolk smiths were also scaled up (`smith_toren` 2.1 steel/hr, Doran 0.82).
* **Price index:** per good `0.6x-1.9x`, chasing a scarcity target at 15%/hour. `core.economy.set_price_index_provider(market.price_multiplier_for_item)` (installed in `main.py`) multiplies both `vendor_buy_unit_price` and `vendor_sell_unit_price`, so the spread is preserved. With no provider (tests, tools, wiki export) prices are exactly the fair values.
* **Shocks:** `EVENT_CATALOG` (rockslide, rich seam, bumper bloom, blight, fish run, squalls, steel caravan, road bandits, garrison muster, escort order, festival, harvest feast, fever scare, elixir rush, stillroom fire, spirit glut, pelt haul, deep snow, timber windfall, logjam flood) run 10-20 in-game hours, max 2 at once. They go to the chronicle only (`category="trade"`): never a toast, never the 25-event rumor ring.
* **Player participation:** `note_player_trade` (called from `_on_merchant_item_sold/purchased`) adds/removes stock, so dumping loot depresses that good's price.
* **Dialogue (passing mentions only):** `build_emergence_context` adds `#market_rumor#` templates and per-NPC `remark_for` lines (only while a price is >= 8% off); `MarketSim.npc_aside` lets merchants/innkeeper/librarians mention markups, cheap stock, an empty purse or ledger trends when talked to (`main._npc_talk_line`, 35% of the time). Explorer fishing/mining/herb asides use `MMOSimulator._work_line`.
* **Persistence:** `emergence.to_dict()["market"]`; merchant purses ride along in `PlayerProfile.npc_purses`.
* **Item-level Treasure Ledger (`core/item_market.py`):** `EmergenceManager.item_market` layers *item-level* collector tastes on top of the per-good index (`item_factor` = `kind_heat[item_id]` × `family_heat[subtype]` × (1 + mod/roll/affix appetites), clamped 0.55–2.6). `main.py` installs `item_market.price_multiplier_for_item` as the `core.economy` provider. ~1 virtual collector trade/hour across 60 virtual *lots* (`LOT_POOL = 60`, `_RARITY_QUOTA = {"sacred": 12, "renowned": 26, "magic": 22}` spanning all 9 equipment slots, PR #416; `PATRONS`) drifts lot values (0.55–4× fair); fads/seasons move tastes; renowned+ pieces sold by the player are adopted as lots; wiped off-screen dungeon delves (`core/living_dungeons.py`) can mark a lot `lost_in = dungeon_id` for recovery from deep chests. Top 20 appear in the Chronicle's **Treasures** tab.
* **Tuning & Simulation:** `GOOD_DEMAND`, `GOOD_TARGET`, `GATHERERS` rates, `RAW_YIELD` and `CRAFTERS` rates are balanced so each good averages ~1.0 over months; run `.\.venv\Scripts\python.exe tools\sim_economy.py --runs 20 --days 100` (see ch. 07) or `tests/test_market.py` / `tests/test_item_market.py` after changing them.

## 5c. Crownwatch Auction House (`core/auction_house.py`)
Owned by `ItemMarket` (`item_market.auction`), zero-GPU and hourly, turning the Treasure Ledger's collector trades public inside Crownwatch townhouse 0 (`world/auction_hall_data.py`, `world/auction_hall_scene.py`, zone `auction_hall`).

* **Two listing sources on one board:**
  * **Collector Lots:** ~65% (`AUCTION_LIST_SHARE = 0.65`) of `ItemMarket._trade` calls list a ledger `Lot` (re-appraised from a fresh seeded roll so the shown item is the exact piece won). When the auction closes, `ItemMarket.record_sale` drifts the lot's value, tastes, and buzz.
  * **Player Listings:** players list unequipped, non-stackable single gear pieces (`is_listable`) for `12`, `24`, or `48` in-game hours (`DURATIONS`). Up to `MAX_NPC_LISTINGS = 10` and `MAX_PLAYER_LISTINGS = 8`.
* **Bidders & seeding:** named `PATRONS` (estate-capped, now including specialty vendors with `estate > 0`) and virtual explorers (spending their own `savings_copper`, committing up to `EXPLORER_PURSE_SHARE = 0.9` of it). Every roll is seeded per listing+hour with `crc32` so save reloads cannot re-roll outcomes. Late "snipers" arrive in the last `SNIPE_HOURS = 2` hours (`SNIPE_CHANCE = 0.60` vs normal `BID_CHANCE = 0.35`).
* **Explorer accounting (PR #463):** a top bid is debited at once (`Listing.held`, persisted) and refunded when outbid or when the lot is withdrawn. An explorer seller pays `deposit_for` up front (if they cannot, the lot is not listed and may sell privately) and receives the price less `SALE_CUT`; private ledger sales also credit an explorer holder (`pay_explorer`). Patrons, and the fallback handle pool used with no sim bound, carry no balance.
* **Fees & anti-flip balance guards:** `INCREMENT = 0.05` (min 1c), `DEPOSIT_RATE = 0.04` per 12h (non-refundable, min `DEPOSIT_MIN = 5`; `deposit_for(fair, hours)` scales it: 24h x2, 48h x4), `SALE_CUT = 0.08`. NPC listings open at >= `NPC_START_FLOOR_FAIR = 0.6` of fair value and bidder noise is capped at `BIDDER_CEILING_CAP = 1.15`, so a vendor purchase (125% of value) can never be flipped for profit.
* **Pure API & wealth-preserving claims compaction (PR #416):** `list_item`, `place_bid`, `buyout`, and `cancel` return the copper to charge; the caller owns currency and inventory. Won items, sale proceeds, refunds, and unsold pieces wait in `claims` until collected at Auctioneer Perrin Vale (`collect`). `_compact_claims()` caps `len(claims) <= CLAIM_KEEP` (`64`), merging excess copper refunds/proceeds into a single summary entry and liquidating oldest uncollected overflow items at fair appraised `value_copper` so decade-long saves stay `<100 KB` with zero lost player wealth. `bid_limit(listing, wallet)` is the most the player can bid: wallet plus their own escrow on that listing.
* **Events, Chronicle & persistence:** `main._update_auction_events` drains `pop_events()`: `won`, `lost`, and `sold` **toast** (the one exception to "never toast" in the item economy); `outbid` and `expired` stay quiet. Renowned+ sales (`CHRONICLE_MIN_RANK = 2`) and new House records go to `pop_chronicle()` (`category="economy"`). Saved inside the `item_market` block under `"auction"` (including `watched` IDs and `vendor_finds`).
* **Vendor consignments:** when a specialty vendor wins a lot outside their regular shelf, `AuctionHouse._vendor_consign` places it in `vendor_finds[vendor_id]` (max 3 one-off items) until the player buys it (`vendor_sold`).
* **Delve Supply Consignment (`SupplyLot`):** stackable consumables, ammo, materials, and gems can be consigned on the **Supplies** tab (`SUPPLY_PRICE_CAP_MULT = 1.05`, `SUPPLY_SALE_CUT = 0.05`; `supply_price_cap(item, index)` = fair × 1.05 × min(1, price index), so buying from a vendor and consigning at once always loses coin, even when goods are cheap) and are purchased automatically by `LivingDungeonsSim` off-screen delve crews (`purchase_delve_supplies`), paying net proceeds into `claims`. The crew leader pays from `purse_copper`, then `savings_copper`, and skips a lot they cannot afford one unit of.
* **Tests:** `tests/test_auction_house.py`, `tests/test_auction_house_smoke.py`, `tests/test_delve_consignment.py`.

## 5d. Background Player Economy Loops (`core/work_orders.py`, `core/inn_stations.py`, `core/caravans.py`, `core/passive_holdings.py`)
* **Crafter Work Orders & Shortage Bounties (`core/work_orders.py`):** specialty vendors accept raw gathered `ore`/`herbs`/`fish`/`hides` + copper fee for 8–16h commissions (bespoke Magic/Renowned gear or elixirs) and post live **Shortage Bounties** whenever a raw input hits `index >= 1.18x` in `MarketSim` (`0.85x fair * index` payout + Guild Deeds, 12h cooldown).
* **Pinecrest Inn Passive Stations (`core/inn_stations.py`):** Permanent room owners can unlock an Elixir Aging Cask and a Smelting Crucible that refine items inside `profile.inn_stash` on the hourly clock (the cask also uses up stashed herbs / Fen Dew) (performing atomic 1-for-1 in-place swaps even when `inn_stash` is `25/25` full, PR #416).
* **Mercenary Supply Runs & Trade Caravans (`core/caravans.py`):** Captain Vane dispatches 4h ecology-scaled Supply Runs (180c) and 6h market/raider/weather-scaled Trade Caravans (350c; hired merc halves ambush risk). Both include the hide route `taiga_hides` (Taiga Pelt Sled) and timber route `forest_timber` (Dark Forest Timber Wain).
* **Standing Passive Income Holdings (`core/passive_holdings.py`, key `"holdings"`, PR #531):** `EmergenceManager.holdings` (`PassiveHoldingsSim`) runs 5 silent hourly/weekly passive investments (Chronicle only, collected via `HoldingsLedgerUI`):
  * **Trade Charters** (Captain Vane, `2,000c`/share, max 3/route, `80%` sellback): weekly dividends scale with `FrontierOutpostsSim.caravan_risk_multiplier` and `MarketSim.index`; a risk-scaled `crc32` convoy ambush roll can cut a week's payout to a quarter.
  * **Guild Stakes** (Crownwatch Bank, `1,500c`/stake, max 4/guild, `80%` sellback): weekly dividends follow `GuildSim.ranked_guilds()`, `+25%` for the reigning champion guild, and `+10%` if the guild sponsors one of the player's chartered forts.
  * **Bank Deposits** (Crownwatch Bank, cap `50,000c`, face-value withdrawal): weekly interest follows `FrontlineEffects.tier` (`1.5%` in `realm_secured` down to `0.3%` in `frontier_crisis`).
  * **Sponsored Explorers** (Crownwatch Bank, `1,000c` for 4 weeks, max 2): weekly base cut (`80`–`140c`) plus bonuses for new `ExplorerCareerSim` milestones (`+175c`) and Realm Deeds (`+2c/deed`).
  * **Kitchen Contract** (Bramwell, `150c`/season): kitchen hands harvest & replant ripe garden beds and net ordinary fish from a ripe inn pond (leaving hybrids and shinies for the player), restocking `InnPantry` and paying higher rates when pantry levels run low. Tests: `tests/test_passive_holdings.py`.

## 6. Manual Extension Cookbooks

### Cookbook A: Adding a New Randomized Magic or Renowned Item
1. Subclass `WeaponItem`, `ArmorItem`, or `TrinketItem` in `assets/items/magic_catalog.py`.
2. Set `rarity = ItemRarity.MAGIC` or `ItemRarity.RENOWNED`, `base_value_copper`, and optional `roll_specs = (StatRollSpec(...), ...)` or `spell_pool = (SpellPoolEntry(...), ...)`.
3. Register the instance in `ITEM_CATALOG` (`assets/items/catalog.py`).
4. Run `python -m unittest tests/test_mesa.py` — the catalog integrity & connectivity tests automatically verify roll ranges, pricing, and 3D equip/icon coverage.

### Cookbook B: Adding a New Vendor / Specialty Shop
1. Define the `VendorProfile` in `assets/npcs/vendors.py` (`_PROFILES`), specifying `categories`, filters (`armor_classes`, `slots`, `subtypes`), `stock_size`, `rotating`, `taste`, `markup`/`buy_bias`, `guild`, and optional `estate`/`craft_inputs`/`craft_rate`.
2. Define the `TownsfolkNPC` with matching `npc_id` and `shop_id` in `assets/npcs/townsfolk.py`.
3. For an enterable shop, add a `ShopSite` entry to `SHOP_SITES` (`world/shop_sites.py`) — it reuses the generic `world/shop_hall_data.py` / `shop_hall_scene.py` interior. Set `ShopSite.service` only for a counter that sells nothing (the bank's `"bank"` opens its own menu and needs no `VendorProfile`). For a Faire stall, add pavilion props in `_build_medieval_faire()` (`world/overworld_scene.py`).
4. Run `tests/test_vendors.py` and `tests/test_vendors_smoke.py` to verify shelf determinism, pricing flip guard, and interior nameplate cleanup.


## Catalog Swords & Elemental Edges (`assets/items/sword_catalog.py`)

- **Requirements:** Common L2-5, Magic L5-8, Renowned L10-14, Sacred L20-24; Strength for blades, Dexterity for light/thrusting ones, a little Magic on vigil/moon blades. `get_item_requirements` consults `CatalogSwordItem.requirements` after `EXPLICIT_REQUIREMENTS`.
- **Pricing:** raw `base_copper` through `core/economy.py` (Common x6, Magic x15, Renowned x24, Sacred x42) plus rolled-damage, bonus-stat and edge extras (`EDGE_VALUE_PER_POINT`). Typical ladder: Common ~170-620c, Magic ~4-7k, Renowned ~22-38k, Sacred ~70-90k.
- **Elemental edge:** only specs with an `EdgeSpec` (3 Magic, 5 Renowned, 4 Sacred) can roll one, with `chance` < 1 (Magic 30%, Renowned 45-50%, Sacred 70%) and a `dual_chance` for a second element. Result is stored as `stats["<Element> Damage"] = "+lo-hi"` (e.g. `Fire Damage: +3-5`); the sword stays physical (Slashing/Piercing). Catalog stats show `Possible Edge` only on the catalog entry.
- **Dagger edges:** `DaggerSpec.elemental_edge` always applies and is written under the same `"<Element> Damage"` key (only `core.elements.Element` names are read; there is no Ice).
- **Combat:** `parse_elemental_edges` (`core/elements.py`) feeds `InventorySwordWeapon.elemental_edges`; each player melee hit rolls every edge and passes it through `CombatController._elemental_scale` (weakness/resistance, Turn Undead / Banish) before summing into the hit.
