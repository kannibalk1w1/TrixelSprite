# TriSprite Architecture

This document is the M0 architectural investigation of LibreSprite and the
record of TriSprite's architectural decisions. It is written so that another
developer or coding agent can continue without repeating the investigation.

- Fork base: LibreSprite `master` at `5f8c7ed908245d0663bb2715f1730d76273c032e`
  (merged into this repository on 2026-12-03, remote `upstream`).
- Status legend: **Verified** means confirmed by reading the code or by running
  the build. **Assumption** means it has not yet been tested.

## 1. Decision summary

| # | Decision | Status |
|---|----------|--------|
| D1 | Keep LibreSprite's rectangular image buffers. One buffer entry stores the colour of one logical cell (pixel or trixel). | Implemented (M1) |
| D2 | Add the cell shape as document metadata (`doc::Sprite::cellShape()`, enum `doc::CellShape`). Orientation is derived, not stored: cell `(x,y)` points up when `x+y` is even. | Implemented (M1) |
| D3 | Put all triangle maths in one UI-free module, `src/doc/trixel_geometry.{h,cpp}`, with unit tests. | Implemented (M1) |
| D4 | Composite layers, onion skin and preview cels **in cell space** with the existing `render::Render`, then rasterise triangles as a separate final step (`render::rasterize_trixels`). | Implemented (M1) |
| D5 | The editor's "sprite coordinates" stay cell indices. Only screen↔cell conversion knows about triangles (`render::Projection`). Tools, inks, undo and the document model work without changes. | Implemented (M1) |
| D6 | Mouse hit testing and screen rasterisation call the same function (`Projection::cellAt`), so the drawn triangle and the picked triangle cannot disagree. | Implemented (M1) |
| D7 | Never write a trixel sprite to a format that cannot store the cell shape. Saving is refused with an error (`FILE_SUPPORT_TRIXEL`). | Implemented (M1) |
| D8 | The native editable format is a new versioned `.trixel` container (ZIP + JSON manifest + binary cell arrays), not an `.ase` variant (see FILE_FORMAT.md). | Implemented (M2) |
| D9 | Native I/O and exports live in a UI-free library (`trisprite-lib`) with a CLI, so pipelines and importers can use them headless. | Implemented (M2) |
| D11 | Hexels are a third cell shape that reuses the trixel lattice. Each hexagon is the 6 trixels around a vertex, and the hexel hit test goes through the trixel hit test. Storage is an odd-q offset buffer. All non-square code paths test `!isSquare()`, not `isTrixel()`. | Implemented (M2) |
| D10 | A second, independent implementation (`tools/trixel-viewer/trixel.js`) must reproduce the C++ output from the JSON export alone. It is checked in `ctest`. | Implemented (M2) |

## 2. Separation of concerns

The architecture amendment requires three separate concerns. They map to the
code like this:

| Concern | Owner | Notes |
|---------|-------|-------|
| Logical document storage | `doc::Sprite`, `doc::Layer*`, `doc::Cel`, `doc::Image` (unchanged) plus `Sprite::m_cellShape` | Every trixel is one entry in an image buffer, addressed by integer `(x,y)`. The rendered image is never stored in the document. |
| Geometry and topology | `doc::trixel::*` in `src/doc/trixel_geometry.h` | Orientation, integer lattice vertices, centroid, bounds, hit test, neighbours, canvas size. No UI or rendering dependency. |
| Native data I/O and exports | `src/trisprite/` (`trisprite-lib`): `.trixel` format, JSON cell export, raster export, fixtures; `trisprite-cli` | Depends on `doc`, `render`, libarchive and libpng; no UI. The same functions serve the editor, the CLI and tests. |
| Visual rendering | `render::Projection` (`src/render/projection.h`), `render::rasterize_trixels` (`src/render/trixel_raster.*`), editor drawing in `app/ui/editor/editor.cpp` | Uses the document data and never writes back to it. Zoom level does not change the document. |

The document is never rasterised to a higher-resolution bitmap. The
`(x, y)` → triangle relation is a pure function of the integer indices
(TRIXEL_GEOMETRY.md), so the artwork can be rebuilt exactly from the cell
buffer and the cell shape.

## 3. LibreSprite subsystem map

Paths are relative to `src/`. "Square assumption" says whether the subsystem
assumes square pixels, and how much work a trixel version needs.

