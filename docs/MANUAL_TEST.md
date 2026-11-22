# Manual test checklist

Run from PowerShell in the opened project folder. Both executables discover `"assets/"` and `"shaders/"` by walking up from the executable. Keep those directories with the build.

## Controls

Launch the interactive build with `& ".\build\Release\RealityShift.exe"` and no arguments. The separate `--benchmark-1080` mode locks the inspection view for repeatable measurements.

Both builds start with **MOUSE FREE | FLY** in the lower-left corner. Click the game window to give it keyboard focus, then press and release **Tab** once. Wait for **MOUSE CAPTURED | FLY** before moving. The same indicator is visible in borderless fullscreen.

- **Tab** toggles capture. Captured mouse motion turns the camera. Releasing the mouse makes the debug controls interactive and stops movement.
- **W / S** move forward / backward. **A / D** strafe left / right. **Left Shift** increases movement speed from 2.4 to 7 metres per second. Diagonal movement is normalized.
- **Left Ctrl / E** descend / ascend in **FLY**. **G** switches between **FLY** and **WALK**. Walk holds the current height and projects forward movement onto the horizontal plane.
- **F11** toggles borderless fullscreen and restores the previous window placement.
- **V** toggles VSync. **F** cycles the frame cap through 60, 90, 120, 144 and uncapped.
- **F12** saves a PNG under `"screenshots/"`. The capture line in the console includes camera position, yaw, pitch, capture state, raw registration and camera mode.
- **Esc** exits. Switching applications releases capture immediately. Click the game and press **Tab** to recapture.

- **1 / 2 / 3 / 4** select Wire / Thermal / X-ray / Depth. **Q** restores Normal. **[ / ]** decrease / increase wire width.

## Stage 2A view checks

- [ ] From spawn, look toward the far wall. Press **1** and find the green wireframe button behind the left inspection cover. Change line thickness with the brackets.
- [ ] Press **2**. On the right mounting rail, the three switches progress left to right from 35 to 55 to 80 °C. Compare them with the scale and inspect the subtle shimmer and hot bloom up close.
- [ ] Face the cabinet at **(−5, 0.5, 3)** from the aisle. Press **3**. Check the cyan key through the cabinet and inspect the rim at a grazing angle. Put the neighbouring opaque locker between the camera and the key and check that it occludes the key.
- [ ] Press **4**. Near surfaces are pale, distant surfaces dark. Each contour marks one metre of axial depth. Find the raised diamond at the left end of the switch rail.
- [ ] Press **Q**. Confirm the key, inspection button and depth marker disappear. Repeat the four keys quickly, ending with Q. Check that the camera stays put and Normal returns after a single dissolve.
- [ ] In each settled mode press **F12**. Open the corresponding `screenshots/<mode>-<timestamp>.png` and check the view and legend. For AC acceptance run the same High path with `--bench --preset High --mode N` for N = 0 through 4 and compare `mode_gpu_ms` with 8 ms.

**Input ownership.** Tab and F11 are reserved game controls. In free mode, ImGui can take mouse and keyboard input, including text editing. In captured mode, the game reads GLFW's focused key state and relative cursor events, and the debug overlay is read-only. On Windows the game checks that the raw mouse registration targets its own window. If registration fails, GLFW's disabled-cursor relative motion remains available.

## Verified on the target laptop

Release registered the raw mouse to the game window. The control test moved the camera with each WASD key, changed height in Fly using the original Stage 1 bindings, sprinted, switched to Walk and confirmed that W produced zero displacement while the cursor was free. F11 changed the client from 1000 × 720 to 1920 × 1080 and restored the original size. In Debug, Tab transferred input from the active ImGui cap editor to the camera. Relative mouse input turned the view by 48° horizontally and 32° vertically, and W moved it 0.96 m. The editor accepted input again after release. [Captured HUD states](measurements/camera-states.png) · [Release input readings](measurements/camera-Release.log) · [Debug input readings](measurements/camera-Debug.log)

## Chamber and renderer toggles

With the cursor free in Debug, expand **Renderer**. Toggle one control at a time and restore it. Choose Ultra for the visual reference and High for the reduced-cost path.

