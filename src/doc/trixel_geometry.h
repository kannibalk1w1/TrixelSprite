// TriSprite Document Library
// Copyright (c) 2026 TriSprite contributors
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

#pragma once

#include "gfx/point.h"
#include "gfx/rect.h"
#include "gfx/size.h"

#include <cstdint>
#include <vector>

namespace doc {

  // Shape of one logical cell of a sprite. The image buffers do not
  // change: one buffer entry is one cell of this shape.
  enum class CellShape : uint8_t {
    Square = 0,
    Triangle = 1,
    Hexagon = 2,
  };

  inline bool is_valid_cell_shape(int value) {
    return value >= int(CellShape::Square) && value <= int(CellShape::Hexagon);
  }

  // Direction of the lattice. Horizontal: rows of up/down trixels and
  // flat-top hexels (straight top and bottom canvas edges). Vertical:
  // the same lattice turned 90 degrees, so trixels point left/right,
  // hexels are pointy-top and the left and right canvas edges are
  // straight. Square cells ignore it.
  enum class LatticeOrientation : uint8_t {
    Horizontal = 0,
    Vertical = 1,
  };

  inline bool is_valid_lattice_orientation(int value) {
    return value == 0 || value == 1;
  }

  // Cell shape and orientation of a sprite. Cell (x, y) is always image
  // entry (x, y), with x to the right and y down on screen.
  //
  // A vertical lattice is the horizontal lattice with X and Y swapped
  // (cells, lattice vertices and world positions). So vertical cell
  // (x, y) is horizontal cell (y, x), and vertical vertex (i, j) is at
  // world position (i*sqrt(3), j). Use the lattice_* functions in
  // hex_geometry.h, which do this swap.
  struct Lattice {
    CellShape shape = CellShape::Square;
    LatticeOrientation orientation = LatticeOrientation::Horizontal;

    Lattice() { }
    Lattice(CellShape shape, LatticeOrientation orientation = LatticeOrientation::Horizontal)
      : shape(shape), orientation(orientation) { }

    bool isSquare() const { return shape == CellShape::Square; }
    bool isTrixel() const { return shape == CellShape::Triangle; }
    bool isHexel() const { return shape == CellShape::Hexagon; }
    // True when coordinates must be swapped (never for square cells).
    bool isVertical() const {
      return orientation == LatticeOrientation::Vertical && !isSquare();
    }
    // The same shape with horizontal orientation.
    Lattice horizontal() const { return Lattice(shape); }

    bool operator==(const Lattice& o) const {
      return shape == o.shape && orientation == o.orientation;
    }
    bool operator!=(const Lattice& o) const { return !operator==(o); }
  };

  // Swaps X and Y. Maps between the vertical and horizontal lattices.
  inline gfx::Point swap_xy(const gfx::Point& p) { return gfx::Point(p.y, p.x); }
  inline gfx::PointF swap_xy(const gfx::PointF& p) { return gfx::PointF(p.y, p.x); }
  inline gfx::Size swap_xy(const gfx::Size& s) { return gfx::Size(s.h, s.w); }
  inline gfx::SizeF swap_xy(const gfx::SizeF& s) { return gfx::SizeF(s.h, s.w); }
  inline gfx::Rect swap_xy(const gfx::Rect& r) { return gfx::Rect(r.y, r.x, r.h, r.w); }
  inline gfx::RectF swap_xy(const gfx::RectF& r) { return gfx::RectF(r.y, r.x, r.h, r.w); }

  // Equilateral triangle lattice with horizontal rows.
  //
  // Cell (x, y) is entry (x, y) of a normal image buffer. Cells in one
  // row alternate between up and down triangles. Cell (x, y) points up
  // when x + y is even.
  //
  // World space: one X unit is half of a triangle edge. One row is
  // kRowHeight units tall, so all triangles are equilateral. Cell
  // (x, y) covers X in [x, x+2] and Y in [y*kRowHeight, (y+1)*kRowHeight].
  //
  // Lattice vertices use integer coordinates (i, j). Their world
  // position is (i, j*kRowHeight). All vertices satisfy i+j odd.
  // See TRIXEL_GEOMETRY.md for the full specification.
  namespace trixel {

    constexpr double kRowHeight = 1.7320508075688772935; // sqrt(3)

    enum class Orientation : uint8_t { Up, Down };

    inline bool isUp(int x, int y) {
      // Works for negative values with two's complement integers.
      return ((x + y) & 1) == 0;
    }

    inline Orientation orientation(int x, int y) {
      return isUp(x, y) ? Orientation::Up : Orientation::Down;
    }

    // Integer lattice vertices of a cell, clockwise on screen (Y down).
    // Up:   apex top, bottom-right, bottom-left.
    // Down: top-left, top-right, apex bottom.
    void cellVertices(const gfx::Point& cell, gfx::Point out[3]);

    // World position of a lattice vertex.
    inline gfx::PointF vertexToWorld(const gfx::Point& v) {
      return gfx::PointF(v.x, v.y * kRowHeight);
    }

    gfx::PointF cellCentroid(const gfx::Point& cell);

    // World bounding box of a cell.
    gfx::RectF cellBounds(const gfx::Point& cell);

    // Returns the cell that contains a world position. Points on a
    // shared edge go to the cell on the right (or the lower row).
    gfx::Point cellAt(const gfx::PointF& world);

    // The three edge-connected neighbours: left, right, and the cell
    // above (down triangle) or below (up triangle).
    void cellNeighbours(const gfx::Point& cell, gfx::Point out[3]);

    bool sharesEdge(const gfx::Point& a, const gfx::Point& b);

    // World size of a canvas of w x h cells.
    gfx::SizeF canvasSize(int w, int h);

    // Smallest cell rectangle that contains all cells which touch the
    // given world rectangle.
    gfx::Rect cellsTouchingRect(const gfx::RectF& world);

    // Cells crossed by the straight segment from the centroid of a to the
    // centroid of b, in order, including a and b. Every two consecutive
    // cells share an edge. When the segment passes exactly through a
    // vertex, the walk takes the first exit edge in vertex order, so the
    // result is deterministic.
    std::vector<gfx::Point> lineCells(const gfx::Point& a, const gfx::Point& b);

  } // namespace trixel

} // namespace doc
