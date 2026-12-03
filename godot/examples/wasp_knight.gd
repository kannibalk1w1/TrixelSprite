# TriSprite for Godot | Copyright (c) 2026 TriSprite contributors | MIT license
#
# A wasp knight built only from coloured triangles: no textures. Flat parts
# (wings, cloth, cape, fauld plates) are trixel-lattice panels whose outline
# is cut by a shape mask. Volumes (head, armour, limbs) are tubes and
# ellipsoids, and every face is cut into small trixels (a triangle lattice
# per face). Every triangle gets its own colour from the part's palette,
# with flat, slightly tilted normals for the glinting mosaic look.
#
# Drag to turn both views. Space: turntable on/off.
extends Node3D

const GOLD := ["#e0b24a", "#c8902c", "#a8701f", "#f0cf72", "#8a5a1c", "#d8a440", "#7a4a14", "#b88430"]
const DARK := ["#2b2238", "#3a2d4a", "#1e1828", "#4a3a52", "#33283f"]
const RED := ["#9a3424", "#7e2a1e", "#b5482e", "#5e1f18", "#8c3020"]
const STEEL := ["#6b5d70", "#8a7c88", "#4a3f50", "#a89aa4", "#5a4c5e"]
const BRONZE := ["#9a6a30", "#c09048", "#6e4a22", "#b07a3a"]
const ANTENNA := ["#8e3422", "#a84a2c", "#7a2c1c"]
const WOOD := ["#5e2e22", "#7a3c26", "#4a241c"]
const TARGET_EDGE := 0.03

var rng := RandomNumberGenerator.new()
var armor_noise := FastNoiseLite.new()
var scale_noise := FastNoiseLite.new()
# Surface 0: opaque body. Surface 1: translucent wings.
var verts := [PackedVector3Array(), PackedVector3Array()]
var norms := [PackedVector3Array(), PackedVector3Array()]
var cols := [PackedColorArray(), PackedColorArray()]

var views := []
var turntable := false
var dragging := false


func _ready() -> void:
	rng.seed = 1234
	armor_noise.seed = 5
	armor_noise.frequency = 9.0
	scale_noise.seed = 9
	scale_noise.noise_type = FastNoiseLite.TYPE_CELLULAR
	scale_noise.frequency = 14.0
	scale_noise.cellular_return_type = FastNoiseLite.RETURN_DISTANCE2_SUB

	_build_knight()
	var mesh := _make_mesh()
	print("wasp knight: %d triangles" % ((verts[0].size() + verts[1].size()) / 3))

	_setup_scene()
	for i in 2:
		var mi := MeshInstance3D.new()
		mi.mesh = mesh
		mi.position = Vector3(-1.15 if i == 0 else 1.25, 0, 0)
		mi.rotation_degrees.y = 0.0 if i == 0 else -90.0
		add_child(mi)
		views.append(mi)


# ------------------------------------------------------------ the model

