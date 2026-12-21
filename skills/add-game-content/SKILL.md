---
name: add-game-content
description: >-
  Blocky 3D prop, humanoid Z-fighting, and Ursina UI layering checklist for
  mesa-adventure, plus router to the five narrow domain content skills
  (manage-monsters, manage-spells, manage-biomes, manage-items,
  manage-professions).
---

# Blocky 3D Prop & Z-Fighting Checklist (`mesa-adventure`)

For domain-specific workflows, load **only** the narrow skill you need so context stays lean:
- **Monsters, critters, summons, mercenaries:** [manage-monsters](../manage-monsters/SKILL.md)
- **Spells, projectiles, wards, buffs, summons:** [manage-spells](../manage-spells/SKILL.md)
- **Biomes, terrain, lighting, landmarks, interiors/dungeons:** [manage-biomes](../manage-biomes/SKILL.md)
- **Buildings, pitched roofs, awnings, pavilions & tents:** [construct-buildings](../construct-buildings/SKILL.md)
- **Texturing flat surfaces (staggered masonry, brick, roof tiles, flagstones, planking):** [texture-surfaces](../texture-surfaces/SKILL.md)
- **Items, weapons, staves, armor, trinkets, rolls, vendors:** [manage-items](../manage-items/SKILL.md)
- **Professions (Fishing, Mining, Herbalism, Catch Book):** [manage-professions](../manage-professions/SKILL.md)

## Avoiding Z-Fighting When Building or Modifying 3D Models
Before finishing any new or modified 3D monster, explorer/NPC rig, weapon, or architectural prop, enforce **zero same-normal coplanar faces** between overlapping distinct-colored boxes:

