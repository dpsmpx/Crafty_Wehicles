# Crafty Vehicles — аудит UX и целевая архитектура интерфейса

Дата: 2026-12-03. База: [4a206c7](https://github.com/dpsmpx/Crafty_Wehicles/commit/4a206c7e2ce4f53382addd05eb406297ff292a11), [CI 47091374556](https://github.com/dpsmpx/Crafty_Wehicles/actions/runs/47091374556) success. Запрос автора: убрать перегруженные интерфейсы и устаревшие совместимости, сократить экраны/кнопки без потери функций, единая палитра, стиль и расположение.

**Статус:** аудит исходников и проект целевого UX, не реализация и не физическая приёмка. Предложенные числа, размеры и визуальные токены — цели, не результаты замера APK. Не утверждаем визуальные дефекты, которые невозможно подтвердить без запуска; проверка на Adreno 610, телефонах с вырезами, RU/EN и отдельном сервере обязательна.

## 1. Источники и метод

- [NativeActivity.java](../native_engine/android/java/com/dpsmpx/craftyvehicles/nativepreview/NativeActivity.java), 2343 строки (с завершающей пустой строкой), 87 вызовов AlertDialog.Builder, 29 setItems, 55 созданий LinearLayout/FrameLayout/ScrollView/HorizontalScrollView. Это статические места создания, не количество уникальных окон и не runtime-частота. 743 RU.put в UiLanguage.java; количество записей не означает полную локализацию.
- [GameUiStyle.java](../native_engine/android/java/com/dpsmpx/craftyvehicles/nativepreview/GameUiStyle.java), [TouchLayout.java](../native_engine/android/java/com/dpsmpx/craftyvehicles/nativepreview/TouchLayout.java), [HudInsets.java](../native_engine/android/java/com/dpsmpx/craftyvehicles/nativepreview/HudInsets.java), [GraphicsSettings.java](../native_engine/android/java/com/dpsmpx/craftyvehicles/nativepreview/GraphicsSettings.java), KeyBindings, ControlState, ExternalInput, AxisProfile, UiLanguage. Стиль применяется главным образом к Button; поля, списки, диалоги, ползунки и серверные виджеты не имеют общей системы.
- [native_activity.cpp](../native_engine/android/native_activity.cpp) строки 260–458: общий текстовый HUD объединяет графику, симуляцию, механику, оружие, сетевые метрики, цели и результаты. [workbench.h](../native_engine/core/workbench.h) — источник текущих режимов и команд; 119 уникальных буквальных сравнений action=="..." (не исчерпывающий реестр команд).
- [ServerActivity.java](../native_engine/android-server/java/com/dpsmpx/craftyvehicles/server/ServerActivity.java), 288 строк, 14 кнопок через button(content,...), 5 вызовов AlertDialog.Builder; RoomConfig/ServerService, ServerFiles, ServerLanguage. Серверный манифест использует светлую Theme.Material.Light.NoActionBar, клиент — полноэкранную Theme.Material.NoActionBar.Fullscreen.
- [Godot main.gd](../scripts/ui/main.gd), 3081 строка, программное построение UI из scenes/main.tscn; быстрые действия, вкладки parts/modes/tools/settings, библиотека, восстановление черновика, настройки и сетевые диалоги. Godot — референс, не вторая цель нового дизайна. [user_library.gd](../scripts/persistence/user_library.gd), touch_layout.gd, quality.gd — полезные собственные референсы. Не считать, что все эти возможности уже есть в Native.
- [InputHudTest.java](../native_engine/android/tests/InputHudTest.java), UiLanguageTest, GraphicsSettingsTest, LanInvitationTest, native-engine.yml — существующие проверки геометрии и логики, а не инструментальные тесты отрисованного Android UI.

Метод: инвентаризация фактических точек входа, смысловых групп, дубликатов, контекстных ограничений, действий с данными, навигации и состояния. Дальше — матрица команд и визуальная приёмка по сценариям. Оценки P0/P1/P2 в этом документе — тяжесть UX-дефекта, не отмена глобального порядка ROADMAP.

## 2. Инвентаризация, проблемы и целевой владелец функций

| Текущий интерфейс | Наблюдение / риск | Новый владелец | Тяжесть |
| --- | --- | --- | --- |
| buildMainMenu (498–514) | 14 равноправных кнопок, включая touch, два benchmark-действия, журнал; скролл в landscape | Home: продолжить, гараж, играть, мультиплеер, карьера; настройки и выход — служебные | P1 |
| menuModes (543–562) | отдельные частичные списки, переход через garage, карта выбирается без запуска; All maps and exchange ведёт к 53 пунктам | единый каталог режимов и карт + briefing и явное «Играть» | P0 |
| mapMenu (1632–1694) | 53 пункта, карты/JSON/матчи/конвои/сетевые команды/слоты перемешаны | Play, Map Studio, Garage, Multiplayer; старый агрегатор удалить после матрицы | P0 |
| editor toolbar (2270+) | 20 кнопок в горизонтальном скролле + 7 верхних; даже при mapEditing видны автомобильные действия; PLACE/CANCEL no-op в редакторе карт | контекстный гараж и Map Studio, 4–6 основных действий и инспектор | P0 |
| chooseTool | 10 автомобильных или 14 картографических пунктов, части и параметры через модалки | постоянный инструмент и панель каталога; отдельные категории карт | P1 |
| partBrowser | полноэкранный диалог, spinner-фильтр и скрытая long-press избранность, закрытие на каждом выборе | выдвижная палитра деталей, поиск, видимая звезда, закрепление и выбор/повторная установка | P1 |
| groupMenu / position / offset / rotate | 11 команд, выбор ID и координат в новых диалогах | панель выделения, инспектор трансформации, точные вводы | P1 |
| beamSettings / flexSettings / placementDialog / placementCoordinates | связанные операции разорваны; preview, confirm и cancel постоянно присутствуют в toolbar | инструменты балки/упругих связей и единый inspector placement; кнопки только при preview | P1 |
| logicConfigDialog / tuningDialog | длинные формы, канонические enum-имена и ID; типы/единицы не всегда дружелюбны | инспектор выбранной детали: свойства, механика, питание, логика, вооружение; канонические значения скрыты от UI, не меняются | P1 |
| libraryMenu / saveBlueprint / chooseSlot | 11 пунктов, 7 presets, обычный slot 0 + 3 слота; shared/diagnostics не принадлежат библиотеке | единая именованная библиотека: мои машины, шаблоны, новый, импорт/экспорт, переименовать/дублировать/удалить; quick save в активную запись | P0 |
| mapSlots / mapRules / mapGoals / surfaceBrush | 3 слота и отдельные модалки для редактирования целей, правил, поверхностей; риск клавиатуры на коротком экране | Map Studio: библиотека карт, палитра объектов/поверхностей/рельефа, инспектор цели и порядок, правила/проверка | P1 |
| mapBriefing | текстовые строки целей, ограничений, допуска | карточка задания перед запуском: цель, машина, правила, ограничения, старт | P1 |
| общая верхняя панель FPS/MENU/EDIT/+/−/SET/LOG/CAREER | 7 кнопок + отдельный FPS; большой scroll HUD до 84dp; меню и настройки дублируются | единая верхняя полоса: назад/пауза, название, режимный статус; FPS только по желанию; камера жестом + альтернативное управление | P0 |
| drivingHud | 4 общие кнопки TOOLS/FLEET/PULSE/GROUP и 5 постоянных педалей/руля; FLEET и PULSE не всегда применимы | базовые 5 органов + до 3 контекстных быстрых действий и панель оборудования | P0 |
| pulseGroupMenu | 17 пунктов: оружие, ремонт, ready, LAN история/админ/приглашение, запись карьеры | Combat, Results, Lobby/Pause, Mission/Training, Server admin — отдельные владельцы | P0 |
| equipmentDialog | динамический список ID деталей + 5 общих пунктов; потом ещё меню команды; диагностика колёс вместе с передачами | панель устройств со статусом, повторяемые действия рядом; передачи и логика по контексту; инженерные метрики в Diagnostics | P1 |
| fleetMenu / convoyStatus / workshopQuote / componentList / serviceQuote | 18 операций, повторный выбор трёх машин, несколько путей ремонта | единый список машин, выбранная машина, приказы/следование/эвакуация/обслуживание/ремонт; смета и подтверждение | P1 |
| careerDialog / mapRecords / careerChallenges | текстовые агрегаты, 7 категорий, отдельные списки, ручная фиксация результата в GROUP | карточки прогресса, фильтр рекордов, результаты завершённой сессии, обучение | P1 |
| lessonMenu | 3 урока + инструкция + ручная запись через GROUP | карточки уроков, контекстная подсказка и завершение после подтверждённого успеха | P1 |
| menuMultiplayer | 12 пунктов, 7 повторяющихся вариантов хостинга и дублирование MAP | единое лобби: найти, создать, войти по приглашению; режим выбирается внутри создания | P0 |
| lanDialog / findLanRooms / invitation / joinStep | адрес, ключ, port, режим, вместимость, карта, discovery; длинные предупреждения, раздельные диалоги и IP fallback | список комнат, единая карточка подключения, расширенные настройки сети, защищённое приглашение, отменяемый прогресс | P1 |
| sharedEditorMenu | 17 пунктов, команды хоста/гостя/до соединения в одном меню | Multiplayer > совместное строительство; активная комната — верхний статус, publish/pull, conflict review, history/checkpoints, leave | P0 |
| settings (2034–2084) | 15 checkbox/spinner/seekbar + 4 перехода, разные области в одной форме; вложенные настройки сохраняются отдельно от Apply | Settings с категориями и единой черновой транзакцией | P0 |
| graphicsDialog | preset spinner + Load preset + Apply; вручную 5 флагов, scale, MSAA, brightness; требуемые и фактические GPU параметры разнесены | пресеты как один выбор в draft, Advanced, фактическое состояние, пробное применение/отмена | P1 |
| touchLayout / bindingsDialog | size/opacity/mirror; 13 строк назначений на каждый input bank; общая высота/ширина ограничена, fixed minimum может быть сброшен; preview не WYSIWYG | редактор HUD + пресеты, единый экран клавиатура/геймпад, capture key с конфликтом и отдельные расширенные оси | P1 |
| Diagnostics / benchmark / journal | несколько входов, диагностический текст постоянно на игровом экране | Settings > Диагностика: FPS overlay, графики/метрики, экспорт журнала, benchmark и результат | P1 |
| ServerActivity | 14 кнопок + поля и checkbox в одном вертикальном ScrollView; управление и редактирование не разделены, ID для кика вводится вручную | Server dashboard: состояние/запуск, конфигурация, игроки, история и диагностика | P0 |

### Подтверждённые в исходниках дубли и дефекты

1. LAN host/join/find и competitive modes повторены в mapMenu и menuMultiplayer. Sandbox/боевые/гоночные/грузовые сценарии повторены в menuModes и mapMenu. Не копировать обработчики по двум спискам.
2. SAVE/LOAD в toolbar используют slot 0, библиотека — 1..3; импорт/экспорт чертежей находится в MAP. Общий каталог машин в Godot уже имеет named library, у Native отдельная реализация — функционал надо перенести, а не объявлять готовым.
3. GROUP в gameplay не является исключительно оружейной группой; подсказки уроков и native HUD используют этот старый маршрут. Требуется обновление всех подсказок/локализации одновременно.
4. На всех состояниях drive HUD формируются FLEET/PULSE/GROUP/TOOLS; невыбранное/несуществующее оборудование должно отсутствовать в быстрых действиях, а не давать ошибку.
5. Native settings содержит дочерние touch/graphics/bindings, которые сохраняют изменения отдельно; Cancel родителя не откатывает эти изменения. Defaults родителя не равнозначен reset всех настроек; сброс должен иметь явную область.
6. Клиент хранит локализованные кнопки в localizedButtons; toggle() регистрирует даже кнопки временных форм. Из кода не видно удаления этих ссылок при закрытии диалогов — риск удержания View; проверить повторным открытием, не объявлять утечку без профилирования.
7. Native tuning и часть подтверждений используют необработанные английские строки и enum-значения; заменить UI label ключами с параметрами, сохранить wire/JSON значения.
8. NativeActivity hardcodes prerelease=true; отделить продуктовые defaults от канала сборки, не полагаться на build type. Не менять существующую физику и графику скрытым образом при переходе к новому UI.
9. ServerActivity генерирует ключ в обычный ClipData, хотя экспорт приглашения использует sensitive marker. Унифицировать секретный ввод/копирование в обеих сборках.
10. Native onBackPressed переключает Home, а меню не останавливает симуляцию. Нужен предсказуемый стек и явное различие паузы offline / продолжающейся LAN игры. Не вводить ложную «паузу» сетевой симуляции.
11. UI тесты сейчас проверяют независимую геометрию/нормализацию и перевод, но не полный сценарий Android, наложения и фокус.

## 3. Целевая информационная архитектура

Единственные верхнеуровневые игровые входы: Continue, Garage, Play, Multiplayer, Career. Settings — отдельная шестерёнка, Exit — вторичное действие. Continue возвращает активный workspace/session; если его нет, открывает безопасный локальный гараж, не обещает автозагрузку незаписанного состояния. Не подключаться к серверу автоматически.

### Home
Landscape: слева крупная карточка продолжения и последнее состояние, справа 2×2 плитки Garage / Play / Multiplayer / Career; при низкой высоте компактная сетка. Настройки справа сверху, выход вторично. Нет постоянно выставленных FPS, тестов GPU и журнала. Не держать рендерер активным без необходимости только ради фонового декоративного кадра; оценить энергопотребление, сохранить live session semantics.

### Garage
Вход в библиотеку или продолжить чертёж. Общая top bar: Back, имя/состояние сохранения, Undo/Redo, Test. Слева раскрываемый Parts/Tools, центр — 3D canvas, справа инспектор selected part/group, снизу контекстные действия. Основные группы: выбор, детали, связи (beam/spring/rope/damper/node), трансформация, точность, история. В режиме placement — confirm/cancel; иначе отсутствуют. ID, координаты, слой, зеркальность, сетка, rotate, group copy/move/erase/all/clear сохраняются. Часто используемые команды максимум один жест/тап или панель; опасные действия отменяемы или подтверждаемы. При малой высоте одна панель открыта за раз, центр не перекрыт; закрытие панели возвращает тот же selection и scroll. Сохранять keyboard shortcuts и доступные альтернативы pinch/drag.

Library: мои машины, шаблоны, избранное при реализации, импорт/экспорт. Один путь сохранения, одна именованная запись; существующий slot 0..3 переносить безопасно в понятные имена, с предпросмотром и резервной копией. Отдельно оценить паритет Godot (named library, paint, recovery, шаблоны, catalogue); отсутствие функции в Native не считать выполненным упрощением.

### Play
Каталог с фильтрами Sandbox/Trials, Race, Combat, Engineering/Freight; Convoy — внутри соответствующего сценария, не новый верхний раздел. Один реестр id, category, label, description, map/mode, availability, launch strategy, restrictions. Список карточек -> briefing -> выбор машины/карты -> явный запуск; по завершении Results -> повторить/гараж/карьера, без ручной записи через оружейное меню. Результаты записывать только из проверенного состояния сессии один раз, не создавать сетевой рейтинг. Технический stress yard остаётся доступен в фильтре испытаний/диагностике через тот же id.
Map Studio — из Garage/Play > пользовательские карты, отдельный editor context: объекты, рельеф, поверхность, цели, правила, validate, save/export. Не отображать vehicle-only PLACE/BEAM/LOGIC/TUNE/GROUP.
Список сценариев обязательно включает все ныне доступные mapMenu 53 действия, перенесённые по смыслу (см. приложение).

### Driving / HUD
Top-left Back/Pause; top-center цель/таймер/счёт в зависимости от режима; top-right connection state если LAN и маленькие выбранные indicators. Не показывать технический scroll по умолчанию. Bottom-left руль; bottom-right reverse/brake/throttle, зеркальная раскладка; центральная область камеры свободна. Context tray: Fire/Reload/Group в бою, gear up/down при ручной коробке, attach/release и механизм в грузовом режиме, fleet при конвое. Доступ к остальному через equipment drawer без открытия серии модалок. Долгое нажатие не единственный путь к функции. Hold/multitouch/brake priority/input release сохранены.
- Sandbox: speed/gear, релевантная целостность/энергия, reset если доступен.
- Race: time, checkpoints, place, finish; без оружия если режим не поддерживает.
- Combat: objective/score/time, team, health, ammo/reload, group.
- Freight/Engineering: checkpoint progress, goal distance/condition/dwell, cargo state, нужные механизмы.
- Training: lesson objective, contextual instruction, end state.
- Convoy: selected vehicle, task, cargo/status, credits only applicable; fleet drawer.
- LAN: connection/reconnect/readiness and match state; admin only host; no false offline pause. Diagnostics contains RTT/jitter/snapshot details etc.
- Shared construction: published revision, pending/conflict/auto state, permissions and unsaved state; no gameplay controls.
Не скрывать критические игровые сигналы при скрытии диагностики. Native HUD сейчас одно строковое сообщение; перед сменой HUD выделить immutable typed HudState с mode/capabilities и типизированными полями; канонический подробный журнал сохранить, не парсить локализованные display strings для определения прав или игровых состояний.

### Multiplayer
Один lobby screen: Find/Refresh, Create, Join by invitation, shared construction entry. Card: mode, occupancy, endpoint only when needed, compatibility, available measured latency (не выдумывать). Недавние/избранные и QR добавлять по CL-N04/CL-N01; секреты не хранить в истории. Create: mode dropdown, map, capacity; Advanced port/discovery/security, private invitation. Разделить game/shared protocol in CVLAN1/CVEDIT1; validate, review, explicit join, cancel and retry, preserve private draft. Текущие IP-only и trusted LAN ограничения не скрывать; Wi-Fi Direct/Bluetooth/relay не представлять рабочими до реализации. Active lobby: ready/rematch, roster, share, permissions. Admin: lock/unlock switch, kick with confirmation; latest result/history. Shared edit: Publish, Pull, auto toggle, merge/conflict, host undo/redo, checkpoints, leave keep/restore. Manual/auto checkpoint сохраняют отдельный смысл. Не передавать ключ в журнал, историю или discovery, не включать автоматический dialing.

### Career and results
Обзор прогресса по веткам, личные медали/время/попытки, рекорды карт и обучение в отдельных табах внутри одного экрана. Locked challenge shows requirement. Результаты гонки/боя/миссии/урока в единой карточке с retry/garage; raw records доступны в деталях. Удаление map record сохраняет branch totals. Ручную фиксацию удалить только после реализации атомарной once-per-session записи и тестов. Реплеи CL-R01–09: отдельная библиотека внутри Career/Results или Play; не дублировать верхний вход. До реализации не добавлять кнопки-заглушки.

### Settings
Одна страница с вкладками Display/Graphics, Controls, Audio, General/Language, Diagnostics. На широком экране navigation rail; на узком короткая вкладка/список. Не создавать Settings внутри Settings как независимую транзакцию.
Graphics: выбранный preset, resolution, cap/VSync, brightness, FOV и прочие CL-G по фактической реализации; Advanced — FXAA/MSAA, material/texture, coil, light/shadow/filter/effects when supported. Показать выбранное/фактическое и fallback. Выбор preset меняет draft сразу (не требовать Load preset); Apply/Cancel применяет/отбрасывает весь draft, Defaults в выбранной категории; опциональный безопасный timed revert при изменениях, влияющих на экран. Персональные параметры не перезаписываются пресетом. Сохранить возможности снизить качество ниже base и улучшить выше.
Controls: touch layout preview, size, opacity, mirror, sensitivity, steering variants when implemented; keyboard/gamepad bindings (13 actions each), conflicts, device detection, camera axis/trigger settings in Advanced. Отдельный preview не посылает команды игры. Audio: on/volume. General: RU/EN/System. Diagnostics: overlay toggle, full engineering/physics/render/network metrics, copy/export log, benchmark start/cancel/report. Reset category отдельно от all settings; не сбрасывать файлы/карьеру.

### Dedicated Android server
Portrait-first responsive dashboard (landscape/tablet adapt): заголовок, current room mode, state Idle/Starting/Running/Stopping/Error, players, compact status, one primary Start/Stop (state-dependent); admin only running. Tabs: Room / Players / History / Settings (Diagnostics in Settings or expandable status details).
Room: mode, capacity, map, Advanced network/port/grace/advertise/key. Validations inline, lock editing during run. Players: actual roster if exposed; until implemented use explicit ID fallback, not pretend roster available. Lock admission single stateful switch (requires typed actual state), share invitation, remove with confirmation. History: recent and saved separate semantics, copy/export/clear, storage state and capacity. Settings: language, detailed diagnostics, permission status. Notification stop stays; no restart/stop on navigation, service lifecycle preserved. Use same visual tokens and component library as game, no gamepad HUD in server app.

## 4. Design system CV-UI v1 (proposal)

Engineering / modern industrial: dark slate, cool blue accent (author-established #58A6F0), flat layered surfaces, limited outlines, no decorative gradients on all buttons, no glowing effects over scene. Semantic states by icon + text + color. World materials are not UI backgrounds: neutral structural parts, readable team colors, preserve custom paints and material identity. No borrowed game logos/assets; own Galdhold principles may be adapted with license review.

| Token | HEX | Use |
| --- | --- | --- |
| canvas | #101B24 | menu background |
| surface | #20313E | panel/card |
| raised | #2C414F | elevated inspector/hover |
| active | #38596A | active/pressed |
| text | #F1F5F8 | primary text |
| muted | #B5C5CE | secondary text |
| border | #617C8B | outline/focus support |
| accent | #58A6F0 | primary action, selection |
| success | #69C99A | ready/saved/success |
| warning | #E8C06A | pending, risk, incompatible |
| danger | #FF8181 | error/destructive text/icon |
| danger-fill | #8B3939 | brake/confirmed destructive surface |
| disabled | #37444E | disabled, explanatory label |
| on-accent | #101B24 | dark text on blue |

Calculated opaque sRGB contrast: text/canvas 15.91:1; text/surface 12.20; muted/surface 7.54; muted/raised 5.99; dark on accent 6.75; white on accent only 2.36 (do not use); border/surface 3.03; text/danger-fill 6.99; success/surface 6.64; warning/surface 7.76; danger/surface 5.55. Targets normal text >=4.5:1, large text and nontext essential controls >=3:1. These are engineering targets, not certification; alpha HUD over varied 3D scenes needs physical contrast tests, use opaque backing/stroke when needed. State/focus not differentiated by color alone; add icon/check/underline.
Typography: platform sans-serif, numeric/tabular if available, 24–28sp screen title, 18–20sp section, 14–16sp normal, 12–13sp metadata (not essential tiny text); support font scaling. Grid 4dp, gaps 8/12/16/24dp, safe inset + design margin. Target 48dp touch (driving controls >=48dp when available; alternative compact layout instead of shrinking below), primary 52–56dp, radius 8–12dp, focus ring 2dp. Labels RU/EN wrap; no cryptic TOOL/SET/LOG/GROUP as primary labels. Icons consistent line family 24dp with labels/contentDescription. Keyboard/gamepad focus order, hover/pressed/selected/disabled/error/loading; disable with reason when useful, hide irrelevant controls.
Common components: top bar, card, action button (primary/secondary/quiet/destructive), icon button, tab/rail, badge, checkbox/switch, numeric field with unit and validation, selector, slider with displayed value, list row, empty/error/progress states, sheet, confirm dialog, toast/snackbar, context tray, stat chip, secure invitation field. Use shared style resources/helpers across Android APKs and bind stable IDs. Avoid hardcoded colors and direct AlertDialog.Builder for ordinary navigation.
Layout targets: reference 2400x1080 physical, actual dp depends density. Test logical landscape widths 640/720/840/960 and heights 320/360/480dp, portrait server 360/412/600dp, safe-area/corners/keyboard/large font. Adaptive drawer instead of horizontal overflow for essential actions. During gameplay aim unobstructed central 3D area >=60% usable area with drawers closed; editor canvas >=55% on standard landscape with one inspector open. Measure; small-height exception opens modal sheet with explicit close, no shrink-to-unreadability.

## 5. Legacy cleanup policy: remove duplication, not data/functionality

| Candidate | Decision / gate |
| --- | --- |
| mapMenu 53-item aggregate, legacy GROUP and fleet flat lists | replace with command registry and routed screens; remove old route after reachability tests |
| repeated SET/LOG/CAREER and graphics/touch menu buttons | one owner, context links if genuinely useful; delete duplicate handlers |
| numeric vehicle slots 0..3 and map slots | migrate to named library only after verified import/export and backup; remove slot UI, not files |
| Godot UI / legacy APK publication | no parallel redesign; freeze historical reference only after native capability matrix, current saved data export and owner release decision. Native lacks some reference UI such as named library/recovery/paint parity; do not delete reference now |
| legacy blueprint schemas 1..8, cv-hybrid 1..2, cv-map 1..5 | canonical writer/validation first; old schema versions are still emitted conditionally by current writers. Cannot delete decoders until canonical writer, migration and compatibility tests. Prefer one-shot converter and explicit backup, then remove obsolete runtime paths by version and approval. Preserve stable part IDs and rotation order; legacy_catalog.h is live schema dependency, not dead UI |
| checkpoint raw JSON / CVR1, prefs keys, career data | inventory active data, migrate/test atomically, don't clear settings or records on upgrade |
| protocol CVLAN1/CVEDIT1, version negotiation, TLS, rootless server | active compatibility/security, retain. No old protocol removed without current client/server migration; do not weaken network constraints |
| Android API24–35 inset/permission fallbacks, external gamepad axis variants | not obsolete merely because older; retain supported OS/device coverage unless explicit platform policy changes |
| hard-coded preview defaults / debug screens | replace with explicit channel/user policy, no automatic stripping of diagnostic access |
| historical menus and redundant translations | remove orphaned strings after stable label-ID map and RU/EN tests, not before |

Owner requested remove old compatibility; scope this first to redundant UI and internal transition paths. Breaking stored data, installed APK update/signature or minimum OS support requires separately documented decision and tests. No destructive changes in audit commit.

## 6. Architecture and implementation contracts

- Keep C++20 authoritative engine, GLES, 120Hz physics, GL owner thread and immutable input. No engine rewrite or new heavy UI runtime for this task. Java 8 source/Android SDK 35 build constraints apply.
- Split Activity into navigation/session lifecycle, screen controllers (Home/Garage/Play/Multiplayer/Career/Settings), shared components, command registry, typed HudState and capability model. Server dashboard uses shared tokens/components. UI operations async where existing lifecycle requires; no blocking network/file work on GL thread.
- Navigation state carries route, selected item, filters, scroll, draft, pending generation. Back closes top overlay then returns route, confirm unsaved/leave, not arbitrary Home toggle. Modal only for focused decision, permission or destructive confirmation. No nested independent dialogs for normal route flow. Android Back/keyboard/gamepad support.
- Define stable ActionSpec: id, label key, icon, category, required mode/capabilities/role, payload builder, existing command adapter, enabled reason, confirmation, input/async policy. Registry is sole launcher of game commands; shortcuts and contextual buttons reference id. Native validation remains authoritative (UI cannot grant permissions). Preserve explicit confirmation and generation cancellation. For data-heavy forms, typed state not display string indices.
- SettingsDraft snapshot and transaction: separate from persisted preferences until Apply; staged nested pages share same draft; cancel/reset category tested, actual graphics capability readback. Avoid holding temporary views in global registry. Language switch re-renders visible routes preserving state.
- Distinguish gameplay telemetry from technical metrics; immutable snapshot from native, update only changed presentation at bounded cadence, no per-render frame object creation or text formatting for hidden UI. Journals unchanged, performance compare same scene/preset.
- Avoid adding screen count by using one persistent destination per job, contextual sheets for editing, one decision per dialog. Proposed base screen limits: Home 5 destinations; top bar <=4 action targets plus contextual status; garage <=6 persistent actions excluding inspector fields; driving 5 movement controls + <=3 visible quick actions, one equipment drawer; no 53-item flat menu. Long inventories/parts lists searchable/filterable, not arbitrary hard cap.

## 7. Lossless migration ledger — mapMenu and critical menus

The following lists explicitly account for all mapMenu indices (0..52) on audit base. IDs/parameters are preserved; destination name is proposed. Each row becomes individual registry assertions, not a bulk deletion.

| Old index | Command or operation | Destination |
| --- | --- | --- |
| 0,1,11,12,13 | map_demo, map_proving, map_moving, map_stress, map_pulse | Play / sandbox or training (stress filter also linked Diagnostics) |
| 2,3,4 | map_edit, map_exit, map_new | Map Studio |
| 5,6 | map_import, map_export | Map library |
| 7,8 | blueprint_import, blueprint_export | Vehicle library |
| 9,10 | map_delivery, map_crane | Play / Freight |
| 14,15,16 | match_duel, match_teams, match_service_duel | Play / Combat |
| 17 | map_rules_get | Map Studio rules |
| 18,19 | mapSlots(true/false) | Map library save/open |
| 20 | convoy_start | Play / Sandbox convoy |
| 21,22,23,24 | lanDialog host/join/co-op, findLanRooms | Multiplayer |
| 25–30 | lanDialog competitive 1..6 (duel, teams, service, race, capture, slalom) | Multiplayer create mode |
| 31,32,33 | map_contract mixed_surface, parking, two_cargo | Play / Engineering |
| 34,35 | map_race_trial sprint/slalom | Play / Race |
| 36–39 | map_contract hill_haul, recovery, bridge_freight, high_transfer | Play / Freight |
| 40 | map_briefing | Play briefing / Map Studio preview |
| 41,42,43 | convoy_route, convoy_supply, convoy_recovery | Play / Convoy |
| 44,45 | map_contract combined_patrol, combined_freight | Play / Engineering |
| 46,47 | match_patrol, match_freight | Play / Combat |
| 48–52 | convoy_maintenance, convoy_workshop, convoy_funded_repair, convoy_funded_workshop, convoy_relay | Play / Convoy |

GROUP 17: weapon_select groups 1–4, weapon_reload_selected, weapon_guide -> Combat/equipment. match_service -> applicable repair panel. match_result -> Results. lan_ready, lan_unready, lan_results, lan_history, lan_admin, lan_invitation -> lobby/pause/admin. mission_record, training_record, lesson_record -> Results/automatic record only after proof. Fleet 18: select 3 vehicles; global follow/hold; individual follow/hold; status; service/overhaul; service order, quote, remote service, stage order, remote overhaul, workshop quote/reconstruction, tow order, component repair -> one fleet drawer with selected target and context; preserve costs/confirmation. Shared editor 17: host/join/invitation -> Multiplayer; status/publish/pull/merge/auto -> workspace; leave keep/restore -> leave choice; host undo/redo/manual save/restore/auto checkpoint toggle/restore -> history/checkpoints, host-only. Library: all 7 current native presets retained, slots migrated, design stats in inspector/diagnostics, shared editor linked to multiplayer. Touch and keyboard/gamepad 13 bindings retain behavior, no removal of fallback input by redesign.

Before each deletion, export a full action matrix (old method/index and native command/payload -> stable ActionSpec -> new route, role/mode, expected result, tests). Include all remaining dynamic equipment IDs, tuning fields, map goals/surfaces, career actions, server storage/service and confirmations. The static audit is not itself a complete executable command coverage proof.

## 8. Implementation packages and acceptance

Packages are ordered by dependency, not to delay all other ROADMAP gameplay priorities indefinitely. Large cohesive batches; run existing CI after each, correct red CI before further expansion. No release without physical tests.

- UX-01 (foundation): complete executable command/payload inventory and reachability fixtures; pure UI route and capability state; shared palette/typography/spacing tokens; components including secure dialog, fields and lists; RU/EN label IDs; navigation lifecycle and state restoration. Add Java host tests and CI compilation of shared UI code in both APKs.
- UX-02 (navigation): Home five destinations, Play registry and briefing, consolidate LAN setup and route duplicates; remove mapMenu only when all 53 mapped and tests pass. No speculative buttons. Maintain existing launch behavior and explicit start.
- UX-03 (Garage): context panel + catalog/favorites, group transform, part/logic/flex/tuning inspector, precise placement, undo/redo, map studio, named libraries with migration/export/recovery. Prioritize preserving draft and stable selection; remove old slots UI after validation.
- UX-04 (driving): typed HudState/capabilities; remove persistent raw diagnostics; mode-specific HUD, equipment and fleet controls, results/lobby separation, input/gesture/layout tests. Preserve weapon/mission/convoy functionality and 120Hz.
- UX-05 (settings): staged draft with category reset, unified graphics/controls/audio/language/diagnostics, full adaptive touch editor, accessible bindings, preview and GPU fallback. No hidden effects or preset change.
- UX-06 (multiplayer): one create/join flow, discovery/cards, invitation security, active shared room, conflicts/checkpoints/admin; recent/favorite metadata without key; QR/Wi-Fi Direct feasibility separately under existing CL-N.
- UX-07 (results/career/replays): results presentation, authoritative one-time record, lessons/career, replay library when CL-R implemented.
- UX-08 (server): shared visual system, dashboard/Room/Players/History/Settings, real state/roster where available, safe lifecycle, import/storage, sensitive keys, notification.
- UX-09 (cleanup/integration): remove transitional routes/strings/view references and proven obsolete compatibility paths; compare Godot/native capability matrix, migrations, benchmark and full device acceptance. Freeze Godot only after explicit gate.

### Test gates per package
1. Host: every ActionSpec reachable where allowed and inaccessible elsewhere, exact payload, role/host/guest, no unintended duplicates; all old mapped routes have replacement; invalid commands remain rejected by native.
2. Navigation: Back, cancellation, pause/resume, language toggle, keyboard open, rotation/configChanges, pending connect, restore private draft, no unintended state transition or hidden autosave.
3. Layout: screen sizes in §4, RU/EN/large fonts, touch targets, safe insets, no overlap, hidden controls not focusable/tappable, visible text or full accessible label, settings scroll and modal focus. Gamepad/keyboard focus and touch simultaneous inputs.
4. Data: upgrade from actual existing native version, slot migration idempotent and rollback, corrupt files not overwritten, current library and map roundtrip, career/room checkpoint preservation; no key leak.
5. Functional walkthrough: Home→Garage→build/configure/save→Play→Results→Garage, each sandbox/race/combat/freight/training/convoy mode; map editing; multiplayer create/join/cancel/reconnect/leave, shared edit publish/pull/conflict; dedicated service start/stop/background/share/lock/kick/history. No account needed offline.
6. Performance: same scenes, same graphics presets, no simplification; measure CPU/GPU, 1%/0.1% low, UI input publication latency (not touch-to-photon), physical 120Hz, dropped ticks, memory after repeated navigation and thermal stability. Target 120 FPS High on Adreno 610 remains; don't claim from CI. Test menu idle power/rendering separately.
7. Build: Linux, Windows LAN, Android client/server, signed candidate identity and update path. CI green only verifies automated checks. Physical UI screenshots and tap/gesture/video evidence on real Android, two devices for network, before stable release.

## 9. Decisions and unresolved items

- Proposed UX layout, colors, sizes and navigation grouping chosen as engineering defaults; retain author blue accent. User has not approved final artistic mockup. No screenshot of existing APK inspected in this audit, no measured touch or visual usability.
- Retain current NativeActivity and legacy menus until individual implementation gates; this document makes no production UI code changes.
- Need a full executable action matrix and native structured HUD/permission state before deletion. Not all legacy UI capabilities have native equivalents. User library/paint/recovery parity and current storage migration need specific verification.
- Network discovery and public Internet issues, graphics High performance, CL-R replay implementation, and real-device acceptance are separate open work; no promise that UX will resolve network reachability or FPS.
- Keep established package IDs/signing and rootless Android server. Existing global ROADMAP priorities and all functional requirements remain mandatory.


### UX-01/UX-02 — first implementation slice (CI pending)
Shared CvPalette/CvUiStyle compiled into both APKs; dark server theme and sensitive generated key clipboard. Native client Home five destinations plus settings/exit, persistent overlay navigation stack, category-based Play, Map Studio and Multiplayer/Create pages, separate diagnostics navigation. All 53 old MAP operations migrated to stable UiActionCatalog IDs with their original payloads; former mapMenu and menuModes removed, blueprint exchange moved to vehicle library, shared editor moved to multiplayer. Map editor entry/exit context and existing confirmed garage transition retained. Match/convoy launch marks pending; map selection still requires explicit PLAY. Weak button localization registry avoids retaining closed dialog views. Java host regression checks every legacy action signature, grouping, RU labels, navigation and palette contrast. This is first slice, not full UX-01/02: typed HUD/capabilities, unified settings draft, briefing, named libraries, contextual garage and server dashboard remain open. No save/protocol/physics change or device acceptance.


### UX-03 — context-sensitive editor controls (CI pending)
Replace the 20-button scrolling editor toolbar with six vehicle actions or five map actions, and a five-action placement context. Native Workbench exports an immutable bit snapshot via JNI (editing, map mode, pending/valid placement, selection kind, group, undo/redo and precise mode). UI refreshes after commands/taps/import and periodic existing report cadence, not by parsing localized strings. Disabled undo/redo and invalid placement confirmation; map delete gated by selection. Vehicle tools split into placement and connections; selected part/beam/group opens relevant properties and existing group operations; workspace menu retains all save/load, clear, library, diagnostics, map and lessons routes. Map tools grouped into objects, terrain/surfaces, objectives. Native and Java tests cover modes, history and preview capabilities. Existing dialogs remain transitional (not a completed side-panel inspector); named library migration and full adaptive layouts still open. No physics, data format or network changes; real-device touch/geometry acceptance pending.


### UX-03 — named vehicle/map collections (CI pending)
Replace numeric slot UI with independent named collections (64 entries and 8 MiB per collection, 256 KiB original native payload per entry). Search, favorites, save as, load with confirmation, confirmed replace/delete, rename/duplicate, copy saved JSON, and seven vehicle templates. AtomicFile persistence with version/type/checksum, bounded decoding, immutable entries and persisted per-source migration markers; damaged collection is not treated as empty. Explicit legacy preview lists existing slot names and byte counts, validates each payload in an isolated native editor, copies valid entries atomically, retains originals and invalid files, and never resurrects a migrated then deleted entry. Existing JSON formats and private/shared restrictions unchanged. Old slot files retained as backup, not used as active save targets. Quick save to a bound active entry remains future work; replace is explicit to avoid overwriting the wrong design. Java tests cover limits, migration idempotence/deletion, corruption, Unicode names and immutability. Physical migration and storage latency still require device verification.


### UX-03 — selection inspector and part catalog
On-demand versioned inspector records from native selection (part, node/port, beam, flex, group, empty), actual tuning/logic/position capabilities and properties. A scrollable right dock on sufficiently wide/tall safe HUD geometry; compact dialog otherwise. Close the dock on canvas interaction, mode change, commands, language change or pause; no per-frame inspector allocations. Beam profile prefilled from actual material/section and checked against selected beam ID. Old group list replaced by inspector actions; mirror remains in placement tools. Part catalog has explicit favorite stars, recent twelve part types, localized search and remembered session filter/query; wide modal aligns left, compact fallback. Java parser/layout/catalog regression tests and C++ selection/capability tests. Named libraries previous CI passed. Physical touch and geometry acceptance and persistent nonmodal parts panel still open.


### UX-04 — structured game HUD and context actions
Native HUD1 versioned snapshot separates FPS, typed mode capability bits, priority mission/network/game information, equipment/status, and diagnostic telemetry. Existing gameplay information and extended journal fields remain available; the on-screen scroll contains gameplay only, objectives first, while Details opens full game information or diagnostics with copy. Extended diagnostics remains configurable and journals retained. Quick action row is at most three: equipment, fire or convoy when relevant, and contextual actions. Old 17-item flat pulse menu replaced with role/mode-based action catalog, retaining result recording, group control, service, LAN readiness/results/history and host administration/invitation in their applicable contexts. Native remains authoritative for command admission; no changes to simulation, network protocol or input bindings. Java parser and action reachability tests plus native context tests. Compact typed speed/ammo/mission widgets, deeper equipment/convoy drawers, and physical HUD acceptance remain open. No real-device validation yet.


### UX-04 — compact metric strip and fleet categories
HUD2 replaces HUD1 in the paired native/Java build. A bounded typed metric row carries local speed, heat and overheat count, mission integrity, objective counters, elapsed/remaining time, and selected local pulse-group loaded/reserve counts. Match, training, combined, cargo and network race counters use authoritative existing fields; unknown LAN speed/heat/ammo are absent, not zero. Reusable six tiles with three progress bars, palette warning colors, km/h and clock format; horizontal scrolling on narrow screens and measured height deducted from gameplay text budget. Existing full gameplay/diagnostic details remain accessible. Fleet commands grouped into vehicle selection, movement orders, maintenance/recovery; all 18 original command paths and confirmations retained. Parser bounds and timing/progress tests added; device touch/layout/performance acceptance remains pending. Equipment module drawer still transitional.


### UX-04 — contextual equipment panel and local result presentation
A single scrollable equipment panel shows only actual modules grouped by cargo, mechanisms, armament and vehicle systems. Selecting a module replaces panel content rather than opening a nested dialog; back restores the overview. Mode-specific auxiliary actions preserve local logic, applicable shifting and local wheel inspection. EQUIPMENT_UI1 is a presentation-only native wrapper with context token (local/match/LAN player/selected convoy vehicle) and explicit command allowlist; every module command rechecks the current native list and context before delegating, preventing a stale convoy panel from acting on a different controlled vehicle. Existing native command authority and LAN protocol remain unchanged. Shared result card for manually requested match, mission/training and lesson completion shows validated outcome, time, objectives, score/medal or match counts, persistence success/failure, copy and confirmed return to garage. Existing career keys and per-run duplicate guards retained; repeated result request shows the result without another increment. Automatic authoritative once-per-session recording/retry/replay remain UX-07. Native context rejection and pure Java inventory/parser tests added. Physical panel layout and interaction acceptance pending.


### UX-05 — transactional settings workspace
Replace the combined parent dialog and four independent child settings dialogs with one settings route, seven categories, shared SettingsDraft, persistent Apply/Cancel/category reset footer and Back-to-overview. All existing graphics, FPS/VSync, touch size/opacity/mirroring with inactive preview, external axes/dead zone/keyboard/gamepad binding banks, audio, language and extended diagnostic settings are retained. The live Activity and existing native_settings preference keys are only updated on Apply; changes to draft controls and category defaults do not save or change simulation/input/audio. Category reset isolates unrelated settings, reset all uses release/prerelease defaults, and leaving with changes requests discard confirmation. Diagnostics/benchmark route remains accessible with explicit discard confirmation for unapplied changes. Graphics presets retain explicit load and maximum confirmation; brightness remains personal. Pure Java draft validation, binding copy isolation and category reset tests added. Still open: full adaptive drag-position touch editor, richer real GPU capability summary, real device input/layout and upgrade acceptance.


### UX-05 — adaptive two-bank touch layout and measured render status
TouchLayout now stores normalized inward offset and upward lift independently for steering/pedal banks (four new preference keys, old layouts default to zero). The non-driving preview permits dragging either bank and stages all changes in SettingsDraft. Runtime FrameLayout preserves actual button input bits and multi-touch, applies the same bounded geometry to safe width, and uses two rows on narrow surfaces instead of overlapping/shrinking five controls. It clears held inputs on geometry changes. Bank placement is bounded, not arbitrary individual button placement. Extremely narrow surfaces below three minimum targets still require smaller buttons; physical acceptance pending. HUD3 includes typed actual render resolution, requested/actual MSAA, scale/AA/post fallback, FXAA/texture, brightness, display refresh and swap request acceptance independent of extended diagnostics. Graphics settings shows the last measured applied configuration (not an estimate of the draft). No GL or physics settings changed by preview. Geometry, preference isolation, render parser and fallback tests added. Device usability/performance and finer per-button layout remain open.


### UX-06 — unified room browser and credential-free history
Multiplayer now exposes Join room, Create room and Shared editor workspace; create retains eight game modes and adds shared construction host. One scrollable browser combines reviewed invitations (CVLAN1/CVEDIT1), explicit direct game/shared IPv4, asynchronous discovery with validated, unverified player/capacity/type cards, and recent/favorite endpoints. Discovery no longer requires abandoning the current run. The existing confirmed garage path executes only after the user reviews and confirms an actual connection. Direct connection fields are validated in a FLAG_SECURE dialog; hosting form is scrollable and secure. Only successful final native admission writes an endpoint to a separate bounded 32-entry history, no key, invitation, or JSON payload is persisted; favorites survive recent clearing and eviction. Invalid discovery and stored rows are rejected; cancel/pause clears pending metadata and invalidates scans. Existing TLS, join phases and game/shared protocol unchanged. Tests cover strict IPv4, malformed/duplicate adverts, bounded persistence, favorites and no credential fields. Active room role-aware management, authenticated discovery/relay, Wi-Fi Direct/Bluetooth feasibility and real Android networking acceptance remain open.


### UX-06 — active room and shared workspace panels
Local LAN_ROOM1/SHARED_UI1 presentation queries expose existing roster, host/guest, connection state, readiness, round, countdown, detached players, admission lock, shared revision/base, pending/pull/auto-sync and host participant count without credentials. Game actions route LAN commands to one active-room panel; votes, scoreboard/history, host admission/invitation, roster-based kick with confirmation, legacy administration diagnostics and confirmed leave are reachable. Private shared workspace shows host/join/invitation and checkpoint restoration; active workspace shows role-aware publish/merge/pull/auto-sync, host-only history/checkpoint/invitation and confirmed keep/restore on leaving. Actions remain guarded by native authority, not UI permissions. No protocol change; typed view is a local query and refreshes on request. Added native local query smoke tests and Java role/roster/parser tests. Physical multiplayer validation, live roster refresh, shared guest participant count, network transport expansion remain pending.


### UX-07 — automatic local result recording and idempotent receipts
A native GL-owner mailbox captures terminal match, mission, training and successful lesson results via existing validated command outputs. One immutable event per run/slot; repeated manual views return the same ID even after acknowledgment. Native events survive transitions within the live handle, are polled at HUD cadence and before editor commands/exit, and drained when Android pauses or destroys a session. Queue acknowledgment occurs only after successful local persistence; backpressure prevents unlimited accumulation if saves repeatedly fail. Java validates bounded ordered envelopes and appends a receipt (Activity UUID + native event ID) in the same preference commit as existing career aggregates or lesson flag, avoiding duplicate increments on automatic/manual delivery. Failed commit retries flush the already-mutated preference snapshot rather than incrementing counters again. Existing preference keys and map index are preserved. Automatic save uses a notification, manual view retains result cards. No LAN/benchmark result enters local career. Added host mailbox and Java parser/receipt tests. Limits: persistence failure or process termination before the terminal event is durably committed can lose unsaved events; this is not a crash-proof persistent native outbox. Device lifecycle/storage failure testing, detailed career screen and replay recording remain pending.


### UX-07 — career branch navigation and replay timeline foundation
Career overview now shows seven branch cards, real ranks and progress, successful/total attempts, personal best time and lesson completion. Branch detail is part of the existing menu stack (Back returns to overview); all previous aggregate fields, challenges and map records remain accessible, using unchanged preference keys and read-only CareerBranch snapshots. Native replay_timeline.h adds a versioned CRF1/CRP1 scene envelope with stable object keys, transforms/geometry, rope/spring endpoints, original orbit camera, audio cue bits, source tick and monotonic presentation time. It reuses the bounded scene value codec, forces a fixed local epoch, validates camera/limits and CRC32, and rejects damaged/truncated or nonmonotonic archives. Timeline sampling caps at 20 Hz, preserves real gaps, coalesces audio cues, supports seek to the preceding sample, a 30-minute/32-MiB maximum and explicit stop/limit states. Host render scene test exercises fracture, camera/IDs, gaps, audio cues, seek and corruption. This is a tested foundation only: not wired into the live client, no terrain/assets archive, deltas/interpolation, transient overlays, actual disk recording, replay UI or video export yet; CL-R01–09 remain open. Next integrate capture on the producer with explicit opt-in, terrain and async segmented persistence before exposing recording controls.


### UX-07 / CL-R01–04, R08 — local replay capture and completed archive library
Local Session/Match/Convoy optionally move their already-built CPU scene into the presentation frame while recording, without copying or recapturing physics. Android Recorder uses the bounded 20 Hz CRP1 timeline, real monotonic timestamps, camera and coalesced audio, auto start on admitted local run (off by default), terminal/exit/pause stop, explicit manual fragments and REC timer. One pending archive blocks another capture until durable save; limits and invalid samples retain the valid prefix. Background private-file save uses bounded CRC-checked archives, sync + rename, idempotent ID, no invitation/IP data, acknowledgment after save, retry. Library lists actual bytes, time, duration, sample count, gaps, automatic/manual, favorites and confirmed deletion; default 50 ordinary entries, limit 1–200 in transactional settings, favorites outside count, 512 MiB managed quota; eviction after successful save only. No recording for LAN or isolated benchmark. Native scene snapshots exclude terrain/goal overlay batches; no playback, import/export/video, arbitrary camera, crash-safe segments, delta compression or network capture yet. Sampling/serialization and JNI archive assembly are synchronous on owner thread; file I/O is background. Device memory/FPS/lifecycle acceptance and storage failure/eviction checks remain required.


### UX-07 / CL-R06 — independent playback primitives
Indexed seek and precise recorded-sample stepping, cached scene batches, original recorded camera and independent adjustable orbit/pan/zoom are implemented in a pure native Playback object. ReplayClock supplies monotonic pause/seek/0.5x/1x/2x and end-of-recording behavior independent of render FPS. The store can copy a CRC-checked bounded archive under the same lock as eviction/deletion. Tests cover camera independence, seek, clock and archive read. UI and JNI presentation integration remains the next task; CRP1 still lacks terrain, goal overlays, interpolation and audio playback. No claim of device acceptance.


### CL-R06 — Android read-only scene viewer (CI pending)
Saved CRP1 archives open from the private garage via background bounded CRC-checked read and native full decoder with metadata validation. Uses existing Playback and ReplayClock, separate render branch, no live simulation advancement, network or career effects. Play/pause, scrub, exact previous/next recorded sample, three speeds, original camera and independent orbit/pan/zoom. Back/background close playback, preserve garage and restore live terrain. CRP1 lacks terrain and objective overlays: neutral reference plane and explicit notice, silent replay; interpolation, full camera freedom, exchange/video and segment recovery remain open. Native decode is synchronous on GL owner before viewing; worst-case latency and memory, touch/layout, lifecycle and frame pacing require device tests. No release requested.


### CL-R06 / CL-R08 — recorded terrain (CRP2)
The existing Android replay viewer now loads an immutable terrain snapshot from CRP2. Terrain codec preserves flat height, surface boundary, and bounded heightfield elevations/materials (render precision f32). CRP2 wraps the existing validated CRP1 timeline with a bounded terrain block and outer CRC; the 32 MiB cap includes every byte and status reports the exact full archive size. New recordings capture terrain at start; earlier CRP1 archives are retained and explicitly marked scene-only during viewing. The viewer restores garage terrain on exit and rebuilds the replay terrain after GL context recreation. Both formats are validated before scene playback. Added roundtrip, terrain sample parity, malformed terrain, material boundary, CRP1 viewing and archive integrity tests. Audio, objective overlay, interpolation, long-run segmented recording, sharing/video export and physical acceptance remain open.


### UX-08 — dedicated server dashboard (CI pending)
Separate persistent Room, Players, History and Settings pages with one state-dependent Start/Stop action, shared palette, actual running configuration, status, notification permission and diagnostics. Local SERVER_UI1 snapshot exposes actual port, admission, key-required flag (not the key), discovery, journal use, and authoritative player IDs with reconnect reservation state. Player removal uses roster rows and generation-scoped confirmation; admission toggles from actual state. No service restart on page changes, history storage/import and sensitive invitation handling retained. Java tests validate bounds, roster ordering and state guards. No wire protocol change. Actual device layout, accessibility, lifecycle, roster refresh and permission behavior require Android acceptance. No release requested.


### UX-09 — compact client HUD and explicit map briefing (CI pending)
Removed duplicate HUD Settings entry (Home remains its owner), replaced terse gameplay quick labels with context names, and added a compact workspace/status line with independent transactional FPS visibility; recording indicator remains visible and journal diagnostics are unchanged. Header has Menu, context-aware Start run/Garage/Vehicle editor, Camera and Details. Returning from a live run now uses existing confirmed garage path; map editor exits explicitly to vehicle editor. Added pinch zoom with multi-pointer construction-tap suppression and button alternative. Catalog map selection queries the actual native briefing only after confirmed selection; admitted private vehicle draft can explicitly Start run, otherwise inspect/repair first. Workspace also offers briefing for selected maps. Updated lesson and lobby guidance to actual contextual actions and automatic result recording. Host Java tests cover mode labels, record indicator, successful map selection and FPS draft isolation. No gameplay/physics/protocol changes, no deletion of saved data or historical Godot reference. Narrow-screen layout, pinch behavior, lifecycle and full map admission still need Android acceptance.

UX-09 CI follow-up: Linux host run 47153793977 passed 61/63 tests; training and contract assertions still expected the old GROUP help string after the UI route rename. Updated exact expectations and added both mission/training exclusion checks for active/completed lessons plus RU HUD guidance regression checks. No change to result admission or scoring; rerun required.
