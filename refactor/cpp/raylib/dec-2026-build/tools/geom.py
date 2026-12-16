"""Triangle geometry for the headless Ursina shim.

Turns every model an Entity can carry (built-in primitive names, primitive classes, explicit Mesh
payloads, packed float32 GeomNode buffers and previously combined meshes) into a flat triangle list in
the entity's *local Ursina space* (left-handed, +z forward). `flatten()` walks an Entity subtree and
returns world-or-root-relative triangles exactly the way Ursina's `Entity.combine()` would, so the game's
own chunk baker (`world.mesh_utils.extract_bucket_packed_buffer`) runs unmodified on top of it.
"""

from __future__ import annotations

import math
from collections import Counter
from typing import Any

import numpy as np

UNKNOWN_MODELS: Counter = Counter()


def _cube() -> np.ndarray:
    h = 0.5
    c = [(-h, -h, -h), (h, -h, -h), (h, h, -h), (-h, h, -h), (-h, -h, h), (h, -h, h), (h, h, h), (-h, h, h)]
    faces = [(0, 3, 2, 1), (4, 5, 6, 7), (0, 4, 7, 3), (1, 2, 6, 5), (3, 7, 6, 2), (0, 1, 5, 4)]
    out = []
    for a, b, cc, d in faces:
        out += [c[a], c[b], c[cc], c[a], c[cc], c[d]]
    return np.array(out, dtype=np.float32)


def _sphere(seg: int = 10, rings: int = 7, r: float = 0.5) -> np.ndarray:
    out = []
    for i in range(rings):
        t0, t1 = math.pi * i / rings, math.pi * (i + 1) / rings
        for j in range(seg):
            p0, p1 = 2 * math.pi * j / seg, 2 * math.pi * (j + 1) / seg

            def v(t: float, p: float) -> tuple[float, float, float]:
                return (r * math.sin(t) * math.cos(p), r * math.cos(t), r * math.sin(t) * math.sin(p))

            a, b, c, d = v(t0, p0), v(t0, p1), v(t1, p1), v(t1, p0)
            if i > 0:
                out += [a, b, c]
            if i < rings - 1:
                out += [a, c, d]
    return np.array(out, dtype=np.float32)


def _orient(pts: np.ndarray, direction: Any) -> np.ndarray:
    try:
        d = np.array([float(direction[0]), float(direction[1]), float(direction[2])])
    except Exception:
        return pts
    n = np.linalg.norm(d)
    if n < 1e-9:
        return pts
    d = d / n
    up = np.array([0.0, 1.0, 0.0])
    if np.allclose(d, up):
        return pts
    if np.allclose(d, -up):
        return pts * np.array([1.0, -1.0, -1.0], dtype=np.float32)
    axis = np.cross(up, d)
    s = np.linalg.norm(axis)
    axis = axis / s
    c = float(np.dot(up, d))
    K = np.array([[0, -axis[2], axis[1]], [axis[2], 0, -axis[0]], [-axis[1], axis[0], 0]])
    R = np.eye(3) + K * s + K @ K * (1 - c)
    return (pts @ R.T).astype(np.float32)


def _cylinder(res: int = 8, radius: float = 0.5, start: float = 0.0, height: float = 1.0, direction: Any = (0, 1, 0)) -> np.ndarray:
    out = []
    y0, y1 = start, start + height
    for j in range(res):
        a0, a1 = 2 * math.pi * j / res, 2 * math.pi * (j + 1) / res
        p0 = (radius * math.cos(a0), radius * math.sin(a0))
        p1 = (radius * math.cos(a1), radius * math.sin(a1))
        b0, b1 = (p0[0], y0, p0[1]), (p1[0], y0, p1[1])
        t0, t1 = (p0[0], y1, p0[1]), (p1[0], y1, p1[1])
        out += [b0, t1, b1, b0, t0, t1]
        out += [(0, y1, 0), t0, t1, (0, y0, 0), b1, b0]
    return _orient(np.array(out, dtype=np.float32), direction)


def _cone(res: int = 4, radius: float = 0.5, height: float = 1.0, direction: Any = (0, 1, 0), add_bottom: bool = True) -> np.ndarray:
    out = []
    for j in range(res):
        a0, a1 = 2 * math.pi * j / res, 2 * math.pi * (j + 1) / res
        b0 = (radius * math.cos(a0), 0.0, radius * math.sin(a0))
        b1 = (radius * math.cos(a1), 0.0, radius * math.sin(a1))
        out += [b0, (0.0, height, 0.0), b1]
        if add_bottom:
            out += [(0.0, 0.0, 0.0), b1, b0]
    return _orient(np.array(out, dtype=np.float32), direction)


