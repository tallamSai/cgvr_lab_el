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
- **Esc** opens or closes Pause. Use the arrow keys to select or adjust settings. Enter activates Resume or Quit. Switching applications releases capture immediately. Click the game and press **Tab** to recapture.

- **1 / 2 / 3 / 4** select Wire / Thermal / X-ray / Depth. **Q** restores Normal. **[ / ]** decrease / increase wire width.

## Stage 2A view checks

- [ ] From spawn, look toward the far wall. Press **1** and find the green wireframe button behind the left inspection cover. Change line thickness with the brackets.
- [ ] Press **2**. On the right mounting rail, the three switches progress left to right from 35 to 55 to 80 Â°C. Compare them with the scale and inspect the subtle shimmer and hot bloom up close.
- [ ] Face the cabinet at **(âˆ’5, 0.5, 3)** from the aisle. Press **3**. Check the cyan key through the cabinet and inspect the rim at a grazing angle. Move until an opaque wall or prop stands between the camera and the cabinet and check that it occludes the key.
- [ ] Press **4**. Near surfaces are pale, distant surfaces dark. Each contour marks one metre of axial depth. Find the recessed release on the front of the sealed transfer case.
- [ ] Press **Q**. Confirm the key, inspection button and case release disappear. Repeat the four keys quickly, ending with Q. Check that the camera stays put and Normal returns after a single dissolve.
- [ ] In each settled mode press **F12**. Open the corresponding `screenshots/<mode>-<timestamp>.png` and check the view and legend. For AC acceptance run the same High path with `--bench --preset High --mode N` for N = 0 through 4 and compare `mode_gpu_ms` with 8 ms.

**Input ownership.** Tab and F11 are reserved game controls. In free mode, ImGui can take mouse and keyboard input, including text editing. In captured mode, the game reads GLFW's focused key state and relative cursor events, and the debug overlay is read-only. On Windows the game checks that the raw mouse registration targets its own window. If registration fails, GLFW's disabled-cursor relative motion remains available.

## Verified on the target laptop

Release registered the raw mouse to the game window. The control test moved the camera with each WASD key, changed height in Fly using the original Stage 1 bindings, sprinted, switched to Walk and confirmed that W produced zero displacement while the cursor was free. F11 changed the client from 1000 Ã— 720 to 1920 Ã— 1080 and restored the original size. In Debug, Tab transferred input from the active ImGui cap editor to the camera. Relative mouse input turned the view by 48Â° horizontally and 32Â° vertically, and W moved it 0.96 m. The editor accepted input again after release. [Captured HUD states](measurements/camera-states.png) Â· [Release input readings](measurements/camera-Release.log) Â· [Debug input readings](measurements/camera-Debug.log)

## Chamber and renderer toggles

With the cursor free in Debug, expand **Renderer**. Toggle one control at a time and restore it. Choose Ultra for the visual reference and High for the reduced-cost path.

- [ ] Identify the cool spot, warm point, red emergency point, directional fill and two ceiling strips. Toggle **Direct lights**, **Environment lighting** and **PBR**. The strips remain emissive when direct lighting is disabled.
- [ ] Toggle **Shadows** and inspect both **Shadow view** options. Walk around the crate and look for acne, leaking and flicker. Camera movement alone should reuse the maps.
- [ ] Toggle **GTAO** and **Contact shadows** separately at the bases of props. Toggle **Tile culling**; visible lighting should agree across the two paths.
- [ ] Toggle **Floor SSR** and **Room reflections** on the glossy floor. Strafe sideways and check reflection edges and the transition to the probe. SSR is off on Low.
- [ ] Toggle **Volumetric fog**, **Bloom** and **Auto exposure** near the warm light. Check shaft softness, bright detail and exposure settling. Fog is off on Low and Medium.
- [ ] Toggle **Refractive glass** in front of the crate. Compare straight edges behind the pane while moving sideways, then view the pane at a grazing angle.
- [ ] Toggle **MSAA**, **ACES**, **Vignette**, **Film grain**, **Chromatic aberration** and **Grading LUT**. Check edge stability and clue legibility. Inspect the metal and painted edges of the cabinets, locker, generator and portal.

