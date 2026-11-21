# Progress

- Item 4A benchmark entry point — built in Release at `3ab9034`. Native 1080p, 45-second timed camera path, percentile summary and process VRAM query implemented. The full AC run is reserved for the owner.

- Item 4A renderer — implemented at `6c7153d`. RGBA16F MSAA, reverse-Z D32F, ACES, GGX PBR, tiled light masks for up to 64 lights, spot and point PCF, cached HDRI convolutions and a box-projected capture of the loaded room. The Debug Renderer panel exposes presets, exposure, feature switches, shadow views and GPU timings.
- Item 4A chamber and handoff — code at `c172113`. Release and Debug built with MSVC. Short High/Release and Ultra/Debug functional runs rendered on the RTX 3060 with zero GL errors. A frame inspection confirmed the corrected reflection bands. The final wall backing was added after that capture.
- Verified separately without rendering a benchmark path: both staged HDRIs have valid on-disk lighting caches (2,326,512 bytes together). A synthetic 100-interval fixture verified one-line output, percentile arithmetic, pass fields and numeric WDDM process dedicated-memory reporting. VRAM is sampled at completion in decimal MB.
- Static shadows and the local probe capture are reused as the camera moves. The global environment cache is persistent; room geometry is captured once per level load.
- Owner acceptance pending: 45-second AC results for High and Ultra, GPU and VRAM targets, moving-camera flicker, shadow acne and wall leakage. No full benchmark was run here.
- From the project root use `& ".\build\Release\RealityShift.exe" --bench --preset High` or replace High with Ultra. Read `"bench_result.txt"` after exit; the next completed run replaces it. Open the Debug Renderer panel to inspect the two shadow maps.
- Outstanding art: cabinet, locker, generator and portal frame. Four labelled blocks remain. [Model specifications](../MISSING_ASSETS.md)
- Workspace 887.1 MB, including 75.0 MB of assets and 173.6 MB in build. No downloads. Part B awaits assignment.
