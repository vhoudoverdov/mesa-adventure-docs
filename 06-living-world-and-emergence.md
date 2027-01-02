# 06 — Living World, NPCs, Dialogue Grammar & Chronicle

Beyond combat and gathering, `mesa-adventure` runs a zero-GPU-overhead living-world simulation across **35 roaming overworld explorers** (plus **300 virtual LOD 2+ explorers**), tavern regulars, stationary civic and frontier townsfolk, a 25+ subsystem emergent rumor/economy engine, a recursive dialogue grammar, and a session-wide World History Chronicle.

---

## 1. Three NPC Taxonomies

```mermaid
flowchart TD
    NPC["Friendly Non-Player Characters"] --> EXP["1. Roaming Explorers (assets/npcs/mmo_sim.py)\nWandererProfile + SimulatedPlayer\n35 personas roaming 14 biomes, fishing, gathering, visiting the Inn"]
    NPC --> TAV["2. Tavern Patrons & Staff (world/tavern_data.py)\nTavernNPC\nBramwell (Innkeeper), Doran, Lyra, Maren, Sable, Tomas, upstairs guests"]
    NPC --> TWN["3. Stationary Civic Townsfolk (assets/npcs/townsfolk.py)\nTownsfolkNPC\n4 Librarians + Brother Aldric + Faire & Specialty Shop Vendors + Auctioneer Perrin Vale + Banker Maud Sterling + Captain Vane"]
```

### 1.1 `WandererProfile` Schema (`assets/npcs/mmo_sim.py`)
Defines each of the 35 simulated "other players" in `WANDERER_ROSTER` (`_RAW_WANDERER_ROSTER`, 2–4 per mainland biome; none on the Far Shore):

| Field | Type | Default / Allowed Values | Meaning |
| :--- | :--- | :--- | :--- |
| `handle` | `str` | *(required)* | Unique explorer name (e.g. `"cactus_jack"`, `"prairie_wren"`, `"forest_rowan"`). |
| `home_biome` | `str` | *(required)* | Biome ID used for chat tags (`[RED-ROCK MESA]`) and biome-specific vocabulary. |
| `fishing_level` | `int` | *(required)* | Determines simulated catch sizes & shiny odds when angling! |
| `cloak_rgb`, `scarf_rgb`, `pack_rgb`, `hat_rgb` | `tuple[int,int,int]` | *(required)* | Primary outfit colors (`0..255`). |
| `role` | `str` | `"angler"` \| `"roamer"` \| `"camper"` | Controls AI state cycle (`WALKING`, `PAUSED`, `FISHING`, `GATHERING`). |
| `waypoints` | `tuple[tuple[float,float], ...]` | *(required)* | `(x, z)` patrol loop in overworld coordinates. |
| `fishing_spot` | `tuple[float,float,float] \| None` | `None` | `(x, z, facing_deg)` shoreline spot where `"angler"` explorers cast real 3D fishing lines! |
| `personality` | `str` | `"chill"` \| `"hype"` \| `"zen"` | Selects tone rules in `dialogue_grammar.py`! |
| `gender` | `str` | `"male"` \| `"female"` | Adjusts hair/tunic geometry in `mmo_visuals.py`. |
| `hair_rgb`, `pants_rgb`, `skin_rgb`, `eye_rgb` | `tuple[int,int,int]` | Natural palettes | Auto-varied across `NATURAL_SKIN_TONES` and `NATURAL_EYE_COLORS` if left at default. |
| `hat_style` | `str` | `"wide_brim"` | `"wide_brim"` \| `"beanie"` \| `"hood"` \| `"tricorn"` \| `"feather_cap"` \| `"bandana"` \| `"none"`. |
| `outfit_style` | `str` | `"tunic"` | `"tunic"` \| `"cloak"` \| `"vest"` \| `"coat"` \| `"poncho"`. |
| `pack_style` | `str` | `"rucksack"` | `"rucksack"` \| `"bedroll_pack"` \| `"satchel"` \| `"quiver"` \| `"herb_basket"` \| `"mining_pack"` \| `"none"`. |

> **Spatial Co-Location Invariant:** When `EmergenceManager.visiting_explorer_handle` selects an explorer from `VISITING_EXPLORER_POOL` (`core/emergence.py`) to hike into The Pinecrest Inn (or compete in the seasonal Pinecrest Card Cup), `MMOSimulator` hides that explorer in the overworld for the duration of their visit so they are **never in two places at once**!

---

### 1.2 `TownsfolkNPC` Schema (`assets/npcs/townsfolk.py`)
Used for stationary indoor and outdoor civic/service NPCs:
- **Identity & Placement:** `npc_id`, `name`, `title`, `role` (`"librarian"` \| `"cleric"` \| `"merchant"` \| `"artisan"` \| `"guard"` \| `"auctioneer"` \| `"banker"` \| `"bidder"` \| `"jester"` \| `"navigator"` \| `"necromancer"` \| `"dwarf_miner"`), `zone` (`"library"`, `"temple"`, `"auction_hall"`, `"shop_<key>"`, `"overworld"`), `x`, `y`, `z`, `facing_deg`.
- **Visual Appearance (`assets/npcs/townsfolk_visual.py`):** `robe_primary_rgb`, `robe_accent_rgb`, `hair_rgb`, `hair_style` (`"parted"` \| `"bun"` \| `"shoulder"` \| `"braid"`), `skin_rgb`, `eye_rgb: tuple[int, int, int] | None = None` (resolved deterministically via `resolve_eye_rgb(npc_id, eye_rgb)` into `NATURAL_EYE_COLORS` with `EYE_SCLERA_RGB` white sclera and hair-tinted brows), `held_item` (`"book"` \| `"scepter"` \| `"staff"` \| `"lantern"` \| `"none"`), `book_rgb`. The travelling jester uses a dedicated `_build_jester` rig.
- **Interaction:** `dialogue_lines: tuple[str, ...]` (cycled round-robin via `npc.next_dialogue_line()`), `can_cast_restorative: bool` (`True` on Brother Aldric).
- **Civic, Specialty Shop, Outskirts & Far Shore Cast:**
  - **Crownwatch & Specialty Shops:** Inside `auction_hall`, **Auctioneer Perrin Vale** (`auctioneer_perrin`) runs the block while three gallery bidders (`hall_garrick`, `hall_vespera`, `hall_toren`) watch the floor. **Banker Maud Sterling** (`crown_banker_maud`) keeps the Crownwatch Bank (`shop_bank`). Four walk-in specialty shopkeepers (**Odalys** tailor, **Hobb** tanner, **Ysolde Kask** Boreal Taiga trapper, **Brokk Ironvein** Dwarven Deepforge) and weekly-roaming jester **Quill Marrowmere** (`shop_sites.JESTER_STOPS`) join the 6 Grand Merchant Faire vendors, **Old Halvar** (Alpine Peaks), **Bog-Witch Maren** & **Old Wick** (Lantern Fen), and **Apothecary Morwen Grim**, **Silas Knell**, & **Watchman Malachi** (Cinderstead Outskirts).
  - **Shoreline & Far Shore:** On the Coral Cove shoreline `(43.0, 0.01, -157.0)`, **Navigator Orlan** (*Horizon Watcher*) sails the party to and from the Far Shore once *Orlan's Southern Chart* is recovered (chapter 09), where 4 **Hearthwind Camp** residents (**Hearthmother Tavra**, **Korrun Longstride**, **Nim Reedfoot**, **Old Peshka**) tend the northeast Ember Savannah camp.
- **Dwarven miners:** `make_dwarven_miners` places **Grum Flintbeard**, **Haldrek Copperbrow**, and **Odrin Slagfoot** (`role="dwarf_miner"`) outside Echoing Caverns (`[F]` opens Talk / Trade via `TownsfolkTrader` / Play Cards; `TownsfolkNPC.seated` seats them during a match).
- **Exiled necromancers:** `make_cemetery_necromancers` places **Morrow Ashgrave**, **Ilse Vantry**, and **Tamsin Rook** (`faction="exiled"`) in Gallowmere Cemetery (chapter 05; Morrow and Tamsin participate in the story chain).

### 1.3 Mercenary Recruitment & Companion Followers
`Captain Vane` (`npc_id="merchant_vane"`, title *Mercenary Recruiter*, Grand Merchant Faire) opens the hire UI (`ui/mercenary_ui.py`) with one card per `MERCENARY_CATALOG` entry — **Torvald the Barbarian**, **Vex the Shadow-Rogue**, **Fennick the Prodigy**, and **Lirael the Bard** (chapter 02 §2.5). Hired mercenaries speak situational dialogue (`Mercenary.maybe_speak`, orange in chat), may lay low in towns (Vex), keep emergent follower spacing with companions and summons, and draw a weekly wage (`core/merc_wages.py`).

### 1.4 Explorer Greeting Pacing
Simulated explorers no longer mob the player on arrival: a newly in-range explorer gets a staggered grace, then only greets after the player *lingers* (`SimulatedPlayer.greet_delay` counts down a randomized pre-greeting pause, `greet_cooldown` rate-limits repeats), with a random greet chance, and proximity greetings stay overhead-bubble-only (`to_log=False`) so they do not clutter the chat log. The stagger also applies after any zone-in (fast travel or walking). Cross-zone weather and live simulation rumors feed their chatter.

---

## 2. The Emergence Engine (`core/emergence.py`)

![Living-World Emergence Causal Loops](diagrams/emergence/emergence-causal-loops.svg)

![Multi-System Emergent Baseline (16 runs × 100 days)](diagrams/emergence/emergent-systems-baseline.svg)

> Cadence timers (`_SAVED_ACCUMS`: record, arc, pulse, visitor, tavern) are saved under `"accums"` so reloading does not restart every beat.

`EmergenceManager` is persisted inside `PlayerProfile.emergence` (`save.json`) and runs purely on low-frequency timers (`0.33–2 Hz` or per in-game hour) with **zero** GPU cost. Alongside the core social/tavern state below, it owns **25+ coupled hourly simulations** (`market`, `item_market` + `auction`, `black_market`, `card_market`, `card_meets`, `card_tournament`, `explorer_cards`, `virtual_explorers`, `guilds`, `ecology`, `living_dungeons`, `astral`, `weather_fronts`, `work_orders`, `inn_stations`, `daily_forage`, `mailbox`, `caravans`, `world_event_sim`, `blood_moon`, `factions`, `careers`, `far_shore_sim`, `rumors`, `festivals`, `world_scars`, `frontier_outposts`, `cinder_wards`, and `holdings` passive investments — detailed in §6):

| Subsystem Class | What It Tracks & How It Affects Gameplay |
| :--- | :--- |
| **`NPCMentalState`** | `mood` (`-1.0..+1.0` → `"grumpy"` to `"delighted"`), `fatigue` (`0..1`), `purse_copper`, and a 4-item `memories` ring buffer (e.g. `"lost 15c at Poker Dice"`). |
| **`WorldEventLog`** (`world_events`) | 25-entry rolling rumor log (`em.record_event(text)`). Automatically forwards events to `WorldHistory` Chronicle AND feeds `#world_rumor#` in NPC speech! |
| **`InnPantry`** | 4 gauges (`fish`, `herbs`, `ale`, `fuel` in `0..100`) decaying slowly each game hour, plus `daily_special`. Bramwell pays **more copper (`112c` vs `40c`, scaled by `INCOME_SCALE = 4`)** when low on stock, and selling him a specimen updates tonight's Daily Special (`"Smoked Mirage Koi Stew"`). |
| **`TavernRecords`** | Reigning champions (`darts_best_score`, `darts_holder`, `dice_best_streak`, `dice_holder`) bragged about by tavern patrons until you beat them! |
| **`NPCRelationship`** | Pairwise social ties (`friend` / `rival` / `partner`) and `rel_affinities` (`-1..+1`) surfaced as tavern-only gossip (`#social_gossip#`). |
| **`NPCMiniArc`** | 3-stage personal projects (`Lyra`'s Shattered Keep ballad, `Doran`'s brass storm lantern, etc.) that advance over game hours and apply lasting micro-outcomes on completion. |
| **`WorldPulseCondition`** | Active regional modifiers (`active_pulses`) granting real gameplay buffs in their `biome_id` (`"fish_fast"`, `"herb_shiny"`, `"bonus_copper"`, `"mine_fast"`, `"brew_quint"`). |
| **`TavernNotice` → `Quest`** (`core/emergence.py`, `core/quests.py`) | The Pinecrest Notice Board posts organic `available` quests (`hunt`, `fish`, `herb`, `mine`, `message`, plus dungeon `Purge` postings when infestation spills over). `EmergenceManager.ensure_notices(quest_log)` keeps the board stocked (`_notice_seq` persisted) and `sample_notice_rumor()` lets explorers gossip about open postings (chapter 04). |
| **`MonsterReactionRule` & `tick_local_ecosystem`** | Relational cross-species rules (`trigger`, `subject_species`, `reactor_species`, `reaction` in `"aggro"` / `"flee"`, `radius`, `biome_id`) plus a `2 Hz` local wildlife pass within `35u` of the player (frogs darting from salamanders, nocturnal fireflies, grazing horses, Ironhorn herd spacing). |
| **`CardMarket` & Bestiary Cards** (`core/card_market.py`, `core/card_game.py`) | Hourly supply/demand simulation (`0.55×` → `1.90×`) across all 7 monster families, rotating **Hot Spotlight** crazes (`+38%`), **Tavern Surplus** gluts (`-28%`), and a **Holographic Collector** wave (`0.85×` → `1.45×`). Silently logs shifts to the Chronicle, drives appraisals in `ExplorerTradeSession` / `ItemMarket` / Card Binder, and pairs with orthogonally-adjacent elemental grid-flip matches (`3×3` / `4×4`, `+3` weakness / `-2` resist from `core/elements.py`, 3-tier `CardAI`). |

