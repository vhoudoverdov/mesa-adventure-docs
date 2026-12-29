# Programmatic Diagrams & Baseline Charts

This directory holds **programmatically generated** architecture diagrams (`.svg` + `.mmd` Mermaid sources) and living-world balance charts (`.svg`), produced read-only from the sibling `../mesa-adventure` repository by [`tools/generate_diagrams.py`](../tools/generate_diagrams.py).

> **Ad-Hoc Regeneration Policy:** Do **not** regenerate these files on every routine Markdown chapter update. Refresh them ad-hoc whenever major architectural boundaries, combat/zone pipelines, or emergent economy baselines change.

---

## 1. Architecture & UML Diagrams (`diagrams/architecture/`)

| Artifact | Sources | What It Shows |
| :--- | :--- | :--- |
| **[Package Dependency & Layer-Boundary UML](architecture/layer-dependency-graph.svg)** | [`.mmd`](architecture/layer-dependency-graph.mmd) | AST-extracted package counts, cross-package import weights, and automated verification of the Pure-Python vs. Ursina/Panda3D boundary. |
| **[60 FPS Frame Loop & Hourly Tick Sequence](architecture/frame-and-tick-sequence.svg)** | [`.mmd`](architecture/frame-and-tick-sequence.mmd) | `MesaUrsinaApp.update()` 60 Hz hot loop, ~10 Hz culling & 2 Hz local ecosystem throttles, hourly zero-GPU `EmergenceManager` tick, and the Economy/Emergence Silence Rule. |
| **[Combat, Threat & Affliction Pipeline](architecture/combat-threat-affliction-pipeline.svg)** | [`.mmd`](architecture/combat-threat-affliction-pipeline.mmd) | Action/cast → `spell_targeting.py` / `threat.py` → `blocking.py` / `elements.py` / `reflects_magic` → `status_effects.py` immunities → `ko_pose.py`, `merc_roster.py`, and `ecology.sync_kills` exclusions (`WORLD_BOSS`, `bloodmoon~`, `outpost~`, `~inf`). |
| **[Zone Lifecycle & Teardown State Machine](architecture/zone-lifecycle-state-machine.svg)** | [`.mmd`](architecture/zone-lifecycle-state-machine.mmd) | `ZoneRegistry` transitions across Overworld, The Far Shore (`SPLIT_X = 1000`), Old Cinderstead, 12 lazy peaceful interiors (incl. Crownwatch Bank), and 9 roguelike dungeon themes, including `world/mesh_utils.py` buffer/light cleanup, interior nameplate teardown, and `merc_errand.py` hooks. |
| **[Item Catalogs & Dynamic Pricing Dataflow](architecture/item-pricing-dataflow.svg)** | [`.mmd`](architecture/item-pricing-dataflow.mmd) | Static `ITEM_CATALOG` vs. lazy `get_item()` catalogs, `rolls.py` affixes, `core/economy.py` pricing gateway, `MarketSim`/`ItemMarket`, rotating `vendors.py` shelves, and `auction_house.py`. |

---

## 2. Living-World Causal Map & Baseline Balance Charts (`diagrams/emergence/`)

| Artifact | Sources | What It Shows |
| :--- | :--- | :--- |
| **[EmergenceManager Causal Loop Map](emergence/emergence-causal-loops.svg)** | [`.mmd`](emergence/emergence-causal-loops.mmd) | System-dynamics feedback loops connecting World Drivers (Calendar, Weather, Astral, Blood Moon), Ecology/Dungeons/World Bosses, Virtual Explorers/Guilds/Caravans, Markets/Auction/Tavern, and the Chronicle/Rumor sink. |
| **[Economy Price-Index Baseline](emergence/economy-price-index-baseline.svg)** | `../mesa-adventure/tools/economy_output/results.json` | Multi-run median & p10–p90 envelope for all 7 Chronicle price groups across seasonal bands plus 12-good mean/p10–p90 whiskers. |
| **[Emergent Systems Multi-Run Baseline](emergence/emergent-systems-baseline.svg)** | `../mesa-adventure/tools/emergent_output/emergent_sim_summary.json` | 4-panel yearly baseline: Guild Renown & Titles, World Boss (`OgreWarlord` / `YetiPatriarch`) outcomes, Crownwatch Auction House volume/ratios, and Blood Moon / Astral / Tavern cadence. |

---

## Ad-Hoc Regeneration Commands (PowerShell 5.1)

Run from the `mesa-adventure-docs` repository root using `../mesa-adventure`'s pinned virtual environment (zero extra packages required):

```powershell
# Regenerate all diagrams & charts (reads cached simulator JSONs; finishes in ~1-2s)
..\mesa-adventure\.venv\Scripts\python.exe tools\generate_diagrams.py

# Regenerate only one category
..\mesa-adventure\.venv\Scripts\python.exe tools\generate_diagrams.py --only architecture
..\mesa-adventure\.venv\Scripts\python.exe tools\generate_diagrams.py --only emergence
..\mesa-adventure\.venv\Scripts\python.exe tools\generate_diagrams.py --only charts

# Re-run the full multi-seed economy & emergence simulators in ../mesa-adventure first, then rebuild charts
..\mesa-adventure\.venv\Scripts\python.exe tools\generate_diagrams.py --only charts --run-sims
```
