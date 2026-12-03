# TriSprite for Godot | Copyright (c) 2026 TriSprite contributors | MIT license
#
# Trixels and hexels on a sphere.
#
# The triangle lattice folds onto an icosahedron: its 20 faces are big
# triangles of N x N trixels. Laid flat, the faces form a net (5 caps, a
# band of 10, 5 caps), and the net is an ordinary trixel sprite. Each trixel
# vertex is placed on its face with barycentric coordinates and pushed out
# to the unit sphere (a geodesic sphere).
#
# Hexels (6 trixels around a lattice vertex) give a Goldberg sphere: all
# hexagons, except 12 pentagons at the corners of the icosahedron, where
# only 5 faces meet. N is a multiple of 3, so these corners are hexel
# centres.
#
# Keys: T trixels, H hexels, +/- subdivision, G grid, 1-6 paint colour.
# Drag to turn the sphere; click (sphere or net) to paint.
extends Node3D

const PAINT := [Color("#e04848"), Color("#f0c040"), Color("#40c070"), Color("#4080e0"), Color("#a050d0"), Color("#f4f4f4")]
const SIZES := [3, 6, 9, 12, 18, 24]

var n := 9                 # trixels per icosahedron edge (multiple of 3)
var hex_mode := false
var show_grid := true
var paint := 0

# One entry per trixel on the sphere.
var tri_net := []          # Vector2i net cell
var tri_verts := []        # [Vector3, Vector3, Vector3] on the unit sphere
var tri_hex := PackedInt32Array()
var tri_colors := PackedColorArray()
var hex_colors := PackedColorArray()
var hex_sizes := PackedInt32Array()
var net_index := {}        # Vector2i -> trixel index
var net_w := 0
var net_h := 0
var b0 := 0                # lattice row offset of the net

var planet := MeshInstance3D.new()
var grid := MeshInstance3D.new()
var camera := Camera3D.new()
var net_canvas := TrixelCanvas2D.new()
var net_lines := Node2D.new()
var info := Label.new()
var noise := FastNoiseLite.new()
var dragging := false
var drag_moved := 0.0


func _ready() -> void:
	RenderingServer.set_default_clear_color(Color("#101218"))
	var env := WorldEnvironment.new()
	env.environment = Environment.new()
	env.environment.background_mode = Environment.BG_COLOR
	env.environment.background_color = Color("#101218")
	env.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.environment.ambient_light_color = Color(0.55, 0.58, 0.65)
	env.environment.ambient_light_energy = 0.6
	add_child(env)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-35, -40, 0)
	sun.light_energy = 1.1
	add_child(sun)

	planet.position = Vector3(-1.05, 0, 0)
	add_child(planet)
	planet.add_child(grid)
	camera.position = Vector3(0, 0, 4.2)
	camera.fov = 40
	add_child(camera)

	var ui := CanvasLayer.new()
	add_child(ui)
	var title := Label.new()
	title.text = "Trixels and hexels on a sphere"
	title.position = Vector2(24, 14)
	title.add_theme_font_size_override("font_size", 26)
	ui.add_child(title)
	info.position = Vector2(24, 52)
	info.add_theme_font_size_override("font_size", 15)
	info.add_theme_color_override("font_color", Color("#c8ccd6"))
	ui.add_child(info)
	var net_title := Label.new()
	net_title.text = "The same cells, flat: an icosahedron net in a trixel sprite.\nThe white outlines are the 20 faces. This is what you would draw in TriSprite."
	net_title.position = Vector2(700, 470)
	net_title.add_theme_font_size_override("font_size", 14)
	net_title.add_theme_color_override("font_color", Color("#c8ccd6"))
	ui.add_child(net_title)
	net_canvas.centered = false
	net_canvas.position = Vector2(700, 150)
	ui.add_child(net_canvas)
	net_canvas.add_child(net_lines)
	net_lines.draw.connect(_draw_faces)

	noise.seed = 7
	noise.frequency = 1.1
	noise.fractal_octaves = 4
	planet.rotation = Vector3(0.35, 0.6, 0)
	_build()


# ------------------------------------------------------------- geometry

