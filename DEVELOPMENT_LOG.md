# Development Log

Newest entries first. Each entry records what was done, what was verified and
what is still an assumption.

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
