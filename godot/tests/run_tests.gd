# TriSprite for Godot | Copyright (c) 2026 TriSprite contributors | MIT license
#
# Headless tests of the addon against the fixtures in tests/fixtures:
#   godot --headless --path godot --script res://tests/run_tests.gd -- <fixtures-dir>
# Exit code 0 when every check passes.
extends SceneTree

const ImportPlugin := preload("res://addons/trisprite/import_plugin.gd")

var checks := 0
var failures := 0


func check(cond: bool, msg: String) -> void:
	checks += 1
	if not cond:
		failures += 1
		printerr("FAIL: " + msg)


func _init() -> void:
	var args := OS.get_cmdline_user_args()
	var dir := args[0] if args.size() > 0 else ProjectSettings.globalize_path("res://../tests/fixtures")
	var names := []
	for f in DirAccess.get_files_at(dir):
		if f.ends_with(".trixel"):
			names.append(f.get_basename())
	names.sort()
	check(names.size() >= 12, "expected at least 12 fixtures in " + dir)

	for name in names:
		var doc := TrixelDocument.open(dir.path_join(name + ".trixel"))
		check(doc.error.is_empty(), name + ": read error: " + doc.error)
		if not doc.error.is_empty():
			continue
		check(doc.vertical == (name in ["columns_iso_cubes", "hexels_pointy"]), name + ": lattice orientation")
		var cells := doc.compose(0)
		check(doc.error.is_empty(), name + ": compose error: " + doc.error)
		_check_raster(name, doc, cells, dir.path_join(name + ".png"))
		_check_mesh_2d(name, doc, cells)
		_check_mesh_3d(name, doc, cells)
		_check_canvas(name, doc)

	_check_animation()
	_check_backends(dir)
	_check_rejections(dir)

	print(("FAILED " if failures else "OK ") + "%d/%d checks, %d fixtures" % [checks - failures, checks, names.size()])
	quit(1 if failures else 0)


# The raster equals TriSprite's PNG export (scale 16), pixel for pixel.
func _check_raster(name: String, doc: TrixelDocument, cells: PackedByteArray, png_path: String) -> void:
	var expected := Image.load_from_file(png_path)
	expected.convert(Image.FORMAT_RGBA8)
	var img := TrixelRaster.rasterize(doc.cell_shape, doc.width, doc.height, cells, 16, doc.vertical)
	check(img.get_size() == expected.get_size(), "%s: raster size %s vs PNG %s" % [name, img.get_size(), expected.get_size()])
	if img.get_size() != expected.get_size():
		return
	var a := img.get_data()
	var b := expected.get_data()
	var bad := -1
	for i in range(0, a.size(), 4):
		if a[i + 3] == 0 and b[i + 3] == 0:
			continue
		if a[i] != b[i] or a[i + 1] != b[i + 1] or a[i + 2] != b[i + 2] or a[i + 3] != b[i + 3]:
			bad = i / 4
			break
	check(bad < 0, "%s: raster differs from the PNG export at pixel %d,%d" % [name, bad % img.get_width(), bad / img.get_width()])


func _visible_cells(doc: TrixelDocument, cells: PackedByteArray) -> int:
	var n := 0
	for i in range(3, cells.size(), 4):
		n += 1 if cells[i] > 0 else 0
	return n


# One triangle per trixel (6 per hexel, 2 per square); every triangle lies
# on its cell and has the cell's color.
func _check_mesh_2d(name: String, doc: TrixelDocument, cells: PackedByteArray) -> void:
	var unit := 3.0
	var mesh := TrixelMesh.build(doc.cell_shape, doc.width, doc.height, cells, unit, true, false, doc.vertical)
	var visible := _visible_cells(doc, cells)
	if visible == 0:
		check(mesh == null, name + ": empty frame gives no mesh")
		return
	var arr := mesh.surface_get_arrays(0)
	var verts: PackedVector2Array = arr[Mesh.ARRAY_VERTEX]
	var colors: PackedColorArray = arr[Mesh.ARRAY_COLOR]
	var per_cell: int = [2, 1, 6][doc.cell_shape]
	check(verts.size() == visible * per_cell * 3, name + ": 2D mesh triangle count")
	var pivot := TrixelGeometry.world_size(doc.cell_shape, doc.width, doc.height, doc.vertical) / 2.0
	var ok := true
	for t in range(0, verts.size(), 3):
		var cen := (verts[t] + verts[t + 1] + verts[t + 2]) / 3.0 / unit + pivot
		var c := TrixelGeometry.cell_at(doc.cell_shape, cen, doc.vertical)
		var o := (c.y * doc.width + c.x) * 4
		var expected := Color8(cells[o], cells[o + 1], cells[o + 2], cells[o + 3])
		if colors[t] != expected or colors[t + 1] != expected or colors[t + 2] != expected:
			ok = false
	check(ok, name + ": every 2D triangle has the color of its cell")


