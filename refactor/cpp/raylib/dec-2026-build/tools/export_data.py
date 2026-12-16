"""Authoritative data exporter for the C++ port.

Introspects the live Python catalogs (no hand-copied tables) and writes JSON + binary grids that the
engine-free C++ core loads at startup:

    data/game/items.json        every catalog item (properties + spec dataclasses) + weapon runtime stats
                                + 48 pre-rolled InventoryItem instances per rollable Magic+ item
    data/game/monsters.json     every species instantiated through spawn_monster (all fields, spell slots)
    data/game/spells.json       SPELL_CATALOG / MAGIC_CATALOG MagicAttack parameters
    data/game/professions.json  fish / minerals / deposit types / herbs / dishes / rarity tables
    data/game/world.json        overworld layout (colliders, bridges, landmarks, portals, spawns, npcs ...)
    data/game/interiors.json    interior world-data (AABBs, doors, npcs, bounds) for every zone
    data/game/npcs.json         wanderer roster + chat line pools, grammar rules, emotes
    data/game/tables.json       XP tables, affinity tables, economy tables, requirement tables, market goods
    data/game/terrain.bin       512x512 float32 height grid + 512x512 water grid + 256x256 u8 biome id grid

Run: <mesa-adventure>/.venv/Scripts/python.exe tools/export_data.py
"""

from __future__ import annotations

import argparse
import dataclasses
import enum
import inspect
import json
import math
import os
import random
import struct
import sys
from typing import Any

HERE = os.path.dirname(os.path.abspath(__file__))
_SKIP_TYPES: tuple = ()


def ser(obj: Any, depth: int = 0, max_depth: int = 4) -> Any:
    """Generic JSON-safe serializer: primitives, containers, enums, dataclasses and plain objects
    (public attributes + read-only properties)."""
    if obj is None or isinstance(obj, (bool, int, str)):
        return obj
    if isinstance(obj, float):
        return obj if math.isfinite(obj) else None
    if isinstance(obj, enum.Enum):
        return obj.value if isinstance(obj.value, (str, int, float)) else obj.name
    if depth >= max_depth:
        return None
    if isinstance(obj, dict):
        return {str(ser(k, depth + 1, max_depth) if not isinstance(k, str) else k): ser(v, depth + 1, max_depth)
                for k, v in obj.items()}
    if isinstance(obj, (list, tuple, set, frozenset)):
        return [ser(v, depth + 1, max_depth) for v in obj]
    if callable(obj) and not hasattr(obj, "__dict__"):
        return None
    if isinstance(obj, random.Random) or type(obj).__module__.startswith(("mesa_shim", "panda3d", "ursina")):
        return None
    if inspect.isclass(obj) or inspect.isfunction(obj) or inspect.ismethod(obj) or inspect.ismodule(obj):
        return None
    out: dict[str, Any] = {"__type": type(obj).__name__}
    if dataclasses.is_dataclass(obj):
        for f in dataclasses.fields(obj):
            if f.name.startswith("__"):
                continue
            out[f.name] = ser(getattr(obj, f.name, None), depth + 1, max_depth)
    elif hasattr(obj, "__dict__"):
        for k, v in vars(obj).items():
            if k.startswith("__") or callable(v) and not hasattr(v, "__dict__"):
                continue
            out[k] = ser(v, depth + 1, max_depth)
    # public properties (Item subclasses expose id/name/rarity/... as properties)
    for name, attr in inspect.getmembers(type(obj)):
        if isinstance(attr, property) and not name.startswith("_") and name not in out:
            try:
                out[name] = ser(getattr(obj, name), depth + 1, max_depth)
            except Exception:
                pass
    return out


def dump(path: str, data: Any) -> None:
    with open(path, "w", encoding="utf-8") as fh:
        json.dump(data, fh, separators=(",", ":"), ensure_ascii=False)
    print(f"  wrote {os.path.basename(path)} ({os.path.getsize(path) // 1024} KiB)")


# ------------------------------------------------------------------------------------------------ items

