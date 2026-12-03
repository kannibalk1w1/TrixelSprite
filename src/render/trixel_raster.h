// TriSprite Render Library
// Copyright (c) 2026 TriSprite contributors
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

#pragma once

#include "doc/color.h"
#include "gfx/point.h"
#include "gfx/rect.h"
#include "render/projection.h"

namespace doc {
  class Image;
}

namespace render {

  // Draws cells of any shape (triangles, hexagons, squares) as zoomed
  // canvas pixels.
  //
  // dst:          IMAGE_RGB output. Pixel (0,0) is canvas pixel canvasOrigin.
  // cells:        IMAGE_RGB image with one composited color per cell.
  //               Pixel (0,0) is cell cellsOrigin.
  // spriteBounds: valid cells. Pixels of other cells get outsideColor.
  //
  // Each pixel takes the color of the cell under its center, found with
  // Projection::cellAt(). Every pixel belongs to exactly one cell, so
  // there are no gaps or overlaps between triangles.
  void rasterize_trixels(doc::Image* dst,
                         const gfx::Point& canvasOrigin,
                         const doc::Image* cells,
                         const gfx::Point& cellsOrigin,
                         const gfx::Rect& spriteBounds,
                         const Projection& proj,
                         doc::color_t outsideColor);

  // Cell rectangle needed to rasterize the given canvas pixel rectangle.
  gfx::Rect trixel_cells_for_canvas_rect(const gfx::Rect& canvasRect,
                                         const Projection& proj);

} // namespace render