func _build_knight() -> void:
	# Legs (digitigrade): hip, knee, ankle, then claws.
	for s in [-1.0, 1.0]:
		var hip: Vector3 = Vector3(0.1 * s, 0.95, 0.0)
		var knee: Vector3 = Vector3(0.2 * s, 0.56, 0.07)
		var ankle: Vector3 = Vector3(0.25 * s, 0.17, -0.06)
		var ball: Vector3 = Vector3(0.27 * s, 0.05, 0.04)
		_tube([hip, hip.lerp(knee, 0.5), knee], [0.065, 0.055, 0.045], 8, 1.0, _armor(0.55))
		_tube([knee, knee.lerp(ankle, 0.5), ankle], [0.042, 0.036, 0.03], 7, 1.0, _armor(0.35))
		_tube([ankle, ball], [0.03, 0.025], 6, 1.0, _armor(0.5))
		_ellipsoid(knee + Vector3(0, 0.01, 0.03), Vector3(0.055, 0.05, 0.05), Basis(), 6, 8, _palette(GOLD))
		for t in [-0.4, 0.0, 0.4]:
			var dir: Vector3 = Vector3(sin(t) * s * 0.6 + 0.15 * s, -0.02, cos(t)).normalized()
			_tube([ball, ball + dir * 0.08, ball + dir * 0.14 + Vector3(0, -0.03, 0)], [0.018, 0.012, 0.002], 5, 1.0, _palette(GOLD))
		_tube([ankle, ankle + Vector3(0.02 * s, -0.12, -0.07)], [0.016, 0.002], 5, 1.0, _palette(GOLD))
		# Thigh plate.
		_ellipsoid(hip.lerp(knee, 0.35) + Vector3(0.02 * s, 0, 0.035), Vector3(0.075, 0.12, 0.05),
				Basis(Vector3.FORWARD, -0.25 * s), 6, 8, _palette(GOLD))

	# Pelvis, waist, chest.
	_ellipsoid(Vector3(0, 0.99, 0), Vector3(0.16, 0.09, 0.11), Basis(), 8, 12, _armor(0.5))
	_ellipsoid(Vector3(0, 1.12, 0), Vector3(0.095, 0.08, 0.075), Basis(), 7, 10, _waist())
	_ellipsoid(Vector3(0, 1.33, 0.0), Vector3(0.17, 0.16, 0.12), Basis(), 9, 14, _armor(0.65))
	_ellipsoid(Vector3(0, 1.3, 0.07), Vector3(0.12, 0.12, 0.06), Basis(), 7, 10, _palette(GOLD))

	# Fauld plates: gold trixel panels hanging from the hips.
	for a in [-0.9, -0.45, 0.0, 0.45, 0.9]:
		var o: Vector3 = Vector3(sin(a) * 0.15, 1.0, cos(a) * 0.11)
		var across: Vector3 = Vector3(cos(a), 0, -sin(a))
		var down: Vector3 = Vector3(sin(a) * 0.25, -1.0, cos(a) * 0.25).normalized()
		_panel(o, across, down, 0.13, 0.26, 0.012,
				func(u, v): return absf(u) < 0.5 * (1.0 - v * 0.85),
				func(u, v): return 0.012 * (1.0 - 4.0 * u * u),
				_palette(GOLD))

	# Tattered red cloth: front tabard, chest fringe, back cape.
	_panel(Vector3(0, 1.02, 0.12), Vector3.RIGHT, Vector3(0, -1, 0.12).normalized(), 0.2, 0.5, 0.012,
			_tattered(7), func(u, v): return 0.02 * sin(u * 9.0) + 0.04 * v, _palette(RED))
	_panel(Vector3(0, 1.24, 0.135), Vector3.RIGHT, Vector3(0, -1, 0.3).normalized(), 0.3, 0.12, 0.009,
			_tattered(11), func(u, v): return 0.0, _palette(RED))
	_panel(Vector3(0, 1.5, -0.13), Vector3.LEFT, Vector3(0, -1, -0.25).normalized(), 0.34, 0.75, 0.014,
			_tattered(9), func(u, v): return -0.04 * v - 0.03 * cos(u * 6.0), _palette(RED))

	# Scarf: two thick rings, the front one hanging lower.
	var ring := []
	var ring2 := []
	var rr := []
	var rr2 := []
	for i in 25:
		var a := TAU * i / 24.0
		var wob := 0.012 * sin(a * 3.0 + 1.0)
		ring.append(Vector3(sin(a) * (0.15 + wob), 1.53 - 0.03 * cos(a), cos(a) * (0.125 + wob)))
		ring2.append(Vector3(sin(a) * (0.19 - wob), 1.44 - 0.08 * maxf(cos(a), 0.0), cos(a) * 0.15 + 0.015))
		rr.append(0.05 + 0.01 * sin(a * 5.0))
		rr2.append(0.042 + 0.012 * cos(a * 4.0))
	_tube(ring, rr, 9, 0.7, _palette(RED))
	_tube(ring2, rr2, 9, 0.65, _palette(RED))
	# Torn scarf ends hanging over the chest and shoulders.
	_panel(Vector3(0, 1.4, 0.16), Vector3.RIGHT, Vector3(0, -1, 0.35).normalized(), 0.32, 0.2, 0.008,
			_tattered(14), func(u, v): return 0.02 * sin(u * 12.0), _palette(RED))
	for s in [-1.0, 1.0]:
		_panel(Vector3(0.2 * s, 1.5, -0.02), Vector3(0, 0, 1), Vector3(0.25 * s, -1, 0).normalized(), 0.16, 0.18, 0.008,
				_tattered(6), func(u, v): return 0.0, _palette(RED))

	# Shoulders and arms.
	for s in [-1.0, 1.0]:
		var sh: Vector3 = Vector3(0.22 * s, 1.43, 0.0)
		var el: Vector3 = Vector3(0.3 * s, 1.16, 0.06)
		var wr: Vector3 = Vector3(0.31 * s, 0.95, 0.15) if s < 0 else Vector3(0.36 * s, 0.93, 0.04)
		_ellipsoid(sh + Vector3(0.01 * s, 0.01, 0), Vector3(0.085, 0.075, 0.085), Basis(Vector3.FORWARD, -0.4 * s), 7, 10, _armor(0.85))
		_tube([sh, sh.lerp(el, 0.5), el], [0.04, 0.036, 0.032], 7, 1.0, _armor(0.4))
		_tube([el, el.lerp(wr, 0.5), wr], [0.034, 0.04, 0.028], 7, 1.0, _armor(0.6))
		for t in [-0.5, 0.0, 0.5]:
			var dir: Vector3 = Vector3(0.25 * s + sin(t) * 0.4, -1.0, cos(t) * 0.45).normalized()
			_tube([wr, wr + dir * 0.06, wr + dir * 0.11 + Vector3(0, 0, 0.03)], [0.014, 0.01, 0.002], 5, 1.0, _palette(GOLD))

	# Head: dark capsule, big compound eyes, gold V plate, mandibles.
	var hc := Vector3(0, 1.71, 0.02)
	_ellipsoid(hc + Vector3(0, 0.02, 0), Vector3(0.115, 0.1, 0.095), Basis(), 10, 14, _head(hc))
	_tube([hc + Vector3(0, -0.02, 0.01), hc + Vector3(0, -0.1, 0.04), hc + Vector3(0, -0.15, 0.06)],
			[0.075, 0.05, 0.012], 8, 1.0, _head(hc))
	for s in [-1.0, 1.0]:
		var ec: Vector3 = hc + Vector3(0.062 * s, 0.01, 0.05)
		_ellipsoid(ec, Vector3(0.055, 0.085, 0.05), Basis(Vector3.FORWARD, 0.25 * s), 8, 10, _eye(ec))
		_tube([hc + Vector3(0.03 * s, -0.08, 0.07), hc + Vector3(0.015 * s, -0.13, 0.09), hc + Vector3(-0.005 * s, -0.15, 0.085)],
				[0.018, 0.012, 0.002], 5, 1.0, _palette(GOLD))
		# Antennae: long segmented arcs.
		var pts := _bezier(hc + Vector3(0.03 * s, 0.11, 0.05), hc + Vector3(0.12 * s, 0.45, 0.08),
				hc + Vector3(0.38 * s, 0.6, 0.06), hc + Vector3(0.58 * s, 0.25, 0.1), 22)
		var radii := []
		for i in pts.size():
			radii.append(lerpf(0.011, 0.004, float(i) / (pts.size() - 1)))
		_tube(pts, radii, 5, 1.0, _antenna())

	# Wings: translucent trixel panels with a scale pattern.
	for s in [-1.0, 1.0]:
		var base: Vector3 = Vector3(0.13 * s, 1.4, -0.16)
		var down: Vector3 = Vector3(0.58 * s, -1.0, -0.3).normalized()
		var across: Vector3 = down.cross(Vector3(0, 0, 1)).normalized() * -s
		_panel(base, across, down, 0.27, 1.05, 0.011,
				func(u, v): return absf(u + 0.12 * s) < 0.5 * pow(sin(PI * clampf(v, 0.0, 1.0)), 0.8) * (1.0 - 0.3 * v),
				func(u, v): return -0.03 * v, _wing(), 1)

	# Spear: hilt, guard, long blade from the right hand down across the body.
	var a := Vector3(-0.47, 1.18, 0.17)
	var b := Vector3(0.62, -0.02, 0.24)
	var guard := a.lerp(b, 0.22)
	_tube([a, guard], [0.014, 0.014], 6, 1.0, _palette(BRONZE))
	_ellipsoid(a, Vector3(0.022, 0.022, 0.022), Basis(), 5, 6, _palette(GOLD))
	var side := (b - a).cross(Vector3(0, 0, 1)).normalized()
	_tube([guard - side * 0.05, guard + side * 0.05], [0.012, 0.012], 5, 1.0, _palette(GOLD))
	_tube([guard, guard.lerp(b, 0.5), b], [0.022, 0.015, 0.002], 4, 0.4, _palette(STEEL))

	# Jagged gold shards sticking out of the armour (the spiky silhouette).
	var anchors := []
	for sd in [-1.0, 1.0]:
		for t in 6:
			var f := t / 5.0
			anchors.append([Vector3(0.22 * sd, 1.43, 0).lerp(Vector3(0.33 * sd, 0.95, 0.1), f), Vector3(sd, 0, 0.3)])
			anchors.append([Vector3(0.1 * sd, 0.95, 0).lerp(Vector3(0.2 * sd, 0.56, 0.07), f), Vector3(sd, 0, 0.5)])
			anchors.append([Vector3(0.2 * sd, 0.56, 0.07).lerp(Vector3(0.25 * sd, 0.17, -0.06), f), Vector3(sd * 0.6, 0, 1)])
		for t in 5:
			anchors.append([Vector3(0.14 * sd, 1.25 + t * 0.05, 0.05), Vector3(sd, 0.2, 0.6)])
	for anc in anchors:
		_shard(anc[0], (anc[1] as Vector3).normalized())

	# Backpack frame with a tall pole (seen in the side view).
	_box(Vector3(0, 1.22, -0.25), Vector3(0.22, 0.28, 0.12), _palette(WOOD))
	for x in [-0.11, 0.11]:
		_tube([Vector3(x, 0.98, -0.32), Vector3(x, 1.4, -0.32)], [0.012, 0.012], 5, 1.0, _palette(BRONZE))
	_tube([Vector3(-0.13, 1.36, -0.32), Vector3(0.13, 1.36, -0.32)], [0.011, 0.011], 5, 1.0, _palette(BRONZE))
	_tube([Vector3(-0.13, 1.06, -0.32), Vector3(0.13, 1.06, -0.32)], [0.011, 0.011], 5, 1.0, _palette(BRONZE))
	var pole := Vector3(-0.02, 0.72, -0.38)
	_tube([pole, pole + Vector3(0, 0.6, 0), pole + Vector3(0, 1.12, 0)], [0.018, 0.016, 0.016], 6, 1.0, _palette(BRONZE))
	for k in 3:
		_ellipsoid(pole + Vector3(0, 1.14 + k * 0.045, 0), Vector3(0.032 - k * 0.007, 0.022, 0.032 - k * 0.007), Basis(), 5, 8, _palette(GOLD))


