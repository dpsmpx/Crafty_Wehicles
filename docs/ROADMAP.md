# ROADMAP

Статус: [ ] не завершено, [x] реализовано и проверено в указанном объёме. Реальный Android — отдельная обязательная приёмка.
## 0.0.1 — вертикальный срез
- [x] Утверждённые требования и модульные границы
- [ ] Godot project, сцена, палитра, Android export (desktop headless CI passed; APK pending)
- [x] Каталог, модель, валидация, граф связности, версии (domain CI)
- [ ] Шаблон и пустой чертёж, экранный редактор, камера, поворот
- [ ] Сохранение/загрузка, безопасный ввод JSON
- [x] Сборщик, физика, полигон, переключение editor/test (headless smoke CI)
- [ ] Touch, keyboard, gamepad, сброс, телеметрия
- [ ] Headless тесты, CI и APK
- [ ] Проверка на Android (FPS, ввод, стабильность, игровой цикл)
- [ ] Начальные боевые модули, мишени и грузовой маршрут (новый срез)
## 0.0.2 — конструктор
Undo/redo, команды и история, 24 ориентации, многоклеточные детали, порты, симметрия, копирование, покраска, выделение, жесты, каталог/поиск, библиотека чертежей и импорт/экспорт, RU/EN, настройки HUD и качества.
## 0.0.3 — механика и повреждения
Кластеры, масса/инерция, улучшенная подвеска, сцепление, трансмиссия, различные оси, шарниры, поршни, разрушение соединений и обломки, энергия/мощность, электрические цепи, датчики, безопасные логические схемы. Стресс-тесты больших конструкций и миграции. Броня, повреждение деталей, функциональное отключение модулей, отделение кластеров, сцепки и физические прицепы, крепления и целостность груза.
## 0.0.4 — режимы
Режимы как модули: гонки, препятствия, инженерные испытания, таймеры, контрольные точки, сохранение результатов, карьера и разблокировки, несколько карт, звук и обучение. Боевой полигон, башни, боезапас, AI, PvE, боевые результаты; грузоперевозки на машине и прицепе, сложные маршруты, погрузка и доставка.
## 0.0.5 — мультиплеер
Авторитетный хост, ENet, LAN, комнаты, интернет по IP, сетевой протокол и проверки, интерполяция, совместный редактор с ревизиями, кооператив, гонки, PvP (дуэли, командные бои, захват точек), совместные перевозки, тесты задержек/разрывов, позже relay/выделенный сервер. Не требовать онлайн для одиночной игры.
## 0.1.0 — альфа
Профилирование на Android, настройки графики/30–60 FPS, адаптивный интерфейс, контент, стабильность, подписанная APK, регрессии и тестирование игроками.
## 0.2–0.9 — расширение
Онлайн-каталог, новые карты и детали, продвинутая механика/логика, водный/воздушный транспорт с отдельными backend-модулями, выделенные серверы, модерация.
## 1.0.0 — релиз
Завершённые основные режимы, стабильные сохранения и сеть, оптимизация, проверка устройств, документация, лицензии, публикация.

### 0.0.2 progress (source, verification pending)
Bounded undo/redo; X-axis symmetry; copy selected part; ghost preview and collision feedback; 3 local save slots; camera orbit and pinch; FPS and shadow toggles. Remaining: persistent settings, 24 orientations, multiselect, full library/import/export, RU/EN and device usability verification.

### Next progress
Previous CI 46395268218: green, debug APK exported and signature verified. Added persistent settings, RU/EN for current UI, group selection/copy/paste, app-local JSON exchange. Pending new CI, mobile file picker/share, advanced placement, 24 orientations and physical device acceptance.

### Spatial construction progress
Added source for 24 cube rotations, 5 multicell structural parts, occupancy and transactional placement, face-contact graph, schema migration and physical shapes. Verification pending. Remaining typed ports, configurable connections, wheel backend extension, profiling, physical trailers and damage.

### Articulated vehicles
Added first compatible port pair, cluster partition, physical pin joints, unpowered custom trailers, template and trailer cargo checkpoints. Pending CI and device checks. General typed ports, powered joints, decoupling, damage and cargo integrity remain open.

