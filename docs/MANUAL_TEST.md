# Manual test checklist

Run from PowerShell in the opened project folder. Both executables discover `"assets/"` and `"shaders/"` by walking up from the executable. Keep those directories with the build.

- [ ] Launch `& ".\build\Release\RealityShift.exe"`. The terminal should name the RTX 3060. The viewport should show a console, chest, crate and pedestal on the inspection platform.
- [ ] Move with **W/A/S/D** and look with the mouse. **Q/E** descend/ascend in fly mode. **Left Shift** accelerates. Diagonals should run at the same speed as a single axis. **G** toggles level walking and flight. Walking holds the current height. Collision and gravity belong to the later physics work.
- [ ] Press **Tab** to release the mouse, then again to capture it. Alt-tab away and back while moving. Movement should stop on focus loss. Recapture with **Tab**. Check small mouse movements and fast turns by hand for perceived latency and discontinuities.
- [ ] Resize the window, minimize, restore and press **F11** twice. Borderless mode should fill the monitor and restore the previous position and dimensions on return. The scene projection should follow the framebuffer aspect.
- [ ] Press **V** to toggle VSync and **F** to cycle the cap through 60, 90, 120, 144 and uncapped. VSync can limit the achieved refresh rate independently of the cap.
- [ ] Run `& ".\build\Debug\RealityShift.exe"`. Press **Tab** and use **Asset preview pass** to hide and restore the geometry. The scene draw count should switch between 0 and 32. Inspect the graph, P99, 1% low, GPU P99 and triangle count after warm-up.
- [ ] Run `& ".\build\Debug\RealityShift.exe" --level "materials.json"`. From left to right the samples are concrete, blue painted plate, tiles and brushed steel. Compare **Base colour**, **World normal** and **AO / rough / metal**. In **Emissive**, only the second panel should emit. Four scene draws and eight triangles are expected.
- [ ] In the default level, turn around to inspect the four temporary blocks. Their faces identify the cabinet, locker, generator and portal art requests.
- [ ] Press **F12**. A timestamped PNG, including the overlay in Debug, appears under `"build/screenshots/"`. For a repeatable capture run `& ".\build\Debug\RealityShift.exe" --borderless --no-vsync --cap 144 --warmup 240 --frames 1800 --capture`. A synchronous readback occurs for the capture.
- [ ] Press **Esc** to quit. Check the final framebuffer dimensions, scene statistics and `gl_errors=0` in the terminal. Launch again with `--profile` to write per-frame CPU timing phases under `"build/"`. Use a separate run from screenshots for performance diagnosis.
- [ ] Rebuild each configuration using `& ".\build.cmd" Debug` and `& ".\build.cmd" Release`. Run `python -B "tools/audit_kit.py"` to reproduce the mesh audit.

Hardware responsiveness, subjective image quality and external 1440p display presentation require a person at the target display. The stage report identifies the automated checks and measured settings.

