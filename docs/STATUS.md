# Текущее состояние

**Актуальная рабочая линия 14.12.2026:** CV-OPT-30 `e1cae5a`, CI [49241495615](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/49241495615) 4/4; main `44ffdd3`, +46/-0 до OPT-31. Все 74 ветки проверены по ancestry. CV-OPT-31 — физические тесты, staging ELF без DWARF, отчёт фактических импортов; CI ожидается. [Структурный аудит](STRUCTURE_AUDIT.md). [Интеграционная приёмка](OPT_INTEGRATION.md). Физическая приёмка и измерения на устройстве не завершены; релиз не запрошен.

## История
Актуализация: 12 декабря 2026. Интегрированная база S02 (`bf5cf5e`), CI [48946176857](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/48946176857) — 4/4. Релиз 0.1.6 опубликован, 0.1.7 готовится; факт публикации определяется GitHub Releases и заданием publish-stable. Native — единственная активная реализация. Физическая приёмка Android/LAN не завершена.

| Подсистема | Состояние |
|---|---|
| Конструктор, физика, карты, миссии | Реализованы; host-приёмка, включая полные экспедиции, успешна |
| Android APK и отдельный сервер | Сборка и проверка подписи успешны; реальное устройство ещё проверяется |
| LAN, выделенные серверы и совместное редактирование | Автоматические тесты; физическая сетевая приёмка открыта |
| Сохранения | S01/S02: ограниченный ввод, CRC без лишней копии, потоковая проверка 4 КиБ после AtomicFile; формат прежний |
| Повторы и экспорт видео | Реализованы; реальные GL/кодеки проверяются отдельно |
| Графика | GLES3, настройки и модели; цель 120 FPS High не подтверждена |

