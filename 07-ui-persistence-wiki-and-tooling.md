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
| `10 – 38` | Persistent Draggable HUD Panes: Chat (`12–28`), Overworld/Tomb/Cinderstead Minimaps (`14–36`), Thought Bubble (`20–27`), Toast & Proximity Hint pills (`32–34`), Player Health Bar (`38–43`) |
| `44 – 68` | Active Spell Buff Bar (`44–47`), Help Overlay (`50–52`), Draggable 5×5 Inventory & Hover Tooltip (`47–68`) |
| `90 – 150` | Full-Screen / Tabletop Modals: Story Note (`80–86`, raised by `MODAL_LAYER_DELTA`), Full Map (`90–110`), Inn Lodging / Stash / Notice Board / Cleric Dialog (`110–128`), World Chronicle & Spellbook (`130–150`) |
| `158 – 200` | Action Bar (`158–190`, above the Spellbook so drag-to-bar stays usable) and drag ghosts (`195–200`) |

> **Important Raycast Rule for Clickable Quads:** When placing a modal backdrop `Entity(..., collider="box")` over other clickable UI, set **both** a higher `ui_layer(..., order)` (visual draw order) **and** a more negative `z` coordinate (e.g. `position=(0, 0, -0.20)`), because Ursina's 2D mouse picker sorts collider hits by camera-space Z depth!