# 3D: Y up, front faces clockwise from +Z, unshaded vertex-color material.
func _check_mesh_3d(name: String, doc: TrixelDocument, cells: PackedByteArray) -> void:
	var mesh := TrixelMesh.build(doc.cell_shape, doc.width, doc.height, cells, 1.0, true, true, doc.vertical)
	if mesh == null:
		return
	var verts: PackedVector3Array = mesh.surface_get_arrays(0)[Mesh.ARRAY_VERTEX]
	var ok := true
	for t in range(0, verts.size(), 3):
		var a := verts[t]; var b := verts[t + 1]; var c := verts[t + 2]
		if (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x) >= 0:
			ok = false
	check(ok, name + ": 3D triangles are clockwise seen from +Z")
	# Y up: the top row of the sprite has the largest Y.
	var aabb := mesh.get_aabb()
	var ws := TrixelGeometry.world_size(doc.cell_shape, doc.width, doc.height, doc.vertical)
	check(aabb.position.y >= -ws.y / 2.0 - 1e-4 and aabb.end.y <= ws.y / 2.0 + 1e-4, name + ": 3D mesh inside the canvas")
	var mat: StandardMaterial3D = mesh.surface_get_material(0)
	check(mat.vertex_color_use_as_albedo and mat.vertex_color_is_srgb and mat.shading_mode == BaseMaterial3D.SHADING_MODE_UNSHADED,
			name + ": 3D material uses sRGB vertex colors, unshaded")


# TrixelCanvas2D: cell_at finds every cell from its centroid, and
# set_cell/get_cell change exactly one cell.
func _check_canvas(name: String, doc: TrixelDocument) -> void:
	var canvas := TrixelCanvas2D.new()
	canvas.cell_shape = doc.cell_shape
	canvas.vertical = doc.vertical
	canvas.cell_width = doc.width
	canvas.cell_height = doc.height
	canvas.frames = [doc.compose(0)]
	canvas.unit = 5.0
	var ok := true
	for y in doc.height:
		for x in doc.width:
			var poly := canvas.cell_polygon(x, y)
			var cen := Vector2.ZERO
			for p in poly:
				cen += p / poly.size()
			if canvas.cell_at(cen) != Vector2i(x, y):
				ok = false
	check(ok, name + ": TrixelCanvas2D.cell_at finds every cell")
	check(canvas.cell_at(Vector2(-1e6, 0)) == Vector2i(-1, -1), name + ": cell_at outside")
	var before := canvas.frames[0].duplicate()
	canvas.set_cell(0, 0, Color8(1, 2, 3, 4))
	check(canvas.get_cell(0, 0) == Color8(1, 2, 3, 4), name + ": set_cell/get_cell")
	var changed := 0
	for i in before.size():
		changed += 1 if before[i] != canvas.frames[0][i] else 0
	check(changed <= 4, name + ": set_cell changes one cell only")
	canvas.free()
	_check_canvas_3d(name, doc)


func _check_canvas_3d(name: String, doc: TrixelDocument) -> void:
	var canvas := TrixelCanvas3D.new()
	canvas.cell_shape = doc.cell_shape
	canvas.vertical = doc.vertical
	canvas.cell_width = doc.width
	canvas.cell_height = doc.height
	canvas.frames = [doc.compose(0)]
	var ok := true
	for y in doc.height:
		for x in doc.width:
			var cen := Vector3.ZERO
			var poly := canvas.cell_polygon(x, y)
			for p in poly:
				cen += p / poly.size()
			if canvas.cell_at(cen) != Vector2i(x, y):
				ok = false
	check(ok, name + ": TrixelCanvas3D.cell_at finds every cell")
	var mesh: ArrayMesh = canvas.mesh
	var per := TrixelMesh.vertices_per_cell(doc.cell_shape)
	check(mesh != null and mesh.surface_get_array_len(0) == doc.width * doc.height * per,
			name + ": the 3D canvas mesh has fixed vertices for every cell")
	var x := doc.width - 1
	var y := doc.height / 2
	var before: PackedColorArray = mesh.surface_get_arrays(0)[Mesh.ARRAY_COLOR]
	canvas.set_cell(x, y, Color8(9, 8, 7, 255))
	check(canvas.mesh == mesh and canvas.get_cell(x, y) == Color8(9, 8, 7, 255), name + ": 3D set_cell keeps the mesh")
	# The dummy renderer of --headless ignores buffer updates.
	if DisplayServer.get_name() != "headless":
		var after: PackedColorArray = mesh.surface_get_arrays(0)[Mesh.ARRAY_COLOR]
		var first := (y * doc.width + x) * per
		var gpu_ok := true
		for v in after.size():
			var expected: Color = Color8(9, 8, 7, 255) if v >= first and v < first + per else before[v]
			if after[v].to_rgba32() != expected.to_rgba32():
				gpu_ok = false
		check(gpu_ok, name + ": set_cell changes exactly the vertices of its cell on the GPU")
	canvas.free()


