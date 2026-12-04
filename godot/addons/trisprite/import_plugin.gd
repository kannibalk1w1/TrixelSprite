# TriSprite for Godot | Copyright (c) 2026 TriSprite contributors | MIT license
#
# Imports .trixel files as scenes. The backend option picks the node:
#   Dynamic 2D  TrixelCanvas2D: native triangles, frames and tags, per-cell
#               access at runtime (get_cell, set_cell, cell_at).
#   Mesh 2D     MeshInstance2D with one frame as a static mesh.
#   Mesh 3D     MeshInstance3D with one frame as a static mesh (XY plane).
#   Raster 2D   AnimatedSprite2D: frames rendered to textures, tags as
#               animations.
#   Dynamic 3D  TrixelCanvas3D: like Dynamic 2D, as a MeshInstance3D in the
#               XY plane (Y up).
@tool
extends EditorImportPlugin

enum Backend { DYNAMIC_2D, MESH_2D, MESH_3D, RASTER_2D, DYNAMIC_3D }


func _get_importer_name() -> String:
	return "trisprite.trixel"


func _get_visible_name() -> String:
	return "TriSprite Trixel"


func _get_recognized_extensions() -> PackedStringArray:
	return PackedStringArray(["trixel"])


func _get_save_extension() -> String:
	return "scn"


func _get_resource_type() -> String:
	return "PackedScene"


func _get_priority() -> float:
	return 1.0


func _get_import_order() -> int:
	return 0


func _get_preset_count() -> int:
	return 1


func _get_preset_name(_preset_index: int) -> String:
	return "Default"


func _can_import_threaded() -> bool:
	return false


func _get_import_options(_path: String, _preset_index: int) -> Array[Dictionary]:
	return [
		{ "name": "backend", "default_value": Backend.DYNAMIC_2D,
			"property_hint": PROPERTY_HINT_ENUM, "hint_string": "Dynamic 2D,Mesh 2D,Mesh 3D,Raster 2D,Dynamic 3D" },
		{ "name": "centered", "default_value": true },
		{ "name": "unit_2d", "default_value": 8.0,
			"property_hint": PROPERTY_HINT_RANGE, "hint_string": "0.01,256,0.01,or_greater" },
		{ "name": "unit_3d", "default_value": 0.05,
			"property_hint": PROPERTY_HINT_RANGE, "hint_string": "0.0001,10,0.0001,or_greater" },
		{ "name": "raster_scale", "default_value": 8,
			"property_hint": PROPERTY_HINT_RANGE, "hint_string": "1,256,1" },
		{ "name": "frame", "default_value": 0,
			"property_hint": PROPERTY_HINT_RANGE, "hint_string": "0,65535,1" },
		{ "name": "autoplay", "default_value": "" },
	]


func _get_option_visibility(_path: String, option_name: StringName, options: Dictionary) -> bool:
	var b: int = options.get("backend", Backend.DYNAMIC_2D)
	match str(option_name):
		"unit_2d": return b == Backend.DYNAMIC_2D or b == Backend.MESH_2D
		"unit_3d": return b == Backend.MESH_3D or b == Backend.DYNAMIC_3D
		"raster_scale": return b == Backend.RASTER_2D
		"frame": return b == Backend.MESH_2D or b == Backend.MESH_3D
		"autoplay": return b == Backend.DYNAMIC_2D or b == Backend.RASTER_2D or b == Backend.DYNAMIC_3D
	return true


func _import(source_file: String, save_path: String, options: Dictionary,
		_platform_variants: Array[String], _gen_files: Array[String]) -> Error:
	var doc := TrixelDocument.open(ProjectSettings.globalize_path(source_file))
	if not doc.error.is_empty():
		push_error("TriSprite: %s: %s" % [source_file, doc.error])
		return ERR_FILE_CORRUPT
	var root := build_scene(doc, options, source_file.get_file().get_basename())
	if root == null:
		push_error("TriSprite: %s: %s" % [source_file, doc.error])
		return ERR_INVALID_DATA
	var scene := PackedScene.new()
	var err := scene.pack(root)
	root.free()
	if err != OK:
		return err
	return ResourceSaver.save(scene, "%s.%s" % [save_path, _get_save_extension()])


