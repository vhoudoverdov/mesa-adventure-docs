"""Permissive headless Ursina / Panda3D shim used by the C++ port's offline art baker.

Unlike `wiki/export.py`'s shim (which collapses custom meshes to cones for Three.js), this shim
keeps the *full* procedural vertex data of custom `Mesh` objects (terrain chunks, water, roofs,
crystal spires, rising rings ...) so the C++ runtime can render the exact same geometry.

Any Ursina/Panda3D name the game touches that is not modelled explicitly resolves to `_Any`, a
do-nothing value that absorbs calls, attribute access, arithmetic and iteration. That lets the
real scene builders (`WorldScene`, `TavernScene`, `TombScene`, ...) run unchanged.
"""
from __future__ import annotations

import math
import sys
import types
from typing import Any


class _Any:
    """Absorbs everything: calls, attributes, arithmetic, indexing, context managers."""

    def __init__(self, *a: Any, **k: Any) -> None:
        pass

    def __call__(self, *a: Any, **k: Any) -> "_Any":
        return _Any()

    def __getattr__(self, name: str) -> "_Any":
        if name.startswith("__") and name.endswith("__"):
            raise AttributeError(name)
        return _Any()

    def __setattr__(self, name: str, value: Any) -> None:
        object.__setattr__(self, name, value)

    def __iter__(self):
        return iter(())

    def __len__(self) -> int:
        return 0

    def __bool__(self) -> bool:
        return False

    def __float__(self) -> float:
        return 0.0

    def __int__(self) -> int:
        return 0

    def __index__(self) -> int:
        return 0

    def __getitem__(self, k: Any) -> "_Any":
        return _Any()

    def __setitem__(self, k: Any, v: Any) -> None:
        pass

    def __enter__(self) -> "_Any":
        return self

    def __exit__(self, *a: Any) -> bool:
        return False

    def _op(self, *a: Any) -> "_Any":
        return _Any()

    __add__ = __radd__ = __sub__ = __rsub__ = __mul__ = __rmul__ = _op
    __truediv__ = __rtruediv__ = __neg__ = __pos__ = __abs__ = _op
    __lt__ = __gt__ = __le__ = __ge__ = lambda self, o: False


def _vec3(val: Any, default: tuple[float, float, float]) -> list[float]:
    if val is None or isinstance(val, _Any):
        return list(default)
    if isinstance(val, (int, float)):
        return [float(val)] * 3
    try:
        items = [float(v) for v in val]
    except TypeError:
        return list(default)
    if len(items) == 1:
        return [items[0]] * 3
    if len(items) == 2:
        return [items[0], items[1], default[2]]
    return items[:3]


class Vec3(tuple):
    def __new__(cls, x: Any = 0.0, y: float = 0.0, z: float = 0.0):
        if isinstance(x, (tuple, list)) and not isinstance(x, (int, float)):
            vals = list(x) + [0.0, 0.0, 0.0]
            return super().__new__(cls, (float(vals[0]), float(vals[1]), float(vals[2])))
        return super().__new__(cls, (float(x), float(y), float(z)))

    x = property(lambda s: s[0])
    y = property(lambda s: s[1])
    z = property(lambda s: s[2])
    xz = property(lambda s: Vec3(s[0], s[2], 0.0))

    def _co(self, o: Any) -> tuple[float, float, float]:
        if isinstance(o, (int, float)):
            return (float(o),) * 3
        v = list(o) + [0.0, 0.0, 0.0]
        return float(v[0]), float(v[1]), float(v[2])

    def __add__(self, o):
        a = self._co(o)
        return Vec3(self[0] + a[0], self[1] + a[1], self[2] + a[2])

    __radd__ = __add__

    def __sub__(self, o):
        a = self._co(o)
        return Vec3(self[0] - a[0], self[1] - a[1], self[2] - a[2])

    def __rsub__(self, o):
        a = self._co(o)
        return Vec3(a[0] - self[0], a[1] - self[1], a[2] - self[2])

    def __mul__(self, o):
        a = self._co(o)
        return Vec3(self[0] * a[0], self[1] * a[1], self[2] * a[2])

    __rmul__ = __mul__

    def __truediv__(self, o):
        a = self._co(o)
        return Vec3(self[0] / a[0], self[1] / a[1], self[2] / a[2])

    def __neg__(self):
        return Vec3(-self[0], -self[1], -self[2])

    def length(self) -> float:
        return math.sqrt(self[0] ** 2 + self[1] ** 2 + self[2] ** 2)

    def normalized(self) -> "Vec3":
        ln = self.length()
        return Vec3(0, 1, 0) if ln < 1e-9 else Vec3(self[0] / ln, self[1] / ln, self[2] / ln)

    def cross(self, o):
        return Vec3(self[1] * o[2] - self[2] * o[1], self[2] * o[0] - self[0] * o[2], self[0] * o[1] - self[1] * o[0])

    def dot(self, o) -> float:
        return self[0] * o[0] + self[1] * o[1] + self[2] * o[2]


