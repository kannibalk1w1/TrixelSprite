# TriSprite for Godot | Copyright (c) 2026 TriSprite contributors | MIT license
#
# Reads a .trixel file (FILE_FORMAT.md §3) and composes its frames.
# Like the reference reader, it refuses input it does not understand: it
# never guesses, and it never falls back to square cells.
@tool
class_name TrixelDocument
extends RefCounted

const MAX_FORMAT_VERSION := 1
# cellShape -> { lattice name: vertical }
const _SHAPES := {
	"square": [TrixelGeometry.Shape.SQUARE, { "square": false }],
	"triangle": [TrixelGeometry.Shape.TRIANGLE, { "rows-v1": false, "columns-v1": true }],
	"hexagon": [TrixelGeometry.Shape.HEXAGON, { "hex-flat-v1": false, "hex-pointy-v1": true }],
}
const _MODES := ["rgba", "grayscale", "indexed"]

## Empty when the file was read without problems.
var error := ""

var cell_shape: int = TrixelGeometry.Shape.TRIANGLE
## True for a vertical lattice (trixels point left/right, pointy-top hexels).
var vertical := false
var width := 0
var height := 0
var color_mode := "rgba"
var transparent_index := 0
## Milliseconds per frame.
var durations := PackedInt32Array()
## Each: { "frame": int, "colors": Array of PackedByteArray(r, g, b, a) }.
var palettes := []
## Each: { "name", "from", "to", "direction" }.
var tags := []
## Each: the manifest layer dictionary.
var layers := []
## Each: { "x", "y", "opacity", "w", "h", "cells": PackedByteArray }.
var cel_data := []
## Each: { "layer", "frame", "data" }.
var cels := []


static func open(path: String) -> TrixelDocument:
	var doc := TrixelDocument.new()
	var zip := ZIPReader.new()
	var err := zip.open(path)
	if err != OK:
		doc.error = "Cannot open \"%s\" as a .trixel (ZIP) file: %s" % [path, error_string(err)]
		return doc
	doc._read(zip)
	zip.close()
	return doc


func frame_count() -> int:
	return durations.size()


func _fail(message: String) -> bool:
	if error.is_empty():
		error = message
	return false


func _int_in(value, lo: int, hi: int, what: String) -> int:
	if typeof(value) != TYPE_FLOAT and typeof(value) != TYPE_INT:
		_fail("%s is not a number" % what)
		return lo
	if float(value) != floorf(float(value)) or value < lo or value > hi:
		_fail("%s is out of range: %s" % [what, str(value)])
		return lo
	return int(value)