func _big_to_lattice(big: Vector2) -> Vector2:
	# Big-face lattice (I, J) to trixel lattice (i, j).
	return Vector2(n * big.x + 2, n * (big.y - 1) + b0)


func _lattice_to_big(v: Vector2) -> Vector2:
	return Vector2((v.x - 2) / n, (v.y - b0) / n + 1)


func _icosa_vertex(big: Vector2i) -> Vector3:
	# Big lattice vertex of the net -> corner of the icosahedron.
	var t := atan(0.5)
	match big.y:
		0: return Vector3.UP
		3: return Vector3.DOWN
		1:
			var a := TAU / 5.0 * posmod(big.x / 2, 5)
			return Vector3(cos(t) * cos(a), sin(t), cos(t) * sin(a))
		_:
			var a := TAU / 5.0 * (posmod((big.x - 1) / 2, 5) + 0.5)
			return Vector3(cos(t) * cos(a), -sin(t), cos(t) * sin(a))


func _in_net(b: Vector2i) -> bool:
	match b.y:
		0: return b.x >= 0 and b.x <= 8 and b.x % 2 == 0
		1: return b.x >= 0 and b.x <= 9
		2: return b.x >= 1 and b.x <= 9 and b.x % 2 == 1
	return false


func _build() -> void:
	b0 = n if n % 2 == 1 else n + 1   # odd, so (2, b0) is a hexel centre
	net_w = 11 * n + 3
	net_h = 2 * n + b0
	tri_net.clear(); tri_verts.clear(); net_index.clear()
	tri_hex.clear()
	var hex_of_key := {}
	hex_sizes.clear()
	var hex_centres := []

	for y in net_h:
		for x in net_w:
			var lv: Array = TrixelGeometry.cell_vertices(TrixelGeometry.Shape.TRIANGLE, x, y)
			var cen := (Vector2(lv[0]) + Vector2(lv[1]) + Vector2(lv[2])) / 3.0
			var bc := _lattice_to_big(cen)
			var big := TrixelGeometry.trixel_at(bc.x, bc.y * TrixelGeometry.ROW_HEIGHT)
			if not _in_net(big):
				continue
			var corners: Array = TrixelGeometry.cell_vertices(TrixelGeometry.Shape.TRIANGLE, big.x, big.y)
			var p := []
			for v in lv:
				var w := _barycentric(_lattice_to_big(Vector2(v)), Vector2(corners[0]), Vector2(corners[1]), Vector2(corners[2]))
				p.append((_icosa_vertex(corners[0]) * w.x + _icosa_vertex(corners[1]) * w.y + _icosa_vertex(corners[2]) * w.z).normalized())
			# Godot front faces are clockwise seen from outside.
			if (p[1] - p[0]).cross(p[2] - p[0]).dot(p[0]) > 0:
				p = [p[0], p[2], p[1]]
			# The hexel of this trixel, found by its centre on the sphere,
			# so hexels cut by the net join up again.
			var hc := TrixelGeometry.hex_center(TrixelGeometry.hex_of_trixel(x, y).x, TrixelGeometry.hex_of_trixel(x, y).y)
			var hb := _lattice_to_big(Vector2(hc))
			var hp := _sphere_point(hb, big, corners)
			var key := Vector3i((hp * 10000.0).round())
			if not hex_of_key.has(key):
				hex_of_key[key] = hex_sizes.size()
				hex_sizes.append(0)
				hex_centres.append(hp)
			var hid: int = hex_of_key[key]
			hex_sizes[hid] += 1
			net_index[Vector2i(x, y)] = tri_net.size()
			tri_net.append(Vector2i(x, y))
			tri_verts.append(p)
			tri_hex.append(hid)

	# Procedural planet colours, per trixel and per hexel.
	tri_colors.resize(tri_net.size())
	for i in tri_net.size():
		tri_colors[i] = _planet_color((tri_verts[i][0] + tri_verts[i][1] + tri_verts[i][2]).normalized())
	hex_colors.resize(hex_sizes.size())
	for h in hex_sizes.size():
		hex_colors[h] = _planet_color(hex_centres[h])
	_refresh()


