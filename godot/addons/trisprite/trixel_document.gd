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
		if mode != "normal" and mode != "multiply":
			error = "Layer \"%s\" uses the \"%s\" blend mode. The Godot importer supports normal and multiply: merge the layer in TriSprite, or hide it." % [layer.get("name", ""), mode]
			return PackedByteArray()
		var multiply := mode == "multiply"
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
						"grayscale":
							r = cells[ci * 2]; g = r; b = r; a = cells[ci * 2 + 1]
						_:
							var index: int = cells[ci]
							if index == transparent_index or index >= palette.size():
								continue
							var c: PackedByteArray = palette[index]
							r = c[0]; g = c[1]; b = c[2]; a = c[3]
					var o := (sy * width + sx) * 4
					if multiply:
						r = mul_un8(out[o], r); g = mul_un8(out[o + 1], g); b = mul_un8(out[o + 2], b)
					_blend_normal(out, o, r, g, b, a, opacity)
	return out