### Damage and cargo integrity
Runtime durability, damaged engine power, detached parts, breakable/manual hitches, cargo integrity and failure. Pending CI. Next: accurate contact damage, grouped debris, collision and battle hit feedback, AI opponents, powered joints, cargo load/unload.

### Combat progress
Added shared weapon runtime, finite magazines/reserve, manual/automatic reload, three new weapons including auto-tracking turret, traces, AI arena, vehicle hit routing, victory/defeat and battle template. Pending verification. Remaining AI navigation, weapon groups, heat/energy, projectile variants, multiplayer and balance.

### Energy progress
Added source for electrical components and circuit partition, batteries/generators, energy-limited motor, switch, lamp, damage-aware topology, electric template and catalog pagination. Verification pending. Remaining directional ports, individual control groups, powered mechanisms, logic/sensors, energy weapons and charging logistics.

### Powered mechanisms
Added oriented servo/piston ports, powered hinge and slider, separate moving assemblies, target adjustment, lift template, damage release and physical movement tests. Pending CI. Remaining grippers, winches, loose cargo, sensor/logic control, individual saved channels and tuning.

### Loose freight
Added independent cargo body, gripper and winch, energy-aware attachment/reeling, freight mission, checkpoint/unload validation, integrity, controls and template. Verification pending. Remaining multi-crate transport, fastening to platforms, richer routes, sensors, automation and saved control channels.

### Automation
Added 10 logic/sensor parts, bounded channel runtime, timers/comparators, configuration dialog, schema 3, manual signals and actuator/lamp automation. Verification pending. Remaining visual graph editor, more output targets, individually configured switches, multi-cargo and mode expansion.

### Extended automation
Added channel-based visual connection overview and editing, per-switch manual/relay control, cab throttle/brake channels, opt-in traction, automatic freight attachment and cable length, obstacle braking template and regression tests. Pending CI. Next: multiple cargo, varied routes, races, engineering challenges, results and career.

### 0.0.4 track modes
Added circuit and sprint time trials, quarry engineering trial, course selection, ordered checkpoints, timer, damage and deadline failure, medals and persistent personal results. Pending verification. Remaining multi-cargo, surface physics, career unlocks, richer maps and results for battle/freight, sound/tutorials, multiplayer.

### Career and surfaces
Added separate career records and mode, medal-based part and map unlocks, career build/run validation, marsh trial, contact-based asphalt/grass/gravel/mud/ice friction and rolling resistance, display and tests. Pending CI and physical tuning. Remaining multi-cargo, AI racing, battle/freight records, sound, tutorials and multiplayer.

### Multi-cargo logistics
Added two-crate convoy, per-cargo health and route progress, independent gripper/winch/deck attachment, platform transfer and securing, shared equipment reservation, simultaneous delivery with final stationary unload, longer mixed-surface obstacle route and tractor/trailer template. Pending CI/device validation. Remaining multi-slot decks, mission records, additional cargo types and routes, race opponents, audio/tutorial, networking.

### Competitive races and mission records
Added AI races on circuit/sprint, synchronized start, two physical cars, progress ranking/finish order, mission medals and persistence, unified results view. Pending verification. Remaining AI path tuning, audio, tutorials, career balancing and multiplayer.

### Audio
Added cached synthesized PCM sounds, spatial vehicle/weapon/impact/mechanism/equipment audio, bounded sources and rate limits, volume controls, persistent settings and tests. Pending verification. Next: tutorial missions, UI/mobile optimization, networking and multiplayer.

### Interactive lessons
Added six guided exercises covering construction/driving, trailers, electricity, powered mechanisms, logic and freight; actual build/runtime checks, isolated workspace, saved completion and RU/EN guidance. Pending verification. Next: mobile UI optimization, network protocol, multiplayer.

### 0.0.5 room foundation
Added ENet direct-IP host/client, protocol version handshake, room roster, validated blueprint publication with owner revision and size/rate limits, explicit local copying, RU/EN room dialog, Android Internet permission and real loopback integration test. Pending CI. Next: authoritative vehicle simulation, input/snapshot protocol, interpolation, LAN discovery, cooperative editor and game modes.

