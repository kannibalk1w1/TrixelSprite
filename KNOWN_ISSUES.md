# Known Issues

## Upstream (pre-existing, not caused by TriSprite)

- 15 upstream test binaries do not compile or link on unmodified upstream
  `master` (`5f8c7ed90`): `image_tests`, `remap_tests`, `sprite_tests`,
  `render_tests`, `accelerator_ui_tests`, `grid_ui_tests`,
  `extension_format_tests`, `file_tests`, `split_filename_tests`,
  `color_tests`, `document_api_tests`, `document_range_tests`,
  `errno_tests`, `filename_formatter_tests`, `ini_file_tests`. Examples: the
  `Palette(frame_t, int)` constructor no longer exists, and `Cel*` vs
  `shared_ptr<Cel>`. Some of these would be useful regression tests for
  pixel sprites; fixing them is a candidate task.
- `CMakeLists.txt` looks only for a system `tinyxml2`, although a copy is
  vendored in `third_party/` (BUILDING.md workaround).
- On first launch, bundled format scripts request file permissions in a
  series of dialogs.

## Trixel and hexel sprites (current limitations)

Everything below applies to hexel sprites too, unless it says "trixel
only". In addition, for hexels:
- There is no command yet to convert a hexel sprite to a trixel sprite. The
  geometry (`hex::trixelsOfHex`) and the JSON `trixels` template are ready.
- The hexel grid draws every hexagon outline, so shared edges are drawn twice
  (cosmetic, slightly darker).

Saving and data:
- Trixel sprites can only be saved as `.trixel`. Other formats refuse them
  on purpose (FILE_FORMAT.md §1).
- Crash recovery keeps the cell shape for the normal "Open" action. The
  fallback "raw images" recovery modes (`read_document_with_raw_images`)
  still create square-pixel sprites.
- Rendered PNG and cell JSON export are available (File › Export Rendered
  PNG… / Export Cell Data). They export the current frame only. Sprite sheet
  and GIF export still go through the generic path and are blocked by the
  save guard (M3).

Editing:
- Rectangle and ellipse tools still trace their outlines in index space.
  The outline cells are edge-connected along rows, but the shapes are
  rectangles and ellipses of cell indices, not lattice-aligned shapes.
- Brushes larger than 1 cell are square/circle stamps in index space.
  Their outline cursor (`BRUSH_BOUNDARIES`) is drawn from cell bounding boxes,
  so it does not match the triangle shape exactly. The eraser defaults to an
  8-cell brush.
- Flood fill uses square 4/8-connectivity, not triangle edge connectivity (M4).
- Selection marching ants, layer edges and transform handles use cell
  bounding boxes, not triangle outlines.
- Square rotate, flip and arbitrary rotation commands are still enabled for
  trixel sprites. They do not preserve the triangle lattice (M4: native
  transforms). Flipping horizontally around an odd width also changes parity.
- Moving cels or selections by an odd `dx+dy` flips triangle orientation.
  Not yet audited (TRIXEL_GEOMETRY.md §6).
- The custom (rectangular) grid and tiled mode are disabled for trixel sprites.
- The pre-render decorator and symmetry guide lines use square-pixel
  coordinates.
- Zooming with the mouse keeps the world point under the cursor fixed. It does
  not use LibreSprite's sub-pixel centring logic.

UI:
- The menu item is still called "Pixel Grid"; for trixel sprites it toggles
  the triangle grid.
- The checkerboard background is computed in cell space, so tiles are
  N × N cells.
- Only the horizontal-row lattice (`rows-v1`) is supported. There is no
  portrait grid and no hexagonal canvas mask yet.