def export_items(out: str) -> None:
    from assets.items.catalog import ITEM_CATALOG, get_item, make_inventory_item
    from assets.weapons.base import weapon_from_inventory_item
    from core.item_requirements import get_item_requirements as requirements_for_item

    items: dict[str, Any] = {}
    ids = list(ITEM_CATALOG.keys())
    try:
        from assets.items.cooking_items import cooking_item_catalog

        ids += [k for k in cooking_item_catalog().keys() if k not in ITEM_CATALOG]
    except Exception as exc:
        print("  cooking items unavailable:", exc)
    for iid in ids:
        it = get_item(iid)
        if it is None:
            continue
        entry = ser(it, max_depth=4)
        base = make_inventory_item(iid, rng=random.Random(1))
        entry["inventory"] = ser(base)
        entry["in_catalog"] = iid in ITEM_CATALOG
        entry["vendor_sold"] = bool(getattr(it, "vendor_sold", True))
        entry["vendor_sold_explicit"] = bool(getattr(it, "vendor_sold", False))
        entry["vendor_bundle_size"] = int(getattr(it, "vendor_bundle_size", 50) or 50)
        entry["item_category"] = str(getattr(it, "category", ""))
        entry["charge_regen_seconds"] = float(getattr(it, "charge_regen_seconds", 45.0) or 45.0)
        entry["heal_hp"] = int(getattr(it, "heal_hp", 0) or 0)
        try:
            entry["requirements"] = ser(requirements_for_item(base))
        except Exception:
            entry["requirements"] = None
        try:
            w = weapon_from_inventory_item(base)
            entry["weapon"] = ser(w) if w is not None else None
        except Exception:
            entry["weapon"] = None
        variants = []
        if str(base.rarity) != "common" or base.roll_quality >= 0 or base.affixes:
            seen = set()
            for s in range(48):
                inst = make_inventory_item(iid, rng=random.Random(1000 + s))
                d = ser(inst)
                key = json.dumps(d, sort_keys=True)
                try:
                    d["requirements"] = ser(requirements_for_item(inst))
                except Exception:
                    d["requirements"] = None
                if key not in seen:
                    seen.add(key)
                    variants.append(d)
        entry["variants"] = variants
        items[iid] = entry
    dump(os.path.join(out, "items.json"), items)


# ------------------------------------------------------------------------------------------------ monsters

def export_monsters(out: str) -> None:
    from assets.monsters import MONSTER_TYPES, spawn_monster
    from assets.monsters.base import Aquatic, Beast, Critter, Fiend, Humanoid, Ooze, Undead

    fam = ((Undead, "undead"), (Beast, "beast"), (Humanoid, "humanoid"), (Fiend, "fiend"), (Ooze, "ooze"),
           (Aquatic, "aquatic"), (Critter, "critter"))
    res: dict[str, Any] = {}
    for sid, cls in MONSTER_TYPES.items():
        try:
            m = spawn_monster(species_id=sid, monster_id=f"x_{sid}", x=0.0, z=0.0, y=0.0,
                              temperament="aggressive", facing_deg=0.0, seed=42)
        except Exception as exc:
            print(f"  monster {sid} failed: {exc!r}")
            continue
        d = ser(m, max_depth=4)
        d["class"] = cls.__name__
        d["mro"] = [c.__name__ for c in cls.__mro__]
        d["family_class"] = next((n for c, n in fam if isinstance(m, c)), "")
        attrs = {}
        for a in ("family", "indoor_allowed", "aquatic", "floats", "WATER_WADE_SPEED_MULTIPLIER", "can_cast_magic",
                  "reflects_magic", "has_melee_fallback_weapon", "melee_fallback_range", "melee_fallback_damage",
                  "melee_fallback_cooldown", "never_engages", "native_biomes", "overhead_fx_height", "flee_hp_ratio",
                  "flee_when_alone", "flee_speed_multiplier", "physical_phase_chance", "incorporeal_miss_chance",
                  "is_locked", "species_id", "name", "is_spell_targetable"):
            try:
                attrs[a] = ser(getattr(m, a))
            except Exception:
                pass
        d["attrs"] = attrs
        d["overrides_update_ai"] = "update_ai" in cls.__dict__ or any("update_ai" in c.__dict__ for c in cls.__mro__[1:] if c.__name__ not in ("Monster", "Undead", "Beast", "Humanoid", "Fiend", "Ooze", "Aquatic", "Critter", "ABC", "object"))
        try:
            p = spawn_monster(species_id=sid, monster_id="p", x=0.0, z=0.0, y=0.0, temperament="passive",
                              facing_deg=0.0, seed=42)
            d["temperament_locked"] = p.temperament == m.temperament
        except Exception:
            d["temperament_locked"] = True
        res[sid] = d
    dump(os.path.join(out, "monsters.json"), res)


