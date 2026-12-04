# Known Issues

## Upstream (pre-existing, not caused by TriSprite)

- On unmodified upstream `master` (`5f8c7ed90`), 15 upstream test binaries
  do not compile or link. 5 of them now link and pass, because app-lib
  declares the libraries it uses (M4, M6): `extension_format_tests`,
  `split_filename_tests`, `errno_tests`, `filename_formatter_tests`,
  `ini_file_tests`. The full original list is: `image_tests`, `remap_tests`, `sprite_tests`,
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
- After heavy drawing with the grid on, a few grid-line pixels at the
  canvas edge (one short segment, about 20 pixels) can be shaded slightly
  differently from a full repaint. Cell colours always match. The next
  full repaint (scroll or zoom) makes them consistent.
- A full-view trixel repaint costs about 1–2 ms (1700×950 pixels), roughly
  2× a pixel sprite. Fractional zooms below 100% use longer periods and are
  slower than whole-number zooms.

Saving and data:
- Trixel sprites can only be saved as `.trixel`. Other formats refuse them
  on purpose (FILE_FORMAT.md §1).
- Crash recovery keeps the cell shape for the normal "Open" action. The
  fallback "raw images" recovery modes (`read_document_with_raw_images`)
  still create square-pixel sprites.
- File › Export Rendered PNG… exports the current frame. For animations,
  GIF and sprite sheets, use Sprite › Render to Pixel Sprite… and then the
  normal exporters. Export Sprite Sheet refuses trixel/hexel sprites
  directly.
- Render to Pixel Sprite turns background layers into normal layers (the
  area outside the cells is transparent). Indexed cels that are linked
  across frames with different palettes use the palette of their first
  frame.

Editing:
- Rectangle and ellipse tools still trace their outlines in index space.
  The outline cells are edge-connected along rows, but the shapes are
  rectangles and ellipses of cell indices, not lattice-aligned shapes.
- Round and square brushes larger than 1 cell are lattice shapes (disc or
  big triangle; a hexagon for hexels). Brush pressure does not change
  their size. Image (custom) brushes are still stamped in index space. The
  eraser defaults to an 8-cell brush.
- Selection marching ants follow cell edges. Layer edges and transform
  handles still use cell bounding boxes.
- Flip and rotate (180°, ±60°, ±120°) use exact lattice transforms. Rotate
  Canvas 90° turns the whole sprite into the other lattice orientation
  (horizontal ↔ vertical). Rotating a cel or range by 90°, Sprite Size,
  Edit › Shift (wrap) and the transform scale/rotate handles stay disabled
  for trixel and hexel sprites.
- Rotate Canvas 90° on a canvas that is not symmetric about a vertex moves
  the art by one cell; some cells go past the canvas edge (kept on normal
  layers, removed from the background after a confirmation). Four turns
  give back the original exactly.
- Flipping or rotating a selected area is not supported yet (the commands
  are disabled while a selection is visible). Rotations about triangle
  centroids or edge midpoints are not offered yet.
- Moves snap to lattice translations (TRIXEL_GEOMETRY.md §6). With a 1-cell
  step the drag can feel coarse on trixels: horizontal moves go in steps of
  two cell columns (one full triangle).
- Crop, trim and canvas size may make the canvas one column wider than
  requested, to keep the lattice aligned.
- The scripting API can still set cel positions that are not lattice
  translations.
- Import Sprite Sheet into a trixel/hexel sprite reads image pixels as cells.
- Tiled mode is disabled for trixel/hexel sprites. View › Show › Grid and
  Pixel Grid both show the lattice grid (the rectangular custom grid is not
  used for these sprites).
- The pre-render decorator uses square-pixel coordinates.
- Symmetry on trixel/hexel sprites:
  - the centre snaps to the nearest valid lattice vertex (or hexel centre);
  - the drag handles of the diagonal axes are still placed for 45° lines;
  - the 90° mode acts as 180°;
  - brushes larger than one cell are mirrored per cell centre, not as a
    shape.
- Zooming with the mouse keeps the world point under the cursor fixed. It does
  not use LibreSprite's sub-pixel centring logic.

UI:
- The checkerboard background is computed in cell space, so tiles are
  N × N cells.
- The lattice orientation (horizontal or vertical) is chosen in *New
  Sprite*. Rotate Canvas 90° changes it by turning the art; there is no
  command that changes the orientation without turning the art (that
  cannot be exact), and no hexagonal canvas mask.
- Vertical sprites render about 2 ms slower per full-HD redraw than
  horizontal ones (the rasteriser swaps the image). Normal editing only
  redraws small areas.
- Symmetry on vertical sprites keeps the screen directions of each mode
  (the diagonal modes still mirror about the 60° and 120° lines, which are
  not lattice lines there).

## Exports and the Godot addon

- SVG and mesh exports (CLI and File menu) export one frame. The File menu
  uses the default options (scale 16, merged regions, centre origin, unit 1,
  palette texture). Use `trisprite-cli` for the other options.
- glTF/GLB was checked with Godot 4.7's importer only. Blender and Unity
  were not available for testing.
- Godot addon:
  - The Mesh 2D and Mesh 3D backends use one frame (use Dynamic 2D/3D or
    Raster 2D for animation).
  - The canvas nodes draw triangles for empty cells too (fully
    transparent), so `set_cell` can update colours in place. A sprite with
    many empty cells has more vertices than with the Mesh backends.
    `TrixelCanvas3D` is alpha-blended, so it is sorted with other
    transparent objects.
  - The in-place GPU update was checked with Vulkan and OpenGL. With
    `--headless` (dummy renderer) the update is not visible in
    `surface_get_arrays`; the tests skip that check there.
  - The Raster 2D backend rasterises in GDScript at import time: about
    0.2 s per 64×64 trixel frame at scale 8, and 3 s per 64×64 hexel frame.
  - The Compatibility (OpenGL) renderer shows 3D vertex colours up to 2
    levels off the sprite colour (sRGB conversion). Forward+ (Vulkan) and
    all 2D backends are exact.

## Release and packaging (M6)

- The Linux AppImage/tar.gz and the Windows zip are made only in CI (no
  `strace`/`patchelf` and no Windows machine here). CI checks only that
  they start (`--version`, `trisprite-cli info`); the editor UI from these
  packages was not tested on a desktop. The installer is built only for
  `v*` tags and has not run yet. The Godot addon zip was tested locally.
- The Linux packages bundle glibc with sharun. They are built on Ubuntu
  24.04.
- No macOS package (LibreSprite's macOS workflow was removed).
- Settings moved to `~/.config/trisprite` (`%AppData%\TriSprite`).
  Settings of earlier TriSprite builds, which used LibreSprite's folder,
  are not copied over.
- The Godot Asset Library needs a public repository or a public download
  URL; the repository is private for now.
- The window title is not translated (the language files have a key for
  "LibreSprite 1.3-dev" only).
