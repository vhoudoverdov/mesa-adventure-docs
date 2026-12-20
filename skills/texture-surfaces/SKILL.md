---
name: texture-surfaces
description: >-
  Aesthetic and geometry guide for adding tactile 3D surface texture (ashlar
  castle masonry, brickwork, shingled/slate roofs, flagstones, or timber
  planking) to flat surfaces in mesa-adventure using staggered running-bond
  tiling, recessed shadow/mortar cores, interlocking quoins/trim, zero
  Z-fighting outward tiers, and zero-draw-call static mesh batching.
---

# Texturing Flat 3D Surfaces via Staggered Tiling (`mesa-adventure`)

Activate this skill whenever adding visual texture, masonry, brickwork, shingles, flagstones, or planking to flat walls, towers, roofs, floors, bridges, plinths, or interior surfaces in `mesa-adventure`.

## 1. Core Aesthetic Recipe: Recessed Mortar Core + Proud Staggered Relief
Never paint coplanar decals onto flat boxes, and avoid leaving prominent architectural surfaces as large untextured slabs:
1. **Recessed Shadow / Mortar Core:** Turn the structural wall, floor, or sub-roof slab into a slightly darker backing tone (`stone_mortar`, dark `timber`, grout/earth) so `0.024–0.032u` gaps between proud surface tiles read naturally as recessed mortar joints or shadow seams with zero light leaks.
2. **Running-Bond Half-Tile Stagger:**
   - **Even courses (`r % 2 == 0`):** `N` full-width blocks (`weights = [1.0] * N`).
   - **Odd courses (`r % 2 == 1`):** Half-block bookends flanking `N - 1` full blocks (`weights = [0.5] + [1.0] * (N - 1) + [0.5]`, `denom = float(N)`), landing every vertical seam dead-center on the blocks above and below.
3. **Harmonized 4-Tone Palette + Guaranteed Neighbor Contrast:**
   - Derive 4 closely harmonized tones around the surface's identity `base_rgb` (`base`, `+12..+15` sunlit, `-12..-14` weathered, `+5..+7` mid-shift) so the landmark keeps its intended color palette.
   - Hash `(seed_tag, row, col)` deterministically and **advance `sh_idx` whenever `c_idx > 0 and sh_idx == prev_sh`** so horizontally adjacent blocks always contrast subtly without noisy rainbow variation.
4. **Subtle Physical Depth Relief ("Bossed" Accents):**
   - Step ~1 in 4 deterministic blocks slightly prouder (`+0.036u` vs `+0.024u` on walls, or `+0.026u` stepped shingle lips per roof course) so sunlight and ambient shading catch physical 3D relief.

## 2. Adapting Staggered Tiling to Match the Surface Material

| Target Surface | Block Proportions & Relief | Edge / Corner Framing |
| :--- | :--- | :--- |
| **Castle / Dungeon / Temple Ashlar Masonry** | Monumental dressed blocks (`~0.70–1.05u` wide × `0.50–0.65u` tall), `0.032u` mortar gaps over dark `stone_mortar`, ~1-in-4 `+0.036u` bossed stones | Single-block alternating long/short **corner quoins** (`+0.048u` proud) tooth-interlocked with alternating rows; pale stone coping caps on merlons |
| **Pitched Shingle / Slate Roofs** | `4–5` overlapping courses × `6–8` cols over inset dark `timber` sub-deck; each upper course steps `+0.026u` prouder along slope normal `N` | Dark timber/stone ridge beam, raised cut-stone gable-peak coping finials, and flared stepped stone chimney-saddle bases |
| **Brickwork / Hearths / Chimneys / Kilns** | Compact running-bond courses (`~0.42–0.56u` × `0.20–0.28u`), `0.024u` dark mortar seams, warm russet/ochre shade shifts | Projecting stone base plinths, mid-height ashlar belt courses, and corbelled stone crowns |
| **Timber Planking / Decks / Wainscoting** | Long staggered boards (`~1.2–2.2u` × `0.22–0.32u`), `0.018–0.024u` shadow grooves over dark backing | Proud timber corner posts, studs, cross-battens, or iron strapwork (`>= +0.045u` proud) |
| **Flagstone / Cobblestone Plazas & Bridges** | Horizontal staggered pavers (`+0.018–0.030u` proud of recessed grout bed, ~1-in-5 slightly taller) | Slightly prouder (`+0.042u`) cut-stone curbstones, stair nosings, or bridge parapets |

