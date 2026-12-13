# CV-OPT — архитектура, зависимости, документация
База: SUS-04B 4040a14, CI 49101815962 success. Приоритет владельца 13.12.2026. Не менять физику, форматы, сигнатуры, UX или тестовые пороги ради рефакторинга.

## Инвентаризация исходников (байты Git blob до изменений)
| Файл | Байт | Следующий шаг |
|---|---:|---|
| NativeActivity.java | 519599 | выделить контроллеры по ответственности |
| UiLanguage.java | 206557 | разделить словарь, сохранить последовательность вставок |
| workbench.h | 167362 | выделить геометрию и отчёт, затем команды |
| render_scene_test.cpp | 154756 | разделить независимые группы тестов |
| lan_test.cpp | 123853 | независимые сценарии, сохранить CTest |
| native_activity.cpp | 97373 | разделить JNI и состояние рендера |
| vehicle_physics.h | 91919 | выделить контакты/силы/топологию |
| render_mesh.h | 83392 | каталог моделей, примитивы, материалы |
| physics_world.h | 62958 | стадии solver, broadphase, CCD |
| engineering_presets.h | 50829 | разделить рецепты, карьеру, диагностику |

## Зависимости
- OpenSSL 3 (SSL + Crypto): активная зависимость CMake, TLS и криптография. Сохранять проверенную реализацию; не писать свой TLS. Android сборка 3.5.9 с закреплённым SHA-256, лицензией и CI cache; Windows vcpkg binary cache. Не сбрасывать существующие кеши без причины. Позднее проверить фактическую линковку, размеры и обновления безопасности.
- Android SDK/NDK, Java 8 source compatibility, GLES/EGL, ОС sockets/ws2_32: платформенные API и инструменты, не заменять самодельными аналогами.
- CMake/Ninja/MSVC, GitHub Actions: инструменты сборки, не runtime библиотеки. Native APK собирается aapt2/d8/zipalign/apksigner без Gradle/Maven. Сохранить строгие компиляторные флаги, подписанный кандидат и все тесты.
- Godot и исторические native_bridge/native_probe: сохранены для истории; не являются целевым backend. Не удалять без отдельного аудита исходников, ассетов, лицензий и ссылок.
- Собственные bounded_json, физика, рендер, звук, сетевой протокол и библиотека сохранений: не добавлять новые зависимости без необходимости.
- Это аудит явных сборочных зависимостей, не полная SBOM/лицензионная проверка каждого ресурса. Легко заменяемая сторонняя runtime-библиотека пока не подтверждена; не заявлять устранение зависимости без проверки.

## CV-OPT-01
Механическое разделение, сохранение прежних публичных include и Java API. Порядок вставок словаря сохранён, JVM тесты используют новые файлы. 49 однотипных CMake тестовых регистраций сведены в функцию с прежними именами целей, тестов, исходниками, библиотеками и /W4 /WX либо -Wall -Wextra -Wpedantic -Werror. Особые тесты оставлены отдельно. Документация: актуальная очередь в TODO, статус в STATUS, подробные требования и история сохранены. Измерение размера файлов не является измерением ускорения приложения.

## Приёмка
Полный Linux/Windows/Android CI, прежние тесты и signing verification; сравнение APK/серверных размеров и времени сборки с той же конфигурацией. Отдельно реальные замеры на устройствах. Не публиковать релиз. Не ослаблять проверку или удалять функциональность.

## CV-OPT-02
CV-OPT-01 CI 49106024552 success (all four required jobs). Workbench dispatcher now delegates to five ordered inline command modules; guards and original return values retained. Android extracts template catalog/filter, input rules, report formatting and model comparison bitmap writer, preserving JNI names, Activity lifecycle and GL/worker boundaries. Adds JVM model regression. No new dependency or protocol. Source split alone does not establish runtime acceleration; next isolate remaining Activity controllers and profile compile/runtime. CI pending.

## CV-OPT-03
OPT-02 CI 49108144771 success. Mechanical split: vehicle tire forces/telemetry, factory, fracture and step definitions; render primitives, instances/LOD, models and terrain; JNI state, lifecycle, frame, gallery/benchmark, audio, editor, replay, storage and discovery. Compatibility facades and original inline semantics retained. JNI remains one translation unit to avoid duplicated engine parsing and internal-linkage changes; source ordering is byte-identical across extracted fragments. No physics, format, ABI, dependency or thresholds intentionally changed.

