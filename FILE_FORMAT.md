# TriSprite File Formats

| Format | Status |
|--------|--------|
| `.trixel` native project format, version 1 (§2–3) | **Implemented** (M2): `src/trisprite/native_format.*`, `app/file/trixel_format.cpp` |
| JSON cell export (§4) | **Implemented** (M2): `src/trisprite/cells_json.*` |
| Raster export (§5) | **Implemented** (M2): library, CLI, File › Export Rendered PNG… |

## 1. Saving rules

- `.trixel` stores **any** sprite losslessly: pixel or trixel, RGBA,
  grayscale or indexed.
- Formats without the `FILE_SUPPORT_TRIXEL` flag (`.ase`, `.png`, `.gif`, …)
  refuse to save trixel sprites. The error is: *"Trixel sprites can't be
  saved as "<ext>" files yet. The triangle cell shape would be lost."* This
  prevents files that open as ordinary square-pixel sprites with distorted
  artwork.
- Pixel sprites save to every format exactly as in LibreSprite.

## 2. Why a dedicated `.trixel` container (not an `.ase` extension)

| Option | Pros | Cons |
|--------|------|------|
| Add a custom chunk to `.ase` | Reuses `ase_format.cpp`. | Aseprite, LibreSprite and other tools would open the file as square pixels and show wrong artwork without any warning. That breaks a hard requirement. |
| **New `.trixel` container (chosen)** | Unambiguous. Readable without LibreSprite (any ZIP + JSON library). Room for new geometry. | New reader and writer code. |

## 3. `.trixel` version 1

A ZIP archive, written with libarchive (already a LibreSprite dependency).
Entries are deflate-compressed.

```
manifest.json      document metadata, UTF-8 JSON (below)
cels/<n>.bin       logical cell data, one entry per unique cel data
```

Determinism: entry order, JSON key order and formatting are fixed, and every
entry has the time stamp 1980-01-01 00:00:00. The same document always
encodes to the same bytes. The tests check that decode → encode reproduces
the input byte for byte.

### manifest.json

```json
{
  "format": "trisprite",
  "formatVersion": 1,
  "generator": "TriSprite",
  "geometry": {
    "cellShape": "triangle",
    "lattice": "rows-v1"
  },
  "width": 16,
  "height": 8,
  "colorMode": "rgba",
  "transparentIndex": 0,
  "frames": [ { "duration": 100 } ],
  "palettes": [ { "frame": 0, "colors": ["#000000ff", "#ac3232ff"] } ],
  "tags": [ { "name": "walk", "from": 0, "to": 1, "direction": "pingpong", "color": "#0a141eff" } ],
  "layers": [
    { "name": "Layer 1", "type": "image", "parent": -1,
      "visible": true, "editable": true, "movable": true,
      "background": false, "continuous": false,
      "opacity": 255, "blendMode": "normal",
      "userData": { "text": "", "color": "#00000000" } }
  ],
  "celData": [ { "image": "cels/0.bin", "x": 0, "y": 0, "opacity": 255 } ],
  "cels": [ {"layer":0, "frame":0, "data":0} ]
}
```

Field rules:

| Field | Meaning |
|-------|---------|
| `geometry.cellShape` / `geometry.lattice` | `"square"/"square"`, `"triangle"/"rows-v1"` or `"hexagon"/"hex-flat-v1"` (TRIXEL_GEOMETRY.md §8). |
| `width`, `height` | Size in cells, 1–65535. |
| `colorMode` | `"rgba"`, `"grayscale"` or `"indexed"`. |
| `transparentIndex` | Palette index used as transparent in indexed mode. |
| `frames[i].duration` | Milliseconds, 1–65535. |
| `palettes` | One per palette change. `frame` is where it starts. Colours are `#rrggbbaa`. |
| `tags` | Frame range (inclusive), `direction` is `forward`, `reverse` or `pingpong`. |
| `layers` | Depth-first, bottom to top within each folder. `parent` is the index of an earlier folder layer, or -1 for the root. `opacity` and `blendMode` are only present for image layers. `blendMode` uses the names `normal`, `multiply`, `screen`, `overlay`, `darken`, `lighten`, `color_dodge`, `color_burn`, `hard_light`, `soft_light`, `difference`, `exclusion`, `hsl_hue`, `hsl_saturation`, `hsl_color`, `hsl_luminosity`. |
| `userData` | Optional, on layers and cel data. |
| `celData` | Cel content: image entry, offset in cells, opacity. |
| `cels` | Places cel data on a layer and frame. **Linked cels** are cels that share one `data` index. |

Cel offsets are in cells. An offset with odd `x + y` is legal, but every
triangle of that cel then has the opposite orientation from its image
position (TRIXEL_GEOMETRY.md §6).

### cels/<n>.bin

| Offset | Size | Content |
|--------|------|---------|
| 0 | 4 | Magic `TRXC` |
| 4 | 2 | Version, u16 little-endian = 1 |
| 6 | 1 | Colour mode: 0 = RGBA, 1 = grayscale, 2 = indexed |
| 7 | 1 | Encoding: 0 = dense rows (only value defined) |
| 8 | 4 | Width in cells, u32 LE |
| 12 | 4 | Height in cells, u32 LE |
| 16 | … | Row-major cells. RGBA: 4 bytes R,G,B,A. Grayscale: 2 bytes value, alpha. Indexed: 1 byte. |