## 3. Strict Outward Normal (`N`) Tiering & Zero Z-Fighting Law
Every distinct-colored overlapping box pair must maintain **`abs(face1 - face2) >= 0.006u`** (target `>= 0.012u`) on all 6 faces (`±X, ±Y, ±Z`):
- **Ordered surface normal tiers (relative to core outer plane `W`):**
  1. **Recessed mortar/backing core:** `[W - core_depth, W + 0.000]`
  2. **Standard surface tile:** `[W - 0.012, W + 0.024]` (`d_in = 0.012`, `d_out = 0.024`)
  3. **Bossed / proud accent tile:** `[W - 0.020, W + 0.036]` (`d_in = 0.020`, `d_out = 0.036`)
  4. **Corner quoins / border trim:** `[W - 0.028, W + 0.048]` (`proud = 0.048`)
  5. **Wall-mounted surrounds (arrow slits, windows, shields, signs):** `[W + 0.032, W + 0.092]` *(shift existing flush fixtures outward by `+0.030–0.035u` so tiles never swallow them or co-plane at `W`!)*
  6. **Foreground details (window glow, portcullis bars, banners, torches):** `[W + 0.068, ...]`
- **Interlocking 90° Corner Quoins (Single-Box Rule):**
  - Never cross two separate perpendicular quoin boxes at a 90° corner (which shares `±Y` faces). Emit **one** corner block of size `(reach_x + proud, qh, reach_z + proud)` alternating `(arm_long, arm_short)` on even rows and `(arm_short, arm_long)` on odd rows (`arm_long = 0.36`, `arm_short = 0.22`, `proud = 0.048`).
  - Match the adjacent ashlar panel's `inset_even` and `inset_odd` (`arm + gap_u`, e.g. `0.392` vs `0.252`) to each corner's reach on that axis so alternating stone rows tooth-interlock cleanly into the quoin pockets without overlapping.
- **Perimeter Clearance:** Inset panel `y0..y1` and `u0..u1` by `>= 0.035–0.060u` from foundation plinths, rocky crags, corbel/cornice bands, and adjoining walls; on pitched roofs, stagger odd-row `row_span` by `-0.032u` (`±0.016u` per gable end) so overlapping courses never share gable `±U` planes.

## 4. Keeping Geometry & Token Cost Cheap
- **Dress Exposed Faces Only:** Omit tile courses on buried wall/tower segments hidden inside curtain walls, terrain, or adjoining interiors (saves 30–40% vertex count at zero visual difference).
- **Heroic Block Scale:** Prefer chunky, readable medieval stone/tile courses (`2–4` cols on towers, `4–8` cols on wide walls/roofs) over tiny high-frequency bricks.
- **Zero Extra Draw Calls:** Always emit tiles into a static combined mesh parent (`self._static_parent(x, z)` in `world/overworld_scene.py` or batched `combine(auto_destroy=True)` roots in interior/dungeon scenes).
- **Reference Patterns (`Select-String` first—do not read `overworld_scene.py` end-to-end):**
  - Castle staggered ashlar & interlocking quoins: `Select-String -Path world\overworld_scene.py -Pattern "def _add_ashlar_panel|def _add_corner_quoins"`
  - Pitched staggered block-tile roofs & stepped chimney bases: `Select-String -Path world\overworld_scene.py -Pattern "def _add_staggered_gable_roof|def _add_stepped_roof_chimney"`

## 5. Verification Before Finishing
Record emitted `(pos, scale, rgb, rot)` boxes for the modified structure (see `test_crownwatch_castle_exterior_clearing_and_blank_interior_zoning` and `test_crownwatch_and_faire_pitched_roof_orientations` in `tests/test_world_biomes.py`) and verify zero same-normal coplanar face pairs (`abs(face1 - face2) >= 0.006`) across both axis-aligned boxes and same-tilt rotated planes, then run the matching subsystem unit test (`unittest -q -f -b tests/test_<subsystem>.py`).