# A small pointed gold plate: a triangle of trixels, tilted outwards.
func _shard(at: Vector3, out: Vector3) -> void:
	var size := rng.randf_range(0.06, 0.12)
	var down := (Vector3(rng.randf_range(-0.4, 0.4), -1.0, rng.randf_range(-0.2, 0.2)) + out * 0.5).normalized()
	var across := down.cross(out).normalized()
	var origin := at + out * 0.035
	_panel(origin, across, down, size * 0.8, size, 0.009,
			func(u, v): return absf(u) < 0.5 * (1.0 - v),
			func(u, v): return 0.01 * (1.0 - absf(u) * 2.0), _palette(GOLD))


# ------------------------------------------------------------ colours

func _pick(pal: Array) -> Color:
	var c := Color(pal[rng.randi() % pal.size()])
	return c * rng.randf_range(0.85, 1.15)


func _palette(pal: Array) -> Callable:
	return func(_p: Vector3) -> Color: return _pick(pal)


# Gold plates over a dark body, in coherent patches.
func _armor(gold_share: float) -> Callable:
	return func(p: Vector3) -> Color:
		return _pick(GOLD) if armor_noise.get_noise_3dv(p) > 0.6 - gold_share * 1.2 else _pick(DARK)


func _waist() -> Callable:
	return func(p: Vector3) -> Color:
		# Gold V on the front of the waist.
		var gold := p.z > 0.03 and absf(p.x) < 0.02 + (p.y - 1.06) * 0.6
		return _pick(GOLD) if gold else _pick(DARK)


