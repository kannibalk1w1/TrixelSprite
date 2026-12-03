# TriSprite File Formats

Status: **design proposal**. Nothing in this document is implemented yet,
except the save guard described in §1. The format is versioned so it can
change before the first release. Implementation is scheduled for M2
(ROADMAP.md).

## 1. Current behaviour (M1)

- Trixel sprites cannot be saved yet. `app/file/file.cpp` refuses to save a
  trixel sprite to any format without the `FILE_SUPPORT_TRIXEL` flag, and shows:
  *"Trixel sprites can't be saved as "<ext>" files yet. The triangle cell
  shape would be lost."*
- This is deliberate. Writing the cell buffer to `.ase` or `.png` would create
  a file that opens as an ordinary square-pixel sprite with distorted artwork.
  The project brief forbids that.
- Pixel sprites save and load exactly as in LibreSprite.

## 2. Decision: a dedicated `.trixel` container (not an `.ase` extension)

| Option | Pros | Cons |
|--------|------|------|
| Add a custom chunk to `.ase` | Reuses `ase_format.cpp`. | Aseprite, LibreSprite and other tools would open the file as square pixels and show wrong artwork without any warning. That breaks a hard requirement. |
| **New `.trixel` container (chosen)** | Unambiguous. Readable without LibreSprite. Can hold sparse data and metadata freely. | New reader and writer code. |

## 3. Container layout (`.trixel`, format version 1)

A ZIP archive using `store` or `deflate`. libarchive is already a
LibreSprite dependency, and the format is readable from any language.

```
manifest.json          required  document metadata (below)
palette.json           optional  palette(s), when the colour mode is indexed or a palette is saved
cels/<id>.bin          required  logical cell data, one entry per unique cel image
preview.png            optional  thumbnail for file browsers only; never read for reconstruction
```

### manifest.json (draft)

```json
{
  "format": "trisprite",
  "formatVersion": 1,
  "generator": "TriSprite <version>",
  "geometry": {
    "cellShape": "triangle",            // "square" | "triangle"
    "lattice": "rows-v1",               // TRIXEL_GEOMETRY.md convention
    "orientationRule": "x+y even = up",
    "halfEdgeUnits": 1,                 // world X unit = half edge
    "rowHeight": "sqrt(3)"              // exact; equilateral
  },
  "size": { "width": 16, "height": 8 }, // in cells
  "colorMode": "rgba",                  // "rgba" | "indexed" | "grayscale"
  "transparentIndex": 0,
  "pivot": { "i": 0, "j": 0 },          // lattice vertex (integers)
  "frames": [ { "duration": 100 } ],
  "tags": [ { "name": "idle", "from": 0, "to": 3, "direction": "forward" } ],
  "layers": [
    { "id": 1, "name": "Layer 1", "type": "image", "parent": 0,
      "visible": true, "editable": true, "opacity": 255, "blendMode": "normal",
      "background": false }
  ],
  "cels": [
    { "layer": 1, "frame": 0, "image": "cels/1.bin",
      "x": 0, "y": 0, "opacity": 255, "linkedTo": null }
  ]
}
```

### cels/<id>.bin

- Header: magic `TRXC`, u16 version, u8 colour mode, u8 encoding,
  u32 width, u32 height.
- Encoding `0`: dense, row-major cell values. 4 bytes RGBA, 1 byte for an
  indexed value, or 2 bytes for gray+alpha. This is exactly
  `doc::Image`'s layout.
- Encoding `1` (reserved): sparse list of `(x, y, value)`.
- Cel `x, y` offsets are in cells. A reader must check that `x + y` is even.
  If it is odd, the reader warns: orientation is preserved by the file
  coordinates, but the triangles render shifted by half a cell.

### Validation rules for readers

1. `formatVersion` is greater than the supported version: refuse.
2. `cellShape` is unknown: refuse. Do not fall back to square pixels.
3. A cel image is out of range or has a size mismatch: refuse.
4. `preview.png` is never used for reconstruction.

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