func _read(zip: ZIPReader) -> bool:
	var files := zip.get_files()
	if not files.has("manifest.json"):
		return _fail("manifest.json is missing")
	var m = JSON.parse_string(zip.read_file("manifest.json").get_string_from_utf8())
	if typeof(m) != TYPE_DICTIONARY:
		return _fail("manifest.json is not valid JSON")
	if m.get("format") != "trisprite":
		return _fail("Not a TriSprite file")
	if _int_in(m.get("formatVersion"), 1, 1 << 30, "formatVersion") > MAX_FORMAT_VERSION:
		return _fail("The file was made by a newer TriSprite (format version %s)" % str(m.get("formatVersion")))

	var g = m.get("geometry")
	if typeof(g) != TYPE_DICTIONARY or not _SHAPES.has(g.get("cellShape")) \
			or not _SHAPES[g.get("cellShape")][1].has(g.get("lattice")):
		return _fail("Unknown cell geometry")
	cell_shape = _SHAPES[g["cellShape"]][0]
	vertical = _SHAPES[g["cellShape"]][1][g["lattice"]]

	width = _int_in(m.get("width"), 1, 65535, "width")
	height = _int_in(m.get("height"), 1, 65535, "height")
	color_mode = str(m.get("colorMode"))
	if not _MODES.has(color_mode):
		return _fail("Unknown colorMode")
	transparent_index = _int_in(m.get("transparentIndex", 0), 0, 255, "transparentIndex")

	if typeof(m.get("frames")) != TYPE_ARRAY or m["frames"].is_empty():
		return _fail("The file has no frames")
	for f in m["frames"]:
		durations.append(_int_in(f.get("duration") if f is Dictionary else null, 1, 65535, "frame duration"))

	for p in m.get("palettes", []):
		var colors := []
		for hex in p.get("colors", []):
			colors.append(_parse_color(str(hex)))
		palettes.append({ "frame": _int_in(p.get("frame"), 0, 65535, "palette frame"), "colors": colors })
	if color_mode == "indexed" and palettes.is_empty():
		return _fail("Indexed file without a palette")

	for t in m.get("tags", []):
		var tag := {
			"name": str(t.get("name", "")),
			"from": _int_in(t.get("from"), 0, durations.size() - 1, "tag start"),
			"to": _int_in(t.get("to"), 0, durations.size() - 1, "tag end"),
			"direction": str(t.get("direction", "forward")),
		}
		if tag["from"] > tag["to"] or not ["forward", "reverse", "pingpong"].has(tag["direction"]):
			return _fail("Invalid tag \"%s\"" % tag["name"])
		tags.append(tag)

	if typeof(m.get("layers")) != TYPE_ARRAY:
		return _fail("The file has no layer list")
	for i in m["layers"].size():
		var l = m["layers"][i]
		if typeof(l) != TYPE_DICTIONARY or not ["image", "folder"].has(l.get("type")):
			return _fail("Layer %d has an unknown type" % i)
		var parent := _int_in(l.get("parent", -1), -1, i - 1, "layer parent")
		if parent >= 0 and layers[parent]["type"] != "folder":
			return _fail("Layer %d is inside a layer that is not a folder" % i)
		if l["type"] == "image":
			_int_in(l.get("opacity"), 0, 255, "layer opacity")
		layers.append(l)

	var mode_code: int = _MODES.find(color_mode)
	var cell_bytes: int = [4, 2, 1][mode_code]
	for d in m.get("celData", []):
		var entry := str(d.get("image", ""))
		if not files.has(entry):
			return _fail("Cel entry \"%s\" is missing" % entry)
		var bin := zip.read_file(entry)
		if bin.size() < 16 or bin.slice(0, 4).get_string_from_ascii() != "TRXC":
			return _fail("Cel entry \"%s\" is not cell data" % entry)
		if bin.decode_u16(4) != 1 or bin[6] != mode_code or bin[7] != 0:
			return _fail("Cel entry \"%s\" has an unknown version, colour mode or encoding" % entry)
		var w := bin.decode_u32(8)
		var h := bin.decode_u32(12)
		if w < 1 or h < 1 or w > 65535 or h > 65535 or bin.size() != 16 + w * h * cell_bytes:
			return _fail("Cel entry \"%s\" has a wrong size" % entry)
		cel_data.append({
			"x": _int_in(d.get("x"), -(1 << 30), 1 << 30, "cel x"),
			"y": _int_in(d.get("y"), -(1 << 30), 1 << 30, "cel y"),
			"opacity": _int_in(d.get("opacity"), 0, 255, "cel opacity"),
			"w": w, "h": h, "cells": bin.slice(16),
		})

	var used := {}
	for c in m.get("cels", []):
		var cel := {
			"layer": _int_in(c.get("layer"), 0, layers.size() - 1, "cel layer"),
			"frame": _int_in(c.get("frame"), 0, durations.size() - 1, "cel frame"),
			"data": _int_in(c.get("data"), 0, cel_data.size() - 1, "cel data"),
		}
		if layers[cel["layer"]]["type"] != "image":
			return _fail("A cel is on a folder layer")
		var key := Vector2i(cel["layer"], cel["frame"])
		if used.has(key):
			return _fail("Two cels on one layer and frame")
		used[key] = true
		cels.append(cel)
	return error.is_empty()


static func _parse_color(hex: String) -> PackedByteArray:
	var out := PackedByteArray()
	for i in [1, 3, 5, 7]:
		out.append(hex.substr(i, 2).hex_to_int())
	return out