## Manual checks

- [ ] Launch `& ".\build\Release\RealityShift.exe"`. Confirm the terminal reports the RTX 3060 and the lower-left indicator says **MOUSE FREE | FLY**.
- [ ] Press Tab once and confirm **MOUSE CAPTURED**. Look left/right/up/down. Check W, A, S and D individually, then release each key. Try Left Ctrl/R in both modes and check the **FLY / WALK** indicator when pressing G.
- [ ] Hold W and switch to another application. Release W there, return to the game and confirm **MOUSE FREE**. Mouse motion and W should have no effect until the next Tab. Recapture and move again.
- [ ] In Debug, release the cursor and edit the frame-cap widget. Press Tab to capture even while the widget has focus. Move and turn with the pointer over the overlay. Press Tab again and confirm the widget accepts input.
- [ ] Resize the window, minimize and restore, then toggle F11 twice. Confirm the projection follows the framebuffer and the capture indicator stays visible.
- [ ] Toggle VSync with V and cycle the cap with F. Use AC power for acceptance measurements.
- [ ] Run `& ".\build\Debug\RealityShift.exe"`. With **MOUSE FREE** visible, use **Asset preview pass** to hide and restore the geometry. Disabling the pass should give zero opaque draws. When enabled, visible draws depend on the camera frustum and instance groups. Inspect the graph, P99, 1% low, GPU P99 and triangle count after warm-up.
- [ ] Run `& ".\build\Debug\RealityShift.exe" --level "materials.json"`. From left to right the samples are concrete, blue painted plate, tiles and brushed steel. Compare **Base colour**, **World normal** and **AO / rough / metal**. In **Emissive**, only the second panel should emit. Four scene draws and eight triangles are expected.
- [ ] Inspect the cabinets, locker, generator and portal from the aisle, then walk around each accessible side.
- [ ] Press **F12**. A timestamped PNG, including the overlay in Debug, appears under `"screenshots/"`. For a repeatable capture run `& ".\build\Debug\RealityShift.exe" --borderless --no-vsync --cap 144 --warmup 240 --frames 1800 --capture`. A synchronous readback occurs for the capture.
- [ ] Press **Esc**, select **Quit**, then press **Enter**. Check the final framebuffer dimensions, scene statistics and `gl_errors=0` in the terminal. Launch again with `--profile` to write per-frame CPU timing phases under `"build/"`. Use a separate run from screenshots for performance diagnosis.
- [ ] Rebuild each configuration using `& ".\build.cmd" Debug` and `& ".\build.cmd" Release`. Run `python -B "tools/audit_kit.py"` to reproduce the mesh audit.

The optional Windows regression check launches its own game window and needs foreground input. Run `python -B "tools/check_camera_input.py" Release` and repeat with `Debug --overlay-only` to exercise a focused ImGui editor. The check saves F12 frames in the normal screenshot directory and compares positions, orientation and input state.

Hardware responsiveness, subjective image quality and external 1440p display presentation require a person at the target display. The stage report identifies the automated checks and measured settings.

## Player controls and campaign

