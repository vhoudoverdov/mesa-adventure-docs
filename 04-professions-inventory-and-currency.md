# 04 — Professions, Inventory & Currency

Discovery and crafting professions are the relaxed heart of `mesa-adventure`. **Fishing**, **Mining**, and **Herbalism** plug into one shared progression, record-keeping, Catch Book, and Explorer's Guide framework, while three campfire crafting professions—**Cooking**, **Alchemy**, and **Forgecraft** (plus Gear Salvage & Disenchanting)—turn gathered catches, herbs, and minerals into stews, hybrid-aspect potions, tactical ammunition, faceted gems, and arcane essences. This chapter also covers the **character level / XP / stat-point** and **Quest** systems on `PlayerProfile`.

> **See also [08 — Items, Randomization, Character Stats & Economy](08-items-randomization-and-economy.md)** for the full 441-item `ITEM_CATALOG` (`1,390` total items including lazy catalogs), `ItemRarity` tiers, Diablo-style affix/spell/socket rolling (`assets/items/rolls.py`), 4-stat character sheet (`core/stats.py`), vendor profiles, and Ctrl-to-Compare gear tooltips.

---

## 1. Shared Profession Progression (`assets/professions/core.py`)

```mermaid
classDiagram
    class PlayerProfile {
        +int level = 1
        +int xp = 0
        +int unspent_stat_points = 0
        +dict~str, int~ allocated_stats
        +set~str~ discovered_landmarks
        +dict~str, ProfessionProgress~ professions
        +dict~str, SpecimenRecord~ catalog
        +Inventory inventory
        +Inventory inn_stash
        +Currency currency
        +QuestLog quest_log
        +Spellbook spellbook
        +ActionBar action_bar
        +CardCollection card_collection
        +GardenPlot garden
        +FishPond pond
        +FarShoreState far_shore
        +dict merc_roster
        +str active_pet
        +EmergenceManager emergence
        +get_profession(key) ProfessionProgress
        +get_record(species_id) SpecimenRecord
    }
    class ProfessionProgress {
        +str name
        +int level = 1
        +int xp = 0
        +int total_catches = 0
        +int shiny_catches = 0
        +add_xp(amount) bool
    }
    class SpecimenRecord {
        +str species_id
        +int count = 0
        +int shiny_count = 0
        +float best_cm = 0.0
        +str first_biome = ""
        +record_catch(size_val, is_shiny, biome) tuple~bool, bool~
    }

    PlayerProfile "1" *-- "*" ProfessionProgress
    PlayerProfile "1" *-- "*" SpecimenRecord
```

### Rarity & XP Curve (`core.py`)
- **`RARITY_ORDER`**: `("common", "uncommon", "rare", "mythic")`
- **`RARITY_XP`**: `common = 25`, `uncommon = 55`, `rare = 120`, `mythic = 260`
  - Fishing & Mining double XP (`2x`) on Shiny specimens; Herbalism adds `+50%` Shiny bonus + `+8 XP` first-discovery bonus.
- **`xp_for_next_level(level)`**: `90 + (level - 1) * 65 + ((level - 1) ** 2) * 20` (Lv 1→2 = `90 XP`, Lv 2→3 = `175 XP`, Lv 5→6 = `670 XP`).
- **Universal Measurement Field (`SpecimenRecord.best_metric` / `best_cm`):** Every specimen across all professions shares `profile.catalog[species_id]`. `best_metric` (persisted as `best_cm` for save compatibility) stores **centimeters (`cm`)** for Fish, **carats (`ct`)** for Minerals, **grams (`g`)** for Herbs, **healing (`HP`)** for Cooking dishes, **duration (`s`)** for Alchemy potions, and **crafted output count** for Forgecraft recipes.
- **Declarative Profession Registry (`ProfessionSpec`, `PROFESSION_SPECS`, `PROFESSION_REGISTRY`, `PROFESSION_IDS` in `assets/professions/core.py`):** Registers the 5 independently leveled skills (`fishing`, `mining`, `herbalism`, `cooking`, `alchemy`) for the Character window's `StatsPage`, while `CatchBookUI._TAB_GROUPS` (`ui/catch_book.py`) renders a **3-group right-edge ribbon**: Gathering (`[1]` Fish, `[2]` Mine, `[3]` Herb), Crafting (`[4]` Cook, `[5]` Brew, `[6]` Forge — sharing Mining's level/XP), and Collection (`[7]` Pets).

### Character Level, XP & Stat Points (`core/leveling.py`, `PlayerProfile`)
Separate from per-profession `ProfessionProgress.level`, the **character** has its own level `1–99` (`MIN_LEVEL`/`MAX_LEVEL`):
- **`PlayerProfile` fields:** `level`, `xp`, `unspent_stat_points`, `allocated_stats` (`{strength, dexterity, magic, vitality: int}`). `add_xp(amount) -> LevelUpResult` loops level-ups (each grants **+1 unspent stat point**) and pins XP to `0` at level 99; `spend_stat_point(stat_key) -> bool` permanently allocates a point. Allocated points feed `compute_character_stats(inventory, player_effects, allocated_stats)` on top of the flat `BASE_STAT_VALUE = 10`. Legacy saves load at `LEGACY_SAVE_START_LEVEL = 10` with `9` unspent points (`level - MIN_LEVEL`).
- **`PlayerProfile.far_shore`** (`FarShoreState`, `core/far_shore.py`): the Southern Chart and the voyage unlock. See chapter 09.
- **XP curve:** `XP_TO_NEXT_LEVEL` is built once by `_build_xp_table()`: anchors `500 / 625 / 750 / 875` for levels 1–4, then geometric growth (`1.068×` rising to ~`1.13×` per level) with extra tier jumps every 10 levels (`1.21×` at 10 → `1.45×` at 90), rounded to clean RPG increments and strictly increasing. `xp_needed_for_next_level(level)` is the accessor.
- **Sources:** monster kills (`MONSTER_LEVEL_XP[species_id] = (level, base_xp)`, derived from `MONSTER_TAXONOMY`, scaled by `scaled_monster_xp()` so low-level foes fade to 0 XP) and quest rewards (`Quest.xp_reward`, via `main._award_experience`). Allies, critters and chests grant nothing.
- **UI:** the Character window's `stats` tab (`StatsPage`) shows level/XP and the `+` allocation buttons (see chapter 07).
- **Item requirements:** gear is gated by level and stat totals (see chapter 08 §Item Level & Stat Requirements). `PlayerProfile.bind_requirements()` sets `inventory.requirement_provider = lambda: (level, allocated_stats)`, which makes `Inventory.equip_slot` refuse under-qualified gear with a message naming each shortfall. Bare `Inventory()` objects (tests, stashes) enforce nothing.

