"""Ad-hoc programmatic diagram & balance-chart generator for mesa-adventure-docs.

Reads the sibling `../mesa-adventure` repository strictly read-only via Python AST
inspection, headless pure-Python imports, and cached simulator JSON outputs to
produce self-contained `.svg` diagrams, paired `.mmd` Mermaid sources, and vector
balance charts.

Usage (from mesa-adventure-docs repo root):
    ..\\mesa-adventure\\.venv\\Scripts\\python.exe tools\\generate_diagrams.py
    ..\\mesa-adventure\\.venv\\Scripts\\python.exe tools\\generate_diagrams.py --only architecture
    ..\\mesa-adventure\\.venv\\Scripts\\python.exe tools\\generate_diagrams.py --only emergence
    ..\\mesa-adventure\\.venv\\Scripts\\python.exe tools\\generate_diagrams.py --only charts
    ..\\mesa-adventure\\.venv\\Scripts\\python.exe tools\\generate_diagrams.py --only charts --run-sims
"""
from __future__ import annotations

import argparse
import ast
import json
import math
import subprocess
import sys
from collections import Counter, defaultdict
from pathlib import Path
from typing import Any

DOCS_ROOT = Path(__file__).resolve().parent.parent
DEFAULT_GAME_REPO = DOCS_ROOT.parent / "mesa-adventure"
DIAG_ROOT = DOCS_ROOT / "diagrams"
ARCH_DIR = DIAG_ROOT / "architecture"
EMERG_DIR = DIAG_ROOT / "emergence"

if str(Path(__file__).resolve().parent) not in sys.path:
    sys.path.insert(0, str(Path(__file__).resolve().parent))

from svg_canvas import PALETTE, SvgCanvas, polyline_points  # noqa: E402


# ---------------------------------------------------------------------------
# 1. Read-only introspection of ../mesa-adventure
# ---------------------------------------------------------------------------

def get_game_git_info(game_repo: Path) -> dict[str, str]:
    try:
        sha = subprocess.check_output(
            ["git", "-C", str(game_repo), "rev-parse", "--short", "HEAD"],
            text=True,
            stderr=subprocess.DEVNULL,
        ).strip()
        date = subprocess.check_output(
            ["git", "-C", str(game_repo), "log", "-1", "--format=%cs"],
            text=True,
            stderr=subprocess.DEVNULL,
        ).strip()
        return {"sha": sha or "unknown", "date": date or "unknown"}
    except Exception:
        return {"sha": "unknown", "date": "unknown"}


def classify_module(rel_path: Path) -> tuple[str, str] | None:
    """Return (package_group, layer) where layer is 'pure' or 'ursina'."""
    parts = rel_path.parts
    if not parts or rel_path.suffix != ".py":
        return None
    top = parts[0]
    if top in ("tests", "tools", ".venv", "__pycache__"):
        return None
    name = rel_path.stem

    if top == "main.py":
        return ("main", "ursina")
    if top == "core":
        # core/player.py is the Ursina 3D Entity player controller
        if name == "player":
            return ("main", "ursina")
        return ("core", "pure")
    if top == "ui":
        return ("ui", "ursina")
    if top == "wiki":
        return ("wiki", "pure")
    if top == "world":
        pure_world = (
            name.endswith("_data")
            or name in ("tomb_dungeon", "tomb_layouts", "shop_sites", "hall_collision", "__init__")
        )
        return ("world.data" if pure_world else "world.scene", "pure" if pure_world else "ursina")
    if top == "assets":
        if len(parts) < 2:
            return ("assets.core", "pure")
        sub = parts[1]
        if sub == "monsters" and (len(parts) > 2 and parts[2] == "visuals" or "visual" in name):
            return ("assets.visuals", "ursina")
        if "visual" in name:
            return ("assets.visuals", "ursina")
        if sub in ("items", "monsters", "magic", "weapons", "professions", "combat", "npcs"):
            return (f"assets.{sub}", "pure")
        return ("assets.core", "pure")
    return None


def analyze_dependencies(game_repo: Path) -> dict[str, Any]:
    """AST-scan all runtime Python modules to compute package counts, edges, and layer violations."""
    pkg_counts: Counter[str] = Counter()
    pkg_layer: dict[str, str] = {}
    edges: Counter[tuple[str, str]] = Counter()
    violations: list[str] = []

    # Build module-path -> package lookup
    mod_to_pkg: dict[str, str] = {}
    py_files: list[tuple[Path, str, str]] = []
    for path in sorted(game_repo.rglob("*.py")):
        rel = path.relative_to(game_repo)
        if any(p.startswith(".") or p == "__pycache__" for p in rel.parts):
            continue
        cls = classify_module(rel)
        if cls is None:
            continue
        pkg, layer = cls
        pkg_counts[pkg] += 1
        pkg_layer[pkg] = layer
        dotted = ".".join(rel.with_suffix("").parts)
        if dotted.endswith(".__init__"):
            dotted = dotted[:-9]
        mod_to_pkg[dotted] = pkg
        py_files.append((path, pkg, layer))

    def resolve_target(mod_name: str) -> str | None:
        if not mod_name:
            return None
        if mod_name in mod_to_pkg:
            return mod_to_pkg[mod_name]
        # Prefix match from most-specific to least-specific
        parts = mod_name.split(".")
        for i in range(len(parts) - 1, 0, -1):
            cand = ".".join(parts[:i])
            if cand in mod_to_pkg:
                return mod_to_pkg[cand]
        return None

    for path, src_pkg, src_layer in py_files:
        try:
            tree = ast.parse(path.read_text(encoding="utf-8", errors="ignore"))
        except SyntaxError:
            continue
        seen_targets: set[str] = set()
        for node in ast.walk(tree):
            imported: list[str] = []
            if isinstance(node, ast.Import):
                imported = [alias.name for alias in node.names]
            elif isinstance(node, ast.ImportFrom) and node.module:
                imported = [node.module]
            for mod in imported:
                root = mod.split(".")[0]
                if src_layer == "pure" and root in ("ursina", "panda3d"):
                    # core/ursina_headless_shim.py and wiki/export.py intentionally shim/stub ursina
                    rel_str = str(path.relative_to(game_repo)).replace("\\", "/")
                    if "ursina_headless_shim" not in rel_str and "wiki/export.py" not in rel_str:
                        violations.append(f"{rel_str} -> {mod}")
                tgt_pkg = resolve_target(mod)
                if tgt_pkg and tgt_pkg != src_pkg:
                    seen_targets.add(tgt_pkg)
        for tgt in seen_targets:
            edges[(src_pkg, tgt)] += 1

    return {
        "pkg_counts": dict(pkg_counts),
        "pkg_layer": pkg_layer,
        "edges": dict(edges),
        "violations": violations,
    }


def collect_live_metrics(game_repo: Path) -> dict[str, Any]:
    """Import pure-Python registries from ../mesa-adventure (zero Ursina/GPU)."""
    if str(game_repo) not in sys.path:
        sys.path.insert(0, str(game_repo))

    from assets.items.catalog import ITEM_CATALOG, all_items_catalog
    from assets.magic.spells import SPELL_CATALOG
    from assets.monsters import MONSTER_TYPES
    from assets.npcs.vendors import VENDOR_PROFILES
    from core.emergence import EmergenceManager
    from core.history import PRICE_GROUPS
    from core.market import GOODS
    from core.status_effects import SPELL_STATUS_KIND
    from world.overworld_data import BIOME_IDS

    em = EmergenceManager(seed=1)
    sub_sims = [
        k for k in (
            "market", "ecology", "item_market", "card_market", "card_meets",
            "card_tournament", "explorer_cards", "virtual_explorers", "guilds",
            "living_dungeons", "astral", "weather_fronts", "work_orders",
            "inn_stations", "world_event_sim", "blood_moon", "caravans",
            "black_market", "factions", "careers", "far_shore_sim",
            "rumors", "festivals", "world_scars", "frontier_outposts",
            "holdings", "pantry", "records",
        )
        if hasattr(em, k)
    ]

    return {
        "monsters": len(MONSTER_TYPES),
        "spells": len(SPELL_CATALOG),
        "afflictions": len(SPELL_STATUS_KIND),
        "catalog_items": len(ITEM_CATALOG),
        "all_items": len(all_items_catalog()),
        "biomes": len(BIOME_IDS),
        "vendors": len(VENDOR_PROFILES),
        "goods": list(GOODS),
        "price_groups": list(PRICE_GROUPS.keys()),
        "emergence_subsims": sub_sims,
    }


# ---------------------------------------------------------------------------
# 2. Architecture & UML Diagrams (Item 1)
# ---------------------------------------------------------------------------

