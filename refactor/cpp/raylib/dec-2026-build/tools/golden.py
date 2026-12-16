"""Generate data/golden/golden.json: reference values computed by the *Python* game, checked by tests/test_core.cpp.

Run from the mesa-adventure repo root:
    .venv/Scripts/python.exe ../mesa-adventure-docs/refactor/cpp/raylib/dec-2026-build/tools/golden.py
"""
import json, os, random, sys, types

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "data", "golden", "golden.json")
sys.path.insert(0, os.getcwd())

import numpy as np
from core import leveling, economy, elements, blocking, currency
import world.overworld_data as od


def main():
    g = {}
    g["xp_needed"] = {str(l): leveling.xp_needed_for_next_level(l) for l in range(1, 99)}
    g["scaled_xp"] = [[b, ml, pl, leveling.scaled_monster_xp(b, ml, pl)]
                      for b in (5, 18, 40, 120, 600) for ml in (1, 3, 8, 15, 30) for pl in (1, 4, 9, 20, 45)]
    g["common_value"] = [[c, s, economy.common_item_value(c, stackable=s)] for c in (0, 1, 3, 12, 40, 155, 980, 4100) for s in (False, True)]
    g["rolled_value"] = [[b, r, q, e, economy.rolled_item_value(b, r, q, e)]
                         for b in (20, 140, 900) for r in ("common", "magic", "renowned", "sacred") for q in (0.0, 0.37, 1.0) for e in (0, 55)]
    vend = []
    for v in (0, 1, 9, 75, 640, 12000):
        for s in (False, True):
            it = types.SimpleNamespace(value_copper=v, stackable=s, item_id="__golden__", category="misc", rarity="common")
            try:
                vend.append([v, s, economy.vendor_buy_unit_price(it), economy.vendor_sell_unit_price(it)])
            except Exception as exc:  # market hook missing outside the game loop
                print("vendor skip", exc)
    g["vendor"] = vend
    g["staff_recharge"] = [[v, c, economy.staff_recharge_cost_per_charge(v, c)] for v in (0, 300, 2500, 18000) for c in (1, 4, 10)]
    species = [("skeleton", "undead"), ("zombie", "undead"), ("fire_imp", "demon"), ("ghost", "undead"), ("yeti", "beast"),
               ("brimstone_imp", "demon"), ("stone_golem", "construct"), ("drowned_deckhand", "undead"), ("wolf", "beast")]
    dts = ["physical", "fire", "frost", "water", "shadow", "holy", "lightning", "arcane", "nature", "poison"]
    g["elemental"] = [[sp, fam, dt, elements.elemental_multiplier(types.SimpleNamespace(species_id=sp, family=fam), dt)]
                      for sp, fam in species for dt in dts]
    g["block_chance"] = [[d, blocking.block_chance(d)] for d in (0, 5, 10, 14, 22, 40, 99)]
    g["format_copper"] = [[c, currency.format_copper(c)] for c in (0, 7, 99, 100, 12345, 10000, 987654, 1000000, 123456789)]
    rnd = {}
    for seed in (0, 1, 7, 42, 7100, 123456789):
        r = random.Random(seed)
        rnd[str(seed)] = {"random": [r.random() for _ in range(5)], "randint": [r.randint(0, 100) for _ in range(5)],
                          "bits": [r.getrandbits(32) for _ in range(3)], "uniform": [r.uniform(-3, 5) for _ in range(3)],
                          "choice": [r.choice(list(range(17))) for _ in range(4)]}
    g["pyrandom"] = rnd
    rs = np.random.RandomState(1234)
    pts = rs.uniform(-225, 225, size=(400, 2))
    H = od.sample_terrain_height(pts[:, 0], pts[:, 1])
    W = od.sample_water_level(pts[:, 0], pts[:, 1])
    B = np.argmax(np.stack(od.biome_weights(pts[:, 0], pts[:, 1]), axis=0), axis=0)
    g["terrain"] = [[float(x), float(z), float(h), float(w), int(b)] for (x, z), h, w, b in zip(pts, H, W, B)]
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, "w") as fh:
        json.dump(g, fh, indent=0)
    print("wrote", OUT, sum(len(v) for v in g.values()), "entries")


if __name__ == "__main__":
    main()
