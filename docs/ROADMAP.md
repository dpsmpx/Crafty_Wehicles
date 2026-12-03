# ROADMAP

Статус: [ ] не завершено, [x] реализовано и проверено в указанном объёме. Реальный Android — отдельная обязательная приёмка.
## Обязательный порядок дальнейшей разработки (утверждён автором 2026-12-02)

Этот порядок является текущим руководством по приоритетам и имеет преимущество над историческими записями «Next» и прежними последовательностями расширения. Все требования ROADMAP и технического задания сохраняются; уже созданные механики не удалять. Основной продукт — универсальная инженерно-боевая песочница: свободное создание машин, физические эксперименты, управление, гонки, бои и совместная игра. Логистика и ремонт — дополнительные возможности, а не доминирующий игровой цикл.

| Приоритет | Направление |
| ---: | --- |
| 0 | Исправить красный CI |
| 1 | Универсальный, удобный и свободный конструктор |
| 2 | Физика транспорта и инженерных механизмов |
| 3 | Отзывчивое и приятное управление |
| 4 | Динамичные бои и разнообразное вооружение |
| 5 | Гонки, противники и соревнования |
| 6 | Полноценная интерактивная песочница |
| 7 | Мультиплеер и совместное строительство |
| 8 | Инженерные задания и грузоперевозки |
| 9 | Карьера, обучение и прогрессия |
| 10 | Оптимизация, полная приёмка и выпуск |

Правила исполнения:
- Красный CI блокирует дальнейшее расширение до устранения причины и проверки исправления. При расхождении свежих результатов автора с запаздывающим API учитывать подтверждение автора; отсутствие записи не означает, что workflow не работает.
- После восстановления CI начать с приоритета 1, оценивать фактические пробелы по требованиям и реализовывать связанные крупные пакеты, а не бесконечно расширять одну подсистему. Переходить к следующим направлениям после достижения проверяемого рабочего среза; возвращаться к недостаткам по мере интеграции и приёмки.
- Не удалять существующие режимы, функционал, обязательные требования или поддержку сохранений ради смены приоритетов. Песочница остаётся доступной без прогрессии и экономики.
- Исправления регрессий, необходимые зависимости, проверки безопасности, производительность и совместимость учитывать на каждом этапе; приоритет 10 — окончательная интеграция, комплексная оптимизация, физическая приёмка и выпуск, а не отсрочка всех проверок.
- Отчёт по пакету разделяет написанный код, подтверждённый CI функционал и физическую приёмку. Не считать требования выполненными только по номеру этапа.
- Стартовая точка: Native 224–231, коммит `22310e94d2c243e7118d8715158e880f4ba56f86`. Автор сообщил о красном CI; конкретный сбой пока не подтверждён доступным журналом. Приоритет 0 открыт. Расширение конвоев отложено до приоритета 8, кроме обязательных исправлений и зависимостей.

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


## Единая инженерно-боевая песочница — расширение обязательного ROADMAP (2026-12-01)

Этот раздел дополняет прежние требования, не отменяет реализованные режимы и не означает их завершённую нативную реализацию. Основная разработка — собственное ядро C++20 (см. ../native_engine/README.md); Godot alpha.10 — временный эталон. Сначала нативный вертикальный срез и перенос существующего функционала, затем расширения по зависимостям. Все пункты ниже открыты до проверки соответствующих критериев.

### Принципы единого дизайна
Один каталог, один чертёж, одна модель физических тел, связей, питания, повреждений и управления для редактора, полигона, боёв, гонок и перевозок. Режимы задают цели, стартовые условия, допустимые детали и экономику, но не подменяют физику. Основной цикл: выбрать контракт/режим → собрать или загрузить машину → испытать → выполнить задачу → получить результаты/ресурсы → улучшить проект. Свободный режим без блокировок и экономики; карьера и матчевые ресурсы изолированы. Машины, карты и задания имеют собственные оригинальные визуальные ресурсы, интерфейс и идентификаторы.

### U1 — универсальный конструктор и диагностика
- [ ] U01: произвольная топология шасси в пределах проверяемых бюджетов, балки/панели/рамы, ориентации, группы, симметрия, типизированные механические и электрические порты; не ограничивать фиксированным числом колёс или готовыми шасси.
- [ ] U02: наглядные центр масс, распределение нагрузки по осям, габариты, запас тяги, питание, охлаждение, стоимость и диагностические предупреждения; объяснять причины неработоспособности.
- [ ] U03: управляемые группы механизмов и оружия, оси/кнопки, переназначение и микширование, простое автоматическое подключение совместимых модулей и опциональная ручная логика; без обязательной сложной проводки.
- [ ] U04: библиотека многоцелевых машин, готовые стартовые шаблоны, варианты одного чертежа, тест до сохранения, безопасный импорт/экспорт, исходный чертёж не изменяется повреждениями или временными улучшениями.

### U2 — физика и инженерные механизмы
- [ ] U05: произвольные 2/4/6/8+ колёсные схемы в рамках лимитов, независимая подвеска, индивидуальный привод/тормоза/руление, несколько управляемых осей, сочленённое и дифференциальное руление, разные колёса, настройка хода и демпфирования.
- [ ] U06: реальные в рамках игровой модели сцепление/проскальзывание, распределение момента, передаточные отношения, сопротивление движению, перенос нагрузки, опрокидывание, контакт с неровностями, уклоны, камни, грязь, лёд; без привилегированного движения AI.
- [ ] U07: вращательные/линейные приводы, гидравлические механизмы, карданные/шарнирные соединения, краны, захваты, лебёдки, толкатели, откидные платформы, тормозные прицепы, силовые и логические каналы.
- [ ] U08: разрушаемые связи, локальный урон, отделение кластеров и физическое таранящее столкновение; потеря колеса/двигателя/питания реально влияет на функции, обломки ограничены бюджетом.
- [ ] U09: энергетический и тепловой баланс игровых модулей, радиаторы/охлаждение, батареи, генераторы, перегрев с понятной индикацией, безопасное отключение и восстановление; расчёт по активным подсистемам, а не по каждому неподвижному блоку каждый кадр.

### U3 — динамичные боевые режимы
- [ ] U10: независимое вождение и прицеливание, фиксированные и вращаемые установки, ограничения наведения и проверка перекрытия своей геометрией, группы огня, ручной/автоматический выбор цели в пределах правил режима; HUD, сенсорное управление, геймпад, мышь/клавиатура.
- [ ] U11: игровые снаряды с полётом во времени, гравитацией, визуальным прогнозом траектории/точки попадания из фактической симуляции, игровыми эффектами отдачи, разброса и попаданий; предсказание не даёт клиенту власти над уроном.
- [ ] U12: условные типы вооружения, броня, боезапас, перезарядка, расход энергии и нагрев; баланс через массу, цену, мобильность и обслуживаемость; ни одна компоновка не должна доминировать во всех задачах.
- [ ] U13: полигон, обучение, AI с теми же физическими ограничениями, короткие дуэли 1v1, свободный бой, командный бой, захват зон, оборона/сопровождение; отдельные настройки респавна и победы, локально и в сети.
- [ ] U14: опциональный режим боя с ресурсами: единый стартовый бюджет, подбор обломков/контейнеров, ремонт, пополнение и замена/добавление деталей в безопасной сервисной зоне, выбор другой допустимой машины после уничтожения; атомарные операции, ограничение усиления лидера, отсутствие дублирования ресурсов. Матчевые улучшения не переносятся в соревновательный стартовый бюджет. Чистые дуэли не требуют сбора ресурсов.

