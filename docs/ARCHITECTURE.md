# Архитектура

- domain: чистая модель чертежа, каталог данных, проверка границ/ориентаций/типов, граф соседей, команды редактирования. Без Node3D, физики или UI в формате данных.
- persistence: ограниченный JSON, версия схемы, проверка перед применением; UI не загружает произвольные сцены или скрипты.
- simulation: сборщик из снимка чертежа; физическое тело не является сохранением. Для MVP VehicleBody3D с compound box shapes, raycast wheels. Следующий backend: граф жёстких кластеров и модулей, соединения, собственная подвеска, отделение при разрушении. Интерфейс ввода throttle/steer/brake, reset, telemetry, одинаков для будущего сетевого хоста. Единицы СИ условно, +Z вперёд.
- presentation: отдельные визуальные ресурсы, камера, HUD, конструктор; процедурные low-poly меши без внешних ассетов для MVP.
- session: локальный координатор editor/test, сохраняет исходный чертёж; позднее режимы через интерфейс правил и события.
- input: нормализованное состояние, touch/keyboard/gamepad; последующая перенастройка не должна затрагивать симуляцию.
- network (позднее): версия протокола, идентификатор сессии/игрока, авторитетный хост, команды с ревизиями, snapshots, интерполяция; отдельный транспорт ENet. Никакой сетевой детерминированности Godot не предполагается.
- tests: headless tests домена и smoke сцены, Android CI export + ручная приёмка. Все исходники и документы версионируются; сторонние ассеты с явной лицензией.

Структура: project.godot, scenes/, scripts/domain/, scripts/simulation/, scripts/persistence/, scripts/ui/, tests/, docs/, .github/workflows/.
Первый MVP использует упрощённые одноклеточные детали, adjacency graph по шести соседям. Для многоклеточных деталей, произвольных портов и 24 ориентаций расширяется каталог/валидатор; сохранения мигрируют. Ввод/вывод чертежа и интерфейс симуляции отделены от backend.

## Combat and logistics extensions
Part catalog fields include armor, weapon (abstract game damage/cooldown/range), cargo mass and coupler role. Blueprint remains immutable during a run. Mode runtime owns scores, checkpoints, target health and timers. Vehicle backend exposes weapon mounts; later damage graph maps hits to stable part IDs, splits rigid clusters and disables affected systems. Host validates commands, hits and cargo delivery. Trailer is a distinct assembly linked by a physical coupler; cargo attachment and integrity are runtime state, not a mutation of the blueprint. Mode-specific UI and rules consume the same vehicle session. Initial battle range uses static destructible targets, not full opponents or vehicle damage. Initial delivery uses secured cargo modules, not articulated trailers yet.
