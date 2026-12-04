# TriSprite Roadmap

Status keys: ✅ done and verified · 🟡 partial · ⬜ not started.

The architecture amendment (native trixel data and the asset pipeline) moves
native save/load, JSON export and the standalone reference renderer into M2,
**before** the advanced editing tools.

## M0 — Investigation and baseline ✅ (2026-12-03)

- ✅ LibreSprite imported as fork base (`upstream`, commit `5f8c7ed90`).
- ✅ Reproducible Linux build (BUILDING.md). Baseline: 21 test binaries pass;
  15 upstream test binaries do not compile or link on unmodified upstream.
- ✅ Architecture investigation (ARCHITECTURE.md §3).
- ✅ Triangulart reviewed (MIT; same row model; no code copied).
- 🟡 Reference video investigated. Title, description and the game's website
  were reviewed. The transcript was not accessible (ARCHITECTURE.md §6).
- ✅ Rectangular-buffer approach validated. Alternatives documented.

## M1 — Geometry proof of concept ✅ (2026-12-03)

- ✅ `doc::trixel` geometry module: orientation, integer vertices, centroid,
  bounds, hit test, neighbours, canvas size.
- ✅ 9 geometry tests and 4 projection/raster tests (`trixel_geometry_tests`,
  `trixel_raster_tests`).
- ✅ "Sprite Type: Pixel Sprite / Trixel Sprite" in the New Sprite dialog,
  plus the `cell-shape` parameter on the `NewFile` command.
- ✅ Tessellated triangular canvas rendering, with no seams at any zoom.
- ✅ Exact mouse-to-triangle mapping (status bar and hover outline).
- ✅ Trixel grid overlay (View › Show › Pixel Grid).
- ✅ Pencil, eraser, eyedropper, undo/redo work on trixels (single-cell
  brushes). Verified manually.
- ✅ Square-pixel sprites unchanged (manual check and `Projection.SquareMatchesZoom`).
- ✅ Saving trixel sprites to lossy formats is refused.

## M2 — Minimum viable editor and native data ✅ (2026-12-03)

Order matters. Each item is a separate commit.

1. ✅ Native `.trixel` reader/writer (`src/trisprite/native_format.*`,
   `src/app/file/trixel_format.cpp`, `FILE_SUPPORT_TRIXEL`). Round-trip tests
   check lossless and byte-identical re-encoding. Verified in the UI: save,
   reopen, and decode the file with plain Python.
2. ✅ Crash recovery stores the cell shape in a tagged trailer (`TRSH`).
   Older backups still load as pixel sprites. Verified: a killed session was
   recovered as a trixel sprite.
3. ✅ JSON cell export (FILE_FORMAT.md §4), `trisprite-cli`, and 11 golden
   visual fixtures (`tests/fixtures/`).
4. ✅ Standalone reference renderer (`tools/trixel-viewer/`). It matches the
   C++ renderer pixel for pixel, builds meshes and OBJ, edits single trixels,
   and is part of `ctest`.
5. ✅ PNG export through `rasterize_trixels` at a chosen scale: library, CLI,
   and File › Export Rendered PNG… / Export Cell Data (JSON)… (commands
   `ExportTrixelPng`, `ExportTrixelJson`). The editor output is identical to
   the CLI output.
6. ✅ Edge-connected stroke traversal for freehand, line, curve and
   pixel-perfect tools (TRIXEL_GEOMETRY.md §7). Verified on fast strokes in
   the UI, with connectivity checked from the saved file.