### Network driving
Added shared sandbox with host physics and client visual replicas, bounded input and snapshot streams, damage visibility, driving UI and real ENet integration test. Pending CI. Next: articulated vehicles, LAN discovery, cooperative editor, network modes, network performance and device tests.

### Network articulated vehicles
Added host jointed assemblies and client group replicas, wheel transforms, link state and bounded debris replication, remote hitch, actuator and electrical commands. Pending CI. Next: LAN discovery, collaborative editor, competitive and cooperative network modes, latency testing.

### LAN and network quality
Added LAN room discovery, selected-room join, direct IP fallback, RTT/jitter/missing snapshot telemetry, bounded interpolation and extrapolation, real UDP and ENet loopback tests. Pending CI. Next cooperative editor, network races/combat/freight and device/network stress tests.

### Shared construction
Added authoritative collaborative blueprint editor, reliable operation proposals and canonical revision snapshots, conflict rejection/retry, mirrored edits, logic configuration, host undo/redo, late join, isolated workspace and explicit local copy. Pending CI. Next: network racing and combat, co-op freight, network stress and Android UI tests.

### Network racing
Added two race tracks for 2–4 players, shared countdown, host-only checkpoint and finish calculation, standings, DNF, session result display and loopback integration test. Pending CI. Next: network weapon replication, PvP/team modes, co-op cargo, persisted multiplayer records and stress testing.

### Persistent network race records
Added local race attempt/finish/win counts, best time/place, independent storage and UI, once-per-session terminal event and validation tests. Pending CI. Next network weapons and PvP, teams, co-op freight, performance and real devices.

### Network combat
Added PvP and team elimination sessions, host-owned weapons and damage, bounded visual shot replication, ammo and turret telemetry, reload, countdown, terminal winner/draw, ENet PvP tests. Pending CI. Remaining team-specific verification, capture points, co-op freight, network records, stress and device tests.

### Team capture mode
Added three capturable zones, team scores, contested and retake behavior, score/time/end conditions, team-colored labels, validated replication and four-player ENet test. Pending CI. Next co-op freight, persistent battle results, stress and mobile optimization.

### Cooperative freight
Added shared convoy mission with independent cargo, per-player equipment and ownership, network pose/route/condition state, host physics and energy, disconnect release, cooperative completion and ENet test. Pending CI. Next persistent battle/co-op records, network stress, Android performance and alpha preparation.

### Signed development baseline and network achievements
Added battle and cooperative mission records, validated independent local counters and terminal events, release signing on trusted main CI with certificate/manifest verification and SHA256 artifacts; PR debug builds unchanged. Version 0.0.5 code 5. Pending CI and Android physical acceptance. Next performance profiling, stress, mobile UI and alpha content.

### Alpha performance baseline
Permanent signing verified by CI 46426012637. Added compact binary physical snapshots, network payload instrumentation, throttled HUD, shared primitive mesh resources and four-peer maximum-size blueprint stress test. Pending CI. Next Android performance profiles, responsive controls, measured device profiling, additional stress and content.

### Adaptive graphics and diagnostics
CI 46427298024 passed with 53.8% smaller serialized stress snapshots. Added fixed and adaptive graphics quality, 30/60 target, preserved 60 Hz physics, persistent settings, performance overlay and manual controls. Pending CI. Next responsive editor/drive layouts, content and Android device acceptance.

### Responsive mobile interface
Four editor tabs and pinned essential controls, horizontal toolbar scrolling, retained scene while paging catalog, responsive touch control presets and live settings in all driving modes. Pending CI. Next rendering draw-call batching, additional content and Android acceptance.

### Instanced rendering
Added static geometry batching in editor, host physical clusters and client replicas, change-only batch rebuild, preserved dynamic parts, damage updates and explicit bounds. Fixed cursor mesh mutation. Pending CI. Next template library, content and engineering challenges, Android profiling and alpha acceptance.

### Vehicle library
Added 15 built-in validated designs including six new vehicles, category/search UI, mass/wheels/cluster statistics, career unlock checks, recommended mode/track and undoable loading. Pending CI. Next additional engineering trials and maps, local blueprint library expansion and Android alpha acceptance.

