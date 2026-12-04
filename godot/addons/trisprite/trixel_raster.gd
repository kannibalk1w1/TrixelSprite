# TriSprite for Godot | Copyright (c) 2026 TriSprite contributors | MIT license
#
# Raster images of composed cells: every pixel takes the color of the cell
# under its centre (crisp edges, no seams). The output is the same, pixel
# for pixel, as the PNG export of TriSprite.
@tool
class_name TrixelRaster
extends RefCounted


## "scale" is pixels per world unit (half a triangle edge, or one square).
## vertical: the cells use a vertical lattice (TrixelGeometry).
static func rasterize(shape: int, width: int, height: int, rgba: PackedByteArray, scale: int,
		vertical := false) -> Image:
	var size := TrixelGeometry.raster_size(shape, width, height, scale, vertical)
	var data := PackedByteArray()
	data.resize(size.x * size.y * 4)
	for py in size.y:
		var wy := (py + 0.5) / scale
		var row := py * size.x * 4
		for px in size.x:
			var c := TrixelGeometry.cell_at(shape, Vector2((px + 0.5) / scale, wy), vertical)
			if c.x < 0 or c.y < 0 or c.x >= width or c.y >= height:
				continue
			var o := (c.y * width + c.x) * 4
			if rgba[o + 3] == 0:
				continue
			var d := row + px * 4
			data[d] = rgba[o]; data[d + 1] = rgba[o + 1]; data[d + 2] = rgba[o + 2]; data[d + 3] = rgba[o + 3]
	return Image.create_from_data(size.x, size.y, false, Image.FORMAT_RGBA8, data)
