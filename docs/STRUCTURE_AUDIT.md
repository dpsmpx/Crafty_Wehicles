# Структурный аудит CV-OPT-21

База: f562f4c, CI 49152529029 (4/4). Main 44ffdd3 — предок, рабочая линия +36/-0 до OPT-21. Проверены конечные ветки cl-r08-crf6-fix, cl-r08-video-hud, sus-04b-spread-anchors, ux-s13-page-layout, w03h-map-history, world-expansion-01, feature/native-engine и release/native-preview-2026-12-09: behind=0 для рабочей линии. Открытых PR нет. Это проверка перечисленных вершин, не утверждение о каждом старом ref.

## Размер исходников

Размеры до изменения — Git blob bytes; после — UTF-8 исходник. Не метрика FPS.
- NativeActivity.java: 512427 → 507645; выделен LibraryBrowserDialog, Activity сохраняет storage, gates, callbacks, JNI и lifecycle.
- workbench.h: 63752 → 14177; 49 определений в пяти inline-модулях, прежний публичный include.
- Остались крупные render_scene_test.cpp (157047), lan_test.cpp (123853), UiLanguage.java (69890), contract_test.cpp (60633), map_editor_test.cpp (51667), vehicle_physics_test.cpp (51405), GLES renderer (45853).
- Дальнейшее разделение Activity: настройки/меню, диагностика, редакторские диалоги, LAN и replay UI. Перед переносом определить границы UI/GL/worker и ownership; не расширять видимость полей ради механического разреза.
- Тестовые монолиты разделять по самостоятельным fixture, сохраняя исходные CTest цели/регрессии. Статистика не заменяет тестирование.

## Приёмка и документация

TODO — текущая очередь, STATUS — подтверждённая история и текущая база, OPTIMIZATION — история оптимизации и зависимости, ROADMAP/SPECIFICATION — требования. История сохранена. CI обязательно полностью зелёный до интеграции; устройство, LAN и замеры CPU/GPU/RAM/APK остаются открыты. Релиз не выпускать.

## CV-OPT-22
OPT-21 CI 49156369112 success (4/4). NativeActivity.java 507645 → 492352 B; SettingsPanels.java 17816 B. Six panels return their capture callback; Activity retains apply/save, navigation, input and lifecycle. render_scene_test.cpp 157047 → 129740 B; five independent groups, same invocation order. lan_test.cpp 123853 → 56904 B; four scenario headers, unchanged CLI dispatcher and shared regression. Tests remain in original translation units/CTest targets to avoid duplicated engine parsing and preserve coverage. CI pending. Remaining Activity and broad regression files are still large; no claim of completed decomposition or runtime speedup.

## CV-OPT-23
OPT-22 CI 49209358527 success (4/4). NativeActivity.java 492352 → 445603 B; 18 dialog methods extracted (construction/logic, map editing, wheel reports). Commands still pass through Activity editCommand and existing dynamic guards; UI translation and button gates remain shared, no JNI or lifecycle moves. Remaining Activity is still a large file; continue LAN/replay/editor UI decomposition before calling it complete.

## CV-OPT-24
OPT-23 CI 49211145474 success (4/4). NativeActivity.java 445603 → 420890 B. Extract LanConnectionDialogs (18863 B) for four connection/host forms and sensitive invitation helpers; retain actual LAN runtime, active invitation generation and GL guards. ReplayDialogs (13091 B) owns recording menu, replay library, video setup and director menu; Activity retains storage mutations, playback/recording, codec export launch, workers, JNI and lifecycle. Existing UI gates and codec validation retained. CI pending; no claim of runtime acceleration.

## CV-OPT-25
OPT-24 CI 49213469809 success (4/4). NativeActivity.java 420890 → 380699 B; 9 additional map dialog methods moved to MapEditorDialogs (40562 B), 19 career/lesson/result presentation methods to CareerDialogs (26214 B), benchmark selection and confirmation to BenchmarkDialogs (1781 B). Preserve live mode checks, revision-bearing payloads, result receipt ownership, fresh map-record deletion read/commit and benchmark launch guard/state. CI pending. Remaining Activity ownership and broad tests still require work.

