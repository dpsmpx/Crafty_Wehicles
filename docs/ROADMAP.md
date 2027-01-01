# Дорожная карта — активные задачи
Актуализация: 12 декабря 2026. Интегрированная база S02 (`bf5cf5e`), CI [48946176857](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/48946176857) — 4/4. Релиз 0.1.6 опубликован, 0.1.7 готовится; факт публикации определяется GitHub Releases и заданием publish-stable. Native — единственная активная реализация. Физическая приёмка Android/LAN не завершена.

## Текущая фаза: стабилизация, без расширения контента
- [x] W03p–W03s: полные трассы, грузовые миссии, патруль и советы по технике.
- [x] 0.1.6: подписанный стабильный выпуск с серверными файлами.
- [x] S01: ограниченное чтение, байтовая совместимость, CRC, защита от перепутанных библиотек.
- [x] S02: проверка записи потоком 4 КиБ, регрессии повреждённых потоков.
- [x] Проверка всех 19 веток и открытых PR, включение S02 в main.
- [ ] 0.1.7: новый CI после изменения версий, проверка всех файлов опубликованного релиза.
- [ ] Ручная приёмка автора: установка, сохранения, карты и задания, управление, HUD, FPS, LAN.
- [ ] Исправлять воспроизводимые дефекты импорта/экспорта, восстановления, управления, производительности и сетевого подключения, не ухудшая проверки.
- [ ] После разрешения автора вернуться к развитию контента: модели, механизмы, большие карты, режимы, соревнования, UX. Не считать старые планы завершёнными только из-за наличия реализации.

## BOT — умные соперники

[План разработки тренажёра](BOT_ROADMAP.md) и [каталог 78 правил](BOT_TACTICS.md) дополняют общие механики движения, наблюдения, боя, карт и повторов. Первый проверяемый результат — два участника с одинаковыми ограничениями, которые по-разному разыгрывают одну и ту же ситуацию в зависимости от выбранного набора правил.