### U4 — миссии, логистика и мир
- [ ] U15: инженерные задания с несколькими решениями — подъёмы, пересечение разрывов/неровностей, буксировка, извлечение и возврат объектов, точная парковка, преодоление препятствий, спасение обездвиженной машины; оценка времени, целостности и эффективности по правилам задания.
- [ ] U16: многомашинные конвои, роли разведчика, тягача, крана, грузовика и сопровождения; переключение между своими машинами в одиночной игре, простые команды AI, кооператив с правами управления и физической передачей груза.
- [ ] U17: комбинированные контракты (перевозка через сложный рельеф, ремонт на маршруте, эвакуация, доставка под игровыми угрозами), общие механики ремонта/снабжения/груза с боями, опциональные угрозы в гражданских задачах; мирные задания всегда доступны.
- [ ] U18: общая система правил миссий, контрольные точки, триггеры, условия успеха/провала, ограничение времени/массы/стоимости/деталей, награды и повтор; разнообразные карты, не требовать открытого мира для первого релиза.
- [ ] U19: карьера с тематическими ветками инженерии, гонок, логистики и боёв, обучением, медалями и разблокировкой вариантов деталей; не блокировать творческую песочницу, не выдавать преимущества купленных/прокачанных деталей в равнобюджетном PvP.

### U5 — пользовательский контент и сеть
- [ ] U20: встроенный редактор карт и миссий на той же схеме данных, что официальные карты: рельеф, материалы поверхности, объекты, препятствия, точки спавна, цели, триггеры, зоны, тестовый запуск и проверка завершимости; безопасный декларативный формат без произвольного кода.
- [ ] U21: локальная библиотека карт/миссий/чертежей, обмен файлами и позднее сетевой каталог с поиском, версиями, авторством, проверкой размеров/ресурсов и модерацией; без обязательного аккаунта для офлайн.
- [ ] U22: авторитетный хост проверяет физику, попадания, экономику, сервисные операции, права на машины/грузы, результаты и пользовательские карты; LAN/direct IP, затем список серверов/выделенные серверы, кооператив и PvP, защита от повторов и устаревших команд, тесты задержки/разрывов.
- [ ] U23: общая телеметрия и повторяемые сценарии для сравнения конструкций; раздельные личные, карьерные и сетевые результаты, достижения и рейтинги только при проверяемой серверной модели.

### Порядок реализации и критерии приёмки
- [ ] G1: нативный вертикальный срез — построить и сохранить 6-колёсную машину, управлять ею на неровном полигоне, вернуться в редактор; тесты 120 Гц и импорт существующего чертежа.
- [ ] G2: нативный перенос конструктора/физики/интерфейса и существующих режимов до функционального паритета; затем U01–U09 по подсистемам, используя общие модели данных.
- [ ] G3: одна машина проходит маршрут, перевозит груз и участвует в бою без преобразования чертежа; проверка отделения детали, локального отказа и ремонта; далее U10–U19. В дуэли можно сразу играть без экономики.
- [ ] G4: создать новую комбинированную миссию редактором, сохранить, импортировать, пройти в одиночку и кооперативе; далее U20–U23, сетевые регрессии, проверка ограничений и невалидных данных.
- [ ] G5: реальные Android испытания 20/128 деталей, несколько машин, повреждения/обломки, UI и сетевой сценарий; физика 120 Гц отдельно от цели 120 FPS на полном качестве (8.33 мс кадр), профили GPU/CPU, 15-минутный тепловой прогон. Не обещать достижение FPS до замеров; не скрывать ухудшение качества автоматикой. Пакетные host CI и подписанные APK на этапах, сохранение прежнего package ID/ключа/сохранений. Не удалять Godot-эталон до паритета и приёмки.

## Обязательный критерий выпуска 1.0.0 — интерактивная физика карт (2026-12-01)
Требование автора: на карте одновременно присутствуют различные физические тела, включая коробки, бочки и висячие мосты. Не заменять их декорациями или независимыми скриптовыми анимациями. Официальные и пользовательские карты используют единую декларативную схему и физический мир с транспортом.

- [ ] P01: динамические коробки, контейнеры, бочки, камни и обломки, различные размеры, масса, инерция, материалы/трение/упругость, перенос, падение, качение, опрокидывание, штабелирование. Бочки требуют цилиндрического или достаточно точного выпуклого коллайдера; коробка вместо цилиндра не является приёмкой.
- [ ] P02: статические, динамические и кинематические объекты; опоры, подвижные платформы, шарнирные ворота; контакт колёс с подвижной поверхностью, относительная скорость и равная обратная реакция.
- [ ] P03: висячие мосты с закреплёнными концами, секциями настила, канатами/цепями, ограничениями длины и подвижности, устойчивой передачей нагрузки и возможностью раскачивания, прогиба и разрыва заданных связей. Проверить заезд, проезд и съезд транспорта, а не только свободное падение секций.
- [ ] P04: физический груз, захват/освобождение, буксировка, лебёдки и совместная перевозка; объект не проходит через машину/землю и не дублируется. Локальный урон и разделение деталей/обломков по U08.
- [ ] P05: редактор карт/миссий — размещение и настройка тел, форм, материалов, начальных поз и ограничений, валидируемые ссылки, сохранение/загрузка и безопасный импорт, одинаковые данные для редактора и официальных карт. Не выполнять код из карт.
- [ ] P06: один авторитетный мир для нескольких машин и окружения, стабильные ID, состояние и синхронизация тел/соединений, сетевые ограничения, восстановление после разрыва и перезапуска миссии.
- [ ] P07: бюджет тел/форм/контактов/соединений, пространственный отбор, стабильное сложение грузов, сон/пробуждение, CCD или проверенная защита от туннелирования; измерения нагрузки и тепла на реальном Android при 120 Гц, не скрывать потери качества или отключение взаимодействия.
- [ ] G6 (блокирует выпуск 1.0.0): официальная карта с несколькими коробками, бочками и висячим мостом; машина толкает коробку, катит бочку, перевозит груз и пересекает мост, который физически реагирует на вес. Повторить в пользовательской карте и сетевой сессии, проверить устойчивость, сохранение/перезапуск и бюджет производительности. До этого требования не считать завершёнными.

## Обязательные настройки диагностики сборок (2026-12-01)
- [ ] D01: подписанные PreRelease сборки с оптимизированным Release-кодом, но отдельным признаком канала распространения: программный FPS limiter=0, VSync по умолчанию выключен где поддерживается, фактическое системное ограничение/refresh rate сообщается отдельно. Не менять физический такт 120 Гц и качество ради FPS.
- [ ] D02: PreRelease по умолчанию выводит FPS, CPU/GPU load, RAM, CPU/GPU frame time, 1%/0.1% low, время физики/пропущенные такты на экран и в структурированный журнал; системные и процессные метрики явно различать; недоступные счётчики N/A, не вычислять GPU utilization из FPS. Измерять GPU time только поддерживаемым таймером, учитывать invalid/disjoint. RAM: RSS/PSS с указанием метода, единиц и интервала.
- [ ] D03: автоматически фиксировать просадки, фризы и лаги с монотонным временем, длительностью кадра, бюджетом, режимом/картой, числом тел/деталей/контактов и доступными метриками; отделять старт, загрузку, background/resume от активного игрового прогона; фиксировать dropped physics ticks и сетевые задержки отдельно. Бounded ring, агрегирование и ограничение логов, экспорт журнала, отсутствие персональных данных.
- [ ] D04: Release по умолчанию только FPS на экране; расширенная диагностика и логирование отключены, доступны в настройках. Лимит кадров и VSync настраиваемые (предварительный default 120, не выше возможностей дисплея). Сохранённые явные настройки пользователя не перезаписывать, профиль канала применяется к отсутствующим настройкам.
- [ ] D05: CI тестирует разные каналы, значения по умолчанию, отсутствие скрытого лимита в PreRelease, корректность метрик и N/A, ограниченный объём телеметрии; подписанные APK и физические замеры Android проверяются отдельно. 1%/0.1% low рассчитываются как обратное среднее времени самых медленных 1%/0.1% кадров окна; показывать размер окна. Накладные расходы профайлера измерять отдельно.

