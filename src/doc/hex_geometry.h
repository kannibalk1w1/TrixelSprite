// TriSprite Document Library
// Copyright (c) 2026 TriSprite contributors
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

#pragma once

#include "doc/trixel_geometry.h"

#include <functional>
#include <utility>
#include <vector>

namespace doc {

  // Flat-top hexagon lattice ("hex-flat-v1") built on the trixel lattice.
  //
  // Each hexagon is exactly the 6 trixels around one lattice vertex, so
  // hexel art and trixel art share coordinates and convert without loss.
  // Cell (q, r) is entry (q, r) of a normal image buffer: q is the
  // column, r the row. Odd columns are half a hexagon lower ("odd-q").
  //
  // The centre of hex (q, r) is lattice vertex (3q+2, 2r+(q&1)+1), with
  // world position (i, j*sqrt(3)) as in trixel_geometry.h. Edge length
  // is 2 world units, like trixels. See TRIXEL_GEOMETRY.md.
  namespace hex {

    // Lattice vertex at the centre of a hex.
    gfx::Point centerVertex(const gfx::Point& cell);

    // The 6 corner vertices, clockwise on screen, starting at the left
    // corner: left, top-left, top-right, right, bottom-right, bottom-left.
    void cellVertices(const gfx::Point& cell, gfx::Point out[6]);

    gfx::PointF cellCenter(const gfx::Point& cell);
    gfx::RectF cellBounds(const gfx::Point& cell);

    // The 6 trixels of a hex, and the hex that contains a trixel.
    void trixelsOfHex(const gfx::Point& cell, gfx::Point out[6]);
    gfx::Point hexOfTrixel(const gfx::Point& trixel);

    // Hex under a world position. Uses trixel::cellAt(), so edges between
    // hexes follow the same rules as trixel edges.
    gfx::Point cellAt(const gfx::PointF& world);

    // The 6 edge-connected neighbours.
    void cellNeighbours(const gfx::Point& cell, gfx::Point out[6]);
    bool sharesEdge(const gfx::Point& a, const gfx::Point& b);

    // World size of a canvas of w x h hexes.
    gfx::SizeF canvasSize(int w, int h);

    // Smallest cell rectangle that contains all hexes that touch the
    // given world rectangle.
    gfx::Rect cellsTouchingRect(const gfx::RectF& world);

    // Hexes on the line from a to b, including both. Consecutive hexes
    // share an edge.
    std::vector<gfx::Point> lineCells(const gfx::Point& a, const gfx::Point& b);

  } // namespace hex

  // Lattice vertices of the outline of a cell (3 for trixels, 6 for
  // hexels). Empty for square cells.
  std::vector<gfx::Point> cell_outline(CellShape shape, const gfx::Point& cell);

  // Outline of a region of trixel or hexel cells: every cell edge
  // (pair of lattice vertices) between a selected cell inside "bounds"
  // and a cell that is not selected.
  using LatticeEdge = std::pair<gfx::Point, gfx::Point>;
  std::vector<LatticeEdge> region_outline(CellShape shape, const gfx::Rect& bounds,
                                          const std::function<bool(int, int)>& selected);

  // True when moving cell data by "delta" cells keeps every cell's shape
  // (a translation of the lattice): any delta for squares, dx+dy even
  // for trixels (else triangles flip), dx even for hexels (else the
  // half-row column offset changes).
  bool is_lattice_translation(CellShape shape, const gfx::Point& delta);

  // The nearest lattice translation: dx moves one step toward zero when
  // needed (or to +1 when dx is 0).
  gfx::Point lattice_translation(CellShape shape, const gfx::Point& delta);

  // Expands a cell rectangle by one column on the left when needed, so
  // its origin is a lattice translation. Used by crop and canvas resize.
  gfx::Rect lattice_aligned_rect(CellShape shape, const gfx::Rect& rect);

} // namespace doc