func _head(c: Vector3) -> Callable:
	return func(p: Vector3) -> Color:
		var l := p - c
		var face_v := l.z > 0.02 and absf(l.x) < 0.012 + maxf(l.y + 0.02, 0.0) * 0.55 and l.y > -0.09
		var crown := l.y > 0.08 and armor_noise.get_noise_3dv(p) > 0.25
		var jaw := l.y < -0.07
		return _pick(GOLD) if face_v or crown or jaw else _pick(DARK)


func _eye(c: Vector3) -> Callable:
	return func(p: Vector3) -> Color:
		var l := p - c
		if l.z < -0.02:
			return _pick(GOLD)   # rim where the eye meets the head
		var e := Color("#07040b") if rng.randf() < 0.85 else Color("#3a2850")
		return e * rng.randf_range(0.9, 1.25)


func _antenna() -> Callable:
	return func(p: Vector3) -> Color:
		var band := fposmod(p.length() * 40.0, 1.0) < 0.25
		return _pick(ANTENNA) * (0.65 if band else 1.0)


func _wing() -> Callable:
	return func(p: Vector3) -> Color:
		var vein := scale_noise.get_noise_3dv(p) > -0.05
		var c: Color
		if vein:
			c = Color("#6e4f2e"); c.a = 0.85
		else:
			c = Color(["#c9a465", "#a07d45", "#e2c58a", "#b88f52"][rng.randi() % 4]); c.a = 0.55
		return Color(c.r * rng.randf_range(0.9, 1.1), c.g * rng.randf_range(0.9, 1.1), c.b, c.a)