def emit_layer_dependency_graph(
    deps: dict[str, Any], metrics: dict[str, Any], git_info: dict[str, str], out_dir: Path
) -> tuple[Path, Path]:
    counts = deps["pkg_counts"]
    edges = deps["edges"]
    violations = deps["violations"]

    # Mermaid source
    mmd_lines = [
        f"%% Auto-generated from mesa-adventure@{git_info['sha']} ({git_info['date']}) via tools/generate_diagrams.py",
        "flowchart TB",
        '  subgraph URSINA["Ursina 3D & UI Layer (GPU / Offscreen OpenGL)"]',
        f'    main["main.py ({counts.get("main", 1)} mod)"]',
        f'    ui["ui/ ({counts.get("ui", 0)} mods)"]',
        f'    world_scene["world/*_scene & *_props ({counts.get("world.scene", 0)} mods)"]',
        f'    assets_vis["assets/*/visuals ({counts.get("assets.visuals", 0)} mods)"]',
        "  end",
        '  subgraph PURE["Pure-Python Engine-Agnostic Layer (0 ursina/panda3d imports)"]',
        f'    core["core/ ({counts.get("core", 0)} mods)"]',
        f'    world_data["world/*_data & tomb_dungeon ({counts.get("world.data", 0)} mods)"]',
        f'    a_combat["assets/combat ({counts.get("assets.combat", 0)} mods)"]',
        f'    a_monsters["assets/monsters ({counts.get("assets.monsters", 0)} mods)"]',
        f'    a_magic["assets/magic ({counts.get("assets.magic", 0)} mods)"]',
        f'    a_weapons["assets/weapons ({counts.get("assets.weapons", 0)} mods)"]',
        f'    a_items["assets/items ({counts.get("assets.items", 0)} mods)"]',
        f'    a_prof["assets/professions ({counts.get("assets.professions", 0)} mods)"]',
        f'    a_npcs["assets/npcs ({counts.get("assets.npcs", 0)} mods)"]',
        f'    wiki["wiki/ headless exporter ({counts.get("wiki", 0)} mods)"]',
        "  end",
    ]
    id_map = {
        "main": "main",
        "ui": "ui",
        "world.scene": "world_scene",
        "assets.visuals": "assets_vis",
        "core": "core",
        "world.data": "world_data",
        "assets.combat": "a_combat",
        "assets.monsters": "a_monsters",
        "assets.magic": "a_magic",
        "assets.weapons": "a_weapons",
        "assets.items": "a_items",
        "assets.professions": "a_prof",
        "assets.npcs": "a_npcs",
        "wiki": "wiki",
    }
    for (src, tgt), w in sorted(edges.items(), key=lambda kv: (-kv[1], kv[0])):
        if src in id_map and tgt in id_map and w >= 1:
            mmd_lines.append(f"  {id_map[src]} -->|{w}| {id_map[tgt]}")

    # SVG layout
    svg = SvgCanvas(
        1220,
        790,
        title="mesa-adventure — Package Dependency & Layer-Boundary UML",
        subtitle=(
            f"AST-extracted from mesa-adventure@{git_info['sha']} ({git_info['date']})  |  "
            f"Golden Rule violations in pure-Python layer: {len(violations)}"
        ),
    )

    # Top Ursina frame
    svg.group_frame(
        28, 86, 1164, 215,
        "Ursina 3D Scene, Visuals & UI Layer (imports Panda3D / Ursina)",
        fill=PALETTE["panel_ursina"],
        stroke=PALETTE["panel_ursina_stroke"],
    )
    # Bottom Pure-Python frame
    svg.group_frame(
        28, 342, 1164, 392,
        "Pure-Python Engine-Agnostic Layer (Zero Ursina/Panda3D — Unit-Testable & Headless Wiki)",
        fill=PALETTE["panel_pure"],
        stroke=PALETTE["panel_pure_stroke"],
    )

    # Node positions: (x, y, w, h, title, desc, layer)
    nodes: dict[str, tuple[float, float, float, float, str, list[str]]] = {
        "main": (50, 122, 235, 138, "main.py", [
            "MesaUrsinaApp 60 FPS loop",
            "Input routing & hotkeys",
            "Zone transitions & toasts",
            "Calls EmergenceManager tick",
        ]),
        "ui": (325, 122, 255, 138, "ui/", [
            "camera.ui HUD & modals",
            "ModalManager & ui_layer bins",
            "Chronicle, Auction, Shop UI",
            "status_icons, spellbook, action bar",
        ]),
        "world.scene": (620, 122, 265, 138, "world/*_scene & *_props", [
            "34u GPU chunk batching",
            "Lazy interior & tomb scenes",
            "mesh_utils teardown & instancing",
            "7 procedural prop libraries",
        ]),
        "assets.visuals": (925, 122, 245, 138, "assets/*/visuals", [
            "MONSTER_VISUAL_BUILDERS",
            "Articulated blocky 3D rigs",
            "Specimen & tavern bar visuals",
            "Exported via ShimEntity",
        ]),
        "assets.combat": (50, 382, 210, 115, "assets/combat", [
            "CombatController pipeline",
            "Damage, loot & party threat",
            "Ally friendly-fire guards",
        ]),
        "assets.npcs": (285, 382, 210, 115, "assets/npcs", [
            "TownsfolkNPC & vendors",
            "MMOSimulator explorers",
            "5-slot ExplorerGear",
        ]),
        "world.data": (520, 382, 215, 115, "world/*_data & tomb", [
            "14-biome heightfield",
            "25-room TombDungeon + layouts",
            "atmosphere & shop_sites",
        ]),
        "wiki": (760, 382, 195, 115, "wiki/", [
            "Headless export.py",
            "Uses ursina_headless_shim",
            "Outputs wiki/data.json",
        ]),
        "assets.professions": (980, 382, 190, 115, "assets/professions", [
            "Fishing, Mining, Herbalism",
            "Cooking, Alchemy, Forgecraft",
            "Catch Book specs & sessions",
        ]),
        "assets.monsters": (50, 560, 210, 138, "assets/monsters", [
            "Monster ABC species registry",
            "Mercenary & Boss AI hooks",
            "ko_pose & status_slots",
        ]),
        "assets.magic": (285, 560, 210, 138, "assets/magic", [
            f"{metrics['spells']} MagicAttack spells",
            "Projectiles, beams, wards",
            "Afflictions, summons, morphs",
        ]),
        "assets.weapons": (520, 560, 195, 138, "assets/weapons", [
            "Melee, Ranged, Staff",
            "Maces, Wands, Crossbow",
            "Grips & dual-wield math",
        ]),
        "assets.items": (740, 560, 200, 138, "assets/items", [
            "ITEM_CATALOG & lazy items",
            "Doubly-random rolls.py",
            "5 armor slots & affixes",
        ]),
        "core": (965, 560, 205, 138, "core/", [
            "Player, Inventory, Currency",
            "Emergence, Market, Auction",
            "Threat, Blocking, StatusFX",
            "ZoneRegistry & Persistence",
        ]),
    }

    # Draw representative high-signal edges behind boxes
    def center_bottom(k: str) -> tuple[float, float]:
        x, y, w, h, _, _ = nodes[k]
        return (x + w / 2, y + h)

    def center_top(k: str) -> tuple[float, float]:
        x, y, w, h, _, _ = nodes[k]
        return (x + w / 2, y)

    def center_right(k: str) -> tuple[float, float]:
        x, y, w, h, _, _ = nodes[k]
        return (x + w, y + h / 2)

    def center_left(k: str) -> tuple[float, float]:
        x, y, w, h, _, _ = nodes[k]
        return (x, y + h / 2)

    # Cross-layer boundary arrows (strictly downward: Ursina -> Pure)
    cross_pairs = [
        ("main", "assets.combat", -15),
        ("main", "world.data", 10),
        ("ui", "core", 28),
        ("world.scene", "world.data", -10),
        ("assets.visuals", "assets.monsters", 35),
        ("wiki", "assets.visuals", -25),  # via headless shim
    ]
    for src, tgt, bend in cross_pairs:
        w = edges.get((src, tgt), 0)
        if src == "wiki" and tgt == "assets.visuals":
            x1, y1 = center_top(src)
            x2, y2 = center_bottom(tgt)
            svg.curved_arrow(
                x1, y1, x2, y2,
                bend=bend,
                stroke=PALETTE["accent_purple"],
                dash="4,3",
                label=f"ShimEntity ({w})" if w else "ShimEntity",
                label_fill=PALETTE["accent_purple"],
            )
            continue
        if w == 0:
            continue
        x1, y1 = center_bottom(src)
        x2, y2 = center_top(tgt)
        svg.curved_arrow(
            x1, y1, x2, y2,
            bend=bend,
            stroke=PALETTE["panel_ursina_stroke"],
            label=f"{w} imports",
            label_fill=PALETTE["panel_ursina_stroke"],
        )

    # Key intra-pure-layer arrows
    pure_pairs = [
        ("assets.combat", "assets.monsters", 0),
        ("assets.combat", "assets.magic", 12),
        ("assets.npcs", "assets.items", 16),
        ("assets.professions", "core", 0),
        ("assets.items", "core", 0),
        ("assets.monsters", "core", 24),
    ]
    for src, tgt, bend in pure_pairs:
        w = edges.get((src, tgt), 0)
        if w == 0:
            continue
        sx, sy, sw, sh, _, _ = nodes[src]
        tx, ty, tw, th, _, _ = nodes[tgt]
        if sy < ty:
            x1, y1 = center_bottom(src)
            x2, y2 = center_top(tgt)
        else:
            x1, y1 = center_right(src)
            x2, y2 = center_left(tgt)
        svg.curved_arrow(
            x1, y1, x2, y2,
            bend=bend,
            stroke=PALETTE["panel_pure_stroke"],
            label=f"{w}",
            label_fill=PALETTE["panel_pure_stroke"],
        )

    # Draw node boxes on top
    for key, (x, y, w, h, title, desc) in nodes.items():
        layer = "ursina" if key in ("main", "ui", "world.scene", "assets.visuals") else "pure"
        stroke = PALETTE["panel_ursina_stroke"] if layer == "ursina" else PALETTE["panel_pure_stroke"]
        cnt = counts.get(key, 0)
        badge = f"{cnt} py" if cnt else "entry"
        svg.box(x, y, w, h, title, desc, fill=PALETTE["card"], stroke=stroke, badge=badge, badge_fill=stroke)

    # Golden rule banner
    status_color = PALETTE["accent_green"] if not violations else PALETTE["accent_red"]
    status_text = (
        "VERIFIED: 0 unauthorized ursina/panda3d imports in pure-Python packages"
        if not violations
        else f"WARNING: {len(violations)} layer violations detected ({', '.join(violations[:3])})"
    )
    svg.pill_label(610, 321, status_text, fill=PALETTE["card"], stroke=status_color, text_fill=status_color, size=10.5)

    svg.footer(
        f"Generated programmatically by tools/generate_diagrams.py | "
        f"Source: mesa-adventure@{git_info['sha']} ({git_info['date']}) | "
        f"Total scanned modules: {sum(counts.values())} | Cross-package edges: {len(edges)}"
    )

    svg_path = out_dir / "layer-dependency-graph.svg"
    mmd_path = out_dir / "layer-dependency-graph.mmd"
    svg_path.write_text(svg.render(), encoding="utf-8")
    mmd_path.write_text("\n".join(mmd_lines) + "\n", encoding="utf-8")
    return svg_path, mmd_path