### Quests (`core/quests.py`)
Engine-agnostic quest layer, persisted as `PlayerProfile.quest_log` → `save.json["quest_log"]`:
- `QuestObjective` (`kind`, target, `progress`, `goal`, `advance()`, `matches()`), `Quest` (`category` ∈ `gathering | hunting | delivery | dungeon | exploration | crafting | misc`, `term` `short|long|story`, `source_type` `notice_board|npc|world`, `status` `available → active → turned_in`, `xp_reward`, `reward_copper`, `reward_items`, `repeatable`, optional `condition` callback) and `QuestLog`.
- **Flow:** the Pinecrest Notice Board offers `available` quests; `QuestLog.accept()` moves one to `active`; gameplay hooks call `record_gather()`, `record_craft()` (wired to `CookingUI.on_crafted` for Cooking and Alchemy crafts), `record_monster_defeat()`, `record_delivery()` (routed through `main._try_deliver_quest_to_npc` across all indoor and overworld NPCs), and `record_progress("complete_dungeon", ...)`; `ready_to_turn_in(source_id)` / `turn_in()` pay out at the source. Legacy `TavernNotice` dicts upgrade through `Quest.from_legacy_notice_dict()` (`LEGACY_NOTICE_KIND_MAP`) and `EmergenceManager.ensure_notices(quest_log)` keeps the board stocked.
- **Turn-in wording:** `story_quests.turn_in_verb()` says `Seek out` for a story NPC the player has not dealt with yet, otherwise `Return to`.
- **Mercenary turn-in errand:** with a hired mercenary, the player outdoors and no fight in progress, the Quest Log page's bottom button pays the merc a fee to turn in every ready quest and go away for a while; see docs ch. 02 §2.5 and `core/merc_errand.py`.

#### Story Quest Chain (`core/story_quests.py`)
"The Letter That Never Arrived" is a one-time chain of 15 quests in five acts, engine-agnostic (design: `mesa-adventure/docs/story_quest_plan.md`).
- **Data:** `STORY_QUESTS` holds `StoryQuestSpec`s (`giver_npc`, `turn_in_npc`, `objectives` of `Goal(text, item, count, step)`, `consumes`, `grants`, `xp`, `copper`, an optional `Trade`, `hints`, and a plain-language `summary`). `offer_note()` builds the window that introduces a quest alongside its `Goal:` line. `SITES` places the 13 world/interior/sanctum pickups (`overworld`, `tavern` guest room, or a dungeon `sanctum` once its guardians are dead or kneeling) and `ITEM_SITES` maps item ids to them.
- **One at a time:** `next_spec()` reads `QuestLog.completed_counts` (never the trimmed `completed_ids`). `build_quest()` turns a spec into a `Quest` with `term="story"`.
- **Objectives:** `have_item` counts only the **pack** (`QuestLog.pack` / `.stash`, set by `main` and never persisted; `count_items()` also counts shiny ingredients; `sync_items()` marks stashed items `(stashed)`). `story_step` objectives (ask Old Wick, ring the bell) are marked by `record_step()`.
- **No stranding:** a pickup exists while its item is in neither pack nor stash, and a full pack leaves it in place. `turn_in()` changes nothing unless it fully succeeds.
- **App flow:** `[F]` on a person with story business opens `StoryNoteUI` first (**Talk** runs their normal action). The mercenary errand and the Notice Board skip story quests. Letters and notes carry a `QuestItemSpec.page` and open full size on right-click (`readable_page()`, chapter 07).
- **Items:** `assets/items/quest_items.py` (`category="quest"`, lazy, no coin value). `is_quest_item()` blocks discarding, selling, explorer trade and mercenary transfer; the Inn stash is the one place they may be left. The final reward, **Charm of the Last Light**, is an ordinary Renowned charm that can be sold.
- **Testing:** `tools/sim_story_quests.py` plays the chain headlessly. It is not part of any suite, so run it after changing quests.

---

## 2. Gathering & Crafting Professions

### 2.1 Fishing (`assets/professions/fishing.py`)
- **`FishSpecies` frozen dataclass (29 wild species in `FISH_CATALOG` + 6 pond hybrids in `POND_CATALOG` = 35 in `FISH_BY_ID`):**