## Гибридный пространственный конструктор — блоки и балочные рамы (2026-12-01)
Дополнительное направление U01/U05/U07/U08: сохранить весь блочный каталог и существующие чертежи; добавить полноценные лёгкие каркасы из балок и узлов. Блоки и балки могут свободно сочетаться в одной машине. Никакого отдельного двумерного режима или отдельной физики для балок.
- [ ] B01: граф пространственных узлов с устойчивыми ID, координатами, привязкой к сетке и точкам крепления деталей; ограниченный шаг/диапазон координат, валидация конечных значений и ссылок, безопасные атомарные операции.
- [ ] B02: балки между двумя узлами, включая диагонали и произвольную ориентацию; регулируемая длина, профили сечения, материалы, масса, прочность, стоимость; запрет нулевой длины, дублирующих связей, недопустимых пересечений и превышения бюджета.
- [ ] B03: крепления кабины, колёс, моторов, батарей, панелей, брони, оружия и механизмов к узлам/портам и блочным деталям; общий граф соединений, без фиктивной связи через пустое пространство; правила допустимых креплений и коллизий.
- [ ] B04: редактор 3D — выбор узла, протягивание балки до второго узла, предпросмотр длины/угла, добавление диагональных распорок, симметрия, копирование и группировка, отмена/повтор; блоки остаются самостоятельным способом быстрого строительства.
- [ ] B05: точная масса и тензор инерции балок, ориентированные коллайдеры по фактическому сечению, объединение жёсткой рамы в составное тело; не создавать отдельное динамическое тело для каждой балки без необходимости. Коллизии и нагрузки рассчитываются единым движком.
- [ ] B06: разрушаемые узлы/балки, передача усилий в упрощённой проверяемой модели, растяжение/сжатие и изгиб как параметры прочности, потеря опоры и функции, отделение кластеров и физические обломки. Не требовать полноценного FEM в первом выпуске.
- [ ] B07: шарнирные узлы и подвижные рычаги на существующих hinge/slider/rope, совместное управление питанием, логикой и подвеской. Каркасные краны, мостоукладчики и фермы используют те же ограничения.
- [ ] B08: версия схемы гибридных чертежей, безопасный импорт/экспорт, совместимость с блочными чертежами schema 1–8, единые сохранения/каталог/сетевой протокол и авторитетная валидация. Не перезаписывать исходный чертёж при разрушениях.
- [ ] B09: физические испытания лёгкого шестиколёсного каркаса, гибридной машины с бронёй и тяжёлого блочного аналога; проходимость, масса, устойчивость, разрушение, сохранение/загрузка, Android бюджет при 120 Гц. Проверить, что балки дают инженерный выбор, а не универсальное преимущество.
Порядок: после стабилизации разделения физических кластеров спроектировать гибридную схему, граф узлов и компиляцию геометрии; затем редактор и рендер, совместные сценарии и баланс. Нативный движок должен учитывать это расширение заранее.

## Упругие и гибкие соединения конструктора — дополнение B07/U07 (2026-12-01)
- [ ] S01: пружины, амортизаторы и верёвки как отдельные элементы конструктора между узлами/портами; свободная длина, рабочий ход, жёсткость, демпфирование, предельное усилие и разрыв. Верёвка только тянет, пружина работает на сжатие и растяжение; отдельный амортизатор без упругости.
- [ ] S02: граф жёстких и гибких связей: не объединять тела через упругую/канатную связь; устойчивый расчёт при 120 Гц, собственные подвески, амортизируемые платформы, сцепки и буксировка, лебёдки с питанием и регулируемой длиной. Привязка к ID деталей/узлов при разрушениях, сохранения и сеть.
- [ ] S03: простое и спиральное отображение пружин, тонкая геометрия верёвок и визуальное провисание без изменения физических параметров. Настраиваемый LOD, стабильная геометрия при сжатии и растяжении, сравнение качества/CPU/GPU/FPS/памяти на одинаковой сцене и реальном Android; выбрать default по замерам, не ухудшать физику.
- [ ] S04: приёмка — создание, сохранение, загрузка и управление машиной с пользовательской пружинной подвеской и верёвкой/лебёдкой, тесты нагрузки, демпфирования, разрыва и физического взаимодействия. Оба режима отображения сравнить в PreRelease без программного лимита FPS.

## Обязательные серверные режимы — дополнение U22/G4 (2026-12-01)
Требование автора: отдельный сервер на Android и встроенный сервер в игре обязательны для завершения проекта; их реализация может быть отложена до этапа сетевого паритета, без изменения текущих приоритетов.
- [ ] N01: отдельное Android-приложение выделенного сервера на общем нативном авторитетном ядре, без игрового рендера и локального игрока; запуск/остановка, настройка комнаты/карты/порта/лимитов, журнал, подключённые игроки, сохранение и восстановление состояния. Обычные сетевые сокеты без root по умолчанию; проверить длительную работу через foreground service с уведомлением, ограничения Android, сон и смену сети. Root только при доказанной необходимости, с обоснованием и отдельной приёмкой.
- [ ] N02: встроенный listen-server в игровом приложении Android и других поддерживаемых игровых платформах: игрок создаёт комнату и одновременно играет в ней, другие клиенты подключаются по LAN/direct IP; один авторитетный мир, локальный игрок использует ту же проверку команд, выделенные бюджеты/потоки сети и симуляции, настройки комнаты, выход и корректное отключение клиентов. Не требовать отдельной установки сервера для этого режима.
- [ ] N03: общее серверное ядро, версия сетевого протокола, правила режимов, карты/чертежи, валидация входных данных, лимиты ресурсов и прав, совместимость клиентов с обоими типами сервера. LAN/direct IP не гарантируют доступ через NAT/CGNAT: задокументировать сетевые условия и отдельно предусмотреть relay или доступный внешний адрес. Не требовать root для обхода ограничений NAT.
- [ ] N04: CI для общего ядра, headless и listen-server, совместимость протокола, многоклиентские интеграционные тесты, разрывы/переподключение, нагрузка и безопасный shutdown. Отдельная подписанная APK сервера с собственным package ID; игровой package ID/ключ и сохранения не менять. Физическая приёмка Android: отдельный сервер без рендера и встроенный сервер с одновременной игрой хоста, подключение внешних клиентов, CPU/RAM/GPU/FPS/память/сетевые задержки, длительная сессия и смена сети. Не закрывать требования по одному loopback-тесту.

## Native checkpoint 95–96 (source pending CI)
- N01/N03/N04: shared TLS LAN kernel, separate Android service, Linux/Windows headless binaries, reconnect, bounded resource/churn and persistent match result journal are implemented and covered through green CI 46747947734. Persistent physical world save/restore across process restarts is not implemented. Android lifecycle/device acceptance remains open.
- N02: listen-server gameplay already automated; add local host-only lock/unlock, remove-player without reservation, and diagnostic UI. No remote admin commands. New tests pending.
- G2/G4: native cooperative cargo, duels, teams and service duels implemented; Godot parity still incomplete: collaborative blueprint editor, authoritative racing/capture-point mode, wider content/localization/input/audio and full career parity remain tasks. Preserve reference.
- G5/G6/D05/N04: candidate bundle includes signed game and standalone Android server, Linux/Windows executables, notices and checksums from a single CI SHA. Device checklist docs/releases/v0.1.4-native-preview.5.md. Do not mark physical acceptance, 120 FPS or 1.0 release complete from CI alone.