| System | Main files / classes | Square assumption | Trixel plan |
|--------|----------------------|-------------------|-------------|
| Document and sprite storage | `doc/sprite.h` (`Sprite`), `doc/layer.h` (`LayerImage`, `LayerFolder`), `doc/cel.h`, `doc/cel_data.h`, `app/document.h` | None. Abstract storage. | **Reused.** `Sprite` gains `cellShape()`. |
| Image buffers and colour modes | `doc/image.h`, `doc/image_impl.h`, `doc/image_traits.h` (RGB, Grayscale, Indexed, Bitmap), `doc/palette.h` | None. 2D array of values. | **Reused unchanged.** One entry = one cell. RGBA and indexed palettes work as they are. |
| Canvas rendering | `app/ui/editor/editor.cpp` (`drawOneSpriteUnclippedRect`, `drawSpriteUnclippedRect`), `render/render.cpp` (`Render::renderSprite`, compositing at `Zoom`), `app/app_render.cpp` (background) | **Yes.** Zoom is applied while compositing (nearest-neighbour squares). | Composite at zoom 1:1 into a cell image, then `rasterize_trixels`. Done in M1 (`drawOneTrixelSpriteUnclippedRect`). |
| Screen ↔ document coordinates | `Editor::screenToEditor`, `Editor::editorToScreen`, `render/zoom.h` (`Zoom::apply/remove`); about 100 call sites in `app/` (42 in `editor.cpp`) | **Yes.** Uniform scale on both axes. | `render::Projection` replaces direct `Zoom` use where needed. The X and Y scales differ for trixels (`√3` row height). `screenToEditor` does an exact triangle hit test. |
| Brush rendering, stroke interpolation | `app/tools/point_shapes.h` (brush stamps), `app/tools/intertwiners.h` (`IntertwineAsLines` uses `doc::algo_line`/`algo_line_float`), `app/tools/stroke.h`, `doc/brush.h` | **Partly.** Brushes are square/circle stamps in index space. Lines are Bresenham in index space. | Single-cell pencil works in M1 (points are cell indices). Edge-connected line traversal and triangle-shaped brushes are planned (M2/M4). |
| Tools and controllers | `app/tools/tool_loop_manager.cpp`, `app/tools/controllers.h`, `app/ui/editor/drawing_state.cpp`, `standby_state.cpp`, `app/ui/editor/tool_loop_impl.cpp` | Indirect: they use `screenToEditor` | **Reused.** They get correct cell indices from the new projection. |
| Flood fill | `doc/algorithm/floodfill.cpp` (scanline, seeds rows `y±1`) | **Yes** (4/8-connectivity). | Same scanline method works. A horizontal run is always edge-connected. Seed the row below only from up cells, and the row above only from down cells (M4). |
| Selection masks | `doc/mask.h` (`Mask` = bitmap image + bounds), `doc/mask_boundaries.cpp`, `Editor::drawMask` | Storage: none (one bit per cell). Boundary drawing: **yes**. | Storage reused. Marching ants need triangle-edge boundaries (M4). In M1 they show cell bounding boxes. |
| Layer compositing | `render/render.cpp` (`renderLayer`, `renderCel`, blend modes in `doc/blend_funcs.cpp`) | None at zoom 1:1. | **Reused unchanged** (D4). Opacity, blend modes and onion skin work per cell. |
| Cel positioning and trimming | `doc/cel.h` (`position()`), `app/cmd/crop_cel.cpp`, `doc/algorithm/shrink_bounds.cpp`, `app/cmd/trim_cel.*` | **Parity hazard.** A cel offset with odd `dx+dy` flips every triangle's orientation. | Cel offsets and trims must keep `(dx+dy)` even, or record the flip on purpose (M3). `NewSpriteFromSelection` already pads one column (M1). |
| Animation, onion skinning | `doc/frame_tags.h`, `app/ui/timeline.cpp`, `render/render.cpp` (`renderOnionskin`) | None. | Reused. Onion skin already works in cell space (M1 render path). |
| Undo/redo | `app/transaction.h`, `app/cmd/*.cpp`, `undo/` library, `app/document_undo.cpp` | None. Records image patches by index. | **Reused unchanged.** Verified in the UI: undo/redo of pencil strokes on a trixel sprite works. |
| Sprite transformations | `doc/algorithm/flip_image.cpp`, `rotate.cpp`, `rotsprite.cpp`, `app/ui/editor/pixels_movement.cpp`, `transform_handles.cpp`, `app/commands/cmd_rotate.cpp`, `cmd_flip.cpp` | **Yes.** 90° rotation and arbitrary rotation do not preserve the triangle lattice. | Lattice-native transforms (60°/120°/180°, the three reflection axes) are a separate implementation (M4). The square versions must be disabled for trixel sprites. |
| File serialization | `app/file/file.cpp` (`FileOp`), `app/file/file_format.h` (`FILE_SUPPORT_*` flags), `app/file/ase_format.cpp`, `app/file/*_format.cpp`, `app/crash/write_document.cpp`, `read_document.cpp` (data recovery) | None for storage; the formats do not know the cell shape. | Native `.trixel` format (M2). Saving to other formats is refused (D7). |
| Import / export | `app/file/png_format.cpp` etc., `app/document_exporter.cpp` (sprite sheets), `app/commands/cmd_export_sprite_sheet.cpp` | **Yes.** Export writes buffers 1:1 as square pixels. | Rasterised PNG export through `rasterize_trixels` at a chosen scale (M2). Sprite sheets (M3). |
| Grid rendering and snapping | `Editor::drawGrid` (pixel grid and custom grid), `app/snap_to_grid.cpp`, `app/pref/preferences` `grid.bounds` | **Yes.** | Trixel lattice overlay done (M1, `Editor::drawTrixelGrid`). The rectangular custom grid is hidden for trixel sprites. Lattice snapping is planned (M4). |
| Brush cursor / hover | `app/ui/editor/brush_preview.cpp` (save/draw/restore pixel delegates) | **Yes** for the cursor shape. | M1 adds `BrushPreview::traceTrixelCell`, an outline of the hovered triangle. It uses the same save/restore mechanism, so there are no extra repaints. |