def emit_frame_and_tick_sequence(
    metrics: dict[str, Any], git_info: dict[str, str], out_dir: Path
) -> tuple[Path, Path]:
    sub_count = len(metrics["emergence_subsims"])
    mmd = "\n".join([
        f"%% Auto-generated from mesa-adventure@{git_info['sha']} ({git_info['date']})",
        "sequenceDiagram",
        "  participant Loop as MesaUrsinaApp.update() [60 Hz]",
        "  participant Scene as World/Scene & Culling [~10 Hz]",
        "  participant Combat as CombatController & AI [60 Hz]",
        "  participant Emerg as EmergenceManager [Hourly / 2 Hz]",
        "  participant UI as HUD, Chronicle & Toasts",
        "",
        "  Loop->>Combat: tick(dt) movement, spell projectiles, threat, status timers",
        "  Loop->>Scene: sync transforms, water/sky shaders, instanced props",
        "  opt Throttled ~10 Hz accumulator",
        "    Loop->>Scene: distance-cull dense gathering nodes & wanderer visuals",
        "  end",
        "  opt Throttled 2 Hz local ecosystem",
        "    Loop->>Emerg: pairwise critter/predator & campfire reactions (<=35u)",
        "  end",
        "  opt Hourly zero-GPU world clock tick",
        f"    Loop->>Emerg: tick_game_hours(dt) across {sub_count} pure-Python sub-sims",
        "    Emerg-->>UI: SILENCE RULE: zero toasts (surfaces via Chronicle, rumors, NPC remarks)",
        "    Emerg->>UI: Exceptions: player Auction won/lost/sold, fort raid/lost/deserted, Card Cup notices",
        "  end",
        "  Loop->>UI: dirty-checked Text updates, HistoryBookUI.update(), buff/status icons",
    ]) + "\n"

    svg = SvgCanvas(
        1180,
        740,
        title="60 FPS Frame Loop & Hourly Emergence Tick — Sequence Diagram",
        subtitle=(
            f"MesaUrsinaApp.update() cadence, throttling bands, and the Economy/Emergence Silence Rule  |  "
            f"mesa-adventure@{git_info['sha']}"
        ),
    )

    actors = [
        ("MesaUrsinaApp", "update() [60 Hz]", PALETTE["panel_ursina_stroke"]),
        ("Combat & AI", "CombatController", PALETTE["accent_red"]),
        ("World & Scene", "Chunks / Culling", PALETTE["panel_teal_stroke"]),
        ("EmergenceManager", f"{sub_count} Zero-GPU Sims", PALETTE["panel_pure_stroke"]),
        ("UI & Chronicle", "camera.ui / Toasts", PALETTE["panel_gold_stroke"]),
    ]
    xs = [130, 360, 590, 830, 1055]
    top_y = 95
    bot_y = 675

    for (name, sub, col), x in zip(actors, xs):
        svg.box(x - 88, top_y, 176, 54, name, [sub], fill=PALETTE["card"], stroke=col, title_fill=col)
        svg.line(x, top_y + 54, x, bot_y, stroke=PALETTE["border"], stroke_width=1.4, dash="5,4")

    # Band 1: 60 Hz hot loop
    svg.group_frame(44, 172, 1094, 130, "Hot Frame Loop — 60 Hz (Strict Frame-Budget Zone)", fill=PALETTE["panel_ursina"], stroke=PALETTE["panel_ursina_stroke"])
    svg.line(xs[0], 215, xs[1], 215, stroke=PALETTE["accent_red"], stroke_width=1.8, arrow_end=True)
    svg.pill_label((xs[0] + xs[1]) / 2, 203, "input -> melee/spell/block/threat/status tick(dt)", stroke=PALETTE["accent_red"], text_fill=PALETTE["accent_red"])

    svg.line(xs[0], 252, xs[2], 252, stroke=PALETTE["panel_teal_stroke"], stroke_width=1.8, arrow_end=True)
    svg.pill_label((xs[0] + xs[2]) / 2, 240, "sync entity transforms, isometric camera, sky/fog/water uniforms", stroke=PALETTE["panel_teal_stroke"], text_fill=PALETTE["panel_teal_stroke"])

    svg.line(xs[0], 286, xs[4], 286, stroke=PALETTE["panel_gold_stroke"], stroke_width=1.8, arrow_end=True)
    svg.pill_label((xs[0] + xs[4]) / 2, 274, "dirty-checked Text, HistoryBookUI.update(), 10x10 status icons", stroke=PALETTE["panel_gold_stroke"], text_fill=PALETTE["panel_gold_stroke"])

    # Band 2: Throttled 10 Hz / 2 Hz
    svg.group_frame(44, 326, 1094, 118, "Throttled Spatial Accumulators — ~10 Hz Culling & 2 Hz Local Ecosystem", fill=PALETTE["panel_teal"], stroke=PALETTE["panel_teal_stroke"])
    svg.line(xs[0], 370, xs[2], 370, stroke=PALETTE["panel_teal_stroke"], stroke_width=1.8, arrow_end=True)
    svg.pill_label((xs[0] + xs[2]) / 2, 358, "~10 Hz: cull dense gathering nodes & stream WandererVisual rigs", stroke=PALETTE["panel_teal_stroke"], text_fill=PALETTE["panel_teal_stroke"])

    svg.line(xs[0], 414, xs[3], 414, stroke=PALETTE["panel_pure_stroke"], stroke_width=1.8, arrow_end=True)
    svg.pill_label((xs[0] + xs[3]) / 2, 402, "2 Hz: pairwise critter/predator & bear-campfire reactions (<=35u)", stroke=PALETTE["panel_pure_stroke"], text_fill=PALETTE["panel_pure_stroke"])

    # Band 3: Hourly Zero-GPU Emergence
    svg.group_frame(44, 468, 1094, 185, "Hourly In-Game Clock Tick — Pure-Python Emergence (0 GPU Draw Calls / 0 PointLights)", fill=PALETTE["panel_pure"], stroke=PALETTE["panel_pure_stroke"])
    svg.line(xs[0], 512, xs[3], 512, stroke=PALETTE["panel_pure_stroke"], stroke_width=2.0, arrow_end=True)
    svg.pill_label((xs[0] + xs[3]) / 2, 498, f"tick_game_hours(dt) -> {sub_count} sub-sims (crc32 deterministic rolls)", stroke=PALETTE["panel_pure_stroke"], text_fill=PALETTE["panel_pure_stroke"])

    svg.line(xs[3], 556, xs[4], 556, stroke=PALETTE["ink_mid"], stroke_width=1.6, dash="5,3", arrow_end=True)
    svg.pill_label((xs[3] + xs[4]) / 2, 543, "SILENCE RULE: never toast -> Chronicle / NPC remarks", stroke=PALETTE["ink_mid"], text_fill=PALETTE["ink"])

    svg.line(xs[3], 606, xs[4], 606, stroke=PALETTE["accent_amber"], stroke_width=1.8, arrow_end=True)
    svg.pill_label((xs[3] + xs[4]) / 2, 592, "Toast exceptions: Auction, chartered forts & Card Cup", stroke=PALETTE["accent_amber"], text_fill=PALETTE["accent_amber"])
    svg.text(xs[3] + 14, 628, "(drained in main.py for player-owned stakes only)", size=10, fill=PALETTE["ink_light"], italic=True)

    svg.footer(
        f"Generated programmatically by tools/generate_diagrams.py | "
        f"Source: mesa-adventure@{git_info['sha']} ({git_info['date']}) | "
        f"Emergence sub-sims verified: {sub_count}"
    )

    svg_path = out_dir / "frame-and-tick-sequence.svg"
    mmd_path = out_dir / "frame-and-tick-sequence.mmd"
    svg_path.write_text(svg.render(), encoding="utf-8")
    mmd_path.write_text(mmd, encoding="utf-8")
    return svg_path, mmd_path


def emit_combat_pipeline(
    metrics: dict[str, Any], git_info: dict[str, str], out_dir: Path
) -> tuple[Path, Path]:
    mmd = "\n".join([
        f"%% Auto-generated from mesa-adventure@{git_info['sha']} ({git_info['date']})",
        "flowchart LR",
        f'  Cast["Player / Merc / Monster Action<br/>({metrics["spells"]} spells, melee, ranged)"]',
        '  Target["spell_targeting.py & threat.py<br/>choose_party_target / choose_enemy"]',
        '  Defense["Mitigation & Guards<br/>line of sight / blocking.py Shield / elements.py / reflects_magic"]',
        f'  Status["status_effects.py ({metrics["afflictions"]} afflictions)<br/>Undead: immune poison/sleep/dread<br/>Boss/Merc/Critter: no charm"]',
        '  Apply["Apply Damage / Heal<br/>_damage_party_ally & friendly-fire guards"]',
        '  KO["KO & Resolution<br/>ko_pose.py / Loot / XP"]',
        '  Eco["ecology.sync_kills<br/>SKIP: WORLD_BOSS & bloodmoon~"]',
        '  Merc["merc_roster.py<br/>Fallen merc keeps gear/bag<br/>Revived by Brother Aldric"]',
        "  Cast --> Target --> Defense --> Status --> Apply --> KO",
        "  KO -->|Normal Mob| Eco",
        "  KO -->|Mercenary KO| Merc",
    ]) + "\n"

    svg = SvgCanvas(
        1220,
        620,
        title="Combat, Threat & Affliction Resolution Pipeline",
        subtitle=(
            f"Live catalog: {metrics['monsters']} monster species, {metrics['spells']} spells "
            f"({metrics['afflictions']} afflictions)  |  mesa-adventure@{git_info['sha']}"
        ),
    )

    # Row 1: Main horizontal pipeline
    svg.box(34, 110, 210, 140, "1. Action & Cast", [
        "Melee / Ranged / Staff",
        f"{metrics['spells']} MagicAttack spells",
        "SpellSlot charges & cooldowns",
        "Active Shield block stance",
    ], fill=PALETTE["panel_ursina"], stroke=PALETTE["panel_ursina_stroke"])

    svg.box(278, 110, 225, 140, "2. Targeting & Threat", [
        "core/spell_targeting.py",
        "core/threat.py:",
        "  choose_party_target()",
        "  choose_enemy()",
        "Party: Player + Merc + Summons",
    ], fill=PALETTE["panel_teal"], stroke=PALETTE["panel_teal_stroke"])

    svg.box(536, 110, 230, 140, "3. Mitigation & Reflect", [
        "core/blocking.py (Shield math)",
        "core/elements.py (resist/weak)",
        "Cobalt Demon reflects_magic",
        "Walls block: line of sight",
        "Grace invuln & ally exclusion",
    ], fill=PALETTE["panel_gold"], stroke=PALETTE["panel_gold_stroke"])

    svg.box(798, 110, 210, 140, "4. Afflictions", [
        "core/status_effects.py",
        f"{metrics['afflictions']} SPELL_STATUS_KIND",
        "3D glyph: spell_fx_shapes.py",
        "2D icon: status_icons.py",
    ], fill=PALETTE["panel_purple"], stroke=PALETTE["panel_purple_stroke"])

    svg.box(1038, 110, 150, 140, "5. Apply & KO", [
        "HP delta / Heal",
        "_damage_party_ally",
        "core/ko_pose.py",
        "XP & floor loot",
    ], fill=PALETTE["panel_warn"], stroke=PALETTE["panel_warn_stroke"])

    # Horizontal connectors
    for (x1, x2) in [(244, 278), (503, 536), (766, 798), (1008, 1038)]:
        svg.line(x1, 180, x2, 180, stroke=PALETTE["ink_mid"], stroke_width=2.0, arrow_end=True)

    # Row 2: Invariants & Branches
    svg.box(34, 330, 355, 175, "Affliction Immunity & Guard Invariants", [
        "Undead: immune to Poison, Sleep, Dread",
        "Bosses, Mercenaries & Critters: cannot be Charmed",
        "Charmed mob switches faction -> skips player friendly fire",
        "Move speed ceiling: passive cap ~+50% (DEX/VIT>40/Stride)",
        "Temporary haste spells/potions use separate speed_multiplier",
    ], fill=PALETTE["card"], stroke=PALETTE["panel_purple_stroke"], badge="INVARIANTS", badge_fill=PALETTE["panel_purple_stroke"])

    svg.box(432, 330, 355, 175, "Ecology & Persistence Exclusions", [
        "Normal overworld/tomb kill -> core/ecology.py sync_kills()",
        "Generates ecology respawn tickets & updates biome stocks",
        "EXCLUDED (never saved in WorldData, no respawn ticket):",
        "  * World Bosses (OgreWarlord, YetiPatriarch: WORLD_BOSS)",
        "  * Blood Moon (bloodmoon~), Outposts (outpost~) & ~inf",
    ], fill=PALETTE["card"], stroke=PALETTE["panel_pure_stroke"], badge="EXCLUSIONS", badge_fill=PALETTE["panel_pure_stroke"])

    svg.box(830, 330, 358, 175, "Mercenary KO & Roster Persistence", [
        "core/merc_roster.py (Profile.merc_roster):",
        "  * Preserves level, equipped gear & bag across KO/dismiss",
        "  * Nothing drops on mercenary death",
        "  * Brother Aldric revives fallen mercenaries in town",
        "Errand mode (merc_errand.py): detached from monster lists",
    ], fill=PALETTE["card"], stroke=PALETTE["panel_warn_stroke"], badge="ROSTER", badge_fill=PALETTE["panel_warn_stroke"])

    # Branch arrows from row 1 to row 2
    svg.curved_arrow(903, 250, 260, 330, bend=-18, stroke=PALETTE["panel_purple_stroke"], dash="4,3", label="immunity checks", label_fill=PALETTE["panel_purple_stroke"])
    svg.curved_arrow(1095, 250, 620, 330, bend=12, stroke=PALETTE["panel_pure_stroke"], label="mob death", label_fill=PALETTE["panel_pure_stroke"])
    svg.curved_arrow(1135, 250, 1020, 330, bend=-10, stroke=PALETTE["panel_warn_stroke"], label="merc KO", label_fill=PALETTE["panel_warn_stroke"])

    svg.footer(
        f"Generated programmatically by tools/generate_diagrams.py | "
        f"Source: mesa-adventure@{git_info['sha']} ({git_info['date']})"
    )

    svg_path = out_dir / "combat-threat-affliction-pipeline.svg"
    mmd_path = out_dir / "combat-threat-affliction-pipeline.mmd"
    svg_path.write_text(svg.render(), encoding="utf-8")
    mmd_path.write_text(mmd, encoding="utf-8")
    return svg_path, mmd_path


