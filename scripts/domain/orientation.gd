extends RefCounted

# Stable ordering: 0..3 retain legacy yaw; remaining orientations are fixed by
# the ordered up and forward axes below. Integer axes avoid floating drift.
static var bases: Array[Basis] = make_bases()

static func make_bases() -> Array[Basis]:
	var result: Array[Basis] = []
	for yaw in range(4):
		var forward := Vector3.BACK.rotated(Vector3.UP, yaw * PI / 2.0).round()
		result.append(Basis(Vector3.UP.cross(forward), Vector3.UP, forward))
	for up in [Vector3.DOWN, Vector3.RIGHT, Vector3.LEFT, Vector3.BACK, Vector3.FORWARD]:
		for forward in [Vector3.BACK, Vector3.RIGHT, Vector3.FORWARD, Vector3.LEFT, Vector3.UP, Vector3.DOWN]:
			if absf(up.dot(forward)) < 0.1:
				result.append(Basis(up.cross(forward), up, forward))
	return result

static func basis(id: int) -> Basis:
	return bases[id]

static func index_of(value: Basis) -> int:
	for i in range(bases.size()):
		if bases[i].x.is_equal_approx(value.x) and bases[i].y.is_equal_approx(value.y) and bases[i].z.is_equal_approx(value.z):
			return i
	return -1

static func turn(id: int, axis: Vector3, direction: int = 1) -> int:
	return index_of(Basis(axis, direction * PI / 2.0) * basis(id))

static func mirrored(id: int) -> int:
	var reflection := Basis(Vector3.LEFT, Vector3.UP, Vector3.BACK)
	return index_of(reflection * basis(id) * reflection)
