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

## Item 4B

- 0 · `0388ec4` · Timed actual shadow refreshes, added a 0.32 minimum roughness on upward-facing surfaces, switched spot PCF to interpolated comparison samples and increased strip radiance.
- 1 · `448c4d7` · Added horizon-integrated AO, bilateral filtering and short contact rays towards the key spot. AO uses half resolution through High and full resolution on Ultra.
- 2 · `b52fe25` · Added an HDR-threshold dual-filter bloom chain and temporally adapted log-luminance exposure.
- 3 · `14562cb` · Added vignette, grain, chromatic aberration and a 32³ grade LUT. Each has an overlay toggle and strength control.
- 4 · `502c7d0` · Added half-resolution shadowed volumetric scattering and bilateral reconstruction on High and Ultra.
- 5 · `86b7783` · Added roughness-weighted screen-space floor reflections and room-probe fallback. Disabled on Low.
- 6 · `e7c8d34` · Added a depth-tested glass slab to the chamber JSON with Fresnel reflection, refractive offset, absorption and roughness blur. All four temporary models remain.
- 7 · `1c65892` · Extended the AC benchmark. CPU submission covers renderer and HUD submission up to swap. Swap time measures the blocking swap call. GPU fields include AO, contact, shared denoise/composite, SSR, glass, fog, exposure, bloom and the fused tone/lens pass. Shadow refresh cost is separate from amortized per-frame shadow cost; only the latter contributes to the GPU total.
- Verified: MSVC Release and Debug linked; the modified shaders compiled and linked on the GPU; the synthetic G-buffer test dispatched the post chain and read back finite HDR pixels with zero GL errors. Synthetic inputs exercised the one-line summary writer. No AC benchmark was run.
- Unverified: High and Ultra performance and process VRAM on AC, individual toggle visibility, moving-camera stability, and removal of the reported patch at the owner's camera angle. The desktop reported battery power. Next step: owner runs the High benchmark on AC and shares the summary line.
- Disk: 887.7 MB workspace, including 75.0 MB assets and 174.1 MB build files. No downloads.
- Item 5.1 · Removed steady-state post uniform lookups and redundant program/material submissions. Added CPU section clocks. Inspection found a single in-flight post UBO overwritten per frame; ring replacement follows in 5.2. GPU backpressure remains a hypothesis until AC measurements.
- Item 5.2 · Added zero-to-one frustum culling, material-sorted instanced draws, spatial static batches and coherent fenced UBO/SSBO rings. Ultra keeps original geometry, materials and MSAA.
- Item 5.3 · Separated point and spot cache invalidation. Transform edits update descendant bounds and test both previous and current caster locations. Moving the camera leaves both maps cached.
- Item 5.4 · High uses 2× MSAA, 18 SSR steps, third-resolution 14-step volumetrics, and a four-tap depth/normal-aware AO composite. Ultra retains 4× MSAA, 36 SSR steps, half-resolution 32-step fog and 25 AO taps. Fog uses blue-noise ranks and a depth-aware upsample.
- Item 5.5 · Jittered and validated SSR hits, added depth-gated roughness blur, softened the spot volume and reduced bloom, fog density and highlight exposure. Repositioned the 1.65 × 2.20 m pane across the view of the crate.
- Item 5.5 follow-up · Chamber inspection showed stippled transitions between jittered SSR hits and the probe. Added depth/normal-aware reconstruction of both hit confidence and radiance. High traces at half resolution; Ultra retains full resolution.

- Item 5/6 closeout · Release and Debug linked. The chamber rendered with 55 opaque draws from the starting view and zero GL errors. Fly input moved forward and raised the camera from 1.45 to 2.13 m; Walk moved forward at 2.13 m while E was held. An offscreen fixture checked old/new caster volumes, outside-only moves, post shader links and finite HDR output. [Controls and toggle checklist](MANUAL_TEST.md)
- Owner verification pending: run High and Ultra on AC. Relative to the supplied High baseline, configured worst-case fog march work falls about 69% and SSR march work about 84% before reconstruction overhead. High halves MSAA samples and removes the intermediate AO denoise surface. These are work counts; GPU milliseconds, CPU submit time, frame-rate lows, Ultra visual parity and moving-camera quality remain unmeasured.
- Checkpoint commits for submission, batching, shadows, trims and visuals: ec36237, b133773, 3a67fb7, b6cb0ad, 3f1a966 and b986a67. No full benchmark was run.