def emit_zone_lifecycle(
    metrics: dict[str, Any], git_info: dict[str, str], out_dir: Path
) -> tuple[Path, Path]:
    mmd = "\n".join([
        f"%% Auto-generated from mesa-adventure@{git_info['sha']} ({git_info['date']})",
        "stateDiagram-v2",
        "  [*] --> Overworld",
        f'  Overworld: Overworld ({metrics["biomes"]} biomes + Far Shore, 34u GPU chunks)',
        "  Interior: Peaceful Interior (12 buildings, safe zone)",
        "  Dungeon: 25-Room Roguelike Tomb (10 themes + Old Cinderstead)",
        "  Teardown: Unload & Release (mesh_utils + nameplate cleanup)",
        "",
        "  Overworld --> Interior: Enter door -> ZoneSpec.scene_factory (lazy build)",
        "  Interior --> Teardown: Exit / Fast-travel unwind",
        "  Overworld --> Dungeon: Enter crypt -> TombDungeon + tomb_layouts",
        "  Dungeon --> Teardown: Exit portal / Recall",
        "  Teardown --> Overworld: Restore overworld chunks & lights",
        "  note right of Teardown: Destroy interior NPC nameplates, release GPU buffers/PointLights",
    ]) + "\n"

    svg = SvgCanvas(
        1180,
        660,
        title="Zone Lifecycle, Lazy Scene Construction & Memory Teardown — State Machine",
        subtitle=(
            f"ZoneRegistry (core/zone_manager.py), {metrics['biomes']} overworld biomes + Far Shore, "
            f"12 peaceful interiors, 9 roguelike dungeon themes + Old Cinderstead  |  mesa-adventure@{git_info['sha']}"
        ),
    )

    # Start circle
    svg.circle(72, 200, 11, fill=PALETTE["ink"])
    svg.line(83, 200, 140, 200, stroke=PALETTE["ink"], stroke_width=2.0, arrow_end=True)

    # Overworld state
    svg.box(140, 115, 290, 175, "Overworld & Far Shore", [
        f"{metrics['biomes']} biomes + Far Shore (SPLIT_X=1000)",
        "34u GPU chunk batching + disk cache",
        "8 Walled Frontier Strongholds",
        "~10 Hz dense-node culling",
        "Isometric-only camera",
        "Blood Moon & World Bosses live here",
    ], fill=PALETTE["panel_pure"], stroke=PALETTE["panel_pure_stroke"], badge="PERSISTENT", badge_fill=PALETTE["panel_pure_stroke"])

    # Peaceful Interiors
    svg.box(540, 95, 310, 175, "Peaceful Interiors (12 Zones)", [
        "Built lazily via ZoneSpec.scene_factory",
        "Tavern, Library, Temple, Hollow Tree",
        "Sunken Bell-Shrine (20s shaft elevator)",
        "Castle, Auction House & Crownwatch Bank",
        "4 Specialty Shops (shop_hall_scene.py)",
        "Safe zone: no combat; jester stops",
    ], fill=PALETTE["panel_ursina"], stroke=PALETTE["panel_ursina_stroke"], badge="LAZY BUILD", badge_fill=PALETTE["panel_ursina_stroke"])

    # Roguelike Dungeons
    svg.box(540, 320, 310, 175, "Dungeons (9 Tombs + Old Cinderstead)", [
        "25-room TombDungeon + tomb_layouts.py",
        "Old Cinderstead outdoor cursed ward",
        "Crownwatch Catacombs (SEALED_DOOR_POS)",
        "Room-entry grace & locked/trapped chests",
        "3D floor loot w/ tethered stat callouts",
        "LivingDungeonsSim raid/danger state",
    ], fill=PALETTE["panel_warn"], stroke=PALETTE["panel_warn_stroke"], badge="LAZY BUILD", badge_fill=PALETTE["panel_warn_stroke"])

    # Teardown state
    svg.box(920, 195, 230, 195, "Zone Teardown", [
        "ZoneRegistry.unload_scene()",
        "world/mesh_utils.py:",
        "  release GPU geom buffers",
        "  remove PointLights",
        "Destroy interior NPC",
        "  world nameplates",
        "Fast-travel stack unwind",
    ], fill=PALETTE["panel_gold"], stroke=PALETTE["panel_gold_stroke"], badge="CLEANUP", badge_fill=PALETTE["panel_gold_stroke"])

    # Side callout: Mercenary & Zone Remark hooks
    svg.box(140, 370, 330, 145, "Zone-Transition Cross-Cutting Hooks", [
        "Zone-entry merc remarks: main._schedule_zone_remark",
        "  (ZONE_REMARK_SCALE = 0.5)",
        "Mercenary Errand (core/merc_errand.py):",
        "  detaches merc from monster lists while turning in",
        "  (active_mercenary is None; hiring refused)",
    ], fill=PALETTE["card"], stroke=PALETTE["panel_purple_stroke"], badge="HOOKS", badge_fill=PALETTE["panel_purple_stroke"])

    # Transitions
    svg.curved_arrow(430, 165, 540, 155, bend=-14, stroke=PALETTE["panel_ursina_stroke"], label="enter door", label_fill=PALETTE["panel_ursina_stroke"])
    svg.curved_arrow(430, 240, 540, 380, bend=18, stroke=PALETTE["panel_warn_stroke"], label="enter crypt", label_fill=PALETTE["panel_warn_stroke"])
    svg.curved_arrow(850, 185, 920, 245, bend=-12, stroke=PALETTE["panel_gold_stroke"], label="exit", label_fill=PALETTE["panel_gold_stroke"])
    svg.curved_arrow(850, 405, 920, 345, bend=12, stroke=PALETTE["panel_gold_stroke"], label="exit / recall", label_fill=PALETTE["panel_gold_stroke"])
    svg.curved_arrow(1035, 390, 285, 290, bend=125, stroke=PALETTE["panel_pure_stroke"], stroke_width=2.0, label="restore Overworld active scene", label_fill=PALETTE["panel_pure_stroke"])

    svg.footer(
        f"Generated programmatically by tools/generate_diagrams.py | "
        f"Source: mesa-adventure@{git_info['sha']} ({git_info['date']})"
    )

    svg_path = out_dir / "zone-lifecycle-state-machine.svg"
    mmd_path = out_dir / "zone-lifecycle-state-machine.mmd"
    svg_path.write_text(svg.render(), encoding="utf-8")
    mmd_path.write_text(mmd, encoding="utf-8")
    return svg_path, mmd_path


