# Crafty Vehicles — Native engine

## Decision (2026-12-01)
Author proposed replacing Godot with a dedicated C++ engine and explicitly authorized reuse of the author's own Galdhold and other project code. Third-party components retain their own license obligations. Godot alpha.10 remains the functional reference and signed playable fallback until native parity and physical acceptance. No claim of completed migration.

## Evidence
Adreno 610, 120 Hz display, 20-part sandbox: OpenGL low ~98 FPS, high ~43; Vulkan low ~49, high ~40. Simulation cadence ~120 Hz. Vulkan high GPU samples ~19–28 ms, low ~17–19 ms. Native frozen full-resolution PCF4 baseline ~54 FPS, sorted ~60; GPU pass sum ~12.4 vs ~10.4 ms, color ~9.3 vs ~7.3 ms. Sorting parity FAIL: 44 of 15,552,000 pixels differ by >2, maximum channel error 117. Retain unsorted PCF4 as reference. No promotion of sorting or prepass; diagnose equal-depth surfaces and preserve tie winners. Native probe excludes live simulation and game UI; not a controlled whole-game comparison. Native GPU pass sum excludes presentation. Target 8.33 ms total frame at full quality, 120 Hz simulation separately. Do not trade quality or features for benchmark FPS.

## Architecture and migration gates
- C++20 with CMake/Ninja; core has no platform/Godot dependencies. GLES3 Android first based on measurements; Vulkan optional through renderer interface. SDL3 for desktop. Android NDK/JNI and thin platform layer.
- Reuse Galdhold core timing, pacing, job system, platform/input, audio, file I/O, diagnostics, UI and Vulkan infrastructure selectively after dependency review (engine source list at Galdhold commit f27f6225ee401966716db96ead179b1e58f7187f). No full Galdhold game port. First adapted module is FixedStep with integer time, 120 Hz default, 60 Hz option, explicit dropped-tick telemetry and bounded catch-up. Caller must reset clock anchor on resume; authoritative network host must detect and account for overload, not silently treat dropped wall time as simulated.
- Next: standalone Android shell, extract native_probe PCF4 renderer into reusable renderer, native geometry fixtures independent of Godot, live transforms, batching, culling, GPU/presentation telemetry and matched replay. Correct depth ties before sorting promotion.
- Port blueprint/catalog, all existing schema versions, validation, editor, undo/redo, slots/library, settings, localization and import/export. Preserve package ID, certificate, version monotonicity and existing saved data before replacing APK.
- Implement or select benchmarked native rigid-body solver with compound shapes, suspension, tires, transmission, articulated assemblies, constraints, destruction, energy, logic, cargo. Do not replace vehicle simulation with Galdhold voxel collision routines. Match offline and authoritative multiplayer semantics; ENet and protocol migration explicitly tested.
- Port UI, input, audio, all maps/templates, tutorials, career, combat/logistics modes and network features. Keep old ROADMAP requirements; compare each native feature with Godot reference tests and device acceptance.
- Independent cheap host CI on native branch; no Godot download/export for native-only iteration. Batch Android signing/builds and full reference regressions at milestones. No release or main replacement before gates pass. Existing legacy workflow remains unchanged for now; opening a PR will also trigger legacy CI.
- Device gates: matched camera/geometry, resolution, shadows/MSAA, 120 Hz presentation telemetry, pixel parity where algorithms claim equivalence, 20/128-part workloads, 15-minute thermal run, install-over and save recovery, input/lifecycle, all gameplay modes and LAN.

## Host build
    cmake -S native_engine -B build/native -G Ninja -DCMAKE_BUILD_TYPE=Release
    cmake --build build/native
    ctest --test-dir build/native --output-on-failure

Implemented source: fixed-step core and a platform-neutral vehicle model with a bounded prototype catalog, 24 proper rotations, multi-cell occupancy, transactional edits, adjacency and cab connectivity, stable compound unit-cube shape descriptors and mass/center/inertia calculations. CTest covers malformed input, rollback, six-wheel and 128-part assemblies. These are native-format fixtures, not a legacy catalog or save migration. Wheel descriptors are not simulated wheels; no physical solver, rendering, Android integration or full product parity yet. Next: port actual catalog/schema and typed ports, add rigid body/vehicle backend and native platform/render loop. CI and device acceptance are separate gates.