Native 97–98: collaborative editor first vertical slice: distinct TLS draft room, canonical validated whole-draft revisions, conflict detection, explicit pull/publish, private workspace isolation and late join. Fine-grained concurrent editing/merge and shared undo, persistent room state and device acceptance remain open. Native 95–96 candidate bundle passed CI 46749856605. New CI pending.

Native 99–100: optional server-side three-way merge of per-element changes from retained revisions, bounded shared undo/redo and explicit conflict/expired-base response. Whole-draft transport and explicit publish/pull remain; compact operation stream, automatic edits and conflict UI refinement remain open. Native 97–98 CI 46751573823 passed; new CI pending.

Native 101–102: compact element upsert/delete proposals, new-ID collision remapping with reference validation, opt-in automatic publish/pull and conflict stop. Server broadcasts complete canonical states; automatic reconnect and device validation remain open. New CI pending.

Native 103: bounded same-room editor reconnect with TLS context reuse, certificate pin for open rooms, epoch verification, nonblocking retries and local base preservation. Lost acknowledgments are never automatically replayed; automatic synchronization stops until explicit reconciliation. Loopback regressions added; CI and Android acceptance pending. Persistent room storage remains open.

Native 104: CI 46761732346 passed for 103; 101–102 passed CI 46756747895. Host-only published draft checkpoint in a separate Android AtomicFile, explicit overwrite confirmation, bounded validated restore into a fresh room epoch, no credentials or private drafts persisted. Unpublished work and undo/redo history are excluded; guest rejoin required. Regression tests added; automatic checkpointing, full room history persistence and new CI/device acceptance remain open.

Native 104 correction: CI 46764142137 failed Linux cv_lan at restore published room; Windows/Android passed. Suspected immediate TCP rebind after connected room shutdown (listener previously lacked SO_REUSEADDR). Add POSIX restart-safe bind without SO_REUSEPORT, retain Windows behavior, explicitly test occupied port and same-port Linux recovery, use fresh ephemeral port on Windows. New CI pending; full history/automatic persistence remains next.

Native 104 correction 2: Linux host and Android passed CI 46765516255, including same-port room recovery on Linux. Windows MSVC rejected the POSIX-only saved_port test variable (C4189 with /WX). Restrict its declaration to the POSIX test branch; keep warnings-as-errors and all recovery assertions. New CI pending.

Native 105: CI 46767261930 passed Linux/Windows/Android and bundle for 104. Versioned bounded private checkpoint stores current canonical published draft and up to 16 undo/redo entries each; old plain JSON checkpoints still readable. New room epoch/revision and credentials on restore, no old network merge bases. Android opt-in automatic checkpoint uses a separate AtomicFile, revision polling every two seconds and at most one background write, best-effort save on leave/pause; no guarantee of last revision after abrupt kill or concurrent write. Manual saves unchanged in location. History, validation, guest and private workspace tests added. New CI and Android acceptance pending.

Native 106: CI 46768849386 passed 105. First native two-player sprint race uses authoritative host physics, three ordered checkpoint zones, ready lobby, finish tick, timeout/forfeit and result history, race markers and game listen-server selection. Existing combat roster bytes unchanged; new race mode requires updated client. Protocol and real TLS lobby/forfeit tests added; dedicated server controls, full driven course, track catalogue, countdown and Android balance remain open. New CI pending.

Native 107: CI 46812391744 passed 106 (host/Windows/Android/bundle). Enable sprint race in dedicated Linux/Windows CLI and Android server app/service, enforce fixed two-player capacity, reject imported/custom map and co-op combinations. Reject all weapon-flagged parts rather than name heuristics. Dedicated TLS race lobby/armed refusal/forfeit/result export, timeout/tie protocol tests and CLI smoke added. New CI pending; full driven course and track variety remain open, capture-point mode next.

Native 108: CI 46814631460 passed 107. Initial 2x2 central control zone; host integrates exclusive connected live vehicle occupancy at 120 Hz, contested/empty pauses score, cumulative 30 s control wins, elimination and 180 s timeout resolve result. Bounded replicated capture ledger, monotonic validation and frozen results, history/export and client zone/HUD, listen-server selection, codec and TLS lobby/elimination tests. New CI pending; dedicated server selector, full driven occupancy acceptance and additional zones remain open.

Native 108 correction: CI 46817253907 Linux and Android passed, Windows cv_lan compiled but terminated with SEGFAULT after 98.16 s; previous passing Windows cv_lan took 98.22 s. No crash stack available. Isolate capture TLS integration in independent CTest process (same cv_lan_test executable, --capture), release client fixtures before host, copy roster instead of referencing client state, add flushed diagnostic milestones including before/after regression cleanup. This is diagnostic isolation, not a confirmed root-cause fix. All previous assertions retained. Repeat CI pending; 109 deferred.

Native 109: repeat CI 46819059727 passed all required jobs and isolated capture test; earlier Windows crash root cause unconfirmed. Dedicated CLI --capture and Android Capture 2x2 selector, JNI/config validation, shared fixed capacity four, live score diagnostics. Dedicated capture TLS CTest process with invalid config, discovery, four ready peers, elimination, final replicated scoreboard/history and export checks; CLI smoke. New CI pending; driven occupancy/contested physical tests and multiple zones remain open.

Native 110: CI 46821405070 passed 109. Add independent real TLS objective integration tests with test-only server rigid-body placement (no client teleport or injected score), race gate order/finish/history, capture exclusive/contested/empty scoring, reservation and authenticated resume. Fix detached racers earning gate credit while coasting; shared attached-peer check for both objectives. CI pending; actual driver-operated full race/control and Android device acceptance remain open.

Native 111: CI 46824732916 passed 110. Expand capture 2x2 to three independent non-overlapping zones (center, west/east at x +/-20; radius 6). Each exclusive zone contributes one team tick per 120 Hz step; parallel scoring, per-zone contention, same-tick target draw and bounded score increments. Packed occupancy within existing byte, explicit protocol v16 and TLS PSK identity update; all peers must update together. Per-zone HUD/render/diagnostics/history and codec/TLS physical fixture tests. New CI pending. Track variety and full driver/device acceptance remain open.

Native 112: CI 46826708930 passed 111. Add independent five-gate slalom race on built-in arena (alternating lanes) and shared gate catalogue, keep three-gate sprint. Listen-server UI, dynamic checkpoints and next-gate color, weapon guard, roster/history/discovery and TLS physical-fixture tests. New CI pending. Dedicated slalom CLI/Android server selector next; no actual driver/device acceptance yet. New competition enum rejected by older clients; existing mode packet layouts unchanged.

Native 113: Native 112 platform jobs passed CI 46829306746; candidate packaging still in progress at update. Dedicated --slalom and Android server mode 7, fixed capacity two, race progress diagnostics, actual TLS objective fixture through DedicatedRoom, export and invalid config/CLI smoke tests. Refresh root README and native README current status, distinguish published preview from development branch and historical stage records. New CI pending. Next: course usability, actual driving, stability and broader ROADMAP parity; device acceptance remains open.

Native 114: CI 46830388530 passed 113. Replace sampled gate volume by forward swept gate-plane crossing using previous/current root pose and interpolated width/height; reverse/stationary/above/off-lane rejected, fast crossing supported. Tighten terminal finish tick, living finisher and progress bounds. Update actual TLS fixture velocity and codec tests; README verified status through 113. New CI pending. Driver-operated course, countdown, physical acceptance and remaining ROADMAP parity remain open.

Native 115: Native 114 CI 46831385021 passed. Server-owned race countdown 360 ticks, cancel on unready or missing peer, restart after readiness, inactive input/equipment until GO, zero elapsed during lobby. Race-only roster field, V17 handshake and TLS identity, HUD and dedicated diagnostics, codec and integration tests. New CI pending; no full physical acceptance. Next: audit remaining roadmap and address missing functional areas.