- Final pass 1: GPU timestamp slots retain eye and frame number. Summary adds P99, percentage above 12 ms and worst-frame pass breakdown. Spike attribution awaits AC results.

- Final pass 2: retained half-resolution Ultra fog and depth-aware reconstruction. Integrated ambient fog analytically, bounded local shadow sampling to light volumes and removed the separate 25-tap blur.

- Final pass 3: SSR skips nonintersecting 8x8 depth intervals. Distance, resolution and iteration budgets bound work. A blue-noise start, refined depth hit, roughness-scaled depth/normal filter and confidence fades reconstruct the reflection.

- Final pass 4: removing the entire old SSR and fog costs would still leave Ultra at 18.8 ms against 14 ms. Ultra now computes AO at half resolution with a nine-tap bilateral reconstruction, retains 4x MSAA, and resolves HDR and coherent surface data together. Static shadow caching is retained.

- Final pass 5: reduced extinction and bloom intensity, applied a continuous highlight knee and capped automatic exposure gain at unity. Warm-light contrast awaits visual review.

- Final pass 6: added a 22 mm dark frame, tinted transmission, a reflective bevel and filtered silhouette coverage in the transparent pass. The four placeholder models remain in the chamber.

- Final Stage 1 verification for steps 1–6 (26fd5c1, dfd024b, 2d70903, 48967ee, 54fc6d3, a779657). Release and Debug built. One windowed 1280×720 Ultra capture ran on the RTX 3060 with zero GL errors and showed the framed pane in front of the prop. A synthetic 100-frame test crossed the query ring boundary and verified worst pass, eye, P99, percentage over 12 ms and single-line output. Full-path motion quality, culprit pass and 1080p AC targets await the user's High and Ultra runs.

- Stage 2A.1: entity metadata inherits across glTF children and can be overridden per placement. Static batching preserves flagged nodes. User AC baseline High 217 FPS / 4.5 ms GPU. Ultra 1% low 34 FPS and 47% over 12 ms in some views (volumetrics, opaque, resolve, SSR). Defer Ultra tuning to final optimisation.

- Stage 2A.2: wireframe uses instanced scene geometry, screen-space edge widths, halos, per-mode highlights and open inspection covers. Brackets adjust width. Fly descent moved to left Ctrl because Q restores normal.

- Stage 2A.3: thermal surfaces sample world-space temperature variation, feed HDR hot spots into the existing bloom, and display a 10–90 °C legend in Release and Debug.

- Stage 2A.4: X-ray uses multisample 32F depth/stencil, transmissive Fresnel covers and stencil-limited additive highlights on the nearest hidden surface. Ordinary opaque geometry retains its depth.

- Stage 2A.5: the single visible geometry pass includes depth-only entities. Final shading reads resolved depth, reconstructs metres and marks 1 m contours with a 0–20+ m legend.

- Stage 2A.6: one 350 ms dissolve masks the midpoint switch and reverses or retargets on repeated input. It uses the existing display pass and does not render two scenes.

- Stage 2A.7: added a ring-and-bit key inside the cabinet, a wire-only button behind its inspection cover, a depth-only marker and wall switches at 35/55/80 °C. All are labelled TEST in level data; the original four placeholders are preserved.

- Stage 2A.8: F12 writes project-root screenshots with mode and timestamp. --mode 0–4 selects a fixed benchmark view. The summary names it and reports its mean full-frame GPU time; the previous pass breakdown remains available.

- Stage 2A.9: updated MANUAL_TEST.md with controls, fixture locations and per-mode checks. Release and Debug built. Release hotkeys produced five mode-named PNGs at a fixed pose with zero GL errors. A second short cabinet check showed the locker occluding the key and the key visible from the aisle, then rapid inputs returned to Normal. Synthetic checks passed for all exclusive visibility/interaction combinations and the benchmark mode/time fields. View GPU timing includes the HUD. AC targets, transition frame spikes and runtime allocation counts await measurement.

