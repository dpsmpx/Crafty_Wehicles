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

### Blueprint schema 2
Anchor coordinates remain stable; the historical yaw field now stores an orientation index (0..23, first four unchanged). A derived occupancy map expands catalog footprints. Schema 1 imports with legacy orientation range. Shape center, orientation and mass are consumed by simulation, UI and weapon mounts. Structural adjacency is based on touching occupied faces, not anchor distance; typed ports are a subsequent layer. Mirror uses reflection conjugation for footprints symmetric in local X. Wheel backend remains upright-only. Group copy selects anchors within a box and preserves complete parts, even when their footprint extends outside it.

### Articulated assemblies
Connections derives rigid groups from face contacts; wheels attach to one group and never bridge groups. Opposed coupler/trailer_hitch local +Z ports create articulated edges. Plan validates a connected tree rooted at the cab, with a powered tractor and up to four unpowered wheeled trailers. Assembly owns all bodies/joints and input propagation; the cab body is the camera target. Each body retains blueprint-local coordinates, and pin joints attach at the midpoint of the two port cells. Cargo checkpoints use world-space positions of every cargo module. The blueprint remains unchanged on reset and exit. General port definitions and breakable constraints will extend this model.

### Runtime damage
DamageState owns health keyed by blueprint part ID. VehicleFactory exposes part nodes and adjacency; Assembly removes failed modules and components cut off from the retained root, recomputes mass/center/drive/cargo and spawns bounded physical fragments. Current impact estimate uses velocity loss and contact count, not exact contact impulses. Hitch links retain endpoints and allow manual recoupling only near aligned stopped anchors; destroyed links cannot be repaired in-run. Cargo integrity includes destroyed and detached cargo. This runtime does not mutate the blueprint. Rigid debris is currently per-part, with a hard cap; grouped fragment assembly is future work.

### Combat runtime
Weapons tracks per-body/per-part magazine, reserve, cooldown, reload and turret yaw; uses live weapon mounts, bounded transient traces and damage queues. Battle owns AI assemblies and objective state, with the player's assembly external to it. Range and arena share the runtime; source blueprints remain unchanged. Turret aiming is horizontal auto-tracking; fixed weapons respect placement orientation. AI uses simple steering pursuit. Hit mapping currently uses nearest runtime footprint; wheel ray collisions are not separate shapes yet.

### Electrical runtime
Energy owns finite charge by stable part ID, derived connected components of adjacent conductive modules per rigid body, transient per-tick generation, deterministic allocation (motors before lamps, ascending IDs) and surplus recharge. Switch changes and detached modules invalidate topology. Conventional propulsion remains independent. Physical modules and their electrical runtime do not alter source blueprints. Current generator supply is abstract unlimited fuel; batteries start charged at each test. All switches toggle together and electrical ports are all-face. Future mechanisms consume through the same energy API.

### Actuator links
The articulation tree supports hitch, servo and piston edges. An actuator base and opposed head define the split; the base must be nearer the cab. Up to eight total links (four hitches), wheel-less mechanism clusters allowed. Hinge axis is base local Y; slider travel is base local Z, with equal/opposite bounded forces. Each actuator consumes its base circuit's energy, scaling drive by supply and durability. Target and measured pose are runtime-only. Manual hitch control excludes mechanisms; destroyed endpoints release constraints. No power crosses an articulated joint.

### Logistics runtime
Logistics owns a separate rigid cargo body, mission checkpoints, and a selected equipment port defined by stable part ID. The assembly invokes equipment within the energy tick before surplus recharge. Gripper uses a locked 6DOF constraint; winch uses bounded unilateral spring-damper tension and power-limited cable length adjustment. Acquisition checks reach, facing and unobstructed ray to cargo. Destroyed equipment releases its attachment. Delivery uses crate world position and requires release plus stationary dwell at the final zone. One crate and one attachment keep the initial physical budget bounded. No blueprint mutation.
