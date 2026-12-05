# Android acceptance — 0.1.0-alpha.13 (code 35)

**Status: not performed on a real device.** Use signed CI artifact; this is a development candidate, not an official release.

| Area | Procedure | Pass criteria |
|---|---|---|
| Installation | Install signed APK over previous signed development build | Same package/signing key, prior slots/library/settings retained |
| Offline | Launch with airplane mode | Editor and offline modes work, no mandatory account |
| Editor | Place/rotate/mirror, undo/redo, save, reopen | Same parts and orientations |
| Recovery | Edit, wait 5 seconds, background/close, relaunch | Explicit recovery restores latest saved draft; cancel preserves it |
| Library | Save draft, rename, duplicate, export/import JSON | No lost entries; invalid JSON rejected |
| Driving | Hold gas and steer together, background/resume | No stuck command; reset and return work |
| Gamepad | Connect a controller, adjust stick/trigger dead zones and inversion, disconnect while steering, reconnect, hold controls during background/resume | Analog steering/traction reaches full range, digital controls win, brake priority, neutral until release; no stuck touch after resume |
| Graphics | Select high, shadows on, 120 FPS; Test same saved vehicle; copy log after 30 seconds; compare OpenGL and experimental Vulkan variants | Target 120 FPS at full quality, no geometry or simulation regression, actual renderer/display/CPU/GPU timing logged |
| Stress | 128-part vehicle and four-player room | Record report, observe stutter and disconnect behavior |
| Mechanisms | Lift, logic brake, cargo gripper/winch and trailer | Functional controls, damage and reset |
| Maps | Ice slalom, ridge bridge, precision yard, freight terminal, hill proving ground | Ordered gates, stationary checks, direction arrows and stable summit parking |
| Network | Two devices same LAN, join/edit/race/freight; four for teams | Both peers agree on results, disconnect releases cargo |
| Lifecycle | Repeat background/resume, rotate device if allowed, restart | No crashes, lost designs or stuck input |
| Thermal | 15-minute drive at target FPS | Report FPS degradation and subjective heat; measure battery separately |

Device report: Settings > Device report, or driving toolbar. Start measurement, play for 20 seconds without changing mode/profile, reopen and copy. No addresses, identifiers or design contents in report. Headless measurements do not certify GPU performance, thermals or battery. Record device model/Android version manually if willing. Record pass/fail and exact reproducible steps for failures.

Build 26: both GL and Vulkan physically launched and Test ran on Adreno 610. Wheel visual regression reported (hub/tire overlap or see-through). Build 27 returns wheels to original opaque child hierarchy. Verify all wheel types from both sides while stationary, steering and moving, on both backends. Compare full-quality 120 FPS logs; no headless certification of actual visual output.

Native probe: install alongside the game, launch in landscape, inspect whole scene and verify actual window dimensions, MSAA >=2, four shadow cascades and correct GPU. Let orbit run for 30 seconds; copy full log. This is a fixed rendering experiment without full game UI/physics; compare cautiously. Visual parity and native game integration are separate gates.

Build 29 probe: run uninterrupted in foreground for 80 seconds until A/B complete; copy full log. Compare both phases, matching orbit times; no separate main game retest needed unless regression suspected. Inspect visual differences between phases. GPU pass sum is not whole-frame or presentation time; -1 is unavailable. Actual visual parity still open.

Build 30 native probe: wait for full-resolution pixel parity results and all four PCF9/PCF4/PCF4/PCF9 blocks (88 seconds after readbacks), until A/B complete. Copy entire log, including parity verdict. If readback unsupported or parity fails, do not claim equivalence. Main game unchanged apart from version metadata.

Build 31: on main APK check graphics settings show 120 Hz by default, restart after selecting 60 or 120, compare same vehicle and route at high/120 FPS. Check observed_physics_hz near configured rate, steering response, suspension, collisions, energy, joints, combat, and host/client play; no assumption of full equivalence. Native probe: 88 seconds after six-pose readback, PCF4 vs depth prepass; copy full log including parity verdict. The probe still contains no live solver.

Build 32: install native probe only; wait for opaque_order_parity and four 22-second ABBA blocks. Copy whole log after A/B complete. No quality downgrade. 120 Hz sandbox physical cadence validated in Build 31; multiplayer, complex assemblies and collision behavior still require acceptance.

Build 33 follow-up: CI 47544356667 failed at device acceptance because the test hardcoded alpha.10. Compare nonempty project version, runtime diagnostic version, and Android export preset version instead; separately retain the default 120 Hz assertion. Keep build 33 (no published alpha.11). CVM3 fixture now partitions ground and starter vehicle by vertex range, validates whole-surface ownership, and provides a separate rigid GPU transform path for both PCF4 color/normal and all four shadow passes. No per-frame vertex uploads in the moving GPU demo. Compare six full-resolution moving poses against CPU-baked reference geometry (temporary uploads only during validation), restore original buffers, then run unchanged frustum ABBA and display the scripted rigid vehicle with moving shadows. CPU regressions cover identity, rigid normal length and translation. No live solver, wheel articulation, full game integration or speed claim; device parity and CI pending.

Build 34: build 33 CI 47545143109 and publication 47545473753 succeeded. CVM4 exports immutable per-vertex object IDs (ground, chassis, four wheels) and actual Godot wheel pivots/steering flags; rejects missing/invalid IDs, mixed-object surfaces and invalid pivots. A single std140 pose palette of six mat4 (384 bytes) per dynamic frame is shared by color and all four shadow passes, with buffer orphaning rather than modifying in-flight storage. Scripted chassis motion plus independent wheel roll, front-wheel steering and suspension offsets; CPU-baked six-pose parity comparison covers all objects. Static frustum ABBA unchanged. No per-frame vertex or index uploads in GPU motion path. No live solver connection, explicit fenced buffer ring or device acceptance yet; no FPS gain claimed. Main game retains full quality and default 120 Hz physics.

Build 35: build 34 CI 47545915399 and signed publication succeeded. Architectural decision: retain Godot physics, gameplay, UI, networking and persistence while their measured performance is sufficient; replace only proven bottlenecks. Native GLES3 is an experimental graphics subsystem, not a mandate to replace the entire engine. Export a bounded CVP1 replay (481 samples at 120 Hz, six rigid world-delta matrices per sample) from the actual Godot starter vehicle and proving ground with live gravity, suspension, traction and steering. The native probe validates header, size, rigid matrices and identity initial state, plays the recorded poses through the existing UBO with camera following chassis, and compares six CPU-baked versus GPU-rendered moving poses at full resolution. Static frustum ABBA remains unchanged. Replay loops with a discontinuity at its boundary, nearest 120 Hz samples; no interpolation or interactive live bridge yet. Main gameplay renderer unchanged. CI/device validation pending.