1. **Minimum same-normal face clearance (`>= 0.006u`, target `>= 0.012u` in WORLD units):**
   - Two axis-aligned boxes of different RGB colors whose bounding boxes overlap in the two orthogonal axes (`min(a1, b1) - max(a0, b0) > 0.004`) MUST NOT share any same-side face (`-X`, `+X`, `-Y`, `+Y`, `-Z`, `+Z`) within `0.006u` (`abs(face1 - face2) >= 0.006`).
   - **Parent-scale trap:** clearance is evaluated in world space after multiplying by parent scale! On scaled-down rigs (e.g. Ogres at `scale=0.55`), a `0.010u` local offset shrinks to `0.0055u < 0.006u` and Z-fights. Always size local clearances as `>= 0.012u / parent_scale` (`>= 0.022u` local on `0.55x` rigs).
   - **Exception to "different-colored" — shields & layered flat assemblies (ALL same-colour overlaps + back faces + rim corners):** the lit shader is shadow-mapped, so overlapping **same-colour** boxes with tied depths also self-shadow/hatch.
     - **Rim-vs-plate back-face trap:** never offset a thicker rim bar forward by `+(t_rim - t_plate) / 2` (e.g. plate `z=0, sz=0.10` (`-0.050`) + rim `z=+0.015, sz=0.13` (`0.015 - 0.065 = -0.050`), or Badger shield `z=0, sz=0.07` (`-0.035`) + rim `z=+0.01, sz=0.09` (`-0.035`)). That makes the **back** face 100% coplanar with the plate! Always verify BOTH front and back faces (`cz ± sz/2` or `cx ± sx/2`) clear every overlapping plate by `>= 0.012u` (e.g. wiki shields: plate `z=0, sz=0.10`, secondary plate `z=-0.014, sz=0.10`, rim `z=+0.004, sz=0.168`; held shields: main `x=-0.095`, extra plates `x=-0.107` / `-0.083`, rims `BX=-0.120, BT=0.052`).
     - **Corner rim bars & multi-piece emblems:** never overlap perpendicular same-colour rim bars at shield corners or overlapping same-colour emblem limbs (e.g. stag torso/neck/legs) at the same depth — butt perpendicular rims and emblem limbs cleanly end-to-end, or step them `>= 0.012u` along the shield normal.
     - **In-plane rotated plates (e.g. 45° octagon diamonds):** a box rotated only around the shield normal (`rot=(0, 0, 45)` or `(45, 0, 0)`) still has **parallel** front/back planes! Step its normal thickness/center `>= 0.012u` off the base plate too, and audit rotated sub-rigs (like a monster's angled `shield_root`) in their own local frame.
     - **Audit BOTH in-game AND Wiki 3D models:** shields, weapons, and items often have separate geometry builders in `assets/monsters/visuals/equipment.py` (`build_held_shield_parts`, `build_held_weapon_parts`), monster rigs (`beasts.py`, `humanoids.py`), AND `wiki/export.py` (`_build_item_3d_model`). Fixing only one leaves the other Z-fighting.
   - **Weapons, tapered chains & articulated segments (`grip -> guard -> blade -> tip`, candles, snakes):**
     - Step blade tips `>= 0.014u` thinner than the blade (`0.050 -> 0.034`) and crossguards `>= 0.016u` thicker than the grip (`0.074 -> 0.092`); never offset a cutlass guard forward so its `-Z` ties the grip's `-Z`.
     - On overlapping segmented chains (`_add_chain` / `chain_xz`) with uniform thickness, use a uniform color across overlapping segments (small-angle segments with `|rot| <= 2°` stay axis-aligned and Z-fight at color transitions).
     - On tapering articulated bodies (e.g. snakes) or stacked candle glows/drips, center tapering segments on a shared centerline (`y = const`) with `>= 0.014u` per-step thickness drop instead of resting every segment on the same `-Y` floor plane, and separate candle wax drips from emissive tip glows vertically (no `Y` overlap).
   - **Armor/headwear double-boundary check:** when insetting cheek plates, neck flaps, or waistbands from an outer rim/band, check clearance against BOTH the outer band AND the inner dome/torso/thigh (insetting `0.02u` from a `0.70` brim lands dead-flush on a `0.66` dome!).
2. **Sleeves, cuffs, hands, legs, greaves, boots & paws (stepped cross-sections):**
   - Never give a sleeve/forearm and a hand (or a shin/leg and a boot/hoof/paw) identical `sx` or `sz` when their `Y` ranges touch or overlap. Step widths monotonically by `>= 0.015–0.025u` (e.g., sleeve `0.185` -> cuff `0.210` -> hand `0.155`; leg `0.195` -> boot `0.220` with boot `-Z` also `>= 0.010u` proud of leg `-Z`).
   - When shifting a shoe/boot forward in `+Z` for the toe box, verify its **back** `-Z` face (`cz - sz/2`) still clears the leg's `-Z` face by `>= 0.010u` (a shoe of `sz=0.30` at `z=+0.06` over a leg of `sz=0.19` at `z=0` leaves only `0.005u` and Z-fights).
3. **Skulls, jaws, facial blotches, mouths & teeth:**
   - Recess lower jaws `>= 0.015u` behind the cranium front `+Z` (and keep jaw `Y` clear of cheek plates) so jaw/cranium faces never co-plane between nose and mouth.
   - Make facial overlays (eye sockets, pupils, brows, noses, war-paint, rot blotches) `>= 0.012u` proud of the head surface on distinct stepped `Z` tiers (`head < socket/mouth < tooth/pupil`), and ensure teeth/tongues stay strictly inside or cleanly proud of mouth-cavity `+Y`/`-Y` bounds.
4. **Wraps, bandages, belts, sashes & tabards (front AND back clearance):**
   - Never shift a slightly wider wrap by `+0.01u` in `Z` over a torso of `sz = 0.34` with wrap `sz = 0.36` — that makes the back face (`0.01 - 0.18 = -0.17`) 100% coplanar with the torso back (`-0.17`)! Center wraps/belts/sashes at `z = 0.0` and expand both `sx` and `sz` by `>= 0.030u` (`>= 0.015u` proud on all four sides of torso AND open coat panels).
   - Keep front stoles/tabards, waist sashes, shoulder mantles, and belt buckles on strictly ordered `Z` planes (`torso < skirt < mantle < sash < stole/tabard < buckle`) and separate their `-Y`/`+Y` bottom/top edges if they overlap in `Z`.
5. **Humanoid & quadruped limb pivots:**
   - Place humanoid arm pivots cleanly outside torso/sash half-width so swinging arms never clip torso sides.
   - On quadrupeds (bears, wolves, badgers), offset leg `|x|` + `sx/2` at least `0.015–0.020u` proud (or inset) relative to barrel-torso `sx/2` so striding legs never Z-fight body flanks.
6. **Scarves, collars, bandanas, hair & helmets (enclosure rule):**
   - Enclose the lower `0.010–0.020u` of the head inside a wider/deeper neck scarf (`sx_scarf >= sx_head + 0.08`, `sz_scarf >= sz_head + 0.04`) so the head's bottom `-Y` face is hidden inside the scarf and no `-Y`/`+Y` or `±Z` faces co-plane.
   - Size head bandanas/ribbons/helmets `>= 0.015u` proud per side of BOTH the head AND any underlying male/female hair meshes (`oz_hat + sz_hat/2 >= oz_hair + sz_hair/2 + 0.015`), and keep helmet `-Y` bottoms `>= 0.015u` above neck scarves.
7. **Wireframes & intersecting bars (Tesseracts, crosses, window mullions, chest bands):**
   - Never overlap full-length perpendicular bars of different colors at corners (which creates 3 coplanar face pairs per vertex). Shorten edge bars to `span = 2*s - t - 0.016` and place slightly proud corner vertex cubes `(t + 0.018)^3` at `(±s, ±s, ±s)`. For crosses/stripes/mullions, stagger `Z`/`Y` thickness by `>= 0.008u`.
8. **Tiered caps, spots & held banners/totems:**
   - On multi-tier caps (mushrooms/toadstools), place lower-brim spots strictly outside the upper-cap `±X`/`±Z` walls (never flush against the upper tier's vertical faces).
   - Offset hand-held banner poles and hanging banner cloths outward in `X` and forward/back in `Z` so swaying cloth never intersects the wielder's head, horns/antlers, or the pole itself.
9. **Mounted signs, plaques, emblems & interior wall windows:**
   - Keep multi-layer hanging/standing signs on strictly stepped normal offsets: `board (half-thick 0.035) < colored panel (±0.055, thick 0.02) < emblem/glyph (±0.085, thick 0.02) < crossing detail such as a needle (±0.115, thick 0.02)`. Never reuse a panel's offset for its emblem. When one glyph helper serves both panelled townhouse signs and bare standing signboards, parameterize `offset_x` explicitly per caller.
   - Ensure touching parts within an emblem (e.g., thread spool vs. top/bottom caps) do not overlap in `Y`/`Z` at the same `X` plane (leave `<= 0.004` overlap or step thickness in `X`).
   - When adding or replacing interior wall windows/doors (prefer the shared `world/window_props.py` `emit_pinecrest_window` helper for windows), perform a **free-wall check**: grep the scene and per-theme dressing passes for wall-mounted decor on that wall (`hx - 0.xx`, `"W"`/`"E"` facings: curio shelves, plates, hides, banners, shields, sconces) whose `(z, y)` bounds collide with the casing, shutters, or doorway, and skip or relocate colliding ones.
   - For stacked furniture, lighting & split rigs, avoid overlapping touching boxes along their shared normal: butt split-color torso halves cleanly at `x=0` (`sx = w/2` each), rest chair rails flush on wainscot tops (`rail_y = wain_top + rail_h/2`), rest bench backrests flush on seat tops, rest candles/flames flush and stepped narrower (`arm 0.12 -> candle 0.10 -> flame 0.08`), keep lamp rods ending above flames, stagger carpet widths from resting desk bases, and initialize animated orbiting props (e.g., juggling balls) at their `t = 0` orbit positions.
10. **Passages, archways & doorways (the usual culprits):**
    - A corridor/stair passage that meets a room wall must stop at the wall's outer face (and at any end-wall slab), never run through the wall's thickness. Overlapping slabs co-plane jamb faces (`z = gap edge`), ceiling `-Y/+Y` faces, and plinth/coursing band ends.
    - Keep corridor walls/ceilings `>= 0.03u` away from stair-step edges and slab faces (stair steps end on the same whole-number planes as walls; plinth bands from `_wall` are `0.12u` deep and overlap steps inset only `0.02u`).
    - Door-frame jambs/lintels must not overlap the door slab in the along-wall axis (same top/bottom `Y` faces in a thin strip): leave the jamb edge touching or `>= 0.01u` clear.
11. **Automated verification before committing:**
    - Rebuild `wiki/data.json` (`.venv\Scripts\python.exe -m wiki.export`) and run `.venv\Scripts\python.exe -m unittest -q -f -b -k coplanar tests/test_monsters_companions.py` to mathematically verify zero same-normal coplanar faces (`abs(face1 - face2) < 0.006`) across ALL 80 monsters (root + rotated sub-rigs in local frames), ALL 425 wiki items, ALL 210 profession specimens, ALL 14 biome dioramas, ALL 140 held weapons, ALL held & wiki shields (`eps=0.0119, check_all_same_color=True, normal_axis` enabled), and listed Explorer/Townsfolk NPCs.
    - **Coverage gap warning:** never re-introduce hardcoded allowlists into coplanar tests (always iterate the full catalog/export). `test_explorer_npc_shield_and_set_piece_rigs_have_no_coplanar_faces` still only audits the NPC constructors explicitly listed inside it (it does **not** automatically pick up brand-new `make_*` NPC factories, exterior shop signs, or interior `world/` room scenes). Whenever you add a new NPC factory, sign, or interior window/wall prop, run a direct AABB coplanar check on that rig/assembly (`eps=0.0059`, or `0.0119` with `check_all_same_color=True` for layered shields/plaques, orthogonal overlap `> 0.004`) and add new NPC constructors to the audit test.
    - **Architecture (castle/tavern/interiors) is NOT covered by the monster coplanar test — audit it yourself:** Scenes built from `_box/_span/_wbox` primitives (`world/castle_scene.py`, `tavern_scene.py`, etc.) can be audited without Ursina: call `Scene.__new__(Scene)`, set `_rng`/`_flame_specs`, monkeypatch `_box` to record `(pos, scale, rgb)`, run the `_build_*` methods, then flag different-colored box pairs with `abs(face_a - face_b) < 0.006` on the same side (`-X`/`+X`/`-Y`/`+Y`/`-Z`/`+Z`) and orthogonal overlap `> 0.004`. Filter to the region you touched; most hits inside solid walls are hidden and can be ignored. Run this audit whenever walls, doorways, archways, stairs, or door frames are added or changed — not just props/monsters.
12. **Ursina UI modals:**
    - Use `color.rgba32(r, g, b, a)` (`0–255` alpha) and `_ui_layer(ent, order)` with fixed bins, and exercise `.show()` / `.refresh()` in an off-screen Ursina snippet before finishing.
