"""Offline art baker: runs the *real* mesa-adventure procedural scene builders under a headless Ursina
shim and writes every piece of generated geometry to compact binary bundles for the C++/raylib port.

Usage (from anywhere):
    <mesa-adventure>/.venv/Scripts/python.exe tools/bake_art.py [--game <mesa-adventure dir>] [--out data/art]

Outputs (all GL space: x right, y up, z = -ursina_z):
    overworld.msb   terrain_i_j / water_i_j / prop_{lit,unlit,gnd}_gx_gz / static_{lit,unlit}
    zones.msb       <zone>_{lit,unlit} for tavern, library, temple, fortress, bell_shrine, castle
    tomb_<theme>.msb room_<id>_{lit,unlit,gnd}   (fixed seed per theme, see tomb_layouts in rigs.json)
    rigs.msb + rigs.json   animated rigs (monsters, player, townsfolk, wanderers) with named pivots and
                           keyframe clips sampled from the real Python animation code.

MSB format: b"MSBZ" u32 raw_size, then raw-deflate(payload); payload = u32 count, then per mesh:
    u16 name_len, name utf8, u8 kind, u32 vertex_count, vertex_count * (f32 x,y,z, u8 r,g,b,a)
kind: 0 lit, 1 unlit, 2 ground (lit, soft-tonal), 3 water, 4 terrain.
"""

from __future__ import annotations

import argparse
import json
import math
import os
import struct
import sys
import time
import zlib
from typing import Any

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
KIND = {"lit": 0, "unlit": 1, "gnd": 2, "water": 3, "terrain": 4}
TOMB_THEMES = ("sun_tomb", "echoing_caverns", "the_ossuary", "shattered_keep", "smugglers_grotto",
               "astral_realm", "forsaken_chapel", "desecrated_fane")
TOMB_SEED_BASE = 7100
TOMB_SEEDS_PER_THEME = 4