### Engineering map expansion
Seven total tracks, including ice slalom, elevated bridge and precision yard. New checkpoint-specific height/stop requirements, physical surfaces/obstacles, career unlocks, results and scrollable selection. Pending CI. Next user blueprint library, further content and signed alpha acceptance.

### Personal blueprint library
Added separate local collection of 64 named designs, including incomplete drafts, validated atomic writes, search, rename, duplicate, explicit overwrite/delete confirmation, copy existing slot and JSON exchange. Pending CI. Next signed alpha candidate preparation, device acceptance checklist and profiling.

### Alpha candidate
Prepared 0.1.0-alpha.1 code 13, mobile draft recovery, opt-in 20-second device measurements and Android acceptance checklist. Pending CI and actual device acceptance. Official alpha release remains gated on testing and corrections; future expansion is separate.

### Component browser
Added bilingual search, exclusive categories, favorites, availability filtering, catalog-derived technical properties and isolated 3D preview; preserved quick pages and career restrictions. Pending CI. Next remaining engineering/weapon controls and device acceptance.

### Individual wheel tuning
Added seven bounded per-wheel parameters, mirrored editing, defaults/reset, undo and clipboard preservation, schema 6 migration and protocol 15 host-validated shared editing. Applied to existing wheel physics and surface grip. Pending CI. This is per-wheel tuning, not a multi-speed gearbox; next transmission and further mechanisms, plus actual Android acceptance.

### Configurable transmission
Added optional cab-based direct/automatic/manual drive, road/crawl/sport presets, four forward bands, manual neutral, reverse input, speed-dependent taper, automatic shift hysteresis, 250 ms interruption and directional guard. Blueprint schema 7, protocol 16, authoritative gear actions and one-byte gear snapshot, RU/EN controls, tests. Pending CI. Simplified arcade force model, not mechanical gearbox simulation. Next mechanism extension and device acceptance.

### Unified drive input and gamepad controls
CI 46579521802 passed including signed build 21 and configurable actuators. Added common offline/network input mixer, adjustable stick and trigger dead zones with rescaling, optional gamepad/inverted steering, digital priority, focus/pause and controller-change neutral rearm, fresh-touch requirement after layout or lifecycle changes, and regression checks. Build 22 pending CI. Android and physical gamepad acceptance remain open.

### Android build integrity
Build 22 Godot tests passed; signed export verification failed due to stale hardcoded versionCode. Derive expected version from Android preset, retain fixed package/certificate/ABI checks, reject invalid/duplicate metadata, add CI fixtures and a project launcher icon. Signed build verification pending; device acceptance remains open.

### Directional engineering trials
CI 46581529010 passed including signed build 22. Added freight terminal and hill proving ground (nine maps), physical loading lanes, turning islands, continuous three-metre gravel climb and descent, mud and bumps, heading/upright constraints, continuous dwell with reset, directional markers, bilingual HUD and career gates. Existing generic track test extended for orientation; dedicated wrong-heading, tilt, elevation and physical ray regressions. Build 23 pending CI. These are offline engineering trials; network race catalogue unchanged. Manual full-route balance and Android acceptance remain open.

### Performance recovery (priority before more gameplay content)
Build 24: mobile low quality default and migration, leaner rendering, topology-indexed physics/logic/energy hot paths, independent FPS overlay, comparative headless physics benchmark and documented Android acceptance. Existing 60 Hz simulation and default backend retained pending comparative tests. See PERFORMANCE.md. Device FPS target not yet measured.

### Full-quality performance priority
Target 120 FPS on high without simplifying logic or graphics. Build 25: exact batching, resource reuse, 120 cap, full log copy and timing breakdown; alternate Vulkan renderer experiment. No backend promotion without measured results. Pause new gameplay content until performance is characterized. See PERFORMANCE.md.

Build 26: device log points to rendering rather than physics. Exact cross-wheel instancing, render pass diagnostics, deferred Test transitions, FPS cap migration, Vulkan manifest typing fix. No simplified rendering or physics. Real-device comparison pending.

Build 27: retain GL primary after physical A/B; correct wheel visual regression by restoring direct hierarchy; introduce material-grouped indexed mesh packet abstraction and static chassis adapter, with exact geometry tests. Native specialized renderer remains a future implementation task, not a completed migration. GPU target 8.33 ms total frame, full quality.

