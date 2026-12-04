# Development Log

Newest entries first. Each entry records what was done, what was verified and
what is still an assumption.

## 2026-12-04 — M6: private repository, rebrand, examples, packaging, CI

Decisions (owner): user-visible rebrand plus program name and own settings
folder; CI for Linux and Windows only; packages AppImage, tar.gz, Windows
zip, Godot addon zip; new example artwork.

- Private repository `kannibalk1w1/TrixelSprite` (remote `origin`).
- Rebrand: `PACKAGE` "TriSprite", version 0.1-dev; About credits
  LibreSprite and Aseprite; new cube-of-six-trixels icon (all sizes,
  `.ico`, SVG); splash = `mountain_lake` example; Help links point to this
  repository (LibreSprite docs kept, marked as such). Program
  `trisprite` (CMake target unchanged), data in `share/trisprite`,
  settings in `~/.config/trisprite`. Desktop entry, metainfo, `.trixel`
  MIME type, thumbnailer (`trisprite-cli export-png` for `.trixel`).
- `trisprite-cli make-examples`: four examples painted from cell centres.
- Packaging scripts and `.github/workflows/trisprite.yml` (BUILDING.md).

Verified locally:
- About, title, Home logo and splash on screen (Xvfb); settings written to
  `~/.config/trisprite/` in a scratch `HOME`.
- Fixtures regenerated after the rebrand: byte-identical. ctest 39/50, the
  same 11 upstream failures.
- Examples: resave byte-identical; Godot addon loads and composes every
  frame; its raster equals the CLI PNG.
- Godot addon zip: unzipped into a new project, plugin enabled, examples
  imported as `TrixelCanvas2D` scenes.
- Thumbnailer script on two `.trixel` files.
- The CI fixture check run by hand.

First green CI run on `78b90d2`, after five fix commits for Ubuntu's
toolchain:
- Tests link without a real `she::log` (weak stub).
- `she` links its X11 libraries; SDL2 `main()` is in its own file, so
  tests with their own `main` do not get it.
- `app-lib` declares the libraries it uses (`ini_file_tests` now passes:
  40/50 locally, 10 known upstream failures).
- Ubuntu's libarchive writes other ZIP header bytes, so the golden test
  compares `.trixel` files by entries; the glTF palette texture is a
  stored PNG, so `.gltf` bytes do not depend on zlib (goldens updated).

CI result: Linux ctest 38/38 (known broken excluded), fixtures, examples,
`verify.cjs`, Godot 4.7.1 addon tests, AppImage starts (`--version`),
tar.gz `trisprite-cli info`; Windows build and CLI smoke test.

Not verified: the packaged editor UI on a real desktop; the Windows
installer (tag builds only).

## 2026-12-04 — Rotate Canvas 90° switches the lattice orientation

- Turning a horizontal lattice by 90° gives the vertical lattice exactly,
  so this is the conversion command for existing art. *Sprite › Rotate
  Canvas › 90 CW / 90 CCW* (and the `Rotate` command with angle ±90) are
  enabled for whole trixel/hexel sprites. `rotate_lattice_sprite_90()`
  swaps each cel (image and position), then mirrors it in the new lattice
  with the existing `transform_cells_image` (TRIXEL_GEOMETRY.md §9). One
  transaction: canvas size, new `cmd::SetLatticeOrientation`, cel images
  and positions; the selection is removed.
- **Fixed a crash and a silent error with layers in folders.** `CelsRange`
  (used by `Sprite::cels()`, `uniqueCels()`, `getImageRef()` and
  `replaceImage()`) used `Layer::getNext()`, which never goes into folders.
  Whole-sprite lattice flips and rotations left folder cels in place, and
  replacing their images crashed. `CelsRange` now walks the layer tree.
  This upstream iterator is also used by other upstream code (remap, image
  lists), which now also sees cels in folders.

Verified (scripted with `libresprite -b --script`, on 9 lattice fixtures,
horizontal and vertical, trixels and hexels, odd and even sizes):
- 4 × CW and CW then CCW give PNG exports byte-identical to the original.
- Undo restores the original (also the lattice name); redo gives the
  rotated sprite again.
- Direction: each result matches the original PNG turned the same way
  (100% where the canvas is symmetric, 96% with a one-cell shift
  otherwise), and does not match the other direction.
- `layers` fixture: the cel in a folder now turns with the rest (a crash
  before the `CelsRange` fix).
- Editor on screen (Xvfb): the rotated iso-cube sprite shows as a
  vertical lattice with a matching grid.
- ctest: 39 pass, the same 11 upstream tests do not build. The upstream
  `CelsRange` tests (`sprite_tests`) are among those that do not build.

## 2026-12-04 — M5 finished in the Godot addon

- Blend modes: all 16 LibreSprite modes in `TrixelDocument.compose()` and in
  `trixel.js`, ported from `doc/blend_funcs.cpp` with its quirks (soft
  light uses one formula on both sides of 0.5; HSL modes use doubles,
  truncate, and keep the tie rules of the `MIN`/`MID`/`MAX` macros). The
  mask colour (rgba 0,0,0,0) is skipped, as in the renderer.
- New fixture `blend_modes`: 15 mode layers, one row each, on a varied
  base with equal channels, grays and partial alpha; layer and cel opacity.