### Dependency layers

LibreSprite's layering (`src/README.md`) still applies:

- `doc::trixel` is in the `doc` library and depends only on `gfx`.
- `render::Projection` and `render::rasterize_trixels` are in `render` and
  depend on `doc` and `gfx`.
- Editor integration is in `app`.

No new third-party dependency has been added.

## 4. Validation of the proposed rectangular-buffer architecture

**Verdict: viable.** This was verified for the M1 scope.

The evidence:

1. The image buffers, palettes, layers, cels, frames and undo commands never
   read pixel geometry. They address entries by integer `(x,y)`.
2. A triangle lattice with horizontal rows maps one-to-one onto `(x,y)`. Each
   row holds alternating up and down triangles. Orientation is a pure function
   of `(x+y) mod 2`, so no extra per-cell data is needed (TRIXEL_GEOMETRY.md).
3. Compositing in `render::Render` is per entry at zoom 1:1. It gives exactly
   one composited colour per cell, which is what the triangle rasteriser
   needs.
4. Working M1 build: drawing, erasing, eyedropper, undo/redo, onion-skin
   plumbing and the preview all work on trixel sprites without changes to
   tools or undo code.
5. Reference workflow: the PlanetSmith "Tri Pixels" web tool reports a
   "Grid 63×32" with 1,536 triangles. That count is a hexagon of side 16
   (6·16² = 1536, widest row 4·16−1 = 63) cut from a rectangular grid of
   triangle rows. This is an **inference** from the published numbers, not
   from their code, but it matches this design: a rectangular cell array
   plus a shape mask.

**Known costs and hazards:**

- Parity: any operation that moves cell data by an offset with odd `dx+dy`
  (cel offsets, trimming, pasting, moving selections, canvas resize anchors)
  flips triangle orientation. Each such operation must be audited (M3/M4).
- A rectangular buffer stores a parallelogram/rectangle of triangles.
  Hexagonal or other canvas shapes need a mask. Transparent cells already
  work as a mask. A document-level shape mask can be added later.
- The square-pixel `Zoom` assumption is spread across about 100 call sites.
  M1 converts only the call sites the minimum viable editor needs. The rest
  are listed in KNOWN_ISSUES.md.

### Alternatives considered

