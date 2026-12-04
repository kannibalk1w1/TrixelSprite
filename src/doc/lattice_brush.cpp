// TriSprite Document Library
// Copyright (c) 2026 TriSprite contributors
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "doc/lattice_brush.h"

#include "doc/hex_geometry.h"

#include <cmath>
#include <cstdlib>

namespace doc {

std::vector<gfx::Point> lattice_brush_cells(const Lattice& lattice, LatticeBrushShape kind,
                                            int size, const gfx::Point& center)
{
  std::vector<gfx::Point> cells;
  if (lattice.isVertical()) {
    cells = lattice_brush_cells(lattice.horizontal(), kind, size, swap_xy(center));
    for (auto& c : cells)
      c = swap_xy(c);
    return cells;
  }
  const CellShape shape = lattice.shape;
  if (size <= 1) {
    cells.push_back(center);
    return cells;
  }

  if (shape == CellShape::Hexagon) {
    // Hexagon of radius size-1 (cube distance), row by row.
    const int r = size - 1;
    for (int dy=-2*r; dy<=2*r; ++dy)
      for (int dx=-r; dx<=r; ++dx) {
        const gfx::Point c = center + gfx::Point(dx, dy);
        auto line = hex::lineCells(center, c);
        if (int(line.size()) - 1 <= r)
          cells.push_back(c);
      }
    return cells;
  }

  if (shape != CellShape::Triangle) {
    cells.push_back(center);
    return cells;
  }

  if (kind == LatticeBrushShape::Triangle) {
    // Row k (0 at the tip) has 2k+1 cells centred under the tip.
    const bool up = trixel::isUp(center.x, center.y);
    for (int k=0; k<size; ++k) {
      const int y = center.y + (up ? k: -k);
      for (int x=center.x-k; x<=center.x+k; ++x)
        cells.push_back(gfx::Point(x, y));
    }
    return cells;
  }

  // Round: centroid distance.
  const double radius = (size - 1) * 2.0 / trixel::kRowHeight + 1e-9;
  const gfx::PointF c0 = trixel::cellCentroid(center);
  const int ry = size + 1, rx = 2*size + 2;
  for (int y=center.y-ry; y<=center.y+ry; ++y)
    for (int x=center.x-rx; x<=center.x+rx; ++x) {
      const gfx::PointF c = trixel::cellCentroid(gfx::Point(x, y));
      if (std::hypot(c.x - c0.x, c.y - c0.y) <= radius)
        cells.push_back(gfx::Point(x, y));
    }
  return cells;
}

} // namespace doc