- [ ] Identify the cool spot, warm point, red emergency point, directional fill and two ceiling strips. Toggle **Direct lights**, **Environment lighting** and **PBR**. The strips remain emissive when direct lighting is disabled.
- [ ] Toggle **Shadows** and inspect both **Shadow view** options. Walk around the crate and look for acne, leaking and flicker. Camera movement alone should reuse the maps.
- [ ] Toggle **GTAO** and **Contact shadows** separately at the bases of props. Toggle **Tile culling**; visible lighting should agree across the two paths.
- [ ] Toggle **Floor SSR** and **Room reflections** on the glossy floor. Strafe sideways and check reflection edges and the transition to the probe. SSR is off on Low.
- [ ] Toggle **Volumetric fog**, **Bloom** and **Auto exposure** near the warm light. Check shaft softness, bright detail and exposure settling. Fog is off on Low and Medium.
- [ ] Toggle **Refractive glass** in front of the crate. Compare straight edges behind the pane while moving sideways, then view the pane at a grazing angle.
- [ ] Toggle **MSAA**, **ACES**, **Vignette**, **Film grain**, **Chromatic aberration** and **Grading LUT**. Check edge stability and clue legibility. Check all four labelled placeholder blocks.

## Manual checks

- [ ] Launch `& ".\build\Release\RealityShift.exe"`. Confirm the terminal reports the RTX 3060 and the lower-left indicator says **MOUSE FREE | FLY**.
- [ ] Press Tab once and confirm **MOUSE CAPTURED**. Look left/right/up/down. Check W, A, S and D individually, then release each key. Try Left Ctrl/E in both modes and check the **FLY / WALK** indicator when pressing G.
- [ ] Hold W and switch to another application. Release W there, return to the game and confirm **MOUSE FREE**. Mouse motion and W should have no effect until the next Tab. Recapture and move again.
- [ ] In Debug, release the cursor and edit the frame-cap widget. Press Tab to capture even while the widget has focus. Move and turn with the pointer over the overlay. Press Tab again and confirm the widget accepts input.
- [ ] Resize the window, minimize and restore, then toggle F11 twice. Confirm the projection follows the framebuffer and the capture indicator stays visible.
- [ ] Toggle VSync with V and cycle the cap with F. Use AC power for acceptance measurements.
- [ ] Run `& ".\build\Debug\RealityShift.exe"`. With **MOUSE FREE** visible, use **Asset preview pass** to hide and restore the geometry. Disabling the pass should give zero opaque draws. When enabled, visible draws depend on the camera frustum and instance groups. Inspect the graph, P99, 1% low, GPU P99 and triangle count after warm-up.
- [ ] Run `& ".\build\Debug\RealityShift.exe" --level "materials.json"`. From left to right the samples are concrete, blue painted plate, tiles and brushed steel. Compare **Base colour**, **World normal** and **AO / rough / metal**. In **Emissive**, only the second panel should emit. Four scene draws and eight triangles are expected.
- [ ] In the default level, turn around to inspect the four temporary blocks. Their faces identify the cabinet, locker, generator and portal art requests.
- [ ] Press **F12**. A timestamped PNG, including the overlay in Debug, appears under `"screenshots/"`. For a repeatable capture run `& ".\build\Debug\RealityShift.exe" --borderless --no-vsync --cap 144 --warmup 240 --frames 1800 --capture`. A synchronous readback occurs for the capture.
- [ ] Press **Esc** to quit. Check the final framebuffer dimensions, scene statistics and `gl_errors=0` in the terminal. Launch again with `--profile` to write per-frame CPU timing phases under `"build/"`. Use a separate run from screenshots for performance diagnosis.
- [ ] Rebuild each configuration using `& ".\build.cmd" Debug` and `& ".\build.cmd" Release`. Run `python -B "tools/audit_kit.py"` to reproduce the mesh audit.

The optional Windows regression check launches its own game window and needs foreground input. Run `python -B "tools/check_camera_input.py" Release` and repeat with `Debug --overlay-only` to exercise a focused ImGui editor. The check saves F12 frames in the normal screenshot directory and compares positions, orientation and input state.

Hardware responsiveness, subjective image quality and external 1440p display presentation require a person at the target display. The stage report identifies the automated checks and measured settings.