- Faster `set_cell`: `TrixelMesh.build(..., keep_empty)` gives every cell
  fixed vertices; `TrixelMesh.update_cell` writes only that cell's colours
  with `surface_update_attribute_region`. 200×120 trixels: 51.5 ms for a
  rebuild, about 0.001 ms for an update (Vulkan).
- `TrixelCanvas3D` (a `MeshInstance3D`) and the importer backend
  "Dynamic 3D" (added last in the list, so old import settings keep their
  meaning). Playback is shared with `TrixelCanvas2D` in `TrixelAnimation`.

Verified:
- Godot tests: 290/290 headless; 305/305 with Vulkan and with OpenGL (adds
  a GPU read-back check of `set_cell` for each fixture).
- `verify.cjs`: 5439/5439 checks on 15 fixtures.
- Mutation checks: a wrong soft-light rounding, a changed HSL tie rule and
  an off-by-one vertex offset in `update_cell` each make the tests fail.
- Not verified: the 3D canvas on screen in the demo scene (it was not
  added to the demo, which has local changes).

## 2026-12-04 — Vertical lattices (user request)

Request: a canvas whose left and right edges are straight instead of
zigzag. Design agreed before coding: an orientation per sprite, saved in
the file; cells stay in screen order.

- `doc::Lattice` = cell shape + `LatticeOrientation`. A vertical lattice is
  the horizontal one with X and Y swapped (TRIXEL_GEOMETRY.md §9), so all
  existing, tested rules are reused through `swap_xy`:
  - new `lattice_*` helpers in `hex_geometry.*` (vertex to world, cell at,
    centre, canvas size, cells in a rect, neighbours, lines);
  - `cell_outline`, `region_outline`, translations, aligned rects, brushes,
    flood fill and transforms take a `Lattice`. Transforms keep their screen
    meaning (`to_horizontal`: `swap · R^r M^m · swap = R^−r (R^3 M)^m`).
  - `render::Projection` holds a `Lattice`; vertical results are the
    swapped horizontal results. New `vertexToCanvas()` replaces four copies
    of the vertex-to-screen formula in the editor.
  - Rasteriser: draws the horizontal lattice into a swapped buffer, then
    swaps it back in 32×32 tiles.
- File format: lattice names `columns-v1` and `hex-pointy-v1`. Horizontal
  files are byte-identical to before. Older readers reject the new names.
  Crash backups store the orientation after the shape (`TROR` marker).
- Cell JSON, SVG, glTF/OBJ and sprite-sheet exports; the reference decoder
  (`trixel.js`) and the Godot addon (optional `vertical` argument, so
  existing scripts keep working).
- *New Sprite* has an *Orientation* row (disabled for pixel sprites); the
  `NewFile` command takes `orientation=horizontal|vertical`.
- Verified:
  - all existing goldens unchanged; new fixtures `columns_iso_cubes` and
    `hexels_pointy` (the swapped `iso_cubes` and `hexels` cells);
  - new tests: outlines clockwise, centre → cell, neighbours share one
    edge, straight left/right canvas edges, translations, screen-direction
    transforms, rasteriser = per-pixel lookup for vertical lattices, and
    the vertical fixture renders are the exact transposes of the horizontal
    ones at scales 1, 3, 8 and 13;
  - `verify.cjs`: 2369/2369 checks on 14 fixtures; Godot addon: 220/220
    (raster pixel-identical to the C++ PNGs);
  - ctest: 39 pass, the same 11 upstream binaries do not build;
  - Xvfb: opened the vertical fixture, pencil and line strokes, created a
    10×8 vertical hexel sprite in the dialog, flood fill, grid, saved
    (`columns-v1` in the manifest) and exported the saved file.
    Screenshots: `docs/trisprite/vertical-trixels.png`,
    `docs/trisprite/vertical-hexels.png`.
- Timing (1920×1080, 300×300 cells): horizontal 1.5 ms (4×) / 0.9 ms (16×),
  vertical 3.4 ms / 2.4 ms.

## 2026-12-03 — M5.2: Godot 4 importer

- `godot/addons/trisprite/` (GDScript, Godot 4.2+ API, tested with 4.7.1):
  - `TrixelDocument`: reads `.trixel` with `ZIPReader`. Checks the manifest,
    geometry, ranges, `TRXC` headers and sizes, layer parents, and cel
    placement. Composes frames with the integer blend formulas of the
    reference decoder (normal, multiply; other modes give a clear error).
  - `TrixelGeometry`: port of the reference geometry (`trixel_at`,
    `hex_of_trixel`, templates, sizes with the same rounding as the PNG
    export).
  - `TrixelMesh`: 2D (Y down) or 3D (Y up, clockwise front faces, unshaded
    sRGB vertex-colour material).
  - `TrixelRaster`: pixel-centre rule, as in the C++ renderer.
  - `TrixelCanvas2D`: dynamic node; it draws native triangles, plays
    frames and tags, and has `get_cell`/`set_cell`/`cell_at`/
    `cell_polygon`.
  - `import_plugin.gd`: `.trixel` → scene, with the backends Dynamic 2D,
    Mesh 2D, Mesh 3D and Raster 2D (tags become `SpriteFrames` animations;
    reverse and ping-pong are unrolled; frame durations in ms).