| Field | Type | Valid Values / Notes |
| :--- | :--- | :--- |
| `id` | `str` | Unique across ALL professions (keys `PlayerProfile.catalog`!). |
| `name` | `str` | Display name (e.g. `"Canyon Sunfish"`, `"Sporefin Axolotl"`). |
| `biome` | `str` | Native biome ID. `roll_fish_catch` maps biomes without custom fish pools (`taiga -> alpine`, `prairie -> valley`, `badlands/caldera/dwarven -> mesa`), or matches direct pools (`coast`, `fen`, `hollow`, Far Shore `savannah`, etc.). |
| `rarity` | `str` | `"common"` \| `"uncommon"` \| `"rare"` \| `"mythic"`. |
| `min_cm`, `max_cm` | `float` | Length bounds (`cm`). Rolled via triangular distribution biased upward by Fishing level and `+0.14` if Shiny. |
| `body_shape` | `str` | `"plump"` \| `"sleek"` \| `"whisker"` \| `"titan"`. Controls base proportions in `create_fish_entity` (`fishing_visuals.py`); species-specific `if sid == ...` blocks add bills, spines, or axolotl gills. |
| `body_rgb`, `belly_rgb`, `fin_rgb` | `tuple[int,int,int]` | Normal `0..255` palette. |
| `shiny_body_rgb`, `shiny_fin_rgb` | `tuple[int,int,int]` | Unlit glowing Shiny variant palette. |
| `preferred_phases` | `tuple[str, ...]` | Subset of `("DAWN", "DAY", "SUNSET", "NIGHT")` or `()` for any time (`1.55x` spawn weight during preferred sky phase!). |
| `lore` | `str` | Catch Book & Wiki flavor text. |

- **`FishingSession` State Machine:** `IDLE` → `[F] near water` → `WAITING` (`2s` to `34s+` scaled by rarity, shiny, level `wait_mult`, and `"fish_fast"` World Pulse) → `BITE` (`1.10–1.65s + window_bonus_s` reaction window) → `[Space]/[F]` → `CAUGHT` (or slips off hook based on `reel_failure_chance`).
- **How Fishing Spots Work:** There are **no** explicit "fishing node" objects! `find_cast_target(px, pz, facing_deg, world)` ray-scans `1.5–3.2u` ahead of the player and succeeds anywhere `sample_terrain_height(tx, tz) < sample_water_level(tx, tz) - 0.04`.

---

### 2.2 Mining (`assets/professions/mining.py`)
- **`DepositTypeInfo` (`DEPOSIT_TYPES` dict, 7 types):** Physical rock/crystal outcrop types placed in the world (`"copper"`, `"silver"`, `"gold"`, `"quartz"`, `"amethyst"`, `"sunstone"`, `"wyrdstone"`), defining `label`, `rock_rgb`, `vein_rgb`, `glow_rgb`, `crystal_style` (`"nugget"` \| `"spire"` \| `"geode"` \| `"relic"`), and `emissive_vein`.
- **`MineralSpec` frozen dataclass (28 minerals in `MINERAL_CATALOG`):**
  - `id`, `name`, `biome` (overworld biome ID, `"cinderstead"`, or `"tomb"`), `deposit_type` (key in `DEPOSIT_TYPES`), `rarity`, `min_ct`, `max_ct`, `shape` (`"chunk"` \| `"crystal"` \| `"nugget"` \| `"geode"` \| `"prism"`), `base_rgb`, `vein_rgb`, `shiny_rgb`, `shiny_accent_rgb`, `lore`.
- **`OreDeposit` world instance:**
  - Placed in `WorldData.ore_deposits` (`world/overworld_data.py`), `CinderCityWorldData`, and `TombRoomSpec.ore_deposits` (`world/tomb_dungeon.py`).
  - Has a solid `CircleCollider(ox, oz, 0.82 * scale)`.
  - Once mined (`IDLE` → `CHIPPING` → `STRIKE` → `EXTRACTED`), sets `depleted_remaining = 28.0` seconds (`MiningSession.RESPAWN_SECONDS`), ticked every frame by `tick_deposits(...)`.

---

### 2.3 Herbalism (`assets/professions/herbalism.py`)
- **`HerbSpec` frozen dataclass (29 botanical species in `HERB_CATALOG`):**
  - `id`, `name` (keep free of real-world country/state names!), `species` (Latin binomial, e.g. `"Digitalis purpurea"`), `biome`, `rarity`, `min_g`, `max_g`, `shape` (`"bloom"` \| `"fern"` \| `"herb"` \| `"berry"` \| `"lotus"`), `stem_rgb`, `petal_rgb`, `accent_rgb`, `shiny_petal_rgb`, `shiny_accent_rgb`, `lore`.
