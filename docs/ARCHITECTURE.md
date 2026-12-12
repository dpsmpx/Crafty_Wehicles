# Архитектура Native
Актуализация: 12 декабря 2026. Интегрированная база S02 (`bf5cf5e`), CI [48946176857](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/48946176857) — 4/4. Релиз 0.1.6 опубликован, 0.1.7 готовится; факт публикации определяется GitHub Releases и заданием publish-stable. Native — единственная активная реализация. Физическая приёмка Android/LAN не завершена.

| Слой | Исходники и ответственность |
|---|---|
| Модель | native_engine/core/blueprint_domain.h, legacy_catalog.h, frame_domain.h, part_settings.h — стабильные ID, 69 блоков, 24 ориентации, проверяемые конструкции |
| Обмен | blueprint_json.h (schema 1–8, запись 8), frame_json.h (cv-hybrid 1–2), map_json.h (cv-map 1–9), bounded_json.h; валидация до замены |
| Физика | fixed_step.h, physics_world.h, rigid_body.h, vehicle_physics.h, actuator_joint.h, fracture.h; 120 Гц |
| Подсистемы | energy_runtime.h, thermal_runtime.h, logic_runtime.h, transmission.h, combat_pulse.h |
| Игровые правила | play_session.h, training_mode.h, match_session.h, convoy_session.h, coop_cargo.h, expedition_maps.h |
| Представление | render_scene.h, render_mesh.h, render_camera.h, material_texture.h, audio_frame.h; отделено от игрового состояния |
| Сеть | net_protocol.h, tls_context.h, tcp_transport.h, lan_session.h, dedicated_room.h, shared_editor.h; согласованные версии клиента и сервера |
| Повторы | replay_archive.h, replay_recorder.h, replay_playback.h, replay_timeline.h |
| Android | NativeActivity.java, native_activity.cpp, UiLanguage.java, NamedLibrary/LibraryStore, ReplayStore/ReplayJournal; Java/JNI, отдельный сервер |

Сборка CMake C++20, OpenSSL 3, GLES3 для графического клиента. Сохранения: ограниченные JSON-пакеты в CRC-защищённой библиотеке, AtomicFile; 64 записи, до 256 КиБ на запись, до 8 МиБ библиотека. S01/S02 не меняют формат. Результаты симуляции не подменяют чертёж. Сетевой хост авторитетен; не использовать WAN как поддерживаемый режим без отдельной приёмки. Не переносить исторические требования Godot/ENet/Jolt на текущий движок.
[Полная предыдущая редакция и история этапов](https://github.com/dpsmpx/Crafty_Wehicles/blob/bf5cf5e5eff86b3583bc9adaa6d4abebb25cc3de/docs/ARCHITECTURE.md) (зафиксированный снимок, не текущие инструкции).