- Verified:
  - `godot/tests/run_tests.gd`, 180 checks on the 12 fixtures:
    - the raster at scale 16 is pixel-identical to the committed C++ PNGs;
    - 2D mesh triangle count and colour of each triangle;
    - 3D winding, bounds and material;
    - `cell_at` finds every cell; `set_cell` changes one cell;
    - all four backends pack and instantiate; raster animations and
      durations are correct;
    - 7 kinds of broken or unknown files are refused.
    Mutation checks: a row height of 1.732 fails 4 raster checks; ignored
    cel opacity fails the `layers` raster; a wrong colour channel fails 5
    mesh checks.
  - ctest: `godot_addon_scan` (editor class scan) and `godot_addon_tests`.
    They pass from a clean `.godot` folder.
  - Real editor import in a fresh project: `.import` files use the
    `trisprite.trixel` importer. After changing the backend in the
    `.import` file and reimporting, the scenes load as `TrixelCanvas2D`,
    `MeshInstance3D` and `AnimatedSprite2D` (animations `default`,
    `move`).
  - On screen (Xvfb, cell centroids sampled):
    - Vulkan on the RTX 4070: all backends exact;
    - OpenGL Compatibility (llvmpipe): 2D exact, 3D within 2 levels.
- Timing: mesh build for 64×64 cells takes 9 ms (trixel) and 44 ms
  (hexel). Raster at scale 8 takes 0.23 s (trixel, 520×886) and 3.2 s
  (hexel, 1544×1787) per frame.
- An `autoplay` tag that does not exist now gives a warning. It was
  silent before; found during the import test.

## 2026-12-03 — M5.1: SVG and mesh export

- `trisprite/vector_export.*`:
  - `color_regions`: per colour, the edges of all its cells; shared edges
    cancel; the rest are chained into closed loops; straight runs are
    joined.
  - `export_svg`: even-odd paths in world units, `fill-opacity` for
    translucent colours, optional seam stroke.
  - `build_mesh`: triangles per cell, Y up, counter-clockwise, vertices
    shared per colour.
  - `export_obj`, `export_gltf` (`.gltf` with base64 buffer, or `.glb`).
- `raster_export`: `compose_frame` and `encode_png` split out, so other
  exports can use them. The fixture PNGs are byte-identical after the
  change.
- CLI: `export-svg` and `export-mesh`. Editor: *File › Export SVG…* and
  *Export Mesh (glTF/OBJ)…*. Running both commands through a script gives
  output byte-identical to the CLI for svg, gltf, glb and obj.
- Design change during the work. The first glTF version used `COLOR_0`
  vertex colours. Godot 4.7's importer kept them, but its material had
  `vertex_color_use_as_albedo = false` (also with no material at all), so
  the mesh would render white. glTF also multiplies `COLOR_0` with the
  base colour. The default is now a palette texture, with texel-centre UVs,
  nearest filtering and exact sRGB values. `--vertex-colors` keeps the
  old way as an option.
- Verified:
  - C++ `vector_export_tests`:
    - even-odd coverage at each cell centroid and at 4–7 points near its
      corners, for random trixel, hexel and square sprites, in merged and
      per-cell mode;
    - face areas, winding, cell and colour of every face;
    - GLB/glTF/OBJ structure, and an empty sprite.
    A wrong row height made 2 of the 3 tests fail (mutation check).
  - Golden `.svg` and `.gltf` files for all 12 fixtures. `fixtures_tests`
    compares them byte for byte.
  - `verify.cjs` (independent JS):
    - parses each SVG and checks that each cell centroid is in exactly one
      path, of its colour;
    - decodes each glTF and its embedded PNG palette and compares the
      triangles and colours with the JS reference mesh;
    - checks winding.
    1687/1687 checks pass. A changed SVG colour and a moved vertex or UV
    are each caught.
  - librsvg renders of the SVGs match the PNG exports, except antialiased
    edge pixels. No seams are visible.
  - Godot 4.7.1 (`GLTFDocument`, headless): `iso_cubes` gives 24
    triangles, a 3×1 palette and face colours `f0c878`/`b4783c`/`6e461e`
    (exactly the sprite). `transparency` keeps all 6 alpha levels, with
    transparency on. Filter is nearest; the material is unshaded.
- Not verified: Blender and Unity imports (not installed).

## 2026-12-03 — Cause of the remaining lag: 1000 Hz mouse input

- The owner's timing log (Wayland, OpenGL renderer, 2560×1540 window,
  trixel 32×32 at 100–3200%) showed:
  - about 1000 mouse moves per second (a 1000 Hz mouse);
  - each move took 0.5 ms (zoomed out) to 1.05 ms (800%+) to handle,
    with each move doing its own synchronous repaint;
  - so at high zoom, handling took more than one second per second of
    input. Events piled up: input age at the UI grew from 7 ms to 215 ms.
    Zoomed out there was no lag, which matches the owner's observation.
  - Rasterising and the screen flip were small (0.005 ms per rect and
    about 1.1 ms per frame).
- Fix (`ui/manager.cpp`): consecutive mouse moves in one batch of window
  events become one move to the last position. Other events (buttons,
  keys, wheel) flush the pending move first, so order and click positions
  stay exact. Freehand strokes stay continuous because tools join
  consecutive points.