Build 28: native renderer prototype (separate install, frozen actual game geometry, full window resolution, MSAA, cascaded shadows, GPU/CPU telemetry). No runtime replacement or visual parity claim; subsequent work must bridge live simulation and maintain all features. GL remains primary in the game.

Build 29 native renderer A/B: separate shadow/color GPU timers, original vs algebraically equivalent shader path, packed lossless indices, position-only depth buffer, tile depth discard. Gate further work on actual results and visual equivalence. Full gameplay and quality unchanged.

Build 30: target dominant color pass with four weighted bilinear PCF fetches (same kernel), CPU ideal-filter regression and real GPU pixel parity gate; ABBA measurement. Do not integrate candidate on visual mismatch. Native gameplay bridge remains open.

Build 31: physical PCF4 acceptance passed; maintain it as native reference. Evaluate full-quality depth prepass with parity gate. Game 120 Hz default, selectable 60 Hz, fixed-time steering, impact and packet timing; dedicated solver smoke and matched-duration CPU benchmarks. Validate 120 Hz on all game modes and real devices before stable release. Native engine integration remains open.

Build 32: reject depth prepass on pixel mismatch; test immutable front-to-back opaque surface order at full quality, separate from shadows; validate device image parity and GPU times. Future: live per-object transforms, frustum culling, batched GPU uploads, bounded frame-in-flight buffer ring and presentation timing. Physics remains 120 Hz default.


Build 33: CI for build 32 succeeded; physical opaque-order results are not available in this session. Keep PCF4 in original order as reference. Independently test conservative camera-frustum AABB rejection of complete original surface spans, using six homogeneous clip planes and a floating-point boundary guard. Merge adjacent visible index ranges, preserve order and original geometry/materials/MSAA/resolution; all four shadow passes still draw the complete fixture, including off-screen casters. Log color triangle/draw counts and full-resolution six-pose parity plus ABBA timing. Additional draws can outweigh savings; no promotion without real-device evidence. CPU tests cover all six planes, intersecting bounds, perspective and range merging. Still frozen geometry, not a live game renderer.

Build 33 follow-up: CI 47544356667 failed at device acceptance because the test hardcoded alpha.10. Compare nonempty project version, runtime diagnostic version, and Android export preset version instead; separately retain the default 120 Hz assertion. Keep build 33 (no published alpha.11). CVM3 fixture now partitions ground and starter vehicle by vertex range, validates whole-surface ownership, and provides a separate rigid GPU transform path for both PCF4 color/normal and all four shadow passes. No per-frame vertex uploads in the moving GPU demo. Compare six full-resolution moving poses against CPU-baked reference geometry (temporary uploads only during validation), restore original buffers, then run unchanged frustum ABBA and display the scripted rigid vehicle with moving shadows. CPU regressions cover identity, rigid normal length and translation. No live solver, wheel articulation, full game integration or speed claim; device parity and CI pending.

Build 34: build 33 CI 47545143109 and publication 47545473753 succeeded. CVM4 exports immutable per-vertex object IDs (ground, chassis, four wheels) and actual Godot wheel pivots/steering flags; rejects missing/invalid IDs, mixed-object surfaces and invalid pivots. A single std140 pose palette of six mat4 (384 bytes) per dynamic frame is shared by color and all four shadow passes, with buffer orphaning rather than modifying in-flight storage. Scripted chassis motion plus independent wheel roll, front-wheel steering and suspension offsets; CPU-baked six-pose parity comparison covers all objects. Static frustum ABBA unchanged. No per-frame vertex or index uploads in GPU motion path. No live solver connection, explicit fenced buffer ring or device acceptance yet; no FPS gain claimed. Main game retains full quality and default 120 Hz physics.

