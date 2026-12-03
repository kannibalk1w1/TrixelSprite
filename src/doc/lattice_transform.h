// TriSprite Document Library
// Copyright (c) 2026 TriSprite contributors
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

#pragma once

#include "doc/color.h"
#include "doc/image_ref.h"
#include "doc/trixel_geometry.h"
#include "gfx/point.h"
#include "gfx/rect.h"

namespace doc {

  class Image;

  // Exact symmetry of the triangle lattice: an optional left-right
  // mirror about the vertical line through "center", then a clockwise
  // rotation (on screen) by rotation*60 degrees about "center".
  //
  // "center" is a lattice vertex (i+j odd, see TRIXEL_GEOMETRY.md). For
  // hexel sprites it must also be a hexel centre. All maps use integer
  // arithmetic only, so repeated transforms never drift.
  struct LatticeTransform {
    int rotation = 0;       // clockwise steps of 60 degrees
    bool mirror = false;    // left-right mirror before the rotation
    gfx::Point center;      // lattice vertex (i, j)
  };

  // A top-bottom mirror about the row line through "center".
  LatticeTransform mirror_top_bottom(const gfx::Point& center);

  // The inverse transform.
  LatticeTransform inverse(const LatticeTransform& t);

  gfx::Point transform_vertex(const LatticeTransform& t, const gfx::Point& v);

  // True when "t" maps cells of this shape to cells. Trixels: any
  // lattice vertex. Hexels: the centre must be a hexel centre.
  bool is_valid_transform(CellShape shape, const LatticeTransform& t);

  // Where a cell goes. Shape must be Triangle or Hexagon and the
  // transform must be valid.
  gfx::Point transform_cell(CellShape shape, const LatticeTransform& t, const gfx::Point& cell);

  // A lattice vertex near the centre of a w x h canvas, chosen so that
  // a left-right mirror (or a top-bottom mirror) about it maps the
  // canvas onto itself when the size allows it.
  enum class CanvasCenterFor { Rotation, MirrorLeftRight, MirrorTopBottom };
  gfx::Point canvas_center(CellShape shape, int w, int h, CanvasCenterFor use);

  // Transforms the cells of an image. srcOrigin is the sprite position
  // of src pixel (0,0). The result covers the bounding box of the moved
  // cells; newOrigin receives its sprite position. Cells not covered by
  // a moved cell get "background".
  ImageRef transform_cells_image(const Image* src, const gfx::Point& srcOrigin,
                                 CellShape shape, const LatticeTransform& t,
                                 color_t background, gfx::Point& newOrigin);

} // namespace doc