- Xvfb check: line drag handled 64 moves and merged 237; panning handled
  49 and merged 181; input age at the UI was about 0 ms. A fast pencil
  scribble drew without gaps.
- This affects pixel sprites too (upstream behaviour).

## 2026-12-03 — Optional timing log (`TRISPRITE_PROFILE`)

- Requested by the project owner, to measure lag on their own machine.
- `base/profiler.*` with once-per-second summaries (count, avg, max,
  total), output to stderr or a file. Instrumented:
  - SDL2 backend: poll age of mouse events, flip/present, driver and
    renderer, window size and UI scale. `she::Event` gained a timestamp.
  - UI manager: message pump, display flip, UI age of mouse events.
  - View scroll.
  - Editor: mouse-move handling, full and incremental paints (rectangle
    count, area), the trixel and square render paths, lattice grid, brush
    preview. A context line logs sprite shape/size, zoom, view size and
    grid state when they change.
- First observation on Xvfb: most UI frames copy the whole window to the
  screen (`screen-flip-px` ≈ 2 million pixels per flip at 1910×1070), even
  when only a small canvas area changed. This is cheap on Xvfb (about
  2 ms) and may be the expensive part on a real high-resolution or scaled
  display. It applies to pixel sprites too.

## 2026-12-03 — Performance round 3: periodic rasteriser

- Report: still lagging while holding a line and moving back and forth, and
  while panning.
- Measured (1910×1070 window, 600%):
  - Line back and forth: repaint 1.64 ms for trixel vs 0.49 ms for a pixel
    sprite of the same screen size.
  - Panning repaints only exposed strips (0.2 ms per paint).
  - I could not reproduce the lag itself on Xvfb. The display path
    (SDL present) is the same for pixel and trixel sprites.
- What was still clearly worse for trixels: full-view repaints. 1700×950
  took 9.3 ms at 600% and 23 ms at 200% (a pixel sprite's scaled copy is
  far cheaper). These matter whenever the whole view repaints.
- Fix: periodic rows. With zoom num/den, moving num·2 pixels moves pixel
  centres by exactly 2·den half-edges, which maps trixel (x,y) to
  (x+2·den, y) (hexels: num·6 pixels → q+2·den). The rasteriser computes
  runs for the first period of each row with the exact check, then repeats
  them across the row with shifted cells. `Zoom::num()/den()` added.
- Exactness: new test with 2,600-pixel-wide rows, unique colour per cell,
  trixel and hexel, 10 zooms including fractional, random offsets. Also
  byte-identical fixture PNGs and `verify.cjs` 1627/1627.
- Results, 1700×950 full view (old → new):
  - trixel at 200/600/1200/2400%: 23.5/9.3/5.0/2.7 → 1.8/0.8/0.7/0.6 ms;
  - hexel at 200/600/1200/2400%: 26.2/11.2/5.8/3.2 → 1.5/1.0/0.9/0.7 ms.
  In the editor, the line back-and-forth repaint went 1.64 → 0.75 ms.

## 2026-12-03 — Performance round 2 and grid toggle

- Report: still lagging at 600% and higher with the grid off, and the grid
  would not turn on.
- End-to-end timing of `DrawingState::onMouseMove` (tool step plus the
  synchronous repaint), 1910×1070 window, Line-tool drag:
  - trixel 64×64 at 600%: 9.2 ms per move;
  - **pixel 65×111 at 600% (same screen size): 10.1 ms per move**.
  So this was not trixel-specific.
- Cause (upstream LibreSprite): `Editor::drawSpriteClipped` clips the
  screen graphics, but draws through an unclipped editor graphics object.
  For each of the ~18–24 update rectangles per move, the whole editor
  background around the canvas, the borders and the grid were repainted.
  Timing per rectangle: sprite 0.03 ms, everything else 0.29 ms.
- Fix: clip the editor graphics to the screen area of each update
  rectangle. This is exactly the area that is repainted first; it grows
  below 100% zoom, where the sprite area is enlarged. Result:
  - trixel 9.2 → **1.1 ms** per move;
  - pixel 10.1 → **0.55 ms** per move.
- The tighter clipping exposed a bug: the tool dirty area was the box of the
  stroke points (plus the square brush bounds). Trixel/hexel lines can leave
  that box by a cell, and lattice brushes are wider, so some changed cells
  were not repainted (visible as cut-off strokes when comparing incremental
  and full repaints). `ToolLoopManager::calculateDirtyArea` now adds a
  margin for trixel/hexel sprites.
- Check, incremental vs full repaint after a fast freehand scribble with the
  grid on, compared pixel by pixel in the editor viewport:
  - pixel sprite: 0 differences;
  - trixel and hexel: cell colours identical, plus one ~20-pixel grid-line
    segment at the canvas edge (in KNOWN_ISSUES.md).
- Grid toggle: on trixel/hexel sprites, View › Show › Grid (Shift+G) now
  shows the lattice grid too. The lattice grid no longer fades with zoom:
  Pixel Grid's auto-opacity made it about 28% at 600%, nearly invisible.
