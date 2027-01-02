# Архитектура Native
Текущий статус сборок и интеграции — [STATUS.md](STATUS.md). Приоритеты — [TODO.md](../TODO.md).

| Слой | Исходники и ответственность |
|---|---|
| Модель | native_engine/core/blueprint_domain.h, legacy_catalog.h, frame_domain.h, part_settings.h — стабильные ID, каталог деталей, 24 ориентации, проверяемые конструкции |
| Обмен | blueprint_json.h (schema 1–8, запись 8), frame_json.h (cv-hybrid 1–2), map_json.h (cv-map 1–11), bounded_json.h; валидация до замены |
| Физика | fixed_step.h, physics_world.h, rigid_body.h, vehicle_physics.h, actuator_joint.h, fracture.h; 120 Гц |
| Подсистемы | energy_runtime.h, thermal_runtime.h, logic_runtime.h, transmission.h, combat_pulse.h |
| Игровые правила | play_session.h, training_mode.h, match_session.h, convoy_session.h, coop_cargo.h, expedition_maps.h |
| Представление | render_scene.h, render_mesh.h, render_camera.h, material_texture.h, audio_frame.h; отделено от игрового состояния |
| Сеть | net_protocol.h, tls_context.h, tcp_transport.h, lan_session.h, dedicated_room.h, shared_editor.h; согласованные версии клиента и сервера |
| Повторы | replay_archive.h, replay_recorder.h, replay_playback.h, replay_timeline.h |
| Android | NativeActivity.java, native_activity.cpp, UiLanguage.java, NamedLibrary/LibraryStore, ReplayStore/ReplayJournal; Java/JNI, отдельный сервер |

Сборка CMake C++20, OpenSSL 3, GLES3 для графического клиента. Сохранения: ограниченные JSON-пакеты в CRC-защищённой библиотеке, AtomicFile; 64 записи, до 256 КиБ на запись, до 8 МиБ библиотека. S01/S02 не меняют формат. Результаты симуляции не подменяют чертёж. Сетевой хост авторитетен; не использовать WAN как поддерживаемый режим без отдельной приёмки. Не переносить исторические требования Godot/ENet/Jolt на текущий движок.
[Полная предыдущая редакция и история этапов](https://github.com/dpsmpx/Crafty_Wehicles/blob/bf5cf5e5eff86b3583bc9adaa6d4abebb25cc3de/docs/ARCHITECTURE.md) (зафиксированный снимок, не текущие инструкции).

## Модульность
`engineering_presets.h` — фасад; рецепты машин, карты, карьера и инженерная диагностика разделены на `engineering_vehicle_presets.h`, `engineering_map_presets.h`, `engineering_career.h`, `engineering_diagnostics.h`. `editor_geometry.h` отвечает за проекцию и привязку, `editor_report.h` — за отчёты. `UiLanguageBase1–4` — последовательные части исходного словаря, `UiLanguage` сохраняет API и порядок перекрытий. [План оптимизации](OPTIMIZATION.md).

Workbench command routing: `workbench_commands_active.h`, `sessions.h`, `maps.h`, `launch.h`, `construction.h` (all prefixed workbench_commands_); original ordered dispatch with optional unhandled result. Android: VehicleTemplates, AndroidInputRules, ReportText, ModelComparisonImage; Activity owns lifecycle/JNI and thread coordination.

Vehicle: `vehicle_physics.h` is the public class/facade; `vehicle_tire_forces.h`, `vehicle_telemetry.h`, `vehicle_factory.h`, `vehicle_fracture_runtime.h`, `vehicle_step.h`. Render: `render_mesh.h` facade over primitives, instances/LOD, part models and terrain mesh. JNI: `native_activity.cpp` includes ordered `native_*.inc` fragments in one TU; state and thread ownership unchanged.

PhysicsWorld: `physics_world.h` public World class, `world_types.h`, `world_joint_solver.h`, `world_topology.h`, `world_step.h`. Network: `net_protocol.h` facade over wire/snapshot/visual/equipment/competition/roster/host/replica; `lan_session.h` facade over handshake/host/client. Keep protocol and TLS compatibility; inline definitions maintain header-only behavior.

Android HUD: LatestUiValue<T> owns latest-only producer/UI dispatch; NativeActivity owns mode/lifecycle and view updates. HudTextCache is a UI-owned single-entry cache keyed by primary/game text and language. UiLanguage.hud preserves original field/line delimiter semantics in a linear scan.

Android catalog/library presentation: PartCatalog.SearchIndex and VehicleTemplates.SearchIndex prepare localized searchable labels for a single dialog language; live filters still receive current favorites and recent IDs. LibraryBrowserModel owns one immutable collection snapshot, stable row IDs and lazy date/size labels; NativeActivity retains dialog/navigation and persistence ownership. NamedLibrary metadata-only updates share internally owned immutable payloads, with defensive copies for incoming/outgoing arrays.
