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

#include <algorithm>
#include <cmath>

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

  auto colorOf = [&](const gfx::Point& c) -> color_t {
    if (spriteBounds.contains(c) && cellsBounds.contains(c))
      return get_pixel_fast<RgbTraits>(cells, c.x - cellsOrigin.x, c.y - cellsOrigin.y);
    return outsideColor;
  };

  if (!proj.isSquare()) {
    // Fill whole runs of pixels. In one pixel row, trixel cells follow
    // each other from left to right. For each trixel we estimate where
    // the next one starts, then check that pixel and the one before it
    // with the exact per-pixel test. The result is the same as calling
    // proj.cellAt() for every pixel, but much faster at high zoom.
    const double s = proj.zoom().scale();
    const int w = dst->width();
    for (int y=0; y<dst->height(); ++y) {
      const int py = canvasOrigin.y + y;
      const double wy = (py + 0.5) / s;
      const double rowf = wy / doc::trixel::kRowHeight;
      const int row = int(std::floor(rowf));
      const double fy = rowf - std::floor(rowf);
      auto trixelAt = [&](int x) {
        return doc::trixel::cellAt(proj.pixelCenterToWorld(canvasOrigin.x + x, py));
      };

      auto dstPtr = get_pixel_address_fast<RgbTraits>(dst, 0, y);
      int x = 0;
      while (x < w) {
        const gfx::Point t = trixelAt(x);
        // Left edge (world X) of the next trixel in this row.
        const int k = t.x + 1;
        const double b = k + (doc::trixel::isUp(k, row) ? 1.0 - fy: fy);
        int e = int(std::ceil(b * s - 0.5)) - canvasOrigin.x;
        e = std::max(x + 1, std::min(w, e));
        while (e > x + 1 && trixelAt(e - 1) != t) --e;
        while (e < w && trixelAt(e) == t) ++e;

        const color_t color = colorOf(proj.isHexel() ? doc::hex::hexOfTrixel(t): t);
        std::fill(dstPtr + x, dstPtr + e, color);
        x = e;
      }
    }
    return;
  }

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
  return proj.canvasToCells(canvasRect);
}

} // namespace render