# -------------------------------------------------------------- compositing
# Integer formulas from LibreSprite doc/blend_funcs.cpp, as in the reference
# decoder, so the result is the same as in the editor.

static func mul_un8(a: int, b: int) -> int:
	var t := a * b + 0x80
	return ((t >> 8) + t) >> 8


static func _blend_normal(out: PackedByteArray, o: int, r: int, g: int, b: int, a: int, opacity: int) -> void:
	if out[o + 3] == 0:
		out[o] = r; out[o + 1] = g; out[o + 2] = b; out[o + 3] = mul_un8(a, opacity)
		return
	if a == 0:
		return
	var sa := mul_un8(a, opacity)
	var ra: int = out[o + 3] + sa - mul_un8(out[o + 3], sa)
	for k in 3:
		var d: int = out[o + k]
		var s: int = [r, g, b][k]
		# Truncation toward zero, like the C++ integer division.
		out[o + k] = d + int(float((s - d) * sa) / ra)
	out[o + 3] = ra


const BLEND_MODES := ["normal", "multiply", "screen", "overlay", "darken", "lighten",
		"color_dodge", "color_burn", "hard_light", "soft_light", "difference",
		"exclusion", "hsl_hue", "hsl_saturation", "hsl_color", "hsl_luminosity"]


static func _hard_light(b: int, s: int) -> int:
	if s < 128:
		return mul_un8(b, s << 1)
	var s2 := (s << 1) - 255
	return b + s2 - mul_un8(b, s2)


static func _channel(mode: String, b: int, s: int) -> int:
	match mode:
		"multiply": return mul_un8(b, s)
		"screen": return b + s - mul_un8(b, s)
		"overlay": return _hard_light(s, b)
		"darken": return mini(b, s)
		"lighten": return maxi(b, s)
		"color_dodge":
			if b == 0:
				return 0
			var t := 255 - s
			return 255 if b >= t else (b * 255 + t / 2) / t
		"color_burn":
			if b == 255:
				return 255
			var t := 255 - b
			return 0 if t >= s else 255 - (t * 255 + s / 2) / s
		"hard_light": return _hard_light(b, s)
		"soft_light":
			# LibreSprite uses the same formula on both sides of 0.5.
			var fb := b / 255.0
			var fs := s / 255.0
			var r := fb - (1.0 - 2.0 * fs) * fb * (1.0 - fb)
			return int(r * 255 + 0.5)
		"difference": return absi(b - s)
		"exclusion": return b + s - 2 * mul_un8(b, s)
	return s


static func _lum(c: Array) -> float:
	return 0.3 * c[0] + 0.59 * c[1] + 0.11 * c[2]


static func _set_lum(c: Array, l: float) -> void:
	var d := l - _lum(c)
	c[0] += d; c[1] += d; c[2] += d
	var lu := _lum(c)
	var n: float = minf(c[0], minf(c[1], c[2]))
	var x: float = maxf(c[0], maxf(c[1], c[2]))
	if n < 0:
		for k in 3:
			c[k] = lu + (((c[k] - lu) * lu) / (lu - n))
	if x > 1:
		for k in 3:
			c[k] = lu + (((c[k] - lu) * (1 - lu)) / (x - lu))


# The MIN/MID/MAX macros of LibreSprite pick variables, so ties pick the
# same variable as in C++.
static func _set_sat(c: Array, s: float) -> void:
	var gb_min := 1 if c[1] < c[2] else 2
	var mn := 0 if c[0] < c[gb_min] else gb_min
	var gb_max := 1 if c[1] > c[2] else 2
	var mx := 0 if c[0] > c[gb_max] else gb_max
	var md: int
	if c[0] > c[1]:
		md = 1 if c[1] > c[2] else (2 if c[0] > c[2] else 0)
	else:
		md = (2 if c[2] > c[0] else 0) if c[1] > c[2] else 1
	if c[mx] > c[mn]:
		c[md] = ((c[md] - c[mn]) * s) / (c[mx] - c[mn])
		c[mx] = s
	else:
		c[md] = 0.0
		c[mx] = 0.0
	c[mn] = 0.0


