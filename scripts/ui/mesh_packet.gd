extends RefCounted
# Renderer-neutral, indexed triangle streams grouped by the exact material
# and shadow state. Construct once on topology changes, never per frame.
# SurfaceTool is the current packing adapter; the output is plain mesh arrays.
const Parts=preload("res://scripts/ui/part_batch.gd")

static func collect(records: Dictionary) -> Dictionary:
	var groups: Dictionary={}
	var ids:=records.keys()
	ids.sort()
	for id in ids:
		var record: Dictionary=records[id]
		var base: Transform3D=record["pose"]
		for primitive in Parts.describe(record["kind"],record.get("paint",0)):
			var color: Color=primitive["color"]
			var key:=str(color)+":"+str(primitive["shadow"])
			if not groups.has(key):
				groups[key]={"color":color,"shadow":primitive["shadow"],"rows":[]}
			groups[key]["rows"].append({"mesh":primitive["mesh"],"pose":base*primitive["pose"]})
	return groups

static func pack(rows: Array) -> Array:
	var tool:=SurfaceTool.new()
	tool.begin(Mesh.PRIMITIVE_TRIANGLES)
	for row in rows:
		var mesh: Mesh=row["mesh"]
		var pose: Transform3D=row["pose"]
		# Static chassis consists of rigid, positive-determinant part rotations.
		# Do not flatten scaled weapons/lamps or any animated wheel.
		for i in range(mesh.get_surface_count()):
			tool.append_from(mesh,i,pose)
	return tool.commit_to_arrays()
