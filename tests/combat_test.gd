extends SceneTree
const Blueprint = preload("res://scripts/domain/blueprint.gd")
const Assembly = preload("res://scripts/simulation/assembly.gd")
const Weapons = preload("res://scripts/simulation/weapons.gd")
const Battle = preload("res://scripts/simulation/battle.gd")
var failures := 0

func check(ok: bool, description: String) -> void:
	if not ok:
		push_error(description)
		failures += 1

func _initialize() -> void:
	call_deferred("run_test")

func run_test() -> void:
	var design = Blueprint.new()
	design.starter()
	design.add(Vector3i(0,1,1), "pulse")
	var player := Assembly.new()
	root.add_child(player)
	if not player.setup(design, Vector3(0,3,0)):
		quit(1)
		return
	player.driver.freeze = true
	var enemy_design = Blueprint.new()
	enemy_design.starter()
	var enemy := Assembly.new()
	root.add_child(enemy)
	if not enemy.setup(enemy_design, Vector3(0,3,8)):
		quit(1)
		return
	enemy.driver.freeze = true
	var weapons := Weapons.new()
	root.add_child(weapons)
	weapons.register_assembly(player)
	for i in range(3):
		await physics_frame
	var aim := Vector3(0,4,8)
	var hp: float = enemy.damage.total_ratio()
	weapons.fire_assembly(player, [enemy], [], aim, 0.1, true)
	enemy.step_damage(0.1)
	check(weapons.shots == 1 and weapons.hits == 1 and enemy.damage.total_ratio() < hp, "real ray damages vehicle")
	weapons.fire_assembly(player, [enemy], [], aim, 0.1, true)
	check(weapons.shots == 1, "cooldown")
	weapons.reload_all(player)
	weapons.advance(2.0)
	check(weapons.ammo_summary(player) == "8 / 39", "reload conserves ammunition")
	var gun: int = design.parts[Vector3i(0,1,1)]["id"]
	player.hit_part(player.driver, gun, 10000.0)
	weapons.fire_assembly(player, [enemy], [], aim, 1.0, true)
	check(weapons.shots == 1, "destroyed weapon cannot fire")
	var arena := Battle.new()
	root.add_child(arena)
	arena.setup(player)
	check(arena.enemies.size() == 2, "two AI cars")
	for opponent in arena.enemies:
		var cab: int = -1
		for id in opponent.driver.get_meta("runtime_parts"):
			if opponent.driver.get_meta("runtime_parts")[id]["kind"] == "cab":
				cab = id
		opponent.hit_part(opponent.driver, cab, 10000.0)
	arena.tick(0.1, false)
	check(arena.finished and not arena.failed, "victory after opponents disabled")
	print("Combat failures: ", failures)
	quit(0 if failures == 0 else 1)
