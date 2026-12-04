// TriSprite Document Library
// Copyright (c) 2026 TriSprite contributors
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

#pragma once

#include "doc/trixel_geometry.h"
#include "gfx/point.h"

#include <vector>

namespace doc {

  // Brush shapes made of whole trixels or hexels.
  //   Round:    trixels whose centroid is within (size-1)*2/sqrt(3) of the
  //             centroid of the centre cell (size 2 = the cell and its 3
  //             neighbours). Hexels: a hexagon of radius size-1.
  //   Triangle: (trixels only) a large triangle of side "size" (size*size
  //             trixels) that points the same way as the centre cell,
  //             with the centre cell at its tip. Hexels use Round.
  enum class LatticeBrushShape { Round, Triangle };

  // Cells covered by a brush placed on "center" (sprite coordinates).
  // Size 1 is the centre cell only.
  std::vector<gfx::Point> lattice_brush_cells(const Lattice& lattice, LatticeBrushShape kind,
                                              int size, const gfx::Point& center);

} // namespace doc