7. ✅ New Sprite dialog shows "cells" instead of "px" for trixel sprites.
8. ✅ **Hexel sprites** (added 2026-12-03 at the project owner's request):
   - `CellShape::Hexagon` with a `doc::hex` geometry module and tests: hit
     test, 6 neighbours, vertices, canvas size;
   - projection, rasteriser, grid and hover support;
   - "Hexel Sprite" in the New Sprite dialog;
   - `"hexagon"` geometry in `.trixel` and the JSON export.
   Decision: **flat-top hexagons**, sized so that each hexagon is exactly the 6
   trixels around a lattice vertex of the `rows-v1` triangle lattice. Hexel
   art then converts losslessly to trixel art (one hex → 6 trixels).
   Done: geometry with 9 tests, editor, grid, hover, strokes, `.trixel`, JSON,
   PNG, fixture, and the reference decoder. Verified in the UI.
   Follow-up: a "Convert Hexel → Trixel Sprite" command.

## M3 — Layers and animation ✅ (2026-12-03)

- ✅ Lattice-translation audit (TRIXEL_GEOMETRY.md §6):
  - cel drags, selection moves, paste, content nudges and crop/trim/canvas
    size only move by lattice translations;
  - square-only transforms (flip, rotate, sprite size, wrap-shift, scale
    and rotate handles) are disabled for trixel and hexel sprites.
- ✅ Timeline, frame tags, linked cels, onion skin and playback verified on
  trixel sprites in the UI.
- ✅ Sprite › Render to Pixel Sprite… (layers, frames, tags and linked cels
  kept). Use it for animated GIF, sprite sheet and PNG-sequence export with
  the normal LibreSprite exporters. `trisprite-cli export-sheet` gives a
  PNG grid with Aseprite-style JSON.
- ✅ Fixed: Export Sprite Sheet used to write raw cell buffers as square
  pixels. It now refuses trixel and hexel sprites.

## M4 — Advanced editing ✅ (2026-12-03, one follow-up open)

- ✅ Edge-connected flood fill for trixels (3 neighbours) and hexels (6),
  in sprite coordinates (`doc::algorithm::floodfill_cells`). Tested on 600
  random images against independently computed components.
- ✅ Selection outlines (marching ants) follow trixel/hexel edges
  (`doc::region_outline`). Magic wand uses the edge-connected fill.
  Copy/paste parity rules were done in M3.
- ✅ Lattice brushes: the round type is a lattice disc (hexagon for hexels),
  the square type is a large triangle of side N (`doc/lattice_brush.*`).
  The cursor outlines the brush region along cell edges.
- ✅ Native 60°/120°/180° rotation and lattice mirrors, using integer basis
  coordinates (`doc/lattice_transform.*`). In the editor: Flip H/V,
  Rotate 180° / ±60° / ±120° on cels or the whole sprite. Selection-area
  transforms are still to do.
- ✅ Symmetry on trixel/hexel sprites with exact lattice transforms:
  - lattice mirrors (vertical, horizontal, 60°/120° lines);
  - 2-way, 3-way (new "3×" button) and 6-way (new "6×") rotation;
  - combined modes generate the full group (up to 12-fold).
- Open follow-up: flipping or rotating a selected area, and rotation about
  triangle centroids and edge midpoints. (Moves already snap to lattice
  translations, see M3.)

## M5 — Game development integration 🔶 (in progress)

- ✅ SVG export: exact triangles, merged same-colour regions (even-odd
  paths) or one path per cell, seam stroke. CLI and File menu.
- ✅ Mesh export: glTF 2.0 / GLB with an exact palette texture (or vertex
  colours), and OBJ with vertex colours. CLI and File menu. Checked with
  Godot 4.7's glTF importer.
- ✅ Godot 4 importer (`godot/addons/trisprite`). It reads `.trixel`
  directly, with five backends:
  - Dynamic 2D (`TrixelCanvas2D`: animation, tags, `get_cell`/`set_cell`/
    `cell_at`);
  - Mesh 2D;
  - Mesh 3D;
  - Raster 2D (`AnimatedSprite2D` with tags as animations);
  - Dynamic 3D (`TrixelCanvas3D`: the Dynamic 2D features in 3D).
  All 16 layer blend modes, the same pixel for pixel as the editor.
  `set_cell` changes only the colours of one cell in the GPU buffer.
  Verified headless (180 checks, raster pixel-identical to the PNG
  export), with a real editor import, and on screen (Vulkan and OpenGL).
- ✅ Vertical lattices (user request): trixels that point left/right with
  straight left and right canvas edges, and pointy-top hexels. Chosen per
  sprite in *New Sprite*; saved as `columns-v1` / `hex-pointy-v1`. Editor,
  tools, exports, reference decoder and Godot addon support it.
- ✅ Rotate Canvas 90° on trixel/hexel sprites turns the art into the other
  lattice orientation (exact, undoable).
- Open: Godot Asset Library packaging (M6).

## M6 — Public release 🔶 (in progress)

- ✅ Rebranding: window title, About (with LibreSprite/Aseprite credits),
  icon, splash, Help links; program `trisprite`; own settings folder;
  desktop entry, `.trixel` MIME type and thumbnailer.
- ✅ Example artwork (`examples/`, `trisprite-cli make-examples`).
- ✅ Packaging scripts: Linux AppImage and tar.gz, Windows zip and
  installer, Godot addon zip (Asset Library layout, MIT `LICENSE.md`).
- ✅ CI (`.github/workflows/trisprite.yml`): Linux and Windows builds,
  tests, packages; draft release on `v*` tags. LibreSprite's workflows were
  removed.
- Open: first green CI run (the Linux AppImage and the Windows build can
  only be checked there), a tagged 0.1.0 release, Asset Library submission
  (needs a public repository or download URL).