Build 35: build 34 CI 47545915399 and signed publication succeeded. Architectural decision: retain Godot physics, gameplay, UI, networking and persistence while their measured performance is sufficient; replace only proven bottlenecks. Native GLES3 is an experimental graphics subsystem, not a mandate to replace the entire engine. Export a bounded CVP1 replay (481 samples at 120 Hz, six rigid world-delta matrices per sample) from the actual Godot starter vehicle and proving ground with live gravity, suspension, traction and steering. The native probe validates header, size, rigid matrices and identity initial state, plays the recorded poses through the existing UBO with camera following chassis, and compares six CPU-baked versus GPU-rendered moving poses at full resolution. Static frustum ABBA remains unchanged. Replay loops with a discontinuity at its boundary, nearest 120 Hz samples; no interpolation or interactive live bridge yet. Main gameplay renderer unchanged. CI/device validation pending.

Build 35 follow-up: CI 47547058374 failed at replay export, not game physics. Godot 4.5.1 VehicleBody3D::_update_wheel constructs (right,up,up.cross(right)), a negative-determinant basis. Capture after four actual physics ticks with fixed 120 Hz, bake the actual rest poses and reverse triangle winding for reflected meshes; subsequent world delta should be proper rigid. Log initial wheel determinants and invalid object/tick instead of silent failure. Reusable Godot NativePoseSource emits CVL1 400-byte packets (epoch, sequence, six matrices); CVP1 replay is derived from these payloads. Add C++ bounded latest-frame mailbox with epoch reset, stale/invalid rejection and mutex-protected complete snapshots; CI checks all actual Godot-generated packets against replay and tests concurrent producer/consumer. The mailbox is a tested integration building block, not yet linked to the Android render thread or main game. Build 35 retained because alpha.13 publication skipped. No new quality changes or physics replacement; CI and device validation pending.

Build 36: build 35 CI 47547736033 and signed publication 47548005794 succeeded; real Godot export logged four reflected wheel bases and 15.186 m displacement, all 481 CVL1 payloads matched CVP1 and concurrent mailbox tests passed. Package the verified CVL1 recording. After existing static ABBA, standalone Android probe starts a separate scheduled 120 Hz producer thread, sends actual recorded matrix bytes via beginLive/submitLive JNI, skips overdue ticks instead of queue growth, renews generation on pause/resume/surface changes, and reads one immutable latest snapshot on the GLES thread for camera and all five passes. Logs 2-second FPS/GPU/CPU statistics, consumed sequence, repeated/skipped states and mailbox age from monotonic native receipt; these are transport metrics, not physics-to-display latency. Source remains replay, not an interactive Godot solver; no change to main game backend. Direct replay remains the pixel parity reference and fallback before initial packet. New CI and Android acceptance pending. Next: embed the bridge into the game using a supported Godot Android extension/plugin and a controlled render surface; preserve stock renderer fallback.

Build 37: build 36 CI 47548700925 and signed publication 47549014593 succeeded. Add optional CVNativePoseBridge GDExtension, pinned godot-cpp 4.5 stable commit e83fd0904c13356ed1d4c3d09f8bb9132bdc6b77 (MIT); generate descriptor and Linux/ARM64 libraries during CI, verify library in Android APK. Real sandbox game with one 15-part body and four wheels submits actual CVL1 packets after four physics ticks, releases on editor/respawn, rejects unsupported topology and invalid states. Native mailbox accepts packets and exposes sequence and 384-byte snapshot for integration. Headless regression drives real game, checks movement snapshots and generation reset. No extension is required for local source-only Godot runs; ClassDB discovery falls back without changing rendering or simulation. No native drawing in main APK yet; no GL context sharing or renderer switch claim. Native extension CI and Android runtime acceptance pending. Next isolate a render surface and consume these actual snapshots without interfering with Godot's render thread; stock backend remains authoritative.

Build 37 follow-up: CI 47549590043 failed compiling pinned godot-cpp because profile omitted OS required by src/core/print_string.cpp; include OS. Retain unpublished alpha.15/build 37. Extend optional GDExtension to accept validated immutable CVM4 geometry for the same generation as CVL1 poses. Capture actual sandbox ground (including expanded MultiMesh batches) and chassis/wheels in their current world rest transform; preserve indexed triangles, normals, albedo, UV and reflected winding, reject unsupported materials/instancing or corrupt geometry rather than hide stock meshes. Native C++ validates full lengths, bounds, finite attributes, object IDs, surface coverage and pivots, owns geometry until stream reset. Live game test requires geometry and frame progression, respawn and release. This is geometry handoff, not offscreen GLES rendering or full material parity. Next: isolated EGL surface and render-thread consumer. New CI pending.