Vec2 = Vec3


class Color(tuple):
    """RGBA in 0..1 like Ursina's Color (a Vec4)."""

    def __new__(cls, r: float = 1.0, g: float = 1.0, b: float = 1.0, a: float = 1.0):
        return super().__new__(cls, (float(r), float(g), float(b), float(a)))

    r = property(lambda s: s[0])
    g = property(lambda s: s[1])
    b = property(lambda s: s[2])
    a = property(lambda s: s[3])
    rgb = property(lambda s: Color(s[0], s[1], s[2], 1.0))

    def tint(self, amount: float) -> "Color":
        return Color(*(min(1.0, max(0.0, c + amount)) for c in self[:3]), self[3])

    def __mul__(self, o):
        if isinstance(o, (int, float)):
            return Color(self[0] * o, self[1] * o, self[2] * o, self[3])
        return Color(*(self[i] * o[i] for i in range(min(4, len(o)))))


class _ColorModule:
    white = Color(1, 1, 1, 1)
    black = Color(0, 0, 0, 1)
    gray = Color(0.5, 0.5, 0.5, 1)
    light_gray = Color(0.75, 0.75, 0.75, 1)
    dark_gray = Color(0.25, 0.25, 0.25, 1)
    smoke = Color(0.96, 0.96, 0.96, 1)
    red = Color(1, 0.2, 0.2, 1)
    green = Color(0.2, 0.85, 0.3, 1)
    blue = Color(0.2, 0.45, 1, 1)
    yellow = Color(1, 0.9, 0.2, 1)
    orange = Color(1, 0.55, 0.15, 1)
    azure = Color(0.2, 0.6, 1, 1)
    cyan = Color(0.2, 0.9, 0.95, 1)
    magenta = Color(0.9, 0.2, 0.9, 1)
    brown = Color(0.5, 0.33, 0.2, 1)
    lime = Color(0.6, 1, 0.2, 1)
    violet = Color(0.6, 0.3, 1, 1)
    gold = Color(1, 0.84, 0.0, 1)
    olive = Color(0.5, 0.5, 0.0, 1)
    clear = Color(0, 0, 0, 0)
    Color = Color

    @staticmethod
    def rgb32(r: float, g: float, b: float) -> Color:
        return Color(r / 255.0, g / 255.0, b / 255.0, 1.0)

    @staticmethod
    def rgba32(r: float, g: float, b: float, a: float = 255) -> Color:
        return Color(r / 255.0, g / 255.0, b / 255.0, a / 255.0)

    @staticmethod
    def rgb(r: float, g: float, b: float, a: float = 1.0) -> Color:
        if max(r, g, b) > 1.0:
            return Color(r / 255.0, g / 255.0, b / 255.0, a / 255.0 if a > 1.0 else a)
        return Color(r, g, b, a)

    @staticmethod
    def rgba(r: float, g: float, b: float, a: float = 1.0) -> Color:
        return _ColorModule.rgb(r, g, b, a)

    @staticmethod
    def hsv(h: float, s: float, v: float, a: float = 1.0) -> Color:
        import colorsys

        r, g, b = colorsys.hsv_to_rgb((h % 360) / 360.0, s, v)
        return Color(r, g, b, a)

    @staticmethod
    def lerp(a: Any, b: Any, t: float) -> Color:
        return Color(*(a[i] + (b[i] - a[i]) * t for i in range(4)))

    @staticmethod
    def random_color() -> Color:
        return Color(0.5, 0.5, 0.5, 1)


color = _ColorModule()


def _rgba(val: Any) -> list[float]:
    if val is None or isinstance(val, _Any):
        return [1.0, 1.0, 1.0, 1.0]
    try:
        v = [float(c) for c in val]
    except TypeError:
        return [1.0, 1.0, 1.0, 1.0]
    if len(v) == 3:
        v.append(1.0)
    if len(v) < 4:
        return [1.0, 1.0, 1.0, 1.0]
    if max(v[:3]) > 1.0:
        return [v[0] / 255.0, v[1] / 255.0, v[2] / 255.0, v[3] / 255.0 if v[3] > 1.0 else v[3]]
    return v[:4]