> **Lazy Modal Construction & `ModalManager` (`ui/modal_manager.py`):** `main.py` registers **33 modals** with `ModalManager` across **23 lazy `ui/*.py` modules** (plus `main.py`'s help/KO/fast-travel/exit-confirm roots), deferring Ursina widget-tree construction via `_ensure_built()` until first opened. `ModalManager.register(name, ui, ..., is_item_window=...)` centralizes `.is_open` / `.is_active` / `.visible` movement gating, `is_pointer_over_item_window()` hit-testing (preventing accidental world-drop discard prompts over item windows), `close_zone_modals()`, and `close_all()`.

### 1.2 Typography & Dirty-Checking
- One face game-wide (PR #475): `install_ui_font()` (`ui/theme.py`) sets `Text.default_font = UI_FONT` and `Text.default_resolution = UI_FONT_PPU` before the first `Text` is built. Dynamic `Text(...)` nodes pass `use_tags=False` so brackets like `[F]` or `[Combat]` are never read as rich-text tags.
- **Parchment & leather theme (`ui/theme.py`)**: shared palette for the dark-tan windows (chat, Inventory/Character, merchant shop, mercenary): `LEATHER`/`LEATHER_DEEP` frames, `TRIM_GOLD`/`TRIM_BRONZE` trims, `TAN_PAGE`/`TAN_PANEL`/`SLOT_BG`/`SLOT_BORDER`/`TIP_BG` faces, `CREAM`/`CREAM_DIM`/`GOLD_TEXT`/`QTY_TEXT` text, and a light `PARCHMENT`/`INK` pair for book pages. Helpers `rgb()`/`rgba()` convert tuples to Ursina colors. `UI_FONT` resolves to project `assets/fonts/UIFont.ttf`, then Trebuchet MS Bold, then stand-ins ending at VeraMono. `ThemedText(Text)` adds the window size bump and inherits the `Text.font` setter, so creating a label never clears the shared glyph atlas. The face is proportional: wrap by drawn width with `wrap_to_width(probe, text, width, indent)` (chat and themed windows, PR #476), not by character count. New windows should take colors from `theme.py` instead of hardcoding RGB, and use `ThemedText`.
- Always cache `self._last_text` before assigning `txt_entity.text = new_str`.

### 1.3 Draggable Modular Panes & `PadlockToggleButton` (`ui/padlock_widget.py`)
Five persistent HUD panes (plus six tabletop windows: `CookingUI`, `CardGameUI`, `HistoryBookUI`, `AuctionHouseUI`, `MercenaryInventoryUI`, and `ExplorerTradeUI`) are user-draggable across the full viewport (`[-0.5 * aspect_ratio, +0.5 * aspect_ratio] × [-0.5, +0.5]`):
1. **Player Health Bar** (`PlayerHealthBarUI` in `ui/buff_bar_ui.py` — `ActiveBuffBarUI` dynamically anchors right above `health_bar_ui.buff_anchor`)
2. **Overworld, Tomb & Old Cinderstead Minimaps** (`ui/map_ui.py` — `TombBlockMiniMap` renders corner landmark pips via `tomb_room_landmark_tags(rm)`: gold TR = return portal, amber TL = unopened chest, cyan BR = unactivated `[F]` room interactive)
3. **Chat Box** (`MMOVisuals` in `assets/npcs/mmo_visuals.py`)
4. **5×5 Inventory / Character Window** (`InventoryUI` in `ui/inventory_ui.py`)
5. **Action Bar** (`SpellBarUI` in `ui/spell_bar_ui.py`, dragged by its grip, frame or an empty slot)

All share the same UX pattern via `PadlockToggleButton`:
- Locked by default (closed slate-silver shackle).
- Clicking the padlock toggles `self.locked = False` (shackle lifts & glows warm gold, plus an outer gold highlight border appears around the pane).
- While unlocked, holding `mouse.left` inside `is_pointer_over()` (excluding the padlock button itself) drags `self.root.position = (clamped_x, clamped_y)`, and final HUD positions persist across restarts in `save.json` (`hud_positions`).
- `main.py` checks `is_pointer_over()` on all HUD panes before triggering `Left-Click` weapon swings.

---

## 2. Save File Persistence (`core/save_data.py` & `PlayerProfile`)

- **Save Path:** `~/.mesa-adventure/save.json` (`C:\Users\<user>\.mesa-adventure\save.json` on Windows). Pass `--no-save` on the CLI to run without reading or writing `save.json`.
- **Atomic Crash-Safe Write (`save_profile`):** Writes compact JSON to `save.tmp` first, then calls `tmp.replace(path)` so a power loss or crash mid-write can never corrupt `save.json`.
- **Unreadable saves are never overwritten silently:** if `load_profile` fails, the file is copied to `save.unreadable-YYYYmmdd-HHMMSS.json` and the player is told (`PlayerProfile.load_warning`). If the copy also fails, `save_blocked` stops `save_profile` from writing.
- **Write cadence:** `persist()` throttles disk writes to once per second; `persist(flush=True)` writes immediately.
- **Current Top-Level JSON Schema (`PlayerProfile.to_dict`, `assets/professions/core.py`):**
  ```json
  {
    "version": 1,
    "economy_version": 2,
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
    "rented_tavern_room": null,
    "rented_tavern_hours_remaining": 0.0,
    "inn_stash": { "active_bag_idx": 0, "bags": [ ... ] },
    "no_vacancy_hours_remaining": 0.0,
    "hud_positions": {},
    "world_history": { "year": 0, "day": 14, "hour": 17.5 },
    "spellbook": { "known": { "apprentice_heal": 6 }, "page_misses": { "adept_slow": 1 } },
    "action_bar": { "slots": ["spell:apprentice_heal", "", "", "", "", "", "", "", "", ""], "hidden": false },
    "card_collection": { "owned": { "badger": 2 }, "holo": {}, "deck": [ ... ] },
    "emergence": { ... },
    "quest_log": { ... },
    "npc_purses": { "merchant_vane": 12000 },
    "far_shore": { "chart_owed": false, "chart_found": true, "unlocked": true },
    "mercenary_data": { "species_id": "merc_rogue", "level": 5, "xp": 0, "unspent_stat_points": 0, "allocated_stats": { "dexterity": 2, "vitality": 2, "strength": 0, "magic": 0 }, "...": "..." },
    "merc_roster": { "merc_rogue": { "fallen": false, "...": "..." } },
    "merc_errand": null,
    "merc_wage_hours_left": 168.0,
    "active_pet": "",
    "pets_discovered": [],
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

- **`[F8]` Quick Restart (`main.py` → `spawn_restarted_game` in `core/updater.py`):**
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
4. The **World Atlas** is the game's own pixel-art realm map with every fort in neutral colours, plus clickable biome outlines (`wiki/world-map.webp`, `wiki/world-map-regions.js`). `tools/render_world_map.py` draws both from `ui/pixel_map.py`, which reads the live terrain, so re-run it after moving a biome, landmark, fort or road; `tests/test_wiki_world_map.py` compares the committed files with a fresh render.
5. **Lore, Facet Filters & Spell Scenes (`assets/monsters/lore.py`, `wiki/arsenal_fx.py`, `wiki/app.js`):**
   - `wiki/export.py` pulls in-world lore from `assets/monsters/lore.py` and catalog docstrings (guarded against code-jargon leaks in `tests/test_living_world_tooling.py`), nests **Professions** under **Items > Professions** (including 3D Forging ammo & cut gems), and exports progressive item facet filters (`filters` dict; shields filed under `Armor`, hands/feet dioramas kept single-component via lanyard/cord bars).
   - Spell entries display **Known Casters** synced against live monster spell/status slots (`MagicAttack.wiki_showcase_mode`, `_SPELL_FX_BUILDERS`), while `wiki/arsenal_fx.py` (`SCENES`) builds animated multi-actor previews played by `playAnim` in `wiki/app.js`.
6. GitHub Actions (`.github/workflows/deploy-wiki.yml`) runs `pip install numpy && python wiki/export.py --out wiki/data.json` on push to `main` and deploys `wiki/` to GitHub Pages.

> **Shim Compatibility Rule:** Inside `__init__` of any Monster, Fish, Mineral, or Herb visual builder, stick to standard Ursina `Entity(parent=..., model=..., position=..., rotation=..., scale=..., color=..., shader=..., unlit=...)` primitives and `Mesh(vertices=..., normals=...)`. Avoid calling live window/OpenGL methods inside `__init__` so headless export always succeeds!

### 4.1 The Live Realm (`tools/live_realm/run_realm.py`, `wiki/realm.html`)
A hosted spectator world with no player. It runs the game's own `EmergenceManager`, `WorldHistory` and explorer chat (`MMOSimulator`) with no rendering, separate from any local save. `wiki/realm.html` shows its chat, category/treasure chronicle tabs, prices, and standings. Prices render as a single interactive chart of all **seven tracked price groups** (`fish`, `herbs`, `hides`, `wood`, `food`, `potions`, `ore`) as percentages of base price.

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
Don't forget to add `or self.compass_pane.is_pointer_over()` to the left-click attack guard in `main.py`!

---

### Recipe B: Adding a New Persisted Field to `save.json`
1. Open `assets/professions/core.py` and add your field with a safe default on `PlayerProfile`:
   ```python
   favorite_biome: str = "valley"
   ```
2. Serialize it in `PlayerProfile.to_dict()`:
   ```python
   "favorite_biome": self.favorite_biome,
   ```
3. Deserialize it defensively with `.get(...)` in `PlayerProfile.from_dict()` so existing `save.json` files without the key load seamlessly:
   ```python
   prof.favorite_biome = str(data.get("favorite_biome", "valley"))
   ```
4. Call `self.persist()` in `main.py` whenever the value changes, and add a round-trip assertion using `tempfile.TemporaryDirectory()` + `save_profile` / `load_profile` in `tests/`!

---

### Recipe C: Two-Tier Testing (`tests/test_mesa.py` & `tests/test_smoke.py`)

`mesa-adventure` maintains **two complementary test suites** (installs pinned from `requirements.lock` in CI):

1. **Headless Unit Tests (`tests/test_mesa.py` — 1229 unit tests auto-discovered across modular `test_*.py` suites):**
   - `test_mesa.py` uses `load_tests()` to auto-discover every `tests/test_*.py` module excluding `*_smoke.py`. Always pass it by path (`.venv\Scripts\python.exe -m unittest -q -b tests/test_mesa.py`): under `unittest discover`, `load_tests` receives a `pattern` and adds nothing so tests never run twice. During iteration, run only the touched module (e.g. `test_world_biomes`, `test_dungeons_interiors`, `test_monsters_companions`, `test_combat_spells`, `test_items_economy`, `test_professions`, `test_frontier_outposts`, `test_steering`, `test_living_world_tooling`). Shared cached fixtures (`clone_world_data()`, `get_wiki_data()`, `cached_dungeon()`, `get_shared_emergence_year_run()`) live in `tests/_mesa_base.py`.
   - Zero window/GPU initialization; exercises pure-Python world math across all **14 biomes** & The Far Shore, procedural dungeon generation (10 themes incl. Valor) & Old Cinderstead, all **110 monster species** & obstacle steering, **101 spells**, **441 catalog items** (`1,449` all items), 4-stat character curves, 6 professions, 25+ emergence simulations (incl. Host War, Strongholds, Crown Invasion & War Tide), single-component & zero-coplanar 3D geometry audits, AST undefined-name static analysis, and atomic `save.json` round-trips.
2. **Offscreen Ursina Startup & Gameplay Smoke Runner (`tests/test_smoke.py` — 38 E2E smoke tests across 21 smoke modules, plus 2 standalone story-quest smoke tests):**
   - Calls `main.configure_ursina_environment()`, boots a single shared `--no-save` `MesaUrsinaApp` inside a Panda3D `offscreen` window (`tests/_shared_smoke_app`), and runs `TestOffscreenStartupSmoke`, `TestReviveHaloSmoke`, plus the other `test_*_smoke.py` modules in one process (auction house, bank, black market, Blood Moon, card table, Crown seat, dwarven miners, fort & holdings, fort works, map modes, mercenary errand, pets, quest log, spellbook, Tab focus, UI font, vendors, War Table, world events).
   - `tests/test_story_quests_smoke.py` (2 tests) is excluded from the shared runner; run it standalone after quest changes.

```python
def test_sand_wolf_stats_and_combat(self) -> None:
    wolf = spawn_monster("sand_wolf", "test_wolf_1", x=10.0, z=10.0, temperament="aggressive", seed=7)
    self.assertEqual(wolf.family, "beast")
    self.assertFalse(wolf.indoor_allowed)
    self.assertEqual(wolf.max_hp, 7)

    dmg = wolf.update_ai(dt=0.05, px=11.0, pz=10.0, world=self.world)
    self.assertTrue(wolf.engaged)
    self.assertGreaterEqual(dmg, 2)
```

```powershell
.venv\Scripts\python.exe -m unittest -q -b tests/test_mesa.py
.venv\Scripts\python.exe -m unittest -q -b tests/test_smoke.py
.venv\Scripts\python.exe -m unittest -q -b tests/test_story_quests_smoke.py  # quest changes only
```

---

## 6. Domain Windows, HUD Systems & Diagnostic Tooling

### 6.1 Character, Inventory, Spellbook & Campfire Windows
- **Multi-Tab Character Window (`ui/inventory_ui.py`, `ui/character_screens.py`):** `CharacterTabStrip` switches between `inventory` (`5×5` pack), `equipment` (`EquipmentPage`: **9 paper-doll tiles** — `head`, `chest`, `legs`, `hands` right of legs, `feet` below legs, `main`, `off-hand` with dimmed `2H` indicator, `neck`, and `charm`), `stats` (`StatsPage`: level/XP bar, `+` stat-point buttons, STR/DEX/MAG/VIT breakdowns, combat totals, hoverable buff/debuff icons), and `quests` (`QuestLogPage`: scrollable Notice Board & pinned `Story` quests, plus mercenary turn-in / plot-rent **Errands**). `set_tabs_locked(True)` locks to Inventory during side-by-side merchant/mercenary bartering.
- **Inventory Interactions, Tooltips & Variants (`ui/split_stack_modal.py`, `ui/discard_confirm_modal.py`, `core/icon_variants.py`):**
  - Dragging a pack or mercenary-bag item into the 3D world prompts `DiscardConfirmModal` (`[Y]`/`[N]`) to destroy it permanently; drops over registered item windows never discard. Starting a merchant side job prompts `SideJobConfirmModal`; reading a story letter right-clicks into `LetterUI`.
  - Dynamic-width item tooltips show unmet-requirement badges/crimson washes and pop a side-by-side **`CURRENTLY EQUIPPED`** comparison card while holding `Ctrl` (`ui/merchant_shop_ui.py`, `ui/inventory_ui.py`).
  - Armor, staves, necklaces, and charms use `ICON_VARIANT_COUNT = 20` deterministic `<base>@<n>[!<tint>]` 2D silhouettes (`ui/item_icon_variants.py`), alongside per-species fish/herb/hide/wood icons (`ui/ingredient_icons.py`) and `10×10` pixel-art status glyphs (`ui/status_icons.py`).
- **Campfire Window & 7-Tab 3D Catch Book (`ui/cooking_ui.py`, `ui/catch_book.py`, `ui/specimen_icons.py`):**
  - `CookingUI` switches via `[Tab]` between **Cooking**, **Alchemy**, and **Forge** (plus Salvage/Disenchanting guarded by `DisenchantConfirmModal`).
  - `CatchBookUI` (`[C]`) renders an open-book album with right-edge parchment ribbon tabs (`Gathering [1–3]`: Fish, Mine, Herb; `Crafting [4–6]`: Cook, Brew, Forge; `Collection [7]`: Pets Menagerie), a scrollable 5-column tile grid with Pillow-shaded 3/4 specimen icons (`ui/specimen_icons.py`, dark silhouettes when undiscovered, gold stars for shiny/Masterwork/Quintessence variants), `all`/`missing`/`variants` filter chips, and a live 3D studio stage at `Y = -240` (`[V]` toggles variant preview).
- **Spellbook & 10-Slot Action Bar (`ui/spellbook_ui.py`, `ui/spell_bar_ui.py`, `core/action_bar.py`):** `[L]` opens a two-page parchment spread (16 spells/page by rank); dragging or pressing `1`–`9` or `0` (`SLOT_KEYS`; `0` is the tenth slot) assigns a spell (or consumable by `item_id` from the pack) to `SpellBarUI`. Left-click or the slot's key casts/uses; right-click aims via `main._aim_action_slot`. Saves from the old 5-slot bar load into the first five slots, and `SpellBarUI.place` keeps a saved position wholly on screen. The bar is drawn behind every window and above the chat log; `SpellBarUI.is_covered` (`main._action_bar_covered`) makes it ignore clicks that land on a window in front of it.

### 6.2 Tabletop, Frontier & Living-World Windows
- **Bestiary Card Binder & 3D Tabletop Matches (`ui/card_game_ui.py`, `ui/card_art.py`, `world/tavern_cards_visuals.py`):** `[Y]` toggles the draggable 109-card Binder & Deck Builder (`72×96` Style C2 woodblock tiles with 8-phase ink-over-foil Holographic diffraction). Live matches at The Pinecrest Inn or on makeshift outdoor camp tables (`core/card_table_spot.py`, falling back to `CardGameUI` where ground is cramped) switch to an elevated seated 3D camera with animated 360° card flips, ray-plane cell picking, keyboard play (`1`–`8`, `Space`/`Enter`), and safe auto-settlement on `[Esc]` (`_settle_before_leaving`).
- **Fort Command, War Table & Ledger of Holdings (`ui/fort_command_ui.py`, `ui/war_table_ui.py`, `ui/holdings_ledger_ui.py`):**
  - `FortCommandUI` (`[F]` at friendly forts) displays the Warden's Charter & fort treasury alongside five tabs, **Garrison** / **Workers** / **Works** / **Towers** / **Great Works** (`ui/troop_icons.py`), the crew's orders (goods split, foreman, supply line), a two-click Demolish, Bolster, Hearth Rest, and War Table triggers.
  - Supply wagons show on the minimap and full map (`ui/map_ui.py`), in red while raiders have them stopped.
  - `WarTableUI` renders deterministic `10×8` turn-based practice and live raid/assault/siege battles (`[H]` hold, `[T]` special, `[Q]`/`[E]` turn, `[Z]` undo, `[A]` auto-play, `[R]`×2 retreat), always settling started raids even on zone exit.
  - `HoldingsLedgerUI` presents all 6 passive-income tabs (`Forts`, `Trade Charters`, `Guild Stakes`, `Bank Deposits`, `Sponsorships`, `Kitchen Contract`) scoped by host (Captain Vane, Banker Maud Sterling, Innkeeper Bramwell).
  - `CastleCourtUI` (`ui/castle_court_ui.py`, `[F]` at the throne) shows the castle's **Wings** / **Court** / **Services** / **Defence** rows from `core/crown_view.py`.
- **Realm Almanac & Mail (`ui/almanac_ui.py`, `ui/compose_mail_ui.py`):** `[H]` opens `AlmanacUI`, a pure view of `build_almanac_view()` with four tabs: **Season & World**, **Homestead** (garden, pond, inn stations), **Daily & Mail** and **Side Jobs**. `ComposeMailUI` opens from a postbox and checks the recipient's name as it is typed.
- **Crownwatch Auction House & Library Chronicle (`ui/auction_house_ui.py`, `ui/history_book_ui.py`):**
  - `AuctionHouseUI` provides 7 tabs (`Browse`, `My Bids`, `Watching`, `My Auctions`, `Sell`, `Sold`, `Supplies`) with `AuctionHouse.bid_limit` clamping.
  - `HistoryBookUI` provides 8 tabs (`all`, `travel`, `inn`, `gathering`, `world`, `economy`, `treasures`, `standings`), plotting all 7 `PRICE_GROUPS` (`fish`, `herbs`, `hides`, `wood`, `food`, `potions`, `ore`), top-20 collector lots, Guild Moots, and the **Frontier War-Table** (driven from `tick` so it works outside the library).
- **Maps, Context Menus, World Plates & Hardware Cursors (`ui/map_ui.py`, `ui/tab_focus.py`, `ui/npc_context_menu_ui.py`, `ui/world_plate.py`, `ui/game_cursor.py`):**
  - `[M]` cycles `minimap → full → clock (IndoorClockPill) → off` independently per zone class (mainland overworld with Frontier Tug-of-War & click-to-travel regions and forts, Far Shore, Old Cinderstead fog-of-war map, tombs, and buildings resolved via `resolve_overworld_map_coords()`).
  - **Full Map painter (`ui/pixel_map.py`):** paints both shores on a `282 × 199` art grid straight from the terrain functions, then enlarges it `6×` and letters the names. It imports only numpy and Pillow. `FullMapOverlay` lays live forts (`fort_sprite`), supply wagons (`wagon_sprite`), side panels and the player arrow on top. Everything that marks a place goes through `MapFrame.to_art`, so pins, roads and terrain always agree.
  - **Map travel:** `FullMapOverlay.travel_target_at()` tests the fort hitboxes first, then `pixel_map.region_biome_at_art()`; a refused trip shows its reason beside the click. This replaced the old `[U]` picker and is off on the Far Shore.
  - `[Tab]` cycles tabs in the focused tabbed window via `TabFocus`; `NpcContextMenuUI` unifies floating NPC action menus; `ui/world_plate.py` renders depth-tested 3D nameplates/bubbles (explicitly destroyed on interior teardown); `GameCursorController` switches zero-cost OS `.cur` gauntlet and spell-reticle cursors; and routine pickups/equips/casts log quietly to chat rather than spamming toasts.

### 6.3 Diagnostic Simulators, Mechanics QA & Packaging (`tools/`)
- **`tools/qa/run_all.py` & `tools/audit_spells.py`:** Nine live-catalog game-mechanics checks (`money`, `walls`, `reach`, `effects`, `sides`, `interrupts`, `progress`, `behaviour`, plus spell directionality/damage-ladder `audit_spells.py`). Run after any monster, spell, item, recipe, or zone change; deliberate exceptions require a documented reason in `tools/qa/baseline.json` (quick forms also run in `tests/test_qa_audits.py`).
- **Economy, Emergence, Combat & Quest Simulators:**
  - `tools/sim_economy.py` & `tools/sim_emergent_systems.py`: multi-seed 100-day market & full-year living-world balance baselines (`tools/economy_output/`, `tools/emergent_output/`).
  - `tools/sim_emergence_10yr.py`: `1,000`-day (`24,000`-hour) macroeconomic, ecological, Guild Moot, and `save.json` size stress tester across all **twelve market goods** and 5 adversarial player regimes.
  - `tools/sim_combat.py` & `tools/sim_loot_crafting.py`: 20 Hz `10,000+`-fight arena simulator and `L1`→`L99` 9-slot progression Monte Carlo.
  - `tools/sim_story_quests.py` & `tools/sim_war_table.py`: randomized headless playthroughs of the 15-quest story chain and multiprocessing AI-vs-AI War Table win-rate/cost audits.
  - `tools/fuzz_state_persistence.py` & `tools/profile_3d_scenes.py`: `50,000`-mutation `PlayerProfile` JSON invariant fuzzer (`INV-01..INV-08`) and offscreen OpenGL `GeomNode`/light/RSS/5-cycle teardown leak profiler.
- **App Icon & Windows Packaging (`tools/make_app_icon.py`, `tools/make_shortcut.ps1`, `tools/exe-builder/`):** `make_app_icon.py` generates the multi-size `assets/app_icon/mesa_adventure.ico` (`main.app_icon_filename()`), `make_shortcut.ps1 [-Desktop]` creates an icon-stamped Windows launcher shortcut, and `tools/exe-builder/build_exe.ps1` packages a standalone `--onedir` `MesaAdventure.exe` bundle.
