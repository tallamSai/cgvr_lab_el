# Manual test checklist

Run from PowerShell in the opened project folder. Both executables discover `"assets/"` and `"shaders/"` by walking up from the executable. Keep those directories with the build.

## Controls

Both builds start with **MOUSE FREE | FLY** in the lower-left corner. Click the game window to give it keyboard focus, then press and release **Tab** once. Wait for **MOUSE CAPTURED | FLY** before moving. The same indicator is visible in borderless fullscreen.

- **Tab** toggles capture. Captured mouse motion turns the camera. Releasing the mouse makes the debug controls interactive and stops movement.
- **W / S** move forward / backward. **A / D** strafe left / right. **Left Shift** increases movement speed from 2.4 to 7 metres per second. Diagonal movement is normalized.
- **Q / E** descend / ascend in **FLY**. **G** switches between **FLY** and **WALK**. Walk holds the current height and projects forward movement onto the horizontal plane.
- **F11** toggles borderless fullscreen and restores the previous window placement.
- **V** toggles VSync. **F** cycles the frame cap through 60, 90, 120, 144 and uncapped.
- **F12** saves a PNG under `"build/screenshots/"`. The capture line in the console includes camera position, yaw, pitch, capture state, raw registration and camera mode.
- **Esc** exits. Switching applications releases capture immediately. Click the game and press **Tab** to recapture.

**Input ownership.** Tab and F11 are reserved game controls. In free mode, ImGui can take mouse and keyboard input, including text editing. In captured mode, the game reads GLFW's focused key state and relative cursor events, and the debug overlay is read-only. On Windows the game checks that the raw mouse registration targets its own window. If registration fails, GLFW's disabled-cursor relative motion remains available.

## Manual checks

- [ ] Launch `& ".\build\Release\RealityShift.exe"`. Confirm the terminal reports the RTX 3060 and the lower-left indicator says **MOUSE FREE | FLY**.
- [ ] Press Tab once and confirm **MOUSE CAPTURED**. Look left/right/up/down. Check W, A, S and D individually, then release each key. Try Q/E in both modes and check the **FLY / WALK** indicator when pressing G.
- [ ] Hold W and switch to another application. Release W there, return to the game and confirm **MOUSE FREE**. Mouse motion and W should have no effect until the next Tab. Recapture and move again.
- [ ] In Debug, release the cursor and edit the frame-cap widget. Press Tab to capture even while the widget has focus. Move and turn with the pointer over the overlay. Press Tab again and confirm the widget accepts input.
- [ ] Resize the window, minimize and restore, then toggle F11 twice. Confirm the projection follows the framebuffer and the capture indicator stays visible.
- [ ] Toggle VSync with V and cycle the cap with F. On battery, compare the measured swap interval and frame times against the battery measurements in the pacing report.
- [ ] Run `& ".\build\Debug\RealityShift.exe"`. With **MOUSE FREE** visible, use **Asset preview pass** to hide and restore the geometry. The scene draw count should switch between 0 and 32. Inspect the graph, P99, 1% low, GPU P99 and triangle count after warm-up.
- [ ] Run `& ".\build\Debug\RealityShift.exe" --level "materials.json"`. From left to right the samples are concrete, blue painted plate, tiles and brushed steel. Compare **Base colour**, **World normal** and **AO / rough / metal**. In **Emissive**, only the second panel should emit. Four scene draws and eight triangles are expected.
- [ ] In the default level, turn around to inspect the four temporary blocks. Their faces identify the cabinet, locker, generator and portal art requests.
- [ ] Press **F12**. A timestamped PNG, including the overlay in Debug, appears under `"build/screenshots/"`. For a repeatable capture run `& ".\build\Debug\RealityShift.exe" --borderless --no-vsync --cap 144 --warmup 240 --frames 1800 --capture`. A synchronous readback occurs for the capture.
- [ ] Press **Esc** to quit. Check the final framebuffer dimensions, scene statistics and `gl_errors=0` in the terminal. Launch again with `--profile` to write per-frame CPU timing phases under `"build/"`. Use a separate run from screenshots for performance diagnosis.
- [ ] Rebuild each configuration using `& ".\build.cmd" Debug` and `& ".\build.cmd" Release`. Run `python -B "tools/audit_kit.py"` to reproduce the mesh audit.

The optional Windows regression check launches its own game window and needs foreground input. Run `python -B "tools/check_camera_input.py" Release` and repeat with `Debug`. The check saves F12 frames in the normal screenshot directory and compares positions, orientation and input state.

Hardware responsiveness, subjective image quality and external 1440p display presentation require a person at the target display. The stage report identifies the automated checks and measured settings.
