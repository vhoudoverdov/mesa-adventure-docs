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

1. **Minimum same-normal face clearance (`>= 0.006u`, target `>= 0.012u`):**
   - Two axis-aligned boxes of different RGB colors whose bounding boxes overlap in the two orthogonal axes (`min(a1, b1) - max(a0, b0) > 0.004`) MUST NOT share any same-side face (`-X`, `+X`, `-Y`, `+Y`, `-Z`, `+Z`) within `0.006u` (`abs(face1 - face2) >= 0.006`).
2. **Sleeves, cuffs, hands, legs, greaves, boots & paws (stepped cross-sections):**
   - Never give a sleeve/forearm and a hand (or a shin/leg and a boot/hoof/paw) identical `sx` or `sz` when their `Y` ranges touch or overlap. Step widths monotonically by `>= 0.015–0.025u` (e.g., sleeve `0.185` -> cuff `0.210` -> hand `0.155`; leg `0.195` -> boot `0.220` with boot `-Z` also `>= 0.010u` proud of leg `-Z`).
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
9. **Automated verification before committing:**
   - Rebuild `wiki/data.json` (`.venv\Scripts\python.exe -m wiki.export`) and run `.venv\Scripts\python.exe -m unittest -q -f -b -k coplanar_z_fighting tests/test_monsters_companions.py` to mathematically verify zero same-normal coplanar faces (`abs(face1 - face2) < 0.006`) across the hierarchical 3D scene graph.
10. **Ursina UI modals:**
   - Use `color.rgba32(r, g, b, a)` (`0–255` alpha) and `_ui_layer(ent, order)` with fixed bins, and exercise `.show()` / `.refresh()` in an off-screen Ursina snippet before finishing.
