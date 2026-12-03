# Android acceptance — 0.1.0-alpha.10 (code 32)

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

## Native client — журнал автора, получен 2026-12-03 (номер APK не указан)

```text
CVNative journal | omitted=0
mono_ms=149048089 OK GLES3 GPU=Adreno (TM) 610 fps_limit=0 swap_request=accepted gpu_timer=supported
mono_ms=149048094 timing_epoch reason=resume_or_settings
mono_ms=149048094 settings cap=0 vsync_request=0 accepted=1
mono_ms=149048094 timing_epoch reason=pacing_reference display_hz=120.000008 target_hz=120.000008
mono_ms=149048094 viewport=2400x1080
mono_ms=149189086 OK GLES3 GPU=Adreno (TM) 610 fps_limit=0 swap_request=accepted gpu_timer=supported
mono_ms=149189086 timing_epoch reason=resume_or_settings
mono_ms=149189086 settings cap=0 vsync_request=0 accepted=1
mono_ms=149200598 OK EDIT
mono_ms=149200598 timing_epoch reason=terrain_upload
mono_ms=149210455 Physics stress yard selected
mono_ms=149210455 timing_epoch reason=terrain_upload
mono_ms=149211549 OK PLAY
mono_ms=149211551 timing_epoch reason=terrain_upload
```

Подтверждено журналом: инициализация GLES3 на Adreno 610, viewport 2400×1080, опорная и целевая частота 120 Гц, поддержка GPU timer, принят запрос swap/VSync, запрошенный VSync=0 и лимит FPS=0, вход в EDIT, выбор Physics stress yard и переход в PLAY. В представленном отрывке нет ошибок; нет и кадровой статистики, замера наблюдаемой частоты физики, нагрузки/памяти, результатов движения или длительной стабильности. 120 Гц экрана/цель не равны измеренным 120 FPS; точный APK и SHA не указаны. Переход PLAY — частичная приёмка запуска, не полная проверка физики. Не относить к Native 296–303 без идентификатора сборки.

Следующий замер: одинаковая машина и Physics stress yard, зафиксировать сборку, пресет и действующие настройки, 20–30 секунд движения без смены режима, скопировать Device report/полный журнал с FPS, 1%/0.1% low (если доступно), CPU/GPU time, наблюдаемыми тактами физики, пропущенными тактами и количеством деталей/тел. Позже сравнить низкий, высокий и максимальный пресеты на той же сцене и 15 минут на тепловую стабильность. Новые клиентские критерии CL-G07, CL-U05, CL-N05 — в ROADMAP. Текущий журнал не закрывает эти задачи.

Native 304–315 client shell acceptance (pending): cold launch opens main screen, Continue returns to current view, MENU/Back toggles without accidental drive/camera input; cancel garage confirmation preserves active run, confirm ends it. Visit every mode category, verify original map list and shared editor remain accessible. Exercise keyboard/gamepad while menu is open, then release/re-arm; multi-touch gas/steer/brake and lifecycle neutral input. Test minimum/default/maximum sizes, opacity 35/85/100%, mirrored banks, preview/cancel/apply/defaults/restart, narrow landscape and cutouts; no overlapping buttons or inaccessible actions. RU/EN text and pressed/focus contrast. Confirm LAN discovery and manual fallback through multiplayer screen. Compare CPU/frame pacing with diagnostic HUD refresh at 10 Hz; no claim of improved FPS until measured.

Native 317–328 graphics acceptance (pending): verify new blue accent and button contrast; load each preset, Apply/Cancel/Defaults and restart. Same scene/camera at economy (50%), balanced (75%), base (100%) and high (100% + material detail/coils); custom 81%, nearest vs linear and material toggle. Check 3D resolution journal and fallback flag (2400x1080 => 1200x540 / 1800x810 / 2400x1080), full-resolution UI and touch alignment, physical cadence and same simulation state. Recreate surface by background/resume, repeat settings, change maps and compare frame/GPU times; high is not accepted until physical 120 FPS measurement. No external texture or shadow claim.

Native 329–340 acceptance (pending): verify base and high unchanged, load maximum only after confirmation, cancel preserves controls; change FXAA, texture and brightness independently, preset changes preserve brightness, restart and verify settings. At 50/75/100% verify output size, no stretched edges, FXAA silhouette filtering and stable texture attached to moving objects; brightness 80/100/120% changes scene but not HUD. Check journal actual fxaa, texture, brightness and post_fallback and compare GPU time/post draw overhead on the same scene. Test surface recreation and return to base. Real 120 FPS on high remains an explicit device gate; maximum is not a performance guarantee.

