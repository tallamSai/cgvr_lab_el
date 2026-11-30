# Reality Shift asset manifest

All third-party art in this checkout is CC0 1.0. Asset names below are relative to the project root or to the directory specified in the section. Credits may be reused verbatim. The owner-supplied asset requests are in `"MISSING_ASSETS.md"`. [CC0 dedication](https://creativecommons.org/publicdomain/zero/1.0/)

## Modular kit

**Author and credit** — Modular Sci-Fi MegaKit (Standard) by Quaternius. CC0 1.0. The publisher licence is retained at `"assets/kit/License_Standard.txt"`. Individual files were retrieved by byte range from the creator’s ZIP, checked against the ZIP member CRC and expanded size. The source model hierarchy and geometry are preserved. Image URIs were adjusted to share the texture directory. [Creator release](https://quaternius.com/packs/modularscifimegakit.html) · [Publisher download](https://opengameart.org/sites/default/files/modular_scifi_megakitstandard.zip)

Measurements include node transforms at authored scale. Dimensions are X × Y × Z in metres. The final count on each line gives triangles with collapsed or near-zero UV area (absolute doubled UV area below 1e−10). Every shipped kit primitive has UV0. Thin seams and small surfaces on the listed modules merit review during final lighting.

- `"assets/kit/glTF/Columns/Column_Pipes.gltf"` and `"assets/kit/glTF/Columns/Column_Pipes.bin"` — vertical service piping. 6,480 triangles, 0.87 × 5.00 × 0.87 m, 392 collapsed UV triangles.
- `"assets/kit/glTF/Platforms/Door_Frame_A.gltf"` and `"assets/kit/glTF/Platforms/Door_Frame_A.bin"` — modular door surround. 196 triangles, 4.87 × 5.16 × 0.93 m, 8 collapsed UV triangles.
- `"assets/kit/glTF/Platforms/Door_Metal.gltf"` and `"assets/kit/glTF/Platforms/Door_Metal.bin"` — sliding leaf. 16 triangles, 2.11 × 4.05 × 0.10 m, 1 collapsed UV triangles.
- `"assets/kit/glTF/Platforms/Platform_Metal.gltf"` and `"assets/kit/glTF/Platforms/Platform_Metal.bin"` — floor and inverted ceiling panel. 8 triangles, 4.00 × 0.00 × 4.00 m, 0 collapsed UV triangles.
- `"assets/kit/glTF/Props/Prop_Chest.gltf"` and `"assets/kit/glTF/Props/Prop_Chest.bin"` — hinged storage chest, shown closed. 324 triangles, 1.50 × 0.73 × 0.75 m, 12 collapsed UV triangles.
- `"assets/kit/glTF/Props/Prop_Computer.gltf"` and `"assets/kit/glTF/Props/Prop_Computer.bin"` — freestanding console. 519 triangles, 0.74 × 1.59 × 0.56 m, 0 collapsed UV triangles.
- `"assets/kit/glTF/Props/Prop_Crate3.gltf"` and `"assets/kit/glTF/Props/Prop_Crate3.bin"` — transport crate. 204 triangles, 1.00 × 1.00 × 1.00 m, 0 collapsed UV triangles.
- `"assets/kit/glTF/Props/Prop_ItemHolder.gltf"` and `"assets/kit/glTF/Props/Prop_ItemHolder.bin"` — socket pedestal. 198 triangles, 0.82 × 0.44 × 0.73 m, 6 collapsed UV triangles.
- `"assets/kit/glTF/Props/Prop_Light_Wide.gltf"` and `"assets/kit/glTF/Props/Prop_Light_Wide.bin"` — strip fixture housing. 160 triangles, 1.32 × 0.18 × 0.45 m, 15 collapsed UV triangles.
- `"assets/kit/glTF/Walls/WallAstra_Straight.gltf"` and `"assets/kit/glTF/Walls/WallAstra_Straight.bin"` — straight laboratory wall. 355 triangles, 1.21 × 3.03 × 4.00 m, 53 collapsed UV triangles.

### Shared kit textures

Directory `"assets/kit/Textures/"`. Each line names the standard glTF fallback and its native 1K mipmapped KTX2 derivative. Both are credited to Quaternius under CC0 as above. Source PNGs were reduced to 1K. Each group below identifies the models that reference the image.

- `"T_Decals.png"` / `"T_Decals.ktx2"` — Door_Frame_A, Prop_Computer, Prop_ItemHolder, WallAstra_Straight.
- `"T_PaddedWall_BaseColor.png"` / `"T_PaddedWall_BaseColor.ktx2"` — Column_Pipes.
- `"T_PaddedWall_Normal.png"` / `"T_PaddedWall_Normal.ktx2"` — Column_Pipes.
- `"T_PaddedWall_ORM.png"` / `"T_PaddedWall_ORM.ktx2"` — Column_Pipes.
- `"T_Trim_01_BaseColor_Red.png"` / `"T_Trim_01_BaseColor_Red.ktx2"` — Column_Pipes, Door_Frame_A, Door_Metal, Prop_Chest, Prop_Computer, Prop_ItemHolder, Prop_Light_Wide, WallAstra_Straight.
- `"T_Trim_01_Normal.png"` / `"T_Trim_01_Normal.ktx2"` — Column_Pipes, Door_Frame_A, Door_Metal, Prop_Chest, Prop_Computer, Prop_ItemHolder, Prop_Light_Wide, WallAstra_Straight.
- `"T_Trim_01_ORM.png"` / `"T_Trim_01_ORM.ktx2"` — Column_Pipes, Door_Frame_A, Door_Metal, Prop_Chest, Prop_Computer, Prop_ItemHolder, Prop_Light_Wide, WallAstra_Straight.
- `"T_Trim_02_BaseColor_Red.png"` / `"T_Trim_02_BaseColor_Red.ktx2"` — Column_Pipes, Door_Frame_A, Door_Metal, Platform_Metal, Prop_Chest, Prop_Crate3, WallAstra_Straight.
- `"T_Trim_02_Normal.png"` / `"T_Trim_02_Normal.ktx2"` — Column_Pipes, Door_Frame_A, Door_Metal, Platform_Metal, Prop_Chest, Prop_Crate3, WallAstra_Straight.
- `"T_Trim_02_ORM.png"` / `"T_Trim_02_ORM.ktx2"` — Column_Pipes, Door_Frame_A, Door_Metal, Platform_Metal, Prop_Chest, Prop_Crate3, WallAstra_Straight.
- `"T_Trim_03_BaseColor.png"` / `"T_Trim_03_BaseColor.ktx2"` — WallAstra_Straight.
- `"T_Trim_03_Cables.png"` / `"T_Trim_03_Cables.ktx2"` — WallAstra_Straight.
- `"T_Trim_03_Normal.png"` / `"T_Trim_03_Normal.ktx2"` — WallAstra_Straight.
- `"T_Trim_03_ORM.png"` / `"T_Trim_03_ORM.ktx2"` — WallAstra_Straight.

## Material references

Base colour is sRGB BC7, tangent-space normals are linear BC5 and packed data is linear BC7. Every KTX2 here has 11 levels and a 1024 × 1024 base. The material inspection level uses all four sets. Proposed chamber placements are given below.

### Concrete Floor 02

Directory `"assets/surfaces/concrete_floor_02/"`. Intended for exposed slab. Credit “Concrete Floor 02 by Rob Tuytel, Poly Haven, CC0.” [Publisher](https://polyhaven.com/a/concrete_floor_02)

- `"concrete_floor_02_diff_1k.jpg"` / `"concrete_floor_02_diff_1k.ktx2"` — Diffuse. [Source file](https://dl.polyhaven.org/file/ph-assets/Textures/jpg/1k/concrete_floor_02/concrete_floor_02_diff_1k.jpg)
- `"concrete_floor_02_nor_gl_1k.png"` / `"concrete_floor_02_nor_gl_1k.ktx2"` — nor_gl. [Source file](https://dl.polyhaven.org/file/ph-assets/Textures/png/1k/concrete_floor_02/concrete_floor_02_nor_gl_1k.png)
- `"concrete_floor_02_arm_1k.png"` / `"concrete_floor_02_arm_1k.ktx2"` — arm. [Source file](https://dl.polyhaven.org/file/ph-assets/Textures/png/1k/concrete_floor_02/concrete_floor_02_arm_1k.png)

### Blue Metal Plate

Directory `"assets/surfaces/blue_metal_plate/"`. Intended for painted service panel. Credit “Blue Metal Plate by Rob Tuytel, Poly Haven, CC0.” [Publisher](https://polyhaven.com/a/blue_metal_plate)

- `"blue_metal_plate_diff_1k.jpg"` / `"blue_metal_plate_diff_1k.ktx2"` — Diffuse. [Source file](https://dl.polyhaven.org/file/ph-assets/Textures/jpg/1k/blue_metal_plate/blue_metal_plate_diff_1k.jpg)
- `"blue_metal_plate_nor_gl_1k.png"` / `"blue_metal_plate_nor_gl_1k.ktx2"` — nor_gl. [Source file](https://dl.polyhaven.org/file/ph-assets/Textures/png/1k/blue_metal_plate/blue_metal_plate_nor_gl_1k.png)
- `"blue_metal_plate_arm_1k.png"` / `"blue_metal_plate_arm_1k.ktx2"` — arm. [Source file](https://dl.polyhaven.org/file/ph-assets/Textures/png/1k/blue_metal_plate/blue_metal_plate_arm_1k.png)

### Interior Tiles

Directory `"assets/surfaces/interior_tiles/"`. Intended for washable tiled floor. Credit “Interior Tiles by Charlotte Baglioni, Poly Haven, CC0.” [Publisher](https://polyhaven.com/a/interior_tiles)

- `"interior_tiles_diff_1k.jpg"` / `"interior_tiles_diff_1k.ktx2"` — Diffuse. [Source file](https://dl.polyhaven.org/file/ph-assets/Textures/jpg/1k/interior_tiles/interior_tiles_diff_1k.jpg)
- `"interior_tiles_nor_gl_1k.png"` / `"interior_tiles_nor_gl_1k.ktx2"` — nor_gl. [Source file](https://dl.polyhaven.org/file/ph-assets/Textures/png/1k/interior_tiles/interior_tiles_nor_gl_1k.png)
- `"interior_tiles_arm_1k.png"` / `"interior_tiles_arm_1k.ktx2"` — arm. [Source file](https://dl.polyhaven.org/file/ph-assets/Textures/png/1k/interior_tiles/interior_tiles_arm_1k.png)

### Brushed steel

Directory `"assets/surfaces/Metal009/"`. Intended for unpainted steel trim and equipment faces. Credit “Metal 009 by ambientCG / Lennart Demes, CC0.” Colour and OpenGL normal are selected from the 1K material. ORM combines constant white occlusion, source roughness and source metalness. [Publisher](https://ambientcg.com/view?id=Metal009) · [Source material](https://ambientcg.com/get?file=Metal009_1K-JPG.zip)

- `"Metal009_Color.jpg"` / `"Metal009_Color.ktx2"`.
- `"Metal009_NormalGL.jpg"` / `"Metal009_NormalGL.ktx2"`.
- `"Metal009_ORM.png"` / `"Metal009_ORM.ktx2"`.

## Indoor environments

These Radiance RGBE images are staged for item 4 reflection and irradiance work.

- `"assets/environments/workshop/workshop_1k.hdr"` — 1,759,482 bytes. Credit “Workshop by Dimitrios Savva, Jarod Guest, Poly Haven, CC0.” [Publisher](https://polyhaven.com/a/workshop) · [Source file](https://dl.polyhaven.org/file/ph-assets/HDRIs/hdr/1k/workshop_1k.hdr)
- `"assets/environments/empty_workshop/empty_workshop_1k.hdr"` — 1,719,455 bytes. Credit “Empty Workshop by Sergej Majboroda, Poly Haven, CC0.” [Publisher](https://polyhaven.com/a/empty_workshop) · [Source file](https://dl.polyhaven.org/file/ph-assets/HDRIs/hdr/1k/empty_workshop_1k.hdr)

## Project-authored diagnostics

Created in this repository for inspection. The project-authored meshes and block label artwork are provided under CC0. The swatch material images retain their credits above.

- `"assets/inspection/materials.gltf"` — four reference quads with a translated parent, ORM and an emissive channel check.
- `"assets/inspection/temporary_cabinet.glb"` — temporary twelve-triangle block with an embedded, labelled PNG.
- `"assets/inspection/temporary_generator.glb"` — temporary twelve-triangle block with an embedded, labelled PNG.
- `"assets/inspection/temporary_locker.glb"` — temporary twelve-triangle block with an embedded, labelled PNG.
- `"assets/inspection/temporary_portal.glb"` — temporary twelve-triangle block with an embedded, labelled PNG.

The data layouts are `"assets/levels/foundation.json"` and `"assets/levels/materials.json"`.

- `"assets/ui/camera-status.png"` — project-authored four-state status atlas, rasterized locally with the installed Windows Segoe UI Semibold font. Used by both builds for the capture and fly/walk indicator. Only the rendered label artwork is distributed.

### Stage 2A project-authored fixtures

- `assets/inspection/test_{key,button,switch,cover,mount,marker}.glb` — original local meshes, project author REALITY SHIFT, project-owned, no external URL or third-party attribution. Used on the TEST entities in the foundation chamber. Dimensions are in metres. Untextured flat normals and metallic-roughness factors supply the materials.
- `assets/ui/thermal-scale.png` and `assets/ui/depth-scale.png` — original local scale artwork, project author REALITY SHIFT, project-owned, no external URL or third-party attribution. Used by the thermal and depth HUD.

- `assets/ui/edit-font.png` — original 5×7 pixel alphabet drawn for the edit panel. Project author REALITY SHIFT, CC0, no external source or attribution required.

## G5C chamber hardware

Geometry, collider data and actuated parts by the REALITY SHIFT project, distributed under CC0. Suggested credit “Chamber hardware by REALITY SHIFT.” All are original procedural assets. The former inspection blocks above remain in the historical asset directory. [Generator and source recipes](tools/room_props.py)

Each identifier below names three files `assets/props/<id>.0.glb`, `.1.glb` and `.2.glb` (near, medium and far) and one `assets/props/<id>.json` descriptor. Instances and puzzle signals are in the [foundation chamber](assets/levels/foundation.json).

- `security_door`, `switch_panel`, `service_panel` — security alcove, thermal interlock and wire contact.
- `cabinet`, `pass_key`, `locker` — three archive units, the first unit's key, and the equipment locker.
- `pedestal`, `generator` — square gauge pedestal and sphere intake.
- `container`, `energy_cell` — sealed transfer case with a mode-revealed core.
- `portal`, `stabilizer`, `bridge_bay` — transit ring, wire-only cylinder receiver and pit platforms.
- `assets/props/nameplates.png` and `nameplates.ktx2` — original 1K enamel identification atlas, BC7 sRGB with mipmaps. Art and pixel alphabet by REALITY SHIFT, CC0. Used on twelve prop families. [Source](tools/room_props.py)
- Metal 009 by ambientCG / Lennart Demes, CC0. The shared 1K base colour (BC7 sRGB), tangent normal (BC5) and ORM (BC7 linear) listed above supply the prop surface finish. [Publisher](https://ambientcg.com/view?id=Metal009)
- `assets/props/liner_Color.png`, `liner_ORM.png` and their KTX2 counterparts — 1K recessed-panel variants derived from ambientCG Metal 009. REALITY SHIFT adds deterministic edge grime, roughness and cavity occlusion for the cabinet, locker, transfer case and pit liner. CC0. [Original surface](https://ambientcg.com/view?id=Metal009)

## G6 chamber architecture

- `assets/props/g6_archive.0.glb` and `g6_works.0.glb` — original metre-scale interiors by REALITY SHIFT, CC0. Cabinet hardware and signs reuse the G5C workshop materials above. [Generator](tools/chambers.py)
- The archive flooring reuses Poly Haven Interior Tiles, and the boiler shell reuses Poly Haven Concrete Floor 02. The remaining hardware uses ambientCG Metal009. Source authors and attribution are recorded with the existing 1K surface sets above. [Interior Tiles](https://polyhaven.com/a/interior_tiles) · [Concrete Floor 02](https://polyhaven.com/a/concrete_floor_02)
- Rain skyline, motes, steam, sparks and furnace animation are project-authored shader effects by REALITY SHIFT, CC0.
- `g6_sample_tote.0.glb` and `g6_grate.0.glb` are instanced CC0 workshop pieces by REALITY SHIFT. Both use the existing Metal009 material. [Generator](tools/chambers.py)

- `assets/props/g7_observatory.0.glb` covers the Void Chamber decks, shaft ribs, suspension fragments and rift bezel. Original geometry and nebula/aurora shader by REALITY SHIFT, CC0. Reuses the staged 1K Metal009 BC material by ambientCG / Lennart Demes. [Generator](tools/chambers.py) · [Surface source](https://ambientcg.com/view?id=Metal009)