- Tab captures or releases the mouse. Use WASD and mouse look. Q restores Normal; 1â€“4 select Wire, Thermal, X-ray and Depth. H gives a current-step hint even with a free cursor. Further nudges unlock at 20-second intervals.
- When a puzzle needs shaping, look for its subtle outline in Normal. Aim within 2.5 m and press F. Wheel uniformly scales the archive cube or changes only the bridge length. M toggles the induction cube to a sphere or the stabilizer core to a cylinder. F exits. Backspace resets and Ctrl+Z undoes up to ten changes.
- E takes the aimed object. While carrying, use the wheel to change reach. Move the upright object to within 0.6 m of a compatible ghost. E on Insert seats it; E elsewhere sets it down. Left-click has no throw action in player mode.
- Solved steps autosave. Choose Continue on the main menu to restore your room and inventory. Esc opens Resume, Restart Room, Settings and Main Menu. Follow the archive exit into the induction works, then enter the Void Chamber. Check the door walk, fade and next objective.
- Use the arrow keys and Enter or click a menu row. In Settings, left/right changes a value. Click the left or right half of its row to decrease or increase it. Test HUD and key hints separately.
- Run `--room-tour` for the first two rooms in `screenshots/g6/` and all five Void Chamber views, the active portal and ending in `screenshots/g7a/`. Run `--bench --preset High --mode 0 --room 3` on AC for the 1080p Void Chamber path. Append `--governor` to enable adaptive quality.
- Developer inspection uses `--dev`. The automated checks are `--edit-test`, `--carry-test`, `--puzzle-test` and the event-only `--playthrough`.

- [ ] Check the thermal switches against the legend, the X-ray cabinet key behind its cover, and the depth-only case release against the new **0â€“12 m** ramp. Check the ceiling near the warm light while moving.
- [ ] On AC, compare High runs with `--bench --preset High --mode 0` and with `--morph` added. `morph_cpu_ms` is mean CPU deformation plus upload submission per measured frame. `morph_active_ms` averages frames that upload vertices; `morph_max_ms` is the slowest update and `upload_bytes` is the run total.

## Stage 2C physics and thermal checks

- [ ] Capture with Tab and switch to Walk with G. Try acceleration, the room walls, glass, ceiling, a crate edge and Space just after leaving a ledge. Enable optional head bob in Debug and check that Fly still moves freely.
- [ ] In Debug enable **Static collider outlines** and compare the collision boxes and convex surfaces with their props. The overlay shows per-step CPU time, active editable bodies and live contacts.
- [ ] In `--dev`, aim at a settled test object within 2.5 m. E picks it up, E drops it, and left-click throws it. Try holding against a wall. The spring releases on capsule overlap or sustained separation above 0.8 m. Bodies above 45 kg cannot be lifted.
- [ ] Edit a cube on the floor and attempt to grow it downward into the floor. Verify the mesh and dimensions stay at their last accepted state. Exit edit mode, lift it with E and set it down in a clear space before editing again.
- [ ] Check moving shadows on old and new faces of the cube shadow map. In Wire look along the ceiling. In Normal inspect the cool shaft on the upper left.
- [ ] High starts capped at 90 FPS. Debug â†’ Renderer â†’ Adaptive quality shows tier and scale. Under load the scene scales down first; the HUD stays native. After 3 seconds of 20% headroom quality can recover one tier.
- [ ] At a sustained overload, watch for a step down within about 8 completed GPU samples. The scene can reach 60% scale. After a normal exit, relaunch with the same preset and compare the startup tier and scale with the stable values in `settings.json`. A saved tier 11 lowers High MSAA from 2Ã— to 1Ã— or Ultra from 4Ã— to 2Ã— at launch.
- [ ] In a `--bench --governor` result, check `start_tier`, `start_render_scale`, `start_msaa`, and `low_1pct_skipped_frames`. Only the 1% low omits the first three seconds of the measured path.
- [ ] On AC run the High Normal path alone, with `--morph`, with `--phys`, and with `--governor`. Baseline benches are uncapped with fixed quality. The governor run also uses the uncapped bench path to expose GPU load.
- [ ] For the physics drop study check that all three bodies sleep and inspect maximum penetration in metres. Compare `physics_ms` with 1 ms. For moving shadows compare `cpu_shadow_ms` and `shadow_gpu_ms` with 1 ms. NVML fields summarize mean graphics clock, device maximum clock, peak sampled temperature and the union of sampled throttle flags.

## G5C prop inspection