Native 116: Native 115 CI 46833677380 passed. U19/U23 partial: local mission/training terminal result export, separate engineering/freight/training aggregates, medal counts, score, duplicate guard per play session, bounded Java parser and C++/Java tests. Personal records only (including custom maps), no multiplayer reward. New CI pending. Remaining priorities: career branches and unlocks, interactive lessons, audio/localization/input, richer mission content and physical acceptance; no full roadmap closure claimed.

Native 117: CI 46834867299 passed 116. U19 partial: engineering/freight/training ranks at 1/3/10 completions, optional three-completion challenge unlocks, declarative bridge precision/crane integrity/target endurance variants and Android CAREER selector. No part or sandbox locks, no PvP bonuses, local unverified progression. Saturating combat counters; Java and C++ tests. New CI pending. Race career, actual part variant unlocks, per-map records, interactive learning and device acceptance remain open.

Native 118: CI 46835933173 passed 117. U19 interactive learning: three optional disposable native training sessions, actual goal/target checks, step-dependent HUD hints, Android LESSONS selector and separate completion flags; preserve original draft/map and exclude lessons from career reward. Added real driver-input parking and target simulation tests plus cargo admission. New CI pending. Full cargo driving, construction lessons, Android UI usability and localization remain open. Next: expanded mission content.

Native 119: CI 46852612027 passed 118. U15/U17/U18 partial: mixed terrain route with grade and five surfaces, obstacle precision parking, sequential two-cargo contract; ordinary declarative map validation, exchange, map selector, admission/medals and goal diagnostics from the same authoritative predicate. Added CTest for valid maps, instantiation, goal constraints and rollback. New CI pending. Full driver-operated completion and combined repair/evacuation scenarios remain open. Next: audio, localization, remaining feature parity.

Native 120: Native 119 CI 46854330119 passed. First native offline audio layer: per-tick pulse/damage/goal/result aggregation, bounded engine feedback from physical motor force and speed, deterministic original PCM, Android four-stream SoundPool, audio focus and lifecycle, persisted volume/mute, independent C++ and Java regression tests. No changes to physics/network authority. LAN spatial audio, remote events, mechanical/cargo-specific cues, and real-device sound/performance acceptance remain open. New CI pending.

Native 121: Native 120 CI 46858340779 passed Linux, Windows, Android and signed candidate bundle. Add sampled physical coupling changes and mechanism movement-start cues, server-roster local pulse/damage/checkpoint/repair/start/result feedback, co-op cargo goal/result, and distance-attenuated camera-relative stereo remote pulse from replicated vehicle position. Silent baseline on join/resync/restart, bounded samples, no new network messages; remote pulse source approximates vehicle position, not muzzle. No remote engine audio or full spatial mixer; Android playback and performance acceptance remain open. New CI pending.

Native 122: partial RU/EN localization of native Android client menus, controls, map catalogue, shared editor, settings and lesson instructions. System/English/Russian preference, live label refresh without recreating session, untranslated fallback; commands, IDs, JSON and technical diagnostics stay canonical. Add independent Java localization regression. Server app, dynamic HUD/messages, full catalogue and device layout acceptance remain open. CI pending.

Native 123: Native 121/122 green CI 46861326672/46862287845. RU client legacy part catalogue, common messages, lesson/career/slot labels and presentation-only segmented HUD translation with unknown tokens unchanged. Dedicated Android server system-locale RU/EN controls, mode labels, warnings, import/history status and foreground notification; native diagnostics and persistence remain canonical. Both Java regression suites extended. Remaining dynamic detail/structured message coverage, server manual locale override, native audio expansion and physical device acceptance open. CI pending.

Native 124: Native 123 CI 46864809324 passed. Add authoritative-snapshot rolling audio in LAN sandbox/co-op/matches, spatial rolling loop for remote LAN/offline vehicles, offline remote coupling/mechanism cues, 64-bit local JNI payload, bounded mixing and tests. Speed-based proxy only; no server/wire changes. Sandbox pulse and LAN remote equipment events remain pending explicit server telemetry. Device acceptance open; CI pending.

Native 125: Native 124 CI 46866994400 green. Server-authoritative bounded cumulative sound counters for every player in live V18 roster, sampled physical equipment, damage/pulse from simulation, atomic validation and no duplicated client equipment cues; history unchanged. Manual sandbox/co-op pulse permission unchanged. Client/server must update together. Added protocol, presentation and TLS integration assertions. CI pending; actual traffic and Android playback unverified.

Native 126: Native 125 CI 46869617524 passed. Add Android keyboard/gamepad driving, WASD/arrows, A/Space brake, stick/D-pad/triggers, independent key/device state, bounded analog mixer, persisted dead zone and stick throttle, neutral rearm, focus and unplug reset, RU/EN controls settings, atomic drive snapshot and Java regression tests. No arbitrary remapping or physical device acceptance yet. CI pending.

Native 127: Native 126 CI 46871162460 passed. Persistent independent keyboard/gamepad bindings for 13 actions, conflicts swap, unbind/defaults, pulse/gear/equipment/group/zoom shortcuts, fixed editor shortcuts and adjustable right-stick camera, RU/EN UI and Java tests. Physical input acceptance and nonstandard controller layouts open. CI pending.

Native 128 (CI 46873674494 passed): alternate right-stick axis pairs (auto/Z-RZ/RX-RY), independent camera inversion, optional signed trigger normalization, camera-only joystick input in editor, bounded range validation and host Java regressions. Physical controller layouts remain unverified.

Native 129 (CI 46875025046 passed): dedicated Android server System/English/Russian preference, live UI and mode relabeling without rebuilding forms or restarting rooms, retained map feedback, notification/channel language refresh, history/import presentation translations and independent Java regression tests. Canonical native diagnostics, room settings, credentials and exports remain unchanged. Device notification/lifecycle validation remains open.

Native 130 (CI 46876705055 passed): U19 local combat ranks based on recorded wins, attempts and personal fastest wins/completions, best successful training score and derived best medal, localized career overview. Existing aggregates retained; new personal bests start on new records and are grouped by branch, not map. No network entitlement or part unlocks. Added Java regression coverage. Native 129 CI 46875025046 passed.

Native 131–133 (CI 46878751712 passed): U19/U21/U23 local per-map records (canonical content fingerprint, exact built-in course labels, bounded 64-entry index, explicit deletion independent from aggregate totals), separate racing career, sprint and slalom checkpoint time trials plus unlockable mixed-surface endurance trial, medals/time/attempts and RU/EN records UI. Uses offline mission-zone completion, not the LAN swept gate race protocol. Modified courses have custom identities and do not count as official racing. Records are local and unverified; no part unlocks, network privileges or leaderboard. Added native map admission/identity and Java record/capacity regressions. Native 130 CI 46876705055 passed.

Native 134–136 (CI 46881240626 passed): U15/U17/U18 four combined freight contracts (hill haul, loose-cargo recovery, bridge freight, elevated transfer), sequential attachment/transport/release and vehicle parking conditions, terrain and integrity/time limits, official record identities, localized map selector, read-only mission briefing from actual map data with per-goal coordinates/tolerance/speed/dwell and design admission result. Existing declarative map schema and LAN protocol unchanged. Native C++ tests cover validity, encode/decode, reference draft admission, instantiation, initial physics, briefing, invalid goals and identity. Driver-operated full completion, recovery of a disabled vehicle, repair-on-route and combined combat missions remain open. Native 131–133 CI 46878751712 passed.