Build 38: build 37 CI 47550073462 and signed publication 47550513017 succeeded. Reuse standalone GLES3 renderer code in Android GDExtension, on a dedicated one-shot native worker with unshared EGL ES3 context and full-window-size MSAA pbuffer, depth24 and four 2048 shadow cascades. Use current sandbox CVM4 geometry, one actual CVL1 snapshot and current chase camera position/direction; skip unused experimental order buffers. Explicit GLES3 preview button renders one diagnostic frame, reads RGBA once and displays it in Godot; normal gameplay continues with stock rendering, no continuous readback or hidden meshes. Refuse unavailable configs and dimensions above 4 million pixels, no quality fallback; desktop returns unsupported. Isolated context/surface destroyed after job, no eglTerminate on shared display, no GL calls on Godot physics/render thread. Preview is not an FPS benchmark or proof of material parity; diagnostic timing includes setup/readback. Reset waits for outstanding native job if needed. CI verifies compilation and desktop fallback; Android runtime and screenshots pending. Next: persistent native context and direct presentation, avoid per-frame CPU readback, verify parity and performance before enabling backend.

Build 39: build 38 CI 47551586133 and signed publication 47552042952 succeeded; physical Android preview not yet verified. Keep one dedicated native worker and EGL context per active sandbox bridge; reuse compiled shaders, geometry, UBO and four shadow textures between same-size requests. Bounded single pending request/result, synchronized lifecycle, no idle GPU draws, recreate context on size change, stop and join on scene reset. Optional 30-frame offscreen batch consumes latest actual Godot mailbox snapshots after the first frame; camera follows translation relative to requested camera, one final glFinish and one final RGBA readback only. Log context reuse, initialization count, setup, completed batch FPS, readback time and sequence range separately. This diagnostic runs concurrently with the normal Godot renderer, so is not a full-game FPS result or direct presentation path. Add Mesa surfaceless software GLES CI test for nonuniform image, one-shot, reuse, batch, resize, release; desktop game continues fallback. Android runtime and new CI pending. Next: native presentation without CPU readback and matching game materials, then controlled A/B.

Build 39 follow-up: CI 47552581290 compiled the native bridge and passed earlier checks but Mesa GLES test segfaulted (139), without a stack trace. Root cause not yet proven. Replace multisampled EGL pbuffer with 1x1 context carrier and explicit full-resolution RGBA8/depth24 multisample renderbuffers; choose common supported >=2 samples, resolve on GPU via glBlitFramebuffer into single-sample RGBA8 texture after every frame, read only final resolved image. Preserve four shadow cascades and original geometry. Shared standalone renderer accepts optional color target; its window path unchanged. Avoid default framebuffer invalidation on custom target, disable timer extension queries for embedded diagnostic path, reset live counters. Add phase diagnostics and mandatory gdb stack on failed Mesa test, keep test blocking. No direct screen presentation yet; explicit resolved GPU texture is a prerequisite. Keep unpublished build 39. CI/runtime verification pending.

Build 40: build 39 CI 47553396232 and signed publication 47553868668 succeeded. Mesa ES3.2 llvmpipe validated explicit 4x MSAA, context reuse (setup_ms=0), resize and release, actual game integration failures=0. Add opt-in shared-EGL GPU frame for Android Compatibility only: capture host EGL handles on Godot render thread, create worker in same GL share group, render current CVM4/CVL1 frame, resolve and finish on GPU, publish immutable texture lease with zero worker readbacks. Godot render-thread imports GLuint via RenderingServer texture_create_from_native_handle and a borrowed Texture2D; UI flips V. Block new commands while leased, detach canvas before freeing RID, stop worker on pause/reset; delete shared GL resources explicitly on owner context. Keep CPU diagnostic and normal Godot renderer. Mesa test verifies actual host texture visibility/pixel variation (CI-only readback), lease rejection, and cleanup. This is GPU-to-GPU single-frame presentation, not continuous output or full renderer replacement. Android context sharing and visual parity require physical-device acceptance; no performance claim. Next: fenced multi-buffer presentation, real camera updates, controlled renderer switching.