### Baseline CI measurements (OPT-02, run 49108144771)
Linux host job 742 s, native build 676 s, non-load CTest 24 s; Windows job 421 s, selected build 208 s, selected CTest 131 s; Android job 147 s; candidate 19 s. GitHub artifact ZIP sizes (not raw APK): game 11,837,553 B, Android server 7,250,034 B, Linux server 2,732,217 B, Windows server 2,438,007 B, candidate 24,104,658 B. Hosted runner timings are noisy; no causal speedup claim. Measure comparable next run; physical device RAM/FPS/energy still pending.

## CV-OPT-04
OPT-03 CI 49109649090 success (host, Windows, Android, candidate). Linux build 522 s vs 676 s; Windows selected build 127 s vs 208 s; Android job 131 s vs 147 s. Non-load Linux tests 16 s vs 24 s; Windows selected tests 131 s vs 131 s. Artifact ZIP sizes: CraftyVehicles-LAN-server-linux-x64: 2732279 B; CraftyVehicles-LAN-server-windows-x64: 2438013 B; CraftyVehicles-native-candidate-0.1.7: 24104665 B; CraftyVehicles-native-preview-arm64: 11837437 B; CraftyVehicles-Android-server-arm64: 7250094 B. These are single hosted CI runs, not controlled benchmark or raw APK sizes.

Split World data, joint solvers, fragment remapping and step implementation into inline modules without changing numerical expressions or execution order. Split wire codec, snapshot/visual extensions, equipment, competition, roster, authoritative host and replica. Split LAN handshake, host and client. Keep compatibility facades and original public APIs, network bytes, TLS and limits. Module dependency chain is intentionally conservative; later narrow includes only with standalone header checks and measured build improvements. No new dependency or release. CI pending.

## CV-OPT-05
OPT-04 CI 49111235905 success. Linux build 531 s, Windows selected build 191 s, Android job 137 s, non-load Linux CTest 21 s. Variability confirms no causal speedup claim. Separate DriverInput and PlayerId from simulation classes, reduce direct include dependencies of wire/competition/roster/replica, frame reader, delta and history. Move ServiceAccount into server-side module. Preserve aggregate net_protocol, snapshot includes and legacy TCP transport transitive compatibility intentionally for this stage. Add standalone wire test; packet format unchanged. No new dependency. CI pending. Further narrow transport, tire and render value types, measure include graphs and compile time under controlled conditions.

## CV-OPT-06
OPT-05 CI 49113237297 success. Linux build 493 s, Windows selected build 202 s, Android job 136 s, non-load Linux CTest 16 s. Separate scene values/interpolation from live capture, move physics IDs into a common header, narrow tire and primitive dependencies. Keep aggregate compatibility facades. Sorted snapshot key validation avoids a per-instance set; canonical wheel mount validation uses a linear merge without map/set allocations, with original unsorted fallback. Pre-reserve exact base and visual envelope lengths. Direct malformed nonfinite hub validation fails closed. Added standalone numeric tire and scene codec regression (sorted/unsorted parity, duplicates, malformed mounts, replica, primitive). No protocol changes. CI pending. No controlled runtime speedup measurements yet.

## CV-OPT-07
OPT-06 CI 49116223032 success. Linux build 671 s, Windows selected build 212 s, Android job 163 s. Reuse per-World collision exclusions, impact candidates, query indices, sweep order, previous-pose compounds and bounds, contact and ground ID buffers, and face-clipping vectors. Reuse per-Vehicle support IDs, contact/side optional vectors (clear before resize), private-world obstacle geometry and wheel sweeps. Arena reuses pulse staging and moves owned event reports. All active values are rebuilt, no retained body pointers in new scratch. Existing limits, order, solver math, protocol and report ownership preserved. Tests cover repeated manifold capacity/order/fallback and moved/removed/duplicate support geometry. Retained capacity trades bounded resident RAM for fewer recurring allocations; no controlled FPS/RAM/energy measurement yet. CI pending. No new dependency or release.

## CV-OPT-08
OPT-07 CI 49118349868 still in progress at branch creation (Android success). Independent renderer work stacked on OPT-07, not a promotion to main. Cache static vegetation CPU batches across identical per-chunk visibility/LOD selections; compute exact per-chunk plant counts once at terrain staging. Preserve draw order, original triangles, grass LOD and full quality. Disable/enable retains valid cached selection; map replacement/context loss invalidates it. Add native frame counters for rebuilds and packed plant records. Reuse scoped mesh conversion/index buffers across initialization and terrain chunk uploads; release scratch after upload transaction; move plant vectors instead of copying. Existing GL failure handling and resident upload planner unchanged. Added CPU aggregate and GLES regression for camera, quality, disable/enable and repeated dense forest. No new dependency. CI pending; actual Android FPS, RAM and energy remain unmeasured.