class Mesh:
    """Keeps the complete vertex / triangle / color / normal payload."""

    def __init__(self, vertices: Any = None, triangles: Any = None, colors: Any = None, uvs: Any = None,
                 normals: Any = None, static: bool = True, mode: str = "triangle", thickness: float = 1, **_k: Any):
        self.vertices = list(vertices) if vertices is not None else []
        self.triangles = list(triangles) if triangles is not None else []
        self.colors = list(colors) if colors is not None else []
        self.normals = list(normals) if normals is not None else []
        self.uvs = list(uvs) if uvs is not None else []
        self.mode = mode
        self.thickness = thickness

    def generate(self, *a: Any, **k: Any) -> None:
        pass

    def __getattr__(self, name: str) -> Any:
        if name.startswith("__"):
            raise AttributeError(name)
        return _Any()


class ShaderObj:
    def __init__(self, name: str = "custom", *a: Any, **k: Any) -> None:
        self.name = name
        self.vertex = k.get("vertex", "") or ""
        self.fragment = k.get("fragment", "") or ""
        self.default_input = dict(k.get("default_input", {}) or {})

    def __getattr__(self, name: str) -> Any:
        if name.startswith("__"):
            raise AttributeError(name)
        return _Any()


UNLIT = ShaderObj("unlit")


def _is_unlit_shader(sh: Any) -> bool:
    return sh is UNLIT or (isinstance(sh, ShaderObj) and sh.name == "unlit") or sh == "unlit"


class _PrimMesh:
    """Named Ursina primitive meshes created by class (Cylinder(), Cone(), Circle(), Quad())."""

    def __init__(self, kind: str, *a: Any, **k: Any) -> None:
        self.kind = kind
        self.args = a
        self.kwargs = k

    def __getattr__(self, name: str) -> Any:
        if name.startswith("__"):
            raise AttributeError(name)
        return _Any()


def Cylinder(*a: Any, **k: Any) -> _PrimMesh:
    return _PrimMesh("cylinder", *a, **k)


def Cone(*a: Any, **k: Any) -> _PrimMesh:
    return _PrimMesh("cone", *a, **k)


def Circle(*a: Any, **k: Any) -> _PrimMesh:
    return _PrimMesh("circle", *a, **k)


def Quad(*a: Any, **k: Any) -> _PrimMesh:
    return _PrimMesh("quad", *a, **k)


def Plane(*a: Any, **k: Any) -> _PrimMesh:
    return _PrimMesh("plane", *a, **k)


ALL_ENTITIES: list["Entity"] = []