def _circle(res: int = 16, radius: float = 0.5) -> np.ndarray:
    out = []
    for j in range(res):
        a0, a1 = 2 * math.pi * j / res, 2 * math.pi * (j + 1) / res
        out += [(0, 0, 0), (radius * math.cos(a1), radius * math.sin(a1), 0), (radius * math.cos(a0), radius * math.sin(a0), 0)]
    return np.array(out, dtype=np.float32)


def _quad() -> np.ndarray:
    h = 0.5
    return np.array([(-h, -h, 0), (-h, h, 0), (h, h, 0), (-h, -h, 0), (h, h, 0), (h, -h, 0)], dtype=np.float32)


def _plane() -> np.ndarray:
    h = 0.5
    return np.array([(-h, 0, -h), (-h, 0, h), (h, 0, h), (-h, 0, -h), (h, 0, h), (h, 0, -h)], dtype=np.float32)


def _diamond() -> np.ndarray:
    top, bot = (0, 0.5, 0), (0, -0.5, 0)
    ring = [(0.5, 0, 0), (0, 0, 0.5), (-0.5, 0, 0), (0, 0, -0.5)]
    out = []
    for i in range(4):
        a, b = ring[i], ring[(i + 1) % 4]
        out += [a, top, b, b, bot, a]
    return np.array(out, dtype=np.float32)


_STATIC = {
    "cube": _cube(),
    "sphere": _sphere(),
    "icosphere": _sphere(8, 6),
    "quad": _quad(),
    "plane": _plane(),
    "circle": _circle(),
    "diamond": _diamond(),
}
_SKIP = {"wireframe_cube", "wireframe_quad", "line", "sky_dome", "sky_default", "arrow"}


def _kw(obj: Any, name: str, default: Any, pos: int) -> Any:
    if name in obj.kwargs:
        return obj.kwargs[name]
    if len(obj.args) > pos:
        return obj.args[pos]
    return default


