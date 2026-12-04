# TriSprite for Godot | Copyright (c) 2026 TriSprite contributors | MIT license
#
# Dynamic trixel sprite for 2D scenes. It draws the native triangles (no
# texture), plays the frames and tags of the file, and lets scripts read,
# change and hit-test single cells at runtime.
@tool
@icon("res://addons/trisprite/icon.svg")
class_name TrixelCanvas2D
extends Node2D

signal animation_finished(tag: String)

@export_enum("Square:0", "Triangle:1", "Hexagon:2") var cell_shape: int = TrixelGeometry.Shape.TRIANGLE:
	set(v): cell_shape = v; _mark_dirty()
## Vertical lattice: trixels point left/right, hexels are pointy-top.
@export var vertical := false:
	set(v): vertical = v; _mark_dirty()
@export var cell_width := 1:
	set(v): cell_width = v; _mark_dirty()
@export var cell_height := 1:
	set(v): cell_height = v; _mark_dirty()
## Composed cells of each frame: cell_width * cell_height * 4 bytes (RGBA).
@export var frames: Array[PackedByteArray] = []:
	set(v): frames = v; _mark_dirty()
## Milliseconds per frame.
@export var durations := PackedInt32Array()
## Each: { "name", "from", "to", "direction" } (forward, reverse, pingpong).
@export var tags: Array[Dictionary] = []
## Pixels per world unit (half a triangle edge).
@export var unit := 8.0:
	set(v): unit = v; _mark_dirty()
## Origin at the canvas centre, else at the top-left corner.
@export var centered := true:
	set(v): centered = v; _mark_dirty()
@export var frame := 0:
	set(v): frame = clampi(v, 0, max(frames.size() - 1, 0)); queue_redraw()
## Tag played by play() without a name. Empty plays all frames.
@export var autoplay := ""
@export var playing := false

var _meshes := {}         # frame -> ArrayMesh with every cell (keep_empty)
var _anim := TrixelAnimation.new()


func _ready() -> void:
	if not Engine.is_editor_hint() and playing:
		play(autoplay)


## Plays a tag by name, or all frames when the name is empty.
func play(tag_name := "") -> void:
	frame = _anim.start(tags, tag_name, frames.size(), durations)
	playing = true


func stop() -> void:
	playing = false


func _process(delta: float) -> void:
	if not playing or Engine.is_editor_hint() or frames.size() < 2:
		return
	var finished := []
	frame = _anim.update(delta, frame, frames.size(), durations, finished)
	for t in finished:
		animation_finished.emit(t)


# ----------------------------------------------------------------- cells

## Color of a cell (transparent when it is empty or outside).
func get_cell(x: int, y: int, in_frame := -1) -> Color:
	var f := frame if in_frame < 0 else in_frame
	if not _inside(x, y) or f >= frames.size():
		return Color(0, 0, 0, 0)
	var o := (y * cell_width + x) * 4
	var b: PackedByteArray = frames[f]
	return Color8(b[o], b[o + 1], b[o + 2], b[o + 3])


## Changes one cell. The mesh is not rebuilt: only the colors of the cell
## are updated.
func set_cell(x: int, y: int, color: Color, in_frame := -1) -> void:
	var f := frame if in_frame < 0 else in_frame
	if not _inside(x, y) or f >= frames.size():
		return
	var o := (y * cell_width + x) * 4
	var b: PackedByteArray = frames[f]
	b[o] = color.r8; b[o + 1] = color.g8; b[o + 2] = color.b8; b[o + 3] = color.a8
	frames[f] = b
	# Only the colors of this cell change in the GPU buffer.
	if _meshes.has(f):
		TrixelMesh.update_cell(_meshes[f], cell_shape, cell_width, x, y, color)
	if f == frame:
		queue_redraw()


## The cell under a local position, or (-1, -1) outside the canvas.
func cell_at(local_position: Vector2) -> Vector2i:
	var world := local_position / unit + _pivot()
	var c := TrixelGeometry.cell_at(cell_shape, world, vertical)
	return c if _inside(c.x, c.y) else Vector2i(-1, -1)


## Outline of a cell in local coordinates.
func cell_polygon(x: int, y: int) -> PackedVector2Array:
	var out := PackedVector2Array()
	for p in TrixelGeometry.cell_polygon(cell_shape, x, y, vertical):
		out.append((p - _pivot()) * unit)
	return out


func get_rect() -> Rect2:
	var size := TrixelGeometry.world_size(cell_shape, cell_width, cell_height, vertical) * unit
	return Rect2(-size / 2.0 if centered else Vector2.ZERO, size)


func _inside(x: int, y: int) -> bool:
	return x >= 0 and y >= 0 and x < cell_width and y < cell_height


func _pivot() -> Vector2:
	return TrixelGeometry.world_size(cell_shape, cell_width, cell_height, vertical) / 2.0 if centered else Vector2.ZERO


func _mark_dirty() -> void:
	_meshes.clear()
	queue_redraw()


func _draw() -> void:
	if frame >= frames.size():
		return
	if not _meshes.has(frame):
		_meshes[frame] = TrixelMesh.build(cell_shape, cell_width, cell_height, frames[frame],
				unit, centered, false, vertical, true)
	draw_mesh(_meshes[frame], null)
