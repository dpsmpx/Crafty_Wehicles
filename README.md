# Crafty Vehicles

Мобильная трёхмерная инженерная песочница: проектирование машин из блоков и балок, испытания конструкций, перевозка грузов, соревнования и совместная игра.

Проект находится в активной разработке. Единственная активная реализация игры — собственный нативный движок C++20 (Android, CMake, NDK/JNI, OpenGL ES 3). Crafty Vehicles — самостоятельная игра, а не копия прежней Godot-реализации. Старые исходники сохраняются только как история; их функциональный или визуальный паритет не является требованием. Их CI запускается вручную при необходимости, вне приёмки Native. Игра ещё не выпущена: опубликованные preview-сборки предназначены для тестирования автором. До первого полноценного релиза обратная совместимость форматов и протоколов тестовых сборок не является обязательной; приоритет — корректность, производительность и простая архитектура.

## Скачать и следить за разработкой

- [Предварительные релизы](https://github.com/dpsmpx/Crafty_Wehicles/releases) — опубликованные сборки; на 2 декабря 2026 последняя опубликованная native preview: [v0.1.3-native-preview.4](https://github.com/dpsmpx/Crafty_Wehicles/releases/tag/v0.1.3-native-preview.4).
- [Основная ветка main](https://github.com/dpsmpx/Crafty_Wehicles/tree/main) — интегрированная база разработки. Незавершённые изменения проверяются в `dev/*`, затем продвигаются в `main` после CI. Не начинайте новую ветку от исторической `feature/native-engine`.
- [CI нативного движка](https://github.com/dpsmpx/Crafty_Wehicles/actions/workflows/native-engine.yml) — Linux, Windows LAN, Android и упаковка кандидатов.
- [ROADMAP](docs/ROADMAP.md) · [Техническое задание](docs/SPECIFICATION.md) · [Архитектура](docs/ARCHITECTURE.md) · [Нативный движок](native_engine/README.md) · [Приёмка Android](docs/ANDROID_ACCEPTANCE.md).

## Текущие приоритеты разработки

[Комплексный аудит и план переработки интерфейса (UX-01–UX-09)](docs/UI_REDESIGN.md): единая структура клиента и отдельного сервера, контекстные панели, дизайн-система, сокращение дублирующих маршрутов, безопасная миграция и критерии приёмки. Аудит по 4a206c7, CI 47091374556 зелёный. Первый срез UX-01/UX-02: общие токены/кнопки клиента и сервера, новые Home/Play/Map Studio/Multiplayer и реестр 53 прежних действий MAP; CI ожидается. Полная переработка интерфейса и физическая приёмка остаются в плане.

Утверждённый автором 2 декабря 2026 [обязательный порядок разработки](docs/ROADMAP.md#обязательный-порядок-дальнейшей-разработки-утверждён-автором-2026-12-02): сначала исправление красного CI, затем конструктор, физика, управление, бои, гонки, интерактивная песочница, мультиплеер, инженерные задания и грузоперевозки, карьера, комплексная оптимизация и приёмка. Уже созданные механики сохраняются. Не расширять одну подсистему бесконечно в ущерб остальным. Все требования ROADMAP остаются обязательными.

### Обязательная клиентская часть

[Дополнение ROADMAP от 3 декабря 2026](docs/ROADMAP.md#обязательные-требования-к-клиенту-дополнение-автора-2026-12-03): графика по принципам Galdhold (пресеты ниже текущей базы и выше неё, ручные настройки, текстуры и эффекты), полноценный главный экран, настраиваемое управление и единая палитра. Удобный вход в локальную игру и на сервер через поиск комнат, Wi-Fi, обмен приглашениями; Wi-Fi Direct и Bluetooth — исследование и приёмка по возможностям платформы. Цель 120 FPS на высоких настройках и 120 Гц физики сохраняется; наличие настроек не означает их приёмку. Native 296–303: Linux, Windows LAN, Android и candidate bundle успешно прошли [CI 47040370531](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/47040370531). Базовый срез физики подтверждён CI; далее приоритет 3. Физическая приёмка открыта.

Native 304–315: первый игровой экран, категории режимов, меню мультиплеера, общая палитра кнопок, настраиваемый сенсорный HUD (размер, фон, перестановка групп), ограничение частоты обновления диагностического HUD. Native 316: исправление Java-теста; [CI 47050063556](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/47050063556) прошёл все четыре обязательных задания. Проверка на устройстве остаётся открытой.

Native 317–328: синий акцент #58A6F0, четыре графических пресета, независимый масштаб 3D 50–100%, фильтрация увеличения, процедурная детализация материалов и геометрия пружин. Сохранение и диагностика действующего разрешения, автоматический возврат к полному размеру при отказе промежуточного буфера. [CI 47052823177](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/47052823177) прошёл все обязательные задания; физическая приёмка остаётся открытой.

Native 329–340: адаптация FXAA и кривой яркости из Galdhold к GLES3, отдельная текстура поверхностей с mipmaps, максимальный пресет с предупреждением и независимые настройки. Базовый/высокий пресеты сохраняют прежние значения. [CI 47054792640](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/47054792640) прошёл все обязательные задания; физическая приёмка остаётся открытой.

Native 341–350: независимый MSAA 0/2×/4×, точная проверка фактического количества выборок, отдельный resolve и комбинирование с FXAA/масштабом. [CI 47056319131](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/47056319131) прошёл все обязательные задания. Android-журнал автора подтверждает работу MSAA4/FXAA/текстуры без fallback, но автор сообщает снижение FPS и ухудшение управления; цифр FPS в журнале нет. Native 351–360: расследование регрессии, лёгкий отдельный шейдер, выборка GPU 5 Гц, периодическая статистика и задержка публикации ввода, доставка HUD без отбрасывания отчётов, идентификация сборки и D8 release. [CI 47058168279](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/47058168279): Linux и Windows зелёные; Android упал на выводе std::optional<LanPlay> в журнал. Native 361–366 исправляет Android-компиляцию, проверяет формат журнала на host, различает offline/editor/LAN, сбрасывает окна замеров при смене частоты и освобождает ненужные вложения offscreen/MSAA (tile GPU), проверяет идентификатор APK. [CI 47059681158](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/47059681158) прошёл все обязательные задания; подписанный кандидат собран. Native 367–376: повторное использование неизменившихся GPU-пакетов, компактные индексы без потери геометрии, предвычисление формы пружин, резервирование векторов, статистика загрузки/повторного использования и тесты. [CI 47060983612](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/47060983612) зелёный. Физический тест автора на Adreno 610, 2400×1080 (артефакт 6d178d1): базовый режим восстановлен, стресс-полигон 332–355 FPS без лимита, GPU около 1.9–2.6 мс, физика около 120 Гц без пропусков в приведённых стресс-интервалах; Maximum 4× MSAA+FXAA+texture+material 39–70 FPS, GPU 14–22 мс, отдельные задержки до 335.9 мс в обычном заезде. Замечание автора: плывущий рисунок материала при движении. Native 377–384 исправляет локальные координаты процедурной детализации, исключает выборки нулевых трипланарных весов с явными градиентами, убирает избыточный FXAA clamp, добавляет пиксельные тесты переноса/поворота и критерии приёмки. Новый CI и повторная физическая проверка ожидаются. Тени и каталог материалов остаются в плане.

Обязательная клиентская система реплеев CL-R01–CL-R09 добавлена в [ROADMAP](docs/ROADMAP.md): запись всего заезда/фрагмента, отключение, 50 обычных записей по умолчанию, защищённое избранное, учёт места, видеоэкспорт, оригинальная и свободная камеры, обмен и безопасный формат. Реплеи пока не реализованы.

UX-09: [CI 47158570740](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/47158570740) для сортировки библиотек и обмена JSON прошёл успешно. Следующий пакет добавляет резервные копии всей библиотеки машин или карт и безопасное объединение с предпросмотром без перезаписи локальных записей; новый CI ожидается. Физическая приёмка остаётся открытой.

UX-09: [CI 47160692187](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/47160692187) резервных копий прошёл все обязательные задания. Новый пакет: быстрое сохранение выбранной машины и отдельное восстановление приватного чертежа после штатного ухода приложения в фон. Новый CI и физическая приёмка ожидаются.

UX-09: [CI 47162657813](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/47162657813) быстрого сохранения и восстановления чертежей прошёл. Новый пакет: раздельное периодическое резервирование приватной машины и карты с ограничением частоты и фоновой записью; новый CI ожидается.

UX-09: [CI 47168227858](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/47168227858) периодического резервирования прошёл. Новый пакет: быстрое сохранение активной карты и индикатор сохранения/резервирования приватного чертежа. Новый CI ожидается.

UX-09: [CI 47170923602](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/47170923602) быстрого сохранения карт и состояния чертежей прошёл. Новый пакет: единая проверка несохранённых изменений перед заменой чертежа, предложение сохранить копию и сокращение дублирующих подтверждений. Новый CI ожидается.

UX-09: [CI 47173838686](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/47173838686) защиты замены чертежей прошёл. Новый пакет: адаптивная закрепляемая палитра деталей, комбинируемые фильтры, сортировка и обновление недавних деталей. Новый CI ожидается.

UX-09: [CI 47175889743](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/47175889743) палитры деталей прошёл. Новый пакет: единые настройки пространственного размещения с атомарным применением и отдельным предпросмотром по координатам. Новый CI ожидается.

UX-09: [CI 47180645799](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/47180645799) единой формы размещения прошёл. Новый пакет: визуальная ориентация по нативной таблице и единая форма трансформации выделения. Новый CI ожидается.

UX-09: [CI 47185347787](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/47185347787) визуальной ориентации прошёл. Новый пакет: единый интерфейс профилей соединений и редактирование упругих связей с проверкой исходных параметров. Новый CI ожидается.

UX-09: новый пакет — локализованные настройки компонентов и логики, точные пороги и проверка исходных параметров перед изменением. CI ожидается.

UX-09: [CI 47191199069](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/47191199069) настроек компонентов и логики прошёл. Новый пакет: обзор логических каналов с фильтрацией, источниками, потребителями и переходом к настройке компонента. Новый CI ожидается.

## Возможности нативной ветки

| Область | Реализовано в исходниках |
| --- | --- |
| Конструктор | Блоки и балки, гибридные конструкции, проверка связности, поворот, редактирование, undo/redo, чертежи и обмен JSON |
| Физика | Авторитетная симуляция 120 Гц, жёсткие тела, подвеска, сцепление, трансмиссия, шарниры, упругие связи, повреждения, электричество, логика |
| Игровой процесс | Полигоны, грузовые задания, лебёдки/захваты, боевые модули, дуэли, команды 2×2, сервисные дуэли, спринт и захват трёх зон |
| Гонки | Спринт из трёх ворот и слалом из пяти ворот, серверный учёт прогресса и результатов |
| Мультиплеер | LAN и прямое подключение по IP, listen-server в игре, выделенные серверы Linux/Windows и отдельное Android-приложение без root |
| Совместный редактор | TLS-комнаты, ревизии, объединение изменений, undo/redo, ручные и автоматические контрольные копии |
| Диагностика | Телеметрия симуляции, рендеринга и сети, ограниченные очереди, восстановление соединения, журнал результатов |

Это описание исходников рабочей ветки, а не перечень функций последнего публичного APK. Комплексная физическая приёмка по требованиям собственной игры, оптимизация, баланс и контент остаются в ROADMAP.

## Сборка и запуск

На Linux с CMake, Ninja, компилятором C++20 и OpenSSL 3:

```sh
cmake -S native_engine -B build/native -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/native
ctest --test-dir build/native --output-on-failure
```

Для проверки выделенного сервера:

```sh
build/native/cv_lan_server --port 0 --ticks 12
build/native/cv_lan_server --port 27851 --race
```

По умолчанию сервер доступен только локально. Для доверенной локальной сети можно явно задать bind-адрес частного интерфейса и `--discover`. Для закрытых комнат используется случайный 64-символьный hex-ключ `CV_ROOM_CODE`; TLS 1.3, открытые комнаты не аутентифицируют первоначальное подключение. Не публикуйте открытые комнаты напрямую в интернет. Текущий протокол V17; клиент и сервер должны поддерживать один режим и версию протокола.

Режимы сервера: `--coop`, `--duel`, `--teams`, `--service-duel`, `--race`, `--capture`. Режим `--slalom` доступен на выделенных серверах с этапа 113. Соревновательные режимы используют встроенную арену и фиксированную вместимость. Android-сервер имеет отдельный пакет `com.dpsmpx.craftyvehicles.server`, пользовательский запуск и остановку.

Godot-референс: открыть `project.godot` в Godot 4.5.1 (Compatibility renderer), F5 — запуск проекта.

## Android и выпуск

Нативный CI собирает ARM64 APK игры и отдельного сервера, проверяет подпись и формирует кандидаты с контрольными суммами. Секреты подписи: `KEYSTORE_BASE64`, `KEYSTORE_PASSWORD`, `KEY_ALIAS`, `KEY_PASSWORD` (значения не публикуются). Не менять идентификатор пакета и ключ подписанной установленной версии без необходимости. Перед тестированием сохраняйте чертежи.

Успешный CI не означает официальный релиз или физическую приёмку. Этапы до 119 включительно прошли CI ([CI 46854330119](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/46854330119)). Этап 120 (офлайн-аудио) прошёл CI 46858340779; этап 121 добавляет оборудование и LAN-звук, новый CI ожидается.

Цель нативной миграции — 120 Гц физики и стабильные 120 FPS на целевом Android при полном качестве, без подмены реальных измерений синтетическими. Фактические 120 FPS в полном игровом сценарии пока не подтверждены. Стабильный выпуск только после регрессий, проверки обновления, сохранений, сети, ввода и длительного испытания на устройстве.

Локальная карьера (этап 116, CI пройден): отдельный ручной учёт завершённых инженерных/грузовых заданий и тренировок через GROUP → Record mission/training result, медали и очки в CAREER. Личные записи включают пользовательские карты и не являются рейтингом или сетевыми наградами.

Этап 117: три карьерные ветки, личные звания и дополнительные усложнённые контракты (CAREER → Challenges, после трёх завершений в ветке). Обычные карты и детали не блокируются; прогресс не влияет на сетевую экономику. Новый CI ожидается.

Интерактивное обучение (этап 118): LESSONS в редакторе, три практических урока с временными машинами, контекстные подсказки и отметка выполнения через GROUP → Record lesson completion. Чертёж и выбранная карта сохраняются. Уроки не начисляют карьерный или сетевой прогресс.

Этап 119: три новых офлайн-контракта в MAP — смешанные покрытия, точная парковка, последовательная доставка двух грузов. Редактирование и обмен используют обычный формат карт; HUD показывает расстояние, скорость, условие цели и выдержку. CI пройден.

Native 120 (CI passed): offline motor, pulse, damage, objective and result audio; SET → Game sound / Sound volume. Native 119 passed CI [46854330119](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/46854330119). LAN/spatial audio and device validation are not yet complete.

Native 121 (CI pending): equipment coupling/movement, authoritative LAN competitive/co-op cues and approximate stereo remote pulse. Native 120 passed [CI 46858340779](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/46858340779). Physical audio acceptance remains open.

Native 122 (CI pending): native client language choice System/English/Russian, primary controls and menu translations without resetting the active workspace. Technical diagnostics remain canonical English; full RU/EN parity is not yet complete.

Native 123 (CI pending): RU catalogue and HUD labels, common client feedback, system-locale dedicated Android server interface/notification. Native 121 and 122 CI passed. Some dynamic technical text remains English.

Native 124 (CI pending): LAN rolling audio from successive authoritative wheel snapshots (including sandbox), one distance-attenuated stereo remote rolling loop in LAN/offline group play, and sampled remote offline equipment. No wire-format changes; speed is a motion proxy, not measured RPM. Native 123 passed CI 46864809324.

Native 125 (CI pending): protocol V18 publishes bounded cumulative authoritative audio counters in live roster; local/remote equipment, damage and pulse feedback from server simulation, no new command permissions. Update both client and dedicated server together. Native 124 CI 46866994400 passed.

Native 126 (CI pending): Android keyboard WASD/arrows/Space, standard gamepad left stick, D-pad, triggers and A brake, adjustable dead zone, optional stick throttle, independent input devices, neutral rearm and unplug/focus reset. Touch remains available. Native 125 CI 46869617524 passed.

Native 127 (CI pending): configurable keyboard/gamepad action banks, gear/pulse/equipment/group shortcuts, editor hotkeys, adjustable right-stick camera; native 126 CI 46871162460 passed. Physical controllers and device-specific axis layouts still unverified.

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

Native 234–240 (priority 1, CI pending): priority 0 recovered by green cumulative CI 46935478841 (Linux/Windows/Android/candidate). Constructor usability: native catalogue metadata from validated specs, six category filters plus all/favorites, localized and canonical ID search, dimensions and mass in list, persisted favorites with validated IDs, direct bounded orientation/layer selector with reverse rotation command, atomic invalid-input rejection and host workbench regression. Existing node/beam/flexible tools and schema preserved. Android catalog interaction and physical acceptance remain untested; group rotation is still open. No convoy feature expansion.

Native 241–248 (priority 1, CI pending): Native 234–240 CI 46938220042 passed all required jobs. Spatial group rotation on X/Y/Z by 90/180/270 degrees around an explicit grid pivot, composing existing legacy orientations exactly; ports, normals and quarter-grid nodes transform with blocks, link IDs and settings retained. Beam/flex selection expands to endpoints for group transform. Existing boundary/collision/budget validation and atomic history retained, select entire design and clear selection, RU/EN rotation dialog. Host regressions cover all 24 orientations, serialization, undo/redo, collision and external-link rollback, invalid commands. No schema/network changes. Physical Android usability and preview remain open.

Native 249–256 (priority 1, CI pending): Native 241–248 CI 46940442296 passed all required jobs. Opt-in precision placement with read-only trial through the same editor validation, visible green/red wire outlines for all occupied cells and mirrored copies, exact XYZ grid-coordinate staging, explicit PLACE confirmation with revalidation, cancel and invalidation on draft/tool changes; immediate touch placement remains available. Android RU/EN controls and regressions for valid/invalid/canceled/stale previews, occupancy and mirrored collision. No format/network/physics changes. Device UX/render acceptance remains open.

Native 257–263 (priority 1, CI pending): stable-ID list and selection of blocks and nodes (separate namespaces), exact editing of selected part coordinates/orientation and free-node quarter-grid coordinates through existing validated editor moves, compare old selection and position before commit, reject attached-node direct movement, preserve undo history and geometry validation. Specific construction admission feedback uses the same block/hybrid/flexible compiler as vehicle creation; ordinary PLAY reports structural reasons before creating a vehicle. RU/EN dialogs and workbench regression checks. Native 249–256 check-runs and workflow list were unavailable at audit; cumulative CI is needed. No new logistics features or schema changes. Physical Android UX remains open.

Native 265–270 (priority 2, CI pending): cumulative Native 264 run 46949370113 host, Windows LAN and Android succeeded; candidate bundle was in progress at start. Base constructor working slice reached, remaining B/U01–U04 and device acceptance stay open. Fix U05/U06 motor force multiplication: per rigid group allocate catalog motor force × transmission demand/ratio across intact driven wheels; per-wheel drive setting limits its own share, airborne contacts do not redistribute unused force, free wheels and braking request no motor force. Record signed pre-friction wheel drive request and clear it on fracture/contact reset. Existing friction circle, surface drag, independent suspension, actual motor energy/heat and physical reaction retained. Host regressions compare 2/4/6 driven-wheel layouts, reverse, brake and zero drive setting. Intentional balance correction may reduce previous acceleration; measure on device, no artificial force multiplier or catalog retune. No network/schema changes or logistics expansion. Physical acceptance remains open.

Native 385–392: [CI 47063251953](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/47063251953) зелёный; устройство подтверждает ~120 Гц физики без пропусков, но максимальные эффекты GPU-bound. Раздельные шейдеры материалов/текстуры, пропуск полностью отфильтрованного зерна, оптимизация выборок FXAA и тесты переключения. Новая CI и физическая приёмка ожидаются; качество и эффекты сохранены.


**Automatic benchmark (native preview):** main menu → Automatic benchmark runs 54 isolated local cases across editor, stress yard and convoy, then saves/copies a report with frame timing, actual graphics flags, GPU samples and physics rate. Cancel at any time; saved settings and blueprints are unchanged. Main menu → Benchmark report copies the last report.


**Приглашения LAN (Native Preview).** В активной комнате владелец может выбрать GROUP → Share LAN invitation, доступный локальный IPv4 и скопировать строку CVLAN1. Для отправки через системное меню подготовьте приглашение до запуска комнаты либо используйте отдельное серверное приложение. Получатель выбирает Multiplayer → Join from invitation, вставляет строку и подтверждает адрес/тип комнаты. Ключ закрытой комнаты передаётся только явно; не хранится в настройках и не выводится в журнал. Это локальное подключение, не обход NAT. Встроенный сервер по-прежнему отключается при уходе приложения в фон: для обмена между приложениями используйте подготовку приглашения до запуска либо отдельный сервер с кнопкой Share LAN invitation. Проверка на двух Android-устройствах необходима.


UX-03 (первый срез): контекстная панель конструктора и редактора карт, состояние выбора/предпросмотра из нативного ядра; CI и физическая приёмка отдельно.


UX-03: именованные библиотеки машин и карт, поиск, избранное, управление записями и подтверждаемая миграция старых слотов с сохранением исходных файлов. CI/Android-приёмка отдельно.


UX-03: инспектор с нативными свойствами и контекстными возможностями, адаптивное размещение справа, каталог деталей с явным избранным и недавними деталями. CI и Android-приёмка отдельно.


UX-04: отдельные игровые и технические данные HUD, контекстные быстрые действия, диагностика по запросу; CI и физическая приёмка отдельно.


UX-04: компактные индикаторы скорости, нагрева, целостности, целей, времени и боезапаса; контекстные категории управления конвоем. Проверка CI отдельно от испытаний на Android.


UX-04: единая панель оборудования с нативной проверкой выбранной машины и карточки локальных результатов с прежней логикой сохранения. Автоматическая запись результатов и реплеи остаются в UX-07.


UX-05: единый экран настроек с семью разделами, общим черновиком, применением и отменой; существующие ключи сохранения сохранены.


UX-05: перетаскивание групп сенсорного управления в безопасных пределах и измеренные параметры рендера; сохранение через общий черновик.


UX-06: единый браузер комнат, прямое подключение и приглашения, история успешных подключений и избранное без сохранения ключей.


UX-06: управление активной сетевой комнатой по серверному списку игроков, отдельный интерфейс общего конструктора с ролью хоста/гостя.


UX-07: автоматическая запись завершённых локальных результатов, единый идентификатор события для автоматической записи и ручного просмотра, защита от повторного начисления.


UX-07: карточки веток карьеры и отдельные подробные рекорды; базовый кодек и ограниченная временная шкала снимков реплея (пока без подключения записи в клиенте).


UX-07: запись локальных динамических сцен, REC, ручные фрагменты, автоматическая запись и библиотека избранного. Проигрыватель и карта — следующие этапы.


UX-07: ядро просмотра сцен реплея и часы воспроизведения; клиентский экран подключается следующим пакетом.


### CL-R06 — Android read-only scene viewer (CI pending)
Saved CRP1 archives open from the private garage via background bounded CRC-checked read and native full decoder with metadata validation. Uses existing Playback and ReplayClock, separate render branch, no live simulation advancement, network or career effects. Play/pause, scrub, exact previous/next recorded sample, three speeds, original camera and independent orbit/pan/zoom. Back/background close playback, preserve garage and restore live terrain. CRP1 lacks terrain and objective overlays: neutral reference plane and explicit notice, silent replay; interpolation, full camera freedom, exchange/video and segment recovery remain open. Native decode is synchronous on GL owner before viewing; worst-case latency and memory, touch/layout, lifecycle and frame pacing require device tests. No release requested.


Replay CRP2: запись исходного рельефа и его восстановление в существующем проигрывателе, без изменения гаража. Старые CRP1 открываются как сцена с нейтральной поверхностью.


### UX-08 — dedicated server dashboard (CI pending)
Separate persistent Room, Players, History and Settings pages with one state-dependent Start/Stop action, shared palette, actual running configuration, status, notification permission and diagnostics. Local SERVER_UI1 snapshot exposes actual port, admission, key-required flag (not the key), discovery, journal use, and authoritative player IDs with reconnect reservation state. Player removal uses roster rows and generation-scoped confirmation; admission toggles from actual state. No service restart on page changes, history storage/import and sensitive invitation handling retained. Java tests validate bounds, roster ordering and state guards. No wire protocol change. Actual device layout, accessibility, lifecycle, roster refresh and permission behavior require Android acceptance. No release requested.


### UX-09 — compact client HUD and explicit map briefing (CI pending)
Removed duplicate HUD Settings entry (Home remains its owner), replaced terse gameplay quick labels with context names, and added a compact workspace/status line with independent transactional FPS visibility; recording indicator remains visible and journal diagnostics are unchanged. Header has Menu, context-aware Start run/Garage/Vehicle editor, Camera and Details. Returning from a live run now uses existing confirmed garage path; map editor exits explicitly to vehicle editor. Added pinch zoom with multi-pointer construction-tap suppression and button alternative. Catalog map selection queries the actual native briefing only after confirmed selection; admitted private vehicle draft can explicitly Start run, otherwise inspect/repair first. Workspace also offers briefing for selected maps. Updated lesson and lobby guidance to actual contextual actions and automatic result recording. Host Java tests cover mode labels, record indicator, successful map selection and FPS draft isolation. No gameplay/physics/protocol changes, no deletion of saved data or historical Godot reference. Narrow-screen layout, pinch behavior, lifecycle and full map admission still need Android acceptance.


### UX-09 — named library browsing and native JSON file exchange (CI pending)
Vehicle/map libraries retain separate search, favorites and four sort modes while navigating entries, show modification time, exact per-entry JSON bytes and aggregate payload bytes, and explicit empty results. Android Storage Access Framework adds named import to the collection (bounded read and independent native scratch validation before atomic library write) and saved-entry export of original JSON bytes, without touching live vehicle/map. Existing clipboard, migration and formats remain. File provider I/O runs off UI thread, picker metadata survives Activity recreation before result, no broad storage permission. Library mutation remains serialized on UI thread; interrupted export may leave a partial provider document, explicitly reported on error. Tests cover sorting, filtered order, filename safety and accounting. Android picker, rotation, storage provider and UI acceptance remain pending.

Priority 9: three additional optional precision challenges and six local career achievements, derived from existing validated records without multiplayer or equipment advantages. CI and device acceptance pending.
