# 07 — UI System, Persistence, 3D Wiki Exporter & Testing

This final chapter documents how HUD panes and modals are layered and dragged, how atomic JSON saves work, how `[F5]` updates and `[F8]` quick-restarts work, how `wiki/export.py` extracts 3D Ursina models headlessly for GitHub Pages, and how to write unit tests.

---

## 1. Native Ursina `camera.ui` Conventions

### 1.1 Fixed Draw-Order Layering (`ui.theme.ui_layer`)
All `ui/*.py` modules import the single shared draw-bin helper from `ui/theme.py` (consolidated from 14 per-module `_ui_layer` copies in PR #390):
```python
from ui.theme import ui_layer

def ui_layer(ent: Entity, order: int) -> Entity:
    ent.setBin("fixed", order)
    ent.setDepthTest(False)
    ent.setDepthWrite(False)
    return ent
```
**Standard Draw-Order Bands Across the Codebase:**

| Draw Bin Range | UI Layer |
| :--- | :--- |
| `4 – 9` | World-projected 3D overhead UI: Monster HP bars (`6–8`), NPC nameplates & speech bubbles (`5–9`) |
| `10 – 38` | Persistent Draggable HUD Panes: Chat (`12–28`), Overworld/Tomb Minimaps (`14–36`), Thought Bubble (`20–27`), Toast & Proximity Hint pills (`32–34`), Player Health Bar (`38–43`) |
| `44 – 68` | Active Spell Buff Bar (`44–47`), Help Overlay (`50–52`), Draggable 5×5 Inventory & Hover Tooltip (`47–68`) |
| `158 – 200` | Action bar (`158–190`, above the spellbook so it stays usable) and its drag ghost (`195–200`) |
| `90 – 150` | Full-Screen / Tabletop Modals: Full Map (`90–110`), Inn Lodging / Stash / Notice Board / Cleric Dialog (`110–128`), Story Note (`80–86`, raised by `MODAL_LAYER_DELTA`), Parchment World History Book and Spellbook (`130–150`) |
| `158 – 168` | Topmost Global Modal: `[U]` Fast-Travel Destination Picker (`158–165` + negative Z `-0.20..-0.26` so mouse clicks raycast cleanly above open Inventory/Map panes!) |

> **Important Raycast Rule for Clickable Quads:** When placing a modal backdrop `Entity(..., collider="box")` over other clickable UI, set **both** a higher `ui_layer(..., order)` (visual draw order) **and** a more negative `z` coordinate (e.g. `position=(0, 0, -0.20)`), because Ursina's 2D mouse picker sorts collider hits by camera-space Z depth!

> **Lazy Modal Construction & `ModalManager` (`ui/modal_manager.py`):** Dormant modals, dialogs, and overlays (`InventoryUI`, `MerchantShopUI`, `CatchBookUI`, `HistoryBookUI`, `CookingUI`, `MercenaryInventoryUI`, `MercenaryHireUI`, `AuctionHouseUI`, `ExplorerTradeUI`, `PersonalStashUI`, `InnLodgingUI`, `TavernNoticeBoardUI`, `NpcContextMenuUI`, `ExplorerContextMenuUI`, `MerchantDialogUI`, `ClericDialogUI`, `SplitStackModal`, `DiscardConfirmModal`, `DisenchantConfirmModal`, `SideJobConfirmModal`, `StoryNoteUI`, `LetterUI`, `ExplorerNotesModalUI`, `FenceDoorFeeUI`, `ForestmanTollUI`, `OverworldMiniMap`, `TombBlockMiniMap`, `FullMapOverlay`, `ActiveBuffBarUI`, `SummonBuffBarsUI`, plus `main.py`'s help/KO/fast-travel/exit-confirm roots) defer building their Ursina widget trees via `_ensure_built()` until first opened (PR #389/#453/#473). Register modals with `ModalManager.register(name, ui, ..., is_item_window=...)` — it supports `.is_open`, `.is_active`, and `.visible` modals, centralized `is_pointer_over_item_window()` hit-testing (covering `stash_ui` and `auction_ui`), `close_zone_modals()`, and `close_all()`.

### 1.2 Typography & Dirty-Checking
- One face game-wide (PR #475): `install_ui_font()` (`ui/theme.py`) sets `Text.default_font = UI_FONT` and `Text.default_resolution = UI_FONT_PPU` before the first `Text` is built. Dynamic `Text(...)` nodes pass `use_tags=False` so brackets like `[F]` or `[Combat]` are never read as rich-text tags.
- **Parchment & leather theme (`ui/theme.py`)**: shared palette for the dark-tan windows (chat, Inventory/Character, merchant shop, mercenary): `LEATHER`/`LEATHER_DEEP` frames, `TRIM_GOLD`/`TRIM_BRONZE` trims, `TAN_PAGE`/`TAN_PANEL`/`SLOT_BG`/`SLOT_BORDER`/`TIP_BG` faces, `CREAM`/`CREAM_DIM`/`GOLD_TEXT`/`QTY_TEXT` text, and a light `PARCHMENT`/`INK` pair for book pages. Helpers `rgb()`/`rgba()` convert tuples to Ursina colors. `UI_FONT` resolves to project `assets/fonts/UIFont.ttf`, then Trebuchet MS Bold, then stand-ins ending at VeraMono. `ThemedText(Text)` adds the window size bump and inherits the `Text.font` setter, so creating a label never clears the shared glyph atlas. The face is proportional: wrap by drawn width with `wrap_to_width(probe, text, width, indent)` (chat and themed windows, PR #476), not by character count. New windows should take colors from `theme.py` instead of hardcoding RGB, and use `ThemedText`.
- Always cache `self._last_text` before assigning `txt_entity.text = new_str`.

### 1.3 Draggable Modular Panes & `PadlockToggleButton` (`ui/padlock_widget.py`)
Five HUD panes are user-draggable across the full viewport (`[-0.5 * aspect_ratio, +0.5 * aspect_ratio] × [-0.5, +0.5]`):
1. **Player Health Bar** (`PlayerHealthBarUI` in `ui/buff_bar_ui.py` — `ActiveBuffBarUI` dynamically anchors right above `health_bar_ui.buff_anchor`!)
2. **Overworld Minimap & Tomb Minimap** (`ui/map_ui.py` — `TombBlockMiniMap` renders corner landmark pips via `tomb_room_landmark_tags(rm)`: gold TR = return portal, amber TL = unopened chest, cyan BR = unactivated `[F]` room interactive)
3. **Chat Box** (`MMOVisuals` in `assets/npcs/mmo_visuals.py`)
4. **5×5 Inventory** (`InventoryUI` in `ui/inventory_ui.py`)
5. **Action Bar** (`SpellBarUI` in `ui/spell_bar_ui.py`, dragged by its grip, frame or an empty slot)

All five share the exact same UX pattern via `PadlockToggleButton`:
- Locked by default (closed slate-silver shackle).
- Clicking the padlock toggles `self.locked = False` (shackle lifts & glows warm gold, plus an outer gold highlight border appears around the pane).
- While unlocked, holding `mouse.left` inside `is_pointer_over()` (excluding the padlock button itself) drags `self.root.position = (clamped_x, clamped_y)`, and final HUD positions persist across restarts in `save.json` (`hud_positions`).
- `main.py` checks `is_pointer_over()` on all HUD panes before triggering `Left-Click` weapon swings (`L1601–L1608`).

---

## 2. Save File Persistence (`core/save_data.py` & `PlayerProfile`)

- **Save Path:** `~/.mesa-adventure/save.json` (`C:\Users\<user>\.mesa-adventure\save.json` on Windows). Pass `--no-save` on the CLI to run without reading or writing `save.json`.
- **Atomic Crash-Safe Write (`save_profile`, `L26`):** Writes compact JSON to `save.tmp` first, then calls `tmp.replace(path)` so a power loss or crash mid-write can never corrupt `save.json`.
- **Unreadable saves are never overwritten silently:** if `load_profile` fails, the file is copied to `save.unreadable-YYYYmmdd-HHMMSS.json` and the player is told (`PlayerProfile.load_warning`). If the copy also fails, `save_blocked` stops `save_profile` from writing.
- **Write cadence:** `persist()` throttles disk writes to once per second; `persist(flush=True)` writes at once.
- **Current Top-Level JSON Schema (`PlayerProfile.to_dict`, `assets/professions/core.py` L202):**
  ```json
  {
    "version": 1,
    "discovered_landmarks": ["crownwatch_square", "valley_tavern"],
    "professions": {
      "fishing": { "name": "fishing", "level": 3, "xp": 40, "total_catches": 7, "shiny_catches": 1 }
    },
    "catalog": {
      "brook_trout": { "species_id": "brook_trout", "count": 4, "shiny_count": 0, "best_cm": 31.2, "first_biome": "valley" }
    },
    "inventory": { "active_bag_idx": 0, "bags": [ ... ] },
    "currency": { "total_copper": 142 },
    "show_enemy_health_bars": false,
    "sun_shadows": true,
    "owned_tavern_room": null,
    "inn_stash": { "active_bag_idx": 0, "bags": [ ... ] },
    "no_vacancy_hours_remaining": 0.0,
    "hud_positions": {},
    "spellbook": { "known": { "apprentice_heal": 6 }, "page_misses": { "adept_slow": 1 } },
    "action_bar": { "slots": ["spell:apprentice_heal", "", "", "", ""], "hidden": false },
    "emergence": { ... },
    "quest_log": { ... },
    "npc_purses": { "merchant_vane": 12000 },
    "far_shore": { "chart_owed": false, "chart_found": true, "unlocked": true },
    "mercenary_data": { "species_id": "merc_rogue", "level": 5, "xp": 0, "unspent_stat_points": 0, "allocated_stats": { "dexterity": 2, "vitality": 2, "strength": 0, "magic": 0 }, "...": "..." },
    "merc_wage_hours_left": 168.0,
    "garden": { "unlocked": true, "paid_season": 0, "welcomed": true, "beds": [ { "herb_id": "orange_milkweed", "planted_at": 41.5 } ] },
    "pond": { "unlocked": true, "paid_season": 0, "welcomed": true, "batch": [["emberwhisker", 31.5, false]], "stocked_at": 90.0, "hatch_hours": 72.0 },
    "level": 12,
    "xp": 340,
    "unspent_stat_points": 2,
    "allocated_stats": { "strength": 3, "dexterity": 2, "magic": 0, "vitality": 4 }
  }
  ```
- **What is Session-Only (Not Yet Persisted by Design):** `WorldHistory` Chronicle entries and price charts, active `TombDungeon` layouts, monster HP/positions, and active spell buffs (`PlayerEffectManager`). The calendar (year, day, hour) **is** saved, as `save.json` `world_history`. *(See Section 5 below if you decide to persist the Chronicle later.)*
- **Player position is not saved:** a load starts at `--biome`, so never on the Far Shore. A save without `far_shore` predates the expansion and is owed the chart.

---

## 3. `[F8]` Quick Dev Restart & `[F5]` Manual Git Updater (`core/updater.py`)

- **`[F8]` Quick Restart (`main.py` L1673 → `spawn_restarted_game` in `core/updater.py`):**
  - Persists `save.json`, waits `0.12s` so the `"Restarting mesa-adventure..."` toast renders, spawns `[sys.executable, "main.py", *sys.argv[1:]]` detached in `repo_dir`, and quits the current window. Essential when tweaking 3D visuals or UI coordinates in VS Code!
- **`[F5]` Manual Update (`ManualUpdater` in `core/updater.py`):**
  - Never runs automatically—only on explicit `[F5]` keypress.
  - Runs `git fetch` / checks working-tree cleanliness in a background thread (`poll_result()` in `update()`), fast-forwards `origin/main` if new commits exist, and waits `2.0s` before triggering the clean restart so update toast messages remain readable.

---

## 4. Headless 3D Explorer's Guide Exporter (`wiki/export.py` & `core/ursina_headless_shim.py`)

The web wiki (`wiki/index.html` + `wiki/app.js` using Three.js/WebGL) renders the **exact same 3D models** as the Python game without maintaining duplicate asset files!

### How `wiki/export.py` Works Without a GPU
1. `install_ursina_shim()` (`core/ursina_headless_shim.py`, re-exported by `wiki/export.py` as `_install_ursina_shim` / `_ShimEntity` for backwards compatibility) injects fake `ursina`, `ursina.shaders`, and `panda3d.core` modules into `sys.modules` **before** importing any `*_visuals.py` module.
2. `ShimEntity` records every child `Entity`'s `model` (`"cube"`, `"sphere"`, `"cone"`, `"cylinder"`, `"torus"`, or custom `Mesh` vertices), `position`, `rotation`, `scale`, `color` (`[r, g, b, a]`), and `unlit` flag, while `wiki/app.js` animates spell FX nodes (`projectile`, `aura`, `rising_ring`, `overhead_cross`, `sky_bolt`, `sky_bolt_flash`).
3. The exporter instantiates every monster in `MONSTER_TYPES` + `MONSTER_VISUAL_BUILDERS`, every Fish/Mineral/Herb/Dish/Potion/Forgecraft item, every ranked spell in `SPELL_CATALOG`, every biome diorama, and **445 exported items** (`ITEM_CATALOG` + drop-only/rare familiars via shared zero-coplanar 3D builders in `assets/items/item_models_3d.py`), serializing them into `wiki/data.json`.
4. The **World Atlas** is a committed voxel-diorama image with clickable biome outlines (`wiki/world-map.jpg`, `wiki/world-map-regions.js`), drawn by `tools/render_world_map.py` (needs Pillow) and re-run only when that script changes. Every biome in `wiki/export.py` needs an entry in its `BIOME_CENTERS`, `GROUND` and `ELEVATION` (`tests/test_wiki_world_map.py`).
5. GitHub Actions (`.github/workflows/deploy-wiki.yml`) runs `pip install numpy && python wiki/export.py --out wiki/data.json` on push to `main` and deploys the `wiki/` folder to GitHub Pages.

> **Shim Compatibility Rule:** Inside `__init__` of any Monster, Fish, Mineral, or Herb visual builder, stick to standard Ursina `Entity(parent=..., model=..., position=..., rotation=..., scale=..., color=..., shader=..., unlit=...)` primitives and `Mesh(vertices=..., normals=...)`. Avoid calling live window/OpenGL methods inside `__init__` so headless export always succeeds!

### 4.1 The Live Realm (`tools/live_realm/run_realm.py`, `wiki/realm.html`, PR #505)
A hosted spectator world with no player. It runs the game's own `EmergenceManager`, `WorldHistory` and explorer chat (`MMOSimulator`) with no rendering, and is separate from any local save. `wiki/realm.html` shows its chat, chronicle, prices and standings. Prices are one chart of all six goods as percentages of base price, with a tooltip and a legend that hides or highlights lines (PR #506).

- **Hourly job** (`.github/workflows/live-realm.yml`, at :17 or on demand): restore the save from the `realm-data` branch, catch up to now (54 game hours per real hour, the game's LIVE clock; at most 90 game days), write `state.json` + `feed.json`, and force-push them as a single commit. Saves can predate a price group: `Realm` starts missing groups with an empty series. Only a missing branch may start a new world; any other restore failure stops the job.
- **Backups:** `backups/state-YYYY-MM-DD.json` on `realm-data`, one per real day, newest 7 kept.
- **Local run:** `..\mesa-adventure\.venv\Scripts\python.exe ..\mesa-adventure\tools\live_realm\run_realm.py --serve` serves the page at `http://127.0.0.1:8765` (`--fresh` starts over, `--hours N` advances exactly, `--rate` changes the pace). Output goes to the gitignored `tools/live_realm/out/`.
- **When you change the simulation:** the realm runs whatever is on `main`. The runner also saves what the game does not (chronicle entries, price series, chat and every `random.Random` reachable from `EmergenceManager`), and uses `MMOSimulator._generate_explorer_chat`, `_recent_idle` and `WorldHistory._price_accum`, so renaming any of these breaks it. Bump `STATE_VERSION` for an incompatible save; the job then fails until the realm is restarted with `--fresh`.
- A reloaded realm is not bit-identical to an unbroken one, because `to_dict` rounds some floats.
- GitHub disables scheduled workflows after 60 days without repository activity.

---

## 5. Recipes

### Recipe A: Building a New Draggable HUD Pane with Padlock
```python
from ursina import Entity, Text, camera, color, mouse, window
from ui.padlock_widget import PadlockToggleButton
from ui.theme import ui_layer

class CompassReadoutPane:
    _W: float = 0.26
    _H: float = 0.06

    def __init__(self, parent: Entity) -> None:
        self.locked: bool = True
        self._dragging: bool = False
        self._drag_off: tuple[float, float] = (0.0, 0.0)
        self.root = Entity(parent=parent, position=(0.0, 0.44, 0.0))

        self._unlock_border = ui_layer(
            Entity(parent=self.root, model="quad", scale=(self._W + 0.012, self._H + 0.012),
                   color=color.rgba32(252, 206, 76, 230), enabled=False), 35
        )
        ui_layer(Entity(parent=self.root, model="quad", scale=(self._W, self._H),
                        color=color.rgba32(16, 22, 34, 232)), 36)
        self.label = ui_layer(Text(parent=self.root, text="HEADING", origin=(0, 0), scale=0.68, use_tags=False), 38)
        self.padlock = PadlockToggleButton(
            parent=self.root,
            position=(self._W * 0.5 - 0.022, 0.0),
            on_click=self.toggle_lock,
            size=0.024,
            base_order=39,
            locked=True,
        )

    def toggle_lock(self) -> None:
        self.locked = not self.locked
        self._dragging = False
        self._unlock_border.enabled = not self.locked
        self.padlock.set_locked(self.locked)

    def is_pointer_over(self) -> bool:
        if not self.root.enabled:
            return False
        wp = self.root.world_position
        return abs(float(mouse.x) - float(wp.x)) <= self._W * 0.52 and abs(float(mouse.y) - float(wp.y)) <= self._H * 0.55

    def update(self) -> None:
        if self.locked:
            return
        if mouse.left:
            if not self._dragging and self.is_pointer_over() and not self.padlock.is_pointer_over():
                self._dragging = True
                self._drag_off = (float(self.root.x) - float(mouse.x), float(self.root.y) - float(mouse.y))
            if self._dragging:
                half_x = 0.5 * float(window.aspect_ratio) - self._W * 0.5
                half_y = 0.5 - self._H * 0.5
                nx = max(-half_x, min(half_x, float(mouse.x) + self._drag_off[0]))
                ny = max(-half_y, min(half_y, float(mouse.y) + self._drag_off[1]))
                self.root.position = (nx, ny, 0.0)
        else:
            self._dragging = False
```
Don't forget to add `or self.compass_pane.is_pointer_over()` to the left-click attack guard in `main.py` (`L1601`)!

---

### Recipe B: Adding a New Persisted Field to `save.json`
1. Open `assets/professions/core.py` and add your field with a safe default on `PlayerProfile` (`L144`):
   ```python
   favorite_biome: str = "valley"
   ```
2. Serialize it in `PlayerProfile.to_dict()` (`L202`):
   ```python
   "favorite_biome": self.favorite_biome,
   ```
3. Deserialize it defensively with `.get(...)` in `PlayerProfile.from_dict()` (`L219`) so existing `save.json` files without the key load seamlessly:
   ```python
   prof.favorite_biome = str(data.get("favorite_biome", "valley"))
   ```
4. Call `self.persist()` in `main.py` whenever the value changes, and add a round-trip assertion using `tempfile.TemporaryDirectory()` + `save_profile` / `load_profile` in `tests/test_mesa.py`!

*(Note for future Calendar + Chronicle persistence: keep `WorldCalendar` `{year, day, hour}` inside `save.json`, and store Chronicle entries in an append-only `~/.mesa-adventure/chronicle.jsonl` file—1 JSON line per event—plus cache wrapped lines incrementally in `HistoryBookUI` so `save.json` stays tiny and opening multi-year Chronicles stays `<2 ms`.)*

---

### Recipe C: Two-Tier Testing (`tests/test_mesa.py` & `tests/test_smoke.py`)

`mesa-adventure` maintains **two complementary test suites**:

1. **Headless Unit Tests (`tests/test_mesa.py` — 970 tests auto-discovered across 67 modular `test_*.py` suites):**
   - `test_mesa.py` uses `load_tests()` to auto-discover every `tests/test_*.py` module excluding `*_smoke.py` (so newly added unit test files are picked up automatically without manual import lists). Run it by path: under `unittest discover`, `load_tests` receives a `pattern` and adds nothing, so no test runs twice (guarded in `tests/test_living_world_tooling.py`). During iteration, run a single subsystem module directly with `python -m unittest -q -f -b tests/test_<subsystem>.py` (e.g. `test_world_biomes`, `test_dungeons_interiors`, `test_cinder_city`, `test_monsters_companions`, `test_combat_spells`, `test_items_economy`, `test_professions`, `test_living_world_tooling`, `test_alchemy`, `test_auction_house`, `test_blood_moon`, `test_card_game`, `test_card_table_spot`, `test_card_tournament`, `test_cemetery`, `test_story_quests`, `test_delve_consignment`, `test_ecology`, `test_emergence_extensions`, `test_emergence_tier2`, `test_explorer_trade`, `test_far_shore`, `test_forgecraft`, `test_fort_garrison`, `test_frontier_endgame`, `test_frontier_outposts`, `test_guilds`, `test_hides`, `test_indoor_clock_and_map`, `test_indoor_cutaway`, `test_inn_stations`, `test_item_market`, `test_market`, `test_merc_errand`, `test_merc_roster`, `test_passive_holdings`, `test_pets`, `test_salvage`, `test_silent_couplings`, `test_status_effects`, `test_tab_focus`, `test_tavern_bar`, `test_threat`, `test_vendors`, `test_virtual_explorers`, `test_war_table`, `test_war_table_raids`, `test_wood`, `test_work_orders`, `test_world_events`). Shared cached fixtures (`clone_world_data()`, `get_wiki_data()`, `cached_dungeon()`, `get_shared_emergence_year_run()`) live in `tests/_mesa_base.py`.
   - Zero window/GPU initialization; exercises pure-Python world math, all **14 biomes** (incl. Cinderstead), dungeon generation (incl. Old Cinderstead & Leap/Blink tomb vaults), all **100 monster species** (incl. **Lirael the Bard**, `OgreWarlord`, `YetiPatriarch`, `RuneforgeSentinel`, the 6 Cinderstead species incl. `Cultist`, and Ember Savannah wildlife), **100 spells** (incl. 4 persistent Bardic Songs & Morph Werebear/Cheetah), **441 catalog items** (`1,390` total items incl. 200 lazy Bestiary Cards & lazy hides/timber) & Diablo-style roll/pricing math, 4-stat character calculations, professions, economy, emergence & world-event simulations (`world_event_director` persistence), single-component & zero-coplanar 3D geometry audits, AST undefined-name static analysis, and atomic `save.json` round-trips.
2. **Offscreen Ursina Startup & Gameplay Smoke Runner (`tests/test_smoke.py` — 30 E2E smoke tests):**
   - Calls `main.configure_ursina_environment()`, boots a single shared `--no-save` `MesaUrsinaApp` inside a Panda3D `offscreen` window (`tests/_shared_smoke_app` state-reset & `stub_offscreen_mouse` helpers), and runs all local `TestCase` classes (`TestOffscreenStartupSmoke`, `TestReviveHaloSmoke`) plus the other `test_*_smoke.py` files in one process (auction house, bank, black market, Blood Moon, card table, dwarven miners, fort & holdings, map modes, mercenary errand, pets, spellbook, Tab focus, vendors, War Table, world events): verifies overworld chunk/art caches, `MerchantShopUI` & specialty shops (with **Ctrl-to-Compare** tooltips), `AuctionHouseUI` & interior nameplate teardown, `FortCommandUI` & `HoldingsLedgerUI` with live troop rigs, mercenary quest turn-in errands, 3D weapon/staff equipping, `sun_tomb` / `smugglers_grotto` / `shattered_keep` / `the_ossuary` / `forsaken_chapel` dungeons, the Sunken Bell-Shrine shaft elevator → `desecrated_fane` fast-travel guards, campfire Cooking/Alchemy, revive halos, and the **Escape Exit Confirmation modal** (`EXIT GAME?`).
   - `tests/test_story_quests_smoke.py` is excluded from that runner; run it by name after quest changes.

### Recent UI & Wiki Highlights
- **3D Tabletop Bestiary Cards (`world/tavern_cards_visuals.py`, PR #535):** Live Bestiary Cards matches in The Pinecrest Inn and against overworld explorers render directly in 3D on an oak-and-felt tabletop board with an elevated seated camera (`CAM_HEIGHT_OFFSET=1.62`, `CAM_FOV=56.0`), animated 3D woodblock card slabs (`card_texture` + 360° flip-and-owner-swap), pure-math ray-plane cell picking (`ray_intersect_horizontal_plane`, `world_to_board_cell`), projected dark-ink card nameplates & flip-preview badges, a right-aligned vertical hand strip, and full keyboard-only play (`1`–`5`/`8` select card, `Space`/`Enter` toggles `1`–`9` grid-placement badges, `1`–`5` post-match prize claim, `Esc` cancel/stand up). Overworld matches spawn a makeshift crate-and-blanket camp table with log benches (`makeshift_table=True`) at the nearest clear, dry, level spot from `core/card_table_spot.py` (`find_card_table_spot`, using `WorldData.is_clear`), or fall back to the flat `CardGameUI` window when there is no room (PR #542). They seat and align the challenged explorer with weapons stowed, and temporarily hide the HUD, mercenary/pet, and nearby bystanders. **Leaving the table:** `stop()` settles first (`_settle_before_leaving`): an unclaimed prize is picked for the player (`BestiaryMatch.best_prize_index`, also used by `CardGameUI`), and a Card Cup match in progress is conceded after an `[Esc]` warning. The HUD is hidden while seated, so `on_result` may return a line for the finish screen and toasts are held until the player stands up.
- **Map Modes, Indoor Map & Zone/Clock Pill (`core/zone_manager.py`, `ui/map_ui.py`, PR #535, #541):** `[M]` runs one cycle in every area, `next_map_mode(mode, has_minimap)`: minimap → full → clock → off, with no minimap in buildings. The overworld, tombs, Old Cinderstead and buildings each keep their own mode (`overworld_map_mode`, `tomb_map_mode`, `cinder_city_map_mode`, `indoor_map_mode`, picked by `_map_mode_attr`); the close button on a corner panel sets that mode to `off`. `resolve_overworld_map_coords()` resolves buildings with `ZoneSpec.exit_pos_fn` to their overworld entrance and `display_name` so the full overworld map pins the player at the building rather than local `(0, 0)`. The `clock` mode is `IndoorClockPill`: zone name, time of day and Blood Moon (`indoor_clock_phase_style`). Covered by `tests/test_indoor_clock_and_map.py` and `tests/test_map_modes_smoke.py`.
- **War Table UI (`ui/war_table_ui.py`, `ui/war_table_art.py`, PR #532):** a `ModalManager` modal (`war_table`, `close_on_zone_change=True`) that owns no rules: clicks become engine commands, and the engine's `Event`s are queued and played back one at a time while input waits. `open(factory)` starts practice; `open_raid(RaidSetup)` shows a real raid's stakes and reports through the `begin` / `settle` / `checkpoint` / `dismiss` callbacks. Once begun, a raid always settles, even when a zone change closes the window. Keys: `[H]` hold, `[T]` special order, `[Q]`/`[E]` turn, `[Z]` undo move, `[A]` auto-play, `[R]` twice to retreat, `[Esc]` cancel or close. Tokens and terrain are numpy pixel art; raiders reuse the Bestiary Card sprites. Rules: chapter 06, Recipe P.
- **Fort Command & Ledger of Holdings UI (`ui/fort_command_ui.py`, `ui/troop_icons.py`, `ui/holdings_ledger_ui.py`, PR #531):** Both are thin view modals registered with `ModalManager` (`fort_command`, `holdings_ledger`, `close_on_zone_change=True`) fed by `main._build_fort_view` / `_build_holdings_view`. `[F]` at any friendly frontier fort opens `FortCommandUI`, displaying the Warden's Charter / fort treasury ledger on the left, an 8-card grid on the right with **Garrison** and **Workers** tabs (`_set_tab`, view only; reopening returns to Garrison) and procedural 2D emblems from `ui/troop_icons.py` (`build_troop_icon`, `set_troop_icon_dimmed`), and bottom Bolster / Hearth Rest / War Table buttons. Cards of weakened troops show `Refitting: n/m strength`. On the Workers tab (PR #546) the same cards send `hire_worker` / `dismiss_worker` to `main._on_fort_action`, a green caption marks the biome's plentiful good, and `crew_info` below shows building speed and stored goods. The ledger's fort rows also list the worker count. `HoldingsLedgerUI` presents all 6 passive-income tabs (`Forts`, `Trade Charters`, `Guild Stakes`, `Bank Deposits`, `Sponsorships`, `Kitchen Contract`) with host-scoped edit permissions (Captain Vane; Banker Maud at the Crownwatch Bank for stakes, deposits and sponsorships; Bramwell) and `[Tab]` cycling / wheel paging. Covered by `tests/test_fort_holdings_smoke.py` and `tests/test_bank_smoke.py`.
- **Frontier Map Tug-of-War, Waypoints & Chronicle War-Table (`ui/map_ui.py`, `ui/history_book_ui.py`, PR #528, #529):** The Overworld Map displays a proportional 3-zone Frontier Tug-of-War slider (`frontier_tug_of_war_layout`), tier-scaled clickable fort pins (`CAMP T1`..`KEEP T5` / `RAID T1`..`BASTION T5`) that fast-travel directly to uncontested T2+ friendly forts, or to the player's own chartered fort while it is raided (`on_travel_outpost`; cyan border = travel available), and right-hand side cards for active `FRONTIER BONUSES` / `FRONTIER DEBUFFS` (`frontier_active_modifiers`) plus per-fort `FRONTIER FORTS (T1-T5)` build progress. Player camps are no longer persisted or rendered on maps (`player_camps` removed from `save.json`), and the redundant blue coordinate readout was removed from the full map. `HistoryBookUI`'s Standings tab includes a **Frontier War-Table** showing frontline tier, ASCII tug-of-war bar, and every fort's `[T1..T5]` building, build `%`, tenure, and sabotage status.
- **Quieter toasts (PR #449):** successful item pickup, equip/unequip, spell casts and camp pitching report in chat only; refusals and fizzles still toast, and the tomb entry toast is just the dungeon name. The dropped-item hover card (`assets/combat/visuals.py` `_GroundItemCalloutOverlay`) uses `ThemedText`, wraps long lines and sizes its width with `compute_tooltip_width`.
- **Far Shore & Old Cinderstead maps (PR #507, #516):** the minimap and full map switch to the Far Shore's own texture/landmarks while there, and to Old Cinderstead's fog-of-war city map + `CinderCityMiniMap` (`_build_city_map_texture`) while inside `cinder_city`. The QA reachability audit treats the landing as a second overworld entrance (`Zone.also_from`, `tools/qa/zones.py`).
- **Bestiary Cards UI & Real-Life Holographic Renderer (`ui/card_game_ui.py`, `ui/card_art.py`, PR #517):** `[Y]` toggles the draggable (`PadlockToggleButton`) 100-card Binder & Deck Builder (persisted in `PlayerProfile.card_collection` in `save.json`, hiding the HUD via `is_hud_unobstructed`). `ui/card_art.py` renders `72×96` nearest-filtered Style C2 Tavern Woodblock Tile textures with 8-phase real-life ink-over-foil Holographic diffraction (metallic rainbow sweep + angle-gated cosmos glints underneath opaque monster ink). Match mode includes live orthogonal flip previews, card hover tooltips, and post-match **Rematch** / **Edit Deck (Binder)** actions.
- **Unified Mercenary Errands Tab & Live Realm Chronicle Tabs (PR #508, #512):** `ui/mercenary_ui.py` adds a dedicated Errands tab consolidating quest turn-in and rent errands; `wiki/realm.html` splits the Live Realm chronicle into category and treasure tabs.
- **Inventory Interaction Layer** (`ui/inventory_ui.py`, `ui/split_stack_modal.py`, `ui/merchant_shop_ui.py`, `ui/mercenary_ui.py`): inventory, mercenary inventory, chat and minimap windows all carry close buttons; stacks split through a modal and drop onto hidden-gear grid cells or other inventories; dragging a pack item onto the mercenary window transfers it; dragging a pack or mercenary-bag item out into the game world (or single-clicking it to pick it up on the cursor, then clicking the world) opens the `DiscardConfirmModal` (`ui/discard_confirm_modal.py`, Yes `[Y]` / No `[N]`/Esc) and Yes destroys the item for good, with nothing left on the ground (`MesaUrsinaApp._request_discard` / `_on_discard_confirm`; the merc window polls its own drag in `MercenaryInventoryUI._poll_drag` and `main.py` forwards world clicks via `drop_selected_outside`); vendors buy whole stacks and trade notices go to chat (speech bubbles for them were removed). Merchant side jobs (Supply Run, Caravan, Commission, Shortage Bounty) ask first through the small `SideJobConfirmModal` (`ui/side_job_confirm_modal.py`, Yes `[Y]` / No `[N]`/Esc, registered with `ModalManager` as `side_job_confirm`). The mercenary hire screen (`MercenaryHireUI`) shows `Lv N` over `HP DEX VIT` on each card, no longer lists an "Active Merc" line, and seats its replace-confirm bar below the cards. Drag ghosts, item tooltips and the split dialog render above every window via `MODAL_LAYER_DELTA` / `raise_ui_layers()`.
- **Hands / Feet slots** (`ui/character_screens.py` `EQUIP_SLOTS`, `ui/item_icon_variants.py`): the equipment page shows 9 tiles; HANDS sits to the right of LEGS (connector from the spine/legs) and FEET below LEGS. `_hands`/`_feet` (`_glove`/`_boot` primitives) draw the `armor_*_hands|feet` families, and `build_variant_icon(..., tint)` recolors with the RGB tint carried in the icon key (`<base>@<n>!<rrggbb><rrggbb>`). The wiki exporter (`wiki/export.py`) builds connected dioramas for `hands`/`feet` (lanyard/cord bar keeps each item one connected component, which a test enforces) and `wiki/app.js` Slot filter lists Hands and Feet.
- **Item Icon Variants** (`core/icon_variants.py`, `ui/item_icon_variants.py`, `ui/ingredient_icons.py`): armor class/slot, staves, necklaces and charms each have `ICON_VARIANT_COUNT = 20` 2D variants encoded as `<base>@<n>` (stable hash of the item id; `0` = legacy art), drawn inside a safe box so full-length staves and shorter wands fit; fish/herb ingredients get per-species icons; the Character tab and the *Shadow Stealth* buff have bespoke icons.
- **Wiki Lore & 3D Forging Models** (`assets/monsters/lore.py`, `assets/professions/forgecraft_visuals.py`, `wiki/export.py`, PR #423–#424): `wiki/export.py` draws concise in-world flavor descriptions from `assets/monsters/lore.py` and item/spell catalogs rather than exposing Python implementation notes (enforced by a guard test in `tests/test_living_world_tooling.py`), and Forging ranged ammo (arrows, bolts, pellets) plus cut gems render with distinct 3D models in `wiki/data.json`.
- **World-Space Nameplates** (`ui/world_plate.py`): monster/NPC nameplates and speech bubbles are depth-tested, constant-screen-size plates that hide behind buildings and tents (replacing the old `camera.ui` nameplate root).
- **Game Cursors** (`ui/game_cursor.py`): generated 32×32 `.cur` OS hardware cursors (steel gauntlet; spell-target reticle during beneficial-spell targeting) cost zero draw calls and restore automatically when the pointer leaves the window.
- **Chat:** tabs (`All`/`Dialogue`/`Combat`) no longer bleed stale lines after switching tabs or layouts; mercenary lines are orange; catches and trade notices are logged to chat; profession gather banners are hidden.
- **Buff Bar, Pixel-Art 2D Status Icons & Tooltips (`ui/status_icons.py`, `ui/buff_bar_ui.py`, PR #406/#473):** `ui/status_icons.py` defines `10×10` pixel-art grids (`resolve_icon_art` picks by spell id, name, or potion `stack_group`, including `cleric`, `portal`, and `rewind` glyphs) shared across the player buff bar, spellbook, monster HUD, and mercenary stats page (Stop clock and Stealth mask stay bespoke). Summoned companions' buff/debuff icons have hover tooltips, and the player buff tooltip stays on-screen when the HUD strip sits at the top.
- **Cooking / Alchemy / Forge Window & Catch Book (`ui/cooking_ui.py`, `ui/catch_book.py`):** five-slot campfire UI registered with `ModalManager` (`close_on_zone_change=True`); `Tab` / header tabs switch between **Cooking**, **Alchemy**, and **Forge** (plus Gear Salvage and Disenchanting, chapter 04 §2.4–2.6). `DisenchantConfirmModal` (`ui/discard_confirm_modal.py`, a `DiscardConfirmModal` subclass registered as `disenchant_confirm` and assigned to `CookingUI.confirm_modal`) guards Magic-or-better and socketed gear; closing the window closes it. Forge preview and result lines are wrapped with `textwrap`. Potion and reagent icons come from `ui/alchemy_icons.py`. The Catch Book (`ui/catch_book.py`, PR #402; re-skinned in PR #445) uses a 3-row Gathering (`[1]` Fish, `[2]` Mine, `[3]` Herb) / Crafting (`[4]` Cook, `[5]` Brew, `[6]` Forge) / Collection (`[7]` Pets) tab layout, generated from the data-driven `CatchBookUI._TAB_GROUPS` (rendered as parchment ribbon tabs on the right edge with `discovered/total` progress, `_RIB_*` constants; `tests/test_pets.py` asserts every `_CATALOG_BY_PROFESSION` key is on the bar). **PR #445 album layout:** an open-book skin (leather ring + bronze trim as hollow strips so the 3D stage shows through the see-through plate window). The left page is a 5-column tile grid built from `_layout` rows `("h", group)` / `("t", [catalog idx])` and a flat `_display` list, grouped by biome (`BIOME_DISPLAY_NAMES`), potion family, forge kind, or `Familiars`; a fixed pool of `_POOL_TILES` tiles / `_POOL_HDRS` headings is recycled by `_refresh_tiles`. Filter chips (`all` / `missing` / `variants` via `_on_chip`) feed `_filter`; there is no zone filter and no top header bar (PR #461). Profession level and an XP bar sit at the top right of the left page (`_show_level`; Forge shows Mining, Pets hides it). Each tile shows a 2D specimen icon and, once the variant is logged, an outlined gold star (`ui.specimen_icons.render_star`); undiscovered specimens show a flat dark silhouette. A real scrollbar (up/down arrows, track click, draggable thumb, mouse wheel `scroll(rows)`; `_layout_scroll`, `_follow_selection` scrolls only on selection change) sits beside the grid; `W/S` move by row, `A/D` step by entry. The info card (`_style_card`) shows no bracketed variant tags; mining/cooking titles read `Pristine X` / `Masterwork X` when the variant is shown, and long titles shrink to fit. **2D icons (`ui/specimen_icons.py`):** no image files exist; `CatchBookUI._build_icon_source` runs the same 3D builder as the plate into a disabled holder entity (pets via `build_pet_rig(..., batch=False)`, since batching merges bones), `collect_boxes` reads back each cube (custom meshes become their bounding box), and `render_icon` paints a shaded 3/4 view with Pillow (72x44, 4x supersampled) wrapped in an `ursina.Texture`, cached in `_icon_cache[(tab, id, known)]` per session. `tests/test_professions.py` covers `specimen_icons` headlessly. The **Menagerie** tab (`PET_SPECS`, `_refresh_pets`) has no XP or shiny variants: rows show `[+]` met / `[*]` following / `[.]` unmet, undiscovered pets render as a dark unlit `_silhouette`, and the rig (`build_pet_rig`, turned 160 degrees because rigs face +Z while the studio camera looks along +Z) is animated in `update()`. A pet is "met" the first time it is summoned (`PlayerProfile.pets_discovered`). `InventoryUI.on_use_pet` (double-click or right-click on a `subtype == "pet"` item; wired by `main._on_use_pet_item`) calls/dismisses the pet instead of equipping it. `save.json` gains `active_pet` (str) and `pets_discovered` (sorted list), both sanitised on load. `tests/test_pets_smoke.py` boots the real app to exercise summon/follow/dismiss, the Menagerie tab and the Catch Book clearing the pack and buff strips.
  Pond hybrids show the `HABITAT_NAMES` label ("Pinecrest Inn Pond") instead of a biome.
- **Spellbook (`ui/spellbook_ui.py`, `ui/spell_art.py`, PR #465):** `[L]` opens a parchment two-page spread, each rank starting a new page of 16. Hovering describes a spell; dragging it (or pressing `1`–`5`) puts it on the action bar. The window is scaled to `0.94` and raised so the bar stays clear below it. Spell glyphs reuse the status-icon grids with a one-pixel ink outline; Spell Page items draw the glyph on a tan scroll with rank pips.
- **Action Bar (`ui/spell_bar_ui.py`, `core/action_bar.py`, PR #465):** five slots for spells and consumables. Left-click or `1`–`5` casts; right-click on a spell aims it (`main._aim_action_slot`). With nothing targeted, Dispel falls on the player only if `PlayerEffectManager.has_cleansable()`, otherwise no charge is spent. Items are stored by item id, not bag position, so a slot survives pack moves and running out (it fades and shows `0`). Spells show charges, potions show the held count and any shared cooldown. Locked, slots cannot be swapped or cleared, though new spells and items can still be dropped on. Pack drags arrive through `main._on_inventory_drop_outside` (never a discard prompt); spell pages and gear are refused (`is_bar_item`). The X hides the bar, hotkeys keep working, and opening the spellbook brings it back.
- **Wiki Additions** (`wiki/export.py`, `wiki/app.js`): the Explorer's Guide now exports mercenaries, Cooking dishes (normal + Masterwork), the Cobalt Demon / Machine Elf, progressive Items-tab filters (after choosing a core category, secondary facet pills — rarity plus each item's exported `filters` dict — appear; shields are filed under `Armor`), trimmed spell stat cards, a locked-chest model for lock spells, and node instancing through the shim's `NodePath`.
- **Character Window Tabs** (`ui/inventory_ui.py`, `ui/character_screens.py`, `core/quests.py`): `InventoryUI` is now a multi-page character window. A vertical strip of cartoony buttons (`CharacterTabStrip`) sits left of the panel and switches between `inventory`, `equipment` (`EquipmentPage`: tiled paper-doll for head/chest/legs/main/off-hand/neck/charm; a two-handed or dual-wield weapon shows a dimmed icon + `2H` on the off-hand tile; double-click unequips), `stats` (`StatsPage`: character level/XP bar, unspent stat points with `+` allocation buttons that call `PlayerProfile.spend_stat_point()`, STR/DEX/MAG/VIT with base/gear/effect breakdown, derived combat numbers, and hoverable buff/debuff icons read from `inventory_ui.player_effects`) and `quests` (`QuestLogPage`, reading `inventory_ui.quest_log`, a `core.quests.QuestLog` — now fed by Notice Board quests, scrollable, and persisted in `save.json["quest_log"]`). API: `set_tab(name)`, `current_tab`, `set_tabs_locked(True)` (hides the strip and forces Inventory while shop/mercenary side-by-side trading is open). Panel-local coordinates; pages are `Entity` children of `InventoryUI.root` toggled per tab.
- **Ctrl-to-Compare & Dynamic-Width Tooltips** (`ui/inventory_ui.py`, `ui/merchant_shop_ui.py`, PR #426): Item tooltips dynamically size their width to fit long item names/stats cleanly without clipping; holding `Ctrl` while hovering over any unequipped gear item pops a side-by-side `CURRENTLY EQUIPPED` comparison panel for that slot.
- **Story UI & map order (PR #470):** `StoryNoteUI` (`ui/story_note_ui.py`, `[Y]`/Enter primary, `[N]` secondary, Esc close) only reports button presses and is registered with `ModalManager` as `story_note`. The Quest Log pins the story quest on top, labels it `Story` and shows up to three objectives. Clicking a quest card reads it in full; cards that are cut end in `...` (PR #474). Clicking anywhere on the open detail card goes back, and `StoryNoteUI` shows the quest's `Goal:` line above its buttons (PR #478).
- **Reading letters (PR #471):** right-clicking a readable story item in the pack opens `LetterUI` (`ui/letter_ui.py`, parchment sheet; Esc/Enter/right-click/Close), registered with `ModalManager` as `letter`. `InventoryUI.on_read_item(slot_idx)` is tried first in `handle_right_click`; text comes from `readable_page(item_id)` in `assets/items/quest_items.py`.
- **`[Tab]` cycles window tabs (PR #472, `ui/tab_focus.py`):** `MesaUrsinaApp._build_tab_focus()` registers each tabbed window in default-priority order (inventory, cooking, mercenary) with `is_available` / `is_pointer_over` / `cycle`. Clicking or scrolling in one focuses it until it closes. The auction house, Chronicle and Catch Book register as `exclusive` and take `[Tab]` while open. A new tabbed window needs a `cycle_tab()` and a `register` call. `[M]` alone cycles the map; the Catch Book variant toggle is `[V]`.
- **Escape Exit Confirmation Modal** (`main.py`): Pressing `Escape` with no open modal intercepts immediate quit and prompts `EXIT GAME?` (`Y`/Enter confirms, `N`/Escape cancels).
- **Wiki Spell Display, Known Casters & FX Registry** (`wiki/export.py`, `wiki/app.js`, `wiki/index.html`, `assets/magic/spells.py`, PR #433): Spell entries display **Known Casters** only (targets removed; `None (Player / Equipment only)` fallback when empty), synced with live monster spell slots (`status_slots` auto-discovered and guarded by `test_wiki_spell_known_casters_match_actual_monsters_and_omit_targets`). `MagicAttack.wiki_showcase_mode` (`caster` / `target` / `summon` / `lock`) and `_SPELL_FX_BUILDERS` (keyed by `aura_style`) replace hardcoded `is_*` export branches, while `_build_spell_display` exports a target label and `display_stats` consumed directly by `wiki/app.js`; spells have no headline badge (PR #480).
- **Spell Scenes** (`wiki/arsenal_fx.py`, PR #480): the elemental and support spells replace the generic preview with a scene in `SCENES` (`spell_id -> (effect kind, showcased species)`: monsters for offensive spells, allies for friendly ones). Moving nodes carry an `an` block played by `playAnim` in `wiki/app.js`. The 3D view no longer shows a top-left family badge.
- **Unified NPC Context Menu** (`ui/npc_context_menu_ui.py`): `NpcContextMenuUI` replaces disparate Explorer, Merchant, Innkeeper, and Cleric interaction dialogs with one compact floating warm-leather menu anchored near the NPC (`NpcMenuOption`, `ROW_COLOR_*` presets, `CloseToggleButton`).
- **Library Chronicle (`ui/history_book_ui.py`):** `BOOK_TABS` = `("all", "travel", "inn", "gathering", "world", "economy", "treasures", "standings")`. Features shared `CloseToggleButton` + `PadlockToggleButton` (inside top-right border; unlock to drag), a manually hit-tested draggable scrollbar, an **Economy** price-index chart (`PRICE_GROUPS` in `core/history.py`: `fish`, `herbs`, `hides`, `food`, `potions`, `ore`, sampled every `PRICE_SAMPLE_HOURS = 3.0`), **Treasures** (top-20 `ItemMarket` collector lots, opening scrolled to top and marking active auction lots `[on the block]`), and **Standings** (Guilds + Realm Leaders from `core/guilds.py`). Driven from `tick` so it also opens outside the library.
- **Auction House Window (`ui/auction_house_ui.py`):** 7 tabs (`Browse`, `My Bids`, `Watching`, `My Auctions`, `Sell`, `Sold`, `Supplies` — layout polished in PR #404), sorts (`Ending soon`, `Price`, `Rarity`), and gear category filters (`All gear`, `Weapons`, `Armor`, `Shields`, `Trinkets`). Opened via `[F]` on Auctioneer Perrin Vale's compact menu (`Talk` / `Auctions` / `Collect`) or directly at the west-wall lot board. `watched` lots persist inside the `item_market` save block (`"auction"`) and post a quiet chat line two hours before close; `vendor_finds`, `claims`, `chronicle`, `hours`, and `record_price` persist alongside. The bid stepper is clamped to `AuctionHouse.bid_limit(listing, purse)` (coin in hand plus the player's own escrow on that lot); when that is below the minimum bid, the bid buttons hide and the panel shows the amount needed. Seller start/buyout prices are not capped.
- **Vendor Profile Shelves (`ui/merchant_shop_ui.py`):** `get_merchant_stock` resolves `VendorProfile` shelves (`assets/npcs/vendors.py`) with weekly rotating slots and consigned auction finds; `get_merchant_pool` keeps the full category list for the wiki and tests.
- **Standalone Windows `.exe` Builder (`tools/exe-builder/`, PR #435):** `tools/exe-builder/build_exe.ps1` + `tools/exe-builder/launcher.py` package a self-contained Windows `--onedir` deliverable (`MesaAdventure.exe` + `_internal/`) in an isolated `.build-venv` (supports `-Clean`, `-Zip`, `-Console`, `-RepoPath`, `-AppName`; saves/caches still live in `%USERPROFILE%\.mesa-adventure\`). It embeds and bundles the app icon.
- **App Icon (PR #543):** `tools/make_app_icon.py` (Pillow) draws `assets/app_icon/mesa_adventure.ico`: nine sizes, with a simplified drawing at 32 px and below. `main.app_icon_filename()` sets it on the game window. A `.bat` cannot have its own icon, so `tools/make_shortcut.ps1 [-Desktop]` creates a shortcut to the launcher that does. Shortcuts store absolute paths, so they are git-ignored; run it again after moving the repo.
- **CI Dependencies (PR #436):** the Headless Unit Tests workflow installs pinned dependencies from `requirements.lock`.
- **Wiki Professions Nesting (PR #380):** `wiki/app.js` / `wiki/index.html` nest **Professions** under **Items > Professions** with full filters.
- **Interior NPC Nameplate Cleanup (PR #386):** interior NPC nameplates are parented to the 3D scene rather than `ui_root`, so every interior scene (`auction_hall_scene`, `shop_hall_scene`, `castle_scene`, `library_scene`, `temple_scene`) explicitly destroys them on teardown (`tests/test_auction_house_smoke.py`, `tests/test_vendors_smoke.py`).
- **Unmet Requirement Icon Badges & Merc Transfer:** 2D item icons show an unmet-requirement badge and crimson slot wash when the character lacks stats/level (PR #346); dragging a mercenary bag item onto the player's pack transfers it (PR #353); merc equipped gear leaves the bag (PR #364).
- **UI & Visual Polish (PR #364–#377):** Minimap lock/close icons sit top-right with full map controls & layering; distinct reagent icons (`ui/alchemy_icons.py`), continuous sword blades, leather-themed merc/cleric UI; chat lines fill box width before wrapping; Catch Book 3D preview rear display board removed; 3 s glowing golden halo on player respawn and mercenary revival (`build_revive_halo`/`animate_revive_halo` in `ui/spell_fx_shapes.py`).
- **Headless Diagnostic, Balance & 3D Profiling Simulators (`tools/`):**
  - `tools/sim_economy.py` & `tools/sim_emergent_systems.py`: multi-run seeded simulations of `WorldHistory` + `EmergenceManager.tick_game_hours` (`tools/economy_output/`, `tools/emergent_output/`).
  - `tools/sim_combat.py` (PR #416): frame-accurate 20 Hz `CombatController` arena simulator (`10,000+` fights + single-charge spell trials across 6 build archetypes, all combat species, Catacombs `Congregation` packs, 52 spells, and 4 mercenaries).
  - `tools/audit_spells.py` (PR #484): spell directionality and damage-ladder audit over the live catalogs (declaration, click targets, AI factions, real player and enemy casts, species sweep). Flags `--spell <id>`, `--no-sweep`, `--strict`; exit code 1 on any failure. Not part of the unit suite; `tools/qa/run_all.py` runs it.
  - `tools/qa/` (PR #500): game-mechanics audits over the live catalogs: `money`, `walls`, `reach`, `effects`, `sides`, `interrupts`, `progress`, `behaviour`, plus the spell audit. Run `tools/qa/run_all.py [--quick] [--only <name>] [--verbose]` after adding or changing monsters, spells, items, recipes or zones; exit code 1 on any finding not accepted (with a reason) in `tools/qa/baseline.json`. `tests/test_qa_audits.py` runs the quick forms. Not covered: `[F]` prompts through walls, heights and floors, and saving or zoning mid-fight in the running app.
  - `tools/sim_loot_crafting.py` (PR #416): `L1`→`L99` adventurer progression Monte Carlo + full catalog/affix/stat-cap/profession power audit across all 9 paper-doll equipment slots.
  - `tools/sim_story_quests.py` (PR #470): headless playthroughs of the story chain through `main`'s own handlers, with random misbehaviour (`--runs`, `--seed`, `--chaos`). Exit code 1 on any failed questline. Run it by hand after quest changes.
  - `tools/sim_war_table.py [battles_per_row]` (PR #532): AI-vs-AI War Table balance report: garrison win rate by tier and difficulty, region and class survival, plus real-raid win rates and average costs for full, worn and absent garrisons. Runs on at most 5 worker processes.
  - `tools/sim_emergence_10yr.py` (PR #416): `1,000`-day (`24,000`-hour) 10-year macroeconomic, ecological, Guild Moot, and `save.json` bloat stress tester across organic baseline and 5 adversarial player regimes. Since PR #448 it prints a per-good table (all eleven goods: mean price index, % of hours at ceiling/floor) for every scenario, also saved as `goods` / `good_index_series` in its JSON summary (the baseline column averages all `--baseline-seeds`); the chart's potion-dump line tracks `elixirs`.
  - `tools/fuzz_state_persistence.py` (PR #416): `50,000`-mutation headless state & JSON `PlayerProfile.to_dict()`/`from_dict()` fuzzer with continuous wallet/stack, paper-doll/2H-exclusivity, and mercenary errand invariant checks (`INV-01..INV-08`).
  - `tools/profile_3d_scenes.py` (PR #416): offscreen OpenGL `MesaUrsinaApp` tour across overworld biomes, 12 peaceful interiors, and 9 roguelike dungeons measuring visible `GeomNodes`, vertices, `render` `LightAttrib` lights, RSS working set, 4×3 World Tour Contact Sheet, and 5-cycle enter/exit teardown leak deltas.

```python
def test_sand_wolf_stats_and_combat(self) -> None:
    wolf = spawn_monster("sand_wolf", "test_wolf_1", x=10.0, z=10.0, temperament="aggressive", seed=7)
    self.assertEqual(wolf.family, "beast")
    self.assertFalse(wolf.indoor_allowed)
    self.assertEqual(wolf.max_hp, 7)

    # Verify aggro within sight_range (12.0u)
    dmg = wolf.update_ai(dt=0.05, px=11.0, pz=10.0, world=self.world)
    self.assertTrue(wolf.engaged)
    self.assertGreaterEqual(dmg, 2)
```

Run either suite from your terminal:
```powershell
.\.venv\Scripts\python.exe -m unittest tests/test_mesa.py
.\.venv\Scripts\python.exe -m unittest tests/test_smoke.py
.\.venv\Scripts\python.exe -m unittest tests/test_story_quests_smoke.py  # quest changes only
```
