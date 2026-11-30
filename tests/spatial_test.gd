extends SceneTree
const Blueprint = preload("res://scripts/domain/blueprint.gd")
const Orientation = preload("res://scripts/domain/orientation.gd")
const Commands = preload("res://scripts/domain/build_commands.gd")
const Group = preload("res://scripts/domain/group_clipboard.gd")
const Factory = preload("res://scripts/simulation/vehicle_factory.gd")
var failures := 0

func check(ok: bool, description: String) -> void:
	if not ok:
		push_error(description)
		failures += 1

func _initialize() -> void:
	check(Orientation.bases.size() == 24, "24 orientations")
	for id in range(24):
		var basis := Orientation.basis(id)
		check(is_equal_approx(basis.determinant(), 1.0), "proper rotation")
		check(Orientation.index_of(basis) == id, "unique rotation")
		check(Orientation.mirrored(Orientation.mirrored(id)) == id, "mirror involution")
		for axis in [Vector3.RIGHT, Vector3.UP, Vector3.BACK]:
			var turn := id
			for i in range(4):
				turn = Orientation.turn(turn, axis)
			check(turn == id, "four turns restore original")
	var model = Blueprint.new()
	check(model.add(Vector3i.ZERO, "beam_3"), "add beam")
	check(model.has_cell(Vector3i(0,0,2)), "beam tip occupied")
	check(not model.add(Vector3i(0,0,2), "block"), "reject tip overlap")
	check(not model.add(Vector3i(0,0,15), "beam_3"), "reject out-of-bounds tip")
	check(model.add(Vector3i(1,0,0), "block"), "blocking neighbor")
	check(not model.rotate(Vector3i.ZERO), "blocked rotation atomic")
	check(model.has_cell(Vector3i(0,0,2)), "blocked rotation preserved")
	model.remove(Vector3i(1,0,0))
	check(model.rotate(Vector3i.ZERO), "rotate beam")
	check(model.has_cell(Vector3i(2,0,0)), "rotated tip occupied")
	check(model.remove(Vector3i(2,0,0)) and model.parts.is_empty(), "remove by tip")
	check(model.decode({"schema":1,"parts":[{"id":1,"kind":"block","yaw":3,"cell":[0,0,0]}]}), "legacy decode")
	check(model.encode()["schema"] == 5, "schema upgraded")
	model.clear()
	check(Commands.place(model, Vector3i(3,0,0), "beam_2", 1, true), "mirrored beams")
	check(model.has_cell(Vector3i(4,0,0)) and model.has_cell(Vector3i(-4,0,0)), "mirrored footprints")
	check(not Commands.place(model, Vector3i(1,0,2), "platform", 0, true), "reject mirror footprint overlap")
	check(model.parts.size() == 2, "mirror placement atomic")
	var group = Group.new()
	group.copy_box(model, Vector3i(-4,0,0), Vector3i(4,0,0))
	check(group.paste(model, Vector3i(-4,0,5)), "group multicell paste")
	var copy = Blueprint.new()
	check(copy.decode(model.encode()) and copy.occupied == model.occupied, "schema 5 roundtrip")
	model.clear()
	model.add(Vector3i.ZERO, "beam_3")
	var body := Factory.create(model)
	check(is_equal_approx(body.center_of_mass.z, 1.0), "beam center of mass")
	body.free()
	print("Spatial failures: ", failures)
	quit(0 if failures == 0 else 1)
