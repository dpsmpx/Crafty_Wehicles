# Crafty Vehicles

Мобильная трёхмерная инженерная песочница: проектирование машин из блоков и балок, испытания конструкций, перевозка грузов, соревнования и совместная игра.

Проект находится в активной разработке. Основное направление — собственный нативный движок C++20 (Android, CMake, NDK/JNI, OpenGL ES 3). Godot 4.5.1 / GDScript сохраняется как функциональная референсная версия до завершения миграции и приёмки. Нативная версия пока не является стабильным релизом.

## Скачать и следить за разработкой

- [Предварительные релизы](https://github.com/dpsmpx/Crafty_Wehicles/releases) — опубликованные сборки; на 2 декабря 2026 последняя опубликованная native preview: [v0.1.3-native-preview.4](https://github.com/dpsmpx/Crafty_Wehicles/releases/tag/v0.1.3-native-preview.4).
- [Рабочая ветка feature/native-engine](https://github.com/dpsmpx/Crafty_Wehicles/tree/feature/native-engine) — более свежие исходники, не обязательно опубликованные APK.
- [CI нативного движка](https://github.com/dpsmpx/Crafty_Wehicles/actions/workflows/native-engine.yml) — Linux, Windows LAN, Android и упаковка кандидатов.
- [ROADMAP](docs/ROADMAP.md) · [Техническое задание](docs/SPECIFICATION.md) · [Архитектура](docs/ARCHITECTURE.md) · [Нативный движок](native_engine/README.md) · [Приёмка Android](docs/ANDROID_ACCEPTANCE.md).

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

Это описание исходников рабочей ветки, а не перечень функций последнего публичного APK. Комплексная физическая приёмка, полный паритет с Godot, оптимизация, баланс и контент остаются в ROADMAP.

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
