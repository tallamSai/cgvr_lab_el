# Frame pacing and camera verification

The acceptance threshold is a 1% low above 100 FPS on the current asset-inspection scene. All scored runs used the Release executable, a native 1920 × 1080 framebuffer and the same stationary camera, 32 scene draws and 8,516 triangles. A and G preserve the original limiter inside the measurement harness. B through E are isolated diagnostic variants. F and H use the same shipping executable. Each ran for at least three measured minutes after 480 warm-up frames. The window-size guard rejects a resized or minimized benchmark. No screenshots were taken during the measured intervals.

## Results

Average FPS is frame count divided by total elapsed time. The 1% low is 1000 divided by the arithmetic mean duration in milliseconds of the slowest ceil(N/100) frame intervals. Both use every retained frame. Focus is the fraction of samples for which GLFW reported keyboard focus. The laptop stayed on battery at 60 Hz for A through H. The earlier AC run used 144 Hz. The selected cap was 144 FPS except where indicated. A second VSync-on confirmation run was stopped at the user’s request and excluded.

| Run | Change | Seconds | Avg FPS | 1% low FPS | Median swap ms | Median cap wait ms | Focus |
|---|---|---:|---:|---:|---:|---:|---:|
| AC | Original limiter, earlier AC baseline, 144 Hz | 187.9 | 141.05 | 96.04 | 0.069 | 6.8546 | 88% |
| A | Original limiter, interval 0, battery baseline | 182.2 | 30.00 | 26.33 | 33.206 | 0.0005 | 100% |
| B | Adaptive hybrid, interval 0 | 182.0 | 30.00 | 26.45 | 32.837 | 0.0006 | 10% |
| C | B with multimedia timer resolution set to 1 ms | 182.2 | 30.00 | 20.57 | 33.123 | 0.0006 | 80% |
| D | C with interval 1, background compilation during part of sample | 182.1 | 30.00 | 20.91 | 32.535 | 0.0006 | 50% |
| E | C with interval 0 and one prior-frame GPU fence | 182.1 | 29.98 | 17.49 | 22.238 | 0.0024 | 4% |
| F | Shipping controls, HUD and poll-inclusive deadline, interval 0 | 182.2 | 29.99 | 20.06 | 31.370 | 0.0019 | 18% |
| G | Original limiter, interval 0, 24 FPS cap | 182.1 | 23.84 | 16.27 | 0.097 | 41.5333 | 5% |
| H | Shipping build, interval 0, 24 FPS cap | 182.2 | 23.99 | 22.48 | 0.092 | 41.5137 | 2% |

### Ten longest frame intervals, descending

- **AC**  90.99, 69.61, 41.34, 38.94, 30.97, 25.15, 24.70, 21.86, 19.50, 19.49 ms.
- **A**  78.30, 77.47, 59.73, 50.49, 47.13, 42.79, 40.93, 40.28, 35.98, 35.85 ms.
- **B**  78.14, 63.07, 58.52, 53.78, 44.44, 42.44, 41.53, 40.44, 37.14, 36.94 ms.
- **C**  84.84, 67.24, 65.55, 56.03, 48.10, 48.09, 47.85, 47.84, 47.67, 47.59 ms.
- **D**  76.73, 50.87, 48.51, 48.07, 48.02, 48.02, 47.98, 47.93, 47.80, 47.80 ms.
- **E**  93.44, 85.93, 83.93, 78.68, 70.82, 70.12, 61.02, 55.64, 55.11, 55.08 ms.
- **F**  91.57, 75.85, 72.61, 67.37, 58.35, 48.99, 48.47, 48.38, 48.18, 48.17 ms.
- **G**  123.75, 112.83, 106.93, 104.40, 99.68, 90.62, 84.81, 84.29, 83.54, 81.91 ms.
- **H**  85.02, 56.37, 52.84, 49.69, 49.30, 48.42, 46.08, 45.25, 43.64, 43.13 ms.