## Правила работы
10–20 связанных задач за итерацию, один пакет CI; сверять main, ветки, PR, тесты. Корректность, данные и безопасность прежде производительности. Проверять Linux/Windows/Android; физические замеры отдельно. Native единственный активный движок, Godot исторический. Не менять форматы без необходимости. Не выпускать релиз без явного разрешения. Полный журнал требований и этапов до S02 сохранён в неизменном снимке ниже; при продолжении конкретного блока сверять его подробные требования и [спецификацию](SPECIFICATION.md).
[Полная предыдущая редакция и история этапов](https://github.com/dpsmpx/Crafty_Wehicles/blob/bf5cf5e5eff86b3583bc9adaa6d4abebb25cc3de/docs/ROADMAP.md) (зафиксированный снимок, не текущие инструкции).

## UX-S03
Приоритет автора 12 декабря: не расширять контент, освободить сцену. Реализован первый срез компактного HUD, см. [интерфейс](UI_REDESIGN.md). CI ожидается. Далее физическая проверка перекрытий и размещение контекстных кнопок, затем редактор и экраны меню. Не публиковать новый релиз без разрешения.

UX-S04: adopt Galdhold-style individually draggable contextual controls; keep central scene free by default, reduce artificial inset, expand parts catalog. [UI acceptance](UI_REDESIGN.md). Pending CI; no release.

UX-S05: per-button size and contextual input stability, edge fitting, glyphs and regression tests. UX-S03/S04 integrated after green CI. Pending new CI and real device acceptance; next: structured information zones, dense control fallback and editor toolbar.

UX-S06: direct overflow rail, compact header/editor hint, temporary expanded catalog and regression coverage. S05 integrated. Pending CI and device tests; movable info panels and very dense equipment remain open.

UX-S07: independent safe information anchors and direct vehicle construction toolbar, tests and RU/EN. Based on UX-S06 candidate; physical device checks still pending.

UX-S08: preserve parallel S07, independent editor toolbar order and direct map tools. CI pending; next: real-device geometry tests, arbitrary editor control positions and dense equipment coverage.

UX-S09: independent floating editor tools, collision checks and fallback toolbar. Next: device acceptance and information panel vertical positions. Pending CI.

UX-S10: independent top/bottom info docks, transaction persistence, geometry and pedal recovery; pending CI and device acceptance.

UX-S11: interaction and geometry regression fixes, extreme short-viewport action fallback, device acceptance checklist. Next: finish dense equipment direct access and device acceptance; CI pending.

UX-S12: fix S11 Android test compilation; complete equipment paging with bounded widgets, context handling and max-inventory regression tests. Next: acceptance and signed candidate verification. CI pending.

UX-S13: integrate green S12, cross-page layout editing and direct page chooser, stable page identity and signed candidate reference. Next: physical acceptance and resolve observed issues. CI pending.

## CV-SUS — suspension and axle system
HUD accepted by user in play. Shift development to [suspension roadmap](SUSPENSION_ROADMAP.md). CV-SUS-01 implements adjustable hub drop and physical/editor mount geometry; CV-SUS-02 standalone axle/hub parts and paired tuning; CV-SUS-03 advanced optional suspension and obstacle acceptance. No content unrelated to running gear. CI pending.

CV-SUS-02A/B: fix S01 CI and add keyed LAN/replay mount visuals plus two standalone hub mount parts with lateral ports. Next: paired axle tuning, crossmember and bridge tests. CI pending.

## CV-STORE — отложенный этап (решение автора 13.12.2026)
Сначала реализовать **весь основной проект по общей дорожной карте и спецификации**. До завершения основной разработки никаких ограничений функций, разрешений, контента, LAN, сборок или архитектуры из-за RuStore; не создавать параллельную магазинную ветку/редакцию, SDK, профили или специальный CI. [Исследование площадок](STORE_RELEASE_PLAN.md) — справочный материал исключительно для последующей отдельной адаптации, не текущий gate основной версии. Вопросы безопасности, сохранности данных, качества и лицензий остаются обычными требованиями проекта. Отдельная адаптация после завершения основного проекта и согласования автора. Публикация только с разрешения.
 
[SUS-03B CI 49087294772](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/49087294772) полностью зелёный. CV-SUS-03C: геометрия перегиба, проверка полного хода колеса, испытания вертикальных ступеней и фактической просадки; CI pending. После завершения текущего блока вернуться к остальным требованиям полного проекта, не сокращая их ради магазина.

CV-SUS-03D: steering stroke sampling and vertical step capability measurement; strict 30 cm test uses a real traction-oriented build, stock limitation explicitly retained. CI pending. Store adaptation remains deferred.

CV-SUS-03E: green S03D, topology-aware visual mount interpolation and real reverse bridge acceptance; pending CI. Next optional advanced suspension linkage and physical-device validation. Main project only.

CV-SUS-04A: optional experimental sprung rear module using existing flexible frame links. Next: physical validation, guided travel and linkages, no change to ordinary vehicles. CI pending. Store adaptation deferred.

CV-SUS-04B: fix collinear compliant axle attachment geometry and diagnose low-speed motion failure; preserve six-wheel acceptance. Store adaptation deferred. CI pending.

## CV-OPT — приоритет владельца (13.12.2026)
Подвеска SUS-04B зелёная, продолжение отложено в [TODO.md](../TODO.md). Оптимизация, модульность и аудит зависимостей без потери функциональности. [OPTIMIZATION.md](OPTIMIZATION.md). RuStore по-прежнему отложен.

CV-OPT-31 CI 49244238812 fully green. CV-OPT-32 / UX-S15: combine the OPT and S14 lines, eliminate unnecessary equipment HUD rebuilds, defer updates while dragging; pending combined CI. After full checks and branch revalidation, fast-forward main and continue the owner-priority optimization backlog in TODO.md. Store adaptation and suspension expansion remain deferred.

CV-OPT-32 integrated into main after full CI and 77-branch ancestry audit. CV-OPT-33: extract gameplay and mission/convoy dialog presentation while retaining Activity command/lifecycle ownership; pending CI. Continue structural and measured optimization; suspension and store adaptation remain deferred.

CV-OPT-34: OPT-33 green and integrated; extract editor browser, template, library name and draft trial dialogs, cache map-tool search keys and retain native/lifecycle ownership. CI pending. No release or store adaptation.

CV-OPT-35: OPT-34 green and integrated; extract trial history presentation, reuse parsed rows within dialog lifetime and preserve checked delete transaction in Activity. CI pending. No release or store adaptation.

CV-OPT-36: OPT-35 green and integrated; eliminate redundant CVL1 envelopes during backup confirmation, preserve exact snapshot checks and guard library deletion against changed entries. CI pending. No release or store adaptation.

CV-OPT-37: OPT-36 green and integrated; local CVL1 file read/write/verification use bounded streams, keep exact wire format and validation. CI pending. No release or store adaptation.

CV-OPT-39: bounded single-design export and no-copy trusted reads, library tools presentation extraction. OPT-38 green and integrated; OPT-39 pending CI. No release or RuStore changes.

CV-OPT-40: modular recovery dialog and exact stale checkpoint protection; defer payload copy until confirmation. OPT-39 green and integrated; OPT-40 pending CI. No release or RuStore changes.

CV-OPT-41: recovery preflight and failure-safe polling, reduce named-save payload copies. Stacked branch pending exact-SHA CI; OPT-40 not yet integrated at time of preparation.

CV-OPT-42: native replay archive packing and frame allocation improvements. OPT-40/41 green and integrated; OPT-42 pending CI. No release or RuStore changes.

CV-OPT-43: bounded terrain decoding and audio export allocation; OPT-42 green and integrated, OPT-43 pending CI.

CV-OPT-44: navigation ray and obstacle allocation improvements, stable ownership traversal. OPT-43 green and integrated; OPT-44 pending CI.

CV-OPT-45: native terrain ray sampling and exact legacy parity; stacked on parallel OPT-44 pending CI. No release or RuStore changes.

CV-OPT-46: direct support shape access and spawn-validation scratch; OPT-44/45 green and integrated, OPT-46 pending CI.

CV-OPT-47: value-only CCD scratch and exact stale-index/event regression. OPT-46 green and integrated; OPT-47 pending CI.

CV-OPT-48: solver bindings and sleep scratch; OPT-47 green and integrated, OPT-48 pending CI.

CV-OPT-49: reuse per-slot collision geometry, sort indices and bound wheel lookup; OPT-48 green and integrated, OPT-49 pending CI.