- Test notes:
  - several runs I labelled "trixel" had actually created hexel sprites
    (the dialog kept the previous choice and the click did not register);
    the final trixel run was verified with a dialog screenshot;
  - ImageMagick AE counts are fuzzy, so I counted exact differences;
  - differences in UI chrome (palette hover, the splitter) were excluded.

## 2026-12-03 — Performance: line-tool drag lag

- Report from the project owner: lag while dragging the Line tool on a
  trixel sprite.
- `perf` was not usable (sandbox blocks perf events), so I measured with a
  standalone benchmark and temporary timers around render, raster, grid and
  blit (removed again before commit).
- Findings:
  - Every mouse move repaints about 9–28 small rectangles.
  - The trixel grid redrew every lattice line of the whole sprite for each
    rectangle. The hexel grid redrew every hexagon (cost grows with sprite
    size).
  - The rasteriser did a full cell lookup for every pixel.
- Fixes:
  - **Grid:** only cells near the painted area. Each edge is drawn once (by
    the up triangle / lower hexel, border edges by the inner cell), from
    vertex to vertex, so pixels do not depend on how the update is split.
  - **Rasteriser:** fills runs. It estimates where the next trixel starts in
    a pixel row, then checks the pixels on both sides with the exact
    lookup. The output is identical to the per-pixel lookup.
- Exactness:
  - new test `RunFillMatchesPerPixelLookup` (trixel and hexel, fractional
    zooms, random offsets);
  - all fixture PNGs regenerate byte-identical;
  - `verify.cjs` 1627/1627.
- Results:
  - Benchmark, 600×440 repaint: zoom 24 trixel 2.53 → 0.51 ms, hexel
    4.86 → 0.57 ms. Zoom 6 is about the same (1.9 → 1.8 ms).
  - Editor, 1910×1070 window, 64×64 trixel sprite at 1200%, 200 Line-drag
    moves, same script for old and new code: paint work per move went from
    **14.5 ms** (grid 9.9, raster 4.3) to **2.5 ms** (grid 0.65, raster 1.5).
- Side effect: 4 upstream test binaries now link and pass (see
  KNOWN_ISSUES.md). `ctest`: 36/47 pass.

## 2026-12-03 — M4.5 lattice brushes

- `doc/lattice_brush.*`:
  - round brush = trixels with centroid within `(size−1)·2/√3` (size 2 is
    the cell and its 3 neighbours);
  - square-type brush = a big triangle of side N pointing like the clicked
    cell;
  - hexels use a hexagon of radius N−1.
  4 tests: N² cells and N(N+1)/2 same-orientation cells for triangles;
  edge-connected, 3-fold symmetric discs; 3r(r+1)+1 hexels.
- `BrushPointShape` stamps these cells on trixel/hexel sprites (in sprite
  coordinates). The brush cursor outlines the brush region with
  `region_outline`.
- UI: a size-3 round brush stamped a 3-fold symmetric cluster; the hover
  preview and outline match the stamp.
- M4 is closed, except flipping/rotating a selected area (follow-up).

## 2026-12-03 — M4.4 lattice symmetry

- `doc::compose` and `doc::symmetry_group`. Tests: composition matches
  applying twice for all 144 pairs; group sizes 1, 2, 2, 3, 6, 4, 6, 12.
- `app::tools::LatticeSymmetry` with `groupForMode` and `centerFor`. New
  modes `ROTATIONAL_120` and `ROTATIONAL_60` with "3×" and "6×" buttons in
  the context bar.
- Fixed while testing: the symmetry guides were placed with square-pixel
  zoom (pre-existing code) and did not show the snapped centre. Guides and
  the rotation handle now use the lattice centre, and diagonal guides follow
  the 60° lattice lines.
- UI:
  - 6× symmetry with one click gave 6 cells. Python checked, with plain
    floating-point geometry, that they are closed under a 60° rotation about
    vertex (8,5).
  - Horizontal + 45° gave a 12-fold rosette, with guides through the centre.

## 2026-12-03 — M4.3 selection outlines on cell edges