Native 137–139 (CI 46882708419 passed): U20 map-editor checkpoint list and transactional settings for referenced cargo/vehicle, coordinates, radius, vertical tolerance, maximum speed, dwell, attachment state and order; stale revision guard, invalid reference rollback, undo/redo; terrain material brush with 1/3/5/7-cell square sizes, clipped edges, no change on invalid inputs, localized Android UI. Native map editor regression tests cover goal editing, cargo rules, reordering, stale command rejection and brush history. Existing map schema and networking unchanged. Disabled-vehicle recovery, repair/supply missions and full driver/device acceptance remain open. Native 134–136 CI 46881240626 passed.

Native 140–142 (CI 46886033345 passed): U16/U17 optional offline convoy freight/service route with two physical cargos, sequential active-cargo ownership, separate mixed surface lanes, individual hold/follow orders, distinct formation waypoints and speed cap, manual-selection reset, cargo-holder protection, roster status, shared finite repair credits at a marked service pad using existing Arena::service (no cargo attached), localized UI and regression tests. Original peaceful convoy preserved. Full driver-operated route, successful repair in this route, disabled-vehicle towing and supply mechanics remain unverified/open. Native 137–139 CI 46882708419 passed.

Native 143–145 (CI 46888447827 passed): U16/U17 separate offline supply convoy, three distinct physical cargo bodies and nine ordered objectives, finite initial repair credits (25), one-time 75-credit award only after first three physical supply stages, capped at 100, cargo-holder protection and no duplicate credit. Emergency operational-cab selection on cab loss, follower orders cleared and neutral input required before driving replacement; localized menu/status and HUD supply/cab-switch counters. Added map roundtrip, ledger, selection policy, actual initial supply pickup and session regression tests. No network/protocol change, no disabled-vehicle tow or full supply delivery/repair/emergency damage integration acceptance yet. Native 140–142 CI 46886033345 passed.

Native 146–148 (CI 46890670091 passed): U16/U17 separate offline vehicle recovery scenario using actual Arena vehicle with destroyed cab and runtime-only root-body objectives (attach, tow to recovery pad, release at low speed). Explicit host-only recovery winch path allows only disabled other vehicle, temporary cargo authorization, existing rope distance/obstruction/break checks; ordinary cargo and LAN command paths unchanged. Disabled cab cannot be selected, gripper refused, visible recovery pad, menu/HUD and RU/EN messages, tests of real damage, normal cargo rejection, session physics and no premature completion. Positive recovery attachment and full route physical acceptance remain open; no restoration of destroyed cab. Native 143–145 CI 46888447827 passed.

Native 149–151 (CI 46897305302 passed): U16/U17/U19 fix evacuation target after cab fracture (largest surviving wheel-bearing chassis instead of root/cab fragment), guard explicit recovery attachment against target change; add recovery medal thresholds, completed offline convoy career results, stable versioned scenario IDs for four routes, separate branch and per-scenario records, RU/EN UI. Added positive recovery rope/physics regression and controlled-position mission completion fixture (test target only, not a driver-operated route), plus Java category/ID validation. Driver-operated full towing, full recovery integration and Android device acceptance remain open. Native 146–148 CI 46890670091 passed.

Native 152–154 (CI 46900713899 passed): U13/U17/U18/U19 mixed offline checkpoint/target exercises (patrol and freight); unified terminal outcome, shared deadline, continuous cab/integrity requirement and aggregate medal, frozen objective scoring after terminal result, no independent partial career records. Existing map schema supports both objective sets, no network protocol change. Separate COMBINED career category and official/custom map records, RU/EN menu. Added aggregate success/failure/timeout and map exchange/session tests. Targets are static exercises, not combat AI; full driver-operated completion and combined freight equipment design acceptance remain open. Native 149–151 CI 46897305302 passed.

Native 155–157 (CI 46903387461 passed): U13/U17/U18 two offline dynamic opponent scenarios (combat patrol and contested freight) in shared Arena with two autonomous pulse vehicles, pursuit/stop speed policy, normal weapon/energy/reload simulation, sequential vehicle or cargo goals, strict combined victory and continuous integrity, deadline loss, no duplicate combat career credit, stable COMBINED scenario records. Armed tow preset and physical winch commands, objective markers, localized menu and HUD. Native tests cover outcome policy, timeout, real cargo pickup and initial NPC physics; full driver-operated victories, smarter navigation and Android device acceptance remain open. No LAN protocol change. Native 152–154 CI 46900713899 passed.

Native 158–160 (Windows CI 46905727764 failed; correction follows): U13/U16 bounded deterministic 2D grid route search for offline bots, expanded static obstacle bounds from actual vehicle geometry, line-of-sight waypoint smoothing, cached periodic replanning, braking if no route, shared integration into match and convoy controllers, two static obstacles in dynamic-opponent scenarios. Tests cover clear and blocked segments, detour, sealed barrier, bounds and live NPC planning. Approximate static 2D planner only; dynamic obstacle avoidance, reverse/stuck recovery, full driver/NPC route performance and Android tests remain open. Native 155–157 CI 46903387461 passed.

Native 161–163 (CI 46906492101 passed): fix MSVC C4456 shadowed waypoint in Native 160 (Windows run 46905727764 failed). Extend offline navigation with sampled dynamic body bounds including cargo/fragments and short velocity lookahead; exclude only pursuit target from route obstacles, retain close-range stop. Bounded stuck detection, rear clearance and reverse interval/cooldown, replan after recovery; convoy clears stale navigation when carrying or disabled. Added deterministic escape/recovery tests and live Arena obstacle tests. Dynamic sampling and reverse are approximate, not guaranteed collision-free; driver/NPC route performance and Android acceptance remain open.

Native 164–166 (CI 46908824804 passed): U08/U14/U17 new offline repair-and-freight convoy, initial partial damage to actual tow truck blocks, finite 60-credit budget and existing 25-point service cap, read-only repairable damage quote, service only on physical pad and designated truck, cargo progression locked until real full repair, common deadline continues during repair, independent scenario career record, localized status/menu, successful service and no-charge regression tests. No restoration of destroyed or detached parts, energy or ammunition; full driver-operated freight acceptance and Android test remain open. Native 161–163 CI 46906492101 passed.

Native 167–169 (CI 46912518659 failed on Linux; Android and Windows passed): U08/U14/U17 separate offline workshop reconstruction convoy: actual destroyed drive wheel, one explicit 80-credit full rebuild at the repair pad (120 initial credits), original validated blueprint, all fragments stationary and nearby, no external live joints, staged world copy and collision-checked admission before commit; shared World pointer and other vehicles retained, removed body cache cleanup. Cargo remains locked until purchase, no repeat purchase, original draft preserved, status/confirmation and RU/EN menu. Tests cover damage, successful replacement, refusal without mutation, other vehicle preservation and one-time charge. Full reconstruction resets the designated unarmed truck to initial equipment state; no generic field part replacement or LAN command. Device and driver route tests remain open. Native 164–166 CI 46908824804 passed.

Native 170 (CI 46914277126 passed): restore sleeping-stack revalidation after transactional body removal, preserve unrelated sleeping islands, invalidate affected quiet history and retain removed shape-index cleanup. Existing base-removal regression retained; added unrelated removal and ID reuse checks. Android physical acceptance remains open.

Native 171–173 (CI 46918879448 passed): U16/U17/U19 supply-funded repair convoy, zero initial credits, damaged functional tow truck and nine physical cargo objectives. First supply pickup/transport/release earns existing one-time 75-credit award; subsequent objectives and loading are gated until paid full attached-part repair at the service pad. Shared mission deadline, separate stable career ID, RU/EN menu/status, initial pickup and no-premature-funding tests. Full supply delivery, repair transition and driver-operated completion still require acceptance; no network changes. Native 170 CI 46914277126 passed.

