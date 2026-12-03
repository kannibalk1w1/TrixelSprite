# TriSprite File Formats

| Format | Status |
|--------|--------|
| `.trixel` native project format, version 1 (§2–3) | **Implemented** (M2): `src/trisprite/native_format.*`, `app/file/trixel_format.cpp` |
| JSON cell export (§4) | Draft |
| Raster export (§5) | Draft |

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
| `geometry.cellShape` / `geometry.lattice` | `"square"/"square"` or `"triangle"/"rows-v1"` (TRIXEL_GEOMETRY.md). `"hexagon"` is reserved for hexel sprites (M2). |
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

## 4. Engine-independent JSON export (draft, M2/M5)

This is a human-readable export of the logical cells, not a project file. It
is enough to rebuild triangle geometry without rasterising anything.

```json
{
  "format": "trisprite-cells",
  "formatVersion": 1,
  "geometry": { "lattice": "rows-v1", "edge": 2, "rowHeight": 1.7320508075688772,
                "orientationRule": "x+y even = up",
                "vertices": { "up":   [[1,0],[2,1],[0,1]],
                              "down": [[0,0],[2,0],[1,1]] } },
  "size": { "width": 16, "height": 8 },
  "pivot": [0, 0],
  "palette": ["#00000000", "#ac3232ff"],
  "layers": [ { "name": "Layer 1", "opacity": 255, "blendMode": "normal", "visible": true } ],
  "frames": [
    { "duration": 100,
      "cels": [ { "layer": 0, "cells": [ [0, 0, 1], [1, 0, 1], [4, 0, 1] ] } ] }
  ]
}
```

- `cells` holds sparse `[x, y, colourIndex-or-RGBA]` triples. Transparent
  cells are omitted.
- `vertices` gives the integer vertex offsets for each orientation, so a
  reader can build every triangle as `vertex = (x, y) + offset`, then
  `world = (i·edge/2, j·rowHeight)`.
- Neighbours follow TRIXEL_GEOMETRY.md §5.

A standalone reference decoder and renderer (HTML/JS) is part of M2. It will
render at several resolutions and generate a triangle mesh directly from the
cell data.

## 5. Raster export (M2)

PNG export uses `render::rasterize_trixels` at a chosen scale:

- transparent background,
- crisp edges (every pixel belongs to exactly one triangle),
- optional antialiasing later.

The export never changes the document. Exporting at 64 px and at 4096 px
reads the same logical cells.
