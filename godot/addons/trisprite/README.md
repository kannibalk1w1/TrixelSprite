# TriSprite for Godot 4

Imports TriSprite `.trixel` files (trixel, hexel and pixel sprites) straight
into Godot. No export step and no command-line tool are needed. The addon reads
the native cell data, so nothing is lost in a raster conversion.

Tested with Godot 4.7.1 (Forward+/Vulkan and Compatibility/OpenGL). It uses
only Godot 4.2+ API (`ZIPReader`).

## Install

1. Unzip `trisprite-godot-addon-<version>.zip` (from the TriSprite
   release or CI artifacts) into your project's folder, or copy
   `addons/trisprite/` into your project's `addons/` folder.
2. *Project › Project Settings › Plugins*: enable **TriSprite**.
3. Put `.trixel` files in the project. Each one imports as a scene. Drag it
   into a scene, or `load("res://art/hero.trixel").instantiate()`.

## Backends (Import dock › Backend)

| Backend | Node | Frames | Notes |
|---------|------|--------|-------|
| **Dynamic 2D** (default) | `TrixelCanvas2D` | all, with tags | Native triangles, no texture. Per-cell access at runtime. |
| **Mesh 2D** | `MeshInstance2D` | one (`frame`) | Static vertex-colour mesh. No script at runtime. |
| **Mesh 3D** | `MeshInstance3D` | one (`frame`) | XY plane, Y up, faces towards +Z. Unshaded, double-sided, sRGB vertex colours. |
| **Raster 2D** | `AnimatedSprite2D` | all, tags as animations | Textures rendered at `raster_scale`, nearest filtering. Pixel for pixel the same as TriSprite's PNG export. |
| **Dynamic 3D** | `TrixelCanvas3D` | all, with tags | Like Dynamic 2D, as a `MeshInstance3D` in the XY plane (as Mesh 3D). `cell_at` takes a local `Vector3`. |

Options:
- `centered`: origin at the canvas centre (else the top-left corner);
- `unit_2d`: pixels per half triangle edge;
- `unit_3d`: metres per half triangle edge;
- `raster_scale`: pixels per half triangle edge;
- `frame`: the frame used by the mesh backends;
- `autoplay`: tag played at start.

## TrixelCanvas2D and TrixelCanvas3D at runtime

```gdscript
@onready var art: TrixelCanvas2D = $Hero

func _unhandled_input(event):
    if event is InputEventMouseButton and event.pressed:
        var cell := art.cell_at(art.to_local(event.position))   # exact triangle hit test
        if cell.x >= 0:
            art.set_cell(cell.x, cell.y, Color.RED)            # repaint one trixel
```

- Cells: `get_cell(x, y)`, `set_cell(x, y, color)`, `cell_at(local_pos)`,
  `cell_polygon(x, y)`, `get_rect()`.
- Animation: `play(tag)`, `stop()`, `frame`, the `animation_finished(tag)`
  signal.
- Data: `frames` (RGBA bytes per frame), `durations`, `tags`, `cell_shape`,
  `vertical`, `cell_width`, `cell_height`.
- The canvas meshes have triangles for every cell, also empty ones, so
  `set_cell` changes only the colours of that cell in the GPU buffer
  (`TrixelMesh.update_cell`). No mesh is rebuilt.

## Scripting without the importer

```gdscript
var doc := TrixelDocument.open("res://art/hero.trixel")   # doc.error is "" on success
var rgba := doc.compose(0)                                # frame 0, one RGBA per cell
var mesh := TrixelMesh.build(doc.cell_shape, doc.width, doc.height, rgba, 8.0, true, false, doc.vertical)
var image := TrixelRaster.rasterize(doc.cell_shape, doc.width, doc.height, rgba, 16, doc.vertical)
```

`doc.vertical` is true for vertical lattices (trixels that point left/right,
pointy-top hexels). Every `TrixelGeometry`, `TrixelMesh` and `TrixelRaster`
function takes it as an optional last argument; it defaults to `false`.

## Limits

- All 16 layer blend modes are supported, with the same integer results as
  TriSprite (checked against the PNG export of the `blend_modes` fixture).
- The mesh backends use one frame; use a Dynamic or Raster backend for
  animation.
- Changing `frames`, `unit`, `vertical` or the size rebuilds the meshes.
  Each frame's mesh is built the first time it is shown.
- `TrixelCanvas3D` uses an alpha-blended material, because any cell can
  become transparent. Use Mesh 3D for an opaque, static sprite.
- The raster backend draws in GDScript at import time: about 0.2 s per
  64×64 trixel frame at scale 8, and 3 s per 64×64 hexel frame (1544×1787 px).

## License

MIT (`LICENSE.md`). The TriSprite editor itself is GPL-2.0.

## Demo

`godot/` is also a demo project. Open it in Godot (or run
`godot --path godot`) to see the backends side by side. You can paint
triangles with the mouse; `examples/demo.gd` is the code.

`examples/sphere.tscn` (`godot --path godot res://examples/sphere.tscn`)
wraps trixels onto a geodesic sphere. The icosahedron's 20 faces are N×N
trixel triangles, and laid flat they form a net that is an ordinary
trixel sprite. Hexels on the same lattice give a Goldberg sphere: all
hexagons except 12 pentagons at the icosahedron's corners. Keys: T/H mode,
+/- size, G grid, 1–6 colour. Drag to turn, click to paint (on the sphere
or on the net). Checked: 20·N² trixels cover exactly 4π with outward
faces, and every hexel has 6 trixels except exactly 12 with 5 (N = 3–18).

`examples/wasp_knight.tscn` is a character (front and side view) made only
of individually coloured triangles, with no textures. The flat parts (wings, cloth,
armour shards) are trixel-lattice panels cut by an outline mask. The
volumes (head, armour, limbs) are tubes and ellipsoids, with every face
cut into small trixels. All of it is procedural, in `examples/wasp_knight.gd`.

## Tests

```sh
godot --headless --editor --quit --path godot          # once: register class names
godot --headless --path godot --script res://tests/run_tests.gd -- tests/fixtures
```

Also run by `ctest` (`godot_addon_tests`) when `godot` is on the PATH.