- Stage 2B.0 — Restored D32F for Normal; only X-ray binds packed stencil depth. Removed redundant Normal depth bind. SSR already rejects downward ceiling normals; equiangular point-fog sampling addresses the near-lamp variance. Diagnostic cues and 12 m depth scale revised. Root cause and lows still need AC comparison.

- Stage 2B.1 — MorphMesh generates 1,734 UV vertices across six fixed grids and three matching target arrays. Reset copies the original vertices.

- Stage 2B.2 — Vertex-space edits support independent axis dimensions, smoothly retargetable shape weights and a Gaussian brush anchored to the nearest triangle hit.

- Stage 2B.3 — Shading frames follow deformed grid derivatives. Seam blending tracks continuous shape weights; cylinder caps and cube faces retain hard edges, sphere seam normals agree.

- Stage 2B.4 — Only editable vertex buffers allow dynamic updates. Upload submits the dirty span and returns its exact byte count; indices and VAOs stay resident.

- Stage 2B.5 — Collider data exposes current local AABB, dimensions, shape, transition and sculpt flags. Upload refreshes instance bounds and invalidates affected shadow maps using old and new bounds.

- Stage 2B.6 — F selects or exits an aimed object in captured input. C cycles frame cap. HUD shows actual dimensions, target shape, axis, brush and sigma; socket requirements are connected in step 7.

- Stage 2B.7 — Sockets have data-driven target shape, dimensions and tolerances, a depth-tested translucent ghost and reversible green match feedback. Holding T while scrolling translates along the selected axis for placement testing before physics.

- Stage 2B.8 — The chamber has a 0.4 m shrink socket, a 2.4 × 0.3 × 0.3 m bar socket and a 0.5 m sphere socket. Each starts beside its editable object. Four Stage 1 placeholders remain.

- Stage 2B.9 — --bench --morph edits the first object on the existing path. The summary includes whole-path mean, active-frame mean, maximum deform-plus-upload CPU time and total vertex bytes submitted.

- Stage 2B.10 — Release and Debug built and ran with zero reported GL errors. The 0.40 m cube matched after translation, the brush changed sphere bounds, and a cold launch displayed the ghosts. CPU checks passed for bar dimensions, hard cylinder caps, welded sphere seams, orthogonal tangents, ray hits/misses, byte-exact reset and zero allocations during deformation. A six-phase GPU fixture exercised scripted edits and uploads; synthetic summary fields passed. Fixed-camera comparison isolated the right-ceiling speckle to point fog: disabling SSR changed zero pixels in the patch; the new sampler reduced local luma deviation from 5.48 to 0.79 levels. Normal prefilters mode candidates at load. AC frame-time targets and the full benchmark runs remain unverified; all three interaction walkthroughs are in MANUAL_TEST.md.

- Stage 2C.0 — Static spot/cube depth caches, bounds-filtered dynamic redraw, orphaned editable VBOs, 8-cell grids, clipped wire coverage, low-jitter shafts, optional NVML readings, adaptive resolution/effect tiers and High 90 FPS cap. Release linked. Clock and latency acceptance awaits AC.

- Stage 2C.1 — Jolt 5.6.0 SHA-512 verified and built via FetchContent from the 19,390,751-byte history-free tag archive. Release world steps on the existing fixed clock and records consecutive body poses for interpolation.

- Stage 2C.2 — JSON boxes and convex hulls supply floor, ceiling, walls, glass, props and two visible test supports. Debug overlay draws actual shape triangles.

- Stage 2C.3 — G switches fly/walk. Walk uses CharacterVirtual at 120 Hz with 1.8 m capsule, 0.35 m stairs, 45 degree slope and 100 ms jump grace. Space jumps; R ascends in fly, reserving E for carry.

- Stage 2C.4 — Dynamic editable bodies interpolate poses; accepted edits replace shape and update mass from material density. An overlapping proposed mesh or placement is rolled back. Nonprimitive surfaces use up to 64 support points; editing switches the body to kinematic.