---

## 3. Recursive Dialogue Grammar (`core/dialogue_grammar.py`)

Instead of repetitive static strings, NPCs speak via a lightweight Tracery-style context-free grammar (`expand_grammar` / `generate_dialogue`):

- **Token Syntax:**
  - `#slot#` — picks a random template from `rules["slot"]` and recursively expands nested `#...#` tokens (up to depth `10`).
  - `#a:slot#` / `#cap:slot#` — prepends `"a "` / `"an "` or capitalizes the expanded phrase.
  - `#price#` / `#big_price#` — rolls copper/silver amounts formatted via `format_copper(...)`.
- **Live Catalog & Fact-Bound Injection (`_ensure_world_vocab`, `_bind_facts`):**
  - `#fish#`, `#mineral#`, `#herb#`, and `#biome#` populate automatically from `FISH_CATALOG`, `MINERAL_CATALOG`, `HERB_CATALOG`, and `_BIOME_PRETTY`, while `_bind_facts` (`DUNGEON_DENIZENS`) pairs monsters with their real dungeons and specimens with their real biomes so rumors stay truthful.
  - `build_biome_context(biome_id)` overrides `#local_fish#`, `#local_mineral#`, and `#local_herb#` with species native to the speaker's biome.
  - `build_emergence_context(emergence, npc_id=..., in_tavern=...)` injects live simulation state (`#recent_rumor#`, `#notice_rumor#`, `#market_rumor#`, `#item_fashion#`, `#top_treasure#`, `#alchemy_rumor#`, `#ecology_rumor#`, `#delve_rumor#`, `#astral_rumor#`, `#weather_rumor#`, `#world_pulse#`, `#faction_rumor#`, `#festival_rumor#`, `#far_shore_rumor#`, `#career_rumor#`, `#guild_champion#`, `#outpost_rumor#`, `#card_tourney_rumor#`, plus `#pantry_status#` when stock is low); `#daily_special#`, `#darts_champ#`/`#dice_champ#`, and `#social_gossip#` are scoped to tavern speakers alongside personal `#mini_arc#`.

---

## 4. World Calendar & History Chronicle (`core/history.py`)

- **`WorldCalendar`:** Starts a new save at `Year 0, Day 0` and persists across restarts (`DAYS_PER_YEAR = 100`, `HOURS_PER_DAY = 24.0`, four 25-day seasons starting in Spring). Advances alongside `time_of_day` whenever clock speed `> 0`.
- **`WorldHistory`:** Ring buffer (`MAX_HISTORY_ENTRIES = 300`) of `HistoryEntry(year, day, hour, category, text, importance)` across `HISTORY_CATEGORIES = ("all", "travel", "inn", "gathering", "world", "economy")`, plus `major` retention (`MAX_MAJOR_ENTRIES = 120` for `importance > 0`). `to_dict()` / `load_dict()` persist the calendar while entries and price series stay session-only.
- **UI (`HistoryBookUI` in `ui/history_book_ui.py`):** Readable at the central lectern inside **Crownwatch Library** (and outside the library when opened via menus; driven from `tick`), adding **Economy** (7-group price chart), **Treasures** (top-20 `ItemMarket` lots), and **Standings** (Guilds and Frontier War-Table) tabs.

---

## 5. Recipes

### Recipe A: Adding a New Overworld Explorer Persona
Open `assets/npcs/mmo_sim.py` and append a `WandererProfile` to `_RAW_WANDERER_ROSTER` (around L150–L720):
```python
WandererProfile(
    handle="mesa_marigold",
    home_biome="mesa",
    fishing_level=5,
    cloak_rgb=(224, 118, 62),
    scarf_rgb=(92, 224, 212),
    pack_rgb=(132, 86, 52),
    hat_rgb=(176, 128, 72),
    role="roamer",
    waypoints=((12.0, -8.0), (16.5, -14.0), (8.5, -16.5)),
    personality="chill",
    gender="female",
    hair_rgb=(96, 52, 34),
    hat_style="feather_cap",
    outfit_style="vest",
    pack_style="herb_basket",
),
```
Then register the handle everywhere explorers take part in the world:

| Where | What to add |
| :--- | :--- |
| `core/explorer_roster.py` | The handle in `WANDERER_HANDLES` and under its home biome in `_HOME_ROSTERS` (must match `home_biome`). |
| `assets/npcs/explorer_gear.py` | An `EXPLORER_LOADOUTS` entry. For heavy weapons set `focus=(...)` so the auto-spent stats can meet the requirements. |
| `core/market.py` | A `GATHERERS` role and rate. Lower the other rates for that good so total supply is unchanged. |
| `core/frontier_outposts.py` | The handle in `_BIOME_WANDERERS`, so they defend nearby forts. |
| `core/emergence.py` | The handle in `VISITING_EXPLORER_POOL` (inn visits, and with them the tavern card tables); optionally a `DEFAULT_RELATIONSHIPS` entry. |

Finally update the roster and loadout counts asserted in `tests/test_living_world_tooling.py` and `tests/test_combat_spells.py`.

### Recipe B: Adding a Stationary Townsfolk NPC
1. Create a factory or entry in `assets/npcs/townsfolk.py` (e.g. inside `make_crownwatch_librarians()` or a new `make_crownwatch_blacksmith()`):
   ```python
   TownsfolkNPC(
       npc_id="smith_torin",
       name="Master Torin",
       title="Village Blacksmith",
       role="artisan",
       zone="crownwatch",
       x=2.0, y=0.0, z=3.5,
       facing_deg=180.0,
       robe_primary_rgb=(94, 62, 42),
       robe_accent_rgb=(186, 142, 68),
       hair_rgb=(54, 42, 36),
       hair_style="braid",
       held_item="none",
       dialogue_lines=(
           "Crownwatch steel holds an edge from here all the way to Obsidian Caldera.",
           "Bring plenty of torches if you're heading down into Shattered Keep.",
       ),
   )
   ```
2. Append the `TownsfolkNPC` to the interior's `self.npcs` list (e.g. `LibraryWorldData.npcs` or `TempleWorldData.npcs`)—its scene (`LibraryScene` / `TempleScene`) automatically builds a `TownsfolkVisual` and `[F]` automatically speaks its `dialogue_lines` in a wrapped speech bubble + Dialogue chat tab!

### Recipe C: Adding Dialogue Grammar Atoms & Templates
Open `core/dialogue_grammar.py`:
1. Add new vocabulary atoms to `BASE_RULES` (`L96`):
   ```python
   "trail_snack": (
       "honeyed oatcakes",
       "dried canyon jerky",
       "roasted pine nuts",
       "spiced apple rings",
   ),
   ```
2. Reference `#trail_snack#` (or `#a:trail_snack#`) inside explorer or tavern origin templates (`EXPLORER_RULES` / `TAVERN_PATRON_RULES` around L220–L350):
   ```python
   "Packed #trail_snack# and #gear_note# before hiking out toward #biome#.",
   ```

### Recipe D: Adding a New Regional World Pulse Condition
Open `core/emergence.py` (`L348`) and append a `WorldPulseCondition` to `WORLD_PULSE_CATALOG`:
```python
WorldPulseCondition(
    pulse_id="taiga_berry_flush",
    biome_id="taiga",
    biome_name="Boreal Taiga",
    title="Frostberry Flush",
    rumor="an early frost in Boreal Taiga turned the wild berries luminous",
    effect_kind="herb_shiny",  # "fish_fast" | "herb_shiny" | "bonus_copper" | "mine_fast"
),
```
Because `"herb_shiny"` is already wired into `_handle_herb_button()` in `main.py` (`em.has_pulse_effect(biome, "herb_shiny")`), it immediately grants live gameplay bonuses and tavern rumors!

### Recipe E: Tuning the Background Market
The NPC trade loop lives in `core/market.py` (see doc 08, section 5b). To add a tradable craft chain, add a `Crafter(actor, name, inputs, output, rate)` to `CRAFTERS`; to add a shock, append a `MarketEvent` to `EVENT_CATALOG`. Price remarks reach chat automatically through `build_emergence_context` (`#market_rumor#`, `remark_for`) and never toast.