The phase columns measure the application's wall time. For a long start-to-start interval on row N, inspect the phases on row N−1. A swap-return interval measures time between completed GLFW swaps. Scene GPU timestamps arrive asynchronously from an older frame and cover the clear and mesh draws. They exclude the HUD, desktop composition and presentation. The summary preserves both interval distributions, process I/O counts, binary hashes where recorded and each trial's frame count. [Summaries, logs and traced phases](measurements/summary.json)

## What limits the result

**The shipping build missed the 100 FPS 1% low threshold on battery.** Run F averaged 29.99 FPS with a 20.06 FPS 1% low. The original battery run averaged 30.00 FPS with a 26.33 FPS low. In F, 99.62% of calls to swap buffers alone exceeded the entire 10 ms frame budget. The median swap took 31.37 ms. The median scene GPU query was 0.893 ms and the limiter spent 0.0019 ms at the median. The renderer and limiter cannot recover the time already spent inside swap. Focused intervals in F averaged 30.02 FPS and unfocused intervals averaged 29.98 FPS. Every interval in battery baseline A was focused.

Individual spikes also occurred during event processing. F's longest 91.57 ms interval included 91.25 ms in the event-poll region, 0.27 ms in swap and 0.0014 ms in the limiter. Its longest individual swap was 58.30 ms. In the earlier AC run the worst 90.99 ms frame included 90.95 ms in swap, reproducing the previously reported 62 ms type of stall. These wall clocks include time the OS might have descheduled the application. The varying desktop focus and background activity limit comparisons between the tails of individual runs. The slower final 1% low is reported as measured.

The context identified **NVIDIA GeForce RTX 3060 Laptop GPU/PCIe/SSE2**, OpenGL 4.5, driver 566.07. MSVC dumpbin found the exported data symbol `NvOptimusEnablement` at RVA 0x0012C000. Runtime lookup in the same final executable read the value **1**. Windows reported that the AMD adapter drives the 1920 × 1080 internal panel at 60 Hz on battery. The earlier AC run used 144 Hz and averaged 141.05 FPS, with a 96.04 FPS 1% low. An interrupted 172-second AC candidate run was excluded. A matched final AC run remains unmeasured.

The sustained battery limit is at the presentation boundary across both requested WGL intervals. The panel can display at most 60 distinct frames each second in this mode. The captured software timings establish the roughly 30 FPS application cadence but cannot identify which private driver or compositor policy selected it. Read-only driver profile inspection exposed no app-specific cap value. The installed PresentMon executable returned exit code 1 and supplied no display-event trace. Physical scanout intervals therefore remain unverified. Driver and power settings were left as found.

With the cap deliberately lowered to 24 FPS, presentation stopped consuming most of the frame. Median swap fell below 0.10 ms and the cap spent about 41.5 ms waiting. In this pair the original code achieved 23.84 FPS average and a 16.27 FPS low. The shipping code achieved 23.99 FPS average and a 22.48 FPS low. Its worst interval fell from 123.75 to 85.02 ms. This checks the cap when it controls the cadence. The 100 FPS acceptance decision uses the 144-cap results above.

## Changes and checks