- Stage 2C.5 — E uses the nearest physics ray hit and per-mode interaction rules; 45 kg limit. PD forces track a point 1.4 m ahead, E drops and left click throws. Sustained separation or player capsule overlap releases the body.

- Stage 2C.6 — 120 Hz solver uses 2 mm slop, 4 position iterations, friction, angular damping and LinearCast CCD. Sleeping poses are reused exactly to avoid redundant shadow updates.

- Stage 2C.7 — --bench --phys resets three bodies to authored drop positions and stretches the bar above the two supports. Summary reports average per-tick solver time, active/contact means, maximum measured penetration and final sleep count.

- Stage 2C.8 — Updated the manual and key regression utility. Release and Debug built and ran on the RTX 3060 with zero GL errors. A fixed-step functional check picked up, held and threw a body, rejected a floor-penetrating resize, jumped the walk capsule, and exercised governor overload/recovery. The 2.4 m bar slept with its centre at 0.1500 m on the floor and 0.7492 m across the two 0.6 m supports; all three bodies slept. Incremental shadow depth matched a forced recache exactly across 7,340,032 spot/cube samples after a move. A normal spawn capture drew 18,383 triangles. NVML returned graphics and maximum clocks, temperature and reason flags. Sustained throttled frame pacing, CPU/GPU shadow time and mean physics step time await the four user-run AC paths. Source dependency is the verified upstream Jolt 5.6.0 tag archive.

- Step 0, governor startup (complete). Stable tier and scale are saved per preset on clean exit to settings.json. Clear overload triggers a step down on six of eight completed same-tier GPU timings over 115% of budget. The floor is 60%. Saved tier 11 lowers MSAA at the next launch. Governor benches exclude the first three path seconds only from the 1% low and report the starting settings.
  Verified Release/Debug builds, deterministic overload, stable save/reload, preset isolation, load-only MSAA, and benchmark cutoff arithmetic. One 3.6-second RTX 3060 Release smoke restored High at tier 11, 60%, 1× MSAA, captured a native 1920×1055 frame and exited with zero GL errors. Sustained 90 FPS and the effect on early spikes await the user's AC benchmark.
- B2-Lite 0. Verified main at 74cd8e7 with a clean working tree. B2 ends at 81feb27 in history. Its revert restores the a00ab8e tree, including the original MorphMesh editor.
- B2-Lite 1. Add contextual edit hints and one-screen help.
- B2-Lite 2. Implement local face drags and centre resizing with precision snapping.
- B2-Lite 3. Show local measurements and pulse matching socket ghosts.
- B2-Lite 4. Accept exact metre or centimetre entries for the selected axis.
- B2-Lite 5. Blend analytic shapes over the existing grid with M and wheel.
- B2-Lite 6. Add triangle-picked push and pull with a surface radius ring.
- B2-Lite 7. Retain fifty exact undo steps per editable object.
- B2-Lite 8. Cook committed Jolt shapes in preallocated storage and defer continuous previews.
- B2-Lite 9. Unify interaction prompts and add persistent pause controls and first-use hints.
- B2-Lite 10. Pass Release and Debug edit-test for dimensions, colliders, handles, strokes and exact history.
- B2-Lite 11. Kept the three TEST bodies, their sockets and the four placeholder props. Added a six-step quick-start and simplified controls. Release and Debug passed all five edit-test groups (049fd5e). Two milestone smokes on the RTX 3060 lasted 17.41 s and 6.42 s with zero GL errors. Verified the pause overlay and that a changed sensitivity of 1.1 persisted. The scripted captures showed a free mouse, so live face dragging and a first-time player's time to match remain unverified. AC frame budgets and allocation/hitch profiling remain for measurement.
- G5C 0. Verified clean B2-Lite at b991bda and five Release edit-test PASS lines. Foundation had four temporary blocks, the staged kit and three editable test bodies.
- G5C 1. Build bevelled security door with hinged collision and status lighting.
- G5C 2. Replace the cabinet block with three shelved hinged archive cabinets.
- G5C 3. Install vented locker around the editable generator cube.
- G5C 4. Install thermal switch panel and sequence-controlled door signal.
- G5C 5. Replace inspection cover with a flush wire-mode service contact.
- G5C 6. Seat the existing cube ghost on a guided gauge pedestal.
- G5C 7. Connect the generator intake and emissive bus to the sphere socket.
- G5C 8. Build a removable field cell with an emissive ceramic core and mode mask.
- G5C 9. Replace the test key with a bevelled bow and warded bit and apply cell visibility choice.
- G5C 10. Build a walk-through portal casting with switched emissive annulus.
- G5C 11. Fit sealed transfer case with depth-only release and IR inspection window.
- G5C 12. Add a wire-only cylinder receiver and bind its seated state to the portal.
- G5C 13. Cut a physical maintenance pit and place the beam socket across its ledges.