Последний подтверждённый релиз: 0.1.6, CI 48935264413, 5/5, 12 файлов. Последний интеграционный CI S02: 97/97 Linux и 51/51 Windows, Android и кандидат успешны. Подготовка 0.1.7 включает S01/S02, актуализацию документации и повторную проверку без нового контента. Не выдавать CI за приёмку на телефоне. См. [интеграцию](INTEGRATION_ACCEPTANCE.md), [план](ROADMAP.md).
[Полная предыдущая редакция и история этапов](https://github.com/dpsmpx/Crafty_Wehicles/blob/bf5cf5e5eff86b3583bc9adaa6d4abebb25cc3de/docs/STATUS.md) (зафиксированный снимок, не текущие инструкции).

UX-S03: база 0caeb96, [CI 48949501626](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/48949501626) 5/5, [0.1.7 опубликован](https://github.com/dpsmpx/Crafty_Wehicles/releases/tag/v0.1.7), 12 файлов. Новые изменения интерфейса в dev-ветке: CI и физическая приёмка ещё не подтверждены.

UX-S04 follows UX-S03 on its dev branch; previous CI 48996164061 was running at start. New layout and catalog need Android compile, geometry and equipment tests, then actual-device validation. No release.

UX-S03/S04 green (48996164061, 48997073865), main fast-forwarded to 551e0c7. UX-S05 in development, no release.

UX-S05 CI green; main fast-forwarded to 76fa291. UX-S06 submitted as development candidate, no release.

UX-S07 extends UX-S06; S05 main CI 49004372505 green, S06 Android job green at iteration start; host/Windows still running at that point. No release.

UX-S08 development builds on S07; S06 Android/Windows passed at inspection, remaining jobs pending. No release.

UX-S09 built on 6a1e7f7; S07/S08 Android CI passed at inspection, remaining jobs ongoing. No release.

UX-S08/S09 all required jobs green, main advanced to b9f9c68. UX-S10 submitted for CI; no release.

UX-S10 green (49067942473), main advanced to d6215b3. UX-S11 regression audit pending CI; no physical acceptance or release.

S11 Android CI failed due to duplicate local test variable; main S10 remains green. S12 retains S11, corrects the test, adds equipment paging and awaits CI. No release.

S12 fully green (49070111280), main advanced to fa16547. Signed candidate artifact 16657014857 verified present and non-expired; not a new release. S13 pending CI. Device acceptance outstanding.

UX-S13 green (49072162916), main advanced to 44ffdd3. User confirmed comfortable HUD and reported chassis/bridge clearance issue. CV-SUS-01 adds height tuning, raised demo/presets, visible suspension support and tests. Bridge traversal and phone acceptance still pending. No release.

S01 host 73/75; Android passed; Windows failed C4456. S02A fixes the three observed causes, pending CI. Main remains green at 44ffdd3. No release.

CV-SUS-02B adds first standalone mounts on top of S02A. Tests and integration pending. No release.

CV-SUS-02C: Windows run 49078319107 failed 2/22 load tests (full alpine ascent and desert circuit), while Windows LAN/network/audio 29/29 and Android passed. Candidate moderate +20 cm offroad factory drop, clearance regression and orientation telemetry; full CI pending. Main unchanged. No release.

CV-SUS-02D: S02C run 49079132554 Android green, host 74/75 (legacy CRF1 fixture), Windows network/audio 29/29 and load 21/22. Alpine ascent and crossing completed with gold; desert remained nose-down (forward_y=-1, up_y≈0). Preserve +20 cm factory lift, swap standard offroad motor with central chassis block for lower/central mass without changing occupied cells, total mass or power. Added real gravel brake and static mass-distribution tests; corrected old replay fixture, mount roundtrip/interpolation validation and WMS1 frame budget. CI pending. No merge/release.

S02D green (49080171152). S02E implements a 3-cell paired axle crossmember, optional synchronized suspension settings for both hubs and atomic editor/physics regressions. CI pending. No release.

S02E CI 49081369521: Linux 74/75, gallery fixture count mismatch; Windows and Android passed. S02F fixes gallery bounds, filters invalid fracture attachment faces, refreshes surviving mount geometry in block/hybrid fracture and adds paired axle destruction and loaded graded-ramp tests. New CI pending; no merge or release.

S02F CI 49083692830: Linux 74/75 (remaining stale hard-coded material catalog count), Windows and Android green. S03A removes redundant fixed count, adds geometry-only clearance and angle diagnostics, design comparison, reverse loaded ramp and asymmetric ballast regressions. CI pending.

S03A CI 49085337947 Linux 74/75 (asymmetric instantaneous wheel-load assertion), Android/Windows green; six loaded ramps passed both directions. S03B adds mirrored averaged load measurement and diagnostic logging, static per-wheel load/sag and bounded advisory spring/damping estimates in editor. CI pending.

S03B CI [49087294772](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/49087294772) success; main 44ffdd3, открытых PR нет. Последний опубликованный выпуск на 13.12.2026 — v0.1.7. [CV-STORE: аудит готовности, RuStore, монетизация и другие площадки](STORE_RELEASE_PLAN.md). Документация, не релиз и не подтверждение модерации.

Owner decision 13.12.2026: complete the full main roadmap first; no RuStore restrictions or parallel store edition during main development. Research deferred. S03B all four CI jobs green, S03C adds crest and neutral full-stroke diagnostics plus vertical deck and sag acceptance tests. CI pending; no release.

S03C CI 49092382859: Linux 74/75, Android/Windows passed. Four 10/20 cm vertical traversals passed; 30 cm stock forward stalled; later tests not reached. S03D adds sampled steering clearance and logged stock/tuned 30 cm capability comparison with strict crawler gate. CI pending. No release.

S03D CI 49094495360 fully green (Linux 75+22 tests, Windows, Android and candidate). S03E fixes LAN/replay wheel mount interpolation parity across topology/metadata transitions, adds reverse dynamic bridge acceptance; pending CI. No release.

S03E CI 49095876332 green. S03F conservative steering envelope and explicit uncertain classification, CI pending. No release.

S03F CI 49097480710 success. S04A optional sprung bogie template with real existing flexible restraints, link geometry/preload report, editor/Android and runtime regressions. CI pending. No release.

S04A 49098819564 failed the bogie motion gate, Linux 74/75; Android/Windows green. S04B separates attachment points, preserves original travel threshold and logs wheel forces, body orientation and contacts. CI pending.

CV-SUS-04B CI 49101815962 success; experimental bogie motion gate passed. Suspension development paused by owner. CV-OPT-01: preserve behavior, split engineering/editor/localization modules and simplify CMake test registration; CI pending. See root TODO.md and docs/OPTIMIZATION.md.

CV-OPT-01 CI 49106024552 success. CV-OPT-02: Workbench command decomposition, Android template/input/report/image modules and JVM checks; CI pending. Suspension paused; no release.

CV-OPT-02 CI 49108144771 success. CV-OPT-03 split vehicle physics and render mesh modules, JNI source fragments in one TU, recorded CI baseline timing and artifact sizes. CI pending. No release.

CV-OPT-03 CI 49109649090 success. CV-OPT-04: world types/joints/topology/step, network wire/snapshot/visual/equipment/competition/roster/host/replica, LAN handshake/host/client. Baseline comparison recorded, no causal performance claim. CI pending. No release.

CV-OPT-04 CI 49111235905 success. CV-OPT-05 lightweight protocol headers, direct includes, separated server repair account and standalone regression. CI pending. No release.

CV-OPT-06 CI 49116223032 success. CV-OPT-07 reusable world/vehicle/contact/CCD/arena value buffers with regression tests; CI pending. No release.

CV-OPT-07 CI 49118349868 Android success, host/Windows still running at OPT-08 creation. CV-OPT-08 renderer CPU vegetation selection cache and transaction-local upload scratch, regression counters/tests; CI pending. No release.

CV-OPT-07 CI 49118349868 success. CV-OPT-08 CI 49118943984 Windows compilation failed (PlantSelection::near SDK macro), Linux/Android passed. CV-OPT-09 renames enum, modularizes HUD delivery/translation and adds JVM tests; CI pending. No release.

CV-OPT-09 CI 49120788547 success, OPT-08 Windows issue resolved. CV-OPT-10 dialog-scoped search indices and library presentation model, immutable metadata payload sharing, JVM regressions. CI pending. No release.

CV-OPT-10 CI 49122176912 success (four required jobs). CV-OPT-11 extracts replay library presentation and narrows file metadata scans, with JVM regressions. CI pending. Main unchanged; no release.

CV-OPT-11 CI 49125021933 success (4/4). CV-OPT-12 optimizes LAN directory and authoritative room presentation/parsing, regression tests added. CI pending; main unchanged; no release.

CV-OPT-12 CI 49130369257 success (4/4). CV-OPT-13 reduces library serialization/payload copying and replay retry allocations; byte-format and ownership regressions added. CI pending, main unchanged, no release.

CV-OPT-13 CI 49133695676 success (4/4). CV-OPT-14 optimizes native packet allocation and delta serialization, bounded visual ID lookup and codec regressions. CI pending, main unchanged, no release.

CV-OPT-14 CI 49138562666 success (4/4). CV-OPT-15 optimizes TCP/TLS receive copies and replaceable transport queue allocations, with framing regressions. CI pending, main unchanged, no release.

CV-OPT-15 CI 49140347772 success (4/4). CV-OPT-16 optimizes blueprint footprint/adjacency and BVH query, adds parity tests. CI pending, main unchanged, no release.

CV-OPT-16 CI 49142016326 success (4/4). CV-OPT-17 optimizes terrain sampling and mesh style reuse, adds parity checks. CI pending, main unchanged, no release.

CV-OPT-17 CI 49143188791 success. CV-OPT-18 reduces repeated wheel geometry, terrain, drive lookup and compound allocation work; parity tests added. CI pending, main unchanged, no release.

CV-OPT-18 CI 49144286501 success (4/4). CV-OPT-19 optimizes energy topology/telemetry, logic lookup and thermal summaries; tests added. CI pending, main unchanged, no release.

CV-OPT-19 CI 49148002872 success (4/4). CV-OPT-20 optimizes durability and fracture geometry/ownership, extends conservation and parity tests. CI pending, main unchanged, no release.

OPT-31 CI 49244238812 success (4/4), candidate ZIP 14,263,419 B; publish skipped. OPT-32 integrates S14 with OPT-31 (already includes SUS-04B), adds semantic equipment refresh and drag deferral, pending combined CI. Main remains 44ffdd3. See OPT_INTEGRATION and UI_REDESIGN. No physical acceptance or release.

OPT-32 and S14 passed all four required jobs (49282438243, 49281812129). All 77 branch tips verified, main fast-forwarded to 670f1fe; main CI 49285438309 running at inspection. OPT-33 extracts gameplay/convoy dialogs; pending CI. No release or physical acceptance.

CV-OPT-33 CI [49285665246](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/49285665246) success (4/4); 78 branch tips verified, main fast-forwarded to 1c2c62c. CV-OPT-34 editor dialogs and map search index pending CI. No release or physical performance claims.

CV-OPT-34 CI [49292513778](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/49292513778) success (4/4); all 79 branch tips checked, main fast-forwarded to 237381f. Candidate 16754770907 available, ZIP 14,265,472 B. OPT-35 trial history module pending CI. No release or device measurements.

CV-OPT-35 CI [49306523185](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/49306523185) success (4/4); all 80 branch tips checked, main fast-forwarded to 2421215. Candidate 16763007484 available, ZIP 14,267,069 B. OPT-36 library snapshot and deletion safeguards pending CI. No release or device measurements.

CV-OPT-36 CI [49343044709](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/49343044709) success (4/4); all 81 branch tips checked, main fast-forwarded to 54f4c34. Candidate 16785683273 available, ZIP 14,267,320 B. OPT-37 bounded streaming local library I/O pending CI. No release or device measurements.

OPT-37 CI 49349657283 success (4/4), main d40090c. OPT-38 streams external backup documents; CI pending. Physical acceptance pending.

OPT-38 CI [49375859686](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/49375859686) success (4/4); main 300fd02, all 83 branch tips verified. Candidate 16801934622 ZIP 14,269,896 B. OPT-39 entry read/export and library tools UI pending CI; device acceptance pending.

OPT-39 CI [49467899628](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/49467899628) success (4/4); main 2e8bf17, all 84 branch tips verified. Candidate 16846321073 ZIP 14,270,682 B. OPT-40 recovery dialog and exact checkpoint guard pending CI; device acceptance pending.

OPT-40 CI 49474976489: Android Native and Windows LAN success, Host pending at preparation of OPT-41. Main remains OPT-39 (2e8bf17). OPT-41 is a dependent branch; no integration until exact-SHA required checks pass. No device acceptance.

OPT-40 CI 49474976489 and OPT-41 CI 49476121941 success (4/4 each), main fast-forward 8309fd7; 86 branch tips checked, no open PR. Candidate 16848968342 ZIP 14,271,920 B. OPT-42 native replay allocation changes pending CI; physical acceptance pending.

OPT-42 CI 49488139715 success (4/4), main 74427a7; all 87 branch tips checked, no open PR. Candidate 16855640637 ZIP 14,271,268 B. OPT-43 terrain and audio decode/encode allocations pending CI; physical acceptance pending.

OPT-43 CI 49493222506 success (4/4), main 48403a8; all 88 branch tips checked, no open PR. Candidate 16857645736 ZIP 14,271,873 B. OPT-44 navigation optimization pending CI; physical acceptance pending.

OPT-45 based on parallel OPT-44 301a9c8 (CI 49498797443 in progress); main remains 48403a8. Avoided publishing overlapping obstacle changes. OPT-45 terrain sampling and 1152 legacy-ray comparisons pending CI. No device performance claims.

OPT-44 CI 49498797443 and OPT-45 CI 49499017784 success (4/4 each), main fast-forward d506b8e; all 90 branch tips checked, no open PR. Candidate 16859726977 ZIP 14,273,227 B. OPT-46 support/merge geometry allocation changes pending CI; physical acceptance pending.

OPT-46 CI 49511108447 success (4/4); main 32cfb98, all 91 branch tips checked, no open PR. Candidate 16864572961 ZIP 14,273,355 B. OPT-47 CCD scratch pending CI; device acceptance pending.

OPT-47 CI 49526131938 success (4/4), main e8efb73, all 92 branch tips checked, no open PR. Candidate 16870963709 ZIP 14,280,653 B. OPT-48 solver preparation and sleep scratch pending CI; device acceptance pending.

OPT-48 CI 49539653349 success (4/4), main 9167952, all 93 branch tips checked, no open PR. Candidate 16878214630 ZIP 14,283,896 B. OPT-49 geometry and broad phase changes pending CI; device acceptance pending.


SUS-05B1 CI 49574127594: host 77/78 (carrier mesh envelope), Android Native and Windows LAN pass; candidate skipped. SUS-05B2a fixes carrier envelope and adds hybrid passive/flex compilation plus fracture binding and regressions. Exact-SHA CI pending, not integrated.


SUS-05B2a CI 49579303254 success 4/4; integrated main ef0c87d. SUS-05B2b adds independent trailing arms, explicit hub bearing with short tire compliance, one-pin render route and experimental two-arm rear template. Regression suite extended; exact-SHA CI pending, not integrated. No release.


SUS-05B2b CI 49583877978 success 4/4; main f979f58. SUS-05B3a adds two authored steering parts, upright powered hinge, automatic steering with local electric work budget, local propulsion for authored child groups, RU/EN and regression coverage. CI pending, not integrated. No release.


SUS-05B3a exact SHA b7373f0 CI 49591058335 success 4/4; integrated main. Parallel 4e0be28 CI 49590655079 success 4/4; same feature, alternate branch preserved. B3b1 consolidates unique safeguards/tests, physical steering gain and guided steering template; CI pending. No release.


SUS-05B3b1 exact SHA ec98700 CI 49595093881 success 4/4; integrated main. B3b2a adds sampled authored hinge travel, rotated wheel stroke and group overlap diagnostics with bounded work and RU/EN reports; CI pending. No release.


SUS-05B3b2a exact SHA c6cda6a CI 49598976276 success 4/4; integrated main. B3b2b1 adds bounded continuous interval clearance, explicit unresolved results and conflict IDs; CI pending. No release.


SUS-05B3b2b1 exact SHA adcbdb8 CI 49603737170 success 4/4; integrated main. UX-ABOUT plus SUS-05B3b2b2a: offline About in game/server, original OpenSSL/NDK notices and version metadata checked after signing, measured conflict inventory and flat-gravel load baseline, CI pending. No release.


UX-ABOUT / SUS-05B3b2b2a exact SHA 1d80950 CI 49610517997 success 4/4; integrated main. Signed candidate actual notices checked, Linux missing full referenced license texts corrected in pending UX-ABOUT2. Guided steering detected motor #27/#31 overlap; B3b2b2b changes stock motor and battery placement, adds conflict regression, unresolved pair IDs and uneven-ground telemetry. CI pending.


CI 49620777248 / e4e86db failed engineering on battery/hinge conflicts; Android/Windows passed, candidate skipped, main remains 1d80950. Corrected inline battery placement with direct pivot power, preserved strict interference gate, added steering energy/work regression and projected interval bounds for invariant axes. Independent rear uneven baseline measured (939/960 support, no breaks). New CI pending.