def emit_item_pricing_dataflow(
    metrics: dict[str, Any], git_info: dict[str, str], out_dir: Path
) -> tuple[Path, Path]:
    lazy_cnt = metrics["all_items"] - metrics["catalog_items"]
    mmd = "\n".join([
        f"%% Auto-generated from mesa-adventure@{git_info['sha']} ({git_info['date']})",
        "flowchart LR",
        f'  Cat["ITEM_CATALOG ({metrics["catalog_items"]} items)<br/>Weapons, 5-slot Armor, Shields, Trinkets"]',
        f'  Lazy["Lazy get_item() Catalogs ({lazy_cnt} items)<br/>Cooking, Alchemy pot_/rg_, Forgecraft min_/fg_, Spell Pages page_"]',
        '  Rolls["assets/items/rolls.py<br/>Common -> Sacred, doubly-random affixes & spells"]',
        '  Eco["core/economy.py<br/>set_price_index_provider + set_active_vendor<br/>(NEVER hand-multiply item.value_copper)"]',
        '  Mkt["core/market.py + core/item_market.py<br/>price_multiplier_for_item() + Treasure Ledger"]',
        f'  Vend["assets/npcs/vendors.py ({metrics["vendors"]} profiles)<br/>Rotating shelves + 4 specialty shops + Fence"]',
        '  AH["core/auction_house.py<br/>Crownwatch Auction House + 300 virtual bidders"]',
        "  Cat --> Rolls --> Eco",
        "  Lazy -->|craft / gather only| Eco",
        "  Mkt --> Eco",
        "  Eco --> Vend",
        "  Eco --> AH",
        "  Vend -->|sales volume| Mkt",
        "  AH -->|hammer prices| Mkt",
    ]) + "\n"

    svg = SvgCanvas(
        1220,
        620,
        title="Item Catalogs, Randomization & Dynamic Pricing Dataflow",
        subtitle=(
            f"Live totals: {metrics['catalog_items']} ITEM_CATALOG + {lazy_cnt} lazy craft/profession items = "
            f"{metrics['all_items']} all_items_catalog()  |  {metrics['vendors']} vendor profiles  |  "
            f"mesa-adventure@{git_info['sha']}"
        ),
    )

    # Column 1: Catalogs
    svg.box(34, 108, 255, 165, "Static ITEM_CATALOG", [
        f"{metrics['catalog_items']} catalog entries",
        "Swords, 32 Maces, Wands, Staves",
        "5 Armor slots (head/chest/legs/",
        "  hands/feet) + 22 Shields",
        "Trinkets, Tools, Consumables",
        "Feeds vendor pools & tomb loot",
    ], fill=PALETTE["panel_pure"], stroke=PALETTE["panel_pure_stroke"], badge=f"{metrics['catalog_items']}", badge_fill=PALETTE["panel_pure_stroke"])

    svg.box(34, 325, 255, 180, "Lazy get_item() Catalogs", [
        f"{lazy_cnt} lazy entries (NOT in ITEM_CATALOG)",
        "Cooking (cooking_items.py)",
        "Alchemy (pot_* / rg_*)",
        "Forgecraft (min_* / fg_*)",
        "Spell Pages (page_*)",
        "Intentionally excluded from",
        "  general vendor loot pools",
    ], fill=PALETTE["panel_teal"], stroke=PALETTE["panel_teal_stroke"], badge=f"+{lazy_cnt}", badge_fill=PALETTE["panel_teal_stroke"])

    # Column 2: Rolls & Economy Gateway
    svg.box(360, 108, 250, 155, "Doubly-Random Rolls", [
        "assets/items/rolls.py",
        "ItemRarity: Common -> Sacred",
        "Stat rolls (STR/DEX/MAG/VIT)",
        "Affixes, Stride, innate perks",
        "Staff spell charges",
        "Deterministic crc32 seeds",
    ], fill=PALETTE["panel_purple"], stroke=PALETTE["panel_purple_stroke"], badge="D2-STYLE", badge_fill=PALETTE["panel_purple_stroke"])

    svg.box(360, 320, 250, 175, "core/economy.py Gateway", [
        "Single pricing choke-point:",
        "  set_price_index_provider()",
        "  set_active_vendor()",
        "RULE: Never hand-multiply",
        "  item.value_copper in UI/NPCs",
        "Currency: integer copper (100:1)",
    ], fill=PALETTE["panel_gold"], stroke=PALETTE["panel_gold_stroke"], badge="INVARIANT", badge_fill=PALETTE["panel_gold_stroke"])

    # Column 3: Living Markets
    svg.box(685, 108, 235, 165, "MarketSim + ItemMarket", [
        f"{len(metrics['goods'])} goods -> {len(metrics['price_groups'])} Chronicle groups",
        "item_market.price_multiplier",
        "  _for_item(item)",
        "Collector tastes & shocks",
        "Treasure Ledger history",
    ], fill=PALETTE["panel_pure"], stroke=PALETTE["panel_pure_stroke"], badge="HOURLY", badge_fill=PALETTE["panel_pure_stroke"])

    svg.box(685, 325, 235, 165, "Inventory & 5-Slot Gear", [
        "core/inventory.py (5x5 bags)",
        "inv.active_bag.slots",
        "Equipped stays in slot",
        "  (item.equipped = True)",
        "DiscardConfirmModal guard",
    ], fill=PALETTE["panel_ursina"], stroke=PALETTE["panel_ursina_stroke"], badge="PLAYER", badge_fill=PALETTE["panel_ursina_stroke"])

    # Column 4: Storefronts
    svg.box(970, 108, 220, 165, "Vendors & Faire", [
        f"{metrics['vendors']} VendorProfile entries",
        "Profile-driven rotating shelves",
        "4 Specialty Shops:",
        "  Tailor, Tanner, Trapper, Forge",
        "MerchantShopUI bartering",
    ], fill=PALETTE["card"], stroke=PALETTE["panel_gold_stroke"], badge=f"{metrics['vendors']} SHOPS", badge_fill=PALETTE["panel_gold_stroke"])

    svg.box(970, 325, 220, 165, "Auction House & Fence", [
        "core/auction_house.py",
        "Perrin Vale + gallery bidders",
        "300 virtual explorer bidders",
        "Greenwood Fence (18-06h)",
        "won/lost/sold toast events",
    ], fill=PALETTE["card"], stroke=PALETTE["panel_warn_stroke"], badge="BIDS", badge_fill=PALETTE["panel_warn_stroke"])

    # Arrows
    svg.line(289, 185, 360, 185, stroke=PALETTE["panel_pure_stroke"], stroke_width=1.8, arrow_end=True)
    svg.line(485, 263, 485, 320, stroke=PALETTE["panel_purple_stroke"], stroke_width=1.8, arrow_end=True)
    svg.line(289, 408, 360, 408, stroke=PALETTE["panel_teal_stroke"], stroke_width=1.8, arrow_end=True)
    svg.curved_arrow(685, 195, 610, 370, bend=-18, stroke=PALETTE["panel_pure_stroke"], label="price index", label_fill=PALETTE["panel_pure_stroke"])
    svg.curved_arrow(610, 360, 970, 210, bend=-20, stroke=PALETTE["panel_gold_stroke"], label="buy/sell quote", label_fill=PALETTE["panel_gold_stroke"])
    svg.curved_arrow(610, 440, 970, 415, bend=20, stroke=PALETTE["panel_warn_stroke"], label="appraisal", label_fill=PALETTE["panel_warn_stroke"])
    svg.curved_arrow(970, 150, 920, 150, bend=0, stroke=PALETTE["accent_amber"], dash="4,3")
    svg.curved_arrow(970, 365, 920, 240, bend=-14, stroke=PALETTE["accent_red"], dash="4,3", label="hammer price", label_fill=PALETTE["accent_red"])
    svg.line(610, 408, 685, 408, stroke=PALETTE["panel_ursina_stroke"], stroke_width=1.6, arrow_end=True)

    svg.footer(
        f"Generated programmatically by tools/generate_diagrams.py | "
        f"Source: mesa-adventure@{git_info['sha']} ({git_info['date']})"
    )

    svg_path = out_dir / "item-pricing-dataflow.svg"
    mmd_path = out_dir / "item-pricing-dataflow.mmd"
    svg_path.write_text(svg.render(), encoding="utf-8")
    mmd_path.write_text(mmd, encoding="utf-8")
    return svg_path, mmd_path


# ---------------------------------------------------------------------------
# 3. Living-World Causal Loop Diagram & Baseline Balance Charts (Item 4)
# ---------------------------------------------------------------------------