- G5C validation and viewer. Prop milestones 1–13 run from 222e868 through b152b47. Final hardware uses 39 GLBs, shared cabinet mesh instances, 1K BC materials and named, data-driven switch outputs. The door opens onto a short service recess. The key and field cell are static discovery props. The cell is visible only in Thermal and X-ray.
- Verified Release and Debug builds, five Release edit-test PASS groups, 13/13 offline prop checks and 13 RTX 3060 contact sheets. The sheet validator also checked the actual pixels for the key, cell and receiver mode masks. The chamber smoke loaded all assets with zero GL errors. The final material/sequence update was exercised by the Release sheet exporter.
- Budget: 38,791 room triangles with all instances at LOD0, all alternate states, all socket ghosts and strips counted. Assets 84.45 MB. Remaining acceptance: interactive playthrough at 0.3 m, load hitch and same-power AC Normal benchmark within 15% of baseline. Run the High Normal benchmark and compare its summary line.

- G5D 0. Verified clean main at 7c5157d before changes.

- G5D 1. Four declared puzzle bodies in player mode. Test fixtures require --dev and lack edit permission.

- G5D 2. Resize handles, wheel, numeric entry and morph cycling consult the active puzzle tool. Cylinder morph uses a direct radial transition.

- G5D 3. Player history reserves 10 entries, developer history 50. Brush, translation, free blend and scripted sculpt inspection require --dev.

- G5D 4. Context bar and H help derive from editTools; axis readouts and handles are limited to the permitted dimensions.

- G5D 5. F requires an unobstructed central physics ray within 2.5 m. A depth-tested native-resolution silhouette marks the four editable meshes.

- G5D 6. Release edit-test passed six groups including both history limits, four authored tools and shape pairs.

- G5D 7. Aim and action dispatch both enforce ModeVisibility. Direct line-of-sight rejects interactions through solid barriers; item use verbs and eligibility come from JSON.