Build 41: build 40 CI 47555066720 and signed publication 47555574060 succeeded. Add experimental continuous Android Compatibility GPU stream with three shared RGBA8 textures, producer and consumer GLsync fences, latest completed serial selection, bounded camera/pose request, drop on backpressure, no per-frame CPU pixel transfer. Worker renders current camera/actual CVL1, resolves to a writable ring slot; Godot render-thread imports slots once and swaps stable texture proxy. Coalesce queued presentation callbacks. Show full viewport canvas below HUD, preserve Godot 3D underneath for now, stop on mode/reset/resize/pause/error, detach and finish host draws before destroying shared resources. Startup timeout and unsupported renderer fallback. Mesa two-context test checks consumer immutability, image changes, reuse and cleanup; device acceptance remains required. This is diagnostic concurrent stream, not benchmark or final renderer switch. Next: disable stock 3D only after first valid frame and controlled A/B, verify material/camera/shadow parity and dynamic geometry.

Build 42: build 41 CI 47556340471 and signed publication 47556784946 succeeded. Experimental exclusive GLES3 backend on Android Compatibility: restrict to intact stock starter, sandbox, High, full render scale and shadows. Keep Godot 3D during startup; after first valid shared texture and nonzero presentation serial attach native canvas below HUD, disable stock viewport 3D via Viewport.disable_3d, preserve scene/physics/input/network/audio. On stop, reset, graphics or geometry change, pause, resize, context/import error, or 2s presentation stall restore Godot before detaching native canvas. No automatic selection/persistence. Report actual distinct native selected frames separately from Godot FPS and serial gaps; backend/stock flag included in diagnostic context and 20s reports, cancel on fallback. Ring adds acquired/blocked counters and import fault detection. Add headless gate and measurement tests, extend Mesa assertions. This is an opt-in experimental backend, not confirmed material parity or measured mobile speedup. Next: physical Android A/B at identical High settings, matching lighting/material/camera and generalized geometry.

Build 43: build 42 CI 47557537990 and signed publication 47558077623 succeeded. Add on-device automatic ABBA comparison (Godot/native/native/Godot, each 4s warmup +20s measured, plus backend startup), starter sandbox High/shadows and 120 Hz physics /120 FPS target, stationary braked vehicle reset once, repeatable 4s camera orbit. Record per-pass host FPS, distinct native acquired FPS, native submitted/dropped/blocked, p95/p99 host frame intervals and observed physics ticks; weighted aggregate comparison, JSON clipboard and full-log event. Cancel on scene/settings/window change, movement, focus/pause, backend failure or invalid delta; restore stock renderer and input gate. Explicit test button, not auto-run. Headless synthetic controller tests order, warmup exclusion, counters and abort. Align embedded projection far=4000 with Godot 4.5.1 Camera3D default (near .05, vertical FOV65 in game); preserve 100m shadow distance and standalone probe baseline. Visual material/lighting parity still unverified, stationary workload is not driving benchmark; actual Android ABBA required. Next: device test, parity improvements and safe arbitrary scene support.

Build 44: build 43 CI 47558490542 and signed publication 47558961840 succeeded. CVM5 extends CVM4 by appending three immutable float32 attributes per vertex (roughness, metallic, specular); validate finite bounded fields and exact length. Runtime exports actual StandardMaterial3D parameters and rejects unsupported shading modes/textures/emission/normal/AO/rim/clearcoat/anisotropy instead of losing features. Embedded moving shader adds exact piecewise sRGB conversion, view-dependent Burley diffuse and Schlick-GGX direct specular using current camera, color and material data. Maintain previous standalone CVM4 shader and optimization baseline, original geometry, four shadow cascades and MSAA. Mesa tests valid/malformed CVM5, image variation from different materials and fenced streaming on CVM5; Godot tests extraction and unsupported-feature rejection. Invalidate stale geometry/pose metrics when topology/mode changes. Lighting uses existing fixed game environment constants; shadow projection/filter, additive lighting, environment/post-processing and arbitrary textures are not fully equivalent to Godot. No physical device FPS or pixel parity claim. Next: same-camera Godot/native capture parity and Android ABBA, then broaden supported materials and assemblies.