Native 174–176 (CI 46920842697 passed): U16/U17 independent offline service-pad dispatch for one unselected operational unloaded convoy vehicle at a time, using existing obstacle-aware navigation, bounded speed, reverse recovery and physical braking. Explicit selection/hold/follow cancels dispatch; emergency cab changes, terminal missions and invalidated assignments clear the order. No automatic repair or credit charge, no remote motion commands or LAN changes. RU/EN group menu and live roster status distinguish travelling and arrived; tests cover order policy, physical ticks, cancellation and no charge. Full autonomous pad approach under dynamic obstacles and Android acceptance remain open. Native 171–173 CI 46918879448 passed.

Native 177–184 (CI 46923226581 passed): U14/U16/U17 explicit remote paid attached-part repair of the dispatched stationary vehicle (no selection change), read-only bounded quote of remaining damage and maximum current charge, shared repair gate and actual-credit ledger, no automatic charge or restoration of destroyed parts. Independent staging order after arrival/required repair, fixed marked holding area, simultaneous service/staging assignments, normal bounded navigation and brake, cancellation on manual selection/hold/follow/emergency/terminal/invalid cargo state. RU/EN menu, confirmation and quote dialog, status and staging marker. Regression fixtures cover quote, positive remote repair, duplicate refusal, required repair gate, staging and concurrent dispatch, cancellation and no automatic charge. Full driven/autonomous routes and physical Android acceptance remain open. No LAN protocol change. Native 174–176 CI 46920842697 passed.

Native 185 (CI 46924869897 passed): serialize service approach while a previously serviced staging assignment remains within 8 m horizontally of the pad. Physical chassis position gates dispatch, arrival, quote and remote purchase; waiting vehicle brakes and reports explicit status. Cancellation releases the assignment, normal obstacle navigation still handles other vehicles. Added regression checks for waiting status and refusal without credit charge. No claim of full autonomous clearance or device acceptance. Previous Native 177–184 commit 5043a5e had no visible CI run at audit; cumulative CI is required.

Native 186–193 (CI 46926634027 passed): supply-funded workshop contract, two tow vehicles (support cab initially controlled), damaged truck and fragments on the pad, distinct physical supply delivery away from the pad, 5 initial credits plus 75 once-only delivery reward for the 80-credit reconstruction. Supply gate blocks both manual and explicit remote reconstruction until delivery; remote overhaul requires dispatched designated truck arrived, same transactional Arena replacement and actual debit, no control switch. Freight unlock after restoration, nine cargo objectives, independent career identity, RU/EN selection and confirmation, regression fixtures for admission/pickup/no premature charge, remote reconstruction and repeat refusal. Full driven delivery and repair chain remains unverified. Native 177–184 CI 46923226581 passed; Native 185 no visible separate result at audit; cumulative CI needed. No LAN changes.

