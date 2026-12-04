# TriSprite for Godot | Copyright (c) 2026 TriSprite contributors | MIT license
#
# Cell geometry of trixel, hexel and square sprites. The same rules as
# TRIXEL_GEOMETRY.md and the reference decoder (tools/trixel-viewer).
# World units: lattice vertex (i, j) is at (i, j * sqrt(3)) for trixels and
# hexels (edge length 2), and at (i, j) for squares. Y points down.
#
# "vertical" (lattices "columns-v1" and "hex-pointy-v1"): the same lattice
# turned 90 degrees. It is the horizontal lattice with X and Y swapped
# (cells, lattice vertices and world positions), so trixels point left and
# right, hexels are pointy-top, and the left and right canvas edges are
# straight. Every function takes it as an optional last argument.
@tool
class_name TrixelGeometry
extends RefCounted

enum Shape { SQUARE = 0, TRIANGLE = 1, HEXAGON = 2 }

const ROW_HEIGHT := 1.7320508075688772  # sqrt(3)

const _UP := [Vector2i(1, 0), Vector2i(2, 1), Vector2i(0, 1)]
const _DOWN := [Vector2i(0, 0), Vector2i(2, 0), Vector2i(1, 1)]
const _SQUARE := [Vector2i(0, 0), Vector2i(1, 0), Vector2i(1, 1), Vector2i(0, 1)]
# Relative to the centre vertex of a hexel.
const _HEX := [Vector2i(-2, 0), Vector2i(-1, -1), Vector2i(1, -1), Vector2i(2, 0), Vector2i(1, 1), Vector2i(-1, 1)]
const _HEX_TRIXELS := [Vector2i(-2, -1), Vector2i(-1, -1), Vector2i(0, -1), Vector2i(-2, 0), Vector2i(-1, 0), Vector2i(0, 0)]


static func is_up(x: int, y: int) -> bool:
	return ((x + y) & 1) == 0


static func _swap(v: Vector2i) -> Vector2i:
	return Vector2i(v.y, v.x)


static func hex_center(x: int, y: int, vertical := false) -> Vector2i:
	if vertical:
		return _swap(hex_center(y, x))
	return Vector2i(3 * x + 2, 2 * y + (x & 1) + 1)


static func vertex_to_world(shape: int, v: Vector2i, vertical := false) -> Vector2:
	if shape == Shape.SQUARE:
		return Vector2(v)
	if vertical:
		return Vector2(v.x * ROW_HEIGHT, v.y)
	return Vector2(v.x, v.y * ROW_HEIGHT)


## Lattice vertices of the outline of a cell (3, 6 or 4), clockwise on
## screen.
static func cell_vertices(shape: int, x: int, y: int, vertical := false) -> Array:
	var out := []
	if vertical and shape != Shape.SQUARE:
		# The swap is a mirror: reverse the order to stay clockwise.
		for v in cell_vertices(shape, y, x):
			out.push_front(_swap(v))
		return out
	match shape:
		Shape.TRIANGLE:
			for v in (_UP if is_up(x, y) else _DOWN):
				out.append(Vector2i(x, y) + v)
		Shape.HEXAGON:
			var c := hex_center(x, y)
			for v in _HEX:
				out.append(c + v)
		_:
			for v in _SQUARE:
				out.append(Vector2i(x, y) + v)
	return out


## Triangles (each an Array of 3 lattice vertices) that cover a cell:
## 1 for a trixel, the 6 trixels of a hexel, 2 for a square.
static func cell_triangles(shape: int, x: int, y: int, vertical := false) -> Array:
	match shape:
		Shape.TRIANGLE:
			return [cell_vertices(shape, x, y, vertical)]
		Shape.HEXAGON:
			var c := hex_center(x, y, vertical)
			var tris := []
			for t in _HEX_TRIXELS:
				var d: Vector2i = _swap(t) if vertical else t
				tris.append(cell_vertices(Shape.TRIANGLE, c.x + d.x, c.y + d.y, vertical))
			return tris
		_:
			var v := cell_vertices(shape, x, y)
			return [[v[0], v[1], v[2]], [v[0], v[2], v[3]]]


## Outline of a cell in world units.
static func cell_polygon(shape: int, x: int, y: int, vertical := false) -> PackedVector2Array:
	var out := PackedVector2Array()
	for v in cell_vertices(shape, x, y, vertical):
		out.append(vertex_to_world(shape, v, vertical))
	return out


## The trixel under a world point. Points on an edge belong to exactly one
## cell, the same one as in the editor and the C++ renderer.
static func trixel_at(wx: float, wy: float) -> Vector2i:
	var rowf := wy / ROW_HEIGHT
	var row := floori(rowf)
	var fy := rowf - floorf(rowf)
	var k := floori(wx)
	var fx := wx - k
	var inside_k: bool
	if ((k + row) & 1) == 0:
		inside_k = fx + fy >= 1.0
	else:
		inside_k = fx >= fy
	return Vector2i(k if inside_k else k - 1, row)


## The hexel that contains a trixel: exactly one of the trixel's vertices
## is a hexel centre (3q + 2, 2r + (q & 1) + 1).
static func hex_of_trixel(x: int, y: int) -> Vector2i:
	var vs: Array
	if is_up(x, y):
		vs = [Vector2i(x + 1, y), Vector2i(x + 2, y + 1), Vector2i(x, y + 1)]
	else:
		vs = [Vector2i(x, y), Vector2i(x + 2, y), Vector2i(x + 1, y + 1)]
	for v in vs:
		if posmod(v.x - 2, 3) != 0:
			continue
		var q := floori((v.x - 2) / 3.0)
		var rr: int = v.y - 1 - (q & 1)
		if (rr & 1) == 0:
			return Vector2i(q, rr / 2)
	push_error("TriSprite: no hexel for trixel %d,%d" % [x, y])
	return Vector2i(-1, -1)


## The cell under a world point.
static func cell_at(shape: int, world: Vector2, vertical := false) -> Vector2i:
	if shape == Shape.SQUARE:
		return Vector2i(floori(world.x), floori(world.y))
	if vertical:
		return _swap(cell_at(shape, Vector2(world.y, world.x)))
	var t := trixel_at(world.x, world.y)
	if shape == Shape.HEXAGON:
		return hex_of_trixel(t.x, t.y)
	return t


## Size of the canvas in world units.
static func world_size(shape: int, w: int, h: int, vertical := false) -> Vector2:
	if vertical and shape != Shape.SQUARE:
		var s := world_size(shape, h, w)
		return Vector2(s.y, s.x)
	match shape:
		Shape.TRIANGLE:
			return Vector2(w + 1, h * ROW_HEIGHT)
		Shape.HEXAGON:
			return Vector2(3 * w + 1, (2 * h + (1 if w > 1 else 0)) * ROW_HEIGHT)
		_:
			return Vector2(w, h)


## Size in pixels of a raster at "scale" pixels per world unit. The same
## rounding as the C++ PNG export.
static func raster_size(shape: int, w: int, h: int, scale: int, vertical := false) -> Vector2i:
	if vertical and shape != Shape.SQUARE:
		return _swap(raster_size(shape, h, w, scale))
	match shape:
		Shape.TRIANGLE:
			return Vector2i((w + 1) * scale, floori(h * (scale * ROW_HEIGHT)))
		Shape.HEXAGON:
			return Vector2i(floori((3 * w + 1) * scale),
					floori(((2 * h + (1 if w > 1 else 0)) * ROW_HEIGHT) * scale))
		_:
			return Vector2i(w * scale, h * scale)