Native 341–350 graphics acceptance (pending): MSAA off/2x/4x at 50/75/100%, separately and combined with FXAA, verify actual sample count/fallback, pixel output, no stale buffers on map change, pause/resume and return to base. On devices that round 2x to 4x, 2x falls back to off rather than silently increasing GPU work. Profile GPU draw, memory and 1% lows, no 120 FPS claim. CL-R01–CL-R09 replay acceptance is planned, not implemented: see ROADMAP.

Native 351–360 regression gate (pending): same map, vehicle, camera and drive route; repeat base (100%, all effects off), high, maximum, and individually coil/FXAA/texture/MSAA2/4, after 10–15s warmup then 20s recording; cap 0 and swap off for comparable benchmark, separately test cap120/VSync on responsiveness. Copy LOG after each or combined run; build source, ci_run, perf lines, fps, low1/low01, GPU draw sample, sim_and_batches_ms, observed physics_hz (offline play), dropped ticks, input_samples, input_to_frame_avg/max, base_shader and actual effects. Input metric excludes Android event dispatch before publication, simulation-to-display and actual touch-to-photon; use repeated press/release, steering+gas/brake and camera simultaneously; compare tactile feel, no claim of fix without device test. Extended overlay off/on comparison. Keep all features; no auto quality change. Signed artifact and release from same commit use identical APK. 

Native 361–366: after CI recovery verify signed candidate build stamp and perf records. physics_hz/dropped are N/A in editor and LAN; local play reports measured rate. rolling_frames identifies sample population for low1/low01/max_ms, fps/window_ms remain interval statistics. Recheck scaled/MSAA/FXAA pixel output and frame timing on Adreno, especially on repeated settings changes. No device performance result yet.

Native 367–376: recheck base/high/maximum on same map, idle and camera-only motion versus driving and destruction. Compare upload_bytes/reused_bytes/upload_batches/reused_batches and CPU/GPU timings; values in perf are last rendered frame, not interval totals. Idle unchanged batches should show zero uploaded bytes after warmup; moving geometry must update with no stale poses, tint or missing objects. Verify both spring styles, large terrain/map replacement, context recreation and physics frequency. No real-device result yet.

Native 377–384 physical evidence and gate: author reports FPS restored on 6d178d1, CI 47060983612; base stress yard up to 355 FPS uncapped and near 120 Hz physics; maximum GPU ~14–22 ms (not 120 FPS), texture swimming observed. New build: apply material only, texture only, both, and maximum; drive forward/backward, turn and rotate camera, test rotating wheels and detached parts, ensure pattern stays on each part and terrain stays fixed. Then compare full-resolution base, high, material only, texture only, coil only, FXAA only, MSAA2/4 only, maximum; same route/camera and warm-up, no automatic quality reduction. Check pixel stability at grazing angles and minification; record actual render flags and perf. Device retest pending.


Native 385–392: physical journal for signed Release 2c032f8, CI 47063251953 (host, Windows LAN, Android and candidate all passed; publish skipped). Full resolution 2400×1080 with detail+coil+FXAA+texture+MSAA4: editor ~43–63 FPS, GPU ~15–20 ms; stress yard ~64–72 FPS, GPU ~14–16 ms with 37 bodies; flat map with one body ~52–88 FPS. FXAA+detail+coil (MSAA and texture off): editor ~82–106 FPS, engineering mission ~116–162 interval FPS, GPU ~6–9 ms. Base all optional effects off: engineering mission ~359–389 uncapped FPS, GPU ~1.5–2 ms, 9/8009 frames over 8.33 ms, no stalls/freezes/dropped ticks; physical cadence ~120 Hz. Actual display 120 Hz, not 389 Hz. Combined settings changed, so individual costs remain unknown. Heat is simulated vehicle heat, not SoC temperature; RSS ~185–217 MiB is not proof of leak. Texture visual anchoring not confirmed by author in this log. 120 FPS High remains unaccepted. New build specializes shader variants, skips invisible procedural grain, uses constant FXAA neighbor offsets and skips neutral brightness math. All effects remain independently selectable, no resolution/physics change. Re-run independent toggles on same fixed camera and route after warm-up; compare GPU time, frame tails and pixel appearance; verify variants after restart. New CI and Android physical retest pending.


