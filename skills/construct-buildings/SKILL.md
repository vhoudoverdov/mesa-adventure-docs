---
name: construct-buildings
description: >-
  Short reference for proper 3D coordinate axes, pitched roof/awning/tent
  rotation signs, gable infill bounds, and outward wall attachments when
  constructing buildings, pavilions, or dioramas in mesa-adventure.
---

# Constructing Buildings & Roof Orientations (`mesa-adventure`)

Use this skill whenever building or modifying houses, temples, pavilions, tents, awnings, or Wiki biome-diorama structures (`world/overworld_scene.py`, `world/*_scene.py`, `world/tomb_exteriors.py`, `wiki/export.py`).

## 1. Coordinate System & Rotation Sign Law
Both Ursina (`Entity.rotation_directions = (-1, -1, 1)` in left-handed `+X` East, `+Y` Up, `+Z` North) and `wiki/app.js` Three.js obey the **exact same vertical displacement signs**:
- **`rot_x` (pitch around `X`):** `y' = y cos(rot_x) - z sin(rot_x)`
  - `rot_x > 0` lifts the **local `-Z` edge UP** and drops the **local `+Z` edge DOWN**.
  - `rot_x < 0` drops the **local `-Z` edge DOWN** and lifts the **local `+Z` edge UP**.
- **`rot_z` (roll around `Z`):** `x' = x cos(rot_z) + y sin(rot_z)`, `y' = -x sin(rot_z) + y cos(rot_z)`
  - On a **flat horizontal slab (`sx > sy`)**: `rot_z > 0` lifts **`-X` UP / `+X` DOWN**; `rot_z < 0` drops **`-X` DOWN / `+X` UP**.
  - On a **thin vertical wall/tent panel (`sy > sx`)**: `rot_z > 0` leans the **`+Y` top toward `+X`**; `rot_z < 0` leans the **`+Y` top toward `-X`**. *(Never copy `rot_z` signs from vertical tent panels onto horizontal roof slabs—they have opposite signs!)*

## 2. Quick Orientation Cheat-Sheet

| Element | Placement Relative to Building Center | Required Rotation |
| :--- | :--- | :--- |
| **A-frame / gable roof** (`X`-axis ridge, flat slabs `sz > sy`) | `-Z` half (`z < z_ridge`)<br>`+Z` half (`z > z_ridge`) | `rot_x = -pitch`<br>`rot_x = +pitch` |
| **A-frame / gable roof** (`Z`-axis ridge, flat slabs `sx > sy`) | `-X` half (`x < x_ridge`)<br>`+X` half (`x > x_ridge`) | `rot_z = -pitch`<br>`rot_z = +pitch` |
| **A-frame tent** (`Z`-axis ridge, vertical panels `sy > sx`) | `-X` panel (`x < x_ridge`)<br>`+X` panel (`x > x_ridge`) | `rot_z = +lean`<br>`rot_z = -lean` |
| **Wall awning / porch canopy** (flat slab `sz > sy`) | Attached at `-Z`, overhanging toward `+Z`<br>Attached at `+Z`, overhanging toward `-Z` | `rot_x = +pitch`<br>`rot_x = -pitch` |
| **Conical / radial pavilion roof** (`N` flat slabs `sz > sy`) | Panel at `(cx + cos a * rm, cz + sin a * rm)` with `rot_y = -deg(a) + 90` (`+Z` outward, `-Z` spire) | `rot_x = +pitch` |

## 3. Wall, Gable, Ridge & Façade Alignment Rules
1. **Whole-building facing:** Build in local coordinates around a pivot `piv = Entity(..., position=(x, y, z), rotation_y=rot_deg)` (e.g., front façade on local `+Z` or `-Z`), then rotate `piv` via `rotation_y` to face the street or plaza.
2. **Eaves & ridge beam:** Anchor `roof_cy` from the top wall-plate height (`y_plate + (0.5 - z_frac) * d * tan(pitch)`) so outer eaves overhang and clear the wall beam across all building depths, and cap `z = 0` with a ridge beam at the true apex (`wider` than roof slabs by `>= 0.08u`).
3. **Stepped gable infill:** Stack non-overlapping horizontal gable strips on top of the eave beam and keep every outer top corner `(z_half, y_top)` strictly below the sloped roof top plane so plaster corners never poke through shingles.
4. **Outward façade details (zero Z-fighting):** Offset plinths, timber studs, doors, hinges, window casings/shutters, and signs outward along the wall normal (`+1` on `+Z`/`+X` faces, `-1` on `-Z`/`-X` faces) in stepped tiers separated by `>= 0.012u` (`abs(face1 - face2) >= 0.006u`).

## 4. Verification Check
For every tilted roof/awning slab, verify **`y(inner_ridge_or_wall_edge) > y(outer_eave_edge)`** using `dy = -z_local * sin(radians(rot_x))` (or `dy = -x_local * sin(radians(rot_z))`), rebuild `wiki/data.json` if diorama models changed, and run `.venv\Scripts\python.exe -m unittest -q -f -b tests/test_world_biomes.py`.