Native 194–201 (CI #154 passed, author screenshot): general civilian reconstruction in paid offline convoys, read-only Arena workshop readiness shared with transaction (stationary fragments, no external links), explicit per-vehicle quote and 80-credit confirmation, target ID revalidation after selection changes, eligibility gates for mandatory repair/supply/finished mission, no armed blueprint refills, no charge until atomic replacement succeeds, preserve dispatch/staging and other vehicle state, manual cab neutral rearm. RU/EN vehicle chooser and quote. Host fixtures use test-only physical placement/damage to verify custom civilian remote rebuild, stale selection refusal, healthy/duplicate refusal and armed exclusion. Not individual part replacement or disabled-cab reconstruction. Native 185 passed CI 46924869897; Native 186–193 had no visible separate result at audit; cumulative CI required. Physical clearance, full delivery and Android acceptance remain open. No LAN changes.

Native 202–207 (CI #155 passed, author screenshot): staged reconstruction admission reused by read-only workshop quote and purchase; quote refuses obstructed pad without live changes. Explicit paid civilian disabled-cab reconstruction allowed only in running service convoys with an operational operator and all physical fragments stationary at the pad, no external constraints; exclude recovery objective bodies and armed designs. Restored vehicle becomes selectable, original blueprint retained; no remote resurrection away from pad. Unify old mandatory workshop commands with the same purchase path and preserve dispatched staging eligibility. Host regression fixtures cover nonmutating quote, disabled cab away/pad, no repeated charge and preserved dispatch. No automatic towing of arbitrary disabled vehicles or individual part replacement. Native 186–201 had no visible CI at audit; cumulative CI required. Physical acceptance remains open.

Native 208–215 (CI pending): explicit target-ID general disabled-vehicle recovery in paid offline convoys, actual reachable winch attachment through Arena, reject live/self/duplicate targets and occupied equipment, keep ordinary freight and dedicated recovery mission separate. All active winch/grip attachments now count as cargo for autonomous orders and service; pending grips also conservatively prevent dispatch. Physical custodian discovered from surviving owned body IDs, status for tow operator and casualty, colored casualty markers, release via existing winch controls, reconstruction only on existing workshop pad with credits and all fragments. Android RU/EN vehicle chooser and tests with controlled physical placements and actual ropes, no reward for towing alone, no remote reconstruction. Native 186–207 passed CI #153–155 (last two author screenshots; API lagged). Full driver-operated towing and reconstruction chain and physical Android acceptance remain open. No LAN protocol change.

Native 216–223 (CI pending): targeted repair of surviving attached components in service convoys, optional part ID in existing Vehicle/Arena repair path (zero retains bulk semantics), read-only damaged component list, explicit vehicle/part/maximum charge confirmation, stale-price refusal and revalidation of station, operator, supply, mission and cargo gates; only actual repair debited, other parts unchanged. RU/EN selection and confirmation dialogs. Host regressions cover two actual damaged components, quote, invalid part, charge cap, isolated repair, repeat refusal, stale selection and final remote repair unlocking freight. Destroyed parts still require full reconstruction; no individual geometry replacement or LAN change. Native 208–215 CI not visible via API at audit; cumulative CI needed. Android device acceptance remains open.

Native 224–231 (CI pending): U16/U17/U18 separate offline two-vehicle cargo relay, one persistent physical crate and six ordered objectives: pickup, transport, release at exchange pad, reacquire, transport, release. First three stages require tow truck 2, next three require support tow truck 3; actual Mission attachment predicate is evaluated on assigned vehicle, explicit wrong-cab pickup refused, no new attachment during release dwell. No copied cargo or reward for switching cabs. Existing paid service and physical custody reused, distinct local career ID, RU/EN map and roster status, workbench draft preservation. Host regressions for map, same body ID, role sequence, wrong-cab rejection, first physical pickup and no automatic progress/reward. Full driven exchange and final delivery remain unverified; no individual destroyed-part geometry replacement or LAN change. Native 208–223 CI unavailable through API at audit; cumulative CI needed. Physical Android acceptance remains open.

Native 232 (priority 0, CI pending): CI 46933877939 for Native 224–231 failed compilation on Linux, Windows and Android because component purchase called nonexistent json::Value::array(). Use the established typed accessor as<json::Value::Array>() from bounded_json.h; retain exact tuple length, integer and price validation. Added malformed tuple regressions, no mechanics removed. Do not start priority 1 until the cumulative corrective CI succeeds. Check per-commit check-runs when the branch Actions listing lags.

Native 233 (priority 0, CI pending): Native 232 CI 46934935276 compiled on all platforms; Windows LAN and Android succeeded, Linux 60/61 tests passed, cv_convoy failed at targeted actual repair. Root-cause candidate: converting normalized health back to durability produces 20.000000000000004 for 40/60 health, ceil quotes 21 while repair debits exactly 20. Damage::repairable now returns the exact stored durability deficit and both repair and Vehicle quote use it. Regression asserts two 20-credit damaged blocks, unchanged other component, and actual debit. No feature expansion; confirm cumulative CI before priority 1.

Native 234–240 (priority 1, CI pending): priority 0 recovered by green cumulative CI 46935478841 (Linux/Windows/Android/candidate). Constructor usability: native catalogue metadata from validated specs, six category filters plus all/favorites, localized and canonical ID search, dimensions and mass in list, persisted favorites with validated IDs, direct bounded orientation/layer selector with reverse rotation command, atomic invalid-input rejection and host workbench regression. Existing node/beam/flexible tools and schema preserved. Android catalog interaction and physical acceptance remain untested; group rotation is still open. No convoy feature expansion.

Native 241–248 (priority 1, CI pending): Native 234–240 CI 46938220042 passed all required jobs. Spatial group rotation on X/Y/Z by 90/180/270 degrees around an explicit grid pivot, composing existing legacy orientations exactly; ports, normals and quarter-grid nodes transform with blocks, link IDs and settings retained. Beam/flex selection expands to endpoints for group transform. Existing boundary/collision/budget validation and atomic history retained, select entire design and clear selection, RU/EN rotation dialog. Host regressions cover all 24 orientations, serialization, undo/redo, collision and external-link rollback, invalid commands. No schema/network changes. Physical Android usability and preview remain open.

Native 249–256 (priority 1, CI pending): Native 241–248 CI 46940442296 passed all required jobs. Opt-in precision placement with read-only trial through the same editor validation, visible green/red wire outlines for all occupied cells and mirrored copies, exact XYZ grid-coordinate staging, explicit PLACE confirmation with revalidation, cancel and invalidation on draft/tool changes; immediate touch placement remains available. Android RU/EN controls and regressions for valid/invalid/canceled/stale previews, occupancy and mirrored collision. No format/network/physics changes. Device UX/render acceptance remains open.

Native 257–263 (priority 1, CI pending): stable-ID list and selection of blocks and nodes (separate namespaces), exact editing of selected part coordinates/orientation and free-node quarter-grid coordinates through existing validated editor moves, compare old selection and position before commit, reject attached-node direct movement, preserve undo history and geometry validation. Specific construction admission feedback uses the same block/hybrid/flexible compiler as vehicle creation; ordinary PLAY reports structural reasons before creating a vehicle. RU/EN dialogs and workbench regression checks. Native 249–256 check-runs and workflow list were unavailable at audit; cumulative CI is needed. No new logistics features or schema changes. Physical Android UX remains open.

Native 264 (priority 1 stabilization, CI pending): source audit of Native 249–263 fixed stale valid placement after an invalid coordinate request/touch, and face snapping for rotated multi-cell catalog parts (anchor offset uses nearest footprint projection onto face normal). Suppress construction tap after multi-pointer gesture or excessive final displacement. Host regression covers all catalog parts × 24 orientations × six normals and stale-preview rejection. No new subsystem or save/protocol changes. Latest confirmed CI remains Native 241–248, run 46940442296; newer results absent from per-commit checks and workflow listings at audit. Await cumulative CI before moving to priority 2; device gesture acceptance remains open.

Native 265–270 (priority 2, CI pending): cumulative Native 264 run 46949370113 host, Windows LAN and Android succeeded; candidate bundle was in progress at start. Base constructor working slice reached, remaining B/U01–U04 and device acceptance stay open. Fix U05/U06 motor force multiplication: per rigid group allocate catalog motor force × transmission demand/ratio across intact driven wheels; per-wheel drive setting limits its own share, airborne contacts do not redistribute unused force, free wheels and braking request no motor force. Record signed pre-friction wheel drive request and clear it on fracture/contact reset. Existing friction circle, surface drag, independent suspension, actual motor energy/heat and physical reaction retained. Host regressions compare 2/4/6 driven-wheel layouts, reverse, brake and zero drive setting. Intentional balance correction may reduce previous acceleration; measure on device, no artificial force multiplier or catalog retune. No network/schema changes or logistics expansion. Physical acceptance remains open.

Native 271–278 (priority 2, CI pending): Native 265–270 CI 46951524455 passed all required jobs. Opt-in differential steering via cab transmission steering_mode=differential (default axle, canonical old settings unchanged): fixed wheels, bounded inner-side drive reduction per physical group based on driven-wheel span, no extra force, no throttle-free pivot. Reverse/brake follow existing transmission. Track per-wheel relative longitudinal/lateral speed and combined friction utilization/limit flag; clear on contact/fracture reset. Braking retains rolling resistance, bounded by one-wheel mass-share stopping force. Android cab tuning offers both steering modes, old drafts use axle. Regressions cover mixer symmetry, centreline, force conservation, reverse/brake, serialization and invalid settings. This is a reduced force-based differential model, not tracked vehicles or full rotating tire dynamics. New optional setting is accepted by current native parser; older binaries may not understand differential drafts. Full Android handling/turning acceptance outstanding.

Native 279–285 (priority 2, CI pending): Native 271–278 Android passed; host and Windows were still running at audit. Progressive suspension bump stop adds bounded support only below minimum mechanical travel; normal support and equal reaction survive a degenerate tire tangent. Per-wheel bump telemetry resets with contact/fracture. Aggregate actual axle load by rigid group and design Z, with left/right/centre load, grounded count, bump-stop and grip-limit counts, accessible via local equipment diagnostics. Airborne stale load excluded. Host regression covers spring continuity within travel, progressive compression, force cap, no tension, axle accounting and local command admission. No new schema or network fields; LAN diagnostics not provided. Existing ray approximation remains, not full wheel angular dynamics. Device ride and braking acceptance pending.

Native 286 (priority 0, CI pending): Native 271–278 run 46954886049 green. Native 279–285 run 46955775079 Linux and Android green, Windows 14/15 tests passed; cv_lan failed at `auto editor joins` before shared-editor synchronization. Failed jobs rerun requested on the same SHA to distinguish transient failure. The original log lacks the command response, so root cause is not yet proven. Split initial join failures into socket runtime, TLS initialization, TCP connection and handshake setup; reject invalid invitation before dialing. Add regression for invalid invitation/address, preservation of private draft after failed join, explicit listener-port validation and failure-only command response logging without invitation. No retry-based masking, no weakened assertions, no timeout increase or physics changes. Do not resume feature expansion until cumulative CI succeeds.

Native 287 (priority 0, CI pending): Native 279–285 rerun 46955775079 attempt 2 succeeded, but Native 286 run 46974366189 failed Windows cv_lan with SegFault immediately after the editor checkpoint fixture marker; Linux and Android passed. The previous failure was at the initial editor join. Root cause not yet proven: large monolithic test retains many TLS sockets, buffers and large value fixtures, potentially exhausting Windows stack/resources. Split the exact existing shared-editor and checkpoint assertions into two independently invoked CTest processes (cv_lan_shared_editor and cv_lan_editor_checkpoint), keeping cv_lan transport/gameplay assertions. Both match the existing Windows CI test regex and Linux full test suite. Add precise checkpoint progress markers, keep all old assertions and invitation handling, no retry masking or relaxed limits. Confirm cumulative CI before resuming priority 2.

Native 288–295 (priority 2, CI pending): Native 287 run 47032960418 all required jobs passed, including independent Windows LAN editor/checkpoint tests. Optional cab transmission tire_model=rotational adds wheel angular inertia (reduced disc), motor and brake torque, airborne spin, bounded reduced-mass contact impulse, combined friction circle, equal/opposite contact reaction on dynamic supports, and slip speed/ratio telemetry. Legacy force model remains canonical default; no new fields serialized for default. Android tuning selection and validation, serialization/undo and host rotational force/ice/brake regressions. Reduced approximation uses per-wheel mass share, not exact effective rigid-body contact mass; angular speed cap and no finite-cylinder manifold. Wheel slip telemetry is internal, not yet a new HUD. No protocol changes; older binaries may reject new opt-in settings. Device acceptance, handling calibration and 120 Hz profiling remain open.