Cell `(x, y)` of the cel is at sprite cell `(x + celX, y + celY)`. Its
orientation and vertices follow TRIXEL_GEOMETRY.md.

### Reader validation

The reference reader refuses (it never guesses):
- a missing or malformed manifest;
- a newer `formatVersion`;
- an unknown `cellShape`/`lattice` (it never falls back to square cells);
- out-of-range numbers;
- a missing cel entry, or a size/length mismatch;
- a cel on a folder, or two cels on one layer/frame.

Entries larger than 1 GiB are rejected.

### Known quirk

LibreSprite's generic post-load step replaces an **all-black** palette of an
RGB sprite with one generated from the image. The same happens for `.ase`
files.

### Future (not in version 1)

- A `preview.png` thumbnail entry, never used for reconstruction.
- A sparse cell encoding.
- Pivot/origin metadata.
- A canvas shape mask (for example, hexagonal canvases).

## 4. Engine-independent JSON export (`trisprite-cells`, version 1)

Implemented in `src/trisprite/cells_json.cpp`. Produce it with
`trisprite-cli export-json in.trixel out.json`. Reference decoder:
`tools/trixel-viewer/trixel.js`. Examples: `tests/fixtures/*.json`.

This is not a project file. It is the logical cells in a form any engine can
read without TriSprite, and without rasterising.

```json
{
  "format": "trisprite-cells",
  "formatVersion": 1,
  "geometry": {
    "cellShape": "triangle",
    "lattice": "rows-v1",
    "orientationRule": "up when (x + y) is even",
    "vertexToWorld": "[i, j * rowHeight]",
    "edgeLength": 2,
    "rowHeight": 1.7320508075688772,
    "vertices": { "up": [[1,0],[2,1],[0,1]], "down": [[0,0],[2,0],[1,1]] },
    "neighbors": { "up": [[-1,0],[1,0],[0,1]], "down": [[-1,0],[1,0],[0,-1]] },
    "bounds": {"x":0, "y":0, "width":9, "height":6.928203230275509},
    "pivot": {"x":4.5, "y":3.4641016151377544, "source":"canvas-center"}
  },
  "width": 8,
  "height": 4,
  "colorMode": "rgba",
  "layers": [ {"name":"base", "type":"image", "parent":-1, "visible":true, "opacity":255, "blendMode":"normal", "background":false} ],
  "colors": ["#c8c8c8ff"],
  "tags": [ {"name":"move", "from":0, "to":3, "direction":"pingpong"} ],
  "frames": [ { "duration": 100, "cels": [ {"layer":0, "data":0, "opacity":255} ] } ],
  "celData": [ { "cells": [[0,0,0], [1,0,0]] } ]
}
```

How to read it:

- **Cells:** `celData[n].cells` holds `[x, y, colour]` in sprite cell
  coordinates, with the cel offset already applied. Transparent cells are
  left out.
- **Linked cels:** they share one `celData` entry.
- **Triangles:** the vertices of cell `(x, y)` are `(x, y) + vertices[up|down]`,
  with orientation from `orientationRule`. The world position of vertex
  `(i, j)` is `(i, j·rowHeight)`, where X is in half-edge units. Square sprites
  use `vertices.square` and `rowHeight` 1.
- **Neighbours:** `neighbors` gives the edge-connected neighbour offsets.
- **Hexels** (`cellShape: "hexagon"`): the centre vertex of cell `(x, y)` is
  given by `centerRule`, `(3x+2, 2y+(x&1)+1)`. `vertices.hexagon` holds the 6
  corners, and `trixels.hexagon` the 6 trixel cells of the hexel, both
  relative to the centre. `neighbors.evenColumn` / `neighbors.oddColumn` give
  offsets that depend on column parity.
- **Colours:**
  - `rgba` mode: `colour` indexes `colors`, a table of the colours used.
    Grayscale sprites are exported as `rgba`.
  - `indexed` mode: `colour` is the palette index, and `palettes` lists each
    palette with the frame it starts at. Cells with `transparentIndex` are
    left out. Indices are kept so engines can swap palettes.
- **Compositing:** for each frame, take `frames[f].cels` in layer order (the
  `layers` order is depth-first, bottom to top). A layer is visible only if it
  and all its parents are visible. Opacity is `MUL_UN8(cel.opacity,
  layer.opacity)` with LibreSprite's blend formulas. The reference decoder
  supports `normal` and `multiply`.
- **Pivot:** documents have no custom pivot yet; the export gives the canvas
  centre.

## 5. Raster export

Implemented in `src/trisprite/raster_export.cpp`. Produce it with
`trisprite-cli export-png in.trixel out.png --scale N --frame F`. PNG export
uses `render::rasterize_trixels` at a chosen scale (pixels per half edge):

- transparent background,
- crisp edges (every pixel belongs to exactly one triangle),
- optional antialiasing later.

The export never changes the document. Exporting at 64 px and at 4096 px
reads the same logical cells.