class Entity:
    def __init__(self, *args: Any, **kwargs: Any) -> None:
        if args and isinstance(args[0], str):
            kwargs.setdefault("name", args[0])
        d = self.__dict__
        d["children"] = []
        d["_parent"] = None
        d["model"] = kwargs.get("model")
        d["_position"] = _vec3(kwargs.get("position"), (0.0, 0.0, 0.0))
        d["_scale"] = _vec3(kwargs.get("scale"), (1.0, 1.0, 1.0))
        d["_rotation"] = _vec3(kwargs.get("rotation"), (0.0, 0.0, 0.0))
        d["_color"] = _rgba(kwargs.get("color"))
        d["unlit"] = bool(kwargs.get("unlit", False)) or _is_unlit_shader(kwargs.get("shader"))
        d["enabled"] = bool(kwargs.get("enabled", True)) if not isinstance(kwargs.get("enabled"), _Any) else True
        d["name"] = str(kwargs.get("name", ""))
        d["destroyed"] = False
        d["double_sided"] = bool(kwargs.get("double_sided", False))
        d["_alpha_override"] = None
        for axis, idx in (("x", 0), ("y", 1), ("z", 2)):
            if axis in kwargs:
                d["_position"][idx] = float(kwargs[axis])
            if f"scale_{axis}" in kwargs:
                d["_scale"][idx] = float(kwargs[f"scale_{axis}"])
            if f"rotation_{axis}" in kwargs:
                d["_rotation"][idx] = float(kwargs[f"rotation_{axis}"])
        for k, v in kwargs.items():
            if k not in ("parent", "model", "position", "scale", "rotation", "color", "unlit", "enabled", "name",
                         "x", "y", "z", "scale_x", "scale_y", "scale_z", "rotation_x", "rotation_y", "rotation_z"):
                d[k] = v
        if "alpha" in kwargs:
            self.alpha = kwargs["alpha"]
        p = kwargs.get("parent")
        if isinstance(p, Entity):
            self.parent = p
        ALL_ENTITIES.append(self)

    # --- hierarchy ---------------------------------------------------------
    @property
    def parent(self) -> "Entity | None":
        return self._parent

    @parent.setter
    def parent(self, p: Any) -> None:
        if self._parent is not None and self in self._parent.children:
            self._parent.children.remove(self)
        self.__dict__["_parent"] = p if isinstance(p, Entity) else None
        if isinstance(p, Entity):
            p.children.append(self)

    def __setattr__(self, name: str, value: Any) -> None:
        prop = getattr(type(self), name, None)
        if isinstance(prop, property):
            prop.fset(self, value)  # type: ignore[misc]
        else:
            self.__dict__[name] = value

    def __getattr__(self, name: str) -> Any:
        # Dunder and private (_name) attributes the game never set must raise, exactly like a real Ursina
        # Entity: game code relies on getattr(ent, "_cache", None) being None the first time (e.g.
        # core.blocking.apply_raised_arm_pose caches the shield arm's rest position that way; returning a
        # dummy there collapsed the player's left arm pivot to the body origin).
        if name.startswith("_"):
            raise AttributeError(name)
        return _Any()

    # --- transforms ----------------------------------------------------------
    def _axis_prop(field: str, idx: int):  # type: ignore[misc]
        def g(self):
            return self.__dict__[field][idx]

        def s(self, v):
            self.__dict__[field][idx] = float(v)

        return property(g, s)

    position = property(lambda s: Vec3(*s._position), lambda s, v: s.__dict__.__setitem__("_position", _vec3(v, (0, 0, 0))))
    scale = property(lambda s: Vec3(*s._scale), lambda s, v: s.__dict__.__setitem__("_scale", _vec3(v, (1, 1, 1))))
    rotation = property(lambda s: Vec3(*s._rotation), lambda s, v: s.__dict__.__setitem__("_rotation", _vec3(v, (0, 0, 0))))
    x = _axis_prop("_position", 0)
    y = _axis_prop("_position", 1)
    z = _axis_prop("_position", 2)
    scale_x = _axis_prop("_scale", 0)
    scale_y = _axis_prop("_scale", 1)
    scale_z = _axis_prop("_scale", 2)
    rotation_x = _axis_prop("_rotation", 0)
    rotation_y = _axis_prop("_rotation", 1)
    rotation_z = _axis_prop("_rotation", 2)

    @property
    def color(self) -> Color:
        return Color(*self._color)

    @color.setter
    def color(self, v: Any) -> None:
        self.__dict__["_color"] = _rgba(v)

    @property
    def alpha(self) -> float:
        return self._color[3]

    @alpha.setter
    def alpha(self, v: Any) -> None:
        try:
            a = float(v)
        except (TypeError, ValueError):
            return
        self._color[3] = a / 255.0 if a > 1.0 else a

    @property
    def world_position(self) -> Vec3:
        import numpy as np

        m = world_matrix(self)
        return Vec3(float(m[0, 3]), float(m[1, 3]), float(-m[2, 3]))

    @world_position.setter
    def world_position(self, v: Any) -> None:
        self.position = v

    @property
    def world_scale(self) -> Vec3:
        return Vec3(*self._scale)

    @property
    def forward(self) -> Vec3:
        r = math.radians(self._rotation[1])
        return Vec3(math.sin(r), 0.0, math.cos(r))

    @property
    def right(self) -> Vec3:
        r = math.radians(self._rotation[1])
        return Vec3(math.cos(r), 0.0, -math.sin(r))

    @property
    def up(self) -> Vec3:
        return Vec3(0, 1, 0)

    # --- Ursina API no-ops -------------------------------------------------
    def combine(self, analyze: bool = False, auto_destroy: bool = True, ignore: Any = None, **k: Any) -> Any:
        """Real Ursina-style combine: flatten self + enabled descendants into one triangle mesh."""
        import geom

        skip = {id(e) for e in (ignore or []) if isinstance(e, Entity)}
        V, C = geom.flatten(self, include_root=True, skip=skip)
        mesh = geom.FlatMesh(V, C)
        self.__dict__["combined"] = True
        self.__dict__["model"] = mesh
        self.__dict__["_color"] = [1.0, 1.0, 1.0, 1.0]
        if auto_destroy:
            for ch in list(self.children):
                destroy(ch)
        return mesh

    def look_at(self, target: Any, *a: Any, **k: Any) -> None:
        try:
            tp = target.world_position if isinstance(target, Entity) else Vec3(*target)
            wp = self.world_position
            dx, dy, dz = tp[0] - wp[0], tp[1] - wp[1], tp[2] - wp[2]
            yaw = math.degrees(math.atan2(dx, dz))
            pitch = -math.degrees(math.atan2(dy, math.hypot(dx, dz)))
            self._rotation[0] = pitch
            self._rotation[1] = yaw
        except Exception:
            pass

    def look_at_2d(self, target: Any, axis: str = "z") -> None:
        self.look_at(target)

    def get_position(self, relative_to: Any = None) -> Vec3:
        return self.world_position

    def remove_node(self) -> None:
        destroy(self)


