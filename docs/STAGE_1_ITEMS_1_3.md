# Reality Shift · Stage 1, items 1–3

**Verified 21 November 2026 on the target Windows laptop.** Both Debug and Release built and ran with MSVC x64, Build Tools CMake 3.31.6, Ninja 1.12.1 and the explicitly selected Python 3.12.10 / Jinja2 3.1.6 interpreter. No new system software was installed. The opened workspace was `"G:\CGVR LAB"`. The desktop OpenGL context reported NVIDIA GeForce RTX 3060 Laptop GPU, OpenGL 4.5.0, driver 566.07. The release executable exports NvOptimusEnablement.

Launch `& ".\build\Release\RealityShift.exe"` for the asset inspection layout, or `& ".\build\Debug\RealityShift.exe"` for the instrumentation overlay. The game opens with the cursor free. Press **Tab** to capture it. [Latest input and pacing measurements](FRAME_PACING.md) · [Build guide](BUILD.md) · [Manual tests and screenshot instructions](MANUAL_TEST.md) · [Captured Debug frame](inspection-debug.png)

## What works

- C++17, pinned and SHA-256-checked FetchContent sources, reproducible offline GLAD2 generation, application-relative shader/asset discovery, two build configurations, OpenGL debug messages, DSA geometry/texture upload and a Debug-only ImGui overlay. Release binary inspection found the Optimus export and confirmed the debug overlay label is absent.
- First-person fly and planar movement, raw mouse capture, a keyboard action map, fixed 120 Hz translation with render interpolation, immediate camera orientation, bounded catch-up, borderless fullscreen, resize/minimize handling, VSync and an optional high-resolution frame limiter.
- JSON levels load named glTF/GLB instances with placement transforms. Assimp retains node hierarchies and material channels. CPU import/decoding runs on a worker. GL resource creation stays on the context thread. Image and sampler caches share maps across meshes and preserve colour space. [Pipeline notes](ASSET_PIPELINE.md)
- The default inspection scene loaded 35 nodes, 32 meshes, 45 imported material entries and 18 unique textures. Four embedded PNGs label temporary blocks. Fourteen native compressed textures serve the selected kit. The separate surface scene loaded 12 unique compressed images for four swatches and eight triangles.
- Ten individual CC0 kit models, four 1K PBR surface sets and two 1024 × 512 indoor HDRIs are present. All 26 native KTX2 files passed Khronos validation with 11 mip levels each. Ten are BC7 sRGB, eight BC7 linear and eight BC5 linear. PNG/JPEG source fallbacks are included. [Asset manifest and geometry audit](../ASSETS_MANIFEST.md)

## Performance on the inspection scene

Native borderless **1920 × 1080**, VSync off, 144 FPS cap, stationary camera, 240 warm-up frames followed by 1,800 measured frames per run. Each frame submitted **32 scene draws and 8,516 triangles**. GL error count was zero. The Debug overlay and console use the same sample ring. Frame time includes presentation and the limiter. GPU time uses asynchronous GL timestamp pairs around the clear and geometry pass. It excludes UI, presentation and the cap.

- **Final profiled Release** — 7.050 ms mean frame, 7.262 ms P99, **95.74 FPS 1% low**, 0.333 ms P99 scene GPU.
- **Final profiled Debug** — 7.027 ms mean frame, 7.243 ms P99, **124.61 FPS 1% low**, 0.353 ms P99 scene GPU.
- **Repeatability** — earlier native measurements at the same cap gave Release 1% lows of 68.77 and 87.11 FPS. Two earlier Debug measurements gave 121.64 and 26.91 FPS. Debug percentile calculation was then changed to a single partition, and per-phase tracing was added. Machine load and presentation can vary between measurements.
- **Longest final profiled frame** — Release took 62.32 ms, including 62.15 ms in the call to swap buffers. Debug took 13.94 ms, including 13.39 ms there. These timings locate the wait at the application boundary. Its cause inside the driver, compositor or OS remains unresolved.
- **Dedicated GPU memory** — a separate 1080p Release run returned 114,950,144 bytes (109.6 MiB) in each of three one-second Windows GPU Process Memory dedicated-usage samples for this process, summed across its adapter instances. This is a sampled footprint, not a lifetime peak.

The 1% low is 1000 divided by the mean milliseconds of the slowest ceil(N/100) frame intervals. Rare stalls therefore affect it more than P99. The 1080p High 100+ FPS smoothness target remains open. The final chamber, quality presets and native 1440p presentation require later acceptance runs. Windows constrained the oversized 2560 × 1440 window request to a measured 1920 × 991 framebuffer on this display.

To repeat the profiled run, use `& ".\build\Release\RealityShift.exe" --borderless --no-vsync --cap 144 --warmup 240 --frames 1800 --profile`. Replace Release with Debug for the overlay. The current profiler retains the entire finite run and writes its CPU phase timings after the loop ends. Interactive profiling retains the latest 2,048 frames.

## Verification

- Launched both executable configurations on the RTX 3060. Captured the default geometry and the emissive swatch view. Three non-emitting swatches appeared black in the emissive view.
- Ran the window from a different working directory. Sent keyboard events to that window. F11 entered and restored borderless mode, W moved the camera 1.22 metres, F12 saved a PNG, resize and minimize/restore completed, and Esc exited with zero GL errors. Raw mouse support was reported by GLFW. Subjective feel still needs the manual check.
- Loaded a mixed-format level with nine compressed textures and three external PNG/JPEG fallbacks. Loaded embedded PNGs from GLB. Submitted a malformed native KTX2 in a separate test and observed a named error and nonzero exit.
- Checked every kit file's scene-space dimensions, triangle count, UV0 presence and collapsed UV triangles. The pipe column accounts for 6,480 triangles and has 392 near-zero-area UV triangles. The other affected meshes and counts are recorded in the manifest. A final art pass should inspect the affected faces under production lighting.

## Missing and known issues

Please supply the cabinet, locker, generator and portal-frame assets described in the request sheet. Candidates and licence links are recorded there. Four visibly labelled GLB blocks keep their intended dimensions inspectable. The ceiling sample reuses the 4 m floor module upside down. [Asset request sheet](../MISSING_ASSETS.md)

The current shaders provide a neutral asset preview and channel diagnostics. Items 4–6 remain pending, including cinematic PBR lighting, IBL and HDRI use, quality presets, the optimized renderer and the assembled test chamber. Physics, puzzles and audio are later work. CMake declares Jolt 5.6.0 and miniaudio 0.11.26 with pinned local archives. Their download and integration belong to the physics and audio milestones. The current glTF reader targets static meshes. The pipeline notes list its supported material features.

## Disk use

Rounded decimal MB at handoff, including both build configurations, test outputs and Git history. The working folder occupies about **835 MB**. Assets account for **75.0 MB**. Build outputs and local QA files account for **124.4 MB**, extracted third-party sources and their builds for **454.1 MB**, and downloads plus portable tool caches for **121.5 MB**. All files together fit below the 1.5 GB repo/build allowance, the 3.5 GB asset allowance and the 10 GB workspace ceiling. Git excludes `"build/"`, `"downloads/"` and `"third_party/"`.

Setup, core loop, asset pipeline and timing diagnostics were committed independently. The manual checks cover input feel, the overlay, screenshot capture and rebuilds. [Manual checklist](MANUAL_TEST.md)
