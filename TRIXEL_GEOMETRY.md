# Trixel Geometry Specification

Version 1. Lattice conventions: `rows-v1` (trixels, §1–7), `hex-flat-v1`
(hexels, §8), and their vertical forms `columns-v1` and `hex-pointy-v1` (§9).
Implemented in
`src/doc/trixel_geometry.{h,cpp}` and tested in
`src/doc/trixel_geometry_tests.cpp`.

This document is the authoritative definition of how logical trixel cells
map to geometry. File formats, exporters and external readers (for example
a Godot importer) must follow it.

## 1. Cells

A trixel sprite of `W × H` cells stores one colour per cell in an ordinary
image buffer. Cell `(x, y)` is buffer entry `(x, y)`, with
`0 ≤ x < W` and `0 ≤ y < H`.

- `y` is the **row**. Rows are horizontal bands of triangles.
- `x` is the **position within the row**. Adjacent `x` values alternate
  between upward- and downward-pointing triangles.
- **Orientation:** cell `(x, y)` points **up** when `x + y` is even, and
  **down** when it is odd. Orientation is never stored; it is always derived.
  The rule also holds for negative coordinates (two's-complement `&1`).

```
row 0:   ▲▼▲▼▲▼      x = 0 1 2 3 4 5   (x+y even → ▲)
row 1:   ▼▲▼▲▼▲
row 2:   ▲▼▲▼▲▼
```

## 2. World space

All triangles are equilateral.

- One world X unit = **half a triangle edge**.
- One row is `√3` world units tall (`kRowHeight`), so the edge length is `2`
  and the triangle height is `√3`.
- Cell `(x, y)` covers X in `[x, x+2]` and Y in `[y·√3, (y+1)·√3]`. Y grows
  downwards, as on screen.
- A canvas of `W × H` cells is `(W+1) × H·√3` world units. The extra half
  edge appears because cells overlap by half an edge. The left and right
  canvas edges are zigzags. The space outside the zigzag is not part of the
  sprite.

At editor zoom `z`, one world unit is `z` screen pixels. A trixel sprite at
100% zoom therefore has 2-pixel-wide triangles, just as a pixel sprite has
1-pixel squares.

## 3. Integer lattice vertices

Triangle corners are integer lattice points `(i, j)` with world position
`(i, j·√3)`. Every vertex satisfies **`i + j` odd**. Vertices are listed
clockwise on screen:

| Orientation | v0 | v1 | v2 |
|-------------|----|----|----|
| Up (`x+y` even) | `(x+1, y)` apex | `(x+2, y+1)` | `(x, y+1)` |
| Down (`x+y` odd) | `(x, y)` | `(x+2, y)` | `(x+1, y+1)` apex |

All geometry an exporter needs comes from integers. Floating point is only
used when you finally multiply `j` by `√3` and by a scale factor.

- Centroid: `(x+1, (y + 2/3)·√3)` for up, `(x+1, (y + 1/3)·√3)` for down.

## 4. Point → cell (hit test)

For a world point `(u, v)`:

```
r  = floor(v / √3)            row
fy = v/√3 − r                 0 at the row top, 1 at the bottom
k  = floor(u)                 half-edge column strip [k, k+1)
fx = u − k
if cell (k, r) is up:   inside (k, r) when fx + fy ≥ 1, else (k−1, r)
if cell (k, r) is down: inside (k, r) when fx ≥ fy,     else (k−1, r)
```

Points on a shared diagonal edge belong to the cell on the right. Points on
a row line belong to the lower row. Every point therefore has exactly one
owner.

The test suite checks this against an independent point-in-triangle test for
200,000 random points, including negative coordinates.

**Screen pixels:** a pixel belongs to the cell under its centre,
`((px + 0.5)/z, (py + 0.5)/z)` (`render::Projection::cellAt`). The editor's
mouse hit test and the rasteriser both use this one function. As a result:

- no seams or overlaps at any zoom,
- the hovered triangle is always the drawn triangle,
- a partial redraw is identical to a full redraw (tested).

## 5. Topology

Edge-connected neighbours of `(x, y)` (exactly three):

- left `(x−1, y)` and right `(x+1, y)`,
- below `(x, y+1)` when up; above `(x, y−1)` when down.

Each neighbour has the opposite orientation and shares exactly two vertices
(one edge) with the cell. The other 9 cells around a cell touch it only at a
vertex. Flood fill and other connectivity operations must use edge
neighbours.

### Lattice symmetries (implemented: `src/doc/lattice_transform.*`)

Vertices relative to a centre vertex `C` are written as `m·a + n·b`, with
`a = (2,0)` (one edge to the right) and `b = (1,1)` (one edge down-right at
60°). So `Δi = 2m + n` and `Δj = n`, and `m` is always an integer because
`Δi + Δj` is even.

- **Rotation** by 60° clockwise on screen: `(m, n) → (−n, m + n)`.
- **Left-right mirror** about the vertical line through `C`:
  `(m, n) → (−m − n, n)`.
- **Top-bottom mirror** about the row line through `C`: the left-right
  mirror followed by a half turn.

Together these give all 12 symmetries of the lattice (dihedral group D6),
using integer arithmetic only. 600 successive 60° turns return every cell
exactly (tested).

Mapping cells:
- **Trixel:** transform the 3 vertices. The new cell is
  `(min i, min j)` of the result.
- **Hexel:** transform the centre vertex, then use the inverse of
  `C(q,r)`. The centre `C` must then be a hexel centre
  (`is_valid_transform`).

Tests compare every vertex, trixel centroid and hexel centre with a
floating-point rotation of world coordinates. A mutation that flips the
rotation direction is caught.

### Symmetry painting

`app::tools::LatticeSymmetry` sends every painted cell through each
transform of a symmetry group (`doc::symmetry_group`, built from the chosen
generators). Mode mapping on trixel/hexel sprites:

| Mode | Lattice transform (about the centre vertex) |
|------|---------------------------------------------|
| Horizontal | left-right mirror |
| Vertical | top-bottom mirror |
| 45° / −45° | mirrors along the "/" and "\" lattice lines (60°/120°) |
| 180° (and 90°) | 2-way rotation |
| 3× | 3-way rotation (120°) |
| 6× | 6-way rotation (60°) |

Combined mirrors generate their group. For example, the vertical mirror
plus the "/" mirror give all 12 symmetries.

The centre is the symmetry point `(x, y)`. If `x + y` is even it moves by
one row (or one column when only the top-bottom mirror is active). For
hexels it is the nearest hexel centre (`LatticeSymmetry::centerFor`).
Guides and the rotation handle use the same centre.

### Valid rotation centres

- **Lattice vertex:** 6-fold (60° steps). This is what the editor uses.
- **Triangle centroid:** 3-fold (120° steps). Not offered yet.
- **Edge midpoint:** 2-fold (180°). Not offered yet.

Rotations about any other point do not map the lattice onto itself.

### In the editor (M4)

- Edit › Flip Horizontal / Vertical (Shift+H / Shift+V), Edit › Rotate, and
  Sprite › Rotate Canvas offer 180° and ±60° / ±120°. 90° stays disabled.
- The centre is the lattice vertex (or hexel centre) nearest the canvas
  centre, from `canvas_center()`.
  - A left-right mirror maps the canvas onto itself when the trixel width
    is odd.
  - A top-bottom mirror does so when the height is even.
- Edit targets the current cel or the timeline range; Sprite targets every
  cel.
- Normal cels can grow outside the canvas, so no cell is lost. Background
  layers are clipped to the canvas after a confirmation.
- Each linked cel is changed once. The selection is cleared.
  Transforming a selected area is not supported yet.

## 6. Lattice translations (parity)

Moving cell data by `(dx, dy)` keeps every cell's shape only when the move
is a **lattice translation**:

| Shape | Rule | Why |
|-------|------|-----|
| Square | any | — |
| Triangle | `dx + dy` even | an odd move swaps up and down triangles |
| Hexagon | `dx` even | an odd column move changes the half-row offset |

`doc::is_lattice_translation()` checks a move. `doc::lattice_translation()`
returns the nearest valid move: it changes `dx` by one toward zero, or makes
it 1 when `dx` is 0. `doc::lattice_aligned_rect()` widens a crop rectangle
by one column on the left when its origin is not valid.

Where the rule is enforced (M3):

| Operation | Behaviour on trixel/hexel sprites |
|-----------|-----------------------------------|
| Move tool (drag cel) | The offset snaps to the nearest lattice translation. Verified: a raw one-row drag `(0,1)` became `(1,1)`. |
| Moving or transforming a selection | Moves snap; scale and rotate handles do nothing. |
| Paste | The paste position snaps relative to where the content was copied. |
| Edit › Shift (wrap) | Disabled. Wrapping inside an odd-width selection would move part of the cells by an invalid offset. |
| Arrow-key nudges of content | Snapped (`MoveMask`). |
| Crop, Trim, Canvas Size | `DocumentApi::cropSprite` aligns the origin. The canvas can grow by one column. Verified: a left border of 1 became 2 and the art was unchanged. |
| New Sprite from Selection | Pads one empty column when needed. |
| Flip, Rotate, Sprite Size | Disabled until native lattice transforms exist (M4). |
| Merge down, flatten, duplicate, moving cels between layers/frames | Safe: content keeps its sprite position. |
| Trimming a cel's image to its content | Safe, for the same reason. |

Not enforced: the scripting API (`cel.position`) can set any offset.
## 7. Stroke traversal (`lineCells`)

Freehand, line, curve and pixel-perfect tools join stroke points with
`doc::trixel::lineCells(a, b)`. It is routed through
`Intertwine::forEachLineCell`, which keeps `algo_line_float` for pixel
sprites.

The walk:
1. Start in cell `a`. Follow the world segment from `centroid(a)` to
   `centroid(b)`.
2. In the current triangle, take the edge the segment leaves through first.
   For each edge with a decreasing side value, compute where the segment
   crosses it, and take the smallest crossing after the current position.
3. Step to the neighbour across that edge, and repeat until `b`.

Properties (tested on 20,000 random pairs):
- every two consecutive cells share an edge;
- there are no repeated cells;
- the endpoints are exact;
- every visited cell lies within one circumradius of the segment.

When the segment passes exactly through a vertex, the first edge in vertex
order wins, so the result is deterministic. Opposite triangles around a
vertex are therefore three steps apart.

Tool points are relative to the cel origin. The walk is done in sprite
coordinates, so orientation stays correct for cels at odd offsets. The
pixel-perfect corner pruning is disabled for trixels, because removing a cell
would break the edge connection.

## 8. Hexels (`hex-flat-v1`)

Implemented in `src/doc/hex_geometry.{h,cpp}` and tested in
`src/doc/hex_geometry_tests.cpp`.

Hexels are flat-top hexagons built on the same lattice as trixels. **Each
hexel is exactly the 6 trixels around one lattice vertex**, so hexel art
converts to trixel art without loss (one hexel becomes 6 trixels of its
colour).

- Storage: cell `(q, r)` is buffer entry `(q, r)`. `q` is the column and `r`
  the row, in "odd-q" offset layout: odd columns are half a hexagon lower.
- Centre: lattice vertex `C(q, r) = (3q + 2, 2r + (q & 1) + 1)`. It always
  has `i + j` odd.
- Corners, clockwise on screen from the left: `C + (−2,0), (−1,−1), (1,−1),
  (2,0), (1,1), (−1,1)`. The edge length is 2, the same as a trixel.
- Trixels of a hexel: `C + (−2,−1), (−1,−1), (0,−1), (−2,0), (−1,0), (0,0)`
  (cell coordinates of the trixel lattice).
- Hit test: find the trixel under the point (§4), then take the hexel that
  contains it. Exactly one vertex of every trixel is a hexel centre. This
  reuses the trixel edge rules, so there are no new floating-point cases.
- Neighbours: 6, computed with cube coordinates
  `x = q, z = r − (q − (q&1))/2, y = −x − z`. Neighbours share exactly one
  edge.
- Canvas: `W × H` hexels span `(3W + 1) × (2H + [W > 1])·√3` world units.
- Lines: cube-coordinate interpolation with a tiny offset against ties.
  Consecutive hexels share an edge (tested on 20,000 random pairs).
- Offsets: moving hexel data by an odd `dq` changes which columns are
  shifted. `NewSpriteFromSelection` pads one column when the selection
  starts in an odd column.

## 9. Vertical lattices (`columns-v1`, `hex-pointy-v1`)

Implemented in `src/doc/hex_geometry.{h,cpp}` (the `lattice_*` functions,
`doc::Lattice`) and tested in `src/doc/hex_geometry_tests.cpp`,
`src/doc/lattice_transform_tests.cpp` and `src/render/trixel_raster_tests.cpp`.

A vertical lattice is the horizontal lattice turned 90 degrees. Trixels point
left and right, hexels are pointy-top, and the **left and right canvas edges
are straight** (the top and bottom edges are the zigzag sides).

It is defined as the horizontal lattice with X and Y swapped. Swapping is a
mirror about the diagonal; it maps the triangle lattice onto the turned
lattice exactly, so every rule of §1–8 applies after the swap:

- Storage: cell `(x, y)` is buffer entry `(x, y)`, with `x` to the right and
  `y` down on screen, as for every sprite. Vertical cell `(x, y)` is
  horizontal cell `(y, x)`.
- Vertices: vertical vertex `(i, j)` is horizontal vertex `(j, i)`. Its world
  position is `(i·√3, j)`. A column is `√3` wide and a row is 1 unit tall.
- Orientation: cell `(x, y)` points left when `x + y` is even, else right.
- Hit test, neighbours, lines, brushes and translations: swap the input,
  apply the horizontal rule, swap the result. Edge ties therefore go to the
  lower cell (or the cell on the right), the swap of §4.
- Outlines: the swap reverses the winding, so outlines are reversed after
  the swap to stay clockwise on screen.
- Hexels: odd **rows** are half a hexagon to the right ("odd-r"). The centre
  of hexel `(x, y)` is `(2x + (y & 1) + 1, 3y + 2)`.
- Canvas: `W × H` cells span the swapped size of an `H × W` horizontal canvas:
  `W·√3 × (H + 1)` for trixels.
- Lattice translations: `dx + dy` even for trixels (as before), `dy` even for
  hexels. Snapping changes `dy`, the short direction of the cells.
- Transforms (rotate, flip, symmetry) keep their meaning on screen: a
  rotation is still clockwise and a "left-right" mirror is still left-right.
  `to_horizontal()` turns a screen transform into the horizontal one:
  `swap · R^r M^m · swap = R^−r (R^3 M)^m`, with the centre swapped.
- Rendering: the rasteriser draws the horizontal lattice into a transposed
  buffer and swaps the pixels back. A vertical sprite with swapped cells is
  therefore the transposed image of the horizontal sprite, pixel for pixel
  (tested on the `columns_iso_cubes` and `hexels_pointy` fixtures).
- Turning a sprite by 90 degrees (Sprite › Rotate Canvas › 90 CW/CCW) gives
  the other orientation. A clockwise turn is the swap followed by a
  left-right mirror in the new lattice; counter-clockwise uses a
  top-bottom mirror. The mirror is about the vertex near the canvas centre
  (`canvas_center`). When the canvas is not symmetric about a vertex, the
  art moves by one cell and some cells go past the canvas edge. Normal
  layers keep them; background layers lose them after a confirmation.