static func _sat(c: Array) -> float:
	return maxf(c[0], maxf(c[1], c[2])) - minf(c[0], minf(c[1], c[2]))


# Source color after the blend mode, before normal compositing
# (rgba_blender_* in doc/blend_funcs.cpp).
static func _blend_source(mode: String, out: PackedByteArray, o: int, r: int, g: int, b: int) -> Array:
	if not mode.begins_with("hsl_"):
		return [_channel(mode, out[o], r) & 0xff, _channel(mode, out[o + 1], g) & 0xff,
				_channel(mode, out[o + 2], b) & 0xff]
	var back := [out[o] / 255.0, out[o + 1] / 255.0, out[o + 2] / 255.0]
	var src := [r / 255.0, g / 255.0, b / 255.0]
	var c: Array
	match mode:
		"hsl_hue":
			c = src
			_set_sat(c, _sat(back))
			_set_lum(c, _lum(back))
		"hsl_saturation":
			var l := _lum(back)
			c = back
			_set_sat(c, _sat(src))
			_set_lum(c, l)
		"hsl_color":
			c = src
			_set_lum(c, _lum(back))
		_:
			c = back
			_set_lum(c, _lum(src))
	return [int(255.0 * c[0]) & 0xff, int(255.0 * c[1]) & 0xff, int(255.0 * c[2]) & 0xff]


func _palette_at(frame: int) -> Array:
	var pal: Array = palettes[0]["colors"]
	for p in palettes:
		if p["frame"] <= frame:
			pal = p["colors"]
	return pal


func _layer_visible(index: int) -> bool:
	var i := index
	while i >= 0:
		if not layers[i].get("visible", true):
			return false
		i = layers[i].get("parent", -1)
	return true


## Composes the visible layers of a frame. Returns width * height * 4
## bytes (RGBA, row-major); empty cells have alpha 0. On error (an
## unsupported blend mode) it sets "error" and returns empty bytes.
func compose(frame: int) -> PackedByteArray:
	var out := PackedByteArray()
	out.resize(width * height * 4)
	var palette := _palette_at(frame) if color_mode == "indexed" else []
	for li in layers.size():
		var layer: Dictionary = layers[li]
		if layer["type"] != "image" or not _layer_visible(li):
			continue
		var mode := str(layer.get("blendMode", "normal"))
		if not BLEND_MODES.has(mode):
			error = "Layer \"%s\" uses the unknown blend mode \"%s\"." % [layer.get("name", ""), mode]
			return PackedByteArray()
		for cel in cels:
			if cel["layer"] != li or cel["frame"] != frame:
				continue
			var d: Dictionary = cel_data[cel["data"]]
			var opacity := mul_un8(d["opacity"], int(layer.get("opacity", 255)))
			var cells: PackedByteArray = d["cells"]
			for cy in d["h"]:
				var sy: int = cy + d["y"]
				if sy < 0 or sy >= height:
					continue
				for cx in d["w"]:
					var sx: int = cx + d["x"]
					if sx < 0 or sx >= width:
						continue
					var r: int; var g: int; var b: int; var a: int
					var ci: int = cy * d["w"] + cx
					match color_mode:
						"rgba":
							r = cells[ci * 4]; g = cells[ci * 4 + 1]; b = cells[ci * 4 + 2]; a = cells[ci * 4 + 3]
							if r == 0 and g == 0 and b == 0 and a == 0:
								continue    # the mask color: not drawn
						"grayscale":
							r = cells[ci * 2]; g = r; b = r; a = cells[ci * 2 + 1]
							if r == 0 and a == 0:
								continue
						_:
							var index: int = cells[ci]
							if index == transparent_index or index >= palette.size():
								continue
							var c: PackedByteArray = palette[index]
							r = c[0]; g = c[1]; b = c[2]; a = c[3]
					var o := (sy * width + sx) * 4
					if mode != "normal":
						var c := _blend_source(mode, out, o, r, g, b)
						r = c[0]; g = c[1]; b = c[2]
					_blend_normal(out, o, r, g, b, a, opacity)
	return out