# Playback order and finished signals, the same for both canvas nodes.
func _check_animation() -> void:
	var durations := PackedInt32Array([100, 100, 100, 100])
	var tags := [{ "name": "f", "from": 1, "to": 3, "direction": "forward" },
			{ "name": "r", "from": 0, "to": 2, "direction": "reverse" },
			{ "name": "p", "from": 0, "to": 3, "direction": "pingpong" }]
	var expected := { "f": [1, 2, 3, 1, 2, 3, 1], "r": [2, 1, 0, 2, 1, 0, 2], "p": [0, 1, 2, 3, 2, 1, 0] }
	for t in expected:
		var anim := TrixelAnimation.new()
		var f := anim.start(tags, t, 4, durations)
		var seen := [f]
		var finished := []
		for i in 6:
			f = anim.update(0.1, f, 4, durations, finished)
			seen.append(f)
		check(seen == expected[t], "animation %s plays %s (got %s)" % [t, expected[t], seen])
		# Forward and reverse wrap twice in 6 steps; ping-pong turns once (at 3).
		var ends := 1 if t == "p" else 2
		check(finished.size() == ends and finished[0] == t, "animation %s reports its end %d times" % [t, ends])
	var anim := TrixelAnimation.new()
	var f := anim.start(tags, "", 4, PackedInt32Array([100, 300, 100, 100]))
	f = anim.update(0.25, f, 4, PackedInt32Array([100, 300, 100, 100]), [])
	check(f == 1, "frame durations are used")


func _check_backends(dir: String) -> void:
	var doc := TrixelDocument.open(dir.path_join("animation.trixel"))
	var expected := { 0: "TrixelCanvas2D", 1: "MeshInstance2D", 2: "MeshInstance3D", 3: "AnimatedSprite2D",
			4: "TrixelCanvas3D" }
	for backend in expected:
		var root := ImportPlugin.build_scene(doc, { "backend": backend }, "animation")
		var cls := root.get_class()
		if root.get_script():
			cls = root.get_script().get_global_name()
		check(cls == expected[backend], "backend %d gives %s (got %s)" % [backend, expected[backend], cls])
		var scene := PackedScene.new()
		check(scene.pack(root) == OK, "backend %d scene packs" % backend)
		var copy := scene.instantiate()
		check(copy != null and copy.get_class() == root.get_class(), "backend %d scene instantiates" % backend)
		if backend == 3:
			var sf: SpriteFrames = root.sprite_frames
			check(sf.get_frame_count("default") == doc.frame_count(), "raster: default animation has every frame")
			for t in doc.tags:
				var n: int = t["to"] - t["from"] + 1
				if t["direction"] == "pingpong" and n > 2:
					n = 2 * n - 2
				check(sf.has_animation(t["name"]) and sf.get_frame_count(t["name"]) == n, "raster: tag " + t["name"])
			check(is_equal_approx(sf.get_frame_duration("default", 0) / sf.get_animation_speed("default"), doc.durations[0] / 1000.0),
					"raster: frame duration")
		if backend == 0 or backend == 4:
			check(root.frames.size() == doc.frame_count() and root.durations == doc.durations,
					"backend %d canvas keeps frames and durations" % backend)
		if copy:
			copy.free()
		root.free()


# Broken or unknown files are refused with a message (never guessed).
func _check_rejections(dir: String) -> void:
	var src := ZIPReader.new()
	src.open(dir.path_join("single_triangles.trixel"))
	var manifest := src.read_file("manifest.json").get_string_from_utf8()
	var cel := src.read_file("cels/0.bin")
	src.close()
	var bad_magic := cel.duplicate()
	bad_magic[0] = 0x58
	var short_cel := cel.slice(0, cel.size() - 1)
	var cases := {
		"newer version": [manifest.replace("\"formatVersion\": 1", "\"formatVersion\": 2"), cel],
		"unknown shape": [manifest.replace("\"triangle\"", "\"pentagon\""), cel],
		"wrong lattice": [manifest.replace("rows-v1", "hex-flat-v1"), cel],
		"bad cel magic": [manifest, bad_magic],
		"short cel": [manifest, short_cel],
		"zero width": [manifest.replace("\"width\": ", "\"width\": 0, \"x\": "), cel],
	}
	for what in cases:
		var path := OS.get_temp_dir().path_join("trisprite_reject_test.trixel")
		var zp := ZIPPacker.new()
		zp.open(path)
		zp.start_file("manifest.json"); zp.write_file(cases[what][0].to_utf8_buffer()); zp.close_file()
		zp.start_file("cels/0.bin"); zp.write_file(cases[what][1]); zp.close_file()
		zp.close()
		var doc := TrixelDocument.open(path)
		check(not doc.error.is_empty(), "refuses a file with " + what)
		DirAccess.remove_absolute(path)
	var not_zip := OS.get_temp_dir().path_join("trisprite_not_zip.trixel")
	var f := FileAccess.open(not_zip, FileAccess.WRITE)
	f.store_string("hello")
	f.close()
	check(not TrixelDocument.open(not_zip).error.is_empty(), "refuses a file that is not a ZIP")
	DirAccess.remove_absolute(not_zip)