def export_spells(out: str) -> None:
    from assets.magic import spells as sp

    res = {"spell_catalog": {k: ser(v) for k, v in sp.SPELL_CATALOG.items()},
           "magic_catalog": {k: ser(v) for k, v in sp.MAGIC_CATALOG.items()},
           "ranks": ser(sp.SPELL_RANKS),
           "element_overrides": ser(sp.SPELL_ELEMENT_OVERRIDES),
           "smite_species": sorted(sp.SMITE_TARGET_SPECIES)}
    for name in dir(sp):
        if name.isupper() and name not in res and not name.startswith("_"):
            v = getattr(sp, name)
            if isinstance(v, (int, float, str, tuple, dict, frozenset)):
                res.setdefault("constants", {})[name] = ser(v)
    dump(os.path.join(out, "spells.json"), res)


# ------------------------------------------------------------------------------------------------ professions

def export_professions(out: str) -> None:
    from assets.professions import core as pc, fishing, herbalism, mining

    res: dict[str, Any] = {
        "rarity_labels": ser(pc.RARITY_LABELS), "rarity_rgb": ser(pc.RARITY_RGB), "rarity_xp": ser(pc.RARITY_XP),
        "fish": ser(fishing.FISH_CATALOG), "herbs": ser(herbalism.HERB_CATALOG),
        "minerals": ser(mining.MINERAL_CATALOG), "deposit_types": ser(mining.DEPOSIT_TYPES),
    }
    try:
        from assets.professions import cooking

        res["dishes"] = ser(cooking.DISH_CATALOG)
        res["cooking"] = {k: ser(getattr(cooking, k)) for k in dir(cooking) if k.isupper()}
    except Exception as exc:
        print("  cooking:", exc)
    for mod, key in ((fishing, "fishing_consts"), (herbalism, "herb_consts"), (mining, "mining_consts"), (pc, "core_consts")):
        res[key] = {k: ser(getattr(mod, k)) for k in dir(mod)
                    if k.isupper() and isinstance(getattr(mod, k), (int, float, str, tuple, dict))}
    dump(os.path.join(out, "professions.json"), res)


# ------------------------------------------------------------------------------------------------ world

def export_world(out: str) -> None:
    import numpy as np
    from world import overworld_data as od

    wd = od.WorldData()
    res: dict[str, Any] = {}
    for k in ("bridges", "colliders", "box_colliders", "landmarks", "campfires", "shrine_lights", "ore_deposits",
              "herb_nodes", "overworld_npcs"):
        res[k] = ser(getattr(wd, k), max_depth=5)
    res["monsters"] = [{"species": m.species_id, "id": m.id, "x": m.x, "y": m.y, "z": m.z, "home_x": m.home_x,
                        "home_z": m.home_z, "temperament": m.temperament, "facing": m.facing_deg,
                        "level": getattr(m, "level", 1), "seed": int(getattr(m, "_spawn_seed", 0)),
                        "locked": bool(getattr(m, "was_locked", False) or getattr(m, "is_locked", False)),
                        "trap": ser(getattr(m, "trap", None))}
                       for m in wd.monsters]
    consts = {}
    for k in dir(od):
        if k.isupper():
            v = getattr(od, k)
            if isinstance(v, (int, float, str, tuple, list, dict, frozenset)):
                consts[k] = ser(v, max_depth=5)
    res["constants"] = consts
    res["exit_positions"] = {}
    for fn in ("library_exit_pos", "temple_exit_pos", "fortress_exit_pos", "bell_shrine_exit_pos", "castle_exit_pos"):
        try:
            res["exit_positions"][fn] = ser(getattr(wd, fn)())
        except Exception:
            pass
    dump(os.path.join(out, "world.json"), res)

    # Terrain grids sampled with the real vectorised runtime functions.
    n = 512
    xs = np.linspace(-234.0, 234.0, n, dtype=np.float32)
    X, Z = np.meshgrid(xs, xs)
    H = od.sample_terrain_height(X, Z).astype(np.float32)
    W = od.sample_water_level(X, Z).astype(np.float32)
    nb = 256
    xb = np.linspace(-234.0, 234.0, nb)
    XB, ZB = np.meshgrid(xb, xb)
    weights = np.stack(od.biome_weights(XB, ZB), axis=0)
    B = np.argmax(weights, axis=0).astype(np.uint8)
    with open(os.path.join(out, "terrain.bin"), "wb") as fh:
        fh.write(b"MTER" + struct.pack("<IIff", n, nb, -234.0, 234.0))
        fh.write(H.tobytes())
        fh.write(W.tobytes())
        fh.write(B.tobytes())
    print(f"  wrote terrain.bin ({os.path.getsize(os.path.join(out, 'terrain.bin')) // 1024} KiB)")