### Recipe E1: Virtual Explorers (`core/virtual_explorers.py`)
`EmergenceManager.virtual_explorers` (`VirtualExplorerSim`, persisted via `to_dict`/`load_dict` in the emergence save blob) is a zero-GPU pool of `DEFAULT_POOL_SIZE = 300` LOD 2+ explorers (no Ursina entities, no VRAM) that gives the world latent-MMO atmosphere. Explorers are bucketed into `SLOTS_PER_HOUR = 60` phase-wheel slots so each tick processes only the explorers whose slot elapsed (no top-of-the-hour spikes; `tick_hours` caps catch-up at `MAX_SLOTS_PER_TICK`). They gather in biomes (`BIOME_KEYS`), migrate away from depleted ecology pools (`_biome_abundance`, `_maybe_migrate`, migration waves), supply `VIRTUAL_SUPPLY_SHARE = 0.80` of the market's ~15.1 raw units/hr baseline (the other 20% stays on the LOD 1 `core.market.GATHERERS`), clear notices older than `STALE_NOTICE_HOURS = 72`, and up to `DEFAULT_CHAT_ELIGIBLE = 100` of them can queue `VirtualChatCandidate`s (`MAX_PENDING_CHATS = 12`, `pop_chat_candidate`) for real simulated events (stale notice claims, ecology-depletion migrations, and ≥12% market price swings). Economy chatter is shown in a dedicated Economy chat filter tab with dark-green styling (`last_line_is_economy` on visitor NPCs). Deterministic via `hash_stable` (crc32).
- **Hunters (PR #468):** about 4.5% of the pool has `affinity_good = "hides"` and the `hunt` activity (appended last in `ACTIVITY_KEYS`, which is saved by index), working the `taiga`, `alpine`, `dark_forest` and `valley` biomes. Only born hunters consider hides when migrating, so a price spike cannot pull a crowd into the small market. Ecologically, hunting draws very lightly (`NPC_DRAW["hides"] = 0.005`) from `monster:small_game` and `monster:predators`. Guild scoring weighs `hunt` in `ACTIVITY_WEIGHT`, and hunters clear `defeat_monster` notices. Keep `TARGET_RAW_SUPPLY_PER_HOUR` at 15.1: raising it for hunters pushed the other raw prices down when they switched trades. Older saves take up hunting gradually.
- **Shared roster & delve state persistence:** the 35 named LOD 1 handles, their home biomes and the townsfolk names live once in `core/explorer_roster.py` (`WANDERER_HANDLES`, `WANDERER_HOMES`, `TOWNSFOLK_NAMES`); `emergence`, `living_dungeons` and `virtual_explorers.RESERVED_HANDLES` derive from it (`tests/test_explorer_roster.py` checks it against `WANDERER_ROSTER`). `VirtualExplorerSim.to_dict()` extends compact `"st"` rows backwards-compatibly to 6 elements whenever an explorer has active mid-delve `away_hours` or unbanked guild `bonus_deeds` (PR #416). Add a new Wanderer persona in `explorer_roster.py` too.
- **Explorer savings (PR #463):** `VirtualExplorer.savings_copper` is the balance behind auction bids, buyouts, listing fees and sales; `purse_copper` stays gathering working capital. It starts at `(SAVINGS_START_MIN 1500 + hash_stable("savings:<handle>") % SAVINGS_START_SPAN 6000) * skill`, grows by `SAVINGS_PER_HOUR` 25 x skill in each non-idle hour at home, and wages stop at `SAVINGS_CAP` 20,000 (sales can exceed it). Persisted as the `"sv"` list in `to_dict()`; older saves keep the seeded starting value.
- **Day/night rhythm:** `rhythm_factor(hour_of_day, phase_slot)` (mean exactly 1.0, `NIGHT_REST = 0.55`, `TWILIGHT_REST = 0.85`, per-explorer offset up to +/-1.6 h) scales gather output and guild scoring; `tick_hours(..., hour_of_day=)` gets the calendar hour from `EmergenceManager`. Kept gentle on purpose: supply is price-sensitive, so a deep night trough puts an exploitable daily cycle (~14.6% peak-to-peak at 0.25) into vendor prices (~8.6% now).
- **Guild loyalty:** `GuildSim.bind` installs `loyalty_focus(ex)`; `_maybe_migrate` multiplies the guild focus trade's score by `GUILD_LOYALTY_BIAS = 1.18`, and trade-focus (Wayfarers) members break to trade more often (20%) and return less (25%).
- **Delve crews:** `VirtualExplorer.away_hours` / `bonus_deeds` are transient (not saved). While `away_hours > 0` an explorer neither gathers, migrates nor chats (`_step_explorer` returns early).

### Recipe E2: Alchemy in the Emergence Loop
Alchemy reaches the living world in four places (details in chapter 04 §2.5): (1) **Market**: the `elixirs` good (brewed potions and reagents, `good_for_item` maps `alchemy_potion` and `reagent` to it; the old Healing Potion stays `tonics`) is crafted by Mireille, Bog-Witch Maren (given a purse) and Halvar from herbs plus a little ore, with demand from the population, `elixir_rush`/`stillroom_fire`/`spirit_glut` shocks and `SEASON_DEMAND["elixirs"]`; ecology scales it through the road-safety multiplier, and its herb draw makes herb prices (and so gatherer output and `herb:<biome>` pools) respond. (2) **Pulses**: `brew_quint` (`fen_witchlight`, `alpine_clear_melt`) raises campfire Quintessence odds via `brew_quintessence_bonus(biome)`. (3) **Explorers/chat**: new chronicle lines, `_HERB_DONE_LINES` and biome asides, Maren's dialogue, and `#alchemy_rumor#` (`alchemy.sample_alchemy_rumor`: which herb is rich in which aspect). (4) **Loot**: venomous and restless monsters leave reagents.

**Explorer barter:** `ensure_explorer_resources` (`core/explorer_trade.py`) also stocks hides for explorers whose `GATHERERS` role is `hides`, and `hide_*` ids count as persistent resources.

### Recipe F: Realm Ecology & Seasons
`core/ecology.py` (`EmergenceManager.ecology`) holds ~40 shared guild populations: `monster:<pollinators|small_game|grazers|predators|raiders|shorelife>`, `fish:<biome>`, `herb:<biome>`, `mineral:<deposit_type>`. It advances in whole in-game hours from `tick_game_hours` (before the market), with the season taken from `WorldCalendar.season` (`core/history.py`: 4 x 25 days; Day 0 = spring). Pools are logistic toward `cap x season x food-web multiplier`: predators need game, game/grazers need herbs and are released when predators are scarce, herbs need pollinators and suffer overgrazing, shore life needs fish, raiders need livestock. Immigration is slow for predators/grazers/raiders, so a cull takes ~3 in-game weeks to heal.
- **Writers:** `note_harvest` (fish catch, herb gather, ore strike), `note_monster_kill` / `sync_kills` (~1 Hz reconciler via `EmergenceManager.tick_ecology_spawns`), `note_npc_harvest` (market gatherers).
- **Overworld respawns (PR #481):** every fallen overworld monster earns a `SpawnTicket`, saved with the game. `main` calls `bind_roster(world_data.monsters)` at startup, so those still waiting stay dead after a reload, and saving runs `sync_kills` first. Pooled species wait their pool's `respawn_hours` and a hunted-out pool still trickles back (`MIN_SPAWN_HEALTH`); other roster monsters wait `WILD_RESPAWN_HOURS` (48). Nothing returns within `RESPAWN_CLEARANCE` (30u) of the player. `NEVER_RESPAWNS` (loot chests), world bosses and Blood Moon undead get no ticket.
- **Readers:** `regrowth_mult` (herb node timers, ore vein reform), `rarity_weight` / `bite_mult` (fish and mineral rolls), `spawn_weight(s)` (seasonal spawn table gating `SpawnTicket` respawns of killed wild monsters; frogs, lizards, snakes and butterflies do not return in winter), `supply_mult` (exponent `0.52`, softer winter herb curve, and `mesa`/`badlands` added to herb `GOOD_BIOMES` in `core/virtual_explorers.py`, PR #411) / `demand_mult` (market; herb spoilage `0.015`). Professions find it through `core.ecology.active_ecology()` (installed in `main.py`); with none installed everything is neutral.
- To track a new wild species add it to `MONSTER_POOL`; new fish/herb biomes or deposit types need a pool (`tests/test_ecology.py` checks catalog coverage). Season/collapse lines go to the chronicle only and ecology remarks to chat via `#ecology_rumor#`; never toast.

### Recipe G: Guilds, Moots (`core/guilds.py`)
`EmergenceManager.guilds` (`GuildSim`, persisted under `"guilds"`, bound to `virtual_explorers`) assigns every virtual explorer to one of **six guilds** (`GUILD_SPECS`: `deepdelvers`, `ironvein`, `tidecallers`, `lanternreed`, `greenhand`, `wayfarers`) deterministically via `hash_stable("guild:" + handle)` (no saved membership). Each in-game hour it scores members' actual current activity (`ACTIVITY_WEIGHT`: mine `1.0`, fish `1.005`, herb `1.01`, hunt `1.005`, chop `1.005`, trade `0.975`, idle `0.15`; an explorer on a delve crew scores `DELVE_WEIGHT = 1.1`; all scaled by `rhythm_factor`). Guild Moot points are normalized by roster mean skill (`pts / avg_skill[gi]`, PR #411) so random skill draws never create a permanent dynasty. The focus bonus is a **shared guild credit**: `FOCUS_BONUS = 1.5` scaled by `(FOCUS_REF_SHARE / share of the guild on-trade)^1.0` clamped to 0.6-1.6 (`FOCUS_REF_SHARE = 0.38`), so a guild that is mostly on-trade earns less per head.
- **Moots:** every `MOOT_HOURS = 120.0` (5 in-game days) guilds are ranked **per member** (`standing_score`, not raw points, so roster size cannot decide a Moot), podium renown (`PODIUM_RENOWN = (3, 2, 1)`) and titles are awarded, and the result is chronicled. A win-streak handicap (`STREAK_HANDICAP = 0.07` per consecutive title, max 3, saved as `"ws"`) rotates winners; a 3rd straight title is named in the Chronicle line. Mid-moot lead changes are chronicled only after `LEAD_CHANGE_MIN_HOURS = 24` and a `LEAD_CHANGE_MARGIN = 4%` lead (earlier churn is silent; `LEAD_CHANGE_COOLDOWN_HOURS = 12.0`).
- **Balance reference:** a 16-seed x 16-Moot simulation gave winner shares of ~10-28% (even = 16.7%) and a longest streak of 2; per-guild per-member offsets within ~+/-2%.
- **Named explorers:** `note_guild_points(handle, points)` credits a wanderer's guild for a world-event victory. The personal Realm Deeds score and its Realm Leaders board were retired in PR #571; the Chronicle's **Standings** tab shows guilds and the Frontier War-Table.

### Recipe H: Living Dungeons, Astral Tides & Weather Fronts (PR #361)
Three zero-GPU hourly simulations owned by `EmergenceManager` (and persisted in `emergence.to_dict()`):
- **Living Dungeons (`core/living_dungeons.py`, key `"living_dungeons"`):** `DUNGEON_SPECS` (`DungeonSpec`) is also the canonical metadata table for all 10 delves: the 9 roguelike dungeons plus **Old Cinderstead** (`cinder_city`, tier 3), the only entry with `roguelike=False` (`dungeon_id`, `name`, `adjacent_biome`, `tier`, `seed_offset`, `landmark_id`, `return_zone`, `exit_label`, `exit_toast`, `outdoor_sky`, `roguelike`). Code that generates rooms must iterate `ROGUELIKE_DUNGEONS`, never `DUNGEON_SPECS`; that shorter tuple is what feeds `DUNGEON_EXIT_BIOME_LABELS` (`core/interactions.py`), dungeon seeds and `tools/qa/zones.py`. The table also drives `enter_tomb()` / `exit_tomb()` (`main.py`). Hourly simulation tracks `disturbance`, `loot_saturation` (0.55–1.60), and `infestation` (0.55–1.50) across all 10 specs. Off-screen **delve crews** (`_pick_crew`: 2-4 home explorers, most skilled go down; `_apply_crew`) delve every `DELVE_INTERVAL_HOURS = 5.0` (shorten it when adding a delve, or every dungeon grows more infested) and are away 4-7 h (cleared), 3-5 h (retreated) or 8-12 h with -25% purse (wiped); cleared crews bank `CLEAR_DEED_PER_TIER = 3` x tier guild deeds each (`RETREAT_DEED = 1`). `_run_offscreen_delve` picks dungeon and crew, `_resolve_delve` rolls the outcome. Outcomes: clearing reduces loot/infestation, retreating generates rumors, and wiping marks a high-tier `ItemMarket` lot as `lost_in = dungeon_id` (capped at `MAX_LOST_LOTS = 3`) so the player can recover it from a deep `LootChest`.

Clearing a room in the active dungeon also calls `LivingDungeonsSim.note_player_room_clear()` once per room (`main._note_room_cleared`), raising `disturbance` and lowering `infestation`. Old Cinderstead has no rooms, so an emptied ward or the Basilica counts as three (`rooms=ROOMS_PER_STRETCH`, `core/cinder_life.py`), provided the player or a companion killed someone there. Its `infestation_band` adds guardians to the wards (ids end in `INFESTATION_SUFFIX = "~inf"`), and kills inside it count toward a `Purge` bounty with `target_biome = "cinder_city"`.
- **Astral Tides (`core/astral.py`, key `"astral"`):** 14-day lunar cycle (`New`/`Waxing`/`Full`/`Waning Moon`), 25-day elemental tide (`nature`, `fire`, `water`, `shadow` — nudging spell/edge damage and matching `ItemMarket` collector affixes), and rare deterministic ~20–26h alignments that are **mutually exclusive by dominant element** (`Solar Conjunction` on fire, `Lunar Eclipse` on shadow, `Aether Convergence` on nature/water; PR #411 anti-clumping). Feeds staff charge refresh, Cantor Orin's fee, Alchemy Quintessence odds, and Madame Sybil's forecasts.
- **Traveling Weather Fronts (`core/weather_fronts.py`, key `"weather_fronts"`):** 2–3 drifting fronts (`storm`, `heatwave`, `coastal_fog`, `early_frost`) weighted by season, plus per-biome `rain_soak` hydrology. Couples into fishing bite speed, herb regrowth/shiny bonus, ecology pools, virtual explorer biome comfort, combat elemental nudges, and subtle atmospheric fog/sun tints.

### Recipe I: Explorer Gear, Roaming & Peer-to-Peer Trading
- **Bucketed 5-Slot Catalog Gear & Proximity Streaming (`assets/npcs/explorer_gear.py`, `assets/npcs/mmo_visuals.py`):** all 35 `WANDERER_ROSTER` explorers wear real `ITEM_CATALOG` items across all **5 armor slots** (`head`, `chest`, `legs`, `hands`, `feet`) plus weapon/shield (`EXPLORER_LOADOUTS`: 11 caster / 12 leather / 12 fighter; buckets are organizational only). `build_explorer_gear` allocates the lowest character level whose auto-spent stat points satisfy every item's requirements (`CharacterProgression` + `Inventory`); `WandererVisual._refresh_gear` repaints and batches static bone/equipment primitives (`batch_rig_static_bones`, `batch_entity_group_by_parent`) when `gear.revision` increments. `MMOVisuals._sync_streamed_wanderers` proximity-streams `WandererVisual` rigs with hysteresis (`WANDERER_SPAWN_RANGE = 66.0`, `WANDERER_DESPAWN_RANGE = 92.0`, `0.5 s` cadence) and destroys all outdoor wanderer rigs on `set_world_visible(False)` when entering interiors or dungeons.
- **Obstacle-Aware Steering & Walled-Fort Gate Routing (`core/steering.py`, `core/fort_paths.py`, `assets/npcs/mmo_sim.py`):**
  - **Zero-RNG Obstacle Detours (`core/steering.py`):** Fighting explorers (`MMOSimulator.update_world_event_combat`, `update_skirmishes`), fort troop patrols (`update_outpost_troops`), monsters (`Monster.steer`), and party allies share `steer_step(walker, world, tx, tz, step, radius, detour=...)` and `face_detour(walker)`. When forward progress over `0.45s` falls below `30%`, `WalkerNav` probes clear lateral feelers (`55°/90°/125°`, backing out after 3 failed detours) and scales `nav.pace` (`0..1`) so blocked rigs never march in place, while drawing zero RNG. Strolling explorers pass `detour=False` and pick a fresh waypoint when `nav.stuck` triggers (visiting friendly forts at `gather_world_pos(site)` on the South apron).
  - **Fort Gate & Corner Pathfinding (`core/fort_paths.py`):** For any closed T3–T5 fort (`FortEnclosure.level >= 2`), `FortPaths` precomputes a 7-node gate-and-corner Floyd-Warshall visibility graph; `WorldData.fort_waypoint(x, z, tx, tz)` routes `MMOSimulator._step_toward`, garrison patrols, and `FrontierSkirmishSession._move_sp_toward` cleanly through the South gate or around outer corners so walkers never press into fort curtain walls. Annexes count as wall, and the corner nodes lie outside them.
- **Peer-to-Peer Trading (`core/explorer_trade.py`, `ui/explorer_menu_ui.py`):** pressing `[F]` within `EXPLORER_INTERACT_RADIUS = 4.2` opens the unified compact `NpcContextMenuUI` (`ui/npc_context_menu_ui.py`) to talk or trade. Explorers have seeded `coin_purse` and `resources`, accept trade offers at `TRADE_INIT_ACCEPT_CHANCE = 0.72` (refusals impose a 600–900 s cooldown, extended by pestering up to 1200 s), rarely offer equipped gear (`EQUIPPED_GEAR_OFFER_CHANCE = 0.08`, requiring a comparable replacement whose requirements they meet), and hide exact trade value in favor of full hover item tooltips (PR #371, #374). The purse grows with the explorer's real level (`explorer_level(sp)`, which reads `ExplorerGear.char_level`), and the same level sets the strength of their cards and of card duels against them.
- **Restocking Card Stashes (`core/explorer_cards.py`, key `"explorer_cards"`, PR #533):** `ExplorerCardStock` gives each explorer 1–2 new cards every `RESTOCK_HOURS = 48`, on their own schedule, and drops the oldest beyond `STASH_CAP = 5`. Each restocked card has a 1.2% Holo chance (`EXPLORER_HOLO_CHANCE`) at any level; level only caps card power. An explorer holding a Holo puts it up as their offer 25% of the time (`HOLO_SHOW_CHANCE`), which works out to about 1 trade in 75. Restocks are computed lazily when a trade opens, from `(salt, handle, restock number)`, so reloading never rerolls them, and `capture()` saves what each trade left behind so a bought card stays bought.
- **Overworld Card Games (`core/card_meets.py`, key `"card_meets"`, PR #533):** near the player, two free explorers who meet may walk to a crate, sit and play for 22–34 s (`MMOSimulator._scan_card_meetings`, states `card_walk` → `card_ready` → `card_game`; `WandererVisual._update_card_table` draws the crate and cards). Fort raids, boss parties and undead break the game up. Elsewhere `CardMeetSim.tick_hours` rolls one quiet meeting chance per biome and hour (about 1.5 games a day in total) and skips explorers reported by `note_onscreen`, so nobody plays two games at once. Both paths settle through `CardMeetSim.play`: a small stake (or a friendly game when a purse is short), moods, relationship and career wins. Never toasts.
- **The Pinecrest Card Cup (`core/card_tournament.py`, key `"card_tournament"`, PR #534):** zero-GPU seasonal 8-player 1v1 single-elimination tournament (`Quarterfinals → Semifinals → Final`) hosted at The Pinecrest Inn on season Days `20, 45, 70, 95` at `14:00` (offset from the 4 seasonal festivals), seeded deterministically via `crc32`. Players register with Bramwell (`100c` entry fee; `50c` pre-start withdrawal refund; walkover forfeit if a round expires unplayed; a drawn match is replayed with at least `REPLAY_WINDOW_HOURS` left; leaving the table once a card is down concedes, and so does quitting the game: `player_match_started` is saved as `pmid` and turned into a forfeit on load; the round clock waits while `player_seated`, PR #540) and play real 1v1 Bestiary Cards matches across rotating dining tables, keeping cards won along the way; 1st place wins `600c` + a guaranteed Holographic rare card (`ChampionReward`). When unregistered, the bracket still runs visibly in the inn (flagging competing explorers `in_tavern`, spawning `role="tournament"` NPCs and spectators in `TavernWorldData`, and rendering tournament decor) and resolves silently over in-game hours with Chronicle entries (`category="inn"`, zero toasts per the emergence silence rule). `edition_label` ("Spring Pinecrest Card Cup (Year 1, Day 21)") and `TOURNAMENT_SHORT_NAME` take an article in front; `TOURNAMENT_NAME` already has one. Tests: `tests/test_card_tournament.py`, `tests/test_card_table_smoke.py`.

### Recipe J: Auction House & Vendor Hooks in Emergence (PR #383, #384)
- **Live Bidder Pool:** `EmergenceManager` wires `self.item_market.auction.explorer_source = lambda: self.virtual_explorers`, so virtual explorers bid on listings alongside named `PATRONS`, spending their own `savings_copper` (chapter 08 §5c).
- **Chronicle Feed:** `EmergenceManager.tick_game_hours` drains `self.item_market.auction.pop_chronicle()` into `WorldHistory` under `category="economy"` for Renowned+ sales and new House records.
- **Public Collector Trades:** ~65% (`AUCTION_LIST_SHARE = 0.65`) of `ItemMarket._trade` calls list a collector `Lot` publicly at the Crownwatch Auction House instead of settling privately (with prestige warm-up ramps `renowned_ramp`/`sacred_ramp`/`high_val_ramp` in `core/item_market.py`, PR #411, so House records climb across all four seasons rather than peaking in week 1); when the listing closes, `ItemMarket.record_sale` drifts the lot's value, tastes, and buzz as before.
- **Tavern Records Pacing (`core/emergence.py`, PR #411):** Tavern Darts uses a right-skewed tail distribution (`68 + round(48 * random()**2.6)`) and Poker Dice tracks per-game win streaks with a gentler mood edge (`±0.04`) so Pinecrest records climb organically across seasons.
- **Specialty Vendors as Market Actors:** Vendors defined in `assets/npcs/vendors.py` with `craft_rate > 0` auto-join `core.market.CRAFTERS`, and vendors with `estate > 0` auto-join `core.item_market.PATRONS` (so they bid at the Auction House and consign won pieces to their shelves via `AuctionHouse.vendor_finds`).
- **Guild Moot Pricing:** A vendor's `guild` loyalty nudges their prices by `-2%` when that guild leads the current Moot and `+2%` when in last place.
- **Ambient Remarks:** Auctioneer Perrin's `remark` mentions the dearest lot, last sale, and House record; `vendor_remark` feeds `_npc_talk_line`.

### Recipe K: Player-Driven Background Economy Loops (Work Orders, Consignment, Inn Stations, Caravans, Services)
Four zero-GPU hourly simulations integrated into `EmergenceManager.tick_game_hours` (pricing caps and yield formulas live in chapter 08 §5c–5d):
- **Delve Supply Consignment (`core/auction_house.py` `SupplyLot`, `core/living_dungeons.py`):** Off-screen delve crews buy player-consigned potions, stews, whetstones, crystals, and ammo from the Auction House **Supplies** tab before entering dungeons, lowering wipe/retreat danger by up to `0.14` and crediting `claims`.
- **Crafter Work Orders & Shortage Bounties (`core/work_orders.py`, key `"work_orders"`):** Nine specialty crafters (incl. Bog-Witch Maren's 10h *Cauldron Brew*, paced by Lantern Fen herb abundance) accept raw `ore`/`herbs`/`fish`/`hides`/`wood` + fee for 8–16h commissions while feeding `MarketSim` stock, and post live **Shortage Bounties** (`index >= 1.18`, 12h cooldown) paying copper + Guild Deeds. Starting any side job prompts `SideJobConfirmModal` first.
- **Pinecrest Inn Passive Stations (`core/inn_stations.py`, `core/inn_stations_site.py`, `world/inn_stations_visuals.py`, key `"inn_stations"`):** Permanent room owners can install a **Herb Drying Rack**, **Elixir Aging Cask**, **Smelting Crucible** and **Apiary Beehive** behind The Pinecrest Inn (`[F]` outdoors or via Bramwell), refining `profile.inn_stash` hourly while consuming stashed herbs/`rg_fen_dew` or ores.
- **Mercenary Supply Runs & Trade Caravans (`core/caravans.py`, key `"caravans"`):** Dispatched at Captain Vane (`180c` 4h ecology-scaled Supply Runs; `350c` 6h market/raider/weather-scaled Trade Caravans including `taiga_hides` and `forest_timber`, with ambush risk halved by a living hired mercenary); ambushed cargo feeds `CaravanSim.pop_seized()` into the Greenwood Fence (Recipe N).
- **Data-driven vendor services (`core/vendor_services.py`):** `VendorProfile.services` unlocks counter services such as `potion_aging` (Bog-Witch Maren: Draught → Tincture → Elixir, feeding herbs into `MarketSim`).

---

### Recipe L: World Events & World Bosses (`core/world_events.py`)

`core/world_events.py` implements a **reusable, zero-GPU, hourly world-event director** owned by `EmergenceManager.world_event_sim` (persisted in `emergence.to_dict()` under `"world_event_director"`, keeping the older `"world_events"` rumor ring untouched). Any realm-wide world encounter is defined as a pure-data `WorldEventSpec` registered in `EVENT_SPECS`, and `WorldEventSim` drives its shared lifecycle across the 35 named `WANDERER_HANDLES` explorers. Interest in leading or joining is scaled against `INTEREST_REF_ROSTER = 25`, so a bigger roster does not swell the parties.

Two ~weekly world bosses are registered in `EVENT_SPECS` and rotate automatically (`_advance_next_spec()` advances `state.spec_id` whenever the active boss is slain or withdraws, while keeping `spec_id` pinned if an unbeaten boss lingers after a wipe or disband):
1. **Ogre Warlord** (`OGRE_WARLORD_SPEC`, `event_id="ogre_warlord"`, `boss_species="ogre_warlord"`, `boss_id="world_boss_ogre_warlord"`) in the **Petrified Badlands** (`boss_pos = (-142.0, 30.0)`, `meet = (-156.0, 30.0)` beside the two chests on the Badlands ridge, `power_needed = 4.2`, `boss_hp_ref = 5200`).
2. **Yeti Patriarch** (`YETI_PATRIARCH_SPEC`, `event_id="yeti_patriarch"`, `boss_species="yeti_patriarch"`, `boss_id="world_boss_yeti_patriarch"`) in the **Alpine Snow Peaks** (`boss_pos = (94.0, 136.5)`, `meet = (106.0, 122.5)` on the snow ridge below the Yeti Lair, `power_needed = 4.5`, `boss_hp_ref = 5600`, `party_deed_points = 65.0`, `player_deed_points = 165.0`, `copper_pot = 960`).

#### Lifecycle State Machine

```mermaid
stateDiagram-v2
    [*] --> dormant
    dormant --> recruiting : "spawn_countdown <= 0 (boss spawns + global chat & toast)"
    recruiting --> dormant : "party < min_party (unanswered) OR underpowered reconsider"
    recruiting --> mustering : "party >= min_party (and nerve roll passes if ratio < 1.0)"
    mustering --> engaged : "muster_left <= 0 (pre-roll seeded win/wipe outcome)"
    engaged --> dormant : "off-screen fight_left <= 0 OR live fight completes (varied ~26–74s)"
    recruiting --> dormant : "player slays boss (note_boss_slain)"
    mustering --> dormant : "player slays boss (note_boss_slain)"
    engaged --> dormant : "player slays boss (note_boss_slain)"
```

- **Deterministic Seeding:** All recruiting, nerve (`"nerve"`), and fight (`"fight"`) rolls use `_seeded(spec.event_id, state.serial, ...)` (`zlib.crc32`, never `hash()`), so reloading a save can never re-roll an active event's party or fight outcome.
- **Explorer Combat Skill (`explorer_skill(handle)`):** Deterministic `0.70–1.40` strength per named wanderer derived via `crc32("wev|" + handle)` with zero saved state.
- **Recruiting (`recruit_hours = 6`):** Each game hour, free explorers roll `lead_interest * skill` (`0.014`) to step up as leader, then `join_interest * skill` (`0.034`) to join up to `max_party` (`6`). Recruited members' rigs vanish from their normal overworld patrol via `SimulatedPlayer.event_away`.
- **Closing & Underpowered Nerve Check:** Fewer than `min_party` (`3`) disbands as unanswered. Otherwise `ratio = sum(explorer_skill) / power_needed` (`3.0`). A full-strength party (`ratio >= 1.0`) always musters; an under-strength party flips `UNDERPOWERED_GO_CHANCE = 0.5` — either going anyway (with lower `win_chance() = clamp(0.7 * ratio^2, 0.03, 0.92)`) or reconsidering and disbanding.
- **Off-Screen vs. Live Fight (`main.py` `_update_world_event`):**
  - When `mustering` (`muster_hours = 3`) ends, `_engage()` pre-rolls `outcome` (`"win"` or `"wipe"`).
  - If the player is away, the fight resolves off-screen after `fight_hours = 1`: a win kills the boss, logs the Chronicle victory, and queues `pop_victors()`; a wipe leaves the boss chipped to `WIPE_BOSS_FLOOR = 0.6` HP and lingering for `linger_hours = 30` before withdrawing unbeaten (`_boss_withdraws`).
  - If the player is in the overworld within **`80u`** of `spec.meet` while `phase == "engaged"`, `main._update_world_event` calls `sim.begin_live_fight()` and stages the party via `MMOSimulator.apply_event_party(sim.away_handles(), present)` (`party_stand_positions()`). Every frame while live, `MMOSimulator.update_world_event_combat(boss, dt, spec.meet, sim.present_handles(), sim.retreated_handles())` drives the explorers generically against any world boss: active members charge from `spec.meet` into a flanking arc (`boss.collision_radius + 1.85`), swing on staggered cooldowns (playing `fight_swing` animations, flashing `boss.hit_flash_timer`, and resetting `boss.since_hit` to pause out-of-combat regen), drop occasional battle/retreat callouts, and peel back toward `spec.meet` when listed in `retreated_handles()` (staggered retreats on a wipe; occasional mid-fight breather on a win). When the boss is not engaged with the player side, it turns and swings back at the party (`attack_swing_timer` / `attack_cooldown`). Meanwhile `advance_live_fight(dt)` paces the boss's HP over a seeded per-attempt `live_duration` (~32–74s for wins, ~26–66s for wipes, scaled by `ratio`) using a monotonic wave-modulated curve (`live_boss_hp_frac()`) down to `0%` (win) or a seeded `live_wipe_floor` (~22–84% on wipe); player damage stacks on top. Leaving **`110u`** aborts back to off-screen resolution (`abort_live_fight`).
  - If the player kills the 3D boss directly at any phase, `sim.note_boss_slain(by_player=True)` ends the event immediately and chronicles the solo or joint kill.
- **Explorer Party Hooks (`assets/npcs/mmo_sim.py`):** `SimulatedPlayer` adds `event_away` (hidden like `in_tavern`), `event_hold` (assigned to a world-event encounter), `event_combat_timer` (keeps running/swinging poses active during `update_world_event_combat` while holding steady when idle/lingering), `event_home` (saved pre-event `(x, z)`), and `event_linger` (`EVENT_LINGER_SECONDS = 6.0` after dismissal before returning home).
- **Spawning & Ecology Invariant:** The world boss is **never** placed in `WorldData` static spawns and has **no** `EcologySim` pool (no respawn ticket). `main._update_world_event` spawns/removes the single 3D instance directly from `sim.boss_alive` (`spawn_monster(spec.boss_species, spec.boss_id, ...)`).
- **Announcements, Rumors & Testing:** Announcement emits one global system chat line (`ANNOUNCE_RGB`) + toast (`4.2s`) and a `"world"` Chronicle entry; explorer banter uses `JOIN_CHAT_RGB`; `sample_rumor()` supplies ambient NPC lines while active; `/worldevent [spawn [event_id] | list | party | status | skip | win | wipe | clear]` (alias `/we`) drives the director directly from chat (e.g. `/worldevent spawn yeti_patriarch`). Rewards: see below. Tests: `tests/test_world_events.py`, `tests/test_world_events_smoke.py`.

#### Rewards & Moot Points

- **Named party points:** on every resolution `WorldEventSim._finish` -> `_award_party_points` credits each party member's guild with `party_moot_points` (60–65) x `explorer_skill` (leader x`leader_moot_bonus` 1.25; a wipe pays `wipe_moot_fraction` 0.15) through `moot_sink`, which `EmergenceManager` binds to `GuildSim.note_guild_points`.
- **Player claims:** the 3D boss tracks `player_damage` (real hits only; scripted party drain is direct HP assignment). `main._update_world_event` mirrors it to `sim.state.player_damage` (persisted) and `sim.boss_xy`. Each end of an event queues a `PlayerClaim` (`serial, win, boss_xy, player_damage, by_player, live, spec_id`); `main._pay_world_event_claim` resolves `sim.specs.get(claim.spec_id) or sim.spec` so rewards always match the slain boss even after `_advance_next_spec()` rotates to the next boss. Off-screen results (`live=False`) pay the player nothing.
- **Contribution gate (`compute_player_reward`):** `share = player_damage / spec.boss_hp_ref`; below `qualify_share` (2%) nothing is paid. Scale = 0.4 + 0.6 x min(1, share / `top_share` 0.25). A win pays XP (`scaled_monster_xp(base_xp x xp_mult x scale)`), copper (`copper_pot` via `scale_income`) and a seeded **hoard** (`hoard_item_ids`: `hoard_renowned` 3 Renowned pieces, +1 at `top_share`, Sacred chance `0.08 + 0.5 x share`) dropped on the ground at the boss's feet via `combat.spawn_ground_item`. A wipe pays nothing. Chat line + toast + Chronicle entry report it.
- **Tests:** `TestWarlordBalance`, `TestWorldEventRewards`, `TestYetiPatriarchWorldBoss` in `tests/test_world_events.py`; reward assertions in `tests/test_world_events_smoke.py`.

#### How to Add a New World Event / World Boss
1. **Create the Boss Monster:** Subclass an existing family (e.g. `Ogre` or `Humanoid`) in `assets/monsters/<boss>.py`, set `WORLD_BOSS: bool = True`, register it in `MONSTER_TYPES` (`assets/monsters/__init__.py`), add a `rank="boss"` entry in `MONSTER_TAXONOMY` (`core/leveling.py`), and register its 3D rig in `MONSTER_VISUAL_BUILDERS` (`assets/monsters/visuals/__init__.py`). Do **not** add it to `WorldData` static spawns or `EcologySim`.
2. **Define a `WorldEventSpec`:** Add a new `WorldEventSpec(...)` instance in `core/world_events.py` with its `event_id`, `title`, `boss_species`, `boss_id`, `zone_label`, `meet`, `meet_label`, `boss_pos`, cadence (`interval_hours`/`jitter_hours`), party thresholds (`min_party`, `max_party`, `power_needed`), reward fields (`boss_hp_ref` must equal the boss's max HP, `party_moot_points`, `xp_mult`, `copper_pot`, `hoard_renowned`, ...), and chat/announcement templates, then register it in `EVENT_SPECS`.
3. **Verify:** Keep `core/world_events.py` free of `world` imports (mirror landmark coordinates with a constant and pin equality in `tests/test_world_events.py`), regenerate `wiki/data.json`, and run `tests/test_world_events.py`.

### Recipe M: Blood Moon (`core/blood_moon.py`)
A clock-driven ambient event, deliberately **not** a `WorldEventSpec` (no party, boss or HP pool). `EmergenceManager.blood_moon` (`BloodMoonSim`, persisted under `"blood_moon"`) is fed `update(time_of_day, dt_game_hours)` from the time block in `main.py`.

- **Calendar:** every 8-14 nights (`MIN_GAP_NIGHTS`/`MAX_GAP_NIGHTS`, crc32 per serial) the dusk (18:00) turns red until dawn (06:00). A full day must be seen first, so a game started at night waits; `to_dict()`/`load_dict()` atomically persist `day_seen` and `accum` alongside calendar state so afternoon (`17.5h`) saves never skip dusk countdowns after reload (PR #416).
- **Sky:** `intensity` (eased 18:00-19:30 in, 04:30-06:00 out) is written to `AtmosphereController.blood_moon` each frame; `world/atmosphere.py` `apply_blood_moon` (pure) blends zenith/mid/horizon/fog/ambient/moonlight toward red and tints the moon disc and halo.
- **Spawns:** while intensity >= 0.5, one crc32-seeded roll per `ATTEMPT_HOURS` (0.20 game-hour) at `PROC_CHANCE` (30%) yields a `SpawnRequest` pack of 1-3 (`PACK_COUNTS` 48% / 34% / 18%; skeleton 5 / mummy 2 / ghost 2 / mage 1). `main._update_blood_moon` / `_spawn_blood_pack` place it on a 26-42u ring around the player (`NEAR_EXPLORER_CHANCE` 40% near a visible named explorer; never within 58u of Crownwatch, in water or on the Far Shore), capped at `MAX_LIVE` (12). The level is drawn from `local_level_band` (levels of wild monsters within 80u).
- **Ephemeral:** ids start with `bloodmoon~`; they are not saved, `EcologySim.sync_kills` skips them (no respawn tickets), and they are removed at dawn (once disengaged) or beyond 95u. No extra rewards beyond normal kill XP.
- **Explorers:** dusk/dawn chat lines (`pop_chat`) and `MMOSimulator.update_skirmishes`: explorers within 52u of the player that see an undead within 11u walk up and strike every ~1.1s for 13% of its max HP x `explorer_skill`. State lives on `SimulatedPlayer.skirmish_timer` / `fight_swing`; the swing pose is in `mmo_visuals.py`.
- **Tests:** `tests/test_blood_moon.py` (headless) and `tests/test_blood_moon_smoke.py` (offscreen, real game loop).

### Recipe N: The Greenwood Fence Black Market (`core/black_market.py`)
Zero-GPU `EmergenceManager.black_market` (`BlackMarketSim`, saved under `"black_market"`, silent per the emergence silence rule: Chronicle lines, NPC remarks, and the explorer board only).
- **Where / when:** Three Vex-style cowled thieves (`THIEVES` / `_FENCE_THIEVES`: Sallow Wren daggers, Bristle Tamsin gems, Hush bottles) stand mid-floor in the Hollow Tree Fortress (`FORTRESS_FENCE_POS = (0.0, 1.8)`, `FortressData.is_near_fence`) at night (`fence_open` active `18:00–06:00`). `[F] Approach the Hooded Thieves` charges a nightly door fee (`FENCE_FEE_COPPER` = Forestman toll + `30c`) granting passage until dawn.
- **Vex's discount:** With Vex (`merc_rogue`) hired, alive, and present (`knows_the_crew(self.active_mercenary)`, not on an errand), `door_fee_copper(factions, with_vex=True)` halves the fee (`VEX_FEE_SHARE = 0.5`) after the Greenwood standing multiplier and displays a crew recognition line (`VEX_FEE_LINES`).
- **Shelf & Real Goods:** `4–6` (`SHELF_SIZE`) pieces re-rolled every `48h` (`SHELF_HOURS`) via `crc32`; up to `REAL_MAX = 4` slots pull actual goods removed from their origin (`hijacked` caravan cargo via `CaravanSim.pop_seized`, `estate` unsold/robbed Auction lots via `pop_unsold`/`pop_robbed`, and `scouted` dungeon-wipe relics via `ItemMarket.lost_lots`, expiring or reinstating after `96h`).
- **Trade & Hot Goods:** `FenceTradeSession` (`ExplorerTradeSession` subclass) pays `FENCE_BUY_RATE` (`0.55` + Greenwood standing bonus) of fair value with no haggling, stamping purchases with `InventoryItem.hot_until` (`48h` + rarity extra) so `core.auction_house.is_listable` refuses immediate flips (`tests/test_black_market.py`, `tests/test_black_market_smoke.py`).

### Recipe O: Emergence Evolution & Six Extended Living-World Sims
Zero-GPU extensions owned by `EmergenceManager` (silent per the emergence silence rule):
- **Causal World Pulses, Infestation Spillover & Guild Champion Perks:** `_roll_world_pulses()` weights `WORLD_PULSE_CATALOG` from `WeatherFrontsSim`, `EcologySim`, `AstralTidesSim`, and `GuildSim.active_champion_guild()`. Dungeons at `infestation >= 1.35` (`INFESTATION_SPILLOVER_THRESHOLD`) push raider pressure into `EcologySim`, raise caravan ambush risk on routes touching `adjacent_biome`, and post `Purge <Dungeon>` notices. Reigning Moot champions nudge one world lever (`wayfarers`: `-10%` caravan stake; `deepdelvers`: `0.88×` delve interval; `ironvein`: `0.90×` ore work-order hours; `greenhand`/`tidecallers`/`lanternreed`: causal pulse bias).
- **Dynamic Social Drift & Lasting Mini-Arc Outcomes:** `EmergenceManager.rel_affinities` (`-1.0..+1.0`) drifts from tavern wagers and free rounds; completing an `NPCMiniArc` applies a lasting micro-outcome (`Sable`'s twilight tea daily special, `Doran`'s ore stock, `Tomas`'s fish stock, `Lyra`'s tavern mood lift).
- **Regional Faction & Settlement Standing (`core/factions.py`, key `"factions"`):** Tracks `crownwatch`, `greenwood`, `exiled`, and `hearthwind` (`-100..+100`, 6 tiers: `Hostile` → `Sworn`), scaling Greenwood Fence fees/payouts, Crownwatch Notice Board appreciation, and Hearthwind maritime trade.
- **Named Explorer Careers & Visual Gear Upgrades (`core/explorer_careers.py`, key `"careers"`):** Tracks world-boss kills, delve clears, fish records, card wins, Chronicle epithets (*Warlord-Breaker*, *Giant-Slayer*, *Deep-Delver*, *Master Angler*, *Cardsharp*), and `crc32` catalog gear upgrades synced onto live `SimulatedPlayer.gear` rigs (`sync_to_mmo`).
- **Far Shore Savannah & Maritime Supply (`core/far_shore_sim.py`, key `"far_shore_sim"`):** Hourly Ember Savannah `waterhole_level`, nomadic `herd_sector` drift, `dragon_restlessness`, and cross-sea maritime demand multipliers (chapter 09 §4).
- **Spatial Rumor Propagation (`core/rumors.py`, key `"rumors"`):** Spreads `RumorPacket`s across `BIOME_NEIGHBORS` over in-game hours with second-hand framing at `hops >= 2`.
- **Civic & Seasonal Festivals (`core/festivals.py`, key `"festivals"`):** Four 2-day calendar gatherings (`Spring Planting Faire`, `Midsummer Angler's Moot`, `Autumn Harvest Faire`, `Midwinter Hearth Night`) nudging `MarketSim` demand and tavern stakes.
  - **Rituals:** once a year each, from Bramwell's menu (`ritual_label()` / `perform_ritual()`, save key `"rituals"`): trade a common herb for a Festival Seed (spring); weigh in your longest catch of the Moot for `120–350c` (midsummer); share a dish or 2 herbs for `+2` to all stats for 10 minutes (autumn); feed the fire a log or herb for `+8%` shiny luck and slow healing for 10 minutes (midwinter).
- **Daily Foraging (`core/daily_forage.py`, key `"daily_forage"`):** `crc32(day)` spots, each searched once a day: 4 along Coral Cove, 3 on the Drowning Flats at low tide (`tide_level < -0.5`), and 3 in the valley or Dark Forest while `rain_soak >= 0.35`. They give driftwood, tide reagents, coin, a readable Message in a Bottle, or herbs and minerals with a little XP.
- **Realm Mail (`core/mailbox.py`, key `"mailbox"`):** postboxes at the Pinecrest Inn, Crownwatch, the Grand Faire and Hearthwind (`MAILBOX_SITES`) share one inbox (`MAX_INBOX = 12`; ambient mail stops at `MAX_UNREAD = 6`).
  - **Arrivals:** never toasted. Season greetings, plus a townsfolk note or explorer postcard roughly every third day. At most once every 5 days a letter mentions something the player did at least 2 days earlier (`note_player_deed()`; 3 days from the Far Shore). Gifts are claimed on first opening at a postbox.
  - **Writing:** `ComposeMailUI` sends a letter to any explorer for `POSTAGE_COPPER = 5`; one letter a day to each explorer, and about 65% get a reply.
  - Tests for rituals, foraging, mail, garden and pond care: `tests/test_homestead_almanac.py`.
- **Physical World-State Scars & Visible Emergent Effects (`core/world_scars.py`, `world/living_marks_visuals.py`):** 24-hour battlefield markers after World Boss resolutions and caravan ambush wrecks, seasonal festival garlands, player-following rain streaks, infested dungeon extra spawns, and thinning herb/ore nodes (`ambient_node_density_mult`).

### Recipe P: Frontier Outposts, Walled Strongholds, Warden's Charters, Fort Works & War Table
Zero-GPU frontline simulation (`core/frontier_outposts.py`, `core/frontier_outposts_site.py`, `core/frontier_skirmish.py`, `core/fort_garrison.py`, `core/fort_works.py`, `core/supply_wagons.py`, `core/wagon_routes.py`, `core/fort_paths.py`, `core/war_table.py`, `world/frontier_outposts_visuals.py`, persisted under `"frontier_outposts"`):
- **6 Contested Frontier Sites (`OUTPOST_SITES`, all on the mainland) & 5-Tier Walled Stronghold Progression:** Each site tracks `control` (`-100..+100`), `stage`, `tier` (`1..5`), `build_hours`, `held_hours`, `sabotaged`, `razed_from_tier`, `sponsor_guild`, `player_contrib`, and `raid_pressure`. Unbroken tenure advances forts through 5 modular tiers (`TIER_BUILD_HOURS = (0, 72, 192, 360, 600)`), growing physically via `FortEnclosure` (`clear_half_x = clear_half_z = 8.9`, no campfires and no static guard statues) from open T1 camps and T2 corner stakes into T3 pointed-log palisades with barred side gates, T4 towered timber forts with an arched stone South castle gate, and T5 crenellated stone curtain walls / iron-ribbed dread towers with a lowered chain drawbridge and `8.3u` keep (walkers route through the South gate via `core/fort_paths.py`):
  - **Explorers (Orderly):** `T1 Surveyor's Bivouac` → `T2 Archer Watchpost` (1st watchtower, map waypoint unlocks) → `T3 Twin-Tower Waystation` (2nd watchtower & palisade) → `T4 Frontier Barracks & Forge` (castle gate, barracks & forge, guild workshop, beacon, daily Hearth Vigor buff) → `T5 Regional Citadel` (stone curtain wall, drawbridge & keep, `-15%` defender damage aura, `+30s` Hearth Vigor).
  - **Monsters (Barbaric, biome-flavored T4–T5 via `BIOME_MONSTER_FLAVOR`):** `T1 Raider Encampment` → `T2 Totem Outpost` (lookout perch & hex totem) → `T3 Warcamp & Beast Pen` (spiked palisade) → `T4 Blood-Forge Stronghold` (Shaman Altar `+20%` raider damage aura) → `T5 Warlord's Bastion` (dread towers & bone keep).
- **Burn-Down Reset, Breach-Before-Fall & Realm-Wide Frontline Effects:** Flipping an unchartered or T1–T3 fort torches all structures (`tier = 1`, `build_hours = 0`, `razed_from_tier = prev_tier`); lost T2–T5 Explorer forts enter `sacked` smoldering ruins for `30h` before Monster T1 begins. **Chartered T4–T5 Citadels** have a two-stage fall (PR #557): the first lost raid (unless the player voluntarily `retreat`s) sets `OutpostState.breached = True` (save key `"br"`), downgrades the fort 1 tier (`T5 → T4` / `T4 → T3`), loots 25% of the outer-ward treasury, and inflicts garrison wounds while preserving the charter; winning a defence, bolstering, or a worker supply load clears the breach, whereas a second lost raid while breached sacks the fort. Chartered forts also get tier-scaled raid warning windows (`skirmish_window_hours`: `3.5h + 1h/tier`, up to `7.5h` at T5 and `10h` for a Grand Siege) and halved overextension penalties at T4–T5. Tier 4–5 Citadels and Bastions project road pressure onto adjacent forts (`OUTPOST_ADJACENCY`). `frontline_effects()` computes realm-wide caravan risk, vendor price multipliers (via `core.economy.set_price_index_provider`), and Hearth Vigor duration across 5 tiers (`realm_secured` .. `frontier_crisis`).
- **Regional Warbands, Live Skirmish Towers & Sabotage:** Occupied/skirmish sites spawn varied 1–4 foe regional bands (`GarrisonBand`, `pick_garrison_band`, `pick_skirmish_raiders`) scaling with Monster tier. Every `10–18h` (`20h` per-site quiet window) a site can enter an `ActiveSkirmish`, switching to live 3D combat (`core/frontier_skirmish.py`, ephemeral `outpost~` monsters skipped by `EcologySim.sync_kills`) with active T2–T3 Watchtower Archers / Monster Lookout Perches and T4–T5 auras. Named defenders carrying a bow, crossbow or slingshot (`_RANGED_SUBTYPES`) fight as rangers.
- **Supply Drives, Sabotage & War-Spoils Bounties:** `bolster_from_inventory()` consumes `BOLSTER_QTY` (2) raw `ore`, `herbs`, or `wood` to add `+48h` construction progress all the way to Tier 5 and credits `player_contrib`. Players can `[F] Sabotage` T3–T5 Monster Beast Pens / Shaman Altars (`sabotage_outpost`) to strip garrison auras, and razing T2–T5 Monster strongholds pays a scaled `war_spoils_bounty(razed_tier)` (copper, XP, Standing).
- **Warden's Charters, Fort Treasuries & Garrison Troops (`core/fort_garrison.py`, persisted under `"frontier_outposts"` → `"gar"`, PR #531):**
  - **Ownership & Cap:** Supporting a friendly fort (`player_contrib >= 40` via bolster, reclaim, or skirmish defence) unlocks a **Warden's Charter** from the Fort Command window (`[F]` at any friendly fort; tier-scaled fee `1,500c`–`6,500c`; cap `MAX_CHARTERS = 3`, or all `6` forts with a Marshal's Commission).
  - **Treasury & Road Tolls:** Each chartered fort keeps its own coffer (`FortHolding.treasury`). Hourly road tolls scale with tier, prosperity, frontline state, and Outrider escorts, plus T4–T5 forge output (`BASE_TOLL_PER_HOUR` up to `5.2c/h` and `FORGE_OUTPUT_PER_HOUR` `1.4/2.8c/h` at T4–T5). Troop and worker hire fees and weekly wages (`WAGE_PERIOD_HOURS = 168`) draw from the **fort treasury** (never the player's purse); players deposit coin and withdraw surplus above one week of wages. On a shortfall workers walk out first, then the **cheapest** troops desert first (protecting Knight-Captains and Ballistas), until the bill is affordable; losing the fort voids the charter and forfeits treasury, troops and workers with no refund (`raid`/`lost`/`deserted` events drained by `main._update_holdings_events`). Off-screen garrison defence caps scale by tier (`MAX_DEFENSE_BY_TIER = 0.25/0.25/0.25/0.35/0.45`).
  - **8 Tier-Gated Troop Types (`TROOP_SPECS`, barracks cap `2/4/6/9/12`):** `Militia Picket` (T1), `Crossbowman` (T2), `Road Outrider` (T3, caravan escort & toll boost), `Field Medic` (T3, max 1, halves attrition & heals in battle), `Shieldwall Guard` (T4), `Sapper` (T4, daily chance to sabotage an adjacent T3+ raider stronghold), `Ballista Crew` (T5), and `Knight-Captain` (T5, max 1, `+25%` commander aura). Up to `LIVE_TROOP_SLOTS = 4` garrison troops muster into live 3D raid skirmishes as temporary rigs in `MMOSimulator.troops` (`build_troop_gear`, never mixed into `players`). Tests: `tests/test_frontier_outposts.py`, `tests/test_fort_garrison.py`, `tests/test_fort_holdings_smoke.py`.
  - **Regiment Strength & Refits (PR #532, #557):** each hire is a regiment of `FULL_STRENGTH = 10`. `FortHolding.wounds` stores only weakened regiments (save key `"wn"`; older saves load at full strength), and hourly push and off-screen defence scale with strength. Every `REFIT_PERIOD_HOURS = 4` (accelerated by Apothecary Bastion and by `+10%`/worker up to `+40%`) each weakened regiment regains 1 strength for `refit_cost()` (10% of hire fee for a full refill, halved by a Field Medic, `-35%` with a Siege Foundry, `-20%` with active workers), spending down to `REFIT_WAGE_RESERVE_SHARE = 50%` of weekly wages and never while the fort is under attack. Unfielded reserve regiments automatically top up wounded peers (`RESERVE_TOPUP_STRENGTH = 3`) in `apply_battle()`, and T5 Citadels field up to `FIELD_CAP_T5 = 10` regiments on the War Table. Remove or weaken troops through `set_strengths()` / `lose_weakest()`, never by editing `troops` alone.
  - **Hired Workers (`WORKER_SPECS`, PR #546, #557):** civilians who gather goods, build the fort, and cut/speed up garrison refits. They live in `FortHolding.workers`, never in `troops`, so they take no barracks room and never fight.

    | Worker (`unit_id`) | Good | Fort tier | Base hire fee | Weekly wage |
    | :--- | :--- | :--- | :--- | :--- |
    | Woodcutter (`woodcutter`) | `wood` | 1 | 150c | 30c |
    | Miner (`miner`) | `ore` | 1 | 180c | 35c |
    | Herbalist (`herbalist`) | `herbs` | 2 | 180c | 35c |

    - **Hiring:** quarters hold `WORKER_CAPACITY = 2/3/4/5/6` workers at T1–T5. Each worker already on the crew raises the next hire fee by 25% of its base (`WORKER_HIRE_STEP`, `worker_hire_cost()`). Hire through `FrontierOutpostsSim.hire_worker()`, which also checks that the fort is friendly; dismiss through `FortHoldings.dismiss_worker()` (no refund).
    - **Gathering:** each worker brings in one good per `WORKER_HOURS_PER_GOOD = 20` in-game hours, 25% faster when `rich_good(biome)` matches (ore in badlands, mesa, dwarven and caldera; wood in dark forest and taiga; herbs elsewhere).
    - **Building:** `_step_one_hour` calls `FortHoldings.work_hour()`, which first gives the works their share of the goods (see Fort Works below) and turns every `WORKER_LOAD_QTY = 6` of the rest into one supply load: `+48` `build_hours`, `+4` control and `-3` raid pressure. Loads are used only while `can_bolster()` is true and no supply line is open; otherwise goods wait in `FortHolding.stores`, up to `WORKER_STORE_CAP = 24` in total (`60` with a Storehouse). Work stops during a raid.
    - **Saves:** keys `"wk"` (workers) and `"st"` (stores) are written only when non-empty; older saves load with neither.
    - **Adding a worker type:** add a `WORKER_SPECS` entry whose `good` is one the fort accepts (`wood`, `ore`, `herbs`) and an emblem in `ui/troop_icons.py` `_EMBLEMS`. The Workers tab has 8 card slots. Tests: `tests/test_fort_garrison.py`, `tests/test_fort_holdings_smoke.py`.
  - **Fort Works (`core/fort_works.py`, PR #553):** the crew raises buildings against the outside of the walls from the goods it gathers. They cost no coin. `PLOTS_BY_TIER = (0, 1, 2, 3, 4)` leaves fewer plots than buildings, so forts end up different.

    | Work (`work_id`) | Tier | Cost | Effect |
    | :--- | :--- | :--- | :--- |
    | Storehouse (`storehouse`) | 2 | 4 wood | stores hold 60 goods |
    | Cottages (`cottages`) | 2 | 5 wood, 1 herb | room for 2 more workers |
    | Market Stalls (`market`) | 2 | 4 wood, 2 ore | `+15%` road tolls |
    | Signal Mast (`mast`) | 3 | 4 wood, 3 ore | `+5%` defence; scouts neighbouring strongholds |
    | Infirmary (`infirmary`) | 3 | 3 wood, 5 herbs | fewer regiments lost for good (15% → about 8%) |
    | Drill Yard (`drill_yard`) | 3 | 5 wood, 4 ore | trains a free Militia Picket each week while there is a bunk and pay |
    | Sawmill / Deep Mine (`workshop`) | 4 | 6 wood, 6 ore | `+30%` gathering (Deep Mine where the biome is rich in ore) |
    | Arrow Bastion (`archer_tower`) | 2 | 5 wood, 2 ore | `+6%` defence, `-10%` ambushes; fires in skirmishes and on the War Table |
    | Ballista Bastion (`ballista_bastion`) | 4 | 6 wood, 7 ore | `+8%` defence, `-15%` ambushes, `+8%` tolls; heavy bolts at the strongest raider |

    - **Queue:** `FortHolding.queue` is worked in order. `split` % of the goods (`SPLIT_STEPS`, default 50) go to the building under way, or all of them when nothing else needs any. Goods it has no use for are bartered at `BARTER_RATE = 0.5`. Cancelling keeps what was delivered; demolishing frees the plot.
    - **Foreman:** after `FOREMAN_WAIT_HOURS = 24` with an empty queue, the foreman picks what suits the crew's goods best, and a Great Work only once no ordinary work can be built. `toggle_foreman()` turns this off.
    - **Fallen forts:** works burn with the fort and are remembered in `FortHoldings.ruins`. Under a new charter they cost half (`SALVAGE_COST_MULT`).
    - **Great Works (`GREAT_SPECS`):** Tier 5, no plot, one per fort, and each kind stands once among the player's forts. `Great Beacon` (18 wood, 18 ore, 8 herbs) steadies every friendly fort, `Royal Road` (16 wood, 28 ore) gives `-25%` ambush risk and `+10%` tolls, and `War College` (20 wood, 16 ore, 8 herbs) makes new regiments arrive as Veterans.
    - **Pacing:** with a full crew an ordinary work takes roughly 60–100 in-game hours and a Great Work about two in-game weeks.
    - **Visible crew (`assets/npcs/fort_crew.py`):** up to 4 nameless rigs in `MMOSimulator.crew` walk between the wood, the ore field or the herb bed and the building site near the player, taking a different tree or outcrop each trip (`work_spots`). `SimulatedPlayer.work_tool` names what they carry: `hatchet`, `pickaxe` or, while building, `hammer`; the models are `WORK_TOOL_PARTS` in `assets/npcs/mmo_visuals.py`. Show only: nothing is counted or saved there, and they stay indoors at night and during raids.
    - **Saves:** `FortHolding` keys `"wb"` (built), `"wq"` (queue), `"wg"` (delivered goods), `"wp"` (plots), `"ws"` (salvage), `"sl"` (split), `"fm"` (foreman off), `"ih"`, `"dh"`, `"ln"` (supply line), plus `"ru"` (ruins) beside `"f"`. All are written only when set, so older saves load unchanged.
    - **Adding a work:** add a `WORK_SPECS` entry, a model in `world/fort_works_visuals.py` `_MODELS`, an emblem in `ui/troop_icons.py`, and its effect where the number is used. Tests: `tests/test_fort_works.py`, `tests/test_fort_works_smoke.py`.
  - **Fort Towers (`TOWER_UPGRADES`, `FortHolding.tower_level`, save key `"tl"`):** three upgrades paid from the fort treasury, in order and without a plot, on Fort Command's **Towers** tab beside the two bastions above.

    | Level | Fort tier | Cost | Defence | Ambushes | Tolls | War Table |
    | :--- | :--- | :--- | :--- | :--- | :--- | :--- |
    | 1 Reinforced Watchtowers | 2 | 450c | `+4%` | `-8%` | `+4%` | raiders `2%` weaker |
    | 2 Stone Arrow-Slit Towers | 3 | 900c | `+8%` | `-15%` | `+8%` | raiders `4%` weaker, `+1` tower range |
    | 3 Iron-Shod Ballista Turrets | 4 | 1,600c | `+12%` | `-22%` | `+12%` | raiders `6%` weaker, `+1` range, tower hits for 2 and 1 nerve |

    - **Ambush floor:** towers, bastions, up to 4 ranged regiments (`-3%` each) and Outriders multiply together, never below `OUTRIDER_ESCORT_FLOOR = 0.50`.
    - **Scouting:** level 2, or either bastion, reveals neighbouring raider works as a Signal Mast does.
    - **Live skirmishes (`core/frontier_skirmish.py`):** towers and bastions fire on their own timers. `live_roster(tier=...)` reserves up to 2 of the 4 rigs for Ballista Crews and Crossbowmen, and `troop_perch_positions()` stands them on the watchtowers (`SkirmishCombatant.perched`). Perched troops hold their place; raiders go for ground troops first and hit perched ones from range for half damage.
    - **War Table:** `WarTableBattle.tower_level` / `fort_works` (battle keys `"tl"`, `"fw"`) apply to defence only. Either bastion gives regiments on or behind the wall `+1` shot, and the Ballista Bastion hits the strongest raider in reach for 2 each round.
    - Tests: `tests/test_fort_towers.py`.
  - **Supply Wagons (`core/supply_wagons.py`, `FrontierOutpostsSim.wagons`, save key `"wag"`):** a fort with a supply line (`cycle_line()`) sends every `WAGON_LOAD = 8` spare goods to another chartered fort on the same shore, or to Crownwatch market.
    - **Castle line:** `TOWN_STOPS` holds both town destinations, the market and Crownwatch Castle (`CASTLE_ID`). Goods sent to the castle build its wings (Recipe S). Check `TOWN_STOPS`, never the market id alone, when validating a saved line.
    - **Delivery:** a fort receives goods at its building site first and its stores second. The market pays `MARKET_COPPER_PER_GOOD = 7` times the live `MarketSim` index into the sending treasury and gains the stock.
    - **Ambush:** `wagon_risk()` rises with the realm frontline, T3+ strongholds beside either end and Hound Kennels, and falls with Road Outriders and the Royal Road (`2%`–`45%`). A stopped wagon waits `AMBUSH_HOURS = 3` for the player; within reach, `main._update_supply_wagons` spawns the raiders. Otherwise its escort rolls `rescue_odds()`, and the load is lost on a failure.
    - **Position:** the sim stores only trip progress. `core/wagon_routes.py` `wagon_xz()` turns it into a place on a cached route, used by the 3D wagon, both maps and ambushes.
  - **Raider Works (`RAIDER_SPECS`, `OutpostState.raider_works`, save key `"rw"`):** strongholds build too, one work per `RAIDER_BUILD_HOURS = 60` (slower while sabotaged), up to `0/1/2/3/3` at T1–T5: `War Drums` (T2, drains control of neighbouring forts), `Hound Kennels` (T2, more ambushes nearby), `Spiked Ditch` (T3, harder to storm) and `Siege Yard` (T4, stronger raids on neighbours).
    - **Scouting & wrecking:** a visit (`scout()`), or a Signal Mast or Road Outrider at a neighbouring chartered fort, reveals them. `[F]` at the post wrecks the building site (`wreck_works()`), except during a skirmish. Read them through `OutpostState.raiders` / `raider_has()`, which ignore works of an earlier occupation.
  - **Owner events:** `built`, `wagon` and `scout` go through `FortHoldings.report()` to the Chronicle and chat. They never toast.
- **War Table (`core/war_table.py`, `ui/war_table_ui.py`, `ui/war_table_art.py`, PR #532):** a top-down, turn-based regiment game with a pure-Python engine.
  - **Rules:** a `10×8` board and up to `MAX_ROUNDS = 8` rounds; sides alternate activating one regiment (move, then one action). Regiments have strength and nerve and rout at 0 of either. Flank and rear attacks hit harder and shake nerve; the square in front of an enemy ends a move. There are no dice: `preview_attack()` returns exactly what `attack()` does. Fort tier sets walls and watchtowers. Raiders win by ending a round on the keep or routing the garrison; the garrison wins by routing the raiders or holding all 8 rounds.
  - **Classes:** `GARRISON_CLASSES` covers the 8 troop types plus `hero` (named explorers); `SPECIES_CLASS` maps every fort raider species to one of the `RAIDER_CLASSES`. `WarTableAI` is a greedy one-activation lookahead that can play either side.
  - **Practice (`practice_battle`):** opened from Fort Command with Drill / Raid / Siege opponents sized to the garrison. Nothing is written back.
  - **Real raids (`raid_battle`):** `[F]` within `RAID_COMMAND_REACH = 30u` of a raided chartered fort (`can_command()`) offers command. Raider size is fixed per tier (`RAID_POINTS`), so a stronger garrison is a real advantage; `raid_conditions()` adds night, storm, abundant raiders and Blood Moon. Losses from a 3D skirmish already under way carry over (`main._skirmish_carry_over`).
  - **Lifecycle:** `begin_command()` puts the battle on `ActiveSkirmish.battle` (save key `"wt"`), which stops both the 3D skirmish and the off-screen roll. `settle_command()` applies it exactly once through `resolve_live_skirmish()`; a battle cut short by leaving or quitting is finished by the AI from its saved position. On a win, regiments that fled return at their remaining strength, and destroyed ones regroup at `CADRE_STRENGTH = 2` or are lost (15%, or 6% with a medic). A loss voids the charter. `retreat()` also gives up the fort, but `evacuate()` moves survivors to the player's other forts while barracks have room.
  - **Alert & travel:** a raid on a chartered fort raises one `raid` event (toast, repeated once after loading), and `can_travel_to()` allows map travel to the player's own fort while it is raided.
  - **Adding a troop or raider:** give a new `TROOP_SPECS` entry a `GARRISON_CLASSES` row, a 20×20 sprite in `GARRISON_SPRITES` and a `CLASS_GLYPH`; give a new fort raider species a `SPECIES_CLASS` entry (its art comes from its Bestiary Card). Then run `tools/sim_war_table.py`. Tests: `tests/test_war_table.py`, `tests/test_war_table_raids.py`, `tests/test_war_table_smoke.py`.
- **Post-T5 Frontier Endgame, Symmetrical Hostile Mirrors & Troop Patrols (PR #544):**
  - **Regiment Veterancy & Offensive Campaigns:** Surviving regiments in won War Table battles gain battle wins (`FortHolding.veterancy`, save key `"vt"`, `Regular` → `Veteran ★` at 1 win `[+1 nerve, +1 atk/shot]` → `Elite ★★` at 3 wins `[+2 nerve, +1 atk/shot, +1 armor]`). Chartered T5 Citadels can launch offensive 10-round War Table assaults (`assault_battle`, `can_assault`, `settle_assault`) against adjacent hostile strongholds (Monster barricades at col 7, crimson keep at `(9, 3)/(9, 4)`, Sappers `breach=True`, unsabotaged T4+ Shaman Altar `+1` raider attack) without risking the origin fort, or dispatch up to 2 relief regiments (`send_relief`) to an adjacent raided friendly fort (`ActiveSkirmish.relief`, key `"rl"`).
  - **T5 Citadel Specializations (`CITADEL_SPECS`, `SPECIALIZATION_FEE = 3000c` from fort treasury, key `"spz"`):** Chartered T5 Citadels can dedicate one wing (lost if the fort falls): `Siege Foundry` (`foundry`: `+3c/h` forge, `-35%` refit cost, War Table mortar shots), `Signal & Relay Keep` (`relay`: `+18%` tolls & `-12%` caravan risk on self & neighbors), `Delver's Staging Keep` (`staging`: `-0.015/h` `LivingDungeonsSim` infestation suppression in linked biomes), or `Apothecary Bastion` (`apothecary`: halves refit interval for self & adjacent forts, `+1` Field Medic heal use).
  - **Fortified Corridors, Grand Sieges & Marshal's Commission:** Adjacent friendly T5 pairs (`linked_t5_corridors()`) grant `+12%` tolls per link (up to `+36%`), `-5%` caravan risk, and automatic payday mutual treasury relief from sister surplus. Holding 4+ T5 Citadels (or 6/6 with 2+ T5s) triggers a 10-round **Raider Coalition Grand Siege** (`ActiveSkirmish.grand_siege`, key `"gs"`, led by a `Coalition Warlord` boss regiment); breaking it increments `grand_sieges_won` (`"gsw"`), pays `GRAND_SIEGE_BOUNTY` (`1200c`, `600 XP`, `12 Standing`), and grants a **Marshal's Commission** (also earned via 2+ T5 Citadels), raising `charter_cap` from `3` to all `6` forts.
  - **Symmetrical Hostile Mirror (silent):** Adjacent unsabotaged Monster T5 Bastions form **Raider Gauntlets** (`linked_hostile_t5_corridors()`: `+12%` caravan risk, extra ambush plunder, `+0.015/h` dungeon infestation, `+15%` assault defender points unless sabotaged). Unsabotaged Monster T5s project biome threats (`plunder` in badlands/coast, `hex` in dark_forest/hollow, `war_forge` in dwarven/taiga), suppressed by sabotage/Sappers. Four+ unsabotaged Monster T5s trigger **Dread Hegemony** (`+50%` crusade payout on `war_spoils_bounty`).
  - **Post-Skirmish Garrison Patrol:** After winning a live fort skirmish, `_teardown_skirmish_session(..., patrol_after=True)` calls `MMOSimulator.start_outpost_troop_patrol()` so surviving garrison troops patrol 4 perimeter waypoints around the fort for `36s` (routing through `WorldData.fort_waypoint`, deterring obstacles via `steer_step`, skipping unreachable points, and animating stride from `nav_of(tr).pace`) before standing down (`tests/test_frontier_endgame.py`).

### Recipe Q: Wood & Woodcutting Passive Emergence Resource
Follows the `hides` passive-emergence blueprint (`assets/items/wood_items.py`, lazy `wood_pine` / `wood_oak` / `wood_ironwood` resolved via `get_item()`, never in `ITEM_CATALOG` or vendor pools):
- **Market & Ecology:** `"wood"` joins `GOODS` (`GOOD_BASE_COPPER = 38`, `GOOD_TARGET = 36.0`, `RAW_YIELD = 1.15`, shocks `timber_windfall` / `logjam_flood`, Chronicle `PRICE_GROUPS["wood"]`); all 4 LOD 1 woodcutters (`forest_rowan`, `pine_lofi`, `thornwood_maeve`, `ashen_tobias`) and ~4.8% born-woodcutter virtual explorers (`"chop"` in `ACTIVITY_KEYS`, `ACTIVITY_WEIGHT["chop"] = 1.005`) supply Master Garrick (`arms`), Toren (`armor`), and Bramwell (`meals`). `EcologySim` tracks dedicated `timber:<biome>` pools across `TIMBER_BIOMES = ("dark_forest", "taiga", "valley", "hollow")` with `NPC_DRAW["wood"] = 0.04` and a gentle shelter tie-in to `monster:small_game`; `Midwinter Hearth Night` adds winter timber demand.
- **Player Acquisition & Sinks:** Raider drops (`WOOD_DROPS`: goblin, orc, ogre, ogre mage), wooden gear salvage (bows, crossbows, slingshots, staves, wands in `assets/professions/forgecraft.py`), `CaravanSim` (`forest_timber` *Dark Forest Timber Wain* route + Supply Runs + Fence hijacked cargo), `WorkOrderSim` (`faire_weapons` commissions & timber Shortage Bounties), `FrontierOutpostsSim.bolster_from_inventory()`, and woodcutter explorer barter (`core/explorer_trade.py`). Tests: `tests/test_wood.py`.

### Recipe R: The Ward War of Old Cinderstead (`core/cinder_wards.py`, `core/cinder_life.py`)
`CinderWardsSim` (key `"cinder_wards"`) is a silent hourly sim owned by `EmergenceManager`. Its news goes through `EmergenceManager.post_cinder_news` to the rumor network and the Chronicle, and Watchman Malachi reports on it (`malachi_report`).
- **Wards:** three factions (`flagellants`, `scavengers`, `cultists`) hold six wards, each with a `holders` entry and a `grip` (0..1). Killing a holder's people loosens the grip. Every `ASSAULT_EVERY_HOURS = 14` a faction picks a ward it neighbours, three-eyed crows announce it, and the assault is decided `OMEN_HOURS = 8` later.
- **Champions and the throne:** each faction's champion sits in one of its wards; killing one weakens the faction and keeps that champion away for 72 h. Killing the lord in the Comet Basilica starts a 12 h interregnum, after which the strongest faction crowns its own lord, or Lord-Mayor Haldrin rises again if all three are weak.
- **The comet's tide:** `tide_at(lunar_phase)` is a pure function of `AstralTidesSim`'s moon, so it is never saved: high at new and full moon, low at the quarters. Each tide favours one faction (`TIDE_FAVOURS`).
- **The camp:** goods sold to Morwen or Silas, and victories in the city, raise `camp_tier` (0..3) and fill `stores`. The camp's props come from `world/cinder_marks_data.py`, and tier 2 opens an infirmary. Low `stores` thin both shops' shelves (`stock_size_for`) and invite hound raids.
- **wyrd_gideon:** leaves on trips into a ward, camped or cornered. `away_handles()` hides the overworld rig, and `gideon_busy` stops a trip while another sim has Gideon.
- **Wyrd exposure:** carrying `EXPOSURE_MIN_STONES = 3` or more Wyrdstones in Cinderstead builds `exposure`. Past `EXPOSURE_GLOW` veins shine through the fog; at 1.0 a hound pack arrives (`wyrdpack~` ids: never saved, no respawn tickets). An ash salve or the infirmary clears it.

**Two layers, one direction.** The city never reads the sim. It gets a frozen `WardSnapshot` on entry, so nothing changes around a player standing in it. `CinderLife` (created in `main.py`) is the only bridge back: it reports deaths with `note_kill` / `note_brawl_death`, runs the bell, Gideon, the hounds and the infirmary, and owns `StreetFights`. That class moves idle rivals into scripted fights that give the player no XP. While it moves a monster it keeps `Monster.brawl_timer` above zero, and `CombatController` leaves that monster alone.

**To add a faction:** extend `FACTIONS` and every faction-keyed table in `core/cinder_wards.py`, then `KITS`, `AMBUSHERS`, `CHAMPIONS`, `LORDS`, `DRESS_KITS` (and optionally `DECALS`) in `world/cinder_city_data.py` and `LINE_LOOKS` in `world/cinder_city_dressing.py`. Run `tests/test_cinder_wards.py`, `tests/test_cinder_wards_smoke.py` and `tools/qa/run_all.py`.

### Recipe S: Crownwatch Castle, Seat of the Frontier (`core/crown_seat.py`, `core/crown_view.py`)
`CrownSeat` (`FrontierOutpostsSim.crown`, saved under `"frontier_outposts"` → `"crown"`) is stepped once an in-game hour by the frontier sim. It is pure logic; `court_view()` turns it into plain rows for `ui/castle_court_ui.py`, opened with `[F]` at the throne.
- **Wings (`WING_SPECS`):** each belongs to one fort and is built from goods that reach the castle, by supply wagon or as a trickle from friendly forts nobody has chartered. A built wing stays, but it is `working()` only while its fort is friendly and its envoy is at court.

  | Wing (`wing_id`) | Fort | Cost | Effect |
  | :--- | :--- | :--- | :--- |
  | Campaign Table (`campaign`) | `badlands_pass` | 8 wood, 6 ore | shows what every stronghold is building |
  | Rangers' Post (`rangers`) | `fen_causeway` | 10 wood, 4 herbs | names the fort most likely to be raided next |
  | Feast Table (`feast`) | `taiga_ridge` | 10 wood, 6 herbs | an explorer who held a fort joins your next assault |
  | Masons' Yard (`masons`) | `dwarven_approach` | 6 wood, 12 ore | raises the outer walls; cheaper repairs |
  | Saltwind Stall (`stall`) | `cove_waypost` | 10 wood, 4 ore | sells the last wagon's load to your forts |
  | Royal Infirmary (`infirmary`) | `hollow_glade` | 6 wood, 12 herbs | 2 beds for badly hurt regiments |
  | Royal Garden (`garden`) | `hollow_glade` | 4 wood, 4 ore, 16 herbs | opens the garden; needs the Infirmary |

- **Court:** once a week (`PETITION_PERIOD_HOURS = 168`) two envoys ask for different things. `grant()` backs one and the other fort loses `favor`; after `PETITION_HOURS = 72` the King decides. At `FAVOR_LEAVES = -2` an envoy goes home and its wing stands empty until the fort is backed again.
- **March:** while raiders hold `MENACE_FORTS = 3` or more forts, `menace` grows; at `MENACE_HOURS = 240` a warhost leaves the strongest stronghold for the castle and shows on the maps. Friendly forts near its road wear it down, and the player can beat its vanguard (`beat_vanguard()`) or send relief.
- **Siege:** the warhost waits `SIEGE_HOURS = 8` at the gates, then fights a War Table battle (`castle_battle`). The player may command it; otherwise the AI plays the same battle. A defeat burns up to `WINGS_BURNED = 2` wings and lowers the walls. Only the arrival at the gates is toasted.
- **Adding a wing:** add a `WING_SPECS` entry, its floor patch and keeper in `world/castle_wings.py`, and its effect behind `working()`. Tests: `tests/test_crown_seat.py`, `tests/test_crown_seat_smoke.py`.

### Recipe T: War with the Far Shore — The Host, Crown's Invasion & Tide of War (`core/host_war.py`, `core/host_strongholds.py`, `core/crown_invasion.py`, `core/war_tide.py`, PR #573)
Raids on friendly mainland forts originate across the southern sea from **the Host**, coordinated by `HostWar` (`FrontierOutpostsSim.host`, save key `"host"`, stepped hourly; never toasts directly):
- **War Fleets (`core/host_war.py`, `world/host_fleet_visuals.py`):** Up to `PLAN_HOURS = 10` before a raid is due, a `Fleet` sails `SEA_LANE` to Coral Cove (`LANDING_ID`, never a wagon stop) and marches the wagon roads to its target. Unopposed strength is `1.0` (identical to baseline raids); beating the 2 landed waves (`main._update_host_fleet`) weakens or turns back the force and yields captured orders (`ORDERS_TO_KNOW = 3`, or Orlan's chart, reveals `HostWar.known`).
- **Four Far Shore Strongholds (`core/host_strongholds.py`, `world/host_stronghold_visuals.py`, key `"sh"`):** `hs_harbour` (Blackwater Harbour), `hs_foundry` (Cinderjaw Foundry), `hs_pens` (Thornmaw Pens), and `hs_seat` (Hollow Throne) sit on `farshore_data.STRONGHOLD_PADS` (never in `OUTPOST_SITES`) with Lv 62–67 garrisons. Effects are strictly neutral while all four stand; sabotaging (`SABOTAGE_HOURS = 48`) or razing (`REBUILD_HOURS = 120`, half speed without `hs_seat`) makes mainland raids rarer, weaker, or free of war-beasts.
- **The Crown's Invasion (`core/crown_invasion.py`, key `"iv"`):** Sleeps until `HostWar.known`. A war chest fed by friendly forts (`GRANT_PER_TIER = 1.5c/h`, cap `12,000c`) funds a regiment army mustered out of chartered forts (`ARMY_CAP = 8`, `MIN_ARMY = 4`), a War Table landing from a T5 Coral Cove via Orlan (`LANDING_COST = 4000c`), and the beachhead fort **Wyrmwatch** (`BEACHHEAD_PAD`, tiers 2–5, never in `OUTPOST_SITES`). While Wyrmwatch stands, `25%` of mainland raids never sail (`DRAW_OFF`) and strongholds rebuild at `HARRIED_RATE = 0.5`; without it, nothing touches the mainland war. Managed on Castle Court's **Invasion** tab (`ui/castle_court_ui.py`).
- **Tide of War (`core/war_tide.py`, key `"td"`):** One realm-wide front (`-100..+100`) moved by raids, sabotage, razing, landings, beachhead defences, and castle sieges (`tide.move`). Only ever eases raids once `HostWar.stirred`. At `REELING` (`+60`) with Wyrmwatch at tier 4 and 6 regiments, the army can march on the Hollow Throne; victory starts `PEACE_HOURS = 360` (15 days) of peace (no fleets, beachhead attacks, or castle marches) and adds a banner to Warlords' Cairn (`CAIRN_POS`), after which one of four warlords (`Gorrak`, `Vhessa`, `Skarra`, `Urzog`) rises, each leaning on a different stronghold. Tests: `tests/test_host_war.py`, `tests/test_host_strongholds.py`, `tests/test_crown_invasion.py`, `tests/test_war_tide.py` (plus matching `*_smoke.py` suites).
