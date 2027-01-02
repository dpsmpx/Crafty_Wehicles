package com.dpsmpx.craftyvehicles.nativepreview;

import java.util.HashMap;
import java.util.Locale;
import java.util.Map;

// Only presentation labels. Never translate command identifiers, JSON, or journal data.
final class UiLanguage {
    private static final Map<String,String> RU=new HashMap<>();
    static {
        UiLanguageBase1.populate(RU);
        UiLanguageBase2.populate(RU);
        UiLanguageBase3.populate(RU);
        UiLanguageBase4.populate(RU);
    }
    static {
        RU.put("Touch scheme","Схема управления");
        RU.put("Two sticks","Два джойстика");
        RU.put("Movement stick and swipe","Джойстик и свайп");
        RU.put("Classic buttons","Классические кнопки");
        RU.put("Movement stick","Джойстик движения");
        RU.put("Camera stick","Джойстик камеры");
        RU.put("Mirror touch layout","Отразить раскладку по горизонтали");
        RU.put("Touch target size","Размер элементов управления");
        RU.put("Touch opacity","Непрозрачность элементов управления");
        RU.put("Precise movement stick","Плавный ход и точный поворот");
        RU.put("Brake when you release or center the movement stick","Тормозить при отпускании или возврате джойстика в центр");
        RU.put("Drive power","Тяга");
        RU.put("Steering input","Поворот");
        RU.put("Stick dead zone","Мёртвая зона джойстиков");
        RU.put("Touch camera sensitivity","Чувствительность камеры при касании");
        RU.put("Move and resize sticks and buttons with Edit control layout during a run.","В заезде нажмите «Переместить кнопки», чтобы передвинуть джойстики и кнопки или изменить их размер.");
        RU.put("Use buttons to drive and swipe to look around.","Управляйте движением кнопками. Проведите пальцем по экрану, чтобы осмотреться.");
        RU.put("Try both sticks here. Blue drives, gold aims. Drag from Fire to adjust aim, release to shoot.","Попробуйте оба джойстика здесь. Синий управляет движением, золотой — камерой. В бою ведите пальцем от кнопки огня для доводки и отпустите для выстрела.");
        RU.put("Try the blue stick here. Swipe to aim in play. Drag from Fire to adjust aim, release to shoot.","Попробуйте синий джойстик здесь. В бою наводитесь свайпом. Ведите пальцем от кнопки огня для доводки и отпустите для выстрела.");
        RU.put("The guard remembers your last position for 4 seconds. Try a quick second peek, then a delayed one.","Соперник помнит вашу последнюю позицию 4 секунды. Попробуйте выехать повторно сразу, а затем после паузы.");
        RU.put("Bots remember your last position for 4 seconds. A visible shot can prompt a push.","Боты помнят последнюю видимую позицию 4 секунды. Заметив выстрел, они могут пойти на сближение.");
        RU.put("Bot behavior","Поведение ботов");
        RU.put("Standard bots","Стандартное");
        RU.put("Learner • slow response","Новичок • медленно реагирует");
        RU.put("Brawler • closes in","Агрессор • идёт на сближение");
        RU.put("Ranged • keeps distance","Стрелок • держит дистанцию");
        RU.put("Mixed • one of each style","Разные соперники • по одному каждого типа");
        RU.put("Stationary guard • reaction time","Неподвижный соперник • время реакции");
        RU.put("Standard • 0.8 s","Стандартная • 0,8 с");
        RU.put("Slow • 1.2 s","Медленная • 1,2 с");
        RU.put("Fast • 0.25 s","Быстрая • 0,25 с");
        RU.put("Medium • 0.5 s","Средняя • 0,5 с");
        RU.put("Unknown bot profile","Неизвестный профиль бота");
        RU.put("Tank training","Танковая тренировка");
        RU.put("Tank scenario","Танковый сценарий");
        RU.put("Edit scenario • Flank","Изменить сценарий «Обход»");
        RU.put("Edit scenario • Crossroads","Изменить сценарий «Перекрёсток»");
        RU.put("Flank","Обход");
        RU.put("Crossroads","Перекрёсток");
        RU.put("Defeat the patrol and secure the position beyond the central wall in 90 seconds.","За 90 с уничтожьте патрульного и займите позицию за центральной стеной.");
        RU.put("Secure both positions in order and survive against three rivals for 45 seconds.","Займите обе позиции по порядку и продержитесь 45 с против трёх соперников.");
        RU.put("Scenario on current map","Сценарий на текущей карте");
        RU.put("Use starts, rules and patrol points saved in Map tools → Map objectives → Tank scenario.","Расстановка, условия боя и патруль берутся из раздела «Инструменты карты → Цели карты → Танковый сценарий».");
        RU.put("Tanks / Survive","Танки / Выживание");
        RU.put("Tanks / Elimination","Танки / Уничтожение");
        RU.put("Destroy all rivals before time runs out","Уничтожить всех за отведённое время");
        RU.put("Survive until time runs out","Продержаться до конца боя");
        RU.put("sec","с");
        RU.put("Play scenario","Запустить сценарий");
        RU.put("Scenario rules","Условия боя");
        RU.put("Rival start","Старт соперника");
        RU.put("Cover position","Позиция в укрытии");
        RU.put("Cover positions","Позиции");
        RU.put("Spotted","Вас видят");
        RU.put("Out of sight","Вас не видят");
        RU.put("Check routes","Проверить маршруты");
        RU.put("Remove last cover position","Убрать последнюю позицию");
        RU.put("Map tool: tank_cover","Нажмите на карту и подтвердите позицию в укрытии");
        RU.put("Keep consecutive cover positions at least 6 m apart","Отступите от старта или предыдущей позиции хотя бы на 6 м");
        RU.put("Route blocked. Check cover positions and patrol paths","Путь перекрыт. Проверьте позиции и маршрут патруля.");
        RU.put("Starts and routes checked. Moving obstacles may change the path","Старты и маршруты проверены. Подвижные препятствия могут перекрыть путь.");
        RU.put("Add up to six cover positions. Stay unseen inside each circle for 0.75 s in order.","Добавьте до шести позиций. Занимайте их по порядку. В каждом круге оставайтесь вне поля зрения врага 0,75 с.");
        RU.put("Reach the marked circle and break line of sight for 0.75 s. An orange ring means you are spotted.","Доберитесь до круга и скройтесь на 0,75 с. Оранжевое кольцо означает, что вас видят.");
        RU.put("Stay unseen in each marked circle for 0.75 s. Orange means spotted. A hollow square marks a rival’s last known position.","Если есть отмеченные круги, в каждом скройтесь от соперников на 0,75 с. Оранжевый круг означает, что вас видят. Пустой квадрат показывает последнюю известную позицию врага.");
        RU.put("Patrol point","Точка патруля");
        RU.put("Remove last rival","Убрать последнего соперника");
        RU.put("Remove last patrol point","Убрать последнюю точку патруля");
        RU.put("Clear tank scenario","Очистить танковый сценарий");
        RU.put("Undo is available in the map editor.","В редакторе карты можно отменить это действие.");
        RU.put("Place 1–3 rivals at least 6 m apart. Rivals fight each other and follow the patrol loop while searching.","Разместите от 1 до 3 соперников. Между стартами оставьте не меньше 6 м. Боты сражаются и друг с другом. Пока нет цели, они идут по круговому маршруту.");
        RU.put("Map tool: tank_rival","Нажмите на карту и подтвердите старт соперника");
        RU.put("Map tool: tank_patrol","Нажмите на карту и подтвердите точку патруля");
        RU.put("Scenario point limit reached","Достигнут предел точек сценария");
        RU.put("Keep tank starts at least 6 m apart","Оставьте между стартами хотя бы 6 м");
        RU.put("Confirm or cancel placement first","Сначала подтвердите или отмените размещение");
        RU.put("Invalid tank scenario","Ошибка в настройках танкового сценария");
        RU.put("Map changed; reopen tank scenario","Карта изменилась. Откройте сценарий снова.");
        RU.put("Tank scenario updated","Танковый сценарий обновлён");
        RU.put("Add a rival start in Map objectives first","Сначала добавьте старт соперника в разделе «Цели карты»");
        RU.put("Check tank starts and patrol points for space, terrain and obstacles","Проверьте старты и маршрут. Выберите пологую площадку вдали от границ, препятствий и глубокой воды.");
        RU.put("Survived. Try a longer round or a more aggressive rival.","Вы выжили. Увеличьте время боя или выберите более агрессивного соперника.");
        RU.put("All rivals eliminated. Try a shorter round.","Все соперники уничтожены. Попробуйте сократить время боя.");
        RU.put("Tanks / Peek from cover","Танки / Выезд из-за укрытия");
        RU.put("Tanks / Close duel","Танки / Ближняя дуэль");
        RU.put("Tanks / Last survivor","Танки / Каждый за себя");
        RU.put("Retry tank drill","Повторить тренировку");
        RU.put("Drill review","Разбор попытки");
        RU.put("Previous attempt","Предыдущая попытка");
        RU.put("Hull integrity","Прочность");
        RU.put("Hits / shots","Попадания / выстрелы");
        RU.put("Accuracy","Точность");
        RU.put("First hit","Первое попадание");
        RU.put("Rivals left","Осталось врагов");
        RU.put("Clean win. Try a faster opponent reaction.","Победа без потери прочности. Попробуйте ускорить реакцию соперника.");
        RU.put("Last survivor. Try a different mix of rivals.","Вы остались в бою одни. Попробуйте другой состав соперников.");
        RU.put("Lock a visible rival and tap Fire when the guide turns green.","Захватите видимую цель и выстрелите, когда указатель станет зелёным.");
        RU.put("Check the barrel marker and wait for a clear shot.","Проверьте положение маркера ствола и дождитесь открытой линии огня.");
        RU.put("Reverse behind the wall as soon as you fire.","Сразу после выстрела сдавайте назад за стену.");
        RU.put("Use cover to face one rival at a time.","Используйте укрытия, чтобы вести бой с одним соперником за раз.");
        RU.put("Try to win faster with the same number of shots.","Попробуйте победить быстрее за то же число выстрелов.");
        RU.put("Keep the target locked and change direction while reloading.","Удерживайте цель в захвате и меняйте направление во время перезарядки.");
        RU.put("Drive forward past the wall, fire and reverse into cover.","Выезжайте вперёд из-за стены, стреляйте и сдавайте назад в укрытие.");
        RU.put("Outmaneuver a pursuing rival at close range.","Оторвитесь от преследователя и обойдите его в ближнем бою.");
        RU.put("Three independent rivals. Be the last vehicle standing.","Три соперника сражаются каждый за себя. Останьтесь последним в бою.");
        RU.put("Rotate the camera to aim. Fire when the guide turns green. Amber means the turret is not ready.","Поворачивайте камеру для наведения. Когда линия станет зелёной, нажмите «Импульс». Жёлтая линия означает, что орудие ещё не готово.");
        RU.put("Four hits to win a duel. Two minutes. Loaner vehicles only. Your draft stays in the garage.","На бой даётся две минуты. Каждая машина выдерживает три попадания, четвёртое выводит её из строя. Все получают одинаковую технику. Ваш чертёж остаётся в гараже.");
        RU.put("Toggle minimap","Показать или скрыть мини-карту");
        RU.put("Minimap ON","Мини-карта включена");
        RU.put("Minimap OFF","Мини-карта выключена");
        RU.put("Gunner sight","Снайперский режим");
        RU.put("Exit scope","Выйти из прицела");
        RU.put("Scope ON","Снайперский режим включён");
        RU.put("Scope OFF","Обзор от третьего лица");
        RU.put("Scope unavailable","Прицел недоступен");
        RU.put("Use Gunner sight for fine aim. Swipe vertically to adjust the barrel and pinch to zoom (2–5×).","Для точного наведения включите «Снайперский режим». Двигайте пальцем вверх и вниз, чтобы изменить наклон ствола. Сводите и разводите два пальца для увеличения от 2× до 5×.");
        RU.put("Lock target","Захватить цель");
        RU.put("Release target","Сбросить цель");
        RU.put("Target locked","Цель захвачена");
        RU.put("Target released","Цель сброшена");
        RU.put("No clear target","Нет открытой цели по направлению камеры");
        RU.put("Select a turret group","Выберите группу с башней");
        RU.put("Use manual aim","Наводить вручную");
        RU.put("Aim with camera","Наводить камерой");
        RU.put("Camera aim ON","Наведение камерой включено");
        RU.put("Camera aim OFF","Наведение камерой выключено");
        RU.put("Tap Lock target to track a visible rival. The yellow marker shows the target. You still fire manually.","Направьте камеру на открытого соперника и нажмите «Захватить цель». Башня будет следить за ним. Жёлтая метка показывает цель. Стреляйте вручную.");
        RU.put("Aim by rotating the camera","Поворачивайте камеру для наведения");
        RU.put("Only group 1 is installed","Установлена только первая группа");
        RU.put("Tank training unavailable","Танковая тренировка недоступна");
        RU.put("Unknown tank drill","Неизвестная танковая тренировка");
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
        RU.put("Drop axle mount","Кронштейн опущенной оси");
        RU.put("Independent suspension mount","Крепление независимой подвески");
        RU.put("Paired axle crossmember","Поперечина парной оси");
        RU.put("Passive suspension hinge","Пассивный шарнир подвески");
        RU.put("Suspension arm carrier","Опора рычага подвески");
        RU.put("Trailing suspension arm","Продольный рычаг подвески");
        RU.put("Wheel hub bearing","Ступица колеса");
        RU.put("Powered steering pivot","Силовой шарнир руления");
        RU.put("Steering knuckle","Поворотный кулак");
        RU.put("Apply suspension settings to axle pair","Применить настройки подвески к обоим колёсам оси");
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
        {"Cover positions ","Позиции "},
        {"Holding ","Удержание "},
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
    private static String hudSegment(String segment){
        String translated=HUD_STATE.get(segment);
        if(translated==null)translated=RU.get(segment);
        if(translated!=null)return translated;
        for(String[] prefix:HUD_PREFIX)if(segment.startsWith(prefix[0]))
            return prefix[1]+segment.substring(prefix[0].length());
        return segment;
    }
    static String hud(String value,boolean russian){
        if(!russian||value==null||value.isEmpty())return value;
        StringBuilder out=new StringBuilder(value.length()+64);
        // Same delimiters and empty segments as the old two regex splits.
        // Scan once without arrays for every line and every field.
        int start=0;
        for(int i=0;i<value.length();){
            int separator=value.charAt(i)=='\n'?1:value.startsWith(" | ",i)?3:0;
            if(separator==0){++i;continue;}
            out.append(hudSegment(value.substring(start,i)));
            out.append(value,i,i+separator);
            i+=separator;start=i;
        }
        out.append(hudSegment(value.substring(start)));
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
        RU.put("Recommended vehicle","Рекомендуемая машина");
        RU.put("Preview recommended vehicle","Предпросмотр машины");
        RU.put("Your own vehicle is still allowed.","Можно использовать и собственную машину.");
        RU.put("Attach the rear winch at the loading bay; stop before unloading.","Закрепите груз задней лебёдкой на погрузочной площадке; остановитесь перед разгрузкой.");
        RU.put("Use the separate left and right pulse groups; stop beside targets.","Используйте отдельные левую и правую группы импульсных модулей; останавливайтесь рядом с целями.");
        RU.put("Use the graded bridge approaches and the shallow marked ford.","Используйте плавные въезды на мост и мелководный брод.");
        RU.put("Follow the gravel serpentine; allow the motor to cool on long climbs.","Следуйте по гравийному серпантину; давайте мотору остыть на длинных подъёмах.");
        RU.put("Follow the gravel circuit and brake before tight turns.","Следуйте по гравийной трассе и тормозите перед крутыми поворотами.");
        RU.put("Explore the clear driving corridors and vary speed with terrain.","Исследуйте свободные проезды и выбирайте скорость с учётом рельефа.");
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
        RU.put("Sand","Песок");
        RU.put("Highland basin — free exploration","Высокогорная котловина — свободная игра");
        RU.put("Water proving ground","Водный испытательный полигон");
        RU.put("Forest expedition","Лесная экспедиция");
        RU.put("Plant tree","Посадить дерево");
        RU.put("Plant solid tree","Посадить дерево с коллизией");
        RU.put("Rock outcrop","Каменный выступ");
        RU.put("Rock ridge","Скальная гряда");
        RU.put("Rock pass","Скальный перевал");
        RU.put("Woodland trail","Лесная тропа с препятствиями");
        RU.put("Plant bush","Посадить кустарник");
        RU.put("Plant grass","Посадить траву");
        RU.put("Erase plant","Удалить растение");
        RU.put("Clear vegetation","Очистить растительность");
        RU.put("Remove all plant placements? Undo is available.","Удалить все растения? Доступна отмена.");
        RU.put("Vegetation cleared","Растительность удалена");
        RU.put("Map changed; reopen vegetation settings","Карта изменилась; откройте настройки растительности снова");
        RU.put("Vegetation quality","Качество растительности");
        RU.put("Vegetation off","Растительность выключена");
        RU.put("Vegetation automatic","Автоматическая детализация");
        RU.put("Vegetation full","Полная детализация растительности");
        RU.put("Map editor always shows vegetation. Video exports use automatic vegetation.","Редактор карты всегда показывает растительность. Видеоэкспорт использует автоматическую детализацию.");
        RU.put("Forest course — free exploration","Лесной полигон — свободная игра");
        RU.put("Forest target range","Лесной огневой полигон");
        RU.put("Forest patrol — combined mission","Лесной патруль — комбинированная миссия");
        RU.put("Crossing basin — free exploration","Долина переправ — свободная игра");
        RU.put("Bridge and ford expedition","Экспедиция через мост и брод");
        RU.put("Quarry terraces — free exploration","Террасы карьера — свободная игра");
        RU.put("Quarry uphill freight","Подъём груза из карьера");
        RU.put("Desert basin — free exploration","Пустынная котловина — свободная игра");
        RU.put("Desert circuit — long course","Пустынное кольцо — длинная трасса");
        RU.put("Alpine pass — free exploration","Альпийский перевал — свободная игра");
        RU.put("Alpine ascent challenge","Испытание горным подъёмом");
        RU.put("River valley — free exploration","Речная долина — свободная игра");
        RU.put("River valley freight","Грузоперевозка через речную долину");
        RU.put("Mountain ridge expedition","Экспедиция через горный хребет");
        RU.put("Dune rally — long course","Ралли по дюнам — длинная трасса");
        RU.put("Ravine freight expedition","Грузовая экспедиция через овраг");
        RU.put("Quarry target range","Карьер — огневой полигон");
        RU.put("Outpost patrol — combined mission","Патруль заставы — комбинированная миссия");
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
        RU.put("Vehicle","Машина");
        RU.put("Automatic switches","Автопереключения");
        RU.put("Supply","Снабжение");
        RU.put("Maintenance","Техническое обслуживание");
        RU.put("Relay vehicle","Машина эстафеты");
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
        RU.put("tuning_ride_height","Дополнительная высота подвески (см)");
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
        RU.put("tracked","Гусеничное");
        RU.put("Tracked rover","Гусеничный вездеход");
        TUNING_EN.put("tracked","Tracked");
        RU.put("differential","Дифференциальное");
        RU.put("force","Силовая");
        RU.put("rotational","Вращательная");
        RU.put("tuning_note_wheel_config","Высота подвески добавляет дорожный просвет без увеличения колёс. 100% — базовое значение других параметров; отрицательное руление меняет направление. Явная ступица использует фиксированный малый ход контакта шины вместо обычной подвески. На поворотном кулаке коэффициент руления масштабирует или инвертирует целевой угол в пределах упоров.");
        RU.put("tuning_note_transmission","Прямой привод использует дорожный профиль. Для гусеничного руления установите ведущие колёса на обоих бортах одного корпуса. Чтобы развернуться на месте, отпустите газ и тормоз и удерживайте поворот.");
        RU.put("tuning_note_actuator_config","Двухполярный режим доступен только для сервопривода.");
        RU.put("tuning_note_weapon_config","Группа определяет совместное управление оружием.");
        RU.put("tuning_suspension_joint","Настройка шарнира");
        RU.put("tuning_angle_deg","Угол хода ± (°)");
        RU.put("tuning_joint_strength","Прочность соединения (%)");
        RU.put("tuning_note_suspension_joint","Пассивный шарнир: ось X. Рулевой: ось Y, питание от локальной батареи, управление рулём. Симметричные механические упоры.");
        TUNING_EN.put("tuning_suspension_joint","Joint tuning");
        TUNING_EN.put("tuning_angle_deg","Travel angle ± (°)");
        TUNING_EN.put("tuning_joint_strength","Joint strength (%)");
        TUNING_EN.put("tuning_note_suspension_joint","Passive joint: local X axis. Steering joint: local Y axis, local battery and steering input. Symmetric mechanical stops.");
        TUNING_EN.put("tuning_wheel_config","Wheel tuning");
        TUNING_EN.put("tuning_transmission","Transmission");
        TUNING_EN.put("tuning_actuator_config","Actuator tuning");
        TUNING_EN.put("tuning_weapon_config","Weapon tuning");
        TUNING_EN.put("tuning_spring","Spring stiffness (%)");
        TUNING_EN.put("tuning_travel","Suspension travel (%)");
        TUNING_EN.put("tuning_ride_height","Additional ride height (cm)");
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
        TUNING_EN.put("tuning_note_wheel_config","Ride height adds clearance without enlarging tires. 100% is the base value for the other settings; negative steering reverses the direction. An explicit hub uses fixed short tire contact compliance instead of ordinary suspension. On a powered knuckle the steering factor scales or reverses the physical hinge target within its stops.");
        TUNING_EN.put("tuning_note_transmission","Direct drive uses the road profile. Tracked steering needs drive wheels on both sides of the same body. Release throttle and brake, then steer to pivot.");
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
