# TriSprite for Godot | Copyright (c) 2026 TriSprite contributors | MIT license
#
# Builds triangle meshes straight from composed cells (no raster).
@tool
class_name TrixelMesh
extends RefCounted


## A mesh with one triangle per trixel (6 per hexel, 2 per square) and
## vertex colors. "rgba" is width * height * 4 bytes (TrixelDocument.compose).
## unit: output units per world unit (half a triangle edge).
## centered: origin at the canvas centre, else at the top-left corner.
## three_d: false gives 2D vertices with Y down (for MeshInstance2D and
## TrixelCanvas2D); true gives 3D vertices in the XY plane with Y up,
## front faces towards +Z, and an unshaded vertex-color material.
## vertical: the cells use a vertical lattice (TrixelGeometry).
## keep_empty: also make triangles for empty cells, so every cell has fixed
## vertices and update_cell() can change it in place. Else empty cells are
## left out, and the result is null when every cell is empty.
static func build(shape: int, width: int, height: int, rgba: PackedByteArray,
		unit: float, centered: bool, three_d: bool, vertical := false,
		keep_empty := false) -> ArrayMesh:
	var pivot := TrixelGeometry.world_size(shape, width, height, vertical) / 2.0 if centered else Vector2.ZERO
	var verts2 := PackedVector2Array()
	var verts3 := PackedVector3Array()
	var colors := PackedColorArray()
	var translucent := false
	for y in height:
		for x in width:
			var o := (y * width + x) * 4
			var a: int = rgba[o + 3]
			if a == 0 and not keep_empty:
				continue
			translucent = translucent or a < 255
			var color := Color8(rgba[o], rgba[o + 1], rgba[o + 2], a)
			for tri in TrixelGeometry.cell_triangles(shape, x, y, vertical):
				var p := []
				for v in tri:
					p.append((TrixelGeometry.vertex_to_world(shape, v, vertical) - pivot) * unit)
				if three_d:
					var q := [Vector3(p[0].x, -p[0].y, 0), Vector3(p[1].x, -p[1].y, 0), Vector3(p[2].x, -p[2].y, 0)]
					# Godot front faces are clockwise as seen by the camera (from +Z).
					var cross: float = (q[1].x - q[0].x) * (q[2].y - q[0].y) - (q[1].y - q[0].y) * (q[2].x - q[0].x)
					if cross > 0:
						q = [q[0], q[2], q[1]]
					verts3.append_array(PackedVector3Array(q))
				else:
					verts2.append_array(PackedVector2Array(p))
				colors.append_array(PackedColorArray([color, color, color]))
	if colors.is_empty():
		return null

	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = verts3 if three_d else verts2
	arrays[Mesh.ARRAY_COLOR] = colors
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	if three_d:
		mesh.surface_set_material(0, material_3d(translucent or keep_empty))
	return mesh


## Vertices of one cell in a mesh from build(): 3 per trixel, 18 per
## hexel, 6 per square.
static func vertices_per_cell(shape: int) -> int:
	return [6, 3, 18][shape]


## Changes the color of cell (x, y) in a mesh built with keep_empty. Only
## the color bytes of that cell are sent to the GPU.
static func update_cell(mesh: ArrayMesh, shape: int, width: int, x: int, y: int, color: Color) -> void:
	var n := vertices_per_cell(shape)
	var format := mesh.surface_get_format(0)
	var count := mesh.surface_get_array_len(0)
	var stride := RenderingServer.mesh_surface_get_format_attribute_stride(format, count)
	var offset := RenderingServer.mesh_surface_get_format_offset(format, count, Mesh.ARRAY_COLOR)
	var first := (y * width + x) * n
	var data := PackedByteArray()
	data.resize(n * stride)
	for v in n:
		var o := v * stride + offset
		data[o] = color.r8; data[o + 1] = color.g8; data[o + 2] = color.b8; data[o + 3] = color.a8
	if stride == 4:
		mesh.surface_update_attribute_region(0, first * stride, data)
	else:
		# Other attributes share the buffer: send each color on its own.
		for v in n:
			mesh.surface_update_attribute_region(0, (first + v) * stride + offset, data.slice(v * stride + offset, v * stride + offset + 4))


## Unshaded, double-sided material that shows the vertex colors as they
## are in the sprite (sRGB).
static func material_3d(translucent: bool) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	m.vertex_color_use_as_albedo = true
	m.vertex_color_is_srgb = true
	m.cull_mode = BaseMaterial3D.CULL_DISABLED
	if translucent:
		m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	return m