Finite tire contact physical gate (a087760 baseline, CI 47065515689 passed): full resolution base convoy 311–423 interval FPS, stress yard 253–278 FPS before later repeat dipped to 121; detail+coil no FXAA/texture/MSAA 127–134 FPS; all effects except MSAA 62–68 FPS, max editor 40–44 FPS. Physics ~120 Hz with no dropped ticks. New wheel implementation: finite-width 24-sided prism sweep against static/dynamic supports, bounded heightfield tread samples, sidewall reaction, steering/camber geometry and local contact application point. Retest flat settling, narrow ledge/curb, shallow ramp, sidewall against walls, reverse/steering, moving/dynamic prop, 37-body stress yard and LAN; record wheel side contact and suspension behavior, physics rate and FPS. No device claim for new contact path. The side contact is discrete and bounded, not full wheel CCD, wheel-wheel contact or independent unsprung bodies.


Automatic benchmark: main menu, 54 cases, 4s warmup/8s measured. Isolated fresh local fixture for each run, editor/stress/convoy; settings preserved. Full-run average, bounded 65536 frame tail sample, p99, GPU sample count, actual flags, fallback frames, physics ticks/drop rate and 120Hz budget. Report copies on normal completion, partial on cancel/pause; manually copy last report from main menu. Device lifecycle, same resolution, repeat baseline drift, cancel, restart, and physical timing acceptance pending. Not an exhaustive Cartesian product, actual display presents, hardware touch or network validation.

Benchmark lifecycle: per-case atomic checkpoint, thermal status and battery temperature before/after each case, abort on viewport/refresh/context changes. Host fixture smoke tests verify the exact three scenes initialize and advance. Corrected the curb fixture: its original raised corner was geometrically outside the round tread at ground contact; the corrected corner lies within the tread footprint. Device acceptance remains pending.


Initial LAN admission regression (f41c77c physical preview): two unsuccessful external addresses and two ~1s editor gaps, server zero observed traffic. Retest using same trusted Wi-Fi first: successful private room and wrong key, invalid address, closed port, unreachable address, cancel TCP/TLS, cancel before commit, background/resume while pending, retry without restarting app. Editor must remain responsive and draft unchanged on every failure, no stale callback or stuck pending UI. On success require first validated snapshot and neutral controls; compare network_join stage entries with frame gaps, never log IP or key. Server/client journals should be captured separately. No public forwarding: actual WAN support requires secure Internet architecture and separate acceptance. Repeat stationary editor/play same graphics and compare frame timing/RSS; 120 FPS High remains unaccepted.

Check cancellation/pause immediately before and after the READY stage; no stale queued command may enter play on resume. Closed local port should report refused; unreachable routes may report unreachable or timeout. Wrong PSK must never enter play. OS codes may differ, so generic failure remains possible; do not infer cause beyond the observed stage.

Invitation physical gate: on two devices in trusted Wi-Fi/hotspot, create open/private listen room, GROUP > Share LAN invitation, choose reachable local IPv4, copy/share explicitly, paste in Multiplayer > Join from invitation, review endpoint and protected/open state, confirm, validate first snapshot/neutral control. Test multiple interfaces, no IPv4, locked admission, invalid version/port/key/address, wrong key, cancel and pause/resume, refusal with closed port; check logs/preferences contain no invite secrets. Clipboard/share is intentional disclosure; OS or receiving app may retain content. Sharing may background the app and disconnect the listen host under existing lifecycle policy: test copying first and returning to active game; dedicated always-on server UI export and host lifecycle redesign are still open. No WAN claim.

Dedicated invitation: start LAN-enabled private server, share via chooser while service runs, return to UI and verify generation/tick continuity and same actual port; client imports the shared text. Verify loopback-only, locked and stopped room cannot export; stop/restart while picker open, ensure obsolete invitation cannot be sent by callback. Listen host: prepare/share before starting; after start copy only, existing pause disconnect unchanged. Confirm both APKs use identical format and no secret in diagnostics/notification/preferences.

Shared editor: join private room, cancel during TCP/TLS, wrong key, pause before commit, verify private draft unchanged; successful join loads initial revision, leave restores private draft, keep retains workspace. Verify auto-sync, merge and reconnect. Physical acceptance pending.
