"""Offline UI-icon baker: runs the *real* mesa-adventure 2D icon builders under the headless Ursina shim
and records every flat quad / circle they create, so the C++ UI draws pixel-for-pixel the same icons.

Usage:
    <mesa-adventure>/.venv/Scripts/python.exe tools/bake_ui.py [--game <mesa-adventure dir>] [--out data/ui]

Output: ui_shapes.json
    {"icons": {icon_key: [shape, ...]}, "tabs": {tab_key: [shape, ...]}}
    shape = [kind, a, b, c, d, tx, ty, r, g, b, a, order]
        kind 0 = quad (unit square -0.5..0.5), 1 = circle (unit disc, radius 0.5)
        (a b c d tx ty) is the 2D affine taking unit-model coords to icon-root coords (Ursina UI units,
        +y up): x' = a*x + c*y + tx, y' = b*x + d*y + ty.  Shapes are pre-sorted into draw order
        (Panda3D "fixed" bin order, then creation order).

Sources: ui.inventory_ui._build_item_icon (covers ui.item_icon_variants + ui.ingredient_icons) for every
icon key the exported item catalog uses, every armour/staff/mace/trinket variant (@0..@19) and every fish /
herb ingredient (plain + shiny); ui.character_screens._build_tab_icon for the four Character-window tabs.
"""

from __future__ import annotations

import argparse
import json
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


def _affine(ent, root) -> list[float]:
    """Compose position/rotation_z/scale from `ent` up to (excluding) `root` into a 2D affine."""
    chain = []
    e = ent
    while e is not None and e is not root:
        chain.append(e)
        e = e.parent
    # M = M_parent_top ... M_ent ; apply from the outermost ancestor inward
    a, b, c, d, tx, ty = 1.0, 0.0, 0.0, 1.0, 0.0, 0.0
    for node in reversed(chain):
        px, py = float(node._position[0]), float(node._position[1])
        sx, sy = float(node._scale[0]), float(node._scale[1])
        rz = math.radians(float(node._rotation[2]))
        # Ursina rotation_z is clockwise on screen (+y up): R = [[cos, sin], [-sin, cos]]
        cr, sr = math.cos(rz), math.sin(rz)
        # local = T * R * S
        la, lb = cr * sx, -sr * sx
        lc, ld = sr * sy, cr * sy
        # combined = current * local
        na = a * la + c * lb
        nb = b * la + d * lb
        nc = a * lc + c * ld
        nd = b * lc + d * ld
        ntx = a * px + c * py + tx
        nty = b * px + d * py + ty
        a, b, c, d, tx, ty = na, nb, nc, nd, ntx, nty
    return [a, b, c, d, tx, ty]


def _visible(ent, root) -> bool:
    e = ent
    while e is not None and e is not root:
        if not e.__dict__.get("enabled", True) or e.__dict__.get("destroyed", False):
            return False
        e = e.parent
    return True


def _model_kind(model) -> int | None:
    if model is None:
        return None
    name = model if isinstance(model, str) else getattr(model, "kind", None) or type(model).__name__
    name = str(name).lower()
    if "circle" in name:
        return 1
    if name in ("quad", "cube", "plane") or "quad" in name:
        return 0
    return None


