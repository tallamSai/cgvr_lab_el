# Manual test checklist

Run from PowerShell in the opened project folder. Both executables discover `"assets/"` and `"shaders/"` by walking up from the executable. Keep those directories with the build.

## Controls

Launch the interactive build with `& ".\build\Release\RealityShift.exe"` and no arguments. The separate `--benchmark-1080` mode locks the inspection view for repeatable measurements.

Both builds start with **MOUSE FREE | FLY** in the lower-left corner. Click the game window to give it keyboard focus, then press and release **Tab** once. Wait for **MOUSE CAPTURED | FLY** before moving. The same indicator is visible in borderless fullscreen.

- **Tab** toggles capture. Captured mouse motion turns the camera. Releasing the mouse makes the debug controls interactive and stops movement.
- **W / S** move forward / backward. **A / D** strafe left / right. **Left Shift** increases movement speed from 2.4 to 7 metres per second. Diagonal movement is normalized.
- **Left Ctrl / R** descend / ascend in **FLY**. **G** switches between **FLY** and **WALK**. Walk uses a capsule with gravity and smooth acceleration. Space jumps; R ascends in Fly.
- **F11** toggles borderless fullscreen and restores the previous window placement.
- **V** toggles VSync. **C** cycles the frame cap through 60, 90, 120, 144 and uncapped.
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
- [ ] Press Tab once and confirm **MOUSE CAPTURED**. Look left/right/up/down. Check W, A, S and D individually, then release each key. Try Left Ctrl/R in both modes and check the **FLY / WALK** indicator when pressing G.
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

## Geometry editing

Capture with **Tab**, aim the crosshair at a test object within 8 m and press **F** to edit. **F** exits. Releasing capture also exits. View keys **1–4**, **Q** and camera key **G** remain available.

- **X / Y / Z** select a local measurement axis. Wheel changes its size by 10 mm per notch. Hold **Shift** for 1 mm or **Ctrl** for 100 mm. **T + wheel** moves the object by 50 mm along the corresponding world axis.
- **Enter** opens numeric input. Type metres (e.g. 0.400) or centimetres (40cm). **Enter** applies the size to the nearest mm. **Esc** cancels. The allowed range is 0.100 to 4.000 m per axis.
- **A** cycles centre, min-face and max-face anchors. The cyan cross marks the anchor. Aim at a face handle from an oblique angle, hold the left mouse button and move the crosshair. Camera sensitivity is 40% during the drag. Dragging the anchored face pins the opposite face. **Alt** bypasses wheel-step snapping and snap assist while dragging.
- **U** toggles uniform scaling. **V** toggles volume preservation. Activating either turns the other off. While editing, A and V control the editor. **N** toggles 5 mm snap assist when the brush is off. Numeric entry always uses the typed size.
- Tap **M** to cycle Cube, Sphere and Cylinder. Hold **M + wheel** to blend forward or backward by 5 percentage points. Hold **Shift** as well for 1 point.
- **B** toggles the brush. Aim the ring and hold the **left mouse button** for a stroke. **N** cycles push, pull, smooth and flatten while brushing. Wheel changes radius by 1 cm. **Ctrl + wheel** adjusts strength by 1 mm and **Shift + wheel** adjusts the displacement limit by 1 cm (initially 10 cm). **J** mirrors the brush across the selected local axis.
- **Ctrl+Z / Ctrl+Y** undo and redo on the selected object. One drag or stroke counts as one edit. **Backspace** restores the authored shape and placement. **Shift+Backspace** resets only the selected dimension. **L** toggles 10 cm ruler ticks. **H** toggles edit help.

### Precision checklist