## CV-OPT-09
OPT-07 CI 49118349868 success. OPT-08 CI 49118943984 host/Android success, Windows failed at render_terrain_mesh.h:271 because the Windows SDK legacy near macro conflicts with PlantSelection::near. Rename to full_detail, preserving all LOD decisions. Do not change warning flags or test gates. Android: extract latest-only HUD delivery into reusable, JVM-testable LatestUiValue; preserve UI owner and mode guards; cache translated gameplay text keyed by both raw sections and language (not FPS/diagnostics); replace two regex split passes with a single delimiter scan retaining empty/trailing segments. Avoid duplicate error text setText; reset cache on non-HUD/mode reset. JVM tests cover burst, in-consumer publish, language/text invalidation and delimiter parity. No new dependency or release. CI pending. Actual device UI latency/FPS/energy still unmeasured.

## CV-OPT-10
OPT-09 CI 49120788547 success (Windows fix confirmed); Linux build 495 s, Windows selected build 199 s, Android job 170 s. Extract dialog-scoped localized part/template search indices; preserve category/favorite/recent/token/Collator semantics and original public filtering methods. Reuse part mass formatter, localized labels, and immutable library row labels with stable IDs; skip notifications for equal library/template results. Precompute library lowercase names and payload total per dialog. Metadata-only rename/favorite shares private immutable byte arrays, retaining defensive copies at all external boundaries and byte-compatible storage. JVM regression covers prepared filters, favorites, language scope, immutable snapshots, storage roundtrip, row caching/order. No storage format change, no dependencies or release. Device UI latency and allocation measurements still pending. CI pending.

## CV-OPT-11
OPT-10 CI 49122176912 success (host, Windows, Android, candidate; publish skipped). Linux build 686 s, Windows selected build 204 s, Android job 123 s. Replay library uses a dialog-local immutable grouping snapshot and one date formatter; counts, byte totals, order, labels and actions retained. ReplayStore reuses the directory listing for entries/orphan cleanup, precompiles filename patterns and filters ID-scoped scans before metadata construction while preserving duplicate ordering. Full scans remain for quotas, eviction and recovery. No replay format, CRC, lock or retention policy changes. JVM coverage for grouping, boundaries, null IDs and orphan cleanup. CI pending. No new dependency or release; no device performance claim.

## CV-OPT-12
OPT-11 CI 49125021933 success (four required jobs; publish skipped). Linux build 479 s, Windows selected build 157 s, Android job 170 s. RoomDirectory parses canonical ASCII IPv4 once without split/regex allocation and reuses numeric value for directed broadcast. Precompile validation patterns, cache immutable endpoint identity/display, walk discovery/history lines incrementally with bounded field arrays and existing entry limits. Extract immutable history groups for dialog rendering; latest-state mutation and credential-free history retained. ActiveRoom reuses label tables and compiled validation patterns and bounds header/row splits; protocol and permission validation unchanged. JVM regression includes deterministic IPv4 differential checks, malformed/excess fields, unsigned revision boundaries, ordering, snapshot and wire roundtrip. No new dependency or release. Device performance unmeasured; CI pending.

## CV-OPT-13
OPT-12 CI 49130369257 success (4 required jobs; publish skipped). Linux build 547 s, Windows selected build 155 s, Android job 136 s. NamedLibrary writes into a single exact-sized byte array with modified UTF-8 sizing and bounds checks, preserving original conservative admission quota, CVL1 bytes and CRC. Decoder takes ownership of newly allocated payloads and validates before constructing one immutable collection. Duplicate/merge share only already-private immutable payloads; public inputs/outputs still copied, logical size and quota count each entry. Cache logical payload total. ReplayJournal compares CRC-verified retry payload without a full prefix copy, reuses compiled segment patterns and segment filename, and avoids formatter allocation for validated 0..36000 indices. Tests cover legacy bytes, UTF widths, isolation, logical sizes, retry CRC and conflicting lengths. No format/retention changes, no dependency or release. Device memory/energy unmeasured; CI pending.

## CV-OPT-14
OPT-13 CI 49133695676 success (4 required jobs; publish skipped). Linux build 491 s, Windows selected build 193 s, Android job 133 s. Delta encoder uses bounded 2 KiB bitmap scratch, counts changed bytes then reserves final output and copies changed blocks once; preserves full fallback and digest. Reserve exact packet capacity for input, echo, vote, resync, bundle, roster, equipment, build and cargo messages; reserve bounded decoder vectors/placement. Visual encoder precomputes packet length; visual catalog lookup borrows a checked span without a temporary string, preserving canonical catalog lifetime. Independent delta wire reference covers sizes, tail blocks, dense fallback and max budget; reader truncation/zero-length tests. No protocol, validation, dependency or release change. CI pending; no measured CPU/RAM improvement claimed.
