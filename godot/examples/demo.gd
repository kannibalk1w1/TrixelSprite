# TriSprite for Godot | Copyright (c) 2026 TriSprite contributors | MIT license
#
# Demo of the four import backends. Left click paints a triangle on the
# top-left sprite, right click erases it.
extends Node2D

const IsoCubes := preload("res://examples/art/iso_cubes.trixel")      # Dynamic 2D
const Hexels := preload("res://examples/art/hexels.trixel")           # Mesh 3D
const Walker := preload("res://examples/art/animation.trixel")        # Raster 2D

const PAINT := [Color("#e04848"), Color("#f0c040"), Color("#40c070"), Color("#4080e0"), Color("#a050d0")]

var _cubes: TrixelCanvas2D
var _wave: TrixelCanvas2D
var _hover := Vector2i(-1, -1)
var _paint_index := 0
var _time := 0.0
var _hex_mesh: MeshInstance3D


func _ready() -> void:
	RenderingServer.set_default_clear_color(Color("#1d1f24"))
	_label("TriSprite → Godot: four import backends", Vector2(24, 14), 26)

	# 1. Dynamic 2D: the imported scene is a TrixelCanvas2D.
	_label("Dynamic 2D (TrixelCanvas2D) — click to paint, right click to erase", Vector2(24, 60))
	_cubes = IsoCubes.instantiate()
	_cubes.position = Vector2(240, 225)
	_cubes.scale = Vector2(3, 3)
	add_child(_cubes)

	# 2. Dynamic 2D built in code: every trixel is recoloured each frame.
	_label("Dynamic 2D from code — set_cell() on 40×12 trixels every frame", Vector2(660, 60))
	_wave = TrixelCanvas2D.new()
	_wave.cell_shape = TrixelGeometry.Shape.TRIANGLE
	_wave.cell_width = 40
	_wave.cell_height = 12
	var blank := PackedByteArray()
	blank.resize(40 * 12 * 4)
	_wave.frames = [blank]
	_wave.unit = 7.0
	_wave.position = Vector2(950, 225)
	add_child(_wave)

	# 3. Raster 2D: AnimatedSprite2D, tag "move" (ping-pong) autoplays.
	_label("Raster 2D (AnimatedSprite2D) — tag \"move\", ping-pong", Vector2(24, 400))
	var walker: AnimatedSprite2D = Walker.instantiate()
	walker.position = Vector2(240, 560)
	walker.scale = Vector2(3, 3)
	add_child(walker)
	walker.play(&"move")

	# 4. Mesh 3D: MeshInstance3D in a 3D viewport, turning.
	_label("Mesh 3D (MeshInstance3D) — hexel sprite, unshaded", Vector2(660, 400))
	var container := SubViewportContainer.new()
	container.position = Vector2(660, 430)
	container.size = Vector2(580, 270)
	container.stretch = true
	add_child(container)
	var vp := SubViewport.new()
	vp.own_world_3d = true
	vp.transparent_bg = true
	container.add_child(vp)
	_hex_mesh = Hexels.instantiate()
	vp.add_child(_hex_mesh)
	var cam := Camera3D.new()
	cam.position = Vector3(0, 0.15, 1.5)
	cam.fov = 45
	vp.add_child(cam)
	cam.look_at(Vector3.ZERO)


func _label(text: String, pos: Vector2, size := 16) -> void:
	var l := Label.new()
	l.text = text
	l.position = pos
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", Color("#d8dce4"))
	add_child(l)


func _process(delta: float) -> void:
	_time += delta
	for y in _wave.cell_height:
		for x in _wave.cell_width:
			var h := fposmod(x * 0.025 + y * 0.03 - _time * 0.25, 1.0)
			var v := 0.55 + 0.45 * sin(x * 0.35 + y * 0.6 - _time * 3.0)
			_wave.set_cell(x, y, Color.from_hsv(h, 0.75, v))
	_hex_mesh.rotation.y = sin(_time * 0.8) * 0.9

	var cell := _cubes.cell_at(_cubes.to_local(get_global_mouse_position()))
	if cell != _hover:
		_hover = cell
		queue_redraw()


func _unhandled_input(event: InputEvent) -> void:
	if event is InputEventMouseButton and event.pressed and _hover.x >= 0:
		if event.button_index == MOUSE_BUTTON_LEFT:
			_cubes.set_cell(_hover.x, _hover.y, PAINT[_paint_index])
			_paint_index = (_paint_index + 1) % PAINT.size()
		elif event.button_index == MOUSE_BUTTON_RIGHT:
			_cubes.set_cell(_hover.x, _hover.y, Color(0, 0, 0, 0))


func _draw() -> void:
	# Outline of the triangle under the mouse (exact hit test).
	if _hover.x < 0:
		return
	var poly := _cubes.cell_polygon(_hover.x, _hover.y)
	var pts := PackedVector2Array()
	for p in poly:
		pts.append(_cubes.to_global(p))
	pts.append(pts[0])
	draw_polyline(pts, Color.WHITE, 2.0)