def model_triangles(model: Any) -> tuple[np.ndarray | None, np.ndarray | None]:
    """Return (verts (N,3) float32 in local Ursina space, per-vertex rgba (N,4) or None)."""
    from mesa_shim import Mesh, PackedMesh, _PrimMesh  # local import (shim imports this module)

    if model is None:
        return None, None
    if isinstance(model, str):
        key = model.lower().replace(".obj", "").replace(".ursinamesh", "")
        if key in _SKIP:
            return None, None
        if key not in _STATIC:
            UNKNOWN_MODELS[key] += 1
            key = "cube"
        return _STATIC[key], None
    if isinstance(model, PackedMesh):
        if model.buf is None or len(model.buf) < 3:
            return None, None
        n = (len(model.buf) // 3) * 3
        return model.buf[:n, 0:3].copy(), model.buf[:n, 6:10].copy()
    if isinstance(model, _PrimMesh):
        k = model.kind
        try:
            if k == "cylinder":
                return _cylinder(int(_kw(model, "resolution", 8, 0)), float(_kw(model, "radius", 0.5, 1)),
                                 float(_kw(model, "start", 0.0, 2)), float(_kw(model, "height", 1.0, 3)),
                                 _kw(model, "direction", (0, 1, 0), 4)), None
            if k == "cone":
                return _cone(int(_kw(model, "resolution", 4, 0)), float(_kw(model, "radius", 0.5, 1)),
                             float(_kw(model, "height", 1.0, 2)), _kw(model, "direction", (0, 1, 0), 3),
                             bool(_kw(model, "add_bottom", True, 4))), None
            if k == "circle":
                return _circle(int(_kw(model, "resolution", 16, 0)), float(_kw(model, "radius", 0.5, 1))), None
        except (TypeError, ValueError):
            pass
        return (_plane() if k == "plane" else _quad() if k == "quad" else _cube()), None
    if isinstance(model, Mesh):
        if model.mode not in ("triangle", None, "ngon"):
            return None, None
        verts = model.vertices
        if not verts:
            return None, None
        try:
            V = np.array([(float(v[0]), float(v[1]), float(v[2])) for v in verts], dtype=np.float32)
        except Exception:
            return None, None
        cols = None
        if model.colors and len(model.colors) == len(verts):
            cols = np.array([_c4(c) for c in model.colors], dtype=np.float32)
        tris = model.triangles
        if tris:
            idx: list[int] = []
            if isinstance(tris[0], (list, tuple)):
                for t in tris:
                    t = list(t)
                    for i in range(1, len(t) - 1):  # fan quads / ngons
                        idx += [t[0], t[i], t[i + 1]]
            else:
                idx = [int(i) for i in tris]
                idx = idx[: (len(idx) // 3) * 3]
            ia = np.array(idx, dtype=np.int64)
            ia = ia[(ia >= 0) & (ia < len(V))]
            ia = ia[: (len(ia) // 3) * 3]
            return V[ia], (cols[ia] if cols is not None else None)
        n = (len(V) // 3) * 3
        return V[:n], (cols[:n] if cols is not None else None)
    v = getattr(model, "vertices", None)
    if isinstance(v, list) and v and getattr(model, "_flat", False):
        return np.array(v, dtype=np.float32), np.array(model.colors, dtype=np.float32)
    return None, None


def _c4(c: Any) -> tuple[float, float, float, float]:
    try:
        r, g, b = float(c[0]), float(c[1]), float(c[2])
        a = float(c[3]) if len(c) > 3 else 1.0
        if max(r, g, b, a) > 1.0:
            return (r / 255.0, g / 255.0, b / 255.0, a / 255.0 if a > 1.0 else a)
        return (r, g, b, a)
    except Exception:
        return (1.0, 1.0, 1.0, 1.0)


FLIP = np.diag([1.0, 1.0, -1.0, 1.0])


def flatten(root: Any, *, include_root: bool = True, skip: set | None = None, relative: bool = True,
            split_unlit: bool = False):
    """Collect triangles of `root`'s enabled subtree.

    Returns verts (N,3) and rgba (N,4) in root-local Ursina space (or world Ursina space when
    relative=False). With split_unlit=True returns a dict {False: (V, C), True: (V, C)} keyed by unlit.
    """
    from mesa_shim import Entity, world_matrix

    skip = skip or set()
    W_root_inv = np.linalg.inv(world_matrix(root)) if relative else np.eye(4)
    acc: dict[bool, tuple[list, list]] = {False: ([], []), True: ([], [])}

    def visit(e: Any, inherited_unlit: bool, is_root: bool) -> None:
        if id(e) in skip or e.__dict__.get("destroyed") or not e.__dict__.get("enabled", True):
            return
        if e.__dict__.get("is_text"):
            return
        unlit = inherited_unlit or bool(e.__dict__.get("unlit"))
        if not is_root or include_root:
            V, C = model_triangles(e.__dict__.get("model"))
            if V is not None and len(V):
                M = FLIP @ W_root_inv @ world_matrix(e) @ FLIP
                Vh = np.c_[V.astype(np.float64), np.ones(len(V))]
                out = (Vh @ M.T)[:, :3].astype(np.float32)
                ec = np.array(e._color, dtype=np.float32)
                cols = (C * ec) if C is not None else np.tile(ec, (len(V), 1))
                acc[unlit][0].append(out)
                acc[unlit][1].append(cols.astype(np.float32))
        for ch in list(e.children):
            if isinstance(ch, Entity):
                visit(ch, unlit, False)

    visit(root, False, True)

    def pack(k: bool):
        vs, cs = acc[k]
        if not vs:
            return np.zeros((0, 3), np.float32), np.zeros((0, 4), np.float32)
        return np.concatenate(vs), np.concatenate(cs)

    if split_unlit:
        return {False: pack(False), True: pack(True)}
    a, b = pack(False), pack(True)
    return np.concatenate([a[0], b[0]]), np.concatenate([a[1], b[1]])


class FlatMesh:
    """Result of a real `Entity.combine()`: plain triangle soup with per-vertex colors."""

    _flat = True

    def __init__(self, verts: np.ndarray, cols: np.ndarray) -> None:
        self.vertices = [tuple(v) for v in verts.tolist()]
        self.colors = [tuple(c) for c in cols.tolist()]
        self.triangles: list = []
        self.normals: list = []
        self.uvs: list = []

    def generate(self, *a: Any, **k: Any) -> None:
        pass

    def copyTo(self, *a: Any, **k: Any) -> "FlatMesh":
        return self  # shared template (Panda copy-on-write semantics)

    def instanceTo(self, ent: Any) -> Any:
        ent.__dict__["model"] = self
        return ent

    def __getattr__(self, name: str) -> Any:
        if name.startswith("__"):
            raise AttributeError(name)
        from mesa_shim import _Any

        return _Any()