# Tattered bottom edge for cloth: strips of different lengths.
func _tattered(strips: int) -> Callable:
	var lengths := []
	for i in strips:
		lengths.append(rng.randf_range(0.55, 1.0))
	return func(u: float, v: float) -> bool:
		var i := clampi(int((u + 0.5) * strips), 0, strips - 1)
		var f := fposmod((u + 0.5) * strips, 1.0)
		return v < lengths[i] - 0.25 * absf(f - 0.5) and absf(u) < 0.5


# ------------------------------------------------------------ geometry

func _filled(count: int, value: float) -> Array:
	var a := []
	a.resize(count)
	a.fill(value)
	return a


func _bezier(p0: Vector3, p1: Vector3, p2: Vector3, p3: Vector3, count: int) -> Array:
	var out := []
	for i in count:
		var t := float(i) / (count - 1)
		out.append(p0.bezier_interpolate(p1, p2, p3, t))
	return out


# Adds a triangle cut into k x k trixels; "inside" is a point inside the
# volume, used to point the normals outwards.
func _add(a: Vector3, b: Vector3, c: Vector3, inside: Vector3, color_fn: Callable, surface := 0) -> void:
	var longest := maxf(a.distance_to(b), maxf(b.distance_to(c), c.distance_to(a)))
	var k := maxi(1, ceili(longest / TARGET_EDGE))
	var P := func(i: int, j: int) -> Vector3: return a + (b - a) * (float(i) / k) + (c - a) * (float(j) / k)
	for i in k:
		for j in k - i:
			_emit(P.call(i, j), P.call(i + 1, j), P.call(i, j + 1), inside, color_fn, surface)
			if j < k - i - 1:
				_emit(P.call(i + 1, j), P.call(i + 1, j + 1), P.call(i, j + 1), inside, color_fn, surface)


func _emit(a: Vector3, b: Vector3, c: Vector3, inside: Vector3, color_fn: Callable, surface: int) -> void:
	var cen := (a + b + c) / 3.0
	var n := (b - a).cross(c - a).normalized()
	if n.dot(cen - inside) < 0:
		n = -n
	var jitter := Vector3(rng.randf_range(-1, 1), rng.randf_range(-1, 1), rng.randf_range(-1, 1)) * 0.35
	n = (n + jitter).normalized()
	var col: Color = color_fn.call(cen)
	verts[surface].append_array(PackedVector3Array([a, b, c]))
	norms[surface].append_array(PackedVector3Array([n, n, n]))
	cols[surface].append_array(PackedColorArray([col, col, col]))


