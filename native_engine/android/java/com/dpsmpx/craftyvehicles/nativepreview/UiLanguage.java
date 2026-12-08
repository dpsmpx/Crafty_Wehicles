package com.dpsmpx.craftyvehicles.nativepreview;

import java.util.HashMap;
import java.util.Locale;
import java.util.Map;

// Only presentation labels. Never translate command identifiers, JSON, or journal data.
final class UiLanguage {
    private static final Map<String,String> RU=new HashMap<>();
    static {
        RU.put("Scene only — original terrain unavailable; recorded synthesized sound; objectives not reproduced.","Только сцена — исходный рельеф недоступен. Записанные синтезированные звуки; цели не воспроизводятся.");
        RU.put("Recorded terrain and synthesized sound; objectives not reproduced.","Записанный рельеф и синтезированные звуки; цели не воспроизводятся.");
        RU.put("Recorded scenes, terrain and synthesized sound. Earlier recordings use neutral terrain. Objectives not reproduced.","Записанные сцены, рельеф и синтезированные звуки. В старых записях используется нейтральная поверхность. Цели не воспроизводятся.");
        RU.put("Watch replay","Смотреть реплей");
        RU.put("Import replay file","Импортировать файл реплея");
        RU.put("Export replay file","Экспортировать файл реплея");
        RU.put("Export replay video","Экспорт реплея в видео");
        RU.put("Recorded camera, no HUD. Maximum clip: 120 seconds.","Исходная камера, без HUD. Максимальная длительность: 120 секунд.");
        RU.put("Video format","Формат видео");
        RU.put("HEVC and WebM with Opus require Android 10 or later.","HEVC и WebM со звуком Opus требуют Android 10 или новее.");
        RU.put("Include recorded sound (AAC / Opus)","Включить записанные звуки (AAC / Opus)");
        RU.put("Include recorded sound (Opus)","Включить записанные звуки (Opus)");
        RU.put("Selected audio codec unavailable. Disable sound or change format.","Аудиокодек недоступен. Отключите звук или смените формат.");
        RU.put("Export graphics — independent of game settings","Графика экспорта — независимо от настроек игры");
        RU.put("Detailed export models","Детализированные модели");
        RU.put("Export material detail","Детализация материалов");
        RU.put("Export textures","Текстуры");
        RU.put("Export coil springs","Спиральные пружины");
        RU.put("Export MSAA","Сглаживание MSAA");
        RU.put("Export brightness (80–120%)","Яркость экспорта (80–120%)");
        RU.put("Selected video codec or settings are unavailable","Выбранный видеокодек или параметры недоступны");
        RU.put("Include recorded sound (AAC)","Включить записанные звуки (AAC)");
        RU.put("Video FPS","Частота кадров видео");
        RU.put("Video bitrate","Битрейт видео");
        RU.put("Start time (seconds)","Начало (секунды)");
        RU.put("End time (seconds)","Конец (секунды)");
        RU.put("Invalid video range or settings","Недопустимый диапазон или параметры видео");
        RU.put("Video export already active","Экспорт видео уже выполняется");
        RU.put("Rendering replay video","Рендер видео реплея");
        RU.put("Video export failed","Не удалось экспортировать видео");
        RU.put("Video export cancelled","Экспорт видео отменён");
        RU.put("Replay video exported","Видео реплея экспортировано");
        RU.put("Share replay file","Поделиться файлом реплея");
        RU.put("Could not prepare replay share. Try again later.","Не удалось подготовить реплей для отправки. Повторите позже.");
        RU.put("Recover completed replays","Восстановить завершённые реплеи");
        RU.put("Checkpoint samples","Снимков сохранено на диск");
        RU.put("Replay checkpoint failed","Не удалось сохранить промежуточную запись реплея");
        RU.put("Recovered","Восстановлено");
        RU.put("Duplicates removed","Удалено дубликатов");
        RU.put("Temporary files retained","Оставлено временных файлов");
        RU.put("Replay imported. Current draft unchanged.","Реплей импортирован. Текущий чертёж не изменён.");
        RU.put("Replay exported","Реплей экспортирован");
        RU.put("Invalid or unreadable replay file","Некорректный или нечитаемый файл реплея");
        RU.put("Replay library full. Free space before importing.","Библиотека реплеев заполнена. Освободите место перед импортом.");
        RU.put("Open replays from the private garage","Открывайте реплеи из личного гаража");
        RU.put("Loading replay","Загрузка реплея");
        RU.put("Could not open replay","Не удалось открыть реплей");
        RU.put("Scene preview: terrain, objectives and sound are not reproduced.","Просмотр динамической сцены: рельеф, цели и звук не воспроизводятся.");
        RU.put("Original camera","Исходная камера");
        RU.put("Free camera","Свободная камера");
        RU.put("Local driving session required","Требуется локальный заезд");
        RU.put("Recording active or unsaved","Запись уже идёт или ожидает сохранения");
        RU.put("Replay ID conflict","Конфликт идентификатора реплея");
        RU.put("Invalid replay archive","Некорректный архив реплея");
        RU.put("Could not commit replay","Не удалось завершить сохранение реплея");
        RU.put("Replay directory unavailable","Хранилище реплеев недоступно");
        RU.put("Not enough replay storage","Недостаточно места для реплеев");
        RU.put("Could not save replay","Не удалось сохранить реплей");
        RU.put("Could not delete replay","Не удалось удалить реплей");
        RU.put("Delete this replay permanently?","Удалить этот реплей навсегда?");
        RU.put("Delete this favorite replay permanently?","Удалить этот избранный реплей навсегда?");
        RU.put("No saved replays","Сохранённых реплеев нет");
        RU.put("Recent replays","Недавние реплеи");
        RU.put("Manual fragment","Ручной фрагмент");
        RU.put("Automatic run","Автоматическая запись заезда");
        RU.put("Missed sample intervals","Пропущенные интервалы");
        RU.put("Scene samples","снимков сцены");
        RU.put("Retry save","Повторить сохранение");
        RU.put("Stop recording","Остановить запись");
        RU.put("Start fragment recording","Начать запись фрагмента");
        RU.put("Recording stopped","Запись остановлена");
        RU.put("Replay awaiting save","Реплей ожидает сохранения");
        RU.put("Replay saved","Реплей сохранён");
        RU.put("Replay recording","Запись реплея");
        RU.put("Replay library","Библиотека реплеев");
        RU.put("Scene recording only. Playback and map archive support are not available yet.","Запись динамической сцены. Воспроизведение и архив карты пока недоступны.");
        RU.put("A lower limit removes oldest ordinary recordings only after the next successful save. Favorites are protected.","Уменьшенный лимит применяется после следующего успешного сохранения: удаляются старейшие обычные записи, избранное защищено.");
        RU.put("Recent replay limit","Лимит обычных реплеев");
        RU.put("Automatically record local runs","Автоматически записывать локальные заезды");
        RU.put("Replay settings","Настройки реплеев");
        RU.put("Refresh","Обновить");
        RU.put("View training result","Результат тренировки");
        RU.put("View mission result","Результат задания");
        RU.put("View lesson result","Результат урока");
        RU.put("View match result","Результат матча");
        RU.put("Save pending results before starting another run","Сначала сохраните ожидающие результаты, затем начинайте новый заезд");
        RU.put("Result saved automatically","Результат сохранён автоматически");
        RU.put("Result save failed; retry pending","Не удалось записать результат — повторная попытка ожидается");
        RU.put("Invalid result event","Некорректное событие результата");
        RU.put("Disconnect and discard workspace changes? Your original private draft will be restored.","Отключиться и отменить изменения рабочей области? Исходный личный чертёж будет восстановлен.");
        RU.put("Disconnect and keep this local workspace as your draft?","Отключиться и сохранить текущую рабочую область как личный чертёж?");
        RU.put("Replace local workspace with the latest room revision? Unpublished changes will be lost.","Заменить рабочую область последней версией комнаты? Неопубликованные изменения будут потеряны.");
        RU.put("Change the shared room history? All participants receive a new revision. Local workspaces remain unchanged until pulled.","Изменить историю комнаты? Все участники получат новую версию. Локальные рабочие области не изменятся до загрузки.");
        RU.put("Save the published room draft? This replaces the previous room checkpoint, not your personal blueprints. Unpublished edits are excluded.","Сохранить опубликованный чертёж комнаты? Предыдущая контрольная точка будет заменена, личные чертежи не изменятся. Неопубликованные правки не сохраняются.");
        RU.put("Cargo co-op","Совместная доставка");
        RU.put("Cooperative contract","Кооперативный контракт");
        RU.put("Basic cargo delivery","Базовая доставка груза");
        RU.put("Mixed-surface two-cargo route","Два груза на смешанном покрытии");
        RU.put("Three-cargo logistics route","Логистический маршрут с тремя грузами");
        RU.put("Two-player cargo relay (change carrier at exchange)","Грузовая эстафета: смена перевозчика на площадке");
        RU.put("Cargo relay requires at least two player slots","Для эстафеты необходимо минимум два места для игроков");
        RU.put("Cooperative cargo objective unavailable","Текущая цель совместной доставки недоступна");
        RU.put("Release cargo at cooperative checkpoint","Освободите груз в контрольной точке");
        RU.put("Not connected","Нет подключения");
        RU.put("Ready","Готов");
        RU.put("Not ready","Не готов");
        RU.put("You","Вы");
        RU.put("Waiting for room roster","Ожидание списка игроков");
        RU.put("Leave room","Покинуть комнату");
        RU.put("Host controls","Управление хоста");
        RU.put("Enable automatic sync","Включить автосинхронизацию");
        RU.put("Disable automatic sync","Выключить автосинхронизацию");
        RU.put("Synchronization","Синхронизация");
        RU.put("Refresh room status","Обновить состояние комнаты");
        RU.put("Pull required — preserve unpublished work","Требуется загрузить новую версию — сохраните неопубликованную работу");
        RU.put("Waiting for room acknowledgment","Ожидание подтверждения комнаты");
        RU.put("Participants","Участники");
        RU.put("Room revision","Версия комнаты");
        RU.put("Local base","Локальная базовая версия");
        RU.put("Room checkpoints","Контрольные точки комнаты");
        RU.put("Private workspace — not connected","Личная рабочая область — без подключения");
        RU.put("Current room","Текущая комната");
        RU.put("Current room / workspace","Текущая комната / рабочая область");
        RU.put("Invalid IPv4 address","Некорректный IPv4-адрес");
        RU.put("Review connection","Проверить подключение");
        RU.put("Invitation keys are never saved in connection history.","Ключи приглашений не сохраняются в истории подключений.");
        RU.put("This discovered room reports that an invitation key is required.","Найденная комната сообщает, что требуется ключ приглашения.");
        RU.put("Optional invitation key (64 hex characters)","Ключ приглашения (64 шестнадцатеричных символа, необязательно)");
        RU.put("Host IPv4 address","IPv4-адрес хоста");
        RU.put("LAN discovery unavailable","Поиск комнат LAN недоступен");
        RU.put("Bluetooth invitation","Приглашение через Bluetooth");
        RU.put("Send Bluetooth invitation","Отправить приглашение через Bluetooth");
        RU.put("Receive Bluetooth invitation","Получить приглашение через Bluetooth");
        RU.put("Enable Bluetooth in Android settings first.","Сначала включите Bluetooth в настройках Android.");
        RU.put("Bluetooth invitation unavailable.","Обмен приглашениями через Bluetooth недоступен.");
        RU.put("Pair the intended device in Android Bluetooth settings first.","Сначала выполните сопряжение нужного устройства в настройках Bluetooth Android.");
        RU.put("Wait for one invitation from this paired device. No game connection is automatic.","Ожидание одного приглашения от выбранного сопряжённого устройства. Автоматического входа в игру не будет.");
        RU.put("Send the room invitation to this paired device only. It may include the private room key.","Отправить приглашение только этому сопряжённому устройству. Оно может содержать ключ закрытой комнаты.");
        RU.put("Waiting for paired Bluetooth device (30 seconds)…","Ожидание сопряжённого Bluetooth-устройства (30 секунд)…");
        RU.put("Bluetooth invitation timed out.","Время ожидания Bluetooth-приглашения истекло.");
        RU.put("Bluetooth invitation received","Bluetooth-приглашение получено");
        RU.put("Bluetooth invitation delivered","Bluetooth-приглашение доставлено");
        RU.put("Bluetooth invitation failed. Check pairing and retry.","Ошибка передачи Bluetooth-приглашения. Проверьте сопряжение и повторите.");
        RU.put("Bluetooth invitation transfer needs access to paired devices. Grant permission, then reopen the invitation.","Для передачи приглашения нужен доступ к сопряжённым устройствам. Выдайте разрешение и снова откройте приглашение.");
        RU.put("Reopen the Bluetooth invitation after granting permission. Normal LAN remains available.","После выдачи разрешения снова откройте Bluetooth-приглашение. Обычная LAN остаётся доступной.");
        RU.put("Wi-Fi Direct (experimental)","Wi-Fi Direct (экспериментально)");
        RU.put("Wi-Fi Direct is unavailable on this device.","Wi-Fi Direct недоступен на этом устройстве.");
        RU.put("Wi-Fi Direct needs nearby-device permission, or precise location permission on older Android. Offline play and normal LAN do not need it.","Для Wi-Fi Direct нужен доступ к ближайшим устройствам, а на старых версиях Android — к точному местоположению. Одиночная игра и обычная LAN этого не требуют.");
        RU.put("Open Wi-Fi Direct again after granting permission. Normal LAN remains available.","После выдачи разрешения снова откройте Wi-Fi Direct. Обычная LAN остаётся доступной.");
        RU.put("Wi-Fi Direct service disconnected.","Служба Wi-Fi Direct отключена.");
        RU.put("Set up a Wi-Fi Direct group first. The group owner can then host a game or shared editor.","Сначала создайте группу Wi-Fi Direct. Владелец группы сможет открыть игровую комнату или общий конструктор.");
        RU.put("Only connect to devices you trust. Wi-Fi Direct does not authenticate a game room.","Подключайтесь только к доверенным устройствам. Wi-Fi Direct не проверяет подлинность игровой комнаты.");
        RU.put("Find nearby devices","Найти ближайшие устройства");
        RU.put("Wi-Fi Direct discovery requested.","Запрошен поиск Wi-Fi Direct.");
        RU.put("Create Wi-Fi Direct group","Создать группу Wi-Fi Direct");
        RU.put("Creating or changing a Wi-Fi Direct group may interrupt another connection.","Создание или изменение группы Wi-Fi Direct может прервать другое подключение.");
        RU.put("Wi-Fi Direct group requested.","Запрошено создание группы Wi-Fi Direct.");
        RU.put("Cancel Wi-Fi Direct connection","Отменить соединение Wi-Fi Direct");
        RU.put("Wi-Fi Direct connection cancellation requested.","Запрошена отмена подключения Wi-Fi Direct.");
        RU.put("Disconnect Wi-Fi Direct group","Отключить группу Wi-Fi Direct");
        RU.put("Disconnecting the group may interrupt current network games.","Отключение группы может прервать текущую сетевую игру.");
        RU.put("Wi-Fi Direct group removal requested.","Запрошено удаление группы Wi-Fi Direct.");
        RU.put("Nearby devices (unverified)","Ближайшие устройства (не проверены)");
        RU.put("Waiting for Android Wi-Fi Direct…","Ожидание Android Wi-Fi Direct…");
        RU.put("Wi-Fi Direct request failed. Check Wi-Fi, permissions and Location setting.","Ошибка Wi-Fi Direct. Проверьте Wi-Fi, разрешения и настройку местоположения.");
        RU.put("Wi-Fi Direct request timed out.","Время ожидания Wi-Fi Direct истекло.");
        RU.put("No Wi-Fi Direct group","Нет группы Wi-Fi Direct");
        RU.put("Group owner","Владелец группы");
        RU.put("Group client","Участник группы");
        RU.put("Nearby device","Ближайшее устройство");
        RU.put("Connect to the selected nearby device?","Подключиться к выбранному ближайшему устройству?");
        RU.put("Invitation expired","Приглашение устарело");
        RU.put("Show invitation QR code","Показать QR-код приглашения");
        RU.put("Invitation QR code","QR-код приглашения");
        RU.put("Scan with another device, copy the text, then review the invitation in Crafty Vehicles.","Отсканируйте другим устройством, скопируйте текст и проверьте приглашение в Crafty Vehicles.");
        RU.put("Previous LAN scan is finishing. Search again.","Предыдущий поиск LAN завершается. Повторите поиск.");
        RU.put("Room reports full","По данным комнаты, мест нет");
        RU.put("Clear recent connections while keeping favorites?","Очистить историю подключений, сохранив избранное?");
        RU.put("Clear non-favorite history","Очистить историю без избранного");
        RU.put("Last connection was open","Последнее подключение было открытым");
        RU.put("Last connection was private","Последнее подключение было защищённым");
        RU.put("Recent connections","Недавние подключения");
        RU.put("No successful connections recorded","Нет успешных подключений");
        RU.put("Saved endpoints — last successful connection, not current availability","Сохранённые адреса — последнее успешное подключение, не текущая доступность");
        RU.put("Direct shared editor IP","Общий конструктор по IP");
        RU.put("Direct game IP","Игровая комната по IP");
        RU.put("Choose a game mode or a shared construction room.","Выберите игровой режим или комнату совместного строительства.");
        RU.put("Shared editor workspace","Рабочая область общего конструктора");
        RU.put("Join room","Войти в комнату");
        RU.put("No rendering fallback reported","Резервный режим не обнаружен");
        RU.put("Rendering fallback active","Активен резервный режим рендера");
        RU.put("VSync request","Запрос VSync");
        RU.put("Display refresh rate","Частота экрана");
        RU.put("Requested scale","Запрошенный масштаб");
        RU.put("Render resolution","Разрешение рендера");
        RU.put("Last measured rendering configuration (applied settings)","Последние измеренные параметры рендера (применённые настройки)");
        RU.put("Control layout preview","Предпросмотр расположения управления");
        RU.put("Reset control positions","Сбросить расположение");
        RU.put("Banks stay separated. Narrow screens use two rows. Positions are relative to the safe screen area.","Группы не перекрываются. На узком экране используются два ряда. Положение привязано к безопасной области экрана.");
        RU.put("Drag the steering or pedal bank in the preview. Controls are inactive.","Перетащите группу руля или педалей на схеме. Управление неактивно.");
        RU.put("Default keys: WASD / arrows, Space brake, F/R pulse, E/Q gears. Editor: R rotate, G grid, Page Up/Down layers, Delete erase, Ctrl+Z/Y undo/redo.","Клавиши по умолчанию: WASD / стрелки, пробел — тормоз, F/R — импульс, E/Q — передачи. Редактор: R — поворот, G — сетка, Page Up/Down — слои, Delete — удалить, Ctrl+Z/Y — отмена/повтор.");
        RU.put("Actual GPU samples and rendering fallback are shown in the diagnostic report.","Фактические параметры GPU и резервные режимы рендера отображаются в отчёте диагностики.");
        RU.put("Language and sound change when settings are applied.","Язык и звук изменятся при применении настроек.");
        RU.put("Changes are staged until Apply. Back from a category keeps the draft.","Изменения вступят в силу после применения. Возврат из раздела сохраняет черновик.");
        RU.put("Reset this category in the draft?","Восстановить значения этого раздела в черновике?");
        RU.put("Reset all settings in the draft?","Восстановить значения всех настроек в черновике?");
        RU.put("Reset category","Сбросить раздел");
        RU.put("Reset all","Сбросить всё");
        RU.put("Keep editing","Продолжить настройку");
        RU.put("Discard","Отменить изменения");
        RU.put("Discard unapplied settings changes?","Отменить неприменённые изменения настроек?");
        RU.put("Diagnostics and benchmark","Диагностика и бенчмарк");
        RU.put("Diagnostic settings","Настройки диагностики");
        RU.put("Sound and language","Звук и язык");
        RU.put("Controller settings","Настройки контроллера");
        RU.put("Graphics and display","Графика и экран");
        RU.put("Mode","Режим");
        RU.put("Lesson","Урок");
        RU.put("Lesson result","Результат урока");
        RU.put("Medal","Медаль");
        RU.put("Objectives","Цели");
        RU.put("Objective result","Результат задания");
        RU.put("Match result","Результат матча");
        RU.put("Defeat","Поражение");
        RU.put("Victory","Победа");
        RU.put("Pulse turret","Импульсная турель");
        RU.put("Vehicle systems","Системы машины");
        RU.put("Armament","Вооружение");
        RU.put("Mechanisms","Механизмы");
        RU.put("Cargo equipment","Грузовое оборудование");
        RU.put("No installed controllable modules","Управляемые модули не установлены");
        RU.put("Invalid equipment action","Недопустимое действие оборудования");
        RU.put("Equipment selection changed","Машина или оборудование изменились");
        RU.put("Maintenance and recovery","Ремонт и эвакуация");
        RU.put("Movement orders","Управление движением");
        RU.put("Choose vehicle","Выбрать машину");
        RU.put("Ammo","Боезапас");
        RU.put("Elapsed time","Прошло времени");
        RU.put("Time remaining","Осталось времени");
        RU.put("Combined mission","Комбинированное задание");
        RU.put("Mission objectives","Цели задания");
        RU.put("Co-op cargo","Совместная доставка");
        RU.put("Checkpoints","Контрольные точки");
        RU.put("Match objectives","Цели боя");
        RU.put("Integrity","Целостность");
        RU.put("Heat","Нагрев");
        RU.put("km/h","км/ч");
        RU.put("Speed","Скорость");
        RU.put("Game actions","Игровые действия");
        RU.put("Enable extended diagnostics in Settings for more metrics","Включите расширенную диагностику в настройках для дополнительных показателей");
        RU.put("No game information","Нет игровой информации");
        RU.put("No contextual actions","Нет доступных действий");
        RU.put("Waiting for game status","Ожидание состояния игры");
        RU.put("Game information","Игровая информация");
        RU.put("Details","Подробности");
        RU.put("Selection changed","Выделение изменилось");
        RU.put("Choose a part to place; use the star for favorites","Выберите деталь для установки; звезда добавляет в избранное");
        RU.put("No matching parts","Детали не найдены");
        RU.put("Recently used","Недавно использованные");
        RU.put("Force limit (N)","Предел силы (Н)");
        RU.put("Damping","Демпфирование");
        RU.put("Stiffness","Жёсткость");
        RU.put("Section","Сечение");
        RU.put("Material","Материал");
        RU.put("Endpoint nodes","Конечные узлы");
        RU.put("Attached part","Деталь крепления");
        RU.put("Quarter-cell coordinates","Координаты (¼ клетки)");
        RU.put("Mass (kg)","Масса (кг)");
        RU.put("Dimensions","Размеры");
        RU.put("Orientation","Ориентация");
        RU.put("Position","Положение");
        RU.put("Group selection","Групповое выделение");
        RU.put("Invalid saves retained: ","Некорректных сохранений оставлено: ");
        RU.put("Imported: ","Перенесено: ");
        RU.put("No readable unmigrated saves","Нет читаемых неперенесённых сохранений");
        RU.put("Unreadable saves retained: ","Нечитаемых сохранений оставлено: ");
        RU.put("Legacy vehicle","Старая машина");
        RU.put("Legacy quick save","Старое быстрое сохранение");
        RU.put("Legacy map","Старая карта");
        RU.put("Copy old saves into the library. Original files will remain as backups.","Скопировать старые сохранения в библиотеку. Исходные файлы останутся резервными копиями.");
        RU.put("Delete this saved design?","Удалить это сохранение?");
        RU.put("Replace this saved design with the current draft?","Заменить это сохранение текущим проектом?");
        RU.put("Delete","Удалить");
        RU.put("Copy saved JSON","Скопировать сохранённый JSON");
        RU.put("Add to favorites","Добавить в избранное");
        RU.put("Remove from favorites","Убрать из избранного");
        RU.put("Duplicate","Дублировать");
        RU.put("Rename","Переименовать");
        RU.put("Replace with current draft","Заменить текущим проектом");
        RU.put("Enter a name (1–48 characters)","Введите имя (1–48 символов)");
        RU.put("Replace current draft? Undo is available.","Заменить текущий проект? Доступна отмена.");
        RU.put("Vehicle templates","Шаблоны машин");
        RU.put("Migrate old saves","Перенести старые сохранения");
        RU.put("Library tools","Управление библиотекой");
        RU.put("maximum entries","макс. записей");
        RU.put("Search saved designs","Поиск сохранений");
        RU.put("Library operation failed. Existing files are retained.","Не удалось выполнить операцию. Существующие файлы сохранены.");
        RU.put("Save blueprint as","Сохранить чертёж как");
        RU.put("Map library","Библиотека карт");
        RU.put("Save map as","Сохранить карту как");
        RU.put("Map objectives","Цели карты");
        RU.put("Terrain and surfaces","Рельеф и поверхности");
        RU.put("Map objects","Объекты карты");
        RU.put("Object inspector","Инспектор объектов");
        RU.put("Tap the first body, then set X and Z for a fixed terrain anchor.","Нажмите на первое тело, затем задайте X и Z неподвижного крепления на рельефе.");
        RU.put("Place rope visually","Разместить трос на карте");
        RU.put("Move object visually","Переместить объект на карте");
        RU.put("Rotate object visually","Повернуть объект на карте");
        RU.put("Scale object visually","Изменить масштаб объекта на карте");
        RU.put("Copy object visually","Копировать объект на карте");
        RU.put("Tap a map object to scale","Выберите объект для масштабирования");
        RU.put("Tap a map object to copy","Выберите объект для копирования");
        RU.put("Linked object cannot be scaled","Связанный объект нельзя масштабировать");
        RU.put("Choose map scale radius","Укажите радиус масштабирования");
        RU.put("Choose a scale radius within 0.25 to 4 times","Укажите радиус в пределах масштаба 0,25–4");
        RU.put("Choose a different map scale radius","Укажите другой радиус масштабирования");
        RU.put("Choose copy destination (no external links)","Укажите место копии (без внешних связей)");
        RU.put("Choose a different copy destination","Укажите другое место копии");
        RU.put("Tap a map object, then set a radius point X and Z. Mass and center stay fixed.","Выберите объект, затем задайте точку радиуса X и Z. Масса и центр не меняются.");
        RU.put("Tap a map object, then set copy X and Z. External links are not copied.","Выберите объект, затем задайте X и Z копии. Внешние связи не копируются.");
        RU.put("Tap a map object to rotate","Выберите объект для поворота");
        RU.put("Linked object cannot be rotated","Связанный объект нельзя повернуть");
        RU.put("Choose map rotation direction","Укажите направление поворота");
        RU.put("Choose a horizontal direction for rotation","Укажите горизонтальное направление поворота");
        RU.put("Choose a different map rotation direction","Укажите другое направление поворота");
        RU.put("Tap a map object, then set a direction point X and Z (15 degree snap).","Выберите объект, затем задайте точку направления X и Z (шаг 15°).");
        RU.put("Tap a map object to move","Выберите объект для перемещения");
        RU.put("Choose map move destination","Выберите новое положение объекта");
        RU.put("Choose a different map move destination","Выберите другое положение объекта");
        RU.put("Linked object cannot be moved","Связанный объект нельзя переместить");
        RU.put("Tap a map object, then set destination X and Z (0.5 m snap).","Выберите объект, затем задайте X и Z назначения (шаг 0,5 м).");
        RU.put("Place spring visually","Разместить пружину на карте");
        RU.put("Place damper visually","Разместить демпфер на карте");
        RU.put("Select map link","Выбрать связь на карте");
        RU.put("Tap a dynamic map body first","Сначала нажмите на динамическое тело");
        RU.put("Tap second body or terrain anchor","Нажмите на второе тело или точку рельефа");
        RU.put("No map link selected","Связь карты не выбрана");
        RU.put("Map tool: link_create","Инструмент: размещение троса");
        RU.put("Map tool: link_pick","Инструмент: выбор связи");
        RU.put("Map link inspector","Инспектор связей карты");
        RU.put("New map link","Новая связь карты");
        RU.put("World anchor","Неподвижная точка мира");
        RU.put("Add a dynamic map object first","Сначала добавьте динамический объект карты");
        RU.put("Anchors are world coordinates. Only dynamic bodies and a fixed world anchor are supported.","Точки крепления заданы в мировых координатах. Поддерживаются динамические тела и неподвижная точка мира.");
        RU.put("Body A","Тело A");
        RU.put("Body B","Тело B");
        RU.put("Anchor A X (m)","Точка A X (м)");
        RU.put("Anchor A Y (m)","Точка A Y (м)");
        RU.put("Anchor A Z (m)","Точка A Z (м)");
        RU.put("Anchor B X (m)","Точка B X (м)");
        RU.put("Anchor B Y (m)","Точка B Y (м)");
        RU.put("Anchor B Z (m)","Точка B Z (м)");
        RU.put("Use body centers","Использовать центры тел");
        RU.put("Rest length (m)","Длина покоя (м)");
        RU.put("Delete map link?","Удалить связь карты?");
        RU.put("Invalid map links","Некорректные связи карты");
        RU.put("Map changed; reopen link inspector","Карта изменилась; откройте инспектор связей снова");
        RU.put("Map link deleted","Связь карты удалена");
        RU.put("Map link saved","Связь карты сохранена");
        RU.put("Duplicate map element","Дублировать элемент карты");
        RU.put("Invalid map operation","Некорректная операция карты");
        RU.put("Map selection changed; reopen action","Выделение изменилось; откройте действие снова");
        RU.put("Map copy rejected (geometry or budget)","Копирование отклонено (геометрия или лимит)");
        RU.put("Map element deleted","Элемент карты удалён");
        RU.put("Map element duplicated","Элемент карты скопирован");
        RU.put("Dependent links","Зависимые связи");
        RU.put("Dependent checkpoints","Зависимые контрольные точки");
        RU.put("Delete this element and its dependent references? Undo is available.","Удалить этот элемент и зависимые ссылки? Доступна отмена.");
        RU.put("Copy preserves element properties. External links and dependent checkpoints are not copied. Checkpoint copies keep their cargo binding.","Копия сохраняет свойства элемента. Внешние связи и зависимые контрольные точки не копируются. Копии контрольных точек сохраняют привязку к грузу.");
        RU.put("All map tools","Все инструменты карты");
        RU.put("Inspect and view","Инспекторы и обзор");
        RU.put("Map tool category","Категория инструментов карты");
        RU.put("Search map tools","Поиск инструментов карты");
        RU.put("Invalid map selection","Некорректное выделение на карте");
        RU.put("Active tool","Активный инструмент");
        RU.put("Grid on","Сетка вкл.");
        RU.put("Grid off","Сетка выкл.");
        RU.put("Placement ready","Готово к размещению");
        RU.put("Choose or adjust bridge endpoint","Выберите или уточните конец моста");
        RU.put("Invalid placement","Недопустимое размещение");
        RU.put("Objects","Объекты");
        RU.put("Bridges","Мосты");
        RU.put("Map camera and grid","Камера и сетка карты");
        RU.put("Fit map","Обзор карты");
        RU.put("Top view","Вид сверху");
        RU.put("Focus spawn","Камера на точку старта");
        RU.put("Focus selection","Камера на выбранный объект");
        RU.put("Pan west","Сдвиг на запад");
        RU.put("Pan east","Сдвиг на восток");
        RU.put("Pan north","Сдвиг на север");
        RU.put("Pan south","Сдвиг на юг");
        RU.put("Toggle terrain grid","Переключить сетку рельефа");
        RU.put("Map grid enabled","Сетка карты включена");
        RU.put("Map grid disabled","Сетка карты выключена");
        RU.put("Map camera updated","Камера карты обновлена");
        RU.put("Select a map element first","Сначала выберите элемент карты");
        RU.put("Unknown map view action","Неизвестная команда камеры");
        RU.put("Level terrain","Выровнять рельеф");
        RU.put("Height brush settings","Настройки кисти высоты");
        RU.put("Height step (m)","Шаг высоты (м)");
        RU.put("Level height (m)","Высота выравнивания (м)");
        RU.put("Height brush ready","Кисть высоты готова");
        RU.put("Invalid height brush","Некорректные настройки кисти высоты");
        RU.put("Brush coordinates","Координаты кисти");
        RU.put("Choose a terrain brush first","Сначала выберите кисть рельефа");
        RU.put("Choose a terrain brush first. Set X and Z to apply one stroke.","Сначала выберите кисть рельефа. Задайте X и Z для одного мазка.");
        RU.put("Placement coordinates","Координаты размещения");
        RU.put("Choose an object or objective tool first. Set X and Z on terrain, then confirm placement.","Сначала выберите инструмент объекта или цели. Задайте X и Z на рельефе, затем подтвердите размещение.");
        RU.put("Choose a map placement tool first","Сначала выберите инструмент размещения");
        RU.put("Invalid map placement coordinates","Некорректные координаты размещения");
        RU.put("Map placement ready; confirm to apply","Размещение готово; подтвердите установку");
        RU.put("No valid map placement","Нет допустимого предварительного размещения");
        RU.put("Confirm or cancel map placement first","Сначала подтвердите или отмените размещение");
        RU.put("Bridge inspector","Инспектор мостов");
        RU.put("Bridge","Мост");
        RU.put("No bridges","Нет мостов");
        RU.put("Cargo objects","Грузовые объекты");
        RU.put("Platforms and bridges","Платформы и мосты");
        RU.put("Container","Контейнер");
        RU.put("Plank","Доска");
        RU.put("Bridge segments","Секции моста");
        RU.put("Bridge span (m)","Пролёт моста (м)");
        RU.put("Start X (m)","Начало X (м)");
        RU.put("Start Y (m)","Начало Y (м)");
        RU.put("Start Z (m)","Начало Z (м)");
        RU.put("End X (m)","Конец X (м)");
        RU.put("End Y (m)","Конец Y (м)");
        RU.put("End Z (m)","Конец Z (м)");
        RU.put("Deck width (m)","Ширина настила (м)");
        RU.put("Deck thickness (m)","Толщина настила (м)");
        RU.put("Segment mass (kg)","Масса секции (кг)");
        RU.put("Pin break impulse","Импульс разрушения шарнира");
        RU.put("Cable height (m)","Высота тросов (м)");
        RU.put("Cable slack ratio","Коэффициент провисания тросов");
        RU.put("Cable break impulse","Импульс разрушения троса");
        RU.put("Bridge ends must be level; zero cable height disables cables.","Концы моста должны быть на одной высоте; нулевая высота отключает тросы.");
        RU.put("Referenced bridge: geometry and segment count are locked","Связанный мост: геометрия и число секций заблокированы");
        RU.put("Invalid bridge settings","Некорректные настройки моста");
        RU.put("Map changed; reopen bridge inspector","Карта изменилась; откройте инспектор мостов снова");
        RU.put("Bridge settings saved","Настройки моста сохранены");
        RU.put("No map objects","Нет объектов карты");
        RU.put("Select on map","Выделить на карте");
        RU.put("Linked object: position and size are locked","Связанный объект: положение и размеры заблокированы");
        RU.put("Linked object: position, size and rotation are locked","Связанный объект: положение, размеры и поворот заблокированы");
        RU.put("Relative world-axis rotation: X then Y then Z. Each angle: -180 to 180 degrees.","Относительный поворот вокруг мировых осей: сначала X, затем Y, затем Z. Каждый угол: от −180 до 180 градусов.");
        RU.put("Turn X (deg)","Поворот X (°)");
        RU.put("Turn Y (deg)","Поворот Y (°)");
        RU.put("Turn Z (deg)","Поворот Z (°)");
        RU.put("Half extent X (m)","Полуразмер X (м)");
        RU.put("Half extent Y (m)","Полуразмер Y (м)");
        RU.put("Half extent Z (m)","Полуразмер Z (м)");
        RU.put("Travel X (m)","Перемещение X (м)");
        RU.put("Travel Y (m)","Перемещение Y (м)");
        RU.put("Travel Z (m)","Перемещение Z (м)");
        RU.put("Motion period (s)","Период движения (с)");
        RU.put("Target health","Прочность мишени");
        RU.put("Target points","Очки за мишень");
        RU.put("Moving platform","Подвижная платформа");
        RU.put("Invalid map object settings","Некорректные настройки объекта карты");
        RU.put("Map changed; reopen object inspector","Карта изменилась; откройте инспектор объектов снова");
        RU.put("Map object settings saved","Настройки объекта карты сохранены");
        RU.put("Clear construction","Очистить конструкцию");
        RU.put("Part tuning","Настройка детали");
        RU.put("Logic settings","Настройки логики");
        RU.put("Lower placement layer","Слой ниже");
        RU.put("Raise placement layer","Слой выше");
        RU.put("Toggle grid","Показать / скрыть сетку");
        RU.put("Rotate placement","Повернуть деталь");
        RU.put("Connections","Соединения");
        RU.put("Cancel placement","Отменить установку");
        RU.put("Confirm placement","Установить");
        RU.put("Redo","Повторить");
        RU.put("Undo","Отменить");
        RU.put("Workspace","Проект");
        RU.put("Selection","Выделение");
        RU.put("Properties","Свойства");
        RU.put("Tools","Инструменты");
        RU.put("Parts","Детали");
        RU.put("Create room","Создать комнату");
        RU.put("Map studio","Редактор карт");
        RU.put("Back","Назад");
        RU.put("Play","Играть");
        RU.put("Shared editor opened. Latest draft loaded.","Совместный редактор открыт. Последняя версия конструкции загружена.");
        RU.put("Copy only while hosting. Leaving the game disconnects the room.","Во время работы комнаты доступно копирование. Выход из игры отключает комнату.");
        RU.put("Start hosting after sending the invitation.","Запустите комнату после отправки приглашения.");
        RU.put("Prepare invitation before hosting","Подготовить приглашение до запуска");
        RU.put("LAN driving session","Сетевая игровая комната");
        RU.put("Join shared editor from invitation","Войти в совместный конструктор по приглашению");
        RU.put("Share shared editor invitation","Приглашение в совместный конструктор");
        RU.put("Shared invitation expired","Приглашение устарело: откройте его заново");
        RU.put("Waiting for first shared draft…","Ожидание первого общего чертежа…");
        RU.put("Only the active shared editor host can share an invitation","Приглашение может отправить только владелец активного совместного конструктора");
        RU.put("Join from invitation","Вход по приглашению");
        RU.put("Share LAN invitation","Поделиться приглашением");
        RU.put("Paste an invitation from a trusted host. Nothing connects until you confirm.","Вставьте приглашение от доверенного владельца комнаты. Подключение только после подтверждения.");
        RU.put("Paste invitation","Вставить приглашение");
        RU.put("Review invitation","Проверить приглашение");
        RU.put("Invalid or unsupported invitation","Некорректное или неподдерживаемое приглашение");
        RU.put("Confirm LAN connection","Подтвердить подключение");
        RU.put("Private room (invitation key)","Закрытая комната (ключ приглашения)");
        RU.put("Open room (not authenticated)","Открытая комната (без проверки подлинности)");
        RU.put("Trusted local network only. Do not expose the port to the Internet.","Только доверенная локальная сеть. Не открывайте порт в интернет.");
        RU.put("Choose address reachable by your player","Выберите адрес, доступный другому игроку");
        RU.put("No usable local IPv4 address","Нет подходящего локального адреса IPv4");
        RU.put("Invitation includes the private room key. Share only with intended players.","Приглашение содержит ключ закрытой комнаты. Передавайте только нужным игрокам.");
        RU.put("No sharing app available","Нет приложения для отправки");
        RU.put("Invitation copied","Приглашение скопировано");
        RU.put("Only the connected room host can share an invitation","Приглашение может отправить только подключённый владелец комнаты");
        RU.put("Unlock room admission before sharing an invitation","Разрешите вход в комнату перед отправкой приглашения");
        RU.put("Connecting TCP…","Подключение TCP…");
        RU.put("Negotiating TLS…","Установка TLS…");
        RU.put("Waiting for room admission…","Ожидание допуска в комнату…");
        RU.put("Waiting for first world snapshot…","Ожидание первого снимка мира…");
        RU.put("LAN join cancelled","Подключение отменено");
        RU.put("LAN join already pending","Подключение уже выполняется");
        RU.put("LAN join not pending","Нет ожидающего подключения");
        RU.put("LAN join not ready","Подключение ещё не готово");
        RU.put("LAN join failed: invalid settings","Ошибка подключения: неверные настройки");
        RU.put("LAN join failed: invalid address or port","Ошибка подключения: неверный адрес или порт");
        RU.put("LAN join failed: invalid IPv4 address","Ошибка подключения: неверный адрес IPv4");
        RU.put("LAN join failed: invalid room code","Ошибка подключения: неверный ключ комнаты");
        RU.put("LAN join failed: invalid vehicle","Ошибка подключения: непригодная машина");
        RU.put("LAN join failed: socket runtime","Ошибка подключения: инициализация сети");
        RU.put("LAN join failed: TCP connect","Ошибка TCP: соединение не установлено");
        RU.put("LAN join failed: TCP refused","Ошибка TCP: сервер отказал в соединении");
        RU.put("LAN join failed: TCP unreachable","Ошибка TCP: сетевой маршрут недоступен");
        RU.put("LAN join failed: TCP denied","Ошибка TCP: соединение запрещено");
        RU.put("LAN join failed: TCP reset","Ошибка TCP: соединение сброшено");
        RU.put("LAN join failed: commit expired","Подтверждение подключения просрочено");
        RU.put("LAN join failed: connection closed before commit","Соединение закрыто до входа в комнату");
        RU.put("LAN join failed: TCP timeout","Ошибка TCP: сервер не ответил вовремя");
        RU.put("LAN join failed: TLS setup","Ошибка инициализации TLS");
        RU.put("LAN join failed: TLS timeout","Ошибка TLS: превышено время ожидания");
        RU.put("LAN join failed: TLS or transport closed","TLS или сетевое соединение закрыто");
        RU.put("LAN join failed: room admission timeout","Превышено время ожидания допуска в комнату");
        RU.put("LAN join failed: room admission or transport closed","Допуск в комнату не состоялся или соединение закрыто");
        RU.put("LAN join failed: first snapshot timeout","Первый снимок мира не получен вовремя");
        RU.put("LAN join failed: first snapshot or transport closed","Первый снимок мира не получен или соединение закрыто");
        RU.put("LAN join failed: internal error","Внутренняя ошибка подключения");
        RU.put("Multisample anti-aliasing","Мультисэмплинг");
        RU.put("MSAA off","MSAA выключено");
        RU.put("MSAA 2x","MSAA 2×");
        RU.put("MSAA 4x","MSAA 4×");
        RU.put("MSAA depends on GPU support. Actual samples are shown in diagnostics.","MSAA зависит от поддержки GPU. Фактическое число выборок отображается в диагностике.");
        RU.put("Maximum quality","Максимальный");
        RU.put("FXAA anti-aliasing","Сглаживание FXAA");
        RU.put("Surface texture","Текстура поверхности");
        RU.put("Detailed part models (experimental)","Детализированные модели деталей (эксперимент)");
        RU.put("Detailed models: local garage, driving, LAN and new replays. Old replays use legacy geometry.","Детализированные модели: локальный гараж, заезды, LAN и новые реплеи. Старые реплеи используют прежнюю геометрию.");
        RU.put("Scene brightness","Яркость сцены");
        RU.put("Maximum quality adds GPU work and may reduce FPS. Load this preset?","Максимальное качество увеличивает нагрузку на GPU и может снизить FPS. Загрузить пресет?");
        RU.put("Graphics quality","Качество графики");
        RU.put("Economy","Экономичный");
        RU.put("Balanced","Сбалансированный");
        RU.put("Base quality","Базовый");
        RU.put("High quality","Высокий");
        RU.put("Custom quality","Пользовательский");
        RU.put("3D resolution scale","Масштаб 3D-разрешения");
        RU.put("Linear upscaling","Линейное масштабирование");
        RU.put("Procedural material detail","Детализация материалов");
        RU.put("Load graphics preset","Загрузить пресет графики");
        RU.put("Graphics changes affect the 3D view only; physics and touch UI stay unchanged. Choose a preset and load it, or adjust settings manually.","Настройки меняют только 3D-изображение; физика и сенсорный интерфейс не меняются. Выберите и загрузите пресет или настройте параметры вручную.");
        RU.put("MENU","МЕНЮ");
        RU.put("Garage","Гараж");
        RU.put("Build • Test • Compete","Строй • Испытывай • Соревнуйся");
        RU.put("Sandbox and proving grounds","Песочница и полигоны");
        RU.put("Racing","Гонки");
        RU.put("Combat","Бои");
        RU.put("Engineering missions","Инженерные задания");
        RU.put("Multiplayer","Мультиплеер");
        RU.put("Career and lessons","Карьера и обучение");
        RU.put("Settings","Настройки");
        RU.put("Touch controls","Сенсорное управление");
        RU.put("Diagnostics","Диагностика");
        RU.put("Automatic benchmark","Автоматический бенчмарк");
        RU.put("Model gallery","Галерея моделей");
        RU.put("Model recognition test","Тест узнаваемости деталей");
        RU.put("Recognition report","Отчёт узнаваемости");
        RU.put("Have you played vehicle construction games before?","Вы раньше играли в игры с конструированием машин?");
        RU.put("Identify the part","Определите деталь");
        RU.put("I don't know","Не знаю");
        RU.put("Answer","Ответить");
        RU.put("Recognition report saved","Отчёт узнаваемости сохранён");
        RU.put("No recognition report","Нет отчёта узнаваемости");
        RU.put("Capture model comparison","Снимок сравнения моделей");
        RU.put("Export model comparison image","Экспорт снимка сравнения");
        RU.put("Model comparison saved","Снимок сравнения сохранён");
        RU.put("Model comparison capture failed","Не удалось создать снимок сравнения");
        RU.put("No model comparison image","Нет готового снимка сравнения");
        RU.put("Model comparison exported","Снимок сравнения экспортирован");
        RU.put("Review model","Оценить модель");
        RU.put("Model review report","Отчёт приёмки моделей");
        RU.put("Model review notes","Замечания по модели");
        RU.put("Looks correct","Выглядит корректно");
        RU.put("Needs improvement","Требует доработки");
        RU.put("Describe the issue","Опишите замечание");
        RU.put("Not reviewed","Не проверено");
        RU.put("Previous or legacy review","Старая оценка или Legacy");
        RU.put("Reviewed (current detailed build)","Проверено (текущая сборка Detailed)");
        RU.put("One observation, not full model acceptance.","Одна оценка, а не полная приёмка модели.");
        RU.put("Port node","Узел порта");
        RU.put("Model health","Прочность модели");
        RU.put("Preview state","Состояние модели");
        RU.put("Legacy models","Прежние модели");
        RU.put("Textures on","Текстуры вкл.");
        RU.put("Textures off","Текстуры выкл.");
        RU.put("Reset camera","Сброс камеры");
        RU.put("Model comparison (ABBA)","Сравнение моделей (ABBA)");
        RU.put("Sustained models ABBA","Длительное сравнение моделей ABBA");
        RU.put("Sustained models ABBA — 4 phases, about 12 minutes","Длительное сравнение моделей ABBA — 4 фазы, около 12 минут");
        RU.put("Continuous stress test. Stop if the device gets too hot. Android critical thermal status stops the test when available.","Непрерывный нагрузочный тест. Остановите его при сильном нагреве устройства. При доступности системного термостатуса тест останавливается на критическом уровне.");
        RU.put("Model comparison (ABBA) — 12 cases, about 2.5 minutes","Сравнение моделей (ABBA) — 12 тестов, около 2,5 минуты");
        RU.put("Full graphics benchmark — 72 cases, about 15 minutes","Полный графический бенчмарк — 72 теста, около 15 минут");
        RU.put("Your settings and saved vehicles are not changed. Exit multiplayer first. Allow extra time for setup.","Настройки и сохранённые машины не изменяются. Выйдите из мультиплеера. Учитывайте дополнительное время подготовки.");
        RU.put("Benchmark report","Отчёт бенчмарка");
        RU.put("No benchmark report","Нет отчёта бенчмарка");
        RU.put("Tests all graphics options, frame pacing and local stress scenes. About 11 minutes. Your settings and saved vehicles are not changed. Exit multiplayer first.","Проверка графики, лимитов FPS и нагрузочных сцен. Около 11 минут. Настройки и сохранённые машины не изменяются. Выйдите из мультиплеера перед запуском.");
        RU.put("Exit game","Выйти из игры");
        RU.put("Exit Crafty Vehicles?","Выйти из Crafty Vehicles?");
        RU.put("Menu blocks driving input, not the live simulation. Returning to the garage ends the current run or connection.","Меню блокирует управление, но не останавливает симуляцию. Возврат в гараж завершает текущий заезд или соединение.");
        RU.put("Return to garage? The current run or network connection will end.","Вернуться в гараж? Текущий заезд или сетевое соединение завершится.");
        RU.put("All maps and exchange","Все карты и обмен");
        RU.put("Map selection: use PLAY to start after checking your vehicle.","После выбора карты проверьте машину и нажмите ИГРАТЬ.");
        RU.put("Swap steering and pedals","Поменять местами руль и педали");
        RU.put("Preview — controls are inactive","Предпросмотр — управление неактивно");
        RU.put("Control size","Размер кнопок");
        RU.put("Control opacity","Непрозрачность кнопок");
        RU.put("EDIT","РЕД.");
        RU.put("PLAY","ИГРАТЬ");
        RU.put("SET","НАСТР.");
        RU.put("LOG","ЛОГ");
        RU.put("CAREER","КАРЬЕРА");
        RU.put("LEFT","ВЛЕВО");
        RU.put("RIGHT","ВПРАВО");
        RU.put("TOOLS","ОБОР.");
        RU.put("FLEET","ПАРК");
        RU.put("PULSE","ИМПУЛЬС");
        RU.put("GROUP","ГРУППА");
        RU.put("REV","НАЗАД");
        RU.put("BRAKE","ТОРМОЗ");
        RU.put("DRIVE","ГАЗ");
        RU.put("TOOL","ИНСТР.");
        RU.put("LIB","БИБЛ.");
        RU.put("MAP","КАРТА");
        RU.put("LESSONS","УРОКИ");
        RU.put("BEAM","БАЛКА");
        RU.put("LOGIC","ЛОГИКА");
        RU.put("TUNE","НАСТР.");
        RU.put("ROT","ПОВОР.");
        RU.put("GRID","СЕТКА");
        RU.put("DEL","УДАЛ.");
        RU.put("UNDO","ОТМ.");
        RU.put("REDO","ПОВТ.");
        RU.put("SAVE","СОХР.");
        RU.put("LOAD","ЗАГР.");
        RU.put("CLEAR","ОЧИСТ.");
        RU.put("Apply","Применить");
        RU.put("Cancel","Отмена");
        RU.put("Close","Закрыть");
        RU.put("OK","ОК");
        RU.put("Copy","Копировать");
        RU.put("Save","Сохранить");
        RU.put("Load","Загрузить");
        RU.put("Clear","Очистить");
        RU.put("Select","Выбрать");
        RU.put("Start","Начать");
        RU.put("Confirm","Подтвердить");
        RU.put("Continue","Продолжить");
        RU.put("Toggle","Переключить");
        RU.put("Remove","Удалить");
        RU.put("Host","Создать");
        RU.put("Join","Войти");
        RU.put("Defaults","По умолчанию");
        RU.put("Challenges","Испытания");
        RU.put("Shared editor","Совместный редактор");
        RU.put("Local room administration","Управление комнатой");
        RU.put("Lock admission","Закрыть вход");
        RU.put("Unlock admission","Открыть вход");
        RU.put("Remove player","Удалить игрока");
        RU.put("Server scoreboard","Таблица результатов");
        RU.put("Construction diagnostics","Диагностика конструкции");
        RU.put("Standard test surface","Покрытие стандартного испытания");
        RU.put("Test surface","Покрытие испытания");
        RU.put("Horizontal path (m)","Горизонтальный путь (м)");
        RU.put("Mean acceleration-phase speed change (m/s2)","Среднее изменение скорости при разгоне (м/с²)");
        RU.put("Brake entry speed (km/h)","Скорость начала торможения (км/ч)");
        RU.put("Brake exit speed (km/h)","Скорость конца торможения (км/ч)");
        RU.put("One-second brake path (m)","Путь за секунду торможения (м)");
        RU.put("Peak turn tilt (deg)","Макс. наклон при повороте (град.)");
        RU.put("Motion metrics unavailable in older test record","Динамические показатели отсутствуют в старой записи");
        RU.put("Standard test","Стандартное испытание");
        RU.put("Standard draft test","Стандартное испытание чертежа");
        RU.put("Free drive","Свободный заезд");
        RU.put("Standard drive v1 complete","Стандартный заезд v1 завершён");
        RU.put("Standard drive v1 incomplete","Стандартный заезд v1 не завершён");
        RU.put("Standard drive controls are automatic","Управление стандартным заездом автоматическое");
        RU.put("Requested electrical energy (game units)","Запрошенная электроэнергия (игровые единицы)");
        RU.put("Delivered electrical energy (game units)","Полученная электроэнергия (игровые единицы)");
        RU.put("Draft test history","История испытаний");
        RU.put("Tests for this saved design","Испытания сохранённого чертежа");
        RU.put("First to second (delta = second minus first)","Первое → второе (разница = второе минус первое)");
        RU.put("Archive completed test","Архивировать завершённое испытание");
        RU.put("Draft test archived","Испытание сохранено в истории");
        RU.put("Draft test archive unavailable","Архивирование недоступно: завершите заезд на текущей конструкции");
        RU.put("Test archive failed. Existing history retained.","Не удалось сохранить испытание. Существующая история сохранена.");
        RU.put("Current construction only","Только текущая конструкция");
        RU.put("All test results","Все испытания");
        RU.put("No matching test results","Нет подходящих результатов");
        RU.put("Compare test results","Сравнить испытания");
        RU.put("Delete this test result?","Удалить результат испытания?");
        RU.put("No other test results","Нет других результатов");
        RU.put("Same construction","Одна и та же конструкция");
        RU.put("Different constructions","Разные конструкции");
        RU.put("Test current draft","Испытать текущий чертёж");
        RU.put("View draft test result","Результат испытания чертежа");
        RU.put("Draft test drive","Испытание чертежа");
        RU.put("Draft test result","Результат испытания");
        RU.put("Warning","Предупреждение");
        RU.put("Current draft differs from tested construction","Текущий чертёж отличается от испытанной конструкции");
        RU.put("No draft test result","Нет результата испытания");
        RU.put("Draft test result unavailable","Результат испытания недоступен");
        RU.put("Simulation time (s)","Время симуляции (с)");
        RU.put("Physics ticks","Такты физики");
        RU.put("Peak longitudinal speed (km/h)","Макс. продольная скорость (км/ч)");
        RU.put("Peak normalized heat","Макс. нормированная температура");
        RU.put("Remaining integrity (%)","Оставшаяся целостность (%)");
        RU.put("Cab operational","Кабина работоспособна");
        RU.put("Free-drive test, not a standardized performance benchmark","Свободное испытание, не стандартизированный тест производительности");
        RU.put("Drive a disposable copy on the test yard. Your construction and selected map stay unchanged. Return to Garage to view the result or save.","Испытайте копию машины на полигоне. Чертёж и выбранная карта останутся неизменными. Вернитесь в гараж для просмотра результата или сохранения.");
        RU.put("Compare with current draft","Сравнить с текущим чертежом");
        RU.put("Save current as variant","Сохранить текущий как вариант");
        RU.put("Saved reference","Сохранённый эталон");
        RU.put("Saved to current (delta = current minus saved)","Сохранённый → текущий (разница = текущий минус сохранённый)");
        RU.put("Nominal drive force (N)","Номинальная сила тяги (Н)");
        RU.put("Driven wheels","Ведущие колёса");
        RU.put("Static support margin (m)","Статический запас опоры (м)");
        RU.put("Open the private vehicle editor without pending previews","Откройте личный конструктор без незавершённых предпросмотров");
        RU.put("Compact four-wheel car","Компактный четырёхколёсный автомобиль");
        RU.put("Off-road rover","Вездеход на внедорожных колёсах");
        RU.put("Cooled electric rover","Электромобиль с охлаждением");
        RU.put("Eight-wheel heavy hauler","Тяжёлый восьмиколёсный тягач");
        RU.put("All templates","Все шаблоны");
        RU.put("Road and off-road","Дорога и бездорожье");
        RU.put("Freight and recovery","Грузы и эвакуация");
        RU.put("Template category","Категория шаблона");
        RU.put("Search templates","Поиск шаблонов");
        RU.put("Matching templates","Найдено шаблонов");
        RU.put("Toggle engineering overlay","Включить / выключить инженерную схему");
        RU.put("Engineering overlay ON","Инженерная схема включена");
        RU.put("Engineering overlay OFF","Инженерная схема выключена");
        RU.put("Invalid engineering overlay command","Недопустимая команда инженерной схемы");
        RU.put("Confirm or cancel placement first","Сначала подтвердите или отмените размещение");
        RU.put("Diagram above vehicle: yellow cross = projected center of mass; cyan outline = support; red outline = center outside support; side bars = estimated axle load (1 m = total mass). Hidden during edit previews.","Схема над машиной: жёлтый крест — проекция центра масс; голубой контур — опора; красный контур — центр масс вне опоры; боковые полосы — оценка нагрузки по осям (1 м = масса машины). Схема скрывается во время предпросмотра изменений.");
        RU.put("Static axle estimate","Статическая оценка нагрузки по осям");
        RU.put("Level plane, linear springs, all wheels loaded","Ровная плоскость, линейные пружины, все колёса нагружены");
        RU.put("Unavailable for this geometry","Недоступна для данной геометрии");
        RU.put("Axle Z (m) / load (kg equivalent)","Ось Z (м) / нагрузка (экв. кг)");
        RU.put("Heat-generating modules","Нагревающиеся модули");
        RU.put("Powered radiators","Активные радиаторы");
        RU.put("Nominal radiator energy draw","Номинальное энергопотребление радиаторов");
        RU.put("Heat modules without same-body radiator","Нагревающиеся модули без радиатора в своей физической группе");
        RU.put("Cooling note","Примечание об охлаждении");
        RU.put("Presence does not guarantee power or cooling capacity","Наличие радиатора не гарантирует питание или достаточное охлаждение");
        RU.put("Requires an admitted vehicle","Требуется допущенная к испытаниям машина");
        RU.put("Admission","Допуск к испытанию");
        RU.put("Beams/nodes/flex","Балки/узлы/гибкие связи");
        RU.put("Mass","Масса");
        RU.put("Center of mass","Центр масс");
        RU.put("Bounds (m)","Габариты (м)");
        RU.put("Wheels / driven / steer","Колёса / ведущие / управляемые");
        RU.put("Nominal drive force","Номинальная сила тяги");
        RU.put("Storage","Запас энергии");
        RU.put("Generation","Генерация");
        RU.put("Nominal track / wheelbase","Номинальная колея / база");
        RU.put("Static support margin","Статический запас устойчивости");
        RU.put("Beam cost","Стоимость балок");
        RU.put("Driveable","Допущено к движению");
        RU.put("Physical groups","Физические группы");
        RU.put("Nominal drive force per mass (N/kg)","Номинальная тяга на единицу массы (Н/кг)");
        RU.put("Support warning","Опора");
        RU.put("Center outside support polygon","Центр масс вне опорного контура");
        RU.put("Center within support polygon","Центр масс внутри опорного контура");
        RU.put("Support polygon unavailable","Опорный контур недоступен");
        RU.put("Note","Примечание");
        RU.put("Static estimates, not measured road performance","Статические оценки, не измеренные ходовые характеристики");
        RU.put("Use template","Использовать шаблон");
        RU.put("yes","да");
        RU.put("no","нет");
        RU.put("N/A","Н/Д");
        RU.put("Browse parts","Каталог деталей");
        RU.put("All parts","Все детали");
        RU.put("Favorites","Избранное");
        RU.put("Structure and cab","Каркас и кабина");
        RU.put("Drive and wheels","Привод и колёса");
        RU.put("Mechanisms and freight","Механизмы и груз");
        RU.put("Power and electricity","Энергия и электрика");
        RU.put("Sensors and logic","Датчики и логика");
        RU.put("Combat and armor","Бой и броня");
        RU.put("Search parts","Поиск деталей");
        RU.put("Tap to place; hold to toggle favorite","Нажмите для установки; удерживайте для избранного");
        RU.put("Rotate selection","Повернуть выделенное");
        RU.put("Select entire design","Выделить всю конструкцию");
        RU.put("Clear selection","Снять выделение");
        RU.put("Rotation axis","Ось вращения");
        RU.put("Rotation angle","Угол поворота");
        RU.put("Pivot (grid coordinates)","Центр вращения (координаты сетки)");
        RU.put("Invalid group rotation","Недопустимый поворот группы");
        RU.put("Toggle precision placement","Переключить точную установку");
        RU.put("Place at coordinates","Установить по координатам");
        RU.put("PLACE","УСТ.");
        RU.put("CANCEL","ОТМ.");
        RU.put("Preview ready; choose PLACE","Предпросмотр готов; нажмите УСТ.");
        RU.put("Precision placement ON","Точная установка включена");
        RU.put("Precision placement OFF","Точная установка выключена");
        RU.put("Placement preview cleared","Предпросмотр отменён");
        RU.put("No placement preview","Нет предпросмотра установки");
        RU.put("Choose a part first","Сначала выберите деталь");
        RU.put("Invalid placement coordinates","Недопустимые координаты установки");
        RU.put("Select element by ID","Выбрать элемент по ID");
        RU.put("Edit selected position","Изменить положение элемента");
        RU.put("Check construction","Проверить конструкцию");
        RU.put("No elements to select","Нет элементов для выбора");
        RU.put("Select one part or free node","Выберите одну деталь или свободный узел");
        RU.put("Face port","Порт крепления");
        RU.put("Free node","Свободный узел");
        RU.put("Quarter-grid units","Единицы ¼ клетки");
        RU.put("Grid coordinates","Координаты сетки");
        RU.put("Move the part owning this port","Переместите деталь, которой принадлежит порт");
        RU.put("Selection changed; reopen position","Выделение изменилось; откройте настройки заново");
        RU.put("Invalid element position","Недопустимое положение элемента");
        RU.put("Exactly one cab required","Требуется ровно одна кабина");
        RU.put("Wheel must connect to exactly one physical group","Колесо должно крепиться к одной физической группе");
        RU.put("Cab group requires drive power and wheels","Группе кабины нужны двигатель и ведущие колёса");
        RU.put("Trailer drive configuration invalid","Недопустимый привод прицепа");
        RU.put("Trailer requires wheels","Прицепу нужны колёса");
        RU.put("Mechanism group wheel configuration invalid","Недопустимые колёса группы механизма");
        RU.put("Joint bypassed by rigid connection","Шарнир заблокирован жёсткой связью");
        RU.put("Too many articulated groups","Слишком много подвижных групп");
        RU.put("Disconnected construction or joint cycle","Разорванная конструкция или цикл шарниров");
        RU.put("Actuator faces the wrong group","Привод направлен к неверной группе");
        RU.put("Vehicle initialization failed","Не удалось создать физическую машину");
        RU.put("steering_mode","Тип руления (axle / differential)");
        RU.put("Wheel diagnostics","Диагностика колёс");
        RU.put("Physical group","Физическая группа");
        RU.put("Axle load","Нагрузка на ось");
        RU.put("Left / right / center","Слева / справа / по центру");
        RU.put("Grounded wheels","Колёса в контакте");
        RU.put("At suspension limit","Подвеска на упоре");
        RU.put("Grip limited","На пределе сцепления");
        RU.put("Local vehicle required","Требуется локальная машина");
        RU.put("No wheels available","Нет доступных колёс");
        RU.put("Shared editor socket initialization failed","Не удалось инициализировать сокеты общего редактора");
        RU.put("Shared editor TLS initialization failed","Не удалось инициализировать TLS общего редактора");
        RU.put("Shared editor TCP connection failed","Не удалось установить TCP-соединение с общим редактором");
        RU.put("Shared editor handshake setup failed","Не удалось подготовить рукопожатие общего редактора");
        RU.put("tire_model","Модель шин (force / rotational)");
        RU.put("Individual wheels","Отдельные колёса");
        RU.put("Wheel","Колесо");
        RU.put("rpm","об/мин");
        RU.put("Airborne","В воздухе");
        RU.put("Requested drive","Запрошенная тяга");
        RU.put("Slip speed","Скорость проскальзывания");
        RU.put("Wheel load","Нагрузка на колесо");
        RU.put("Dynamic support","Динамическая опора");
        RU.put("Side contact depth","Глубина бокового контакта");
        RU.put("Side contact load","Нагрузка бокового контакта");
        RU.put("Longitudinal contact force","Продольная сила контакта");
        RU.put("Grip utilization","Использование сцепления");
        RU.put("Placement settings","Настройки размещения");
        RU.put("Spatial orientation","Пространственная ориентация");
        RU.put("Placement layer","Слой размещения");
        RU.put("Invalid placement settings","Недопустимые настройки размещения");
        RU.put("JSON copied","JSON скопирован");
        RU.put("Map editor — choose tool","Редактор карты — выберите инструмент");
        RU.put("Select or choose a tool","Выберите объект или инструмент");
        RU.put("None","Нет");
        RU.put("Input A","Вход A");
        RU.put("Input B","Вход B");
        RU.put("Output","Выход");
        RU.put("Threshold (0–1)","Порог (0–1)");
        RU.put("Logic signals","Логические сигналы");
        RU.put("0 (off)","0 (выкл.)");
        RU.put("1 (on)","1 (вкл.)");
        RU.put("Toggle mirrored placement","Зеркальное размещение");
        RU.put("Toggle group selection","Групповое выделение");
        RU.put("Move selection","Переместить выделенное");
        RU.put("Copy selection","Копировать выделенное");
        RU.put("Delete selection","Удалить выделенное");
        RU.put("Construction tools","Инструменты конструктора");
        RU.put("Copy group","Копировать группу");
        RU.put("Move group","Переместить группу");
        RU.put("Drive and park","Движение и парковка");
        RU.put("Reverse and return","Задний ход и возвращение");
        RU.put("Steer around obstacles","Маневрирование между препятствиями");
        RU.put("Local achievements","Локальные достижения");
        RU.put("Recognition only. No gameplay or multiplayer advantage. Map achievements follow current saved map records.","Только награды за прогресс, без игровых и сетевых преимуществ. Достижения по картам учитывают текущие сохранённые рекорды.");
        RU.put("First contract","Первый контракт");
        RU.put("Versatile engineer","Универсальный инженер");
        RU.put("Course explorer","Исследователь трасс");
        RU.put("Gold collector","Коллекционер золота");
        RU.put("Training graduate","Выпускник обучения");
        RU.put("Experienced engineer","Опытный инженер");
        RU.put("Precision engineering","Точная инженерия");
        RU.put("Mixed-grip freight","Перевозка по смешанным покрытиям");
        RU.put("Protected target course","Полигон с укрытиями");
        RU.put("Recommended lesson","Рекомендуемый урок");
        RU.put("All interactive lessons completed","Все интерактивные уроки пройдены");
        RU.put("Reverse through the two rear markers, stop in the far bay, then drive back and park at the start.","Проедьте задним ходом через две задние отметки, остановитесь в дальней зоне, затем вернитесь к старту и припаркуйтесь.");
        RU.put("Drive around alternating barriers through the left and right markers, then park at the end.","Объезжайте препятствия через левую и правую отметки, затем припаркуйтесь на финише.");
        RU.put("LESSON 1/3: Reverse slowly toward the first marker.","УРОК 1/3: медленно двигайтесь задним ходом к первой отметке.");
        RU.put("LESSON 2/3: Reverse into the far bay and hold BRAKE for one second.","УРОК 2/3: въедьте задним ходом в дальнюю зону и удерживайте тормоз одну секунду.");
        RU.put("LESSON 3/3: Drive back to the start and stop for one second.","УРОК 3/3: вернитесь к старту и остановитесь на одну секунду.");
        RU.put("LESSON 1/3: Steer around the first barrier toward the left marker.","УРОК 1/3: объедьте первое препятствие к левой отметке.");
        RU.put("LESSON 2/3: Cross to the right marker without hitting the barrier.","УРОК 2/3: доберитесь до правой отметки, не задев препятствие.");
        RU.put("LESSON 3/3: Straighten the vehicle and park at the final marker.","УРОК 3/3: выровняйте машину и припаркуйтесь у конечной отметки.");
        RU.put("Attach and deliver cargo","Захват и доставка груза");
        RU.put("Target practice","Стрельба по мишеням");
        RU.put("Drive through the first goal, then park in the second. Use DRIVE, LEFT/RIGHT and BRAKE.","Проедьте через первую цель, затем припаркуйтесь во второй. Используйте ГАЗ, ВЛЕВО/ВПРАВО и ТОРМОЗ.");
        RU.put("Reverse toward the crate. Use TOOLS to attach the winch, tow it to the goal, then stop and release.","Подъедьте задним ходом к ящику. Через ОБОР. закрепите лебёдку, доставьте груз, остановитесь и освободите его.");
        RU.put("Use PULSE group 1 and align the vehicle with the center target. Complete the objective.","Выберите группу 1 и направьте машину на центральную мишень. Используйте ИМПУЛЬС и выполните цель.");
        RU.put("Interactive lessons","Интерактивные уроки");
        RU.put("Local career — personal records","Карьера — личные результаты");
        RU.put("Bridge precision","Точность на мосту");
        RU.put("Crane integrity","Сохранность крана");
        RU.put("Target endurance","Выносливость на полигоне");
        RU.put("Optional career challenges","Дополнительные карьерные испытания");
        RU.put("Select challenge map? Your vehicle draft is kept. Ordinary maps and parts remain available.","Выбрать карту испытания? Чертёж сохранится. Обычные карты и детали останутся доступны.");
        RU.put("Remove player without reconnect reservation?","Удалить игрока без резервирования места для повторного входа?");
        RU.put("Group 1","Группа 1");
        RU.put("Group 2","Группа 2");
        RU.put("Group 3","Группа 3");
        RU.put("Group 4","Группа 4");
        RU.put("Reload selected group","Перезарядить выбранную группу");
        RU.put("Toggle direction guide","Переключить указатель направления");
        RU.put("Service vehicle","Обслужить машину");
        RU.put("Record / show match","Записать / показать результат");
        RU.put("LAN ready / rematch","LAN: готовность / реванш");
        RU.put("LAN cancel ready","LAN: отменить готовность");
        RU.put("LAN scoreboard","LAN: таблица результатов");
        RU.put("LAN match history","LAN: история матчей");
        RU.put("LAN room administration","LAN: управление комнатой");
        RU.put("Record mission result","Записать результат миссии");
        RU.put("Record training result","Записать результат тренировки");
        RU.put("Record lesson completion","Отметить прохождение урока");
        RU.put("Pulse controls","Управление импульсами");
        RU.put("Custom vehicle","Своя машина");
        RU.put("Tow truck","Тягач");
        RU.put("Cargo carrier","Грузовик");
        RU.put("Follow selected","Следовать за выбранной");
        RU.put("Hold other vehicles","Остановить другие машины");
        RU.put("Convoy","Колонна");
        RU.put("Vehicle equipment","Оборудование машины");
        RU.put("Activate group","Активировать группу");
        RU.put("Reload group","Перезарядить группу");
        RU.put("Aim left","Прицел влево");
        RU.put("Aim right","Прицел вправо");
        RU.put("Center aim","Центрировать прицел");
        RU.put("Close on cargo","Захватить груз");
        RU.put("Release cargo","Освободить груз");
        RU.put("Minimum","Минимум");
        RU.put("Middle","Середина");
        RU.put("Maximum","Максимум");
        RU.put("Hold position","Удерживать положение");
        RU.put("Free length (m)","Свободная длина (м)");
        RU.put("Stiffness (N/m)","Жёсткость (Н/м)");
        RU.put("Damping (N s/m)","Демпфирование (Н·с/м)");
        RU.put("Maximum force (N)","Макс. усилие (Н)");
        RU.put("Break force (N)","Усилие разрыва (Н)");
        RU.put("Steel","Сталь");
        RU.put("Aluminium","Алюминий");
        RU.put("Composite","Композит");
        RU.put("Light","Лёгкий");
        RU.put("Standard","Стандартный");
        RU.put("Heavy","Тяжёлый");
        RU.put("Beam profile","Профиль балки");
        RU.put("Time limit (seconds; 0 unlimited)","Лимит времени (сек.; 0 — без лимита)");
        RU.put("Max blocks + beams (0 unlimited)","Макс. блоков и балок (0 — без лимита)");
        RU.put("Max mass (kg; 0 unlimited)","Макс. масса (кг; 0 — без лимита)");
        RU.put("Contract rules","Правила контракта");
        RU.put("Save map","Сохранить карту");
        RU.put("Load map","Загрузить карту");
        RU.put("Replace this local map slot?","Перезаписать этот слот карты?");
        RU.put("Replace current map with this slot? Undo is available.","Заменить текущую карту выбранной? Доступна отмена.");
        RU.put("TCP port (1024–65535)","Порт TCP (1024–65535)");
        RU.put("Use selected / imported map","Использовать выбранную / импортированную карту");
        RU.put("Advertise room on local network","Показывать комнату в локальной сети");
        RU.put("Generate and copy private invitation key","Создать и скопировать закрытый ключ приглашения");
        RU.put("Maximum players including host (1–8)","Максимум игроков вместе с хостом (1–8)");
        RU.put("Host LAN cargo co-op","Создать совместную грузовую миссию LAN");
        RU.put("Host LAN match","Создать матч LAN");
        RU.put("Host LAN driving session","Создать поездку LAN");
        RU.put("Join LAN session","Войти в комнату LAN");
        RU.put("Find LAN rooms","Поиск комнат LAN");
        RU.put("Searching local IPv4 network…","Поиск в локальной сети IPv4…");
        RU.put("LAN rooms","Комнаты LAN");
        RU.put("Direct IP","Прямой IP");
        RU.put("Discovered LAN rooms (unverified)","Найденные комнаты LAN (не проверены)");
        RU.put("Room code","Код комнаты");
        RU.put("Demo sandbox","Демонстрационная песочница");
        RU.put("Official bridge proving ground","Официальный мостовой полигон");
        RU.put("Edit selected map","Редактировать выбранную карту");
        RU.put("Return to vehicle editor","Вернуться к конструктору");
        RU.put("New flat map","Новая ровная карта");
        RU.put("Import map JSON","Импорт карты JSON");
        RU.put("Export map JSON","Экспорт карты JSON");
        RU.put("Import blueprint JSON","Импорт чертежа JSON");
        RU.put("Export blueprint JSON","Экспорт чертежа JSON");
        RU.put("Cargo delivery yard","Грузовой полигон");
        RU.put("Crane loading yard","Крановый полигон");
        RU.put("Moving platform yard","Полигон подвижных платформ");
        RU.put("Physics stress yard","Нагрузочный полигон");
        RU.put("Pulse training yard","Импульсный тир");
        RU.put("Arcade duel","Аркадная дуэль");
        RU.put("Team match 2 vs 2","Командный матч 2 на 2");
        RU.put("Free for all","Каждый за себя");
        RU.put("Zone capture 2 vs 2","Захват зон 2 на 2");
        String[] zoneNames={"Center","West","East"},zoneRu={"Центр","Запад","Восток"};
        String[] zoneStates={"empty","team 1","team 2","contested"},stateRu={"свободна","команда 1","команда 2","оспаривается"};
        for(int z=0;z<zoneNames.length;z++)for(int state=0;state<zoneStates.length;state++)
            RU.put(zoneNames[z]+": "+zoneStates[state],zoneRu[z]+": "+stateRu[state]);
        RU.put("1 minute","1 минута");
        RU.put("3 minutes","3 минуты");
        RU.put("5 minutes","5 минут");
        RU.put("Invalid match duration","Недопустимая длительность матча");
        RU.put("Service duel","Дуэль с обслуживанием");
        RU.put("Resource duel","Ресурсная дуэль");
        RU.put("AI race records","Рекорды гонок против ИИ");
        RU.put("Race result","Результат гонки");
        RU.put("Your checkpoints","Ваши контрольные точки");
        RU.put("Rival checkpoints","Контрольные точки соперника");
        RU.put("Your finish time","Ваше время финиша");
        RU.put("Rival finish time","Время финиша соперника");
        RU.put("Sprint race vs AI","Спринт против ИИ");
        RU.put("Mixed-surface race vs AI","Гонка по смешанному покрытию против ИИ");
        RU.put("Circuit race vs AI","Кольцевая гонка против ИИ");
        RU.put("Sandbox","Песочница");
        RU.put("Temporary world objects","Временные объекты мира");
        RU.put("Place crate","Поставить ящик");
        RU.put("Place barrel","Поставить бочку");
        RU.put("Place container","Поставить контейнер");
        RU.put("Place plank","Положить доску");
        RU.put("Place fixed platform","Поставить неподвижную платформу");
        RU.put("Remove last temporary object","Удалить последний временный объект");
        RU.put("Sandbox tools unavailable in this mode","Инструменты песочницы недоступны в этом режиме");
        RU.put("Invalid sandbox command","Некорректная команда песочницы");
        RU.put("No temporary objects","Нет временных объектов");
        RU.put("Release attached object before removal","Отсоедините объект перед удалением");
        RU.put("Temporary object removed","Временный объект удалён");
        RU.put("Invalid sandbox object","Некорректный объект песочницы");
        RU.put("Sandbox object limit reached","Достигнут лимит объектов песочницы");
        RU.put("Stop vehicle before placing objects","Остановите машину перед размещением объектов");
        RU.put("Placement blocked; move vehicle","Место занято — переместите машину");
        RU.put("Sandbox placement failed","Не удалось разместить объект");
        RU.put("Temporary object placed","Временный объект размещён");
        RU.put("Place short bridge (8 m)","Построить короткий мост (8 м)");
        RU.put("Place long bridge (12 m)","Построить длинный мост (12 м)");
        RU.put("Bridge needs clear level banks","Для моста нужны свободные берега одинаковой высоты");
        RU.put("Save sandbox layout as map","Сохранить окружение как карту");
        RU.put("Copy sandbox layout JSON","Копировать JSON окружения");
        RU.put("Save original placements, not live physics. Custom maps are preserved; default demo props are excluded.","Сохраняется исходная расстановка, а не текущее состояние физики. Пользовательская карта сохраняется; демонстрационные объекты стандартной карты не включаются.");
        RU.put("Sandbox map export failed","Не удалось экспортировать карту песочницы");
        RU.put("Room layout","Окружение комнаты");
        RU.put("Save room layout as map","Сохранить окружение комнаты как карту");
        RU.put("Copy room layout JSON","Копировать JSON окружения комнаты");
        RU.put("Save the original room layout only, without vehicles, live physics, players or invitations.","Сохранить только исходное окружение комнаты, без машин, текущей физики, игроков и приглашений.");
        RU.put("Connect to a sandbox room first","Сначала подключитесь к комнате песочницы");
        RU.put("Only free-play room layouts can be saved","Можно сохранять только окружение комнат свободной игры");
        RU.put("Host world objects","Объекты мира (хост)");
        RU.put("Guest world objects","Размещение объектов (гость)");
        RU.put("Allow guest building","Разрешить строительство гостям");
        RU.put("Disable guest building","Запретить строительство гостям");
        RU.put("Allow all connected and future guests to place temporary world objects? Only the host can remove them.","Разрешить текущим и будущим гостям размещать временные объекты? Удалять их сможет только хост.");
        RU.put("Guest building allowed","Строительство гостям разрешено");
        RU.put("Guest building disabled","Строительство гостям запрещено");
        RU.put("Allow player building","Разрешить строительство игроку");
        RU.put("Disable player building","Запретить строительство игроку");
        RU.put("Player building allowed","Строительство игроку разрешено");
        RU.put("Player building disabled","Строительство игроку запрещено");
        RU.put("Player build permission unavailable","Изменение прав игрока недоступно");
        RU.put("Build request queued; refresh room status","Запрос отправлен; обновите состояние комнаты");
        RU.put("Build request unavailable","Запрос строительства недоступен");
        RU.put("Build request pending","Запрос строительства ожидает ответа");
        RU.put("Build request accepted","Запрос строительства принят");
        RU.put("Build request refused","Запрос строительства отклонён");
        RU.put("Only the connected room host can build","Строить может только подключённый хост комнаты");
        RU.put("Save constructed room layout","Сохранить построенное окружение комнаты");
        RU.put("Copy constructed room JSON","Копировать JSON построенного окружения");
        RU.put("Synchronize constructed room layout","Синхронизировать построенное окружение");
        RU.put("Constructed room layout synchronized","Построенное окружение синхронизировано");
        RU.put("Room layout request pending","Ожидается ответ на запрос окружения");
        RU.put("Room layout requested; retry after synchronization","Окружение запрошено; повторите после синхронизации");
        RU.put("Room layout unavailable; retry shortly","Окружение недоступно; повторите немного позже");
        RU.put("Save original map and current retained construction placements, not live physics or players.","Сохранить исходную карту и оставшиеся размещённые конструкции, без текущего состояния физики и игроков.");
        RU.put("Place longitudinal platform","Поставить продольную платформу");
        RU.put("Place transverse platform","Поставить поперечную платформу");
        RU.put("Place lift platform","Поставить подъёмную платформу");
        RU.put("Moving platform needs a level clear path","Для подвижной платформы нужна ровная свободная траектория");
        RU.put("Clear unattached temporary objects","Убрать свободные временные объекты");
        RU.put("Placement direction","Направление размещения");
        RU.put("Ahead of vehicle","Перед машиной");
        RU.put("Behind vehicle","За машиной");
        RU.put("Left of vehicle","Слева от машины");
        RU.put("Right of vehicle","Справа от машины");
        RU.put("Original map objects and attached objects will remain.","Исходные объекты карты и прикреплённые объекты останутся.");
        RU.put("Temporary objects cleared","Временные объекты убраны");
        RU.put("Attached temporary objects retained","Прикреплённые временные объекты сохранены");
        RU.put("Invalid placement direction","Некорректное направление размещения");
        RU.put("Front left","Спереди слева");
        RU.put("Front right","Спереди справа");
        RU.put("Back left","Сзади слева");
        RU.put("Back right","Сзади справа");
        RU.put("Placement distance (m)","Расстояние размещения (м)");
        RU.put("Rotation relative to vehicle","Поворот относительно машины");
        RU.put("Invalid placement distance or rotation","Некорректное расстояние или поворот");
        RU.put("Your laps","Ваши круги");
        RU.put("Rival laps","Круги соперника");
        RU.put("Slalom race vs AI","Слалом против ИИ");
        RU.put("Equipment disabled in racing","Боевое оборудование отключено в гонках");
        RU.put("Stop on your service pad away from opponents","Остановитесь на своей сервисной площадке вдали от соперников");
        RU.put("Resource service completed","Обслуживание выполнено");
        RU.put("No repair or reserve refill needed","Ремонт и пополнение запаса не требуются");
        RU.put("Save map slot","Сохранить карту в слот");
        RU.put("Load map slot","Загрузить карту из слота");
        RU.put("Peaceful convoy","Мирная колонна");
        RU.put("Host LAN","Создать LAN");
        RU.put("Join LAN","Войти в LAN");
        RU.put("Host LAN duel","Создать дуэль LAN");
        RU.put("Host LAN teams 2x2","Создать командный матч LAN");
        RU.put("Host LAN service duel","Создать сервисную дуэль LAN");
        RU.put("Host LAN sprint race","Создать спринт LAN");
        RU.put("Host LAN capture 2x2","Создать захват зон LAN");
        RU.put("Host LAN slalom race","Создать слалом LAN");
        RU.put("Mixed-surface contract","Контракт: смешанные покрытия");
        RU.put("Precision parking contract","Контракт: точная парковка");
        RU.put("Uneven ridge crossing","Преодоление неровного гребня");
        RU.put("Switchback obstacle yard","Полигон: препятствия и развороты");
        RU.put("Two-cargo delivery contract","Контракт: два груза");
        RU.put("Maps and exchange","Карты и обмен");
        RU.put("Crate","Ящик");
        RU.put("Barrel","Бочка");
        RU.put("Static platform","Неподвижная платформа");
        RU.put("Suspended bridge (two taps)","Подвесной мост (два касания)");
        RU.put("Checkpoint","Контрольная точка");
        RU.put("Vehicle spawn","Точка появления машины");
        RU.put("Raise terrain","Поднять рельеф");
        RU.put("Lower terrain","Опустить рельеф");
        RU.put("Moving lift","Подъёмник");
        RU.put("Moving shuttle","Подвижная платформа");
        RU.put("Training target","Учебная мишень");
        RU.put("Map tools","Инструменты карты");
        RU.put("Node / face port","Узел / порт грани");
        RU.put("Beam","Балка");
        RU.put("Spring","Пружина");
        RU.put("Rope","Верёвка");
        RU.put("Damper","Амортизатор");
        RU.put("Construction tool","Инструмент конструктора");
        RU.put("Host shared draft","Создать общий чертёж");
        RU.put("Join shared draft","Войти в общий чертёж");
        RU.put("Room status / revision","Состояние / ревизия комнаты");
        RU.put("Publish local edits","Опубликовать местные изменения");
        RU.put("Pull latest (replace workspace)","Получить последнюю версию (заменить черновик)");
        RU.put("Leave and keep local draft","Выйти и сохранить местный чертёж");
        RU.put("Leave and restore original draft","Выйти и восстановить исходный чертёж");
        RU.put("Merge independent edits","Объединить независимые изменения");
        RU.put("Host: undo published revision","Хост: отменить опубликованную ревизию");
        RU.put("Host: redo published revision","Хост: повторить опубликованную ревизию");
        RU.put("Toggle automatic sync","Переключить автосинхронизацию");
        RU.put("Host: save room checkpoint","Хост: сохранить комнату");
        RU.put("Host: restore saved room","Хост: восстановить комнату");
        RU.put("Host: toggle automatic checkpoint","Хост: переключить автосохранение");
        RU.put("Host: restore automatic checkpoint","Хост: восстановить автосохранение");
        RU.put("Shared vehicle editor","Совместный конструктор");
        RU.put("Generate and copy invitation","Создать и скопировать приглашение");
        RU.put("Restore checkpoint as new room","Восстановить сохранение в новой комнате");
        RU.put("Host shared editor","Создать общий редактор");
        RU.put("Join shared editor","Войти в общий редактор");
        RU.put("Six-wheel rover","Шестиколёсный вездеход");
        RU.put("Mobile lifting crane","Мобильный кран");
        RU.put("Pulse rover","Импульсный вездеход");
        RU.put("Orb rover","Вездеход с энергошарами");
        RU.put("Save to slot","Сохранить в слот");
        RU.put("Load from slot","Загрузить из слота");
        RU.put("Vehicle library","Библиотека машин");
        RU.put("Save blueprint","Сохранить чертёж");
        RU.put("Load blueprint","Загрузить чертёж");
        RU.put("Unlimited","Без лимита");
        RU.put("FPS limit","Лимит FPS");
        RU.put("Request VSync","Запросить VSync");
        RU.put("Extended diagnostics","Расширенная диагностика");
        RU.put("Detailed coil springs","Детальные витые пружины");
        RU.put("Game sound","Игровой звук");
        RU.put("Sound volume","Громкость звука");
        RU.put("Graphics, sound and diagnostics","Графика, звук и диагностика");
        RU.put("Initializing native scene","Загрузка нативной сцены");
        RU.put("Clear construction? Undo is available.","Очистить конструкцию? Доступна отмена.");
        RU.put("Report copied and saved","Отчёт скопирован и сохранён");
        RU.put("Report save failed","Не удалось сохранить отчёт");
        RU.put("A temporary training vehicle is supplied. Your draft and selected map are kept. Record completion in GROUP after success.","Будет предоставлена временная учебная машина. Чертёж и выбранная карта сохранятся. После успеха отметьте прохождение в меню ГРУППА.");
        RU.put("Language","Язык");
        RU.put("System language","Язык системы");
        RU.put("English","English");
        RU.put("Русский","Русский");
    }
    static {
        RU.put("Block","Блок");
        RU.put("Cab","Кабина");
        RU.put("Motor","Двигатель");
        RU.put("Drive wheel","Ведущее колесо");
        RU.put("Steer wheel","Управляемое колесо");
        RU.put("Free wheel","Свободное колесо");
        RU.put("Armor","Броня");
        RU.put("Pulse","Импульс");
        RU.put("Cargo","Груз");
        RU.put("Coupler","Сцепка");
        RU.put("Beam 2","Балка 2");
        RU.put("Beam 3","Балка 3");
        RU.put("Platform","Платформа");
        RU.put("Pillar","Стойка");
        RU.put("Long armor","Длинная броня");
        RU.put("Trailer hitch","Прицепное устройство");
        RU.put("Rapid","Скорострельный импульс");
        RU.put("Heavy pulse","Тяжёлый импульс");
        RU.put("Turret","Турель");
        RU.put("Battery","Аккумулятор");
        RU.put("Generator","Генератор");
        RU.put("Wire","Провод");
        RU.put("Switch","Переключатель");
        RU.put("Electric motor","Электродвигатель");
        RU.put("Lamp","Лампа");
        RU.put("Servo","Сервопривод");
        RU.put("Piston","Поршень");
        RU.put("Actuator head","Головка привода");
        RU.put("Gripper","Захват");
        RU.put("Winch","Лебёдка");
        RU.put("Distance sensor","Датчик расстояния");
        RU.put("Speed sensor","Датчик скорости");
        RU.put("Tilt sensor","Датчик наклона");
        RU.put("Position sensor","Датчик положения");
        RU.put("AND gate","Элемент И");
        RU.put("OR gate","Элемент ИЛИ");
        RU.put("NOT gate","Элемент НЕ");
        RU.put("Comparator","Компаратор");
        RU.put("Timer","Таймер");
        RU.put("Input controller","Контроллер ввода");
        RU.put("Light block","Лёгкий блок");
        RU.put("Reinforced block","Усиленный блок");
        RU.put("Beam 5","Балка 5");
        RU.put("Crossbeam 3","Поперечина 3");
        RU.put("Light motor","Лёгкий двигатель");
        RU.put("Heavy motor","Тяжёлый двигатель");
        RU.put("Off-road drive wheel","Ведущее внедорожное колесо");
        RU.put("Off-road steering wheel","Управляемое внедорожное колесо");
        RU.put("Off-road free wheel","Свободное внедорожное колесо");
        RU.put("XOR gate","Элемент исключающее ИЛИ");
        RU.put("NAND gate","Элемент И-НЕ");
        RU.put("NOR gate","Элемент ИЛИ-НЕ");
        RU.put("Signal addition","Сложение сигналов");
        RU.put("Signal subtraction","Вычитание сигналов");
        RU.put("Signal multiplication","Умножение сигналов");
        RU.put("Signal minimum","Минимум сигналов");
        RU.put("Signal maximum","Максимум сигналов");
        RU.put("Set/reset latch","RS-триггер");
        RU.put("Rising edge detector","Детектор нарастающего фронта");
        RU.put("Constant signal","Постоянный сигнал");
        RU.put("Charge sensor","Датчик заряда");
        RU.put("Light battery","Лёгкий аккумулятор");
        RU.put("Large battery","Большой аккумулятор");
        RU.put("Heavy generator","Тяжёлый генератор");
        RU.put("Light electric motor","Лёгкий электродвигатель");
        RU.put("Heavy electric motor","Тяжёлый электродвигатель");
        RU.put("Heavy servo","Тяжёлый сервопривод");
        RU.put("Long-stroke piston","Длинноходный поршень");
        RU.put("Powered radiator","Активный радиатор");
        RU.put("Match already recorded","Матч уже записан");
        RU.put("Result recorded","Результат записан");
        RU.put("Could not save result","Не удалось сохранить результат");
        RU.put("Invalid match result","Некорректный результат матча");
        RU.put("Invalid objective result","Некорректный результат задачи");
        RU.put("Objective already recorded","Задача уже записана");
        RU.put("Local objective recorded","Локальная задача записана");
        RU.put("Could not save objective","Не удалось сохранить задачу");
        RU.put("Lesson already completed","Урок уже пройден");
        RU.put("Lesson completed and saved","Урок пройден и сохранён");
        RU.put("Could not save lesson completion","Не удалось сохранить прохождение урока");
        RU.put("Open vehicle editor first","Сначала откройте конструктор");
        RU.put("Complete three local objectives in this branch","Выполните три локальные задачи этой ветки");
        RU.put("Invalid player ID","Некорректный ID игрока");
        RU.put(" — completed"," — выполнено");
        RU.put(" — not completed"," — не выполнено");
        RU.put(" — available"," — доступно");
        RU.put(" completions"," выполнено");
        RU.put("Slot ","Слот ");
        RU.put(" — saved"," — сохранено");
        RU.put(" — empty"," — пусто");
        RU.put("No rooms found. Check local network or use direct IP.","Комнаты не найдены. Проверьте локальную сеть или введите IP.");
        RU.put("Selected map must have cargo-only goals.","Выбранная карта должна содержать только грузовые цели.");
        RU.put("Sandbox uses map physics, not mission scoring.","В песочнице действует физика карты без подсчёта результатов миссии.");
        RU.put("All players must confirm ready in GROUP menu. 180 second limit. Service duel has repair credits.","Все игроки должны подтвердить готовность в меню ГРУППА. Лимит 180 секунд. В сервисной дуэли есть кредиты на ремонт.");
        RU.put("Trusted local network only. TLS 1.3. Open rooms are not authenticated; use a random invitation key for private rooms. Do not forward this port to the Internet. Returning to EDIT or leaving the app disconnects.","Только доверенная локальная сеть. TLS 1.3. Открытые комнаты не аутентифицируются; для закрытых используйте случайный ключ приглашения. Не открывайте порт в Интернет. Возврат в редактор или выход из приложения отключает соединение.");
    }
    private static final String[][] HUD_PREFIX={
        {"Energy packets in flight: ","Энергетические пакеты в полёте: "},
        {"CPU (process/all cores) ","ЦП (процесс/все ядра) "},
        {"long intervals (>1.5x) ","Длинные интервалы (>1,5x) "},
        {"Selected pulse group: ","Выбранная группа импульсов: "},
        {"Over budget (window) ","Превышения бюджета (окно) "},
        {"presentation delay ","Задержка отображения "},
        {"arrival variation ","Разброс прихода "},
        {"Service credits ","Кредиты обслуживания "},
        {"block integrity ","Целостность блоков "},
        {"CPU frame work ","Работа ЦП за кадр "},
        {"Physics: sleep ","Физика: спящие "},
        {"arrival stalls ","Задержки доставки "},
        {"control stalls ","Задержки управления "},
        {"dropped ticks ","Пропущенные тики "},
        {"damage events ","Повреждения "},
        {"rematch votes ","Голоса за реванш "},
        {"Epoch frames ","Кадры сеанса "},
        {"swap request ","Запрос синхронизации "},
        {"Snapshot age ","Возраст снимка "},
        {"max interval ","Макс. интервал "},
        {"finish ticks ","Тики финиша "},
        {"over budget ","Превышения "},
        {"group wakes ","Пробуждения групп "},
        {"swept pairs ","Пары траекторий "},
        {"visual lead ","Опережение "},
        {"checkpoints ","Контрольные точки "},
        {"activations ","Активации "},
        {"Co-op cargo ","Совместная доставка "},
        {"display Hz ","Частота экрана "},
        {"overheated ","Перегрето "},
        {"reconnects ","Переподключения "},
        {"exhausted ","Исчерпано "},
        {"LAN client","LAN клиент"},
        {"discovery ","Обнаружение "},
        {"GPU draw ","Отрисовка GPU "},
        {"contacts ","Контакты "},
        {"cooldown ","Задержка "},
        {"snapshot ","Снимок "},
        {"timeouts ","Тайм-ауты "},
        {"START IN ","СТАРТ ЧЕРЕЗ "},
        {"Command #","Команда #"},
        {"restored ","Восстановлено "},
        {"Training ","Тренировка "},
        {"freezes ","Зависания "},
        {"impacts ","Удары "},
        {"skipped ","Пропущено "},
        {"Piston #","Поршень #"},
        {"LAN host","LAN хост"},
        {"history ","История "},
        {"Control ","Контроль "},
        {"credits ","Кредиты "},
        {"repairs ","Ремонт "},
        {"Module #","Модуль #"},
        {"vehicle ","Машина "},
        {"actions ","Действия "},
        {"targets ","Мишени "},
        {"Mission ","Миссия "},
        {"minimum ","Минимум "},
        {"window ","Окно "},
        {"budget ","Бюджет "},
        {"stalls ","Задержки "},
        {"bodies ","Тела "},
        {"spring ","Пружины "},
        {"groups ","Группы "},
        {"passes ","Проходы "},
        {"Pulse #","Импульс #"},
        {"reload ","Перезарядка "},
        {"Winch #","Лебёдка #"},
        {"Sensors","Датчики"},
        {"Servo #","Сервопривод #"},
        {"player ","Игрок "},
        {"shapes ","Формы "},
        {"jitter ","Джиттер "},
        {"probes ","Пробы "},
        {"Racer #","Гонщик #"},
        {"damage ","Урон "},
        {"Convoy ","Колонна "},
        {"pulses ","Импульсы "},
        {"Draws ","Вызовы отрисовки "},
        {"speed ","Скорость "},
        {"Pairs ","Пары "},
        {"cargo ","Груз "},
        {"power ","Мощность "},
        {"Grip #","Захват #"},
        {"retry ","Попытки "},
        {"snaps ","Скачки "},
        {"Round ","Раунд "},
        {"ready ","Готовы "},
        {"score ","Очки "},
        {"medal ","Медаль "},
        {"Goal: ","Цель: "},
        {"peak ","Пик "},
        {"long ","Длинные "},
        {"tris ","Треугольники "},
        {"mode ","Режим "},
        {"Heat ","Нагрев "},
        {"port ","Порт "},
        {"gaps ","Пропуски "},
        {"Room ","Комната "},
        {"Team ","Команда "},
        {"Survivors ","Уцелели "},
        {"Rivals ","Соперники "},
        {"Zone score ","Очки за зоны "},
        {"Supply containers ","Контейнеры снабжения "},
        {"Reserve replenished ","Пополнено зарядов "},
        {"Race starts in ","Старт через "},
        {"Your checkpoints ","Ваши контрольные точки "},
        {"Rival checkpoints ","Контрольные точки соперника "},
        {"Your laps ","Ваши круги "},
        {"Rival laps ","Круги соперника "},
        {"hits ","Попадания "},
        {"hold ","Удержание "},
        {"Avg ","Среднее "},
        {"max ","Макс. "},
        {"cap ","Лимит "},
    };
    private static final Map<String,String> HUD_STATE=new HashMap<>();
    static {
        HUD_STATE.put("running","выполняется");
        HUD_STATE.put("complete","завершено");
        HUD_STATE.put("timeout","время истекло");
        HUD_STATE.put("failed","неудача");
        HUD_STATE.put("team 1 wins","победила команда 1");
        HUD_STATE.put("team 2 wins","победила команда 2");
        HUD_STATE.put("draw","ничья");
        HUD_STATE.put("released","освобождён");
        HUD_STATE.put("pending","ожидание");
        HUD_STATE.put("open","открыто");
        HUD_STATE.put("free","свободен");
        HUD_STATE.put("follow","следовать");
        HUD_STATE.put("hold","удерживать");
        HUD_STATE.put("accepted","принято");
        HUD_STATE.put("refused","отклонено");
        HUD_STATE.put("awaiting fresh snapshot","ожидание свежего снимка");
        HUD_STATE.put("release controls","отпустите управление");
        HUD_STATE.put("reach zone","достичь зоны");
        HUD_STATE.put("attach/carry","закрепить/перевезти");
        HUD_STATE.put("release in zone","освободить в зоне");
        HUD_STATE.put("edit","редактор");
        HUD_STATE.put("play","игра");
        HUD_STATE.put("logic","логика");
        HUD_STATE.put("cargo co-op","совместная доставка");
        HUD_STATE.put("sandbox","песочница");
    }
    // Only the rendered copy of the native HUD: preserve unknown tokens, IDs,
    // units, numbers and delimiters. Never call this on serialized data.
    static String hud(String value,boolean russian){
        if(!russian||value==null||value.isEmpty())return value;
        StringBuilder out=new StringBuilder(value.length()+64);
        String[] lines=value.split("\\n",-1);
        for(int i=0;i<lines.length;i++){
            if(i>0)out.append('\n');
            String[] segments=lines[i].split(" \\| ",-1);
            for(int j=0;j<segments.length;j++){
                if(j>0)out.append(" | ");
                String segment=segments[j],translated=HUD_STATE.get(segment);
                if(translated==null)translated=RU.get(segment);
                if(translated==null){
                    translated=segment;
                    for(String[] prefix:HUD_PREFIX)if(segment.startsWith(prefix[0])){
                        translated=prefix[1]+segment.substring(prefix[0].length());break;
                    }
                }
                out.append(translated);
            }
        }
        return out.toString();
    }
    static {
        RU.put("Keyboard and gamepad","Клавиатура и геймпад");
        RU.put("Left stick controls throttle","Левый стик управляет газом");
        RU.put("Gamepad dead zone","Мёртвая зона геймпада");
        RU.put("Steering response","Отклик руля");
        RU.put("Throttle response","Отклик газа");
        RU.put("Linear response","Линейный");
        RU.put("Precise response","Точный");
        RU.put("Strong response","Резкий");
        RU.put("Invert analog steering","Инверсия аналогового руля");
        RU.put("Response curves change analog inputs only. Digital controls retain full travel.","Кривые влияют только на аналоговый ввод. Цифровые кнопки сохраняют полный ход.");
        RU.put("Connected controllers","Подключённые контроллеры");
        RU.put("Hardware dead zone","Аппаратная мёртвая зона");
        RU.put("No physical keyboard or gamepad detected","Физическая клавиатура или геймпад не обнаружены");
        RU.put("WASD / arrows: drive and steer; Space / gamepad A: brake. Left stick or D-pad: steer; right / left trigger: forward / reverse. Center controls after focus changes.","WASD / стрелки: движение и поворот; пробел / A геймпада: тормоз. Левый стик или крестовина: поворот; правый / левый курок: вперёд / назад. После смены фокуса верните органы управления в нейтраль.");
    }
    static {
        RU.put("Keyboard bindings","Назначения клавиатуры");
        RU.put("Gamepad bindings","Назначения геймпада");
        RU.put("Unbound","Не назначено");
        RU.put("Turn left","Поворот влево");RU.put("Turn right","Поворот вправо");
        RU.put("Forward","Вперёд");RU.put("Reverse","Назад");RU.put("Brake","Тормоз");
        RU.put("Fire pulse","Импульс");RU.put("Reload pulse","Перезарядка импульса");
        RU.put("Shift up","Повысить передачу");RU.put("Shift down","Понизить передачу");
        RU.put("Equipment menu","Меню оборудования");RU.put("Pulse group menu","Меню групп импульсов");
        RU.put("Zoom in","Приблизить");RU.put("Zoom out","Отдалить");
        RU.put("Right stick camera","Камера правым стиком");RU.put("Camera sensitivity","Чувствительность камеры");
        RU.put("Assign buttons to actions. A conflicting key swaps assignments. Keyboard arrows remain fallback movement keys.","Назначьте кнопки действиям. При конфликте назначения меняются местами. Стрелки остаются резервным управлением.");
        RU.put("Default keys: WASD / arrows, Space brake, F/R pulse, E/Q gears. Editor: R rotate, G grid, Page Up/Down layers, Delete erase, Ctrl+Z/Y undo/redo. Binding changes save separately.","По умолчанию: WASD / стрелки, пробел — тормоз, F/R — импульс, E/Q — передачи. Редактор: R — поворот, G — сетка, Page Up/Down — слои, Delete — удалить, Ctrl+Z/Y — отмена/повтор. Назначения сохраняются отдельно.");
    }
    static {
        RU.put("Right stick axes","Оси правого стика");
        RU.put("Automatic axis pair","Автоматический выбор осей");
        RU.put("Invert camera horizontal","Инверсия камеры по горизонтали");
        RU.put("Invert camera vertical","Инверсия камеры по вертикали");
        RU.put("Signed trigger range (only if resting at minimum)","Знаковый диапазон курков (только если в покое на минимуме)");
    }
    static {
        RU.put("COMBAT","Бои");
        RU.put("ENGINEERING","Инженерия");
        RU.put("FREIGHT","Логистика");
        RU.put("TRAINING","Тренировки");
        RU.put("Novice","Новичок");
        RU.put("Apprentice","Ученик");
        RU.put("Specialist","Специалист");
        RU.put("Expert","Эксперт");
        RU.put("Max rank","Максимальный ранг");
        RU.put("to next rank","до следующего ранга");
        RU.put("Challenge available","Испытание доступно");
        RU.put("Challenge unlock: 3","Испытание после 3 завершений");
        RU.put("Challenge unlocked","Испытание открыто");
        RU.put("Attempts","Попытки");
        RU.put("Wins","Победы");
        RU.put("Losses","Поражения");
        RU.put("Draws","Ничьи");
        RU.put("Fastest win","Быстрейшая победа");
        RU.put("Play time","Время игры");
        RU.put("Activations","Активации");
        RU.put("Contacts","Контакты");
        RU.put("Service actions","Обслуживание");
        RU.put("Complete","Завершено");
        RU.put("Failed","Провалено");
        RU.put("Timeout","Истекло время");
        RU.put("Time","Время");
        RU.put("Fastest completion","Лучшее время");
        RU.put("Score","Очки");
        RU.put("Best successful score","Лучший успешный результат");
        RU.put("Best medal","Лучшая медаль");
        RU.put("Gold","Золото");
        RU.put("Silver","Серебро");
        RU.put("Bronze","Бронза");
        RU.put("Personal results across maps; not a leaderboard. Best times and scores start with new recorded results.","Личные результаты по всем картам, не рейтинг. Лучшее время и очки учитываются начиная с новых записей.");
    }
    static {
        RU.put("RACING","Гонки на время");
        RU.put("Sprint time trial","Спринт на время");
        RU.put("Slalom time trial","Слалом на время");
        RU.put("Mixed-surface endurance trial","Испытание на разных покрытиях");
        RU.put("Time trial selected; choose PLAY","Заезд выбран; нажмите PLAY");
        RU.put("Invalid time trial","Некорректный заезд");
        RU.put("Map records","Рекорды карт");
        RU.put("Custom map","Пользовательская карта");
        RU.put("No recorded maps yet","Нет записанных результатов карт");
        RU.put("Map record library full; branch result saved","Библиотека рекордов заполнена; результат ветки сохранён");
        RU.put("Delete map record","Удалить рекорд карты");
        RU.put("Delete this map's personal record? Branch totals are retained.","Удалить личный рекорд этой карты? Общая статистика ветки сохранится.");
    }
    static {
        RU.put("Hill freight contract","Груз через подъём");
        RU.put("Lowland cargo recovery","Извлечение груза из низины");
        RU.put("Bridge freight contract","Груз через мост");
        RU.put("Elevated cargo transfer","Перегрузка на высоте");
        RU.put("Mission briefing","Условия задания");
        RU.put("Time limit","Лимит времени");
        RU.put("Component limit","Лимит компонентов");
        RU.put("Mass limit","Лимит массы");
        RU.put("Minimum block integrity","Минимальная целостность блоков");
        RU.put("Gold time","Время на золото");
        RU.put("Silver time","Время на серебро");
        RU.put("Zero means no limit or no timed medal.","Ноль означает отсутствие лимита или медали за время.");
        RU.put("Design contract limits","Соответствие ограничениям конструкции");
        RU.put("Training targets","Учебные мишени");
        RU.put("Cargo / object","Груз / объект");
        RU.put("Must be attached","Должен быть закреплён");
        RU.put("Must be released","Должен быть освобождён");
        RU.put("Goal radius","Радиус цели");
        RU.put("Vertical tolerance","Допуск по высоте");
        RU.put("Maximum goal speed","Максимальная скорость в цели");
        RU.put("Hold duration","Время удержания");
    }
    static {
        RU.put("Open map editor first","Сначала откройте редактор карты");
        RU.put("Edit checkpoints","Редактировать контрольные точки");
        RU.put("Add a checkpoint using the map tool first","Сначала добавьте контрольную точку инструментом карты");
        RU.put("Goal object","Объект цели");
        RU.put("Attachment condition","Условие крепления");
        RU.put("Any attachment state","Любое состояние крепления");
        RU.put("Checkpoint order","Порядок контрольной точки");
        RU.put("Checkpoint settings","Настройки контрольной точки");
        RU.put("Invalid goal settings","Некорректные настройки цели");
        RU.put("Map changed; reopen goal settings","Карта изменилась; откройте настройки цели снова");
        RU.put("Map changed; reopen contract rules","Карта изменилась; откройте правила задания снова");
        RU.put("Invalid rules (objectives required, check bounds and medal times)","Некорректные правила: проверьте наличие целей, диапазоны и время медалей");
        RU.put("Goal settings saved","Настройки цели сохранены");
        RU.put("Surface brush","Кисть покрытия");
        RU.put("Invalid surface brush","Некорректная кисть покрытия");
        RU.put("Surface brush ready","Кисть покрытия готова");
        RU.put("Asphalt","Асфальт");
        RU.put("Gravel","Гравий");
        RU.put("Mud","Грязь");
        RU.put("Ice","Лёд");
        RU.put("Grass","Трава");
    }
    static {
        RU.put("Convoy freight and service route","Грузовой конвой с обслуживанием");
        RU.put("Individual follow order","Команда следования отдельной машине");
        RU.put("Individual hold order","Команда остановки отдельной машине");
        RU.put("Convoy status","Состояние конвоя");
        RU.put("Vehicle follows","Машина следует");
        RU.put("Send vehicle to waypoint","Отправить машину к точке");
        RU.put("Waypoint order unavailable","Отправка к точке недоступна");
        RU.put("Vehicle ordered to waypoint","Машина отправлена к точке");
        RU.put("To waypoint","Движение к точке");
        RU.put("At waypoint","У заданной точки");
        RU.put("Vehicle holds","Машина ожидает");
        RU.put("Disabled","Неисправна");
        RU.put("Manual","Ручное управление");
        RU.put("Cargo hold","Ожидание с грузом");
        RU.put("Follow","Следование");
        RU.put("Hold","Ожидание");
        RU.put("Active cargo","Активный груз");
        RU.put("Cargo owner","Владелец груза");
        RU.put("Free","Свободен");
        RU.put("Service credits","Ресурсы обслуживания");
        RU.put("Release cargo before service","Освободите груз перед обслуживанием");
        RU.put("Convoy mission finished","Задание конвоя завершено");
    }
    static {
        RU.put("Convoy supply route","Конвой снабжения");
        RU.put("Supply delivery","Доставка снабжения");
        RU.put("Emergency cab switches","Аварийные переключения кабины");
        RU.put("Delivered","Доставлено");
        RU.put("Pending","Ожидается");
    }
    static {
        RU.put("Disabled vehicle recovery","Эвакуация обездвиженной машины");
        RU.put("Disabled vehicle attached","Обездвиженная машина закреплена");
        RU.put("No reachable disabled vehicle","Нет доступной обездвиженной машины");
        RU.put("Use winch for vehicle recovery","Для эвакуации машины используйте лебёдку");
    }
    static { RU.put("CONVOY","Конвой"); }
    static {
        RU.put("COMBINED","Комбинированные задания");
        RU.put("Combined patrol exercise","Комбинированное патрульное упражнение");
        RU.put("Combined freight exercise","Комбинированное грузовое упражнение");
        RU.put("Record combined result in mission results","Сохраните общий итог в результатах задания");
    }
    static {
        RU.put("Combat patrol","Боевой патруль");
        RU.put("Contested freight","Грузовой рейс с противниками");
        RU.put("Armed tow truck","Боевой эвакуатор");
    }
    static {
        RU.put("Repair and freight convoy","Ремонтно-грузовой конвой");
        RU.put("Required repair","Обязательный ремонт");
        RU.put("Repair points remaining","Осталось очков ремонта");
        RU.put("Repaired","Отремонтировано");
        RU.put("Select the damaged tow truck first","Сначала выберите повреждённый тягач");
        RU.put("Tow truck repaired; freight objective unlocked","Тягач отремонтирован; перевозка доступна");
        RU.put("Repair the tow truck before loading cargo","Отремонтируйте тягач перед погрузкой");
    }
    static {
        RU.put("Service quote","Расчёт стоимости ремонта");
        RU.put("Maximum repair charge","Максимальная стоимость ремонта");
        RU.put("Repair dispatched vehicle","Отремонтировать отправленную машину");
        RU.put("Repair the dispatched vehicle for up to 25 credits?","Отремонтировать отправленную машину за сумму до 25 кредитов?");
        RU.put("Wait for dispatched vehicle at service pad","Дождитесь машины на ремонтной площадке");
        RU.put("Send serviced vehicle to staging area","Отправить обслуженную машину на стоянку");
        RU.put("Vehicle ordered to staging area","Машина направлена на стоянку");
        RU.put("Staging dispatch unavailable","Отправка на стоянку недоступна");
        RU.put("Waiting for clear service pad","Ожидает освобождения ремонтной площадки");
        RU.put("At staging area","На стоянке");
        RU.put("To staging area","Едет на стоянку");
        RU.put("Send vehicle to service pad","Отправить машину на ремонтную площадку");
        RU.put("Vehicle ordered to service pad","Машина направлена на ремонтную площадку");
        RU.put("Service dispatch unavailable","Отправка на ремонтную площадку недоступна");
        RU.put("To service pad","Едет к ремонтной площадке");
        RU.put("At service pad","На ремонтной площадке");
        RU.put("Support vehicle","Машина поддержки");
        RU.put("Repair individual component","Ремонт отдельной детали");
        RU.put("Component cannot be repaired","Деталь не подлежит ремонту");
        RU.put("Repair quote changed; request another quote","Стоимость изменилась; запросите новый расчёт");
        RU.put("Component repaired","Деталь отремонтирована");
        RU.put("No repairable components","Нет деталей, доступных для ремонта");
        RU.put("Two-vehicle cargo relay","Эстафетная перевозка двумя машинами");
        RU.put("Assigned relay vehicle","Назначенная машина эстафеты");
        RU.put("Release cargo at relay checkpoint","Освободите груз в контрольной точке эстафеты");
        RU.put("Select assigned relay vehicle","Выберите назначенную машину эстафеты");
        RU.put("Tow disabled vehicle","Буксировать обездвиженную машину");
        RU.put("General recovery is unavailable in this mission","Свободная эвакуация недоступна в этом задании");
        RU.put("Select a disabled vehicle","Выберите обездвиженную машину");
        RU.put("Disabled vehicle already attached","Обездвиженная машина уже закреплена");
        RU.put("Release cargo before recovery","Освободите груз перед эвакуацией");
        RU.put("Recovery requires a working winch","Для эвакуации нужна исправная лебёдка");
        RU.put("Under tow","Буксируется");
        RU.put("Recovery tow","Эвакуирует машину");
        RU.put("Reconstruct civilian vehicle","Восстановить гражданскую машину");
        RU.put("Complete required repair first","Сначала завершите обязательный ремонт");
        RU.put("Workshop pad obstructed","Ремонтная площадка загромождена");
        RU.put("No destroyed parts to rebuild","Нет разрушенных деталей для восстановления");
        RU.put("Workshop is for civilian vehicles only","Мастерская предназначена только для гражданских машин");
        RU.put("Vehicle reconstruction complete","Машина восстановлена");
        RU.put("Destroyed parts","Разрушенные детали");
        RU.put("Replace all fragments with the original blueprint?","Заменить все обломки исходной конструкцией?");
        RU.put("Rebuild dispatched tow truck","Восстановить отправленный тягач");
        RU.put("Supply-funded workshop convoy","Конвой: снабжение и капитальный ремонт");
        RU.put("Supply-funded repair convoy","Конвой: снабжение и ремонт");
        RU.put("Deliver supplies first","Сначала доставьте груз снабжения");
        RU.put("Workshop reconstruction convoy","Конвой с капитальным ремонтом");
        RU.put("Workshop overhaul","Капитальный ремонт");
        RU.put("Workshop overhaul cost","Стоимость капитального ремонта");
        RU.put("Overhaul required","Требуется капитальный ремонт");
        RU.put("No workshop overhaul required","Капитальный ремонт не требуется");
        RU.put("Stop all damaged parts on a clear workshop pad","Остановите все повреждённые части на свободной ремонтной площадке");
        RU.put("Workshop overhaul complete; freight objective unlocked","Капитальный ремонт завершён; перевозка доступна");
        RU.put("Use workshop overhaul for destroyed parts","Для разрушенных деталей используйте капитальный ремонт");
        RU.put("Rebuild damaged tow truck for 80 credits? All its fragments will be replaced by the original vehicle.","Восстановить тягач за 80 кредитов? Все его обломки будут заменены исходной машиной.");
    }
    static {
        RU.put("Menu","Меню");
        RU.put("Equipment","Оборудование");
        RU.put("Fleet","Парк машин");
        RU.put("Start run","Начать заезд");
        RU.put("Vehicle editor","Редактор машины");
        RU.put("LAN session","Сетевая игра");
        RU.put("Interactive lesson","Учебный урок");
        RU.put("Mission","Задание");
        RU.put("Training","Тренировка");
        RU.put("Driving","Заезд");
        RU.put("Show FPS overlay","Показывать FPS");
        RU.put("Recording and game status remain visible when FPS is hidden.","Запись и состояние игры остаются видимыми при скрытом FPS.");
        RU.put("Drag to orbit and pinch to zoom. Buttons are available as an alternative.","Перетаскивайте для вращения камеры и используйте щипок для масштаба. Также доступны кнопки.");
        RU.put("Check vehicle","Проверить машину");
        RU.put("Sandbox selected. Check your vehicle and start the run.","Песочница выбрана. Проверьте машину и начните заезд.");
        RU.put("Reverse toward the crate. Use Equipment to attach the winch, tow it to the goal, then stop and release.","Подъедьте задним ходом к ящику. Через оборудование закрепите лебёдку, доставьте груз, остановитесь и освободите его.");
        RU.put("Select group 1 in Game actions, align with the center target and use Fire pulse.","Выберите группу 1 в игровых действиях, направьте машину на центральную мишень и нажмите «Импульс».");
        RU.put("A temporary training vehicle is supplied. Your draft and selected map are kept. Successful lessons are recorded automatically.","Будет предоставлена временная учебная машина. Чертёж и выбранная карта сохранятся. Успешные уроки записываются автоматически.");
        RU.put("All players confirm ready in Game actions > Current room. 180 second limit. Service duel has repair credits.","Все игроки подтверждают готовность через игровые действия → текущая комната. Лимит 180 секунд. В сервисной дуэли есть кредиты на ремонт.");
        RU.put("Open Game actions > View lesson result","Откройте игровые действия → результат урока");
        RU.put("LESSON COMPLETE — Game actions > View lesson result","УРОК ЗАВЕРШЁН — Игровые действия → результат урока");
        RU.put("LESSON 1/1: Game actions > Group 1; align with center target and use Fire pulse. Reload if needed.","УРОК 1/1: Игровые действия → группа 1; направьте машину на центральную мишень и нажмите «Импульс». При необходимости перезарядитесь.");
        RU.put("LESSON 1/3: Reverse toward the crate; Equipment > winch attach.","УРОК 1/3: подъедьте задним ходом к ящику; Оборудование → закрепить лебёдку.");
    }
    static {
        RU.put("Newest first","Сначала новые");
        RU.put("Oldest first","Сначала старые");
        RU.put("Name A–Z","По названию");
        RU.put("Largest first","Сначала большие");
        RU.put("Sort designs","Сортировка сохранений");
        RU.put("No saved designs","Нет сохранений");
        RU.put("No matching designs","Ничего не найдено");
        RU.put("Saved JSON payload","Объём сохранённых JSON");
        RU.put("Import file","Импорт файла");
        RU.put("Export file","Экспорт файла");
        RU.put("Name imported design","Название импортируемой конструкции");
        RU.put("Invalid or unreadable design file","Некорректный или нечитаемый файл конструкции");
        RU.put("Design imported into library. Current draft unchanged.","Конструкция импортирована в библиотеку. Текущий чертёж не изменён.");
        RU.put("Export failed. Destination may contain an incomplete file.","Ошибка экспорта. В выбранном файле могут остаться неполные данные.");
        RU.put("Design exported","Конструкция экспортирована");
    }
    static {
        RU.put("Export library backup","Экспорт резервной копии библиотеки");
        RU.put("Merge library backup","Объединить с резервной копией");
        RU.put("Return to the library to retry backup merge.","Вернитесь в библиотеку и повторите импорт резервной копии.");
        RU.put("New designs: ","Новых конструкций: ");
        RU.put("Identical designs skipped: ","Пропущено идентичных: ");
        RU.put("Existing designs and the current draft stay unchanged.","Существующие сохранения и текущий чертёж не изменятся.");
        RU.put("Library changed. Review the backup again.","Библиотека изменилась. Проверьте копию повторно.");
        RU.put("Library backup merged","Резервная копия объединена с библиотекой");
        RU.put("Backup exceeds library capacity. No designs were changed.","Копия превышает вместимость библиотеки. Сохранения не изменены.");
        RU.put("Invalid or unreadable library backup","Некорректная или нечитаемая резервная копия библиотеки");
        RU.put("Library backup exported","Резервная копия библиотеки экспортирована");
        RU.put("Merge","Объединить");
    }
    static {
        RU.put("Quick save","Быстрое сохранение");
        RU.put("Update this saved design?","Обновить эту сохранённую конструкцию?");
        RU.put("Active saved design changed. Save as a new design.","Активное сохранение изменилось. Сохраните как новую конструкцию.");
        RU.put("Recover draft","Восстановить чертёж");
        RU.put("No recovery draft saved","Нет чертежа для восстановления");
        RU.put("Restore the recovery draft in the garage? Your named designs are unchanged.","Восстановить чертёж в гараже? Именованные сохранения не изменятся.");
        RU.put("Discard the recovery draft? Named designs are unchanged.","Удалить резервный чертёж? Именованные сохранения не изменятся.");
        RU.put("Recovery draft discarded","Резервный чертёж удалён");
        RU.put("Recovery draft restored","Чертёж восстановлен");
        RU.put("Discard","Удалить");
    }
    static {
        RU.put("Recover map draft","Восстановить чертёж карты");
        RU.put("Restore the map draft? Named maps are unchanged.","Восстановить чертёж карты? Именованные карты не изменятся.");
        RU.put("Map recovery draft restored","Чертёж карты восстановлен");
    }
    static {
        RU.put("Quick save map","Быстрое сохранение карты");
        RU.put("Draft status unavailable","Состояние чертежа недоступно");
        RU.put("Not linked to a save","Без привязки к сохранению");
        RU.put("Checking draft","Проверка чертежа");
        RU.put("Unsaved changes","Несохранённые изменения");
        RU.put("Saved","Сохранено");
        RU.put("Recovery current","Резервная копия актуальна");
    }
    static {
        RU.put("Replace current map","Заменить текущую карту");
        RU.put("Replace current vehicle","Заменить текущую машину");
        RU.put("Current draft could not be checked.","Не удалось проверить текущий чертёж.");
        RU.put("Current draft may contain unsaved changes.","Текущий чертёж может содержать несохранённые изменения.");
        RU.put("Existing named saves will not be deleted.","Существующие именованные сохранения не будут удалены.");
        RU.put("Save copy first","Сначала сохранить копию");
        RU.put("Replace","Заменить");
    }
    static {
        RU.put("Catalog order","Порядок каталога");
        RU.put("Lightest first","Сначала лёгкие");
        RU.put("Heaviest first","Сначала тяжёлые");
        RU.put("Part category","Категория деталей");
        RU.put("Sort parts","Сортировка деталей");
        RU.put("Favorites only","Только избранные");
        RU.put("Keep open","Закрепить");
        RU.put("Reset filters","Сбросить фильтры");
        RU.put("Filters","Фильтры");
    }
    static {
        RU.put("Show construction grid","Показывать сетку");
        RU.put("Mirror placement on X","Симметрия по X");
        RU.put("Require placement preview","Подтверждать установку");
        RU.put("Preview coordinates","Предпросмотр по координатам");
        RU.put("Preview coordinates stages a part without placing it.","Предпросмотр по координатам не устанавливает деталь.");
    }
    static {
        RU.put("Transform selection","Трансформация выделения");
        RU.put("Paint parts","Покрасить детали");
        RU.put("Mixed paint colors","Разные цвета");
        RU.put("Only explicitly selected parts are painted.","Окрашиваются только явно выделенные детали.");
        RU.put("Select parts to paint","Выделите детали для окраски");
        RU.put("Invalid paint selection","Некорректная окраска");
        RU.put("Factory color","Заводской цвет");
        RU.put("Red paint","Красный");
        RU.put("Blue paint","Синий");
        RU.put("Green paint","Зелёный");
        RU.put("Yellow paint","Жёлтый");
        RU.put("Orange paint","Оранжевый");
        RU.put("White paint","Белый");
        RU.put("Graphite paint","Графитовый");
        RU.put("Violet paint","Фиолетовый");
        RU.put("Deletion preview","Предпросмотр удаления");
        RU.put("Confirm deletion","Подтвердить удаление");
        RU.put("Cancel deletion","Отменить удаление");
        RU.put("View preview","Посмотреть предпросмотр");
        RU.put("Selection deleted","Выделенные элементы удалены");
        RU.put("The cab will also be deleted. A cab is required for driving.","Кабина также будет удалена. Для управления машиной необходима кабина.");
        RU.put("Red elements will be deleted only after confirmation in the toolbar.","Красные элементы будут удалены только после подтверждения на панели.");
        RU.put("Selection dependencies","Зависимости выделения");
        RU.put("Affected parts","Затрагиваемые детали");
        RU.put("Affected nodes and ports","Затрагиваемые узлы и порты");
        RU.put("Internal rigid connections","Внутренние жёсткие связи");
        RU.put("Internal flexible connections","Внутренние гибкие связи");
        RU.put("Boundary rigid connections","Граничные жёсткие связи");
        RU.put("Boundary flexible connections","Граничные гибкие связи");
        RU.put("No boundary connection blocks movement or rotation.","Граничные связи не препятствуют перемещению или повороту.");
        RU.put("Movement and rotation require all boundary connections to be included.","Для перемещения и поворота необходимо включить все граничные связи.");
        RU.put("Copy includes internal connections only.","При копировании сохраняются только внутренние связи.");
        RU.put("Copy is unavailable because the selection includes a cab.","Копирование недоступно: в выделение входит кабина.");
        RU.put("Geometry and budget are checked separately in the preview.","Геометрия и лимиты проверяются отдельно при предпросмотре.");
        RU.put("Include connected elements","Включить связанные элементы");
        RU.put("Expand selection across all connected frame links? This may select more of the vehicle.","Расширить выделение по всем связям рамы? Это может выделить большую часть машины.");
        RU.put("Confirm transform","Подтвердить трансформацию");
        RU.put("Cancel transform","Отменить трансформацию");
        RU.put("Group preview ready; confirm to apply","Предпросмотр группы готов; подтвердите изменение");
        RU.put("Group transform applied","Трансформация группы применена");
        RU.put("Group transform has no changes","Трансформация не изменяет конструкцию");
        RU.put("Confirm or cancel group preview first","Сначала подтвердите или отмените трансформацию группы");
        RU.put("Construction changed; reopen group transform","Конструкция изменилась; откройте трансформацию заново");
        RU.put("Construction elements","Элементы конструкции");
        RU.put("Edit group selection","Редактировать группу");
        RU.put("Selected elements only","Только выделенные элементы");
        RU.put("Selected elements","Выделено элементов");
        RU.put("Matching elements","Подходящих элементов");
        RU.put("Select matching","Выделить найденные");
        RU.put("Deselect matching","Снять выделение найденных");
        RU.put("Invalid group selection","Некорректное выделение группы");
        RU.put("Selection changed; refresh elements","Выделение изменилось; обновите список элементов");
        RU.put("All elements","Все элементы");
        RU.put("Nodes and ports","Узлы и порты");
        RU.put("Rigid connections","Жёсткие соединения");
        RU.put("Flexible connections","Гибкие соединения");
        RU.put("Search elements by name or #ID","Поиск по названию или #ID");
        RU.put("Element category","Категория элемента");
        RU.put("Focus camera on selection","Навести камеру на выделение");
        RU.put("No matching elements","Нет подходящих элементов");
        RU.put("Invalid element list","Некорректный список элементов");
        RU.put("Transform","Трансформация");
        RU.put("Select a map object first","Сначала выберите объект карты");
        RU.put("Invalid map transform","Некорректная трансформация объекта");
        RU.put("Linked object: only copying is available","Объект связан: доступно только копирование");
        RU.put("Choose a transform, then tap a destination or enter coordinates.","Выберите операцию, затем укажите точку касанием или введите координаты.");
        RU.put("Translation (grid cells)","Смещение (клетки сетки)");
        RU.put("Coordinates outside allowed range","Координаты вне допустимого диапазона");
        RU.put("Reset orientation","Сбросить ориентацию");
    }
    static {
        RU.put("Connection type","Тип соединения");
        RU.put("Connection profile","Параметры соединения");
        RU.put("New connection","Новое соединение");
        RU.put("Connection endpoints are preserved.","Узлы соединения сохраняются.");
        RU.put("Choose two nodes after applying the profile.","После применения выберите два узла.");
        RU.put("Invalid number","Некорректное число");
        RU.put("Invalid link limits or parameters","Некорректные параметры или пределы соединения");
    }
    private static final java.util.Map<String,String> TUNING_EN=new java.util.HashMap<>();
    static {
        RU.put("Channel","Канал");
        RU.put("Channel 0 means no connection. Matching channel numbers share signals.","Канал 0 — нет соединения. Одинаковые номера каналов передают общие сигналы.");
        RU.put("Threshold must be 0–1","Порог должен быть от 0 до 1");
        RU.put("Invalid tuning","Некорректная настройка");
        RU.put("Invalid logic settings","Некорректные настройки логики");
        RU.put("tuning_wheel_config","Настройка колеса");
        RU.put("tuning_transmission","Трансмиссия");
        RU.put("tuning_actuator_config","Настройка привода");
        RU.put("tuning_weapon_config","Настройка вооружения");
        RU.put("tuning_spring","Жёсткость (%)");
        RU.put("tuning_travel","Ход подвески (%)");
        RU.put("tuning_damping","Демпфирование (%)");
        RU.put("tuning_grip","Сцепление (%)");
        RU.put("tuning_steering","Руление (%)");
        RU.put("tuning_drive","Тяга (%)");
        RU.put("tuning_brake","Тормоз (%)");
        RU.put("tuning_range","Диапазон (%)");
        RU.put("tuning_speed","Скорость (%)");
        RU.put("tuning_force","Усилие (%)");
        RU.put("tuning_initial","Начальное положение (%)");
        RU.put("tuning_bipolar","Двухполярный режим");
        RU.put("tuning_group","Группа оружия");
        RU.put("tuning_powered","Требовать питание");
        RU.put("tuning_mode","Режим трансмиссии");
        RU.put("tuning_profile","Профиль передач");
        RU.put("tuning_steering_mode","Тип руления");
        RU.put("tuning_tire_model","Модель шин");
        RU.put("direct","Прямой привод");
        RU.put("auto","Автоматический");
        RU.put("manual","Ручной");
        RU.put("road","Дорожный");
        RU.put("crawl","Тяговый");
        RU.put("sport","Спортивный");
        RU.put("axle","Осевое");
        RU.put("differential","Дифференциальное");
        RU.put("force","Силовая");
        RU.put("rotational","Вращательная");
        RU.put("tuning_note_wheel_config","100% — базовое значение; отрицательное руление меняет направление.");
        RU.put("tuning_note_transmission","Прямой привод использует дорожный профиль.");
        RU.put("tuning_note_actuator_config","Двухполярный режим доступен только для сервопривода.");
        RU.put("tuning_note_weapon_config","Группа определяет совместное управление оружием.");
        TUNING_EN.put("tuning_wheel_config","Wheel tuning");
        TUNING_EN.put("tuning_transmission","Transmission");
        TUNING_EN.put("tuning_actuator_config","Actuator tuning");
        TUNING_EN.put("tuning_weapon_config","Weapon tuning");
        TUNING_EN.put("tuning_spring","Spring stiffness (%)");
        TUNING_EN.put("tuning_travel","Suspension travel (%)");
        TUNING_EN.put("tuning_damping","Damping (%)");
        TUNING_EN.put("tuning_grip","Grip (%)");
        TUNING_EN.put("tuning_steering","Steering (%)");
        TUNING_EN.put("tuning_drive","Drive (%)");
        TUNING_EN.put("tuning_brake","Brake (%)");
        TUNING_EN.put("tuning_range","Range (%)");
        TUNING_EN.put("tuning_speed","Speed (%)");
        TUNING_EN.put("tuning_force","Force (%)");
        TUNING_EN.put("tuning_initial","Initial position (%)");
        TUNING_EN.put("tuning_bipolar","Bipolar mode");
        TUNING_EN.put("tuning_group","Weapon group");
        TUNING_EN.put("tuning_powered","Require power");
        TUNING_EN.put("tuning_mode","Transmission mode");
        TUNING_EN.put("tuning_profile","Gear profile");
        TUNING_EN.put("tuning_steering_mode","Steering model");
        TUNING_EN.put("tuning_tire_model","Tire model");
        TUNING_EN.put("tuning_note_wheel_config","100% is the base value; negative steering reverses the direction.");
        TUNING_EN.put("tuning_note_transmission","Direct drive uses the road profile.");
        TUNING_EN.put("tuning_note_actuator_config","Bipolar mode is available only for servos.");
        TUNING_EN.put("tuning_note_weapon_config","The group controls which weapons operate together.");
    }
    static {
        RU.put("Logic connections","Логические связи");
        RU.put("All logic components","Все логические компоненты");
        RU.put("Not configured","Не настроено");
        RU.put("Channel filter","Фильтр каналов");
        RU.put("Search logic components","Поиск логических компонентов");
        RU.put("Configured components","Настроенные компоненты");
        RU.put("Shown","Показано");
        RU.put("Signal sources","Источники сигнала");
        RU.put("Signal consumers","Потребители сигнала");
        RU.put("Manual input slot","Ручной вход");
        RU.put("Position sensor binding","Привязка датчика положения");
        RU.put("No configured signal source","Нет настроенного источника сигнала");
        RU.put("Invalid logic overview","Некорректный обзор логики");
        RU.put("Configured signals only. Power, damage and live values are not evaluated.","Только настроенные связи. Питание, повреждения и текущие сигналы не оцениваются.");
    }
    static String normalize(String value){return "ru".equals(value)||"en".equals(value)?value:"system";}
    static boolean russian(String choice,Locale locale){return "ru".equals(choice)||("system".equals(normalize(choice))&&locale!=null&&"ru".equals(locale.getLanguage()));}
    static String text(String value,boolean russian){if(value==null)return null;String translated=(russian?RU:TUNING_EN).get(value);return translated==null?value:translated;}
    static String[] labels(String[] values,boolean russian){
        String[] result=values.clone();for(int i=0;i<result.length;i++)result[i]=text(result[i],russian);return result;
    }
}
