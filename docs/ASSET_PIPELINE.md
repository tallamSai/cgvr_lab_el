# Importing an inspection level

Use `"assets/levels/foundation.json"` as a layout example. Each JSON model has a display name, an asset-relative glTF or GLB file and a position in metres. Optional three-component scale and XYZ Euler angles in degrees compose as translation × Rz × Ry × Rx × scale. The camera field gives its starting XYZ position. Run a new level with `--level "my-level.json"`. The same executable loads it without recompilation.

Assimp reads triangle primitives and material properties on a worker thread. Each imported node retains its local matrix, its parent index and its accumulated world transform. Multiple mesh references in a glTF share geometry. The renderer publishes the prepared level on the context-owning thread, then releases the CPU staging arrays. Level-wide texture identity includes the canonical path or model-scoped embedded image ID and its colour/data role. Sampler state is cached independently so repeating and clamped instances can share image storage.

The preview supports base colour and emissive sRGB, linear tangentspace normals, G roughness, B metallic and optional separate R occlusion. Two UV sets, material factors, alpha masks, sampler wrap/filter state and double-sided surfaces are supported. The normal inspection channel displays world-space normals. The other diagnostic channels expose base colour, packed material values and emissive contribution. A neutral directional term makes mesh shapes readable in the default view.

## Texture storage

The shipped glTF documents retain standard PNG/JPEG references. A matching `".ktx2"` beside a source image is preferred for its matching role. Each shipped map has 11 mip levels at 1024 square. BC7 sRGB holds colour, BC7 UNORM holds scalar data and BC5 UNORM holds tangent X/Y. The shader reconstructs positive Z before applying the material normal scale. PNG/JPEG fallbacks and embedded GLB images use stb_image, sized immutable storage and generated mipmaps. The sampler sets up to 8× anisotropy on supporting hardware.

The runtime accepts native, single-face 2D KTX2 with no supercompression for these three formats. Basis/UASTC transcoding, arrays and cubemaps are outside this loader. Imported glTF assets with `KHR_texture_basisu` as their only texture source require an offline conversion. The two Radiance HDR files are inputs for the later IBL renderer.

`"tools/cook_textures.py"` takes labelled input filenames. When adding project art, use `"Normal"` or `"nor_gl"` in normal names and `"ORM"` or `"_arm"` for packed maps. Other names select sRGB colour. The script runs the local DirectXTex converter, extracts each block-compressed mip from DDS, wraps it with Khronos `ktx create`, and runs `ktx validate` before replacing the output. Runtime and regular builds use the committed cooked files directly.

For an optional recook, the portable executables are `"downloads/texconv.exe"` and `"downloads/ktx-portable/bin/ktx.exe"`. The approved tool distributions were Microsoft DirectXTex May 2026 (966,480 bytes for texconv) and Khronos KTX Software 4.4.2 (6,417,024 bytes for the Windows distribution). Windows SDK/D3D is used by the offline encoder. The game uses the custom OpenGL renderer. [DirectXTex](https://github.com/microsoft/DirectXTex/releases/tag/may2026) · [KTX Software](https://github.com/KhronosGroup/KTX-Software/releases/tag/v4.4.2)

## Asset acceptance

Run `python "tools/audit_kit.py"` to recompute geometry dimensions in scene space, triangle counts, missing UV sets and collapsed UV triangles. Shared trim sheets deliberately reuse texture regions, so overlap is insufficient to diagnose bad UVs. Inspect the actual surfaces in normal and base-colour modes as well. The mesh audit and asset credits are in `"ASSETS_MANIFEST.md"`.

Current scope is static glTF 2.0 metallic/roughness assets. Animation, skinning, transparent sorting, material extensions such as transmission, KHR_texture_transform and stage 4 physical shading have no playback or rendering contract here. The chest is displayed in its authored rest pose.