## Builds the node tree for a document. Also used by the tests. Returns
## null (and sets doc.error) when a frame cannot be composed.
static func build_scene(doc: TrixelDocument, options: Dictionary, name: String) -> Node:
	var backend: int = options.get("backend", Backend.DYNAMIC_2D)
	var centered: bool = options.get("centered", true)
	var composed: Array[PackedByteArray] = []
	for f in doc.frame_count():
		composed.append(doc.compose(f))
		if not doc.error.is_empty():
			return null
	var tags: Array[Dictionary] = []
	for t in doc.tags:
		tags.append(t.duplicate())
	var frame := clampi(int(options.get("frame", 0)), 0, doc.frame_count() - 1)
	var root: Node

	match backend:
		Backend.MESH_2D:
			var mi := MeshInstance2D.new()
			mi.mesh = TrixelMesh.build(doc.cell_shape, doc.width, doc.height, composed[frame],
					float(options.get("unit_2d", 8.0)), centered, false, doc.vertical)
			root = mi
		Backend.MESH_3D:
			var mi := MeshInstance3D.new()
			mi.mesh = TrixelMesh.build(doc.cell_shape, doc.width, doc.height, composed[frame],
					float(options.get("unit_3d", 0.05)), centered, true, doc.vertical)
			root = mi
		Backend.RASTER_2D:
			var spr := AnimatedSprite2D.new()
			spr.sprite_frames = _sprite_frames(doc, composed, int(options.get("raster_scale", 8)))
			spr.centered = centered
			spr.texture_filter = CanvasItem.TEXTURE_FILTER_NEAREST
			spr.animation = &"default"
			var autoplay := str(options.get("autoplay", ""))
			if not autoplay.is_empty():
				if spr.sprite_frames.has_animation(autoplay):
					spr.animation = StringName(autoplay)
					spr.autoplay = autoplay
				else:
					push_warning("TriSprite: %s has no tag \"%s\" (autoplay)" % [name, autoplay])
			root = spr
		Backend.DYNAMIC_3D:
			var canvas := TrixelCanvas3D.new()
			_setup_canvas(canvas, doc, composed, tags, centered, float(options.get("unit_3d", 0.05)), options, name)
			root = canvas
		_:
			var canvas := TrixelCanvas2D.new()
			_setup_canvas(canvas, doc, composed, tags, centered, float(options.get("unit_2d", 8.0)), options, name)
			root = canvas

	root.name = name.validate_node_name()
	root.set_meta("trisprite_cell_shape", doc.cell_shape)
	root.set_meta("trisprite_vertical", doc.vertical)
	root.set_meta("trisprite_size", Vector2i(doc.width, doc.height))
	return root


## Shared setup of TrixelCanvas2D and TrixelCanvas3D.
static func _setup_canvas(canvas: Node, doc: TrixelDocument, composed: Array[PackedByteArray],
		tags: Array[Dictionary], centered: bool, unit: float, options: Dictionary, name: String) -> void:
	canvas.cell_shape = doc.cell_shape
	canvas.vertical = doc.vertical
	canvas.cell_width = doc.width
	canvas.cell_height = doc.height
	canvas.frames = composed
	canvas.durations = doc.durations
	canvas.tags = tags
	canvas.unit = unit
	canvas.centered = centered
	canvas.autoplay = str(options.get("autoplay", ""))
	if not canvas.autoplay.is_empty() and not doc.tags.any(func(t): return t["name"] == canvas.autoplay):
		push_warning("TriSprite: %s has no tag \"%s\" (autoplay)" % [name, canvas.autoplay])
	canvas.playing = doc.frame_count() > 1


## Every frame rendered once; "default" plays all frames, and each tag is
## an animation (reverse and ping-pong are unrolled into frame lists).
static func _sprite_frames(doc: TrixelDocument, composed: Array[PackedByteArray], scale: int) -> SpriteFrames:
	var textures := []
	for f in composed.size():
		var img := TrixelRaster.rasterize(doc.cell_shape, doc.width, doc.height, composed[f], scale, doc.vertical)
		textures.append(ImageTexture.create_from_image(img))
	var sf := SpriteFrames.new()   # has an empty "default" animation
	var anims := { "default": range(composed.size()) }
	for t in doc.tags:
		var order: Array = range(t["from"], t["to"] + 1)
		if t["direction"] == "reverse":
			order.reverse()
		elif t["direction"] == "pingpong" and order.size() > 2:
			var back := order.slice(1, order.size() - 1)
			back.reverse()
			order.append_array(back)
		if not t["name"].is_empty() and t["name"] != "default":
			anims[t["name"]] = order
	for anim in anims:
		if not sf.has_animation(anim):
			sf.add_animation(anim)
		# Speed 1000 frames per second, so a frame's duration is in ms.
		sf.set_animation_speed(anim, 1000.0)
		sf.set_animation_loop(anim, true)
		for f in anims[anim]:
			sf.add_frame(anim, textures[f], doc.durations[f])
	return sf