def emit_emergence_causal_loops(
    metrics: dict[str, Any], git_info: dict[str, str], out_dir: Path
) -> tuple[Path, Path]:
    mmd = "\n".join([
        f"%% Auto-generated from mesa-adventure@{git_info['sha']} ({git_info['date']})",
        "flowchart TB",
        '  subgraph ENV["World Drivers & Cycles"]',
        '    Calendar["WorldCalendar<br/>Seasons (Spring/Summer/Autumn/Winter)"]',
        '    Weather["WeatherFrontsSim<br/>Storm / Heatwave / Fog / Frost"]',
        '    Astral["AstralTidesSim<br/>Nature / Fire / Water / Shadow"]',
        '    BloodMoon["BloodMoonSim<br/>Red-sky nights (clock-driven)"]',
        "  end",
        '  subgraph BIO["Ecology & Dungeons"]',
        '    Ecology["EcologySim<br/>Monster/Fish/Herb/Ore stocks"]',
        '    Dungeons["LivingDungeonsSim<br/>Delve danger & raid pressure"]',
        '    WorldEvt["WorldEventSim<br/>Weekly OgreWarlord / YetiPatriarch"]',
        "  end",
        '  subgraph AGENTS["Simulated Population, Guilds & Forts"]',
        '    Explorers["VirtualExplorerSim (35 MMO / 300 virtual)<br/>Gather, delve, trade, bid"]',
        '    Guilds["GuildSim (6 Guilds) & 8 Frontier Forts<br/>Moots, charters, workers & War Table"]',
        '    Caravans["CaravanSim, WorkOrders & PassiveHoldings<br/>Regional supply, commissions & stakes"]',
        "  end",
        '  subgraph ECON["Markets, Auction & Tavern"]',
        f'    Market["MarketSim ({len(metrics["goods"])} goods)<br/>Supply/demand price indices"]',
        '    ItemMkt["ItemMarket, AuctionHouse, Fence & CardMarket<br/>Tastes, Treasure Ledger, bids, cards"]',
        '    Tavern["InnPantry, InnStations, CardCup & Festivals<br/>Daily Special, Darts/Dice, Notices"]',
        "  end",
        '  Sink["Chronicle (WorldHistory), RumorNetwork & NPC Remarks<br/>(Silence Rule: zero toasts except player Auction/Fort/Cup stakes)"]',
        "",
        "  Calendar --> Ecology",
        "  Calendar --> Weather",
        "  Weather --> Ecology",
        "  Weather --> Caravans",
        "  Astral --> Dungeons",
        "  Astral --> Ecology",
        "  BloodMoon --> Sink",
        "  Ecology -->|supply & scarcity| Market",
        "  Explorers -->|harvest & kills| Ecology",
        "  Explorers -->|raids & loot| Dungeons",
        "  Explorers -->|muster & fight| WorldEvt",
        "  WorldEvt -->|deed_sink| Guilds",
        "  Explorers -->|activity score| Guilds",
        "  Explorers -->|bidding pool| ItemMkt",
        "  Caravans -->|regional goods| Market",
        "  Market -->|base index| ItemMkt",
        "  Market -->|ingredient cost| Tavern",
        "  Tavern -->|Notice Board quests| Explorers",
        "  Guilds --> Sink",
        "  ItemMkt --> Sink",
        "  Tavern --> Sink",
        "  Dungeons --> Sink",
    ]) + "\n"

    svg = SvgCanvas(
        1240,
        820,
        title="EmergenceManager — Living-World & Economy Causal Loop Map",
        subtitle=(
            f"Verified {len(metrics['emergence_subsims'])} pure-Python sub-simulators in core/emergence.py  |  "
            f"Hourly zero-GPU feedback loops  |  mesa-adventure@{git_info['sha']}"
        ),
    )

    # 4 domain frames
    svg.group_frame(28, 88, 1184, 130, "1. World Drivers & Seasonal / Astral Cycles", fill=PALETTE["panel_purple"], stroke=PALETTE["panel_purple_stroke"])
    svg.group_frame(28, 246, 565, 225, "2. Ecology, Living Dungeons & World Bosses", fill=PALETTE["panel_pure"], stroke=PALETTE["panel_pure_stroke"])
    svg.group_frame(625, 246, 587, 225, "3. Virtual Explorers, Guilds & Logistics", fill=PALETTE["panel_teal"], stroke=PALETTE["panel_teal_stroke"])
    svg.group_frame(28, 500, 1184, 185, "4. Markets, Auction House, Tavern Micro-Economy & Chronicle Sink", fill=PALETTE["panel_gold"], stroke=PALETTE["panel_gold_stroke"])

    # Row 1: Drivers
    svg.box(48, 116, 265, 84, "WorldCalendar (Seasons)", [
        "Spring / Summer / Autumn / Winter",
        "Drives winter scarcity & harvest booms",
    ], fill=PALETTE["card"], stroke=PALETTE["panel_purple_stroke"])
    svg.box(340, 116, 265, 84, "WeatherFrontsSim", [
        "Storm, Heatwave, Coastal Fog, Frost",
        "Modifies gathering & caravan delays",
    ], fill=PALETTE["card"], stroke=PALETTE["panel_purple_stroke"])
    svg.box(632, 116, 265, 84, "AstralTidesSim", [
        "Nature, Fire, Water, Shadow tides",
        "Conjunctions boost dungeon & ecology",
    ], fill=PALETTE["card"], stroke=PALETTE["panel_purple_stroke"])
    svg.box(924, 116, 268, 84, "BloodMoonSim", [
        "Rare red-sky overworld nights",
        "Ephemeral bloodmoon~ undead packs",
    ], fill=PALETTE["card"], stroke=PALETTE["accent_red"], badge="CLOCK", badge_fill=PALETTE["accent_red"])

    # Row 2 Left: Bio/Dungeons
    svg.box(48, 278, 255, 172, "EcologySim", [
        "Shared biome resource pools:",
        "  Monsters, Fish, Herbs, Ore",
        "Player & explorer kills drain pools",
        "Seasonal regrowth & respawn tickets",
        "Feeds MarketSim supply/demand",
    ], fill=PALETTE["card"], stroke=PALETTE["panel_pure_stroke"], badge="POOLS", badge_fill=PALETTE["panel_pure_stroke"])
    svg.box(322, 278, 252, 80, "LivingDungeons & 8 Forts", [
        "10 themes + 6 T1-T5 walled forts",
        "Charters, garrisons & War Table",
    ], fill=PALETTE["card"], stroke=PALETTE["panel_pure_stroke"])
    svg.box(322, 372, 252, 78, "WorldEventSim (World Bosses)", [
        "OgreWarlord & YetiPatriarch rotation",
        "deed_sink -> GuildSim Realm Leaders",
    ], fill=PALETTE["card"], stroke=PALETTE["accent_red"], badge="BOSS", badge_fill=PALETTE["accent_red"])

    # Row 2 Right: Agents/Guilds
    svg.box(645, 278, 265, 172, "Explorers (35 MMO / 300 LOD-2)", [
        "Autonomous overworld & virtual pool",
        "Gather, hunt, chop, delve & muster",
        "Live bidder pool & ExplorerCareerSim",
        "Trail card games (CardMeetSim)",
        "Drives GuildSim activity scores",
    ], fill=PALETTE["card"], stroke=PALETTE["panel_teal_stroke"], badge="335 NPCs", badge_fill=PALETTE["panel_teal_stroke"])
    svg.box(930, 278, 262, 80, "GuildSim & FactionStanding", [
        "6 Guild Moots & 4 regional factions",
        "Renown, champion perks & standings",
    ], fill=PALETTE["card"], stroke=PALETTE["panel_teal_stroke"])
    svg.box(930, 372, 262, 78, "Caravans, Orders & Holdings", [
        "Supply runs, work orders & bank stakes",
        "FarShoreSim cross-sea demand",
    ], fill=PALETTE["card"], stroke=PALETTE["panel_teal_stroke"])

    # Row 3: Economy & Sink
    n_goods = len(metrics["goods"])
    n_pg = len(metrics["price_groups"])
    svg.box(48, 532, 265, 134, f"MarketSim ({n_goods} Goods)", [
        "ore, herbs, fish, hides, wood, steel,",
        "tonics, elixirs, meals, arms, armor, charms",
        f"{n_pg} Chronicle price groups",
        "Mean-reverting supply/demand index",
    ], fill=PALETTE["card"], stroke=PALETTE["panel_gold_stroke"], badge=f"{n_goods} GOODS", badge_fill=PALETTE["panel_gold_stroke"])
    svg.box(340, 532, 275, 134, "ItemMarket, Auction & Fence", [
        "Collector tastes, CardMarket & Fence",
        "Treasure Ledger record sales",
        "300 explorer + patron bidders",
        "Player-stake toast exceptions only",
    ], fill=PALETTE["card"], stroke=PALETTE["accent_amber"], badge="AUCTION", badge_fill=PALETTE["accent_amber"])
    svg.box(642, 532, 265, 134, "Inn, Card Cup & Festivals", [
        "Pantry, Backyard Stations & Specials",
        "Seasonal Pinecrest Card Cup & Faires",
        "Notice Board -> QuestLog",
        "NPCMentalState & Mini-Arcs",
    ], fill=PALETTE["card"], stroke=PALETTE["panel_gold_stroke"], badge="TAVERN", badge_fill=PALETTE["panel_gold_stroke"])
    svg.box(934, 532, 258, 134, "WorldHistory & Rumors", [
        "8-tab Chronicle (HistoryBookUI)",
        "Spatial RumorNetwork & WorldScars",
        "Feeds dialogue_grammar.py #slots#",
        "Silence Rule: zero HUD spam",
    ], fill=PALETTE["panel_ursina"], stroke=PALETTE["panel_ursina_stroke"], badge="OUTPUT", badge_fill=PALETTE["panel_ursina_stroke"])

    # Causal arrows (green = supply/boost, red = drain/pressure, blue = event/info)
    svg.curved_arrow(175, 200, 175, 278, bend=0, stroke=PALETTE["panel_purple_stroke"], label="seasons", label_fill=PALETTE["panel_purple_stroke"])
    svg.curved_arrow(440, 200, 235, 278, bend=12, stroke=PALETTE["panel_purple_stroke"], label="weather", label_fill=PALETTE["panel_purple_stroke"])
    svg.curved_arrow(730, 200, 480, 278, bend=-10, stroke=PALETTE["panel_purple_stroke"], label="tides", label_fill=PALETTE["panel_purple_stroke"])
    svg.curved_arrow(1060, 200, 1140, 532, bend=-28, stroke=PALETTE["accent_red"], dash="4,3", label="red-sky log", label_fill=PALETTE["accent_red"])

    svg.curved_arrow(645, 330, 303, 330, bend=-24, stroke=PALETTE["accent_red"], label="- harvest/kills", label_fill=PALETTE["accent_red"])
    svg.curved_arrow(645, 412, 574, 412, bend=0, stroke=PALETTE["accent_blue"], label="muster", label_fill=PALETTE["accent_blue"])
    svg.curved_arrow(574, 392, 930, 318, bend=-16, stroke=PALETTE["accent_green"], label="+ deeds", label_fill=PALETTE["accent_green"])
    svg.line(910, 318, 930, 318, stroke=PALETTE["panel_teal_stroke"], stroke_width=1.8, arrow_end=True)

    svg.curved_arrow(175, 450, 175, 532, bend=0, stroke=PALETTE["accent_green"], label="+/- supply", label_fill=PALETTE["accent_green"])
    svg.curved_arrow(1040, 450, 285, 532, bend=14, stroke=PALETTE["accent_green"], label="+ caravan stock", label_fill=PALETTE["accent_green"])
    svg.curved_arrow(735, 450, 515, 532, bend=-10, stroke=PALETTE["accent_amber"], label="bids", label_fill=PALETTE["accent_amber"])
    svg.line(313, 598, 340, 598, stroke=PALETTE["panel_gold_stroke"], stroke_width=1.8, arrow_end=True)
    svg.curved_arrow(313, 648, 642, 648, bend=24, stroke=PALETTE["panel_gold_stroke"], label="ingredient prices", label_fill=PALETTE["panel_gold_stroke"])
    svg.curved_arrow(775, 532, 775, 450, bend=18, stroke=PALETTE["panel_teal_stroke"], label="notices", label_fill=PALETTE["panel_teal_stroke"])
    svg.line(907, 598, 934, 598, stroke=PALETTE["panel_ursina_stroke"], stroke_width=1.8, arrow_end=True)
    svg.curved_arrow(1062, 358, 1062, 532, bend=0, stroke=PALETTE["panel_ursina_stroke"], dash="4,3", label="moot chronicle", label_fill=PALETTE["panel_ursina_stroke"])

    # Legend bar
    svg.pill_label(185, 725, "Solid Green: supply / positive feedback", fill=PALETTE["card"], stroke=PALETTE["accent_green"], text_fill=PALETTE["accent_green"], size=10)
    svg.pill_label(475, 725, "Solid Red: harvest drain / combat pressure", fill=PALETTE["card"], stroke=PALETTE["accent_red"], text_fill=PALETTE["accent_red"], size=10)
    svg.pill_label(780, 725, "Dashed: Chronicle / Rumor sink (no HUD toast)", fill=PALETTE["card"], stroke=PALETTE["panel_ursina_stroke"], text_fill=PALETTE["panel_ursina_stroke"], size=10)

    svg.footer(
        f"Generated programmatically by tools/generate_diagrams.py | "
        f"Source: mesa-adventure@{git_info['sha']} ({git_info['date']}) | "
        f"Sub-sims: {', '.join(metrics['emergence_subsims'][:8])} (+{max(0, len(metrics['emergence_subsims']) - 8)} more)"
    )

    svg_path = out_dir / "emergence-causal-loops.svg"
    mmd_path = out_dir / "emergence-causal-loops.mmd"
    svg_path.write_text(svg.render(), encoding="utf-8")
    mmd_path.write_text(mmd, encoding="utf-8")
    return svg_path, mmd_path


def _percentile(vals: list[float], pct: float) -> float:
    if not vals:
        return 0.0
    s = sorted(vals)
    k = (len(s) - 1) * (pct / 100.0)
    f = math.floor(k)
    c = math.ceil(k)
    if f == c:
        return s[int(k)]
    return s[f] * (c - k) + s[c] * (k - f)


