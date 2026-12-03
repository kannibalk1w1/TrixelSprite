// TriSprite Render Library
// Copyright (c) 2026 TriSprite contributors
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "render/trixel_raster.h"

#include "doc/image_impl.h"
#include "doc/primitives_fast.h"

namespace render {

using namespace doc;

void rasterize_trixels(Image* dst,
                       const gfx::Point& canvasOrigin,
                       const Image* cells,
                       const gfx::Point& cellsOrigin,
                       const gfx::Rect& spriteBounds,
                       const Projection& proj,
                       color_t outsideColor)
{
  ASSERT(dst->pixelFormat() == IMAGE_RGB);
  ASSERT(cells->pixelFormat() == IMAGE_RGB);

  const gfx::Rect cellsBounds(cellsOrigin.x, cellsOrigin.y,
                              cells->width(), cells->height());

  for (int y=0; y<dst->height(); ++y) {
    auto dstPtr = get_pixel_address_fast<RgbTraits>(dst, 0, y);
    for (int x=0; x<dst->width(); ++x, ++dstPtr) {
      gfx::Point c = proj.cellAt(canvasOrigin.x + x, canvasOrigin.y + y);
      if (spriteBounds.contains(c) && cellsBounds.contains(c)) {
        *dstPtr = get_pixel_fast<RgbTraits>(cells,
                                            c.x - cellsOrigin.x,
                                            c.y - cellsOrigin.y);
      }
      else
        *dstPtr = outsideColor;
    }
  }
}

gfx::Rect trixel_cells_for_canvas_rect(const gfx::Rect& canvasRect,
                                       const Projection& proj)
{
  double s = proj.zoom().scale();
  return doc::trixel::cellsTouchingRect(
    gfx::RectF(canvasRect.x / s, canvasRect.y / s,
               canvasRect.w / s, canvasRect.h / s));
}

} // namespace render