def export_interiors(out: str) -> None:
    from world.bell_shrine_data import BellShrineWorldData
    from world.castle_data import CastleWorldData
    from world.fortress_data import FortressWorldData
    from world.library_data import LibraryWorldData
    from world.tavern_data import TavernWorldData
    from world.temple_data import TempleWorldData
    import world.tavern_data as td

    res: dict[str, Any] = {}
    for name, cls in (("tavern", TavernWorldData), ("library", LibraryWorldData), ("temple", TempleWorldData),
                      ("fortress", FortressWorldData), ("bell_shrine", BellShrineWorldData), ("castle", CastleWorldData)):
        d = cls()
        e = ser(d, max_depth=5)
        mod = sys.modules[cls.__module__]
        e["constants"] = {k: ser(getattr(mod, k)) for k in dir(mod)
                          if k.isupper() and isinstance(getattr(mod, k), (int, float, str, tuple, list, dict))}
        try:
            e["camera_bounds"] = ser(d.camera_bounds_for_pos(0.0, 0.0, 0.0)) if hasattr(d, "camera_bounds_for_pos") else None
        except Exception:
            pass
        res[name] = e
    dump(os.path.join(out, "interiors.json"), res)
    _ = td


def export_interior_fields(out: str) -> None:
    """Sample each interior's real sample_ground / resolve_collisions into fields the C++ core bilinearly
    queries: per y-layer (multi-floor tavern) ground height + push-out displacement at player radius 0.36,
    plus camera bounds and exit triggers. Exact at grid points (0.125u), smooth in between."""
    import inspect as _inspect
    import numpy as np
    from world.bell_shrine_data import BellShrineWorldData
    from world.castle_data import CastleWorldData
    from world.fortress_data import FortressWorldData
    from world.library_data import LibraryWorldData
    from world.tavern_data import TavernWorldData
    from world.temple_data import TempleWorldData

    meta: dict[str, Any] = {}
    step = 0.125
    radius = 0.36
    for name, cls in (("tavern", TavernWorldData), ("library", LibraryWorldData), ("temple", TempleWorldData),
                      ("fortress", FortressWorldData), ("bell_shrine", BellShrineWorldData), ("castle", CastleWorldData)):
        d = cls()
        mod = sys.modules[cls.__module__]
        hx = float(getattr(d, "half_x", 0) or next((getattr(mod, k) for k in dir(mod) if k.endswith("_HALF_X")), 12.0))
        hz = float(getattr(d, "half_z", 0) or next((getattr(mod, k) for k in dir(mod) if k.endswith("_HALF_Z")), 12.0))
        hx += 1.0
        hz += 1.0
        nx = int(round(2 * hx / step)) + 1
        nz = int(round(2 * hz / step)) + 1
        three_d = hasattr(d, "sample_ground_3d")
        if three_d:
            f1 = float(getattr(d, "floor1_y", 0.0))
            f2 = float(getattr(d, "floor2_y", 4.0))
            levels = [f1 + (f2 - f1) * k / 5.0 for k in range(6)]
        else:
            levels = [0.0]
        H = np.zeros((len(levels), nz, nx), np.float32)
        DX = np.zeros_like(H)
        DZ = np.zeros_like(H)
        for li, y in enumerate(levels):
            for iz in range(nz):
                z = -hz + iz * step
                for ix in range(nx):
                    x = -hx + ix * step
                    if three_d:
                        gy, _ = d.sample_ground_3d(x, z, y + 0.05)
                        rx, rz = d.resolve_collisions_3d(x, z, y + 0.05)
                    else:
                        gy, _ = d.sample_ground(x, z)
                        rx, rz = d.resolve_collisions(x, z, player_radius=radius)
                    H[li, iz, ix] = gy
                    DX[li, iz, ix] = rx - x
                    DZ[li, iz, ix] = rz - z
        with open(os.path.join(out, f"interior_{name}.bin"), "wb") as fh:
            fh.write(b"MINT" + struct.pack("<IIIff f", nx, nz, len(levels), -hx, -hz, step))
            fh.write(np.array(levels, np.float32).tobytes())
            fh.write(H.tobytes())
            fh.write(DX.tobytes())
            fh.write(DZ.tobytes())
        cams = []
        for y in levels:
            try:
                cams.append(list(d.camera_bounds_for_pos(0.0, y, 0.0)) if hasattr(d, "camera_bounds_for_pos")
                            else list(d.camera_bounds_for_y(y)))
            except Exception:
                cams.append(None)
        consts = {k: ser(getattr(mod, k)) for k in dir(mod) if k.isupper()}
        entry = next((v for k, v in consts.items() if k.endswith("_ENTRY_SPAWN")), [0, 0, 0])
        exitp = next((v for k, v in consts.items() if k.endswith("_EXIT_POS")), [0, 0])
        rad = 2.2
        try:
            ps = _inspect.signature(d.is_near_exit).parameters
            if "radius" in ps and ps["radius"].default is not _inspect.Parameter.empty:
                rad = float(ps["radius"].default)
        except Exception:
            pass
        if name == "tavern":
            rad = 2.35
        meta[name] = {"levels": levels, "camera_bounds": cams, "entry_spawn": entry, "exit_pos": exitp,
                      "exit_radius": rad, "half_x": hx - 1.0, "half_z": hz - 1.0}
        print(f"  interior {name}: {nx}x{nz}x{len(levels)}")
    dump(os.path.join(out, "interior_fields.json"), meta)