- The limiter arms a Windows high-resolution waitable timer, sleeps until shortly before an absolute deadline, then uses a processor pause for the remaining fraction of a millisecond. It adjusts the final spin allowance from measured wake overshoot, bounds it to 0.12–0.45 ms and at most one tenth of a frame, and resets the schedule after a long stall. It counts event dispatch against the frame budget. The original code already used a hybrid wait in normal operation, but timer creation or arming failure could make it spin the entire remaining interval. The new path reports timer failure and supports the ordinary waitable-timer fallback.
- B and C isolate a successful scoped `timeBeginPeriod(1)` call. It did not release the 30 FPS limit. The shipping code requests that resolution only when an active cap has to use the legacy timer. It pairs each successful request with `timeEndPeriod(1)` on cap change, uncapping, minimize or shutdown. This laptop exercised the high-resolution path. [Microsoft timer resolution](https://learn.microsoft.com/en-us/windows/win32/api/timeapi/nf-timeapi-timebeginperiod)
- The game requests the interval on the current GL context at startup and when VSync changes. WGL readback returned 0 with VSync off and 1 with it on. The implementation can still block at presentation with interval 0. [WGL swap control specification](https://registry.khronos.org/OpenGL/extensions/EXT/WGL_EXT_swap_control.txt)
- E inserts a fence immediately before swap and waits for the previous frame's GL work before the next event poll. It tests one outstanding scene. The fence trial averaged 29.98 FPS, with a 17.49 FPS low against 20.57 FPS in C. The shipping path keeps asynchronous submission without a fence wait or `glFinish`. A scene fence can observe rendering completion, while the separate display path determines presentation.
- The Release steady-state source audit covered input, simulation, draw submission, the HUD, query retrieval and trace recording. These use cached resources, stack values and preallocated storage. The raw-device query allocates only on capture transitions. GLFW can grow its buffer for a larger raw input packet. Asset loading and shader compilation precede measurement. Explicit F12 readback, exception diagnostics and post-loop CSV writing are separate I/O paths. The process I/O counters include runtime and driver operations, and the A–E harness can include a shutdown print in its write count. F reported zero process reads and 24 process writes over 5,463 measured frames. There was no application log output between warm-up and shutdown. These counters cannot attribute the writes to files. Allocation behavior inside the driver was outside the source audit.

## Reproduce

From the opened workspace, run `& ".\build.cmd" Release`. For a 144 FPS cap use `& ".\build\Release\RealityShift.exe" --benchmark-1080 --no-vsync --cap 144 --warmup 480 --frames 27000 --profile`. This takes about three minutes at the cap and longer when presentation is slower. Read the printed trace path. Run `python -B "tools/pacing_report.py" "docs/measurements/F.csv.gz"` to recompute the shipping run from the archived samples. Record power source and refresh rate with each comparison.

## Camera verification

The previous constructor captured the mouse at launch. On a focused startup the first Tab released it, which made both look and WASD appear unresponsive. Both builds now start visibly free. Tab requests disabled-cursor mode for the focused window, enables raw mouse motion and checks Windows' registered mouse usage and target HWND. Focus loss releases capture and clears pending deltas and key edges. Movement reads GLFW's focused key state on each simulation tick.

In Release the foreground input test verified raw registration, relative mouse motion, W/S/A/D individually, E/Q, left Shift, fly/walk, release on minimize, zero displacement from W while free, movement on recapture and explicit release. F11 changed the client from 1000 × 720 to 1920 × 1080 and restored 1000 × 720. Four screenshots confirm that the HUD renders the correct capture and mode combinations. [Release camera readings](measurements/camera-Release.log) · [Four HUD states in game](measurements/camera-states.png)

In Debug, Ctrl-clicking the cap editor gave ImGui mouse and keyboard ownership. Tab transferred both to gameplay. Windows relative input then changed yaw from −90° to −42° and pitch from 0° to 32°. W moved the camera from (0.000, 1.450, 4.800) to (0.605, 1.959, 4.255) m. The scene visibly changed in the F12 readback. A second Tab released capture and the editor accepted input again. Both configurations exited with zero OpenGL errors. These functional tests used screenshots and were excluded from the timing scores. Human assessment of pointer feel remains a manual test. [Debug camera readings](measurements/camera-Debug.log) · [Debug capture](measurements/captured-debug.png) · [Controls and manual checklist](MANUAL_TEST.md)

## Workspace size

The project, dependencies, Git history and build/test outputs together occupy about 0.86 GB in decimal units. Assets account for 75.0 MB and the build directory for 150.8 MB. This follow-up used the installed toolchain and cached assets, with zero downloads.