func _tube(points: Array, radii: Array, sides: int, flatten: float, color_fn: Callable) -> void:
	var rings := []
	var normal := Vector3.ZERO
	for i in points.size():
		var t: Vector3 = (points[mini(i + 1, points.size() - 1)] - points[maxi(i - 1, 0)]).normalized()
		if normal == Vector3.ZERO:
			normal = t.cross(Vector3.FORWARD if absf(t.z) < 0.9 else Vector3.UP).normalized()
		normal = (normal - t * normal.dot(t)).normalized()
		var bn := t.cross(normal)
		var ring := []
		for k in sides:
			var ang := TAU * k / sides
			ring.append(points[i] + normal * cos(ang) * radii[i] * flatten + bn * sin(ang) * radii[i])
		rings.append(ring)
	for i in points.size() - 1:
		var inside: Vector3 = (points[i] + points[i + 1]) / 2.0
		for k in sides:
			var k2 := (k + 1) % sides
			_add(rings[i][k], rings[i + 1][k], rings[i + 1][k2], inside, color_fn)
			_add(rings[i][k], rings[i + 1][k2], rings[i][k2], inside, color_fn)
	for end in [0, points.size() - 1]:
		var inward: Vector3 = points[1] - points[0] if end == 0 else points[end - 1] - points[end]
		var inside: Vector3 = points[end] + inward.normalized() * 0.001
		for k in sides:
			_add(points[end], rings[end][k], rings[end][(k + 1) % sides], inside, color_fn)


func _ellipsoid(c: Vector3, r: Vector3, basis: Basis, lat_steps: int, lon_steps: int, color_fn: Callable) -> void:
	var P := func(i: int, j: int) -> Vector3:
		var lat := -PI / 2 + PI * i / lat_steps
		var lon := TAU * j / lon_steps
		return c + basis * Vector3(r.x * cos(lat) * cos(lon), r.y * sin(lat), r.z * cos(lat) * sin(lon))
	for i in lat_steps:
		for j in lon_steps:
			var p00: Vector3 = P.call(i, j)
			var p10: Vector3 = P.call(i + 1, j)
			var p01: Vector3 = P.call(i, j + 1)
			var p11: Vector3 = P.call(i + 1, j + 1)
			if i > 0:
				_add(p00, p10, p01, c, color_fn)
			if i < lat_steps - 1:
				_add(p10, p11, p01, c, color_fn)


func _box(c: Vector3, size: Vector3, color_fn: Callable) -> void:
	var h := size / 2.0
	var corners := []
	for i in 8:
		corners.append(c + Vector3(h.x * (1 if i & 1 else -1), h.y * (1 if i & 2 else -1), h.z * (1 if i & 4 else -1)))
	for f in [[0, 1, 3, 2], [4, 6, 7, 5], [0, 4, 5, 1], [2, 3, 7, 6], [0, 2, 6, 4], [1, 5, 7, 3]]:
		_add(corners[f[0]], corners[f[1]], corners[f[2]], c, color_fn)
		_add(corners[f[0]], corners[f[2]], corners[f[3]], c, color_fn)


# A flat part made of real trixels: the triangle lattice (TrixelGeometry)
# with half-edge "cell", cut to the outline mask(u, v) (u across from -0.5
# to 0.5, v down from 0 to 1) and bent by bulge(u, v) along the normal.
func _panel(origin: Vector3, across: Vector3, down: Vector3, width: float, length: float, cell: float,
		mask: Callable, bulge: Callable, color_fn: Callable, surface := 0) -> void:
	var nrm := across.cross(down).normalized()
	var cols_n := ceili(width / cell) + 2
	var rows_n := ceili(length / (cell * TrixelGeometry.ROW_HEIGHT)) + 1
	var to3d := func(v: Vector2i) -> Vector3:
		var x := v.x * cell - width / 2.0
		var y := v.y * TrixelGeometry.ROW_HEIGHT * cell
		return origin + across * x + down * y + nrm * float(bulge.call(x / width, y / length))
	for y in rows_n:
		for x in cols_n:
			var vs: Array = TrixelGeometry.cell_vertices(TrixelGeometry.Shape.TRIANGLE, x, y)
			var cen := (Vector2(vs[0]) + Vector2(vs[1]) + Vector2(vs[2])) / 3.0
			var u := (cen.x * cell - width / 2.0) / width
			var v := cen.y * TrixelGeometry.ROW_HEIGHT * cell / length
			if v > 1.0 or not mask.call(u, v):
				continue
			var a: Vector3 = to3d.call(vs[0])
			var b: Vector3 = to3d.call(vs[1])
			var c: Vector3 = to3d.call(vs[2])
			_emit(a, b, c, (a + b + c) / 3.0 - nrm, color_fn, surface)