- **`HerbNode` world instance (`L470`):**
  - Placed sporadically (a few per biome; extra Redcap Toadstools grow across Lantern Fen and the Dark Forest, none by Maren's clearing) in `WorldData.herb_nodes` (`world/overworld_data.py`). A herb species with no node can never be picked, so dishes needing it are dead recipes (`tools/qa/audit_progress.py`).
  - Non-colliding (you can walk over plants) and **instant-gather** on `[F]` (`gather_herb_node`, no timing bar), then regrows after `respawn_duration = 35.0s` (`tick_herbs`).

#### 2.3.1 Bramwell's herb garden (`core/garden_plot.py`)
One fenced bed beside The Pinecrest Inn, saved as `PlayerProfile.garden` (`save.json` key `"garden"`). Growth and rent are derived from `WorldCalendar.total_hours`; only rain is applied by an hourly tick, and ripening never toasts.
- **Renting:** Bramwell's "Ask about the garden" states the terms and asks Yes / No. The first season is free. **Return the plot** (Yes / No) stops the rent and discards the crop. Renting again costs a season up front unless the current season is already paid (`entry_fee`), so returning never buys free seasons.
- **Rent:** `SeasonLease` (`core/season_lease.py`), shared with the fish pond: `SEASON_RENT_COPPER = 300` per 25-day season, paid to Bramwell or by mercenary errand. While due, planting is blocked but harvesting still works; missed seasons do not stack.
- **Planting:** a non-shiny herb from the pack is the seed. `GROW_HOURS`: common 24, uncommon 48, rare 72; mythic cannot be planted.
- **Watering (once per calendar day):** `water()` takes `WATER_HOURS_BONUS = 6` hours off the growth and adds `+6%` to the chance of one shiny herb at harvest (cap `25%`). When the valley's `rain_soak` reaches `0.35`, `apply_rain()` waters planted beds for free from `EmergenceManager`.
- **Compost (`COMPOST_POS`, `[F]`):** 2 common herbs or 1 Murky Sludge make a charge (at most `MAX_COMPOST_CHARGES = 5`). The next planting uses one: 20% faster growth and `+1` herb.
- **Festival Seed:** from the Spring Planting Faire ritual (chapter 06, Recipe O); it starts at `+20%` shiny chance and gives `+1` herb.
- **Harvest:** 2-3 herbs and half the foraging XP, with the same sickle tier rule as wild herbs. It updates neither the Catch Book nor quest gather counts.
- **Saves:** bed keys `"wd"`, `"wb"`, `"sb"`, `"cp"`, `"fs"` and the plot's `"compost"` are written only when set, so older saves load unchanged.
- **Adding beds:** `BED_SITES` lists positions and `GardenPlot.beds` holds state. Only one site exists; the fence, clearing and bed visuals are built around the first, so more beds need layout work.
- Tests: `tests/test_garden_plot.py`.

#### 2.3.2 The Pinecrest Inn fish pond (`core/fish_pond.py`)
A man-made pool at `POND_CENTER = (-21, 124)` (`core/pond_site.py`), rented from Bramwell and saved as `PlayerProfile.pond` (`"pond"` in the save).
- **Stocking:** release `MIN_STOCK`–`MAX_STOCK` (2–4) different non-shiny wild fish. They are used up and the batch (at most `MAX_BATCH = 4`) is fixed at once by a `crc32` seed, so reloading never rerolls it.
- **Ripening:** 48 calendar hours, or 72 when rare stock is involved. Nothing ticks or toasts.
- **Feeding:** one common herb or common fish a day until ripe, at most `MAX_FEEDINGS = 3`. Each feeding lengthens the whole batch by 4% (up to the species maximum) and has a 14% chance to turn one ordinary fish into a hybrid its parents allow. Saved as `"parents"`, `"fd"` and `"fc"`.
- **Fishing it out:** cast with a rod as usual (`FishingSession.cast_pond`); the batch decides what bites, and the rod tier still gates rarity. Pond fish never thin wild waters.
- **Hybrids:** six species in `POND_CATALOG` (`assets/professions/fishing.py`), possible only when all their parents were released (`HYBRID_RECIPES`). They stay out of `FISH_CATALOG`, so wild casts, caravans, NPC chatter and explorer trades never see them; `FISH_BY_ID` covers both. No stew takes them yet.
- **Rent:** shared `SeasonLease` rules; rent due only blocks stocking.
- Tests: `tests/test_fish_pond.py`.

### 2.4 Cooking (`assets/professions/cooking.py`, `cooking_visuals.py`, `assets/items/cooking_items.py`, `ui/cooking_ui.py`)
Cooking gathers nothing from the world; at a **campfire** (`[F]`) the player opens the `CookingUI` window (`MAX_COOK_SLOTS = 5` inventory-style slots) and combines fish + herbs from the pack.
- **`DishSpec`:** `id` (`dish_<slug>`), `name`, `rarity` (highest ingredient rarity), `ingredients` (2–5 distinct species × small counts), `heal_hp` / `masterwork_hp`, `min_level`, `biome`, `bowl_rgb`/`broth_rgb`/`garnish_rgb`, `lore`. `DISH_CATALOG` holds **54 seafood-stew recipes** built from `_RECIPES` by `_build_dish()`; `match_recipe(contents)` returns `(DishSpec, portions)` for an exact multiple of a recipe's counts.
- **Rolls:** `cook_success_chance(level, dish) = clamp(0.70 + 0.04·(level − min_level), 0.45, 0.97)`; `masterwork_chance = 0` below `min_level`, then `+8%` per level up to `80%` (skill-scaled, never flat). Masterwork heals `MASTERWORK_HEAL_MULT = 1.6×`. `cook(profile, contents, rng) -> CookResult(dish, portions, normal, masterwork, failed, xp_gained, leveled_up, is_new_recipe)` awards XP (`RARITY_XP`, +50% for masterwork, +10 for a new recipe, small XP for ruined food) and records the dish in the Catch Book. Eating a dish also grants a regional **Well-Fed** utility buff (`DishItem.build_effect()`, `stack_group="well_fed"`, 240s normal / 360s Masterwork: Hearty Stamina, Canyon Grit, Mountain Vigor, Tide-Lucky, or Marsh Focus), and dragging a dish into `MercenaryInventoryUI` feeds 1 portion via `Mercenary.feed_dish` (healing + Well-Fed combat morale).
- **Items:** `IngredientItem` (`ing_<species_id>[_shiny]`, subtype `fish|herb`) and dish items (`dish_<slug>`, `dish_<slug>_mw`) are generated lazily by `cooking_item_catalog()` (`228` entries resolved via `get_item()`), so they never enter vendor/loot pools or `ITEM_CATALOG`. Caught fish and gathered herbs are deposited as `ing_*` items by `add_ingredient_to_inventory()` (`main._stash_ingredient`; per-species icons from `ui/ingredient_icons.py`).
- **UI flow:** drag a fish/herb onto the window (or right-click it in the pack) to add 1; click a slot to return its stack, right-click to return 1; `Cook` consumes ingredients; `Cancel`/`Esc`/leaving the zone returns everything. The window has a text-fit panel layout, a padlock and close button, and shows a recipe hint only for mixes that match a known recipe. Dish 3D models render wispy fading steam and per-dish Masterwork metal/tint palettes.

### 2.5 Alchemy (`assets/professions/alchemy.py`, `alchemy_visuals.py`, `assets/items/alchemy_items.py`, `ui/cooking_ui.py`, `ui/alchemy_icons.py`)
Alchemy shares the campfire window with Cooking: `[F]` at a campfire opens it, `Tab` (or the header tabs) switches **Cooking <-> Alchemy** (`CookingUI.mode`). Switching returns every placed item to the pack. Quintessence is Alchemy's shiny equivalent.
- **Hybrid aspect loop:** every herb (`HERB_ASPECTS`) and catalyst reagent carries 1-3 **aspects** (8 elements `ember/tide/umbra/spark/radiance/verdure/chrono/arcane` plus `vigor/clarity/calm/venom/fortune/thorn`). The placed mix sums to an aspect pool; `match_potion(contents)` returns the most *specific* `PotionSpec` (largest `req_total`) whose `reqs` are met, with stray aspect points `<= tolerance * batch`. `k` (<= `MAX_BATCH` 5) potions come out when the pool covers the requirements `k` times. The window always shows the live aspect pool; the recipe name stays `???` until the potion is in the Catch Book.
- **Catalog (`POTION_CATALOG`, 48):** restoratives (instant heals, regen, a cleanse), 8 element **wards** (`element 2 + calm 2`, 50% resist), the Four-Winds ward, 6 **trade-off** potions (`element 3 + thorn 1`: +60% resist to one element, -40% to its foil), arcane (magic stat, spell recharge `spell_cd_mult`, staff `charge_refresh_pct`, spell damage `spell_focus_pct`, a slower-but-harder Siphon Tonic, plus **Lapidary Flux** `pot_lapidary_flux_*` which feeds Forgecraft gem faceting), stealth (**invisibility**; Nightshade Cloak adds a poison drain), vigor/speed and **luck** (`shiny_bonus` added to every gathering profession's shiny roll via `assets.professions.core.shiny_bonus_now()`).
- **Tiers:** no solvent = Draught (x1 duration), `rg_spring_water` = Tincture (x4, x1.15 power), `rg_distilled_spirit` = Elixir (x12, x1.3 power). One `rg_empty_vial` per potion is taken automatically from the pack (the window shows the count); solvent units are consumed per potion, leftovers return to the pack.
- **Rolls:** `brew_success_chance = clamp(0.70 + 0.04*(lv - min_level) - 0.02*contamination, 0.45, 0.97)`; failures and unmatched mixes leave `rg_murky_sludge`. **Quintessence** (the shiny equivalent: 1.5x potency and duration, gold-tinted, `<name> Quintessence`) is `min(0.5, 0.04*(lv - min_level + 1))`, +35% when a shiny herb is in the mix, +15% under a `brew_quint` world pulse (`EmergenceManager.brew_quintessence_bonus`); 0 below the potion's level. XP uses `RARITY_XP`.
- **Shop sale cap (PR #500):** `potion_sell_cap(item_id)` limits what vendors pay for recipes and tiers that could be brewed from shop reagents at a profit (chapter 08). The table `_SHOP_BREW_COST` is maintained by hand; `tools/qa/audit_money.py` flags any new loop.
- **Items (lazy, like Cooking):** `pot_<slug>_<d|t|e>[_q]` (`PotionBrewItem`, subtype `alchemy_potion`) and `rg_*` reagents (`ReagentItem`, category `ingredient`/subtype `reagent`) resolve through `get_item()`; 308 entries, none in `ITEM_CATALOG`. `alchemy.parse_potion_item_id` decodes a potion id.
- **Reagents:** apothecaries (`get_apothecary_merchant_stock`) sell vials, solvents and the catalysts (honeycomb, copper, cinnabar, brine salt, silver, moonstone, verdigris, amber resin): the coin sinks. Monster-drop reagents (`MONSTER_REAGENT_DROPS`: spider/snake/mushroom/Embalmed/Gravestepper venom `rg_spider_venom`, ghost/wraith/zombie ectoplasm `rg_ectoplasm`, Dweller ichor `rg_dweller_ichor`) drop in `spawn_monster_item_drop` (evaluated before the `critter` early-return so `Snake` drops work, PR #416) as an extra ground item and are never sold.
- **Magic essences (PR #454):** `rg_faded_mote` (`arcane 2`), `rg_storied_shard` (`arcane 2 + clarity 2`) and `rg_hallowed_ember` (`radiance 2 + arcane 2`) are `catalyst` reagents with `vendor=False` and no monster drop: disenchanting (§2.6) is their only source. They brew through the normal aspect matching.
- **Drinking, Over-Heal Vitality Ward & Buffs (PR #416):** `PlayerEffectManager.apply_potion(eff)` (an `ActiveSpellEffect` with `is_potion=True`; a new potion replaces another in the same `stack_group`). Restorative heals (`Minor Healing Draught` `35`, `Cleansing Panacea` `35`, `Healing Draught` `52`, `Sunmend Philter` `76`, `Greater Healing Elixir` `100`) route through `alchemy.apply_restorative_heal(...)`: when drinking a Tier 3 (`Elixir`) or `Quintessence` restorative, any excess healing past `max_hp` converts at `OVERHEAL_WARD_CONVERSION = 0.50` (capped at `OVERHEAL_WARD_CAP_FRAC = 0.50` of `max_hp`) into a `10.0s` temporary absorb barrier (`ActiveSpellEffect.ward_shield_hp`, `stack_group="overheal_ward"`). Other effect fields: `stat_deltas`, signed `resist_mods` (element -> fraction, folded into `mitigate_damage` with the existing ward tiers, capped at 75% and never reducing a hit below 1 on their own), `spell_cd_mult` (-> `CharacterStats.spell_cooldown_mult`, applied to the player's staff/wand spell cooldown), `charge_refresh_pct`, `spell_focus_pct`, `invisible`, `drain_hp`, `shiny_bonus`. **Cooldowns, no sickness:** every potion has a use-cooldown group (`heal` 15s, `brew` 10s) checked in `main._on_inventory_consume` before the item is consumed.
- **Invisibility:** `CombatController.update` treats a hidden player as absent for unengaged monsters and drops aggro beyond 3.2u for engaged ones; attacking or casting sets `player_acted`, which breaks the effect on the next tick. Potion poison never drops HP below 1.
- **Catch Book:** `[5] Brew` on the Crafting row (`POTION_CATALOG`, `V` shows the Quintessence flask). Tiles are grouped under family headings (`PotionSpec.family`).
- **Verification:** `tests/test_alchemy.py` (catalog integrity, every potion reachable from real ingredients, matching, brew math, items, vendor, buffs, cooldowns, market hooks) and a campfire Alchemy section in `tests/test_smoke.py`.

### 2.6 Stashable Minerals, Forgecraft & Gear Salvage (`assets/professions/forgecraft.py`, `forgecraft_visuals.py`, `assets/items/forgecraft_items.py`)
- **Stashable Minerals:** Every mined mineral lands in the player's pack as a lazy stackable `min_<id>[_shiny]` item (`MineralItem`, mapped to `ore` in `core/market.py`).
- **Forgecraft (`FORGE_RECIPES`, 36):** Shares the campfire window as a third **Forge** tab (`Cooking | Alchemy | Forge [Tab]`) using Mining level/XP and matching by `deposit_type` (`copper`, `silver`, `gold`, `quartz`, `amethyst`, `sunstone`, `wyrdstone`) plus at most one optional catalyst per batch (`requires_catalyst`: `lapidary_flux` or an essence slug). Produces consumable **Whetstones** (weapon damage), **Armor Plating** (vitality + elemental resists), **Focusing Crystals** (instant staff charge restoration + arcane buffs), **progressive elemental & tactical ranged ammunition** (Arrows, Broadheads, Barbed Bolts, Silvered Arrows/Bolts/Pellets, Ember/Frost/Venom/Voltaic ammo, Sunstone Piercer/Siege ammo), and **socketable Gems** (combining mined minerals with Alchemy's `Lapidary Flux`; 8 gems in `GEM_CATALOG` including Cut Wyrdstone). Mapped to `steel` in `core/market.py`, tracked in the Catch Book's Crafting ribbon as `[6] Forge`, and exported to the Wiki under **Items > Professions > Forging**.
- **Gear Salvage & Disenchanting (PR #454):** Placing unequipped non-stackable gear (`weapon`/`armor`/`shield`/`trinket`) in the Forge tab switches it to **SALVAGE**, or **DISENCHANT** when any piece is Magic or better. `salvage_gear` returns mined ore, crystals, herbs, hides and catalysts by armor class (leather armor gives Small Pelts; bows and slings give herbs) and awards Mining XP. Familiar charms (`subtype == "pet"`) are refused.
  - **Essences (`ESSENCE_BY_RARITY`, `essence_yield`):** Magic gives 1 Faded Mote, Renowned 1 Storied Shard, Sacred 1 Hallowed Ember. Renowned/Sacred gear with `roll_quality >= HIGH_ROLL_QUALITY` (`0.75`) gives 2.
  - **Safeguards:** `needs_salvage_confirm` (Magic or better, or any sockets) opens `DisenchantConfirmModal`; the confirmed break-down only runs if the tray is unchanged. Socketed gems are always returned. `salvage_outputs(level, items, rng)` is the XP-free dry run the window uses (same seed) to refuse when the results would not fit in the pack.
  - **Essence recipes:** `forge_mote_whetstone` (2 silver + Faded Mote, Mining 3), `forge_storied_plates` (1 gold + 1 quartz + Storied Shard, Mining 5), `forge_hallowed_lens` (2 amethyst + Hallowed Ember, Mining 8).
  - **Spell Pages (PR #465):** disenchanting a piece with a learnable, unknown spell also rolls `roll_pages(items, book, rng)`, last in `salvage_outputs` so the dry run with the same seed matches. Each miss raises that spell's next chance (`Spellbook.page_misses`); gear with `roll_quality >= 0.75` counts as two misses. The confirm dialog and Forge line show the odds (`page_odds_preview`), and the pack-space check reserves a slot for every page that could drop. Only the real salvage commits the miss counters. Rank odds are in chapter 03 §2.5.
  - **Adding a catalyst recipe:** set `requires_catalyst` to the slug. A new essence belongs in `ESSENCE_BY_RARITY` and `REAGENT_CATALOG`; `catalyst_item_id` / `catalyst_label` supply the pack id and the Catch Book and Wiki names.
  - Selling what you recover to a vendor is always worth less than buying the gear. Tests: `tests/test_forgecraft.py`, `tests/test_salvage.py`.

### 2.7 Tiered Profession Tools & Player Resource Gating (`assets/items/tool_catalog.py`, PR #418)
- **Tier 1–4 Tools:** Progressive gathering tools exist for **Mining** (`pickaxe` → `tempered_steel_pickaxe` → `silvered_miner_pickaxe` → `sunstone_war_pickaxe`), **Fishing** (`fishing_rod` → `ashwood_fly_rod` → `silverline_angler_rod` → `starweave_deep_rod`), and **Herbalism** (`herbalist_sickle` → `bronze_pruning_sickle` → `silver_moon_sickle` → `sunstone_botanist_sickle`), sold by Ysolde at the Taiga Lodge and Brokk at the Dwarven Forge.
- **Player-only Gating:** `equipped_tool_tier(inventory, subtype)` gates player gathering without altering emergent virtual explorers (`tool_tier=None` default):
  - **Mining (`DepositTypeInfo.required_tool_tier`):** Copper (T1), Quartz & Silver (T2), Gold & Amethyst (T3), Sunstone (T4).
  - **Fishing (`FishSpecies.required_tool_tier`):** Common (T1), Uncommon (T2), Rare (T3), Mythic (T4).
  - **Herbalism (`HerbSpec.required_tool_tier` / `can_gather_herb`):** Common herbs (T1, also gatherable barehanded), Uncommon (T2 sickle), Rare (T3 sickle), Mythic (T4 sickle).

---

## 3. Inventory & Currency (`core/inventory.py`, `core/currency.py`)

### Inventory (`core/inventory.py`)
- **`InventoryItem` fields:** `item_id`, `name`, `category` (`"weapon"`, `"armor"`, `"shield"`, `"trinket"`, `"profession"`, `"ammo"`, `"consumable"`, `"ingredient"`, `"material"`, `"quest"`, `"spell"`), `subtype`, `rarity` (`ItemRarity`), `value_copper`, `icon_key`, `description`, `quantity`, `stackable`, `equipped`, `stats: dict[str, str]`, plus optional rolled/socket/set fields (`charges`/`max_charges`, `spell_id`, `ammo_type`, `rolled_min_damage`/`rolled_max_damage`, `roll_quality`, `affixes`, `sockets`/`socketed_gems`, `set_id`, `hot_until`).
- **`InventoryBag`**: Default `25` slots (`5×5`). Supports `add_item` (stacks if `stackable=True`), `move_or_swap(src, dst)`, sparse JSON serialization (`slots` dict keyed by string slot index), and persists `paper_doll: True` (`to_dict`/`from_dict`) so off-grid equipped gear (`capacity > 25`) never overcounts `used_slots` after reload (`QuestLog.completed_ids` likewise trims `<= 200` in-memory on every `complete()`/`turn_in()`).
- **`Inventory`**: Holds `bags: list[InventoryBag]` (ready for multi-bag expansion) and `ensure_starter_items()` so older saves automatically receive starter tools (`Short Sword`, `Pickaxe`, `Fishing Rod`).
- **Paper-doll vs. grid:** equipped gear stays in its bag slot with `item.equipped = True`, but equipped paper-doll gear is **hidden from the grid** (`off-grid` slots hold only equipped items; unequipping returns an item to the grid, failing with *No room in your pack* when full). Equipping a 2H weapon unequips the shield and vice-versa (`is_two_handed_item()`). Armor occupies five slots, `armor:head|chest|legs|hands|feet` (`ARMOR_SLOT_NAMES`, `PAPER_DOLL_SLOT_KEYS`); `get_equipped` iterates all five.
- **Stack splitting:** `ui/split_stack_modal.py` splits stacks into sub-stacks that can be placed on hidden-gear grid cells, across inventories (pack ↔ merchant ↔ mercenary windows) and sold; vendors buy **whole stacks** at once. Drag ghosts, tooltips and the split dialog render above every window.
- **Personal Inn Stash & Passive Room Stations (`core/inn_stations.py`):** Buying the permanent room at The Pinecrest Inn (`2g 50s` = `25,000` copper, `ROOM_BUY_PERMANENT_COPPER`; a night's rest is `60c`) unlocks a second persistent 25-slot `Inventory` (`profile.inn_stash`, `ensure_starters=False`) plus four unlockable hourly passive stations at the Innkeeper: **Herb Drying Rack** (1,500c + 5x herbs: 2 herbs → 1 Shiny herb every 12h), **Elixir Aging Cask** (2,500c + 5x herbs to install: one step every 18h, Draught → Tincture using 2 stashed herbs, or Tincture → Elixir using 4 herbs + Fen Dew), **Smelting Crucible** (3,000c + 5x ore: 3 ores → 1 Shiny mineral every 16h), and **Apiary Beehive** (1,800c + 4x wood: 1 Wild Honeycomb every 36h, 30% faster while a blooming herb grows in the garden). Tests: `tests/test_inn_stations.py`.

### Currency (`core/currency.py`)
- Stored as a single integer `Currency.total_copper` (takes **0** inventory slots; displayed in the Inventory footer).
- **100:1 WoW-style tiers:** `100c = 1s`, `100s = 1g` (`10,000c`), `100g = 1p` (`1,000,000c`).
- All prices, vendor margins, income and service costs are defined centrally in `core/economy.py` (see chapter 08 §5).
- Helpers: `split_copper(total)`, `format_copper(total)` (e.g. `"1s 25c"`), `currency.can_afford(cost)`, `currency.spend(cost)`.

---

## 4. Recipes

### Recipe A: Adding a New Fish, Mineral, or Herb
Because `CatchBookUI`, `dialogue_grammar.py`, and `wiki/export.py` iterate `FISH_CATALOG`, `MINERAL_CATALOG`, and `HERB_CATALOG` dynamically, adding a new specimen is tiny:

1. **New Fish:**
   - Append a `FishSpecies(id="...", ...)` entry to `FISH_CATALOG` in `assets/professions/fishing.py` (`FISH_BY_ID` rebuilds automatically).
   - *(Optional)* Add a custom silhouette block `elif sid == "your_fish_id":` in `create_fish_entity` (`assets/professions/fishing_visuals.py`) so it looks distinct from other fish of the same `body_shape`.
2. **New Mineral:**
   - *(Optional)* If introducing a new outcrop rock type, add a `DepositTypeInfo` to `DEPOSIT_TYPES` in `assets/professions/mining.py`.
   - Append a `MineralSpec(id="...", ...)` entry to `MINERAL_CATALOG` in `assets/professions/mining.py`.
   - *(Optional)* Add custom crystal geometry `elif mid == "your_mineral_id":` in `create_mineral_entity` (`assets/professions/mining_visuals.py`).
   - If using a new biome/deposit combination, place an `OreDeposit` tuple in `overworld_nodes` (`world/overworld_data.py`).
3. **New Herb:**
   - Append a `HerbSpec(id="...", ...)` entry to `HERB_CATALOG` in `assets/professions/herbalism.py` and register its aspects in `HERB_ASPECTS` (`assets/professions/alchemy.py`).
   - *(Optional)* Add custom flower/leaf geometry `elif hid == "your_herb_id":` in `create_herb_entity` (`assets/professions/herbalism_visuals.py`)—otherwise it falls back to one of the 5 base shapes (`bloom`, `fern`, `herb`, `berry`, `lotus`).
   - Add a spawn tuple `("node_id", "your_herb_id", "biome_id", x, z, scale, rot_deg)` to `overworld_herbs` in `world/overworld_data.py`.
4. **Export Wiki & Run Verification:**
   - Update any pinned catalog count assertions in `tests/test_professions.py`, then run `.venv\Scripts\python.exe -m wiki.export`, `.venv\Scripts\python.exe tools\qa\run_all.py`, and `.venv\Scripts\python.exe -m unittest -q -b tests/test_professions.py`.

---

### Recipe B: Creating a Brand-New Profession End-to-End (e.g. `BugCatching` / Entomology)
> *Cooking (`assets/professions/cooking.py`) is the reference for a **secondary** profession that crafts from other professions' items rather than gathering from the world; mirror it when the new profession consumes items instead of spawning nodes. For world-gathered professions, remember to build one shared unit-scale mesh per species and `instanceTo` it per node (chapter 01 §6).*

If you ever want to add a whole new discovery profession, follow these exact 8 touchpoints:

1. **Pure-Python Logic (`assets/professions/entomology.py`):**
   - Define `@dataclass(frozen=True) class BugSpec` (`id` unique across all catalogs, `name`, `biome`, `rarity`, `min_mm`, `max_mm`, colors, `shiny_*` colors, `lore`) and `BUG_CATALOG: tuple[BugSpec, ...]`.
   - Define `@dataclass class BugNode` + `find_nearby_bug(px, pz, nodes)` + `tick_bugs(nodes, dt)` + `catch_bug_node(node, profile, rng)`:
     ```python
     prof = profile.get_profession("entomology")
     rec = profile.get_record(spec.id)
     is_new, is_pb = rec.record_catch(size_mm, is_shiny, node.biome)
     leveled = prof.add_xp(xp_gain)
     ```
2. **3D Visual Builder (`assets/professions/entomology_visuals.py`):**
   - Implement `create_bug_entity(spec, parent=None, scale=1.0, is_shiny=False, silhouette=False) -> tuple[Entity, list[Entity]]` (matching `create_herb_entity`'s exact signature so `CatchBookUI` and `wiki/export.py` can render normal, shiny, and undiscovered silhouettes!).
   - Implement `BugNodeVisual` for overworld nodes.
3. **Starter Tool in Inventory (`core/inventory.py`, `assets/items/catalog.py`, `ui/inventory_ui.py`):**
   - Define the tool item (`category="profession"`) and add `make_starter_bug_net()` to `default_starter_inventory()` and `Inventory.ensure_starter_items()` in `core/inventory.py`.
   - Add `elif icon_key == "bug_net":` in `_build_item_icon` (`ui/inventory_ui.py`).
4. **World Spawns (`world/overworld_data.py` & `world/overworld_scene.py`):**
   - Add `self.bug_nodes: list[BugNode] = []` in `WorldData.__init__` and populate coordinates across biomes.
   - Instantiate `BugNodeVisual`s in `WorldScene.__init__` and cull/animate them in `WorldScene.update`.
5. **Overhead Thought Bubble (`ui/thought_bubble.py`):**
   - Build `self.entomology_icon` quads in `ProfessionThoughtBubble.__init__` and accept `"entomology"` in `ProfessionThoughtBubble.update`.
6. **Wire `[F]` Interaction & Loop in `main.py`:**
   - Initialize `self.profile.get_profession("entomology")` in `MesaUrsinaApp.__init__`.
   - Call `tick_bugs(self.world_data.bug_nodes, dt)` in `MesaUrsinaApp.update`.
   - Add `_handle_bug_button()` inside `_handle_contextual_action()`, and register proximity resolution in `core/interactions.py` (frame-cached and shared by both the `[F]` hint pill and `ProfessionThoughtBubble`).
7. **Register `ProfessionSpec` & Wire `CatchBookUI` (`assets/professions/core.py`, `ui/catch_book.py`):**
   - Append `ProfessionSpec("entomology", "ENTOMOLOGY", "Bug", 8, ...)` to `PROFESSION_SPECS` in `assets/professions/core.py`, add its ribbon entry to `CatchBookUI._TAB_GROUPS` (`[1]`–`[7]` are already assigned), and add `"entomology"` branches in `CatchBookUI._active_catalog()` and `_rebuild_3d_specimen()` using `create_bug_entity(..., silhouette=not rec.discovered)`. `CatchBookUI.close_book()` destroys `self._specimen_root` on close so preview entities never linger in RAM.
8. **Add to Explorer's Guide Exporter (`wiki/export.py` & `wiki/app.js`):**
   - Append a `for bug in BUG_CATALOG:` loop in `_extract_professions()` (`wiki/export.py`) with `"profession": "entomology"`, and add the `"entomology"` filter chip in `wiki/app.js` / `wiki/index.html`.