# Point of the sphere for big-lattice coordinates "b" on face "corners".
# Hexel centres on a cut edge of the net lie on the face's border, where
# the barycentric weights are still valid.
func _sphere_point(b: Vector2, _big: Vector2i, corners: Array) -> Vector3:
	var w := _barycentric(b, Vector2(corners[0]), Vector2(corners[1]), Vector2(corners[2]))
	return (_icosa_vertex(corners[0]) * w.x + _icosa_vertex(corners[1]) * w.y + _icosa_vertex(corners[2]) * w.z).normalized()


func _barycentric(p: Vector2, a: Vector2, b: Vector2, c: Vector2) -> Vector3:
	# Barycentric weights in lattice coordinates (an affine image of the
	# world, so the weights are the same).
	var v0 := b - a; var v1 := c - a; var v2 := p - a
	var d := v0.x * v1.y - v1.x * v0.y
	var wb := (v2.x * v1.y - v1.x * v2.y) / d
	var wc := (v0.x * v2.y - v2.x * v0.y) / d
	return Vector3(1.0 - wb - wc, wb, wc)


func _planet_color(p: Vector3) -> Color:
	var v := noise.get_noise_3dv(p * 1.3)
	var lat := absf(p.y)
	if lat > 0.9 - v * 0.3:
		return Color("#eef3f8")
	if v < -0.12: return Color("#1d3f8a")
	if v < 0.0: return Color("#2f62b8")
	if v < 0.05: return Color("#d9c78c")
	if v < 0.22: return Color("#4f9a45")
	if v < 0.36: return Color("#2f6b34")
	return Color("#8c8378")


# ---------------------------------------------------------------- views

func _color_of(i: int) -> Color:
	return hex_colors[tri_hex[i]] if hex_mode else tri_colors[i]


func _refresh() -> void:
	var verts := PackedVector3Array()
	var normals := PackedVector3Array()
	var colors := PackedColorArray()
	var lines := PackedVector3Array()
	for i in tri_verts.size():
		var p: Array = tri_verts[i]
		var c := _color_of(i)
		for k in 3:
			verts.append(p[k]); normals.append(p[k]); colors.append(c)
	if show_grid:
		var seen := {}
		for i in tri_verts.size():
			var p: Array = tri_verts[i]
			for k in 3:
				var a: Vector3 = p[k]; var b: Vector3 = p[(k + 1) % 3]
				var key := [Vector3i((a * 1e4).round()), Vector3i((b * 1e4).round())]
				key.sort()
				if seen.has(key):
					# Both sides known: draw only borders between cells.
					if not hex_mode or seen[key] != tri_hex[i]:
						lines.append(a * 1.002); lines.append(b * 1.002)
					seen[key] = -2
				else:
					seen[key] = tri_hex[i]

	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = verts
	arrays[Mesh.ARRAY_NORMAL] = normals
	arrays[Mesh.ARRAY_COLOR] = colors
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	var mat := StandardMaterial3D.new()
	mat.vertex_color_use_as_albedo = true
	mat.vertex_color_is_srgb = true
	mat.roughness = 0.9
	mesh.surface_set_material(0, mat)
	planet.mesh = mesh

	if lines.is_empty():
		grid.mesh = null
	else:
		var la := []
		la.resize(Mesh.ARRAY_MAX)
		la[Mesh.ARRAY_VERTEX] = lines
		var lm := ArrayMesh.new()
		lm.add_surface_from_arrays(Mesh.PRIMITIVE_LINES, la)
		var gm := StandardMaterial3D.new()
		gm.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		gm.albedo_color = Color(0, 0, 0, 0.45)
		gm.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		lm.surface_set_material(0, gm)
		grid.mesh = lm

	# The flat net: a trixel sprite with the same colours.
	var bytes := PackedByteArray()
	bytes.resize(net_w * net_h * 4)
	for i in tri_net.size():
		var c := _color_of(i)
		var o: int = (tri_net[i].y * net_w + tri_net[i].x) * 4
		bytes[o] = c.r8; bytes[o + 1] = c.g8; bytes[o + 2] = c.b8; bytes[o + 3] = 255
	net_canvas.cell_width = net_w
	net_canvas.cell_height = net_h
	net_canvas.unit = 540.0 / (net_w + 1)
	net_canvas.frames = [bytes]
	net_lines.queue_redraw()

	var pentagons := 0
	for s in hex_sizes:
		pentagons += 1 if s == 5 else 0
	var cells := ("%d hexels: %d hexagons + %d pentagons (at the 12 icosahedron corners)" % [hex_sizes.size(), hex_sizes.size() - pentagons, pentagons]) if hex_mode \
		else ("%d trixels = 20 faces x %d x %d" % [tri_net.size(), n, n])
	info.text = "%s mode, N = %d: %s\nT trixels · H hexels · +/- size · G grid · 1-6 colour · drag to turn · click to paint" % [
		"Hexel" if hex_mode else "Trixel", n, cells]


