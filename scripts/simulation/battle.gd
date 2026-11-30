extends Node3D

const Blueprint = preload("res://scripts/domain/blueprint.gd")
const Assembly = preload("res://scripts/simulation/assembly.gd")
const Weapons = preload("res://scripts/simulation/weapons.gd")
const Locale = preload("res://scripts/ui/locale.gd")
var player: Node3D
var enemies: Array = []
var weapons: Node3D
var elapsed := 0.0
var finished := false
var failed := false
var language := "en"

func setup(owner_assembly: Node3D) -> void:
	player = owner_assembly
	weapons = Weapons.new()
	add_child(weapons)
	weapons.register_assembly(player)
	for point in [Vector3(-9,1.6,19), Vector3(9,1.6,27)]:
		var model = Blueprint.new()
		model.starter()
		model.add(Vector3i(0,1,1), "turret")
		model.add(Vector3i(1,1,1), "armor")
		var enemy := Assembly.new()
		add_child(enemy)
		if enemy.setup(model, point):
			enemy.driver.rotation.y = PI
			weapons.register_assembly(enemy)
			enemies.append(enemy)

func live_enemies() -> Array:
	var result: Array = []
	for enemy in enemies:
		if not enemy.combat_disabled() and enemy.driver.global_position.y > -10:
			result.append(enemy)
	return result

func aim_point() -> Vector3:
	var point: Vector3 = player.driver.global_position + player.driver.global_basis.z * 40
	var best := INF
	for enemy in live_enemies():
		var target: Vector3 = enemy.driver.to_global(Vector3(0,1,0))
		var distance: float = target.distance_squared_to(player.driver.global_position)
		if distance < best:
			point = target
			best = distance
	return point

func tick(delta: float, firing: bool, group: int=0) -> void:
	if finished or failed:
		return
	elapsed += delta
	weapons.advance(delta)
	for enemy in enemies:
		enemy.step_damage(delta)
	if player.combat_disabled():
		failed = true
		return
	var live := live_enemies()
	if live.is_empty():
		finished = true
		return
	weapons.fire_assembly(player, live, [], aim_point(), delta, firing,group)
	for enemy in enemies:
		if not live.has(enemy):
			enemy.apply_input(0, 0, true)
			continue
		var body: VehicleBody3D = enemy.driver
		var target: Vector3 = player.driver.to_global(Vector3(0,1,0))
		var offset := body.to_local(target)
		var distance := Vector2(offset.x, offset.z).length()
		var heading := atan2(offset.x, offset.z)
		var steer := clampf(-heading * 1.6, -1.0, 1.0)
		var throttle := 0.65 if distance > 11.0 else (0.25 if distance > 6.0 else 0.0)
		enemy.apply_input(throttle, steer, distance < 6.0)
		weapons.fire_assembly(enemy, [player], [], target, delta, elapsed > 2.0 and distance < 35.0)

func reload(group: int=0) -> void:
	weapons.reload_all(player,group)

func summary() -> String:
	var result := Locale.text(" | VICTORY", language) if finished else (Locale.text(" | DEFEAT", language) if failed else "")
	return Locale.text("Enemies %d/%d | Ammo %s%s", language) % [live_enemies().size(), enemies.size(), weapons.ammo_summary(player), result]