def capture(root) -> list[list[float]]:
    out = []
    seq = 0

    def walk(e):
        nonlocal seq
        for ch in list(e.children):
            if ch.__dict__.get("is_text"):
                continue
            k = _model_kind(ch.__dict__.get("model"))
            if k is not None and _visible(ch, root):
                col = ch._color
                if float(col[3]) > 0.003:
                    order = int(ch.__dict__.get("_bin_order", 0))
                    out.append((order, seq, [k, *_affine(ch, root), *[round(float(v), 4) for v in col], order]))
                    seq += 1
            walk(ch)

    walk(root)
    out.sort(key=lambda t: (t[0], t[1]))
    return [[round(v, 5) if isinstance(v, float) else v for v in s[2]] for s in out]


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--game", default=os.path.abspath(os.path.join(HERE, "../../../../../../mesa-adventure")))
    ap.add_argument("--out", default=os.path.abspath(os.path.join(HERE, "..", "data", "ui")))
    ap.add_argument("--items", default=os.path.abspath(os.path.join(HERE, "..", "data", "game", "items.json")))
    args = ap.parse_args()
    sys.path.insert(0, HERE)
    sys.path.insert(0, args.game)
    os.chdir(args.game)
    import mesa_shim

    mesa_shim.install()
    mesa_shim.stub_engine_modules()
    mesa_shim.stub_mesh_utils()

    def _set_bin(self, _name, order=0, *a, **k):
        self.__dict__["_bin_order"] = int(order)

    mesa_shim.Entity.setBin = _set_bin  # type: ignore[attr-defined]
    mesa_shim.Entity.set_bin = _set_bin  # type: ignore[attr-defined]

    from core.icon_variants import ICON_VARIANT_COUNT, split_icon_variant, variant_family
    from ui.inventory_ui import _build_item_icon
    from ui.character_screens import _build_tab_icon
    from assets.professions.fishing import FISH_CATALOG
    from assets.professions.herbalism import HERB_CATALOG

    keys: set[str] = set()

    def walk(o):
        if isinstance(o, dict):
            for k, v in o.items():
                if k == "icon_key" and isinstance(v, str):
                    keys.add(v)
                else:
                    walk(v)
        elif isinstance(o, list):
            for v in o:
                walk(v)

    with open(args.items, encoding="utf-8") as fh:
        walk(json.load(fh))
    try:
        from assets.items import ITEM_CATALOG

        for it in ITEM_CATALOG.values():
            k = getattr(it, "icon_key", None)
            if k:
                keys.add(str(k))
    except Exception as exc:  # pragma: no cover - catalog import is best effort
        print("[ui] catalog import failed:", exc)
    try:
        from assets.items.cooking_items import COOKING_ITEMS  # type: ignore

        for it in COOKING_ITEMS.values():
            keys.add(str(getattr(it, "icon_key", "")))
    except Exception:
        pass
    bases = {split_icon_variant(k)[0] for k in keys if ":" not in k}
    for b in bases:
        if variant_family(b) is not None:
            for v in range(ICON_VARIANT_COUNT):
                keys.add(f"{b}@{v}")
    for f in FISH_CATALOG:
        keys.add(f"ingredient_fish:{f.id}")
        keys.add(f"ingredient_fish:{f.id}_shiny")
    for h in HERB_CATALOG:
        keys.add(f"ingredient_herb:{h.id}")
        keys.add(f"ingredient_herb:{h.id}_shiny")
    keys.discard("")

    icons: dict[str, list] = {}
    for key in sorted(keys):
        root = mesa_shim.Entity()
        try:
            icon = _build_item_icon(root, key, bin_base=58)
            icons[key] = capture(root)
        except Exception as exc:
            print(f"[ui] icon {key!r} failed: {exc!r}")
    tabs: dict[str, list] = {}
    for tab in ("inventory", "equipment", "stats", "quests"):
        root = mesa_shim.Entity()
        _build_tab_icon(root, tab)
        tabs[tab] = capture(root)

    # "generic" fallback icon (InventoryUI draws it for unknown icon keys)
    if "generic" not in icons:
        root = mesa_shim.Entity()
        try:
            _build_item_icon(root, "generic")
            icons["generic"] = capture(root)
        except Exception as exc:
            print("[ui] generic icon failed:", exc)

    os.makedirs(args.out, exist_ok=True)
    _bake_map(args.out)
    path = os.path.join(args.out, "ui_shapes.json")
    with open(path, "w", encoding="utf-8") as fh:
        json.dump({"icons": icons, "tabs": tabs}, fh, separators=(",", ":"))
    empty = [k for k, v in icons.items() if not v]
    print(f"[ui] {len(icons)} icons ({sum(len(v) for v in icons.values())} shapes), {len(tabs)} tabs -> {path}")
    if empty:
        print(f"[ui] {len(empty)} icons produced no shapes, e.g. {empty[:8]}")


def _bake_map(out_dir: str) -> None:
    """Minimap texture (map_ui._build_overworld_map_texture, raw RGBA rows South->North) + full-map markers."""
    import ui.map_ui as mu
    import world.overworld_data as od

    captured: dict = {}

    class _CapTex:
        T_unsigned_byte = F_rgba8 = WM_clamp = FT_linear = 0

        def __init__(self, *_a):
            pass

        def setup2dTexture(self, w, h, *_a):
            captured["size"] = (w, h)

        def setRamImageAs(self, data, _fmt):
            captured["rgba"] = data

        def __getattr__(self, _n):
            return lambda *a, **k: None

    orig = mu.PandaTexture
    mu.PandaTexture = _CapTex
    try:
        mu._build_overworld_map_texture(256)
    except Exception as exc:
        print("[ui] minimap texture failed:", exc)
    finally:
        mu.PandaTexture = orig
    if "rgba" in captured:
        with open(os.path.join(out_dir, "minimap_256.rgba"), "wb") as fh:
            fh.write(captured["rgba"])
    names = ["MESA", "DWARVEN", "PRAIRIE", "VALLEY", "ALPINE", "TAIGA", "FEN", "BADLANDS", "COAST", "HOLLOW", "CALDERA",
             "DARK_FOREST", "CROWNWATCH", "TOMB_EXTERIOR"]
    centers = {n: list(map(float, getattr(od, n + "_CENTER"))) for n in names if hasattr(od, n + "_CENTER")}
    with open(os.path.join(out_dir, "map_meta.json"), "w", encoding="utf-8") as fh:
        json.dump({"centers": centers, "world_bound": float(od.WORLD_BOUND), "minimap_size": 256}, fh)
    print(f"[ui] minimap {'ok' if 'rgba' in captured else 'MISSING'}, {len(centers)} map centers")


if __name__ == "__main__":
    main()
