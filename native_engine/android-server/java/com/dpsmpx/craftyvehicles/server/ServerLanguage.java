package com.dpsmpx.craftyvehicles.server;
import java.util.Locale;
import java.util.HashMap;
import java.util.Map;
// Presentation preference only; room settings, keys and native export data remain untouched.
final class ServerLanguage {
    private static final Map<String,String> RU=new HashMap<>();
    private static volatile String choice="system";
    static String normalize(String value){return "ru".equals(value)||"en".equals(value)?value:"system";}
    static void choose(String value){choice=normalize(value);}
    static String choice(){return choice;}
    static Locale effective(String value,Locale system){
        return "ru".equals(value)?new Locale("ru"):"en".equals(value)?Locale.ENGLISH:system;
    }
    private static Locale effective(){return effective(choice,Locale.getDefault());}
    static {
        RU.put("Room","Комната");
        RU.put("Players","Игроки");
        RU.put("History","История");
        RU.put("Settings","Настройки");
        RU.put("About","О программе");
        RU.put("Selected","Выбрано");
        RU.put("Running","Работает");
        RU.put("Room configuration","Настройки комнаты");
        RU.put("Network and security","Сеть и безопасность");
        RU.put("Map","Карта");
        RU.put("Trusted LAN","Доверенная LAN");
        RU.put("Loopback only","Только локально");
        RU.put("Connected","Подключено");
        RU.put("Reserved","Зарезервировано");
        RU.put("Waiting for server snapshot","Ожидание данных сервера");
        RU.put("No active room","Нет активной комнаты");
        RU.put("No players","Нет игроков");
        RU.put("Room administration","Управление комнатой");
        RU.put("Player roster","Список игроков");
        RU.put("Allow all builders","Разрешить всем");
        RU.put("Deny all builders","Запретить всем");
        RU.put("Clear construction","Очистить постройки");
        RU.put("Remove unattached temporary objects?","Удалить незакреплённые временные объекты?");
        RU.put("Allow building","Разрешить строительство");
        RU.put("Deny building","Запретить строительство");
        RU.put("Recent matches","Последние матчи");
        RU.put("Saved match history","Сохранённая история матчей");
        RU.put("Saved history remains on this device.","Сохранённая история остаётся на устройстве.");
        RU.put("Journal usage","Размер журнала");
        RU.put("Journal full or failed","Журнал заполнен или повреждён");
        RU.put("General","Общие");
        RU.put("Diagnostics","Диагностика");
        RU.put("Notification permission granted","Разрешение на уведомления выдано");
        RU.put("Notification permission not granted","Нет разрешения на уведомления");
        RU.put("Request notification permission","Запросить разрешение на уведомления");
        RU.put("Share LAN invitation","Поделиться приглашением");
        RU.put("Show invitation QR code","Показать QR-код приглашения");
        RU.put("Invitation QR code","QR-код приглашения");
        RU.put("Scan with another device, copy the text, then review the invitation in Crafty Vehicles.","Отсканируйте другим устройством, скопируйте текст и проверьте приглашение в Crafty Vehicles.");
        RU.put("Invitation unavailable. Enable LAN, unlock admission and check local IPv4.","Приглашение недоступно. Включите LAN, разрешите вход и проверьте IPv4.");
        RU.put("Choose address reachable by your player","Выберите адрес, доступный другому игроку");
        RU.put("Invitation includes the private room key. Share only with intended players.","Приглашение содержит ключ закрытой комнаты. Передавайте только нужным игрокам.");
        RU.put("Open room (not authenticated)","Открытая комната (без проверки подлинности)");
        RU.put("Trusted local network only. Do not expose the port to the Internet.","Только доверенная локальная сеть. Не открывайте порт в интернет.");
        RU.put("Share","Поделиться");
        RU.put("Copy","Копировать");
        RU.put("No sharing app available","Нет приложения для отправки");
        RU.put("Invitation copied","Приглашение скопировано");
        RU.put("Crafty Vehicles Server","Сервер Crafty Vehicles");
        RU.put("Crafty Vehicles server","Сервер Crafty Vehicles");
        RU.put("Trusted LAN only. TLS 1.3. Open rooms are not authenticated; use a random invitation key for private rooms. Do not expose the port to the Internet. Running with the screen off may consume battery.","Только доверенная локальная сеть. TLS 1.3. Открытые комнаты не аутентифицируются; для закрытых используйте случайный ключ приглашения. Не открывайте порт в Интернет. Работа с выключенным экраном может расходовать заряд.");
        RU.put("Sandbox","Песочница");
        RU.put("Cargo co-op","Совместная доставка");
        RU.put("Duel","Дуэль");
        RU.put("Teams 2x2","Команды 2×2");
        RU.put("Service duel","Сервисная дуэль");
        RU.put("Sprint race","Спринт");
        RU.put("Capture 2x2","Захват зон 2×2");
        RU.put("Slalom race","Слалом");
        RU.put("Highland duel","Горная дуэль");
        RU.put("Highland teams 2x2","Горный бой 2×2");
        RU.put("Highland capture 2x2","Горный захват зон 2×2");
        RU.put("TCP port (1024–65535)","Порт TCP (1024–65535)");
        RU.put("Player limit (1–8; match modes use fixed capacity)","Лимит игроков (1–8; в матчах фиксированный)");
        RU.put("Reconnect grace seconds (0–30)","Резерв места при переподключении (0–30 с)");
        RU.put("Optional invitation key (64 hex characters)","Необязательный ключ приглашения (64 шестнадцатеричных символа)");
        RU.put("Generate and copy private invitation key","Создать и скопировать закрытый ключ приглашения");
        RU.put("Allow connections from trusted LAN (all IPv4 interfaces)","Разрешить подключения из доверенной LAN (все интерфейсы IPv4)");
        RU.put("Advertise room by UDP","Объявлять комнату по UDP");
        RU.put("Use imported map (sandbox / cargo co-op)","Использовать импортированную карту (песочница / доставка)");
        RU.put("Import map JSON","Импорт карты JSON");
        RU.put("Clear imported map","Удалить импортированную карту");
        RU.put("No imported map","Нет импортированной карты");
        RU.put("Imported map saved in private storage","Карта сохранена в закрытом хранилище");
        RU.put("Validating map...","Проверка карты…");
        RU.put("Selected map is missing; import again","Выбранная карта отсутствует; импортируйте снова");
        RU.put("Imported map saved","Импортированная карта сохранена");
        RU.put("Start server","Запустить сервер");
        RU.put("Stop server","Остановить сервер");
        RU.put("Lock admission","Закрыть вход");
        RU.put("Unlock admission","Открыть вход");
        RU.put("Player ID to remove","ID удаляемого игрока");
        RU.put("Remove player","Удалить игрока");
        RU.put("Remove player #","Удалить игрока #");
        RU.put(" without reconnect reservation?"," без резерва для переподключения?");
        RU.put("Remove","Удалить");
        RU.put("Cancel","Отмена");
        RU.put("Delete","Удалить");
        RU.put("Invalid player ID","Некорректный ID игрока");
        RU.put("Copy latest match history (JSONL)","Копировать последние матчи (JSONL)");
        RU.put("No completed matches","Нет завершённых матчей");
        RU.put("History copied","История скопирована");
        RU.put("Copy server diagnostics","Копировать диагностику сервера");
        RU.put("Diagnostics copied (no addresses or invitation keys)","Диагностика скопирована (без адресов и ключей приглашения)");
        RU.put("Export saved match history (JSONL)","Экспорт сохранённой истории матчей (JSONL)");
        RU.put("Clear saved match history","Очистить сохранённую историю матчей");
        RU.put("Permanently clear saved history?","Безвозвратно очистить сохранённую историю?");
        RU.put("All four local history segments will be deleted. Export a copy first. Exported files and the current in-memory history are not changed.","Все четыре локальных сегмента истории будут удалены. Сначала экспортируйте копию. Экспортированные файлы и текущая история в памяти не изменятся.");
        RU.put("History is append-only, up to four 1 MiB segments. No automatic deletion. Stop the server to export or clear saved history. A full or damaged journal prevents further recording; export before clearing. Copy latest exports the latest 16 records held in memory.","История дописывается, до четырёх сегментов по 1 МиБ. Автоматического удаления нет. Остановите сервер для экспорта или очистки. Заполненный или повреждённый журнал блокирует дальнейшую запись; экспортируйте его перед очисткой. Копирование последних матчей сохраняет 16 записей из памяти.");
        RU.put("Connecting to local service","Подключение к локальному сервису");
        RU.put("Stop the server and retry the storage operation","Остановите сервер и повторите операцию с хранилищем");
        RU.put("Invalid server settings","Некорректные настройки сервера");
        RU.put("Unable to start foreground server","Не удалось запустить фоновый сервер");
        RU.put("Stopped","Остановлен");
        RU.put("Starting server","Запуск сервера");
        RU.put("Stopping","Остановка");
        RU.put("Foreground start failed","Не удалось запустить фоновый сервис");
        RU.put("Invalid room settings or storage operation active","Некорректные настройки комнаты или выполняется операция с хранилищем");
        RU.put("Selected map cannot be read","Не удалось прочитать выбранную карту");
        RU.put("Selected map is invalid for this mode","Выбранная карта не подходит для режима");
        RU.put("Start failed: check port, configuration and storage","Не удалось запустить: проверьте порт, настройки и хранилище");
        RU.put("Simulation or journal failed. Copy recent history and diagnostics; export saved history before clearing or restarting.","Ошибка симуляции или журнала. Скопируйте историю и диагностику; экспортируйте сохранённую историю перед очисткой или перезапуском.");
        RU.put("Command accepted","Команда принята");
        RU.put("Command refused","Команда отклонена");
        RU.put("Local multiplayer server active","Локальный многопользовательский сервер работает");
        RU.put("Stop","Стоп");
        RU.put("Import rejected: ","Импорт отклонён: ");
        RU.put(" (previous map retained)"," (предыдущая карта сохранена)");
        RU.put("Foreground start failed: ","Не удалось запустить фоновый сервис: ");
        RU.put("Language","Язык");
        RU.put("System language","Язык системы");
        RU.put("Apply","Применить");
        RU.put("Saved history cleared","Сохранённая история очищена");
        RU.put("Saved history exported","Сохранённая история экспортирована");
        RU.put("History operation failed: ","Ошибка операции с историей: ");
        RU.put("Cannot open destination","Не удалось открыть файл назначения");
        RU.put("Cannot open map","Не удалось открыть карту");
        RU.put("Invalid map or unsupported mission","Некорректная карта или неподдерживаемая миссия");
        RU.put("Import failed","Ошибка импорта");
        RU.put("Server starting","Запуск сервера");
        RU.put("No server session yet","Сеанс сервера ещё не запускался");
    }
    static boolean russian(Locale locale){return locale!=null&&"ru".equals(locale.getLanguage());}
    static String text(String value,Locale locale){
        if(value==null||!russian(locale))return value;
        String translated=RU.get(value);return translated==null?value:translated;
    }
    static String text(String value){return text(value,effective());}
    static String[] labels(String[] values){
        String[] out=values.clone();for(int i=0;i<out.length;i++)out[i]=text(out[i]);return out;
    }
    static String status(String value){
        if(value==null||!russian(effective()))return value;
        String[] lines=value.split("\\n",-1);
        StringBuilder out=new StringBuilder(value.length()+32);
        for(int i=0;i<lines.length;i++){
            if(i>0)out.append('\n');
            String line=lines[i];
            String prefix=line.startsWith("Foreground start failed: ")?"Foreground start failed: ":line.startsWith("History operation failed: ")?"History operation failed: ":null;
            if(prefix!=null)out.append(text(prefix)).append(text(line.substring(prefix.length())));
            else out.append(text(line));
        }
        return out.toString();
    }
}
