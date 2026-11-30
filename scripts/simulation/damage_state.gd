extends RefCounted

const Catalog = preload("res://scripts/domain/catalog.gd")
var health: Dictionary = {}
var maximum: Dictionary = {}
var kinds: Dictionary = {}

func register_part(id: int, kind: String) -> void:
	var hp := Catalog.durability(kind)
	health[id] = hp
	maximum[id] = hp
	kinds[id] = kind

func hit(id: int, amount: float) -> bool:
	if not health.has(id) or health[id] <= 0.0 or not is_finite(amount) or amount <= 0.0:
		return false
	health[id] = maxf(0.0, float(health[id]) - amount * Catalog.damage_multiplier(kinds[id]))
	return health[id] <= 0.0

func ratio(id: int) -> float:
	return float(health.get(id, 0.0)) / maxf(float(maximum.get(id, 1.0)), 1.0)

func total_ratio() -> float:
	var hp := 0.0
	var max_hp := 0.0
	for id in maximum:
		hp += float(health[id])
		max_hp += float(maximum[id])
	return hp / maxf(max_hp, 1.0)

func cargo_ratio() -> float:
	var hp := 0.0
	var max_hp := 0.0
	for id in kinds:
		if Catalog.TYPES[kinds[id]].get("cargo", false):
			hp += float(health[id])
			max_hp += float(maximum[id])
	return hp / maxf(max_hp, 1.0)

func lose(id: int) -> void:
	if health.has(id):
		health[id] = 0.0