class CombinedMarker(_Any):
    """Placeholder model left by `combine()`; children stay in place and are serialized normally."""

    vertices: list = []


class Text(Entity):
    def __init__(self, text: str = "", **kwargs: Any) -> None:
        kwargs.setdefault("model", None)
        super().__init__(**kwargs)
        self.__dict__["text"] = str(text)
        self.__dict__["is_text"] = True


class Button(Entity):
    pass


class Texture(_Any):
    def __init__(self, *a: Any, **k: Any) -> None:
        pass


def destroy(ent: Any, delay: float = 0) -> None:
    if isinstance(ent, Entity):
        ent.__dict__["destroyed"] = True
        if ent.parent is not None and ent in ent.parent.children:
            ent.parent.children.remove(ent)


def lerp(a: Any, b: Any, t: float) -> Any:
    if isinstance(a, (int, float)):
        return a + (b - a) * t
    return type(a)(*(a[i] + (b[i] - a[i]) * t for i in range(len(a))))


def clamp(v: float, lo: float, hi: float) -> float:
    return max(lo, min(hi, v))


def distance(a: Any, b: Any) -> float:
    a = a.world_position if isinstance(a, Entity) else a
    b = b.world_position if isinstance(b, Entity) else b
    return math.sqrt(sum((a[i] - b[i]) ** 2 for i in range(3)))


def distance_xz(a: Any, b: Any) -> float:
    a = a.world_position if isinstance(a, Entity) else a
    b = b.world_position if isinstance(b, Entity) else b
    return math.hypot(a[0] - b[0], a[2] - b[2])


# --- matrices (GL-space, right-handed; matches POC coord_adapter + box_batch) ----------------------

def local_matrix(ent: Entity):
    import numpy as np

    px, py, pz = ent._position
    rx, ry, rz = ent._rotation
    sx, sy, sz = ent._scale
    ax, ay, az = math.radians(-rx), math.radians(-ry), math.radians(rz)
    cx, sxr = math.cos(ax), math.sin(ax)
    cy, syr = math.cos(ay), math.sin(ay)
    cz, szr = math.cos(az), math.sin(az)
    Rz = np.array([[cz, -szr, 0], [szr, cz, 0], [0, 0, 1]])
    Rx = np.array([[1, 0, 0], [0, cx, -sxr], [0, sxr, cx]])
    Ry = np.array([[cy, 0, syr], [0, 1, 0], [-syr, 0, cy]])
    R = Ry @ Rx @ Rz
    M = np.eye(4)
    M[:3, :3] = R @ np.diag([sx, sy, sz])
    M[:3, 3] = [px, py, -pz]
    return M


def world_matrix(ent: Entity):
    import numpy as np

    M = np.eye(4)
    chain = []
    e: Any = ent
    while isinstance(e, Entity):
        chain.append(e)
        e = e.parent
    for node in reversed(chain):
        M = M @ local_matrix(node)
    return M