## CV-OPT-26
OPT-25 CI 49218089851: Android/Windows success; host failed during APT update (Microsoft optional repository returned 403), candidate skipped. NativeActivity.java 380699 → 362842 B. PartBrowserPanel owns palette dock, dialogs, query/filter state, adapter, favorites/recent and focus; Activity keeps catalog JNI, guards, refitting and native actions. OrientationControl is a standalone widget; native table cache remains in Activity. HudDetailsDialogs owns details/overflow UI; generation guards remain in Activity. No new dependencies. Full CI pending.

## CV-OPT-27
OPT-26 CI 49219532479: Host and Windows success; signed Ubuntu APT source fix confirmed. Android javac failed at OrientationControl.java:58 (duplicate local variable buttons); candidate skipped. Rename local axis button row, preserve widget behavior. NativeActivity.java 362842 → 336549 B; InspectorPanel (8705 B) owns dock and selection presentation; VehicleEditorDialogs (20736 B) owns position, transform, tuning, connection and placement forms. HudLayoutViews isolates compact parameters, scroll and docking layout. Live predicates, native command path, original position-specific guard, orientation table cache and UI control refitting remain in Activity. Full CI pending; no runtime speed claim.

## CV-OPT-28
OPT-27 CI 49228886303 success (4/4), accumulated OPT-25–27 validated. NativeActivity.java 336549 → 326689 B. EquipmentDialogs owns dialog and pages; GameHudPresenter owns chrome/game/map view rendering; HudOverflowPanel owns overflow view/list identity; HudDetailsDialogs gains camera/controller dialogs. Native state, generation gates, touch ownership, camera lock, HUD state parsing and mode changes remain in Activity. No new dependencies or tests removed; CI pending.

## CV-OPT-29
OPT-28 CI 49232528533 success (4/4). NativeActivity.java 326689 → 309635 B. Extract RoomBrowserPanel (10342 B), ActiveRoomPanel (12413 B), InvitationQrDialog (2161 B). The process-wide RoomDirectory.Scan, per-panel generation, cancellation, UI-thread result validation, fresh history reads and secure QR flag remain. Native invitation proof, JNI, connection/permission handling and session ownership stay in Activity. No new dependencies. Largest remaining files at OPT-28: Activity 326689 B, render_scene_test.cpp 129740 B, UiLanguage.java 69890 B, contract_test.cpp 60633 B, lan_test.cpp 56904 B, map_editor_test.cpp 51667 B, vehicle_physics_test.cpp 51405 B, gles_renderer.cpp 45853 B, gles_smoke.cpp 44928 B, expedition_runtime_test.cpp 44713 B, convoy_session.h 43380 B. Prioritize test modularity and dependency audit next; avoid transferring thread ownership just to reduce file length.

## CV-OPT-30
OPT-29 CI 49238807250 success (4/4). Split 19 independent contract/map editor scenario functions into six test headers. Original translation units, shared Workbench reference, scenario sequence and 310 moved check() call sites preserved; exact reconstruction of both original files from moved ranges verified before committing. contract_test.cpp 60633 → 13121 B; map_editor_test.cpp 51667 → 43962 B. CTest names/flags unchanged; no compile-time speed claim. Add candidate artifact audit of observed ELF/PE imports, raw sizes and OpenSSL notice presence/equality. CI pending.

## CV-OPT-31
OPT-30 CI 49241495615 success (4/4); Linux 78 non-load + 22 load, Windows 29 selected + 22 load tests passed. Split 19 vehicle physics scenarios into five headers, retaining shared fixture functions, same translation unit/CTest, sequence and 128 moved check() call sites. Exact reconstruction verified. vehicle_physics_test.cpp 51405 → 17400 B. Branch audit: 73 of 74 branch tips present in first 300 commits of OPT-30 history; remaining feature/native-engine compare +326/-0. No unique branch work found at check time; no main promotion. Stage only debug-stripped Android ELF copies before packaging; original build outputs untouched. See DEPENDENCY_AUDIT.md for measured experiment. CI pending.

## CV-OPT-33
NativeActivity.java 310353 → 296205 B; GameplayDialogs.java 17017 B. Eight dialog methods moved, including current HUD action validation and fleet/waypoint/mission/maintenance presentation. Live state, translation, clear input, replay/sandbox routing and command ownership remain injected from Activity. Full CI pending; no runtime performance claim.