func _draw_faces() -> void:
	# Outlines of the 20 icosahedron faces on the net.
	for by in 3:
		for bx in 10:
			if not _in_net(Vector2i(bx, by)):
				continue
			var pts := PackedVector2Array()
			for v in TrixelGeometry.cell_vertices(TrixelGeometry.Shape.TRIANGLE, bx, by):
				var l := _big_to_lattice(Vector2(v))
				pts.append(Vector2(l.x, l.y * TrixelGeometry.ROW_HEIGHT) * net_canvas.unit)
			pts.append(pts[0])
			net_lines.draw_polyline(pts, Color(1, 1, 1, 0.8), 1.5)


# ----------------------------------------------------------------- input

func _paint(i: int) -> void:
	if i < 0:
		return
	if hex_mode:
		hex_colors[tri_hex[i]] = PAINT[paint]
	else:
		tri_colors[i] = PAINT[paint]
	_refresh()


func _pick_sphere(screen: Vector2) -> int:
	var o := camera.project_ray_origin(screen)
	var d := camera.project_ray_normal(screen)
	var oc := o - planet.global_position
	var b := oc.dot(d)
	var disc := b * b - (oc.dot(oc) - 1.0)
	if disc < 0:
		return -1
	var hit := planet.global_transform.affine_inverse() * (o + d * (-b - sqrt(disc)))
	for i in tri_verts.size():
		var p: Array = tri_verts[i]
		var s0: float = p[0].cross(p[1]).dot(hit)
		var s1: float = p[1].cross(p[2]).dot(hit)
		var s2: float = p[2].cross(p[0]).dot(hit)
		if (s0 >= 0 and s1 >= 0 and s2 >= 0) or (s0 <= 0 and s1 <= 0 and s2 <= 0):
			return i
	return -1


func _unhandled_input(event: InputEvent) -> void:
	if event is InputEventKey and event.pressed:
		match event.keycode:
			KEY_T: hex_mode = false; _refresh()
			KEY_H: hex_mode = true; _refresh()
			KEY_G: show_grid = not show_grid; _refresh()
			KEY_EQUAL, KEY_PLUS, KEY_KP_ADD:
				n = SIZES[mini(SIZES.find(n) + 1, SIZES.size() - 1)]; _build()
			KEY_MINUS, KEY_KP_SUBTRACT:
				n = SIZES[maxi(SIZES.find(n) - 1, 0)]; _build()
			_:
				if event.keycode >= KEY_1 and event.keycode <= KEY_6:
					paint = event.keycode - KEY_1
	elif event is InputEventMouseButton and event.button_index == MOUSE_BUTTON_LEFT:
		if event.pressed:
			dragging = true
			drag_moved = 0.0
		else:
			dragging = false
			if drag_moved < 4.0:
				var cell := net_canvas.cell_at(net_canvas.to_local(event.position))
				if cell.x >= 0 and net_index.has(cell):
					_paint(net_index[cell])
				else:
					_paint(_pick_sphere(event.position))
	elif event is InputEventMouseMotion and dragging:
		drag_moved += event.relative.length()
		if drag_moved >= 4.0:
			planet.rotate(Vector3.UP, event.relative.x * 0.01)
			planet.rotate(Vector3.RIGHT, event.relative.y * 0.01)


func _process(delta: float) -> void:
	if not dragging:
		planet.rotate(Vector3.UP, delta * 0.15)