func _make_mesh() -> ArrayMesh:
	var mesh := ArrayMesh.new()
	for s in 2:
		var arrays := []
		arrays.resize(Mesh.ARRAY_MAX)
		arrays[Mesh.ARRAY_VERTEX] = verts[s]
		arrays[Mesh.ARRAY_NORMAL] = norms[s]
		arrays[Mesh.ARRAY_COLOR] = cols[s]
		mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
		var m := StandardMaterial3D.new()
		m.vertex_color_use_as_albedo = true
		m.vertex_color_is_srgb = true
		m.cull_mode = BaseMaterial3D.CULL_DISABLED
		m.roughness = 0.45 if s == 0 else 0.6
		m.metallic = 0.35 if s == 0 else 0.0
		m.metallic_specular = 0.7
		if s == 1:
			m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA_DEPTH_PRE_PASS
		mesh.surface_set_material(s, m)
	return mesh


# ------------------------------------------------------------ scene

func _setup_scene() -> void:
	var env := WorldEnvironment.new()
	var e := Environment.new()
	e.background_mode = Environment.BG_COLOR
	e.background_color = Color("#0d0b0c")
	e.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	e.ambient_light_color = Color("#6a5a50")
	e.ambient_light_energy = 0.4
	e.tonemap_mode = Environment.TONE_MAPPER_FILMIC
	e.glow_enabled = true
	e.glow_intensity = 0.35
	env.environment = e
	add_child(env)
	var key := DirectionalLight3D.new()
	key.rotation_degrees = Vector3(-30, -35, 0)
	key.light_color = Color("#ffe2b0")
	key.light_energy = 2.0
	add_child(key)
	var fill := DirectionalLight3D.new()
	fill.rotation_degrees = Vector3(-10, 60, 0)
	fill.light_color = Color("#8090c0")
	fill.light_energy = 0.45
	add_child(fill)
	var rim := DirectionalLight3D.new()
	rim.rotation_degrees = Vector3(-20, 170, 0)
	rim.light_color = Color("#ffc080")
	rim.light_energy = 0.9
	add_child(rim)

	var cam := Camera3D.new()
	cam.position = Vector3(0.05, 1.12, 5.6)
	cam.fov = 30
	add_child(cam)

	var ui := CanvasLayer.new()
	add_child(ui)
	for v in [["FRONT  VIEW", 300.0], ["SIDE  VIEW", 860.0]]:
		var l := Label.new()
		l.text = v[0]
		l.position = Vector2(v[1], 670)
		l.add_theme_font_size_override("font_size", 28)
		l.add_theme_color_override("font_color", Color("#d8ccb8"))
		ui.add_child(l)
	var hint := Label.new()
	hint.text = "Only coloured triangles (trixels), no textures · drag to turn · Space: turntable"
	hint.position = Vector2(16, 10)
	hint.add_theme_font_size_override("font_size", 14)
	hint.add_theme_color_override("font_color", Color("#8a8078"))
	ui.add_child(hint)


func _unhandled_input(event: InputEvent) -> void:
	if event is InputEventKey and event.pressed and event.keycode == KEY_SPACE:
		turntable = not turntable
	elif event is InputEventMouseButton and event.button_index == MOUSE_BUTTON_LEFT:
		dragging = event.pressed
	elif event is InputEventMouseMotion and dragging:
		for v in views:
			v.rotate_y(event.relative.x * 0.01)


func _process(delta: float) -> void:
	if turntable:
		for v in views:
			v.rotate_y(delta * 0.5)