def emit_economy_baseline_chart(
    game_repo: Path, git_info: dict[str, str], out_dir: Path
) -> Path | None:
    results_path = game_repo / "tools" / "economy_output" / "results.json"
    if not results_path.exists():
        print(f"[warn] Missing {results_path}; skipping economy-price-index-baseline.svg (pass --run-sims to generate)")
        return None

    data = json.loads(results_path.read_text(encoding="utf-8"))
    stats = data["stats"]
    runs = data["runs"]
    n_runs = stats["n_runs"]
    days_per_run = stats["days_per_run"]
    days_axis: list[float] = runs[0]["days"]
    seasons_axis: list[str] = runs[0]["seasons"]
    groups = list(stats["groups"].keys())

    group_colors = {
        "fish": "#2662AA",
        "herbs": "#2A7834",
        "food": "#C4681C",
        "potions": "#803496",
        "ore": "#636874",
    }
    season_fills = {
        "spring": "#E8F5E4",
        "summer": "#FAF4DA",
        "autumn": "#F8E8D6",
        "winter": "#E4EEF8",
    }

    svg = SvgCanvas(
        1200,
        660,
        title=f"Economy Price-Index Baseline ({n_runs} Runs x {days_per_run} Days)",
        subtitle=(
            f"Median & p10-p90 envelope across {len(groups)} Chronicle price groups + per-good mean index  |  "
            f"Source: tools/economy_output/results.json  |  mesa-adventure@{git_info['sha']}"
        ),
    )

    # Left panel: multi-run time series
    px, py, pw, ph = 66, 108, 760, 455
    svg.rect(px, py, pw, ph, fill=PALETTE["card"], stroke=PALETTE["border"], rx=6)

    # Seasonal background bands
    n_pts = len(days_axis)
    max_day = max(days_axis) if days_axis else float(days_per_run)
    seg_start = 0
    for i in range(1, n_pts + 1):
        if i == n_pts or seasons_axis[i] != seasons_axis[seg_start]:
            s_name = seasons_axis[seg_start]
            x0 = px + (days_axis[seg_start] / max_day) * pw
            x1 = px + ((days_axis[i - 1] if i < n_pts else max_day) / max_day) * pw
            svg.rect(x0, py + 1, max(1.0, x1 - x0), ph - 2, fill=season_fills.get(s_name, "#FFFFFF"), stroke="none", rx=0, opacity=0.72)
            if x1 - x0 > 46:
                svg.text((x0 + x1) / 2, py + 18, s_name.upper(), size=9.5, weight="700", fill=PALETTE["ink_light"], anchor="middle")
            seg_start = i

    # Y axis bounds
    y_min, y_max = 0.70, 1.50
    def map_x(d: float) -> float:
        return px + (d / max_day) * pw

    def map_y(v: float) -> float:
        clamped = max(y_min, min(y_max, v))
        return py + ph - ((clamped - y_min) / (y_max - y_min)) * ph

    # Horizontal gridlines
    for tick in [0.70, 0.80, 0.90, 1.00, 1.10, 1.20, 1.30, 1.40, 1.50]:
        gy = map_y(tick)
        is_base = abs(tick - 1.00) < 1e-6
        svg.line(
            px, gy, px + pw, gy,
            stroke=PALETTE["ink_mid"] if is_base else PALETTE["grid"],
            stroke_width=1.3 if is_base else 0.9,
            dash="4,3" if is_base else "",
        )
        svg.text(px - 8, gy + 4, f"{tick:.2f}x", size=10, fill=PALETTE["ink_mid"], anchor="end", mono=True)

    # X axis ticks
    for d_tick in range(0, int(days_per_run) + 1, 10):
        gx = map_x(float(d_tick))
        svg.line(gx, py + ph, gx, py + ph + 5, stroke=PALETTE["ink_mid"], stroke_width=1.0)
        svg.text(gx, py + ph + 18, f"D{d_tick}", size=10, fill=PALETTE["ink_mid"], anchor="middle", mono=True)

    # Downsample step for crisp SVG size (~160 points)
    step = max(1, n_pts // 160)
    idxs = list(range(0, n_pts, step))
    if idxs[-1] != n_pts - 1:
        idxs.append(n_pts - 1)

    for g in groups:
        col = group_colors.get(g, PALETTE["ink"])
        xs_plot: list[float] = []
        meds: list[float] = []
        p10s: list[float] = []
        p90s: list[float] = []
        for idx in idxs:
            vals = [r["groups"][g][idx] for r in runs]
            xs_plot.append(map_x(days_axis[idx]))
            meds.append(map_y(_percentile(vals, 50)))
            p10s.append(map_y(_percentile(vals, 10)))
            p90s.append(map_y(_percentile(vals, 90)))
        # Shaded p10-p90 ribbon
        band_pts = (
            " ".join(f"{x:.1f},{y:.1f}" for x, y in zip(xs_plot, p90s))
            + " "
            + " ".join(f"{x:.1f},{y:.1f}" for x, y in zip(reversed(xs_plot), reversed(p10s)))
        )
        svg.raw(f'<polygon points="{band_pts}" fill="{col}" fill-opacity="0.11" stroke="none" />')
        svg.raw(
            f'<polyline points="{polyline_points(xs_plot, meds)}" fill="none" '
            f'stroke="{col}" stroke-width="2.1" stroke-linejoin="round" />'
        )

    # Legend below left chart
    lx = px + 10
    for g in groups:
        col = group_colors.get(g, PALETTE["ink"])
        g_stat = stats["groups"][g]
        svg.rect(lx, py + ph + 32, 12, 12, fill=col, stroke="none", rx=3)
        label = f"{g.capitalize()} (mean {g_stat['mean']:.2f}x, winter {g_stat['by_season']['winter']:.2f}x)"
        svg.text(lx + 17, py + ph + 42, label, size=10, fill=PALETTE["ink"], weight="600")
        lx += 152 if len(groups) <= 5 else 130

    goods_stats = stats["goods"]
    good_names = sorted(goods_stats.keys(), key=lambda k: -goods_stats[k]["mean"])
    rx, ry, rw, rh = 856, 108, 316, 455
    svg.rect(rx, ry, rw, rh, fill=PALETTE["card"], stroke=PALETTE["border"], rx=6)
    svg.text(rx + 14, ry + 24, f"All {len(good_names)} Goods — Mean Index (p10-p90)", size=12, weight="700", fill=PALETTE["ink"])
    bar_x0 = rx + 78
    bar_w = rw - 118
    g_min, g_max = 0.60, 1.60

    def g_map_x(v: float) -> float:
        clamped = max(g_min, min(g_max, v))
        return bar_x0 + ((clamped - g_min) / (g_max - g_min)) * bar_w

    # 1.00x reference line
    ref_x = g_map_x(1.00)
    svg.line(ref_x, ry + 38, ref_x, ry + rh - 24, stroke=PALETTE["ink_mid"], stroke_width=1.2, dash="3,3")
    svg.text(ref_x, ry + rh - 8, "1.00x baseline", size=9.5, fill=PALETTE["ink_light"], anchor="middle", mono=True)

    row_h = (rh - 72) / max(1, len(good_names))
    for i, gname in enumerate(good_names):
        gs = goods_stats[gname]
        cy = ry + 54 + i * row_h
        svg.text(rx + 70, cy + 4, gname, size=10.5, weight="600", fill=PALETTE["ink"], anchor="end", mono=True)
        # p10..p90 whisker
        x_p10 = g_map_x(gs["p10"])
        x_p90 = g_map_x(gs["p90"])
        x_mean = g_map_x(gs["mean"])
        bar_col = PALETTE["accent_amber"] if gs["mean"] > 1.15 else (PALETTE["accent_blue"] if gs["mean"] < 0.92 else PALETTE["accent_green"])
        svg.line(x_p10, cy, x_p90, cy, stroke=bar_col, stroke_width=3.0)
        svg.circle(x_mean, cy, 4.5, fill=bar_col, stroke=PALETTE["card"], stroke_width=1.2)
        svg.text(x_p90 + 6, cy + 3.5, f"{gs['mean']:.2f}x", size=9.5, fill=PALETTE["ink_mid"], mono=True)

    svg.footer(
        f"Generated programmatically by tools/generate_diagrams.py | "
        f"Source: mesa-adventure@{git_info['sha']} ({git_info['date']}) | "
        f"Data: tools/economy_output/results.json ({n_runs} seeds x {days_per_run} days)"
    )

    svg_path = out_dir / "economy-price-index-baseline.svg"
    svg_path.write_text(svg.render(), encoding="utf-8")
    return svg_path


def emit_emergent_baseline_chart(
    game_repo: Path, git_info: dict[str, str], out_dir: Path
) -> Path | None:
    summary_path = game_repo / "tools" / "emergent_output" / "emergent_sim_summary.json"
    if not summary_path.exists():
        print(f"[warn] Missing {summary_path}; skipping emergent-systems-baseline.svg (pass --run-sims to generate)")
        return None

    data = json.loads(summary_path.read_text(encoding="utf-8"))
    n_runs = data["n_runs"]
    days = data["days"]
    summaries: list[dict[str, Any]] = data["summaries"]

    svg = SvgCanvas(
        1200,
        680,
        title=f"Emergent Systems Multi-Run Baseline ({n_runs} Runs x {days} Days)",
        subtitle=(
            f"Guild renown, World Boss outcomes, Auction House ratios & seasonal world events  |  "
            f"Source: tools/emergent_output/emergent_sim_summary.json  |  mesa-adventure@{git_info['sha']}"
        ),
    )

    # Panel 1 (Top-Left): Guild Mean Renown & Titles
    p1x, p1y, p1w, p1h = 34, 96, 555, 255
    svg.rect(p1x, p1y, p1w, p1h, fill=PALETTE["card"], stroke=PALETTE["border"], rx=8)
    svg.text(p1x + 16, p1y + 26, "1. Guild Standings (Mean Renown & Titles per Year)", size=12.5, weight="700", fill=PALETTE["ink"])

    guild_colors = {
        "greenhand": "#3A7C34",
        "tidecallers": "#28669A",
        "lanternreed": "#34927A",
        "ironvein": "#626A7E",
        "wayfarers": "#B87A28",
        "deepdelvers": "#964836",
    }
    guild_renown: dict[str, list[float]] = defaultdict(list)
    guild_titles: dict[str, list[float]] = defaultdict(list)
    for s in summaries:
        for gid, ginfo in s.get("guilds", {}).items():
            guild_renown[gid].append(float(ginfo.get("renown", 0)))
            guild_titles[gid].append(float(ginfo.get("titles", 0)))

    guild_order = sorted(guild_renown.keys(), key=lambda g: -(sum(guild_renown[g]) / max(1, len(guild_renown[g]))))
    max_renown = max((sum(v) / len(v) for v in guild_renown.values()), default=1.0) * 1.25
    for i, gid in enumerate(guild_order):
        cy = p1y + 58 + i * 31
        mean_r = sum(guild_renown[gid]) / len(guild_renown[gid])
        mean_t = sum(guild_titles[gid]) / len(guild_titles[gid])
        bw = (mean_r / max_renown) * 310
        col = guild_colors.get(gid, PALETTE["ink_mid"])
        svg.text(p1x + 110, cy + 12, gid, size=10.5, weight="600", fill=PALETTE["ink"], anchor="end", mono=True)
        svg.rect(p1x + 120, cy, max(4.0, bw), 17, fill=col, stroke="none", rx=4)
        svg.text(p1x + 128 + bw, cy + 12, f"{mean_r:.1f} renown  ({mean_t:.1f} titles)", size=10, fill=PALETTE["ink_mid"], mono=True)

    # Panel 2 (Top-Right): World Event Outcomes (World Bosses)
    p2x, p2y, p2w, p2h = 612, 96, 554, 255
    svg.rect(p2x, p2y, p2w, p2h, fill=PALETTE["card"], stroke=PALETTE["border"], rx=8)
    svg.text(p2x + 16, p2y + 26, "2. Weekly World Boss (Warlord / Yeti) Outcomes", size=12.5, weight="700", fill=PALETTE["ink"])

    outcome_totals: Counter[str] = Counter()
    total_we = 0
    for s in summaries:
        total_we += int(s.get("we_total", 0))
        for k, v in s.get("we_outcomes", {}).items():
            outcome_totals[k] += int(v)

    outcome_colors = {
        "victory": PALETTE["accent_green"],
        "unanswered": PALETTE["accent_amber"],
        "wipe": PALETTE["accent_red"],
    }
    mean_we = total_we / max(1, n_runs)
    svg.text(p2x + 16, p2y + 48, f"Mean events per {days}-day year: {mean_we:.1f}  (total across {n_runs} runs: {total_we})", size=10.5, fill=PALETTE["ink_mid"])

    # Stacked percentage bar
    bar_x, bar_y, bar_w_tot, bar_h = p2x + 24, p2y + 74, p2w - 48, 36
    cur_x = bar_x
    for key in ("victory", "unanswered", "wipe"):
        cnt = outcome_totals.get(key, 0)
        frac = cnt / max(1, total_we)
        seg_w = frac * bar_w_tot
        col = outcome_colors[key]
        if seg_w > 1:
            svg.rect(cur_x, bar_y, seg_w, bar_h, fill=col, stroke=PALETTE["card"], stroke_width=1.5, rx=4)
            if seg_w > 56:
                svg.text(cur_x + seg_w / 2, bar_y + 22, f"{frac * 100:.0f}%", size=11, weight="700", fill="#FFFFFF", anchor="middle")
        cur_x += seg_w

    # Outcome detail rows
    for i, key in enumerate(("victory", "unanswered", "wipe")):
        ry = p2y + 136 + i * 32
        cnt = outcome_totals.get(key, 0)
        pct = 100.0 * cnt / max(1, total_we)
        col = outcome_colors[key]
        svg.rect(p2x + 26, ry, 14, 14, fill=col, stroke="none", rx=3)
        svg.text(
            p2x + 48,
            ry + 11,
            f"{key.capitalize():<12}  {cnt / max(1, n_runs):4.1f} / yr   ({pct:4.1f}% of all musters)",
            size=11,
            fill=PALETTE["ink"],
            mono=True,
        )

    # Panel 3 (Bottom-Left): Auction House Health
    p3x, p3y, p3w, p3h = 34, 376, 555, 250
    svg.rect(p3x, p3y, p3w, p3h, fill=PALETTE["card"], stroke=PALETTE["border"], rx=8)
    svg.text(p3x + 16, p3y + 26, "3. Crownwatch Auction House (Volume & Price Ratio)", size=12.5, weight="700", fill=PALETTE["ink"])

    sales = [float(s.get("auction_sales", 0)) for s in summaries]
    ratios = [float(s.get("auction_mean_ratio", 1.0)) for s in summaries]
    p90_ratios = [float(s.get("auction_p90_ratio", 1.0)) for s in summaries]
    exp_wins = [float(s.get("auction_explorer_wins", 0)) for s in summaries]
    pat_wins = [float(s.get("auction_patron_wins", 0)) for s in summaries]

    ah_rows = [
        ("Sales / year", f"{sum(sales)/n_runs:.0f}", f"p10-p90: {_percentile(sales,10):.0f} - {_percentile(sales,90):.0f}", PALETTE["accent_blue"]),
        ("Mean hammer / base", f"{sum(ratios)/n_runs:.2f}x", f"p90 hammer ratio: {sum(p90_ratios)/n_runs:.2f}x", PALETTE["accent_amber"]),
        ("Explorer bidder wins", f"{sum(exp_wins)/n_runs:.0f} / yr", f"({100*sum(exp_wins)/max(1,sum(sales)):.0f}% of auctions)", PALETTE["accent_teal"]),
        ("Gallery patron wins", f"{sum(pat_wins)/n_runs:.0f} / yr", f"({100*sum(pat_wins)/max(1,sum(sales)):.0f}% of auctions)", PALETTE["accent_purple"]),
    ]
    for i, (label, val, sub, col) in enumerate(ah_rows):
        ry = p3y + 58 + i * 44
        svg.rect(p3x + 18, ry - 4, p3w - 36, 34, fill=PALETTE["panel_neutral"], stroke=PALETTE["grid"], rx=6)
        svg.text(p3x + 30, ry + 17, label, size=11, weight="600", fill=PALETTE["ink"])
        svg.pill_label(p3x + 285, ry + 13, val, fill=PALETTE["card"], stroke=col, text_fill=col, size=10.5)
        svg.text(p3x + 355, ry + 17, sub, size=10, fill=PALETTE["ink_mid"], mono=True)

    # Panel 4 (Bottom-Right): World Cycles & Tavern Cadence
    p4x, p4y, p4w, p4h = 612, 376, 554, 250
    svg.rect(p4x, p4y, p4w, p4h, fill=PALETTE["card"], stroke=PALETTE["border"], rx=8)
    svg.text(p4x + 16, p4y + 26, "4. World Cycles & Tavern Micro-Economy Cadence", size=12.5, weight="700", fill=PALETTE["ink"])

    def avg(key: str) -> float:
        return sum(float(s.get(key, 0)) for s in summaries) / max(1, n_runs)

    cyc_rows = [
        ("Blood Moon nights", avg("bm_nights"), "red-sky nights / yr", PALETTE["accent_red"]),
        ("Astral conjunctions", avg("conjunctions"), "multi-tide peaks / yr", PALETTE["accent_purple"]),
        ("Darts record breaks", avg("darts_breaks"), "champion changes / yr", PALETTE["accent_teal"]),
        ("Dice record breaks", avg("dice_breaks"), "champion changes / yr", PALETTE["accent_amber"]),
        ("Tavern bust notices", avg("tavern_bust_notices"), "pantry stress events / yr", PALETTE["accent_blue"]),
    ]
    max_cyc = max((v for _, v, _, _ in cyc_rows), default=1.0) * 1.25
    for i, (label, val, unit, col) in enumerate(cyc_rows):
        ry = p4y + 56 + i * 36
        bw = (val / max_cyc) * 210
        svg.text(p4x + 155, ry + 13, label, size=10.5, weight="600", fill=PALETTE["ink"], anchor="end")
        svg.rect(p4x + 166, ry + 1, max(4.0, bw), 16, fill=col, stroke="none", rx=4)
        svg.text(p4x + 174 + bw, ry + 13, f"{val:.1f} {unit}", size=10, fill=PALETTE["ink_mid"], mono=True)

    svg.footer(
        f"Generated programmatically by tools/generate_diagrams.py | "
        f"Source: mesa-adventure@{git_info['sha']} ({git_info['date']}) | "
        f"Data: tools/emergent_output/emergent_sim_summary.json ({n_runs} seeds x {days} days)"
    )

    svg_path = out_dir / "emergent-systems-baseline.svg"
    svg_path.write_text(svg.render(), encoding="utf-8")
    return svg_path


# ---------------------------------------------------------------------------
# 4. Optional fresh simulator execution + CLI entry point
# ---------------------------------------------------------------------------

def run_game_simulators(game_repo: Path) -> None:
    py = sys.executable
    for script in ("tools/sim_economy.py", "tools/sim_emergent_systems.py"):
        print(f"[sim] Running {script} in {game_repo} ...")
        subprocess.check_call([py, str(game_repo / script)], cwd=str(game_repo))


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Programmatically generate architecture diagrams & balance charts for mesa-adventure-docs.")
    parser.add_argument(
        "--only",
        choices=("all", "architecture", "emergence", "charts"),
        default="all",
        help="Subset of artifacts to regenerate (default: all).",
    )
    parser.add_argument(
        "--game-repo",
        type=Path,
        default=DEFAULT_GAME_REPO,
        help="Path to sibling mesa-adventure repository (read-only).",
    )
    parser.add_argument(
        "--run-sims",
        action="store_true",
        help="Re-run sim_economy.py and sim_emergent_systems.py before rendering balance charts.",
    )
    args = parser.parse_args(argv)
    game_repo = args.game_repo.resolve()
    if not (game_repo / "main.py").exists():
        print(f"ERROR: Could not find mesa-adventure repo at {game_repo}", file=sys.stderr)
        return 1

    ARCH_DIR.mkdir(parents=True, exist_ok=True)
    EMERG_DIR.mkdir(parents=True, exist_ok=True)

    git_info = get_game_git_info(game_repo)
    metrics = collect_live_metrics(game_repo)
    generated: list[Path] = []

    if args.only in ("all", "architecture"):
        deps = analyze_dependencies(game_repo)
        generated.extend(emit_layer_dependency_graph(deps, metrics, git_info, ARCH_DIR))
        generated.extend(emit_frame_and_tick_sequence(metrics, git_info, ARCH_DIR))
        generated.extend(emit_combat_pipeline(metrics, git_info, ARCH_DIR))
        generated.extend(emit_zone_lifecycle(metrics, git_info, ARCH_DIR))
        generated.extend(emit_item_pricing_dataflow(metrics, git_info, ARCH_DIR))

    if args.only in ("all", "emergence"):
        generated.extend(emit_emergence_causal_loops(metrics, git_info, EMERG_DIR))

    if args.only in ("all", "charts"):
        if args.run_sims:
            run_game_simulators(game_repo)
        for path in (
            emit_economy_baseline_chart(game_repo, git_info, EMERG_DIR),
            emit_emergent_baseline_chart(game_repo, git_info, EMERG_DIR),
        ):
            if path is not None:
                generated.append(path)

    print(f"Generated {len(generated)} files from mesa-adventure@{git_info['sha']} ({git_info['date']}):")
    for p in generated:
        print(f"  - {p.relative_to(DOCS_ROOT)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