def export_npcs(out: str) -> None:
    from assets.npcs import mmo_sim
    from core import dialogue_grammar as dg
    from core import chat_commands as cc

    res: dict[str, Any] = {"wanderers": ser(mmo_sim.WANDERER_ROSTER)}
    res["lines"] = {k: ser(getattr(mmo_sim, k)) for k in dir(mmo_sim)
                    if k.startswith("_") and k.endswith("_LINES") or k in ("_IDLE_LINES", "_PERSONALITY_LINES",
                                                                           "_PAIR_CROSSING_VERBS")}
    res["grammar"] = {"base": ser(dg.BASE_RULES), "roles": ser(dg.ROLE_GRAMMARS)}
    res["grammar_consts"] = {k: ser(getattr(dg, k)) for k in dir(dg)
                             if k.isupper() and isinstance(getattr(dg, k), (tuple, dict, str, int, float))}
    res["emotes"] = ser(cc.EMOTE_REGISTRY)
    try:
        from assets.npcs import townsfolk

        res["townsfolk_consts"] = {k: ser(getattr(townsfolk, k)) for k in dir(townsfolk)
                                   if k.isupper() and isinstance(getattr(townsfolk, k), (tuple, dict, list, str))}
    except Exception as exc:
        print("  townsfolk:", exc)
    dump(os.path.join(out, "npcs.json"), res)


def export_tables(out: str) -> None:
    from core import economy, elements, item_requirements, leveling, market, stats, currency, quests

    def consts(mod: Any) -> dict:
        return {k: ser(getattr(mod, k), max_depth=5) for k in dir(mod)
                if k.isupper() and not k.startswith("_")
                and isinstance(getattr(mod, k), (int, float, str, tuple, list, dict, frozenset))}

    res = {"economy": consts(economy), "elements": consts(elements), "requirements": consts(item_requirements),
           "leveling": consts(leveling), "market": consts(market), "stats": consts(stats),
           "currency": consts(currency), "quests": consts(quests)}
    try:
        res["leveling"]["XP_TABLE"] = [leveling.xp_needed_for_next_level(lv) for lv in range(1, 61)]
    except Exception:
        pass
    dump(os.path.join(out, "tables.json"), res)


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--game", default=os.path.abspath(os.path.join(HERE, "../../../../../../mesa-adventure")))
    ap.add_argument("--out", default=os.path.abspath(os.path.join(HERE, "..", "data", "game")))
    ap.add_argument("--only", default="")
    args = ap.parse_args()
    sys.path.insert(0, HERE)
    sys.path.insert(0, args.game)
    os.chdir(args.game)
    import mesa_shim

    mesa_shim.install()
    mesa_shim.stub_engine_modules()
    mesa_shim.stub_mesh_utils()
    os.makedirs(args.out, exist_ok=True)
    only = set(filter(None, args.only.split(",")))
    for name, fn in (("items", export_items), ("monsters", export_monsters), ("spells", export_spells),
                     ("professions", export_professions), ("world", export_world), ("interiors", export_interiors), ("fields", export_interior_fields),
                     ("npcs", export_npcs), ("tables", export_tables)):
        if not only or name in only:
            print(f"[export] {name}")
            fn(args.out)


if __name__ == "__main__":
    main()