- [ ] Select the centre cube and press Backspace. Enter 40cm on X, Y and Z. Look for **0.400 × 0.400 × 0.400 m**, zero gaps and **SIZE MATCHED**. On X, hold T and scroll up 18 notches. The socket should turn green and show **MATCHED**. Move it away and confirm that the socket reopens.
- [ ] With N assist off, try ordinary, Shift and Ctrl wheel increments. Confirm the HUD step and actual dimension change. With assist on, approach the target from 4 mm away. Try typing an off-target size and cancelling with Esc.
- [ ] Try each anchor on a rotated object. Drag a side handle while watching the fixed point and the ruler. Verify that the ruler ticks remain 10 cm apart. Green indicates socket tolerance (2 mm by default), amber indicates a gap within 20 mm, and red indicates a larger gap.
- [ ] Use U to double all three dimensions. Undo. Use V to double X and verify Y and Z each shrink by a factor of approximately 0.707. Shift+Backspace should affect only the selected axis.
- [ ] Inspect the six TEST bodies and their sockets. Check the 0.300 m diameter, 0.600 m tall cylinder, the 0.400 m rounded cube at 50% Cube to Sphere and the 1.200 × 0.200 × 0.200 m beam. On the original bar, enter 2.400, 0.300 and 0.300 m, then move 17 notches toward negative Z from its reset position.
- [ ] Try a held brush stroke with each N mode and J symmetry. Undo once and redo once. Press F to leave edit mode after a committed change and check the body lands on its new collider. Check the help text, signs, units and handle labels with H both off and on.
- [ ] From the project folder run `& ".\build\Release\RealityShift.exe" --edit-test`. Expect five PASS lines and exit code 0. This check runs without a GPU window.
- [ ] Check the thermal switches against the legend, the X-ray cabinet key behind its cover, and the depth-only diamond against the new **0–12 m** ramp. Check the ceiling near the warm light while moving.
- [ ] On AC, compare High runs with `--bench --preset High --mode 0` and with `--morph` added. `morph_cpu_ms` is mean CPU deformation plus upload submission per measured frame. `morph_active_ms` averages frames that upload vertices; `morph_max_ms` is the slowest update and `upload_bytes` is the run total.

## Stage 2C physics and thermal checks

- [ ] Capture with Tab and switch to Walk with G. Try acceleration, the room walls, glass, ceiling, a crate edge and Space just after leaving a ledge. Enable optional head bob in Debug and check that Fly still moves freely.
- [ ] In Debug enable **Static collider outlines** and compare the collision boxes and convex surfaces with their props. The overlay shows per-step CPU time, active editable bodies and live contacts.
- [ ] Aim at a settled test object within 3 m. E picks it up, E drops it, and left-click throws it. Try holding against a wall. The spring releases on capsule overlap or sustained separation above 0.8 m. Bodies above 45 kg cannot be lifted.
- [ ] Edit a cube on the floor and attempt to grow it downward into the floor. Verify the mesh and dimensions stay at their last accepted state. Lift it with T + wheel on Y, edit again and press F to let it fall.
- [ ] Check moving shadows on old and new faces of the cube shadow map. In Wire look along the ceiling. In Normal inspect the cool shaft on the upper left.
- [ ] High starts capped at 90 FPS. Debug → Renderer → Adaptive quality shows tier and scale. Under load the scene scales down first; the HUD stays native. After 3 seconds of 20% headroom quality can recover one tier.
- [ ] At a sustained overload, watch for a step down within about 8 completed GPU samples. The scene can reach 60% scale. After a normal exit, relaunch with the same preset and compare the startup tier and scale with the stable values in `settings.json`. A saved tier 11 lowers High MSAA from 2× to 1× or Ultra from 4× to 2× at launch.
- [ ] In a `--bench --governor` result, check `start_tier`, `start_render_scale`, `start_msaa`, and `low_1pct_skipped_frames`. Only the 1% low omits the first three seconds of the measured path.
- [ ] On AC run the High Normal path alone, with `--morph`, with `--phys`, and with `--governor`. Baseline benches are uncapped with fixed quality. The governor run also uses the uncapped bench path to expose GPU load.
- [ ] For the physics drop study check that all three bodies sleep and inspect maximum penetration in metres. Compare `physics_ms` with 1 ms. For moving shadows compare `cpu_shadow_ms` and `shadow_gpu_ms` with 1 ms. NVML fields summarize mean graphics clock, device maximum clock, peak sampled temperature and the union of sampled throttle flags.