| Alternative | Pros | Cons | Decision |
|-------------|------|------|----------|
| A. Rectangular buffer, one entry per triangle, parity-derived orientation (chosen) | Reuses all storage, compositing, undo and file plumbing. Lossless. Integer identity per cell. | Parity hazards on offsets. Some UI code assumes square cells. | **Chosen.** |
| B. Two entries per square (a 2×W buffer where each square is split into two triangles) | Maps easily to square textures. | Not equilateral without shear. Adds a second "half" coordinate. Same parity issues. | Rejected. Equilateral lattice is required. |
| C. Separate sparse trixel store (map from lattice id to colour) per cel | Natural for non-rectangular shapes. | Duplicates layer, cel, undo and render plumbing. Large rewrite. | Rejected for now. Can be a serialization option (sparse arrays in `.trixel`). |
| D. Render triangles into a high-resolution square buffer and edit that | Minimal code. | Breaks the "native data" requirement. Lossy. Not addressable. | **Rejected** (forbidden by the amendment). |

## 5. Rendering pipeline (trixel sprites)

```
Editor::onPaint / drawSpriteClipped
  └─ drawSpriteUnclippedRect            canvas size from Projection::canvasSize
       └─ drawOneTrixelSpriteUnclippedRect(cellRect)
            1. cell rect → canvas pixel rect (a cell is 2 half-edge columns wide)
            2. clip to the graphics clip
            3. cells needed = trixel_cells_for_canvas_rect(pixelRect)
            4. renderSpriteArea(cellImage, cells, Zoom 1:1)
                 – background, layers, blend modes, onion skin, extra cel
            5. rasterize_trixels(pixels, cellImage, Projection)
                 – colour of each pixel = cell under its centre (cellAt)
            6. convert to she::Surface and blit
       └─ drawTrixelGrid                row lines + the two diagonal families
  BrushPreview::traceTrixelCell         outline of the hovered triangle
```

Every pixel belongs to exactly one cell, so there are no seams, gaps or
overlaps at any zoom. This is covered by `trixel_raster_tests`, which also
checks that a partial redraw is pixel-identical to a full redraw.

## 6. Reference projects

- **Triangulart** (maxwellito, MIT): a JavaScript/SVG editor. It uses the same
  row model: each line holds `2·W−1` alternating triangles, the row comes from
  `y / triangleHeight`, and the triangle inside a half-base column comes from a
  diagonal test. It supports landscape and portrait grids. Weaknesses we avoid:
  it rounds the triangle height to an integer (so triangles are not exactly
  equilateral), its geometry is tied to the SVG DOM, and the hit test has no
  shared definition with the renderer. No Triangulart code was copied. Our
  implementation is independent; the MIT licence would allow reuse with
  attribution.
- **Reference video** "I Replaced Square Pixels With Triangles" (Incandescent
  Games, 2026-11-25, devlog 26 of the game PlanetSmith). What was verified:
  title, channel, upload date, and the description ("in this video I show you
  how I added triangle pixel textures to my game PlanetSmith"). The video
  transcript **could not be accessed** in this environment: the captions API
  returned nothing, and installing a downloader was blocked by the sandbox
  policy. The game's site and Steam page say the blocks are hexagonal and
  "every surface is rendered in trixel art, triangular pixels built to match
  our hexagonal block shapes edge to edge". They also host an in-browser "Tri
  Pixels" editor (pen, eraser, fill, pick, mirror, grid, PNG export, 63×32
  grid, 1,536 triangles). Nothing published says how the game stores or
  renders the textures (texture plus shader, or mesh). **Do not assume either.**
  Open question for the project owner: whether the target workflow needs
  hex-shaped canvases, per-face texture atlases, or depth/surface data. The
  current format design leaves room for these (FILE_FORMAT.md).

## 7. Open questions

1. Grid orientation: M1 implements horizontal rows ("pointy-up" triangles).
   Triangulart also offers a portrait (vertical columns) grid. Hexagonal
   blocks with pointy tops would need the rotated lattice. The format reserves
   an `orientation` field. Supporting both would be done in the projection,
   not the storage.
2. Hexagonal canvas masks, as in the PlanetSmith tool. Planned as optional
   document shape metadata.
3. Whether to stay a fork of LibreSprite's `master` or rebase periodically.
   Upstream's test suite currently has 15 test binaries that do not compile or
   link (KNOWN_ISSUES.md).