- G5D 8. Key and cell pickups change rendered and collision state. Door slides with a precomputed miniaudio cue; sockets support guided E seating, and the portal requires both inputs.
- G5D 9. Fixed-size event log records switches, pickups, unlocks and socket changes. Door audio subscribes to DOOR_UNLOCKED.
- G5D 10. The crosshair selects an action from the targeted control. Trying a locked reader discovers its requirement.
- G5D 11. Release and Debug compiled and passed eight edit-test groups, including scene-level Jolt use, occlusion, sequence reset, pickup and actual E seating. One Release chamber smoke captured the outlined cube on the RTX 3060 with zero GL errors. Audio and geometry prepare at startup. The CPU timer covers aim, interaction dispatch, pose synchronization and geometry updates. The 0.2 ms AC target, allocation tracing, perceived audio and full manual playthrough await user verification.
- G5E 0. Clean main at 41bee4e before changes.
- G5E 1. The player hold distance starts at 1.2 m. Fixed-step exponential damping and two convex sweeps constrain upright movement. Developer mode retains spring carry.
- G5E 2. Player placement checks compatible sockets within 0.6 m and sweeps the path. Drops clear velocity. Out-of-bounds puzzle bodies reset and dissolve back in.
- G5E 3. Wheel scales the calibration cube uniformly or stretches only the bridge length, with target capture and green MATCHED feedback. M toggles the assigned morph pair on press.
- G5E 4. Numeric entry, axis selection, handles and sculpt/blend controls stay developer-only. Player hints use at most two keys. Reset and ten-step history remain.
- G5E 5. Release edit-test and carry-test passed. Moving the camera, ignoring throw input and seating via E produced 0.0000 mm and 0.0000 degrees of pose error.
- G5E 6. puzzles.json declares ordered room steps, conditions, allowed controls, outputs, checkpoint effects, three hints per step and the final exit event.
- G5E 7. Five generic condition types consume game events and targeted mode observations. Only current puzzle controls and bodies accept use. Step outputs feed the existing bus.
- G5E 8. Campaign hints use three authored nudges, nine seconds of display and a 20-second cooldown, accessible without capturing or freeing the mouse.
- G5E 9. Small atomic checkpoints are written off the game thread and flushed at exit. Continue restores the current room, inventory, powered sockets and checkpoint geometry; Esc offers Restart room and New game.
- G5E 10. TEMP: all three rooms reuse foundation.json with room-specific spawn, controls and available shaping tools. Restore happens under the fade. Activating the final portal displays the end screen.
- G5E 11. Release and Debug passed --edit-test, --carry-test and all three rooms of --puzzle-test including invalid inputs, checkpoint recovery, restart and END. The carry fixture measured 0.0000 mm and 0.0000 degrees of final pose error. One short Release chamber smoke on the RTX 3060 reported zero GL errors. Manual three-room playthrough, the 0.05 ms puzzle budget, allocations and hitch measurements remain unverified.
- G6 0. Verified clean main at 28b0b6d before starting room production.
- G6 1. Added a 7 x 9 m calibration archive, a glazed sample bay, cabinets, technician bench and four shadow-casting lights. Release smoke loaded it on RTX 3060 with zero GL errors. Cleared the shadow sampler before grading after inspecting the smoke warning.
- G6 2. Added Room 2 with pressure vessels, handwheels, gauges, furnace slits, pipe flanges, grating and thermal controls. The room loaded in Release with zero GL errors. Compared both initial Normal captures on the RTX 3060.
- G6 2B. Added per-room look data, rain-glass skyline parallax, steam, sparks, dust, heat shimmer, floor wetness, animated practicals and lens controls. Room 3 inherits the temporary chamber with its own look. Release Room 1 smoke passed with zero GL errors.
- G6 3. Campaign glTF import runs on workers. The loading phase prepares three independent resident room worlds, shadow maps and probes, and door-walk fades switch resident worlds. Release loaded all three and continued an existing Room 2 save with zero GL errors. Transition hitch timing awaits AC verification.
- G6 4. Added per-room LOD0 validation including every placement, door state and socket ghost. Linked the staged tiles, concrete and workshop trim, documented sources and thermal differentiation. Assets measured 86,651,171 bytes.
- G6 5. Authored a compact objective for each puzzle step. Added native-resolution scaled HUD, view shortcut hints, inventory and pickup/solved feedback. HUD visibility and hints persist separately.
- G6 6. Release smoke showed the Room 1 flythrough main menu and loaded all rooms with zero GL errors. Both new rooms uploaded nine BC textures. Added keyboard/mouse menus, settings, selectable saves, HUD toggle and master/SFX gain. Music volume is stored for future music.
- G6 7. Static material batches are partitioned into three spatial bays. Sample totes and catwalk grating use shared meshes with frustum and distance culling. Background imports and prewarmed resident rooms keep disk work off door transfers. Governor defaults on.
- G6 8. Final Release and Debug builds passed edit, carry and three-room puzzle tests. Release RTX 3060 tour saved 12 screenshots with zero GL errors. LOD0 and first-image seconds at 1280x720: archive 13894 / 0.372, induction works 24139 / 0.384, temporary void 39475 / 0.660. Compared Normal, Thermal, X-ray and Wire captures for Rooms 1 and 2. Added room selection and room IDs to the AC benchmark. Manual complete playthrough, individual menu settings, 1080p GPU budget and door-transfer hitches under 100 ms remain unverified.
- G6B 0. Verified clean main at efa5ea5 and AC power before the diagnostic.
- G6B 1. First attempt reached the 20 s watchdog; approved 14.3 s replacement on AC, 1080p High, governor off, isolated fixed view. Baseline GPU 4.310 ms at 1441 MHz; SSR off 3.969, furnace practical off 4.201, steam off 4.275, shimmer off 4.306, wet off 4.401. Opaque 2.113 ms, resolve 0.349, SSR 0.315. Raw deltas saved in build/g6b-cost.tsv. Original 900 MHz slowdown was not reproduced.
- G6B 2. Room 2 High renders directly into sampleable HDR, depth, normal and probe targets with contrast-adaptive edge filtering, eliminating its compute resolve. Four bilinear shadow comparisons replace nine per spot, rough floors fall back to the probe, High SSR uses four reconstruction taps and 12 bounded trace steps, and bloom composites in tonemap. Inspected opaque grates and four shadow lights. Numeric and visual comparison follows in step 4.
- G6B 3. Normal play defaults to governor on with persisted player override; --bench defaults off and accepts --governor. Boiler tiers 1/2/3/4 disable shimmer, switch steam to a depth-faded half-resolution layer, reduce SSR trace resolution and reduce fog resolution respectively. Scale first drops at tier 5, down to 0.60. Boiler startup profiles are independent of other rooms.