def install() -> None:
    """Install the shim modules into sys.modules (call before importing any game module)."""

    class _PermissiveModule(types.ModuleType):
        def __getattr__(self, name: str) -> Any:
            if name.startswith("__"):
                raise AttributeError(name)
            return _Any()

    ursina = _PermissiveModule("ursina")
    shaders = _PermissiveModule("ursina.shaders")
    for nm in ("lit_with_shadows_shader", "basic_lighting_shader", "colored_lights_shader", "matcap_shader",
               "normals_shader", "triplanar_shader"):
        setattr(shaders, nm, ShaderObj("lit"))
    shaders.unlit_shader = UNLIT
    ns = dict(
        Entity=Entity, Text=Text, Button=Button, Mesh=Mesh, Vec3=Vec3, Vec2=Vec2, Vec4=Color, Color=Color,
        color=color, Texture=Texture, destroy=destroy, lerp=lerp, clamp=clamp, distance=distance,
        distance_xz=distance_xz, Cylinder=Cylinder, Cone=Cone, Circle=Circle, Quad=Quad, Plane=Plane,
        scene=Entity(name="scene"), camera=Entity(name="camera"), shaders=shaders,
        window=types.SimpleNamespace(aspect_ratio=16 / 9, size=(1600, 900), fullscreen=False,
                                     color=Color(0, 0, 0, 1), fps_counter=_Any(), exit_button=_Any()),
        mouse=types.SimpleNamespace(x=0.0, y=0.0, left=False, right=False, position=Vec3(0, 0, 0),
                                    hovered_entity=None, world_point=None),
        held_keys=dict(), application=types.SimpleNamespace(paused=False, time_scale=1.0),
        time=types.SimpleNamespace(dt=1 / 60.0), invoke=lambda *a, **k: None, Shader=lambda *a, **k: ShaderObj("custom", **k),
        load_texture=lambda *a, **k: None, Audio=_Any, Sequence=_Any, Func=_Any, Wait=_Any,
        curve=_Any(), raycast=lambda *a, **k: types.SimpleNamespace(hit=False),
    )
    for k, v in ns.items():
        setattr(ursina, k, v)
    ursina.camera.__dict__["ui"] = Entity(name="ui")
    ursina.camera.__dict__["fov"] = 64.0
    panda3d = _PermissiveModule("panda3d")
    core = _PermissiveModule("panda3d.core")
    core.Point2 = Vec3
    core.Point3 = Vec3
    core.Vec3 = Vec3
    core.Vec4 = Color
    core.NodePath = Entity
    panda3d.core = core
    direct = _PermissiveModule("direct")
    for name, mod in (("ursina", ursina), ("ursina.shaders", shaders), ("panda3d", panda3d),
                      ("panda3d.core", core), ("direct", direct),
                      ("direct.showbase", _PermissiveModule("direct.showbase")),
                      ("direct.showbase.ShowBase", _PermissiveModule("direct.showbase.ShowBase")),
                      ("ursina.prefabs", _PermissiveModule("ursina.prefabs")),
                      ("ursina.mesh_importer", _PermissiveModule("ursina.mesh_importer")),
                      ("ursina.color", _PermissiveModule("ursina.color"))):
        sys.modules[name] = mod


def stub_engine_modules() -> None:
    """Replace game modules that only build GPU shaders/textures with inert stand-ins."""
    ts = types.ModuleType("world.terrain_shader")
    ts.terrain_detail_shader = ShaderObj("terrain")
    ts.water_detail_shader = ShaderObj("water")
    sys.modules["world.terrain_shader"] = ts
    fg = types.ModuleType("world.fog_gate")
    fg.get_swirling_fog_texture = lambda *a, **k: None
    fg.swirling_fog_uv_offset = lambda *a, **k: (0.0, 0.0)
    fg.get_monolith_glyph_texture = lambda *a, **k: None
    sys.modules["world.fog_gate"] = fg


class PackedMesh:
    """Stand-in for a Panda3D GeomNode built from an (N, 10) float32 packed buffer
    (xyz, normal, rgba) in the owning entity's local Ursina space; every 3 rows form a triangle."""

    def __init__(self, buf: Any, name: str = "") -> None:
        import numpy as np

        self.buf = np.array(buf, dtype=np.float32).reshape(-1, 10) if buf is not None else None
        self.name = name

    def copyTo(self, *a: Any, **k: Any) -> "PackedMesh":
        return self

    def instanceTo(self, ent: Any) -> Any:
        ent.__dict__["model"] = self
        return ent

    def __getattr__(self, name: str) -> Any:
        if name.startswith("__"):
            raise AttributeError(name)
        return _Any()


def stub_mesh_utils() -> None:
    import world.mesh_utils as mu

    mu.make_packed_geom_node = lambda buf, name="chunk_geom": PackedMesh(buf, name)
    mu.release_static_mesh_buffers = lambda mesh: None
    mu.destroy_scene_light = lambda *a, **k: None