class Bundle:
    def __init__(self) -> None:
        self.meshes: list[tuple[str, int, np.ndarray, np.ndarray]] = []

    def add(self, name: str, kind: int, verts_ursina: np.ndarray, rgba: np.ndarray) -> None:
        if verts_ursina is None or len(verts_ursina) < 3:
            return
        n = (len(verts_ursina) // 3) * 3
        v = np.asarray(verts_ursina[:n], dtype=np.float32).copy()
        v[:, 2] *= -1.0  # Ursina (left-handed, +z fwd) -> GL (right-handed)
        c = np.clip(np.asarray(rgba[:n], dtype=np.float32) * 255.0 + 0.5, 0, 255).astype(np.uint8)
        self.meshes.append((name, kind, v, c))

    def add_packed(self, name: str, kind: int, buf: np.ndarray) -> None:
        if buf is None or len(buf) < 3:
            return
        self.add(name, kind, buf[:, 0:3], buf[:, 6:10])

    def write(self, path: str) -> int:
        parts = [struct.pack("<I", len(self.meshes))]
        for name, kind, v, c in self.meshes:
            nb = name.encode("utf-8")
            rec = np.empty(len(v), dtype=[("p", "<f4", 3), ("c", "u1", 4)])
            rec["p"] = v
            rec["c"] = c
            parts += [struct.pack("<H", len(nb)), nb, struct.pack("<BI", kind, len(v)), rec.tobytes()]
        raw = b"".join(parts)
        co = zlib.compressobj(6, zlib.DEFLATED, -15)
        comp = co.compress(raw) + co.flush()
        with open(path, "wb") as fh:
            fh.write(b"MSBZ" + struct.pack("<I", len(raw)) + comp)
        return sum(len(m[2]) for m in self.meshes)


def collect_entities(obj: Any, out: set, depth: int = 0) -> None:
    """Gather ids of every Entity reachable from an object's attributes (lists, dicts, tuples)."""
    from mesa_shim import Entity

    if depth > 4 or obj is None:
        return
    if isinstance(obj, Entity):
        out.add(id(obj))
        return
    if isinstance(obj, dict):
        for v in obj.values():
            collect_entities(v, out, depth + 1)
    elif isinstance(obj, (list, tuple, set)):
        for v in obj:
            collect_entities(v, out, depth + 1)
    elif hasattr(obj, "__dict__") and not isinstance(obj, type):
        for v in vars(obj).values():
            if isinstance(v, (Entity, list, tuple, dict)):
                collect_entities(v, out, depth + 1)


def add_flat(bundle: Bundle, prefix: str, root: Any, skip: set, ground_ids: set | None = None) -> None:
    import geom

    res = geom.flatten(root, include_root=True, skip=skip | (ground_ids or set()), relative=False, split_unlit=True)
    bundle.add(f"{prefix}_lit", KIND["lit"], *res[False])
    bundle.add(f"{prefix}_unlit", KIND["unlit"], *res[True])
    if ground_ids:
        from mesa_shim import ALL_ENTITIES

        by_id = {id(e): e for e in ALL_ENTITIES}
        vs, cs = [], []
        for gid in ground_ids:
            g = by_id.get(gid)
            if g is None:
                continue
            V, C = geom.flatten(g, include_root=True, skip=skip, relative=False)
            if len(V):
                vs.append(V)
                cs.append(C)
        if vs:
            bundle.add(f"{prefix}_gnd", KIND["gnd"], np.concatenate(vs), np.concatenate(cs))


# --------------------------------------------------------------------------------------------- overworld

def bake_overworld(out_dir: str) -> dict:
    import world.overworld_scene as osc
    from world.overworld_data import WorldData

    t0 = time.time()
    wd = WorldData()
    ws = osc.WorldScene(wd)
    b = Bundle()

    for key, (cx, cz, path, n_lit, n_unlit, n_ground) in ws._prop_chunk_meta.items():
        with open(path, "rb") as fh:
            arr = np.frombuffer(zlib.decompress(fh.read()), dtype=np.float32).reshape(-1, 10)
        off = 0
        for tag, n in (("lit", n_lit), ("unlit", n_unlit), ("gnd", n_ground)):
            if n:
                b.add_packed(f"prop_{tag}_{key[0]}_{key[1]}", KIND[tag], arr[off:off + n])
            off += n

    div = int(round(468.0 / osc._TERRAIN_GRID_SPAN))
    for cz_i in range(div):
        for cx_i in range(div):
            ent, _, _ = ws._build_single_terrain_chunk(cx_i, cz_i)
            b.add_packed(f"terrain_{cx_i}_{cz_i}", KIND["terrain"], ent.model.buf)
            res = ws._build_single_water_chunk(cx_i, cz_i)
            if res is not None:
                b.add_packed(f"water_{cx_i}_{cz_i}", KIND["water"], res[0].model.buf)

    # Everything else under the scene root that is static: landmarks, campfires, fountains, portals ...
    skip: set = set()
    for _, (root, _, _) in ws._loaded_prop_chunks.items():
        skip.add(id(root))
    for d in (ws._terrain_chunks, ws._water_chunks):
        for ent, _, _ in d.values():
            skip.add(id(ent))
    for vis in list(ws._herb_visuals) + list(ws._ore_visuals) + list(ws._overworld_npc_visuals):
        skip.add(id(vis.root))
    for attr in ("_snow_root", "_clouds", "_snowflakes"):
        collect_entities(getattr(ws, attr, None), skip)
    add_flat(b, "static", ws.root, skip)
    n = b.write(os.path.join(out_dir, "overworld.msb"))
    print(f"[overworld] {len(b.meshes)} meshes, {n} verts in {time.time() - t0:.1f}s")
    clouds = []
    for piv, speed, *_ in getattr(ws, "_clouds", []):
        clouds.append({"x": piv.x, "y": piv.y, "z": piv.z, "sx": piv.scale_x, "sz": piv.scale_z, "speed": speed})
    return {"clouds": clouds}


# --------------------------------------------------------------------------------------------- interiors

def bake_zones(out_dir: str) -> None:
    from world.bell_shrine_scene import BellShrineScene
    from world.castle_scene import CastleScene
    from world.fortress_scene import FortressScene
    from world.library_scene import LibraryScene
    from world.tavern_scene import TavernScene
    from world.temple_scene import TempleScene
    from world.bell_shrine_data import BellShrineWorldData
    from world.castle_data import CastleWorldData
    from world.fortress_data import FortressWorldData
    from world.library_data import LibraryWorldData
    from world.tavern_data import TavernWorldData
    from world.temple_data import TempleWorldData

    b = Bundle()
    for name, scene_cls, data_cls in (
        ("tavern", TavernScene, TavernWorldData),
        ("library", LibraryScene, LibraryWorldData),
        ("temple", TempleScene, TempleWorldData),
        ("fortress", FortressScene, FortressWorldData),
        ("bell_shrine", BellShrineScene, BellShrineWorldData),
        ("castle", CastleScene, CastleWorldData),
    ):
        t0 = time.time()
        try:
            sc = scene_cls(data_cls())
        except Exception as exc:  # keep going: a single zone failing should not kill the bake
            print(f"[zones] {name} FAILED: {exc!r}")
            continue
        skip: set = set()
        for attr, val in vars(sc).items():
            if any(k in attr for k in ("npc", "visual", "_vis", "bubble", "plate", "ui")):
                collect_entities(val, skip)
        root = sc.root
        root.__dict__["enabled"] = True
        add_flat(b, name, root, skip)
        print(f"[zones] {name} in {time.time() - t0:.1f}s")
    n = b.write(os.path.join(out_dir, "zones.msb"))
    print(f"[zones] {len(b.meshes)} meshes, {n} verts")


# --------------------------------------------------------------------------------------------- tomb rooms

def bake_tombs(out_dir: str) -> dict:
    import world.tomb_scene as ts
    from world.tomb_dungeon import TombDungeon

    layouts: dict = {}
    captured: dict = {}
    orig = ts._batch_room_bucket

    def capture(bucket, emissive=False, lit_shader=None):
        captured.setdefault("buckets", []).append((bucket, emissive, lit_shader is not None))
        return orig(bucket, emissive=emissive, lit_shader=lit_shader) if False else None

    ts._batch_room_bucket = capture
    try:
        for ti, theme in enumerate(TOMB_THEMES):
          layouts[theme] = []
          for k in range(TOMB_SEEDS_PER_THEME):
            t0 = time.time()
            seed = TOMB_SEED_BASE + ti * 100 + k
            dungeon = TombDungeon.generate(25, seed=seed, theme=theme)
            scene = ts.TombScene(dungeon, load_initial=False)
            b = Bundle()
            rooms = []
            for rm in dungeon.rooms:
                captured.clear()
                scene.load_room(rm.room_id)
                skip: set = set()
                collect_entities(scene._door_barriers, skip)
                for ov in scene._ore_visuals:
                    skip.add(id(ov.root))
                for bucket, emissive, ground in captured.get("buckets", []):
                    import geom

                    V, C = geom.flatten(bucket, include_root=True, skip=skip, relative=False)
                    tag = "unlit" if emissive else ("gnd" if ground else "lit")
                    b.add(f"room_{rm.room_id}_{tag}", KIND[tag], V, C)
                # extra dynamic-but-static bits (flames, portal rings) outside the buckets
                bucket_ids = {id(bk) for bk, _, _ in captured.get("buckets", [])}
                add_flat(b, f"room_{rm.room_id}_fx", scene._room_root, skip | bucket_ids)
                rooms.append(_room_layout(rm))
            b.write(os.path.join(out_dir, f"tomb_{theme}_{k}.msb"))
            layouts[theme].append({"seed": seed, "file": f"tomb_{theme}_{k}.msb", "rooms": rooms})
            print(f"[tomb] {theme} seed={seed}: {len(b.meshes)} meshes in {time.time() - t0:.1f}s")
    finally:
        ts._batch_room_bucket = orig
    return layouts


def _room_layout(rm: Any) -> dict:
    return {
        "id": rm.room_id, "gx": rm.grid_x, "gz": rm.grid_z, "name": rm.name, "archetype": rm.archetype,
        "depth": rm.depth, "hx": rm.half_x, "hz": rm.half_z, "ceil": rm.ceil_y,
        "doors": {k: int(v) for k, v in rm.doors.items()},
        "pillars": [list(p) for p in rm.pillar_coords], "braziers": [list(p) for p in rm.brazier_coords],
        "rubble": [list(p) for p in rm.rubble_coords], "center": rm.center_feature, "puzzle": rm.puzzle_slot,
        "portal": list(rm.return_portal_pos) if rm.return_portal_pos else None,
        "ores": [{"type": d.deposit_type, "x": d.x, "y": d.y, "z": d.z, "scale": d.scale, "rot": d.rot_deg}
                 for d in rm.ore_deposits],
        "monsters": [{"species": m.species_id, "id": m.id, "x": m.home_x, "z": m.home_z, "y": m.y,
                      "temperament": m.temperament, "facing": m.facing_deg,
                      "locked": bool(getattr(m, "was_locked", False))} for m in rm.monsters],
    }


# --------------------------------------------------------------------------------------------- rigs

def _named_nodes(vis: Any, root: Any) -> list[tuple[str, Any]]:
    from mesa_shim import Entity

    def is_desc(e: Any) -> bool:
        p = e
        while isinstance(p, Entity):
            if p is root:
                return True
            p = p.parent
        return False

    found: list[tuple[str, Any]] = []
    seen = {id(root)}
    for attr, val in vars(vis).items():
        if attr in ("root", "shadow", "monster", "npc") or attr.startswith("hp_") or "label" in attr or "bubble" in attr:
            continue
        cands: list[tuple[str, Any]] = []
        if isinstance(val, Entity):
            cands = [(attr, val)]
        elif isinstance(val, (list, tuple)):
            for i, v in enumerate(val):
                if isinstance(v, Entity):
                    cands.append((f"{attr}[{i}]", v))
                elif isinstance(v, (list, tuple)) and v and isinstance(v[0], Entity):
                    cands.append((f"{attr}[{i}]", v[0]))
        for nm, e in cands:
            if id(e) not in seen and is_desc(e):
                seen.add(id(e))
                found.append((nm, e))
    return found


class RigWriter:
    def __init__(self) -> None:
        self.bundle = Bundle()
        self.rigs: dict[str, dict] = {}

    @staticmethod
    def _sample(nodes: list, samplers: dict) -> dict:
        clips: dict[str, list] = {}
        for clip, fn in samplers.items():
            frames = []
            for _ in fn():
                frames.append([[round(float(v), 4) for v in (*e._position, *e._rotation, *e._scale)]
                               for _, e in nodes[1:]])
            clips[clip] = frames
        return clips

    def capture(self, rig_id: str, vis: Any, root: Any, samplers: dict, bind: Any = None) -> None:
        import geom
        from mesa_shim import Entity, world_matrix

        named = _named_nodes(vis, root)
        # Pass 1: find which named pivots the real animation code actually moves; keep those + ancestors.
        bind_trs = [[round(float(v), 4) for v in (*e._position, *e._rotation, *e._scale)] for _, e in named]
        probe = self._sample([("root", root)] + named, samplers) if samplers else {}
        if bind is not None:
            bind()
        moving = set()
        for frames in probe.values():
            for fr in frames:
                for j, trs in enumerate(fr):
                    if any(abs(a - b) > 1e-3 for a, b in zip(trs, bind_trs[j])):
                        moving.add(j)
        keep_ids = set()
        named_ids = {id(e): j for j, (_, e) in enumerate(named)}
        for j in moving:
            e = named[j][1]
            while isinstance(e, Entity) and e is not root:
                if id(e) in named_ids:
                    keep_ids.add(id(e))
                e = e.parent
        nodes = [("root", root)] + [(nm, e) for nm, e in named if id(e) in keep_ids]
        ids = {id(e): i for i, (_, e) in enumerate(nodes)}
        out_nodes = []
        for i, (nm, e) in enumerate(nodes):
            parent_idx = -1
            if i > 0:
                p = e.parent
                while isinstance(p, Entity) and id(p) not in ids:
                    p = p.parent
                parent_idx = ids.get(id(p), 0) if isinstance(p, Entity) else 0
                P = world_matrix(nodes[parent_idx][1])
                Q = world_matrix(e.parent) if isinstance(e.parent, Entity) else np.eye(4)
                offset = (np.linalg.inv(P) @ Q)[:3, :].reshape(-1).tolist()
            else:
                offset = np.eye(4)[:3, :].reshape(-1).tolist()
            skip = {id(o) for j, (_, o) in enumerate(nodes) if j != i}
            res = geom.flatten(e, include_root=True, skip=skip, split_unlit=True)
            meshes = []
            for unlit in (False, True):
                V, C = res[unlit]
                if len(V):
                    mname = f"{rig_id}:{i}:{'u' if unlit else 'l'}"
                    self.bundle.add(mname, KIND["unlit" if unlit else "lit"], V, C)
                    meshes.append(mname)
            out_nodes.append({
                "name": nm, "parent": parent_idx, "offset": [round(x, 6) for x in offset],
                "pos": list(map(float, e._position)), "rot": list(map(float, e._rotation)),
                "scale": list(map(float, e._scale)), "meshes": meshes,
            })
        clips = self._sample(nodes, samplers) if samplers else {}
        if bind is not None:
            bind()
        self.rigs[rig_id] = {"nodes": out_nodes, "clips": clips}


def _monster_samplers(vis: Any, m: Any) -> dict:
    def upd(t: float = 0.0) -> None:
        try:
            vis.update(t, m.x + 3.0, m.z + 3.0, show_ui=False)
        except Exception:
            pass

    def put(k: str, v: Any) -> None:
        try:
            setattr(m, k, v)
        except Exception:
            pass

    def reset() -> None:
        put("hp", max(1, int(getattr(m, "max_hp", 1))))
        for k, v in (("removed", False), ("walk_phase", 0.0), ("speed_ratio", 0.0), ("attack_swing_timer", 0.0),
                     ("cast_anim_timer", 0.0), ("hit_flash_timer", 0.0), ("death_timer", 0.0),
                     ("buff_cast_anim_timer", 0.0), ("enrage_timer", 0.0)):
            put(k, v)

    def idle():
        reset()
        for i in range(16):
            upd(i * (2 * math.pi / 1.6) / 16)
            yield i

    def walk():
        reset()
        put("speed_ratio", 1.0)
        for i in range(16):
            put("walk_phase", i * 2 * math.pi / 16)
            upd(0.0)
            yield i

    def attack():
        reset()
        for i in range(9):
            put("attack_swing_timer", max(1e-4, 0.32 * (1.0 - i / 8)))
            upd(0.0)
            yield i

    def cast():
        reset()
        put("cast_anim_timer", 0.5)
        for i in range(8):
            upd(i * 0.449 / 8)
            yield i

    def ko():
        reset()
        put("hp", 0)
        for i in range(7):
            put("death_timer", 0.42 * i / 6)
            upd(0.0)
            yield i

    return {"idle": idle, "walk": walk, "attack": attack, "cast": cast, "ko": ko}


def bake_rigs(out_dir: str) -> None:
    from mesa_shim import Entity
    from assets.monsters.visuals import MONSTER_VISUAL_BUILDERS
    from assets.monsters import spawn_monster

    rw = RigWriter()
    world_root, ui_root = Entity(), Entity()
    ok = 0
    for species, cls in MONSTER_VISUAL_BUILDERS.items():
        try:
            m = spawn_monster(species_id=species, monster_id=f"rig_{species}", x=0.0, z=0.0, y=0.0,
                              temperament="aggressive", facing_deg=0.0, seed=42)
        except Exception as exc:
            print(f"[rigs] spawn {species} failed: {exc!r}")
            continue
        try:
            vis = cls(m, world_root, ui_root)
        except Exception as exc:
            print(f"[rigs] visual {species} failed: {exc!r}")
            continue
        root = getattr(vis, "root", None)
        if root is None:
            continue
        samplers = _monster_samplers(vis, m)
        # capture bind pose from idle t=0 first (some visuals settle on first update)
        try:
            vis.update(0.0, 3.0, 3.0, show_ui=False)
        except Exception:
            pass
        root.position = (0, 0, 0)
        root.rotation = (0, 0, 0)
        rw.capture(f"monster:{species}", vis, root, samplers, bind=lambda s=samplers: next(iter(s["idle"]())))
        ok += 1
    print(f"[rigs] monsters: {ok}/{len(MONSTER_VISUAL_BUILDERS)}")

    _bake_player_rig(rw)
    _bake_npc_rigs(rw, world_root, ui_root)
    _bake_node_models(rw)
    _bake_held_gear(rw)
    _bake_specimens(rw)
    n = rw.bundle.write(os.path.join(out_dir, "rigs.msb"))
    with open(os.path.join(out_dir, "rigs.json"), "w", encoding="utf-8") as fh:
        json.dump(rw.rigs, fh, separators=(",", ":"))
    print(f"[rigs] {len(rw.rigs)} rigs, {len(rw.bundle.meshes)} meshes, {n} verts")


def _bake_player_rig(rw: RigWriter) -> None:
    from core.player import ExplorerController
    from world.overworld_data import WorldData

    try:
        p = ExplorerController(WorldData())
    except Exception as exc:
        print(f"[rigs] player failed: {exc!r}")
        return
    root = p.root if hasattr(p, "root") else getattr(p, "entity", None)
    if root is None:
        print("[rigs] player: no root")
        return
    root.position = (0, 0, 0)
    root.rotation = (0, 0, 0)

    def walk():
        for i in range(16):
            try:
                p.walk_phase = i * 2 * math.pi / 16
                p.speed_ratio = 1.0
                p._sync_transforms()
                root.position = (0, 0, 0)
                root.rotation = (0, 0, 0)
            except Exception:
                pass
            yield i

    def idle():
        try:
            p.speed_ratio = 0.0
            p.walk_phase = 0.0
            p._sync_transforms()
            root.position = (0, 0, 0)
            root.rotation = (0, 0, 0)
        except Exception:
            pass
        yield 0

    rw.capture("player", p, root, {"idle": idle, "walk": walk}, bind=lambda: next(idle()))
    print("[rigs] player ok")


def _bake_npc_rigs(rw: RigWriter, world_root: Any, ui_root: Any) -> None:
    from world.overworld_data import WorldData
    from assets.npcs.townsfolk_visual import TownsfolkVisual

    wd = WorldData()
    n = 0
    for npc in getattr(wd, "overworld_npcs", ()):
        try:
            vis = TownsfolkVisual(npc, world_root, ui_root)
        except Exception as exc:
            print(f"[rigs] townsfolk {getattr(npc, 'npc_id', '?')} failed: {exc!r}")
            continue
        vis.root.position = (0, 0, 0)
        vis.root.rotation = (0, 0, 0)
        rid = f"townsfolk:{getattr(npc, 'npc_id', getattr(npc, 'id', n))}"
        rw.capture(rid, vis, vis.root, {})
        n += 1
    print(f"[rigs] townsfolk: {n}")
    try:
        from assets.npcs.mmo_sim import SimulatedPlayer, WANDERER_ROSTER
        from assets.npcs.mmo_visuals import WandererVisual

        nw = 0
        for i, prof in enumerate(WANDERER_ROSTER):
            sp = SimulatedPlayer(profile=prof, x=0.0, y=0.0, z=0.0)
            vis = WandererVisual(sp, world_root, ui_root)

            def upd(t: float = 0.0, vis=vis) -> None:
                try:
                    vis.update(t, t, False)
                except Exception:
                    pass
                vis.root.position = (0, 0, 0)
                vis.root.rotation = (0, 0, 0)

            def walk(sp=sp, upd=upd):
                sp.state, sp.speed_ratio = "roam", 1.0
                for k in range(16):
                    sp.walk_phase = k * 2 * math.pi / 16
                    upd()
                    yield k

            def idle(sp=sp, upd=upd):
                sp.state, sp.speed_ratio, sp.walk_phase = "idle", 0.0, 0.0
                upd()
                yield 0

            upd()
            rw.capture(f"wanderer:{prof.handle}", vis, vis.root, {"walk": walk, "idle": idle})
            nw += 1
        print(f"[rigs] wanderers: {nw}")
    except Exception as exc:
        import traceback

        traceback.print_exc()
        print(f"[rigs] wanderers skipped: {exc!r}")


def _bake_specimens(rw: RigWriter) -> None:
    """Catch Book studio specimens (ui/catch_book.py `_rebuild_3d_specimen`) as single-node rigs.

    `spec:<tab>:<id>` (discovered), `...@shiny` (shiny / pristine / masterwork) and `...@sil` (undiscovered
    silhouette), built at scale 1 in root-local space; the C++ catch book applies the per-tab scale/offset and the
    board sway (sin(t*0.65)*24 deg + manual spin) like the original.
    """
    from mesa_shim import Entity
    import geom

    try:
        from assets.professions.fishing import FISH_CATALOG
        from assets.professions.fishing_visuals import create_fish_entity
        from assets.professions.mining import MINERAL_CATALOG
        from assets.professions.mining_visuals import create_mineral_entity
        from assets.professions.herbalism import HERB_CATALOG
        from assets.professions.herbalism_visuals import create_herb_entity
        from assets.professions.cooking import DISH_CATALOG
        from assets.professions.cooking_visuals import create_dish_entity
    except Exception as exc:
        print(f"[rigs] specimens: import failed {exc!r}")
        return
    tabs = (("fishing", FISH_CATALOG, create_fish_entity), ("mining", MINERAL_CATALOG, create_mineral_entity),
            ("herbalism", HERB_CATALOG, create_herb_entity), ("cooking", DISH_CATALOG, create_dish_entity))
    n = 0
    for tab, cat, fn in tabs:
        for entry in cat:
            for suffix, shiny, sil in (("", False, False), ("@shiny", True, False), ("@sil", False, True)):
                tag = f"spec:{tab}:{entry.id}{suffix}"
                try:
                    holder = Entity()
                    res = fn(entry, parent=holder, scale=1.0, is_shiny=shiny, silhouette=sil)
                    root = res[0] if isinstance(res, tuple) else res
                    root.position = (0, 0, 0)
                    root.rotation = (0, 0, 0)
                    root.scale = (1, 1, 1)
                    V, C = geom.flatten(root)
                    rw.bundle.add(tag, KIND["lit"], V, C)
                    rw.rigs[tag] = {"nodes": [{"name": "root", "parent": -1, "offset": [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0],
                                               "pos": [0, 0, 0], "rot": [0, 0, 0], "scale": [1, 1, 1], "meshes": [tag]}],
                                    "clips": {}}
                    n += 1
                except Exception as exc:
                    print(f"[rigs] specimen {tag} failed: {exc!r}")
    print(f"[rigs] specimens: {n}")


def _bake_held_gear(rw: RigWriter) -> None:
    """Held weapon / shield models (assets.monsters.visuals.equipment) as single-node rigs.

    `weapon:<item_id>` is built along +Z under its root exactly like CombatVisuals.sword_pivot's model root;
    `shield:<item_id>` like the off-hand shield pivot. The C++ renderer places them with the same per-frame
    pivot transforms as assets/combat/visuals.py `_update_third_person_sword`.
    """
    from mesa_shim import Entity
    from assets.monsters.visuals.equipment import build_held_shield_parts, build_held_weapon_parts
    import geom

    try:
        from assets.items import ITEM_CATALOG
    except Exception as exc:
        print(f"[rigs] held gear: catalog import failed {exc!r}")
        return
    nw = ns = 0
    for iid, it in ITEM_CATALOG.items():
        cat = str(getattr(it, "category", "")).lower()
        sub = str(getattr(it, "subtype", "")).lower()
        try:
            if cat == "weapon":
                root = Entity()
                build_held_weapon_parts(root, iid)
                tag = f"weapon:{iid}"
                nw += 1
            elif cat == "shield" or (cat == "armor" and sub == "shield"):
                root = Entity()
                build_held_shield_parts(root, iid)
                tag = f"shield:{iid}"
                ns += 1
            else:
                continue
            V, C = geom.flatten(root)
            rw.bundle.add(tag, KIND["lit"], V, C)
            rw.rigs[tag] = {"nodes": [{"name": "root", "parent": -1, "offset": [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0],
                                       "pos": [0, 0, 0], "rot": [0, 0, 0], "scale": [1, 1, 1], "meshes": [tag]}],
                            "clips": {}}
        except Exception as exc:
            print(f"[rigs] held gear {iid} failed: {exc!r}")
    print(f"[rigs] held gear: {nw} weapons, {ns} shields")


def _bake_node_models(rw: RigWriter) -> None:
    """Herb & ore gathering nodes as single-node rigs keyed by species / deposit type."""
    from mesa_shim import Entity
    from assets.professions.herbalism_visuals import _shared_herb_node_mesh
    from assets.professions.mining_visuals import _shared_ore_meshes
    from assets.professions import herbalism, mining
    import geom

    specs = herbalism.HERB_CATALOG
    n = 0
    for spec in specs:
        try:
            tpl = _shared_herb_node_mesh(spec)
            e = Entity()
            tpl.instanceTo(e)
            V, C = geom.flatten(e)
            sid = getattr(spec, "herb_id", getattr(spec, "id", f"h{n}"))
            mesh = f"herb:{sid}"
            rw.bundle.add(mesh, KIND["unlit" if spec.rarity == "mythic" else "lit"], V, C)
            rw.rigs[mesh] = {"nodes": [{"name": "root", "parent": -1, "offset": [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0],
                                        "pos": [0, 0, 0], "rot": [0, 0, 0], "scale": [1, 1, 1], "meshes": [mesh]}],
                             "clips": {}}
            n += 1
        except Exception as exc:
            print(f"[rigs] herb failed: {exc!r}")
    deps = getattr(mining, "DEPOSIT_TYPES", {})
    for dtype, info in deps.items():
        try:
            rock, vein = _shared_ore_meshes(dtype)
            meshes = []
            for tag, tpl, unlit, col in (("rock", rock, False, None), ("vein", vein, bool(info.emissive_vein), info.vein_rgb)):
                e = Entity()
                tpl.instanceTo(e)
                if col is not None:
                    e.color = tuple(c / 255.0 for c in col) + (1.0,)
                V, C = geom.flatten(e)
                mesh = f"ore:{dtype}:{tag}"
                rw.bundle.add(mesh, KIND["unlit" if unlit else "lit"], V, C)
                meshes.append(mesh)
            rw.rigs[f"ore:{dtype}"] = {"nodes": [{"name": "root", "parent": -1,
                                                  "offset": [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0],
                                                  "pos": [0, 0, 0], "rot": [0, 0, 0], "scale": [1, 1, 1],
                                                  "meshes": meshes}], "clips": {}}
            n += 1
        except Exception as exc:
            print(f"[rigs] ore {dtype} failed: {exc!r}")
    print(f"[rigs] gather nodes: {n}")


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--game", default=os.path.abspath(os.path.join(HERE, "../../../../../../mesa-adventure")))
    ap.add_argument("--out", default=os.path.abspath(os.path.join(HERE, "..", "data", "art")))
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
    meta: dict = {}
    if not only or "overworld" in only:
        meta.update(bake_overworld(args.out))
    if not only or "zones" in only:
        bake_zones(args.out)
    if not only or "tombs" in only:
        meta["tomb_layouts"] = bake_tombs(args.out)
    if not only or "rigs" in only:
        bake_rigs(args.out)
    if meta:
        mp = os.path.join(args.out, "art_meta.json")
        old = {}
        if os.path.exists(mp):
            with open(mp, encoding="utf-8") as fh:
                old = json.load(fh)
        old.update(meta)
        with open(mp, "w", encoding="utf-8") as fh:
            json.dump(old, fh, separators=(",", ":"))
    import geom

    if geom.UNKNOWN_MODELS:
        print("[bake] unknown model names (rendered as cubes):", dict(geom.UNKNOWN_MODELS.most_common(20)))


if __name__ == "__main__":
    main()