- `doc::region_outline()` gives the lattice edges between selected and
  unselected cells (1 new test: single cells, shared edges, vertex contact,
  the 6 trixels of a hexel → the hexel's 6 edges, hexel pairs, clipping).
- `Editor::drawMask` draws those edges for trixel/hexel sprites as
  1-pixel checked lines (marching ants).
- UI: the magic wand on a cube face selected exactly its 2-trixel rhombus
  with ants on its triangle edges. A rectangular marquee shows a zigzag
  outline of whole cells.
- Next in M4: symmetry (2/3/6-way), triangle/hexagon brushes, and
  transforming a selected area.

## 2026-12-03 — M4.1–M4.2 flood fill and lattice transforms

- `floodfill_cells()` gives edge-connected fills (3 neighbours for trixels,
  6 for hexels) in sprite coordinates. Square sprites and non-contiguous
  mode use the original scanline fill. 4 tests, including 600 random images
  against independent components (which also regression-tests the
  original square fill).
  - UI: a down triangle above an up triangle (corner contact only), in a
    cel at an odd offset. The bucket filled only the clicked one.
- `doc/lattice_transform.*`: exact D6 symmetries with integer `(m,n)` basis
  maths, trixel and hexel cell maps, `canvas_center()`, and
  `transform_cells_image()`. 6 tests against floating-point world rotation.
  Mutation check: reversing the rotation direction fails 3 tests.
- `app/util/lattice_cels.*` applies a transform to cels in one transaction:
  - linked cels are changed once;
  - background layers are clipped after a confirmation;
  - the selection is cleared.
  Flip and Rotate use it for trixel/hexel sprites. New ±60° / ±120° menu
  items; 90° stays disabled.
  - UI: on the iso-cube fixture, Rotate Canvas 60 CW kept every cube as
    three rhombi; Flip Horizontal mirrored them; two undos restored a
    rendered PNG byte-identical to the original. A hexel fixture rotated by
    60° about a hexel centre.

## 2026-12-03 — M3 layers and animation

- **Fixed a silent corruption path.** `DocumentExporter` (Export Sprite
  Sheet and the `--sheet` batch mode) builds a new square sprite from the cel
  buffers and saves it without the save guard. Trixel art came out as
  distorted square pixels. Both the exporter and the command now refuse
  non-square sprites.
- `trisprite::render_to_pixel_sprite()` and the Sprite › Render to Pixel
  Sprite… command:
  - test: compositing the result equals `render_frame()` for every fixture
    and frame;
  - mutation check: dropping blend modes is caught;
  - linked cels stay linked.
  - UI: the animation fixture at scale 12 gave an 84×41 pixel sprite. The
    GIF has 4 frames with delays of 8/10/12/14 cs. The sheet export gave a
    336×41 PNG and JSON with durations and the ping-pong `move` tag.
- `render_sheet()` + `trisprite-cli export-sheet` (Aseprite array layout,
  plus `meta.cellShape` / `meta.cellScale`), with a test.
- Lattice translations: `doc::is_lattice_translation`,
  `lattice_translation` and `lattice_aligned_rect`, with 2 tests. Applied to
  the Move tool, `PixelsMovement`, paste, `MoveMask` and
  `DocumentApi::cropSprite`. Square transforms are disabled.
  - Two wrong expectations in my first `AlignedRect` test ((1,1) and (3,1)
    already have even `x+y`) were corrected.
  - UI checks:
    - Canvas Size with left border 1 became 2: width 6→8, content shifted 2,
      same orientations;
    - a 3-column cel drag measured as 4 columns (sub-cell start position),
      which is already valid;
    - a one-row drag `(0,1)` snapped to `(1,1)`;
    - Flip H/V are greyed out.
- Animation on trixels verified in the UI: timeline with tag and linked-cel
  bar, onion skin (faded previous/next frames) and ping-pong playback.
- `ctest`: 29/44 (same 15 upstream failures). `verify.cjs` 1627/1627.

## 2026-12-03 — M2.8 hexel sprites

- `doc/hex_geometry.*` adds the flat-top hex lattice on the trixel lattice:
  centres `(3q+2, 2r+(q&1)+1)`, 6 trixels per hexel, the hit test via
  trixel → hexel, cube-coordinate neighbours and lines, and
  `cell_outline()`. 9 tests:
  - the hexes tile the plane;
  - 200,000 random points match an independent point-in-hexagon test;
  - neighbours share exactly one edge;
  - the canvas size is exact;
  - lines are edge-connected.
- `CellShape::Hexagon`, `Sprite::isHexel()/isSquare()`. All non-square paths
  now test `!isSquare()`.
- `render::Projection`: hexagon scales, `cellsToCanvas` / `canvasToCells`
  (now used for trixels too).
- Editor: hexagon grid and hexagon hover outline. Tools use `hex::lineCells`.
  New Sprite offers Pixel / Trixel / Hexel. `cell-shape=hexagon` parameter.
- `.trixel` geometry `hexagon/hex-flat-v1`; the JSON export has `centerRule`,
  vertex and trixel templates, and neighbours by column parity. New fixture
  `hexels`. The existing golden fixtures are unchanged (format stable).
- `trixel.js` supports hexels. `verify.cjs` gives 1627/1627. The hexel
  fixture matches the C++ PNG pixel for pixel, and hexel meshes have 6
  trixel faces.
- UI check:
  - created a 10×6 hexel sprite, saw the scalloped canvas edge, grid and hex
    hover;
  - a fast 3-jump drag gave 10 hexels in one edge-connected chain (checked
    from the saved file with `trisprite-cli` and `trixel.js`).
- `ctest`: 29/44 pass (the same 15 upstream failures).

## 2026-12-03 — M2.6 edge-connected strokes

- `doc::trixel::lineCells()` walks the triangles crossed by the segment
  between two cell centroids. Three new geometry tests: 20,000 random pairs
  are edge-connected with no repeats; every cell is near the segment; simple
  cases.
  - My first expectation, that vertex-only neighbours are 2 steps apart, was
    wrong. Opposite triangles around a vertex are 3 steps apart. I fixed the
    test.
- `Intertwine::forEachLineCell()` sends trixel sprites to `lineCells`, in
  sprite coordinates (the cel origin is added back). It is used by lines,
  freehand, Bézier and pixel-perfect. Pixel-perfect pruning is off for
  trixels.
- UI check:
  - drew a fast shallow freehand drag, a steep drag and a Line-tool line
    with large jumps between mouse events, then saved;
  - decoded the file in Python: yellow (drawn last, intact) is 1
    edge-connected component. The red and blue breaks are exactly the cells
    that later strokes painted over. All strokes together form 1 component
    of 47 cells.

## 2026-12-03 — M2.5 export commands in the editor

- `app/commands/cmd_export_trixel.cpp` adds two commands:
  - `ExportTrixelPng`: options dialog `data/widgets/export_trixel_png.xml`
    with the scale and a live output size;
  - `ExportTrixelJson`.
  Both are in the File menu and both call `trisprite-lib`.
- Verified in the UI:
  - opened `test.trixel`; the dialog showed 272×221 at scale 16 and
    510×415 at scale 30;
  - the PNG was exported, and it is byte-identical to
    `trisprite-cli export-png --scale 30`;
  - the JSON export via the menu is byte-identical to the CLI output.

## 2026-12-03 — M2.3–M2.5 exports, fixtures and reference renderer

- `trisprite-lib` gained:
  - `cells_json` (engine-independent JSON);
  - `raster_export` (render a frame at any scale, write a PNG with libpng);
  - `fixtures` (11 deterministic sample sprites);
  - `common.h` (shared names and layer traversal).
- `trisprite-cli`: `info`, `export-json`, `export-png`, `resave`,
  `make-fixtures`.
- `tests/fixtures/`: `.trixel`, `.json` and `.png` for single triangles,
  hexagon, diamonds, isometric cubes, transparency, layers (folder, multiply,
  offset cel, hidden layer), animation (4 frames, tag, linked cel), odd 7×5
  and even 8×6 borders, indexed colour, and a square-pixel sprite.
  `fixtures_tests` compares them byte for byte (golden files).
- The JSON export skips the transparent palette index on every layer,
  matching the renderer (`BlenderHelper` always skips the mask colour).
- `tools/trixel-viewer/`: `trixel.js` reference decoder, viewer page and
  `verify.cjs`.
  - Result: 1156/1156 checks pass. The JS output equals the C++ PNGs pixel for
    pixel, including multiply blending and alpha.
  - Mutation checks: a rounded row height is caught. Flipped orientation
    parity was first **not** caught, because the mesh checks were
    self-consistent. I added an independent mesh-drawing comparison, and the
    flip is now caught.
  - A tie-break mutation (`>=` → `>`) cannot be caught by raster tests: pixel
    centres never land exactly on an edge, because the row height is
    irrational. Ties are covered by `trixel_geometry_tests`.
- Viewer screenshots with headless Chromium:
  - raster with a selection, generated mesh, exploded mesh;
  - removing one trixel leaves exactly one hole.
  - Fixed antialiasing seams in mesh view (same-colour stroke) and clipping in
    the exploded view (margin).
- `ctest`: 28/43 pass. These are the 21 upstream binaries plus 7 TriSprite
  ones. The other 15 are the same upstream build failures as before.

## 2026-12-03 — M2.2 crash recovery keeps the cell shape

- `app/crash/write_document.cpp` appends `CELL_SHAPE_MARKER` ('TRSH') and a
  byte for the cell shape after the sprite record. `read_document.cpp` reads it
  when present. The backup format has no version field, so a tagged trailer
  keeps old backups readable: they load as square-pixel sprites.
- Added `doc::is_valid_cell_shape()`.
- Verified in the UI:
  - set the recovery period to 1 min in a scratch profile;
  - painted a hexagon on a trixel sprite;
  - waited for the backup (`spr-7.1` ends with `TRSH 01`), then `kill -9`;
  - relaunched, then Recover Lost Sprites › Open: the sprite came back as a
    trixel sprite with the hexagon intact.

## 2026-12-03 — M2.1 native `.trixel` format

- Project owner decisions: stay a fork (not a plugin); add hexels as an M2
  sub-item. Flat-top hexes aligned with the trixel lattice, recorded in
  ROADMAP.md.
- New library `src/trisprite/` (`trisprite-lib`, depends on doc and
  libarchive). It holds the deterministic JSON writer, `encode_native` /
  `decode_native`, and file helpers. The manifest is parsed with the vendored
  `delta/JSON.hpp`, using only its header-only parser and no QuickJS. Writing
  uses our own writer, because delta's objects are unordered maps and would
  make the output non-deterministic.
- `app/file/trixel_format.cpp` registers the `.trixel` extension with
  `FILE_SUPPORT_TRIXEL`.
- Tests (`native_format_tests`, 9 tests):
  - lossless round trip for RGBA, indexed and grayscale; trixel and square;
    odd and even sizes;
  - nested folders, flags, opacity, blend modes, user data, per-frame
    palettes, tags, negative and odd cel offsets, linked cels;
  - byte-identical re-encode;
  - the amendment's "paint, save, reload, every cell unchanged" check;
  - rejection of malformed, newer or unknown-geometry files.
  Mutation check: removing cel opacity or unlinking linked cels in the decoder
  makes the tests fail, so the comparison is effective.
- UI verification (Xvfb):
  - painted a hexagon, a diamond, a side-2 triangle and two corner cells, then
    saved `test.trixel` (884 bytes);
  - Python's `zipfile` decoded exactly those 14 cells and their RGBA values;
  - quit and relaunched with the file: it reopened as a trixel sprite with
    identical artwork, unmodified.

## 2026-12-03 — M0 investigation and M1 geometry proof of concept

### Environment
- CachyOS Linux, GCC 16.2.1, CMake 4.5, Ninja, 28 cores. X11 display; Xvfb
  available for headless UI checks.
- No root access. SDL2_image and tinyxml2 were built into
  `build/_deps/prefix` (BUILDING.md).

### Source
- Merged LibreSprite `upstream/master` (`5f8c7ed90`) into this repository with
  `--allow-unrelated-histories`. This keeps the repository's initial commit
  and makes `upstream` a real remote for future rebases.
- Submodules: `src/flic`, `third_party/simpleini`.

### Baseline (verified)
- `ninja libresprite` builds without changes (1398/1398 steps).
- `ENABLE_TESTS=ON`: 21 test binaries build and pass. 15 upstream test
  binaries do not compile or link on unmodified upstream (KNOWN_ISSUES.md).
- The application starts under Xvfb.

### Investigation
- Full subsystem map in ARCHITECTURE.md §3.
- Key finding: `render::Render` composites per image entry. Zoom is only
  applied while compositing. Compositing at 1:1 gives exactly one colour per
  logical cell, so triangle rasterisation can be a separate final stage.
  Nothing in storage, compositing or undo needed to change.
- Key finding: tools receive positions only through `Editor::screenToEditor`.
  An exact triangle hit test there is enough for pencil, eraser and
  eyedropper to work on trixels.
- Triangulart (MIT) reviewed. It uses the same row model; its triangle height
  is rounded and its hit test is not shared with its renderer. No code copied.
- Reference video: title, channel, date and description verified. The
  transcript was not accessible (captions endpoint returned nothing; a
  downloader install was blocked by sandbox policy). PlanetSmith's site
  confirms hexagonal blocks textured with trixels, and a web "Tri Pixels"
  editor with a 63×32 grid of 1,536 triangles. That is inferred to be a
  side-16 hexagon cut from a rectangular row grid. Their storage and
  rendering method is not published.

### M1 implementation
- `src/doc/trixel_geometry.{h,cpp}`: `CellShape`, the `trixel::` geometry API.
- `doc::Sprite::cellShape()/setCellShape()/isTrixel()`. The shape is copied
  by `Document::duplicate`. `NewSpriteFromSelection` keeps orientation parity
  by padding one column.
- `src/render/projection.h`: `render::Projection`, zoom plus cell shape. For
  square sprites it delegates exactly to `Zoom`.
- `src/render/trixel_raster.{h,cpp}`: per-pixel rasteriser built on
  `Projection::cellAt`.
- `app/ui/editor/editor.cpp`:
  - extracted `renderSpriteArea` (background, onion skin, extra cel) so the
    square and trixel paths share it;
  - added `drawOneTrixelSpriteUnclippedRect` and `drawTrixelGrid`;
  - added `trixelVertexToScreen`;
  - made canvas size, padding, default scroll, centring, mouse zoom, and
    `screenToEditor`/`editorToScreen` projection-aware.
- `app/ui/editor/brush_preview.cpp`: `traceTrixelCell` hover outline, using
  the existing save/draw/restore pixel delegates.
- New Sprite dialog: "Sprite Type: Pixel Sprite / Trixel Sprite". Preference
  `new_file.cell_shape`. `NewFile` command parameter `cell-shape`.
- `FILE_SUPPORT_TRIXEL` and a save guard in `FileOp::createSaveDocumentOperation`.

### Bugs found and fixed during verification
- Grid gaps after partial redraws. Cause: `editorToScreen(Rect)` ignored the
  half-edge overhang of the last trixel column, so the grid clip was one
  column short while the triangles were repainted. Fix: the rect conversion
  adds one column for trixel sprites.
- Row grid lines extended into the zigzag area outside the canvas. Fix: draw
  only the horizontal edges of real cells (`x + j` odd).
- Test bug: the rect sampling in `CellsTouchingRectCoversEveryHit` sampled
  outside the rectangle.

### Verification
- Automated: `trixel_geometry_tests` (9 tests, including a 200,000-point
  random check against an independent point-in-triangle test) and
  `trixel_raster_tests` (4 tests: square projection identical to `Zoom`,
  pixel-exact rasterisation at zooms 1–33, per-cell area, partial = full
  redraw). Suite result: 23/38, the same 15 upstream failures as the baseline.
- Manual, under Xvfb with xdotool:
  - created a 16×8 trixel sprite from the dialog;
  - zoomed 100% → 2400%;
  - painted single up and down triangles, a hexagon, a diamond and a side-2
    triangle by clicking positions computed from TRIXEL_GEOMETRY.md
    formulas — every click hit the intended cell;
  - fast diagonal stroke had no gaps;
  - eraser, eyedropper (picked `#ac3232`), undo ("Undid Pencil Tool") and
    redo all worked;
  - grid overlay matches the triangles;
  - pixel sprite created and drawn normally;
  - saving a trixel sprite as `.ase` showed the error and wrote no file.
  Screenshots are in `docs/trisprite/`.

### Next
- M2 item 1: `.trixel` writer/reader with round-trip tests (ROADMAP.md).
