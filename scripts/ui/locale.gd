extends RefCounted

# Keys are the English source strings, not displayed part IDs.
const RU := {
	"Test": "Тест", "Save": "Сохранить", "Load": "Загрузить", "Starter": "Шаблон", "Empty": "Пусто",
	"Orbit -": "Обзор −", "Orbit +": "Обзор +", "Zoom -": "Зум −", "Zoom +": "Зум +",
	"Undo": "Отмена", "Redo": "Повтор", "Mirror": "Симметрия", "Copy part": "Копия", "Slot": "Слот",
	"30/60 FPS": "30/60 FPS", "Shadows": "Тени", "Battle": "Бой", "Delivery": "Доставка", "Sandbox": "Песочница",
	"Block": "Блок", "Cab": "Кабина", "Motor": "Мотор", "Drive wheel": "Ведущее", "Steer wheel": "Рулевое", "Free wheel": "Свободное",
	"Armor": "Броня", "Pulse": "Импульс", "Cargo": "Груз", "Coupler": "Сцепка",
	"Place": "Поставить", "Delete": "Удалить", "Rotate": "Поворот",
	"Build": "Гараж", "Reset": "Сброс", "LEFT": "ВЛЕВО", "RIGHT": "ВПРАВО", "REVERSE": "НАЗАД", "BRAKE": "ТОРМОЗ", "GAS": "ГАЗ", "FIRE": "ОГОНЬ",
	"BUILD": "СБОРКА", "SANDBOX": "ПЕСОЧНИЦА", "BATTLE": "БОЙ", "CARGO": "ДОСТАВКА", "ON": "ВКЛ", "OFF": "ВЫКЛ",
	"Cannot place: occupied cell or construction limit.": "Нельзя поставить: клетка занята или достигнут лимит.",
	"Blueprint saved.": "Чертёж сохранён.", "Save failed.": "Ошибка сохранения.",
	"Blueprint loaded.": "Чертёж загружен.", "No valid blueprint found.": "Чертёж отсутствует или повреждён.",
	"Wheels must face along the vehicle axis in this version.": "Колёса должны смотреть вдоль оси машины.",
	"Each wheel needs a solid adjacent part.": "Каждому колесу нужна соседняя жёсткая деталь.",
	"Exactly one cab required.": "Нужна ровно одна кабина.",
	"Add a motor and at least two wheels, one driven.": "Добавьте мотор и минимум два колеса, одно ведущее.",
	"Connect all parts to the cab using solid blocks.": "Соедините все детали с кабиной жёсткими блоками.",
	"Add a %s module first.": "Сначала добавьте модуль «%s».",
	"Targets %d/3 | %.1f s%s": "Мишени %d/3 | %.1f с%s",
	"Delivery %d/%d | %.1f s%s": "Доставка %d/%d | %.1f с%s",
	" | COMPLETE": " | ГОТОВО", " | DELIVERED": " | ДОСТАВЛЕНО",
	"%.1f km/h | %d FPS | %s": "%.1f км/ч | %d FPS | %s",
	"%s | WASD / arrows / gamepad / touch | F to fire": "%s | WASD / геймпад / экран | F — огонь",
	"BUILD | %s | %s | %s | %d/24 | %d/%d | Slot %d | Mirror %s | %d FPS | Shadows %s": "СБОРКА | %s | %s | %s | %d° | %d/%d | Слот %d | Симметрия %s | %d FPS | Тени %s",
	"Sensitivity": "Чувств.", "Buttons": "Кнопки", "Settings save failed.": "Не удалось сохранить настройки.",
	"Group start": "Группа: начало", "Group copy": "Группа: копия", "Group paste": "Вставить", "Group clear": "Снять",
	"Group start set.": "Начало области задано.", "Group copied: %d": "Скопировано деталей: %d",
	"Group paste blocked.": "Вставка невозможна: занято или вне границ.", "No group copied.": "Нет скопированной группы.",
	"Export": "Экспорт", "Import": "Импорт", "Exported to %s": "Экспортировано: %s", "Import failed.": "Ошибка импорта.",
	"Settings": "Настройки", "Tools": "Инструменты",
	"Rotate X": "Поворот X", "Rotate Y": "Поворот Y", "Rotate Z": "Поворот Z", "Rotation blocked.": "Поворот невозможен.",
	"Beam 2": "Балка 2", "Beam 3": "Балка 3", "Platform": "Платформа", "Pillar": "Стойка", "Long armor": "Длинная броня",
	"Trailer hitch": "Сцепка прицепа", "Trailer demo": "Прицеп", "Assembly failed.": "Ошибка сборки машины.",
	"Wheel must belong to exactly one assembly.": "Колесо должно принадлежать одному кузову.",
	"Hitch is bypassed by rigid blocks.": "Сцепка заблокирована жёсткими блоками.",
	"Maximum four trailers per vehicle.": "Не более четырёх прицепов.",
	"Assemblies must form a connected hitch tree.": "Кузова должны образовывать связную цепь сцепок.",
	"Cab assembly requires a motor and driven wheels.": "Кузову с кабиной нужны мотор и ведущие колёса.",
	"Each trailer needs at least two wheels.": "Прицепу нужны минимум два колеса.",
	"Trailers must be unpowered in this version.": "Прицеп пока не может иметь мотор или ведущие колёса."
}

static func text(key: String, language: String) -> String:
	return RU.get(key, key) if language == "ru" else key