Room 2 High, fixed 1080p Normal view on AC. Times in ms. Toggle columns give disabled minus all-on for the original shader path.

| Pass | Before | After | Steam | Shimmer | Furnace | Wet | SSR |
|---|---:|---:|---:|---:|---:|---:|---:|
| Shadow | 0.001 | 0.001 | 0.000 | 0.000 | 0.000 | 0.000 | 0.000 |
| Light culling | 0.028 | 0.029 | 0.000 | 0.001 | 0.001 | 0.001 | 0.000 |
| Opaque | 2.113 | 1.936 | -0.028 | -0.005 | -0.123 | 0.070 | -0.033 |
| Resolve | 0.349 | 0.002 | 0.000 | 0.000 | 0.000 | -0.001 | 0.001 |
| SSR | 0.315 | 0.276 | -0.001 | 0.000 | 0.001 | 0.000 | -0.314 |
| GTAO | 0.396 | 0.394 | -0.003 | 0.000 | 0.004 | 0.007 | 0.001 |
| Contact | 0.108 | 0.108 | 0.000 | 0.000 | 0.001 | 0.001 | 0.001 |
| AO composite | 0.331 | 0.330 | -0.002 | 0.000 | 0.003 | 0.006 | 0.001 |
| Glass | 0.001 | 0.001 | 0.000 | 0.000 | 0.000 | 0.000 | 0.000 |
| Volumes | 0.276 | 0.272 | -0.001 | 0.000 | 0.002 | 0.003 | 0.001 |
| Exposure | 0.010 | 0.009 | 0.000 | 0.000 | 0.000 | 0.000 | 0.000 |
| Bloom | 0.252 | 0.152 | -0.001 | 0.000 | 0.002 | 0.003 | 0.001 |
| Tone / lens | 0.129 | 0.159 | 0.000 | 0.000 | 0.001 | 0.002 | 0.000 |
| Total | 4.310 | 3.669 | -0.035 | -0.004 | -0.109 | 0.092 | -0.341 |
- G6B 4. Fixed view improved 4.310 to 3.669 ms at 1441 and 1431 MHz respectively. Compared captures at full scale and grating crop. Furnace light, steam, reflections and rail silhouettes remain recognizable; far grate bars have slightly harder edges. Acceptance at throttled 900-1100 MHz on the moving path still needs the user AC test.
- G6B 5. Release and Debug edit, carry and three-room puzzle tests passed. Release room-tour passed all rooms with zero GL errors, including a synthetic overload that exercised boiler tiers 0 through 5 and checked native render scale through tier 4. Full user AC benchmark and 900-1100 MHz acceptance remain outstanding.
- G7A 0. Confirmed clean main at e047fe0.
- G7A 1. Standalone 9 x 12 m chamber with two polished decks, shaft, elevated ribs, faceted suspended debris, four lights and an emissive aperture with procedural aurora, nebula and starfield. Existing CC0 BC trim reused.
- G7A 2. Added the five transit props/objects and a 3.28 m Z-axis bridge seat between stepped docks. The stabilizer receives the cylinder and cell. Portal entry is a powered, finite elliptical crossing consumed by the JSON campaign. The traversal chamber uses Walk for the crossing.
- G7A 3. Room 3 records the last grounded deck and returns the player there under a short fade after falling. Puzzle bodies use the existing bounded respawn. All seven objectives have three hints and the dock markers identify the crossing.
- G7A 4. Added refractive swirling aperture, emission, orbiting particles, powered room light and PORTAL_HUM_START event. End fade opens results, Main Menu and Credits. V2 checkpoints preserve time, accepted hints and reshape actions while accepting G5E saves. Completion is saved in settings. Release compiled.
- G7A 5. The existing Room 2 exit selects the independent Room 3 under the door fade and spawns the player on its near deck in Walk. Warmed the active aperture pipeline during loading without consuming puzzle events. Added Room 3 to runtime triangle-budget enforcement.
- G7A 6. Rift shading operates on the visible aperture mesh, with an early exit from opaque PBR; no fullscreen raymarch. Room 3 High uses direct HDR targets. Void governor tiers reduce animation, motes, fog, SSR and finally scene scale. The Room 3 benchmark follows a fixed path with the aperture powered.
- G7A 7. Release and Debug edit, carry, puzzle and event playthrough tests passed. Real Jolt placement exposed a blocked bridge approach. Split the dock steps, verified the blank stretches at spawn, seated it from a reachable tread and walked the capsule across both decks and through the portal frame. Added a powered Wire cue. Release room-tour passed all rooms and governor checks in 7.48 s, with 15,775 Room 3 LOD0 triangles, zero GL errors and seven 1280 x 720 PNGs in screenshots/g7a/. Release event-only playthrough took 0.495 s. Throttled 1080p AC performance, live transfer frame pacing and a full manual playthrough await user verification.
- Bridge fix 1. The event playthrough sets seated directly. The physical fixture uses a prescribed aim and maximum carry reach. Actual carry forced identity rotation, selection required the held centre within 0.60 m, and Tab cleared the held index. The old green ghost also meant dimensions matched, independently of insertion eligibility.
- Bridge fix 2. Added a 90-degree R turn for the carried beam, an aimed dock capture volume with swept lift, alignment and lowering, and red/green destination feedback derived from the insert decision. Tab preserves the carry and a focused E can seat a green bridge with a free cursor. Release compiled and the Jolt campaign fixture passed.
- Bridge fix 3. Added --bridge-input-test using focused Windows key, relative mouse and wheel events in the story loop, with isolated settings and checkpoint. Release and Debug passed edit, carry, puzzle, playthrough, room-tour, camera and bridge input checks. Both input runs arrived on the far deck with the sideways beam automatically aligned. Release tested recapture and Debug tested E with the mouse free. The Debug overlay ownership check and all 13 prop sheets passed. Also fixed shader naming, cached cube uploads, legacy ImGui key handling and minimized-window capture exposed by the regression run.
- Bridge fix 4. Updated the third in-game bridge hint and manual with the 3.28 m length, R turn, red/green ghost, Tab behavior, recovery and remaining controls through the portal. Puzzle tests passed with the final hint data in both configurations.
- Room 3 case interaction. The old release used a point target with a 9 cm aim radius. Added first-hit surface interaction for the case in Depth and the cell in Thermal/X-ray, explicit E prompts, mode-specific objectives and a latched lid. Fixed carried objects catching against the stabilizer lip while lifting. The --room3-input-test used real window key/mouse events from spawn through the rendered You escaped screen in Release and Debug on the RTX 3060. Edit, carry, puzzle, event playthrough and room-tour tests passed in both builds.