- From the repository in Command Prompt, run `".\build\Release\RealityShift.exe" --prop-viewer`. Left/Right selects hardware, left-drag orbits, Up/Down zooms and Space toggles the mechanism. Q selects Normal, 1 Wire, 2 Thermal, 3 X-ray and 4 Depth. V previews all materials, including hidden components. Esc exits.
- `".\build\Release\RealityShift.exe" --prop-sheets` exports one PNG per family to `screenshots/props/`. Read across the top for Normal, Wire, Thermal and across the bottom for X-ray, Depth and the actuated material inspection. Empty tiles show mode-exclusive hardware being hidden.
- In the chamber, aim at each cabinet or locker handle and press **E**. Check that the door, its fittings and collider turn together. Look through the first cabinet in X-ray, then open it and change to Normal. The archive key is X-ray only.
- In Thermal, press the three switches with **E** in order of increasing temperature. A wrong press clears the sequence and briefly flashes the red lamp. Completing it emits SWITCH_ORDER_OK. Open the first cabinet, take its key in X-ray, and use the security reader. Its lamp turns green and the slab slides aside.
- Use Wire for the service contact and Depth for the case release. Inspect the cell through the case window in Thermal and X-ray. Check that it disappears in the other three modes even with the lid raised.
- Seat the 40 cm cube at the pedestal and a 50 cm sphere at the generator. Compare the idle and powered lamps. Open the case using its Depth release. Inspect the cell in both Thermal and X-ray, then take it. Seat the 50 cm cylinder at the wire-only receiver, then insert the cell at the adjacent coupling. Walk through the powered ring. Confirm the ending shows time, hints and reshapes, then test Credits and Main Menu.
- In the Void Chamber, follow the dock controls below. Step into the pit from each deck and check that the fade returns you to that deck.
- Approach to 0.3 m and inspect bevels, fittings, labels, joints and edge wear. Step back through both LOD changes and inspect silhouettes. Use the interactive viewer to inspect rear and underside surfaces.

For the 0.2 ms interaction target, inspect **Interaction** in the Debug overlay while using objects. The AC benchmark reports `interaction_cpu_ms` for the fixed camera path, including aim queries, interaction state updates, transform synchronization and mesh uploads. User input is disabled on that path.

## Finish the Void Chamber with keyboard and mouse

1. If a previous attempt left the beam out of reach, use **Esc → Restart Room**. **Tab** captures the mouse when the HUD says **FREE**. Use the mouse to look and **W/A/S/D** to walk.
2. On the starting deck, aim at the blank on the left. Press **F**, scroll **up** until the length reads **3.28 m**, stop scrolling and press **F** again. If you went past it, scroll down until it snaps back.
3. Aim at the beam and press **E** to lift it. Hold it clear of the floor. **R** turns the held beam 90°. Walk to a lit side tread and aim at the centre of the ghost between the docks. Scroll up while carrying if you need more reach.
4. **Red** means the beam cannot seat from this position. Check its length, step closer or move sideways to clear the tread. **Green** means press **E**. The docks align a sideways beam automatically. In captured mode, pressing **E** while red drops the beam. **Tab** keeps it held. With the game focused and the cursor free, **E** can still seat a green bridge unless a debug widget owns the keyboard. Recapture with **Tab**, step onto the beam and walk to the far deck.
5. After crossing, walk up to the case on the left. Press **4** (Depth) and aim at the lid or side from within 2.5 m. Press **E** at **E Open**. Look down through the open top at the cell in **2** (Thermal), then **3** (X-ray). When **E Take** appears, press **E**.
6. Press **Q** for Normal and aim at the core on the right. Press **F**, **M**, **F** to make a cylinder. Press **1** (Wire), take the core with **E**, and press **E** at **Insert** to seat it. Aim at the small coupling immediately to its right and press **E** to insert the energy cell.
7. Press **Q** for Normal and walk through the centre of the powered ring. **H** gives a hint for the current step.

The Windows regression command is `".\build\Release\RealityShift.exe" --room3-input-test`. It uses keyboard and mouse events from the Room 3 spawn through the **You escaped** screen, including opening the case by aiming at its lid. It uses a separate test checkpoint. The original `--bridge-input-test` flag also runs the full route.
