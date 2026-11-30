extends Node3D
# Each bucket represents one immutable mesh + material color. A part is
# represented by the same primitive transforms used by PartVisuals.part().
const Visuals=preload("res://scripts/ui/part_visuals.gd")
const Catalog=preload("res://scripts/domain/catalog.gd")
static var templates: Dictionary={}
var buckets: Dictionary={}
var primitive_count:=0
var rebuild_count:=0

static func runtime_batchable(kind: String) -> bool:
	return not Catalog.is_wheel(kind) and kind!="lamp" and not Catalog.TYPES[kind].get("weapon",false)

static func describe(kind: String,paint: int=0) -> Array:
	var key:=kind+":"+str(paint)
	if not templates.has(key):
		var root:=Visuals.part(kind,paint)
		var items: Array=[]
		collect(root,Transform3D.IDENTITY,items)
		root.free()
		templates[key]=items
	return templates[key]

static func collect(node: Node3D, parent_pose: Transform3D, items: Array) -> void:
	var pose:=parent_pose*node.transform
	if node is MeshInstance3D:
		var mat: StandardMaterial3D=node.material_override
		items.append({"mesh":node.mesh,"color":mat.albedo_color,"pose":pose,"shadow":node.cast_shadow})
	for child in node.get_children():
		if child is Node3D:
			collect(child,pose,items)

# records: stable part id -> {kind, pose}, relative to this batch's parent.
# Reuses untouched MultiMesh resources; only changed buckets are rewritten.
func sync(records: Dictionary) -> void:
	var wanted: Dictionary={}
	var ids: Array=records.keys()
	ids.sort()
	var count:=0
	for id in ids:
		var entry: Dictionary=records[id]
		var base: Transform3D=entry["pose"]
		for primitive in describe(entry["kind"],entry.get("paint",0)):
			var mesh: Mesh=primitive["mesh"]
			var color: Color=primitive["color"]
			var key: String=str(mesh.get_instance_id())+":"+str(color)+":"+str(primitive["shadow"])
			if not wanted.has(key):
				wanted[key]={"mesh":mesh,"color":color,"shadow":primitive["shadow"],"poses":[]}
			wanted[key]["poses"].append(base*primitive["pose"])
			count+=1
	for key in buckets.keys():
		if not wanted.has(key):
			var old: Node3D=buckets[key]["node"]
			remove_child(old)
			old.queue_free()
			buckets.erase(key)
	for key in wanted:
		var data: Dictionary=wanted[key]
		var poses: Array=data["poses"]
		if buckets.has(key) and buckets[key]["poses"]==poses:
			continue
		var node: MultiMeshInstance3D
		if buckets.has(key):
			node=buckets[key]["node"]
		else:
			node=MultiMeshInstance3D.new()
			node.material_override=Visuals.material(data["color"])
			node.cast_shadow=data["shadow"]
			add_child(node)
		var multi:=MultiMesh.new()
		multi.transform_format=MultiMesh.TRANSFORM_3D
		multi.mesh=data["mesh"]
		multi.instance_count=poses.size()
		var bounds: AABB=poses[0]*multi.mesh.get_aabb()
		for i in range(poses.size()):
			var pose: Transform3D=poses[i]
			multi.set_instance_transform(i,pose)
			if i>0:
				bounds=bounds.merge(pose*multi.mesh.get_aabb())
		multi.custom_aabb=bounds.grow(0.01)
		node.multimesh=multi
		buckets[key]={"node":node,"poses":poses}
		rebuild_count+=1
	primitive_count=count

func batch_count() -> int:
	return buckets.size()
