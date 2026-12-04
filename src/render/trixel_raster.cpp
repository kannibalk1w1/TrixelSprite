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
#include "doc/image_ref.h"
#include "doc/primitives_fast.h"

#include <algorithm>
#include <cmath>
#include <vector>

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

  if (proj.isVertical()) {
    // Draw the horizontal lattice with X and Y swapped, then swap the
    // pixels back. proj.cellAt() uses the same swap, so this is exact.
    ImageRef cellsT(Image::create(IMAGE_RGB, cells->height(), cells->width()));
    for (int y=0; y<cells->height(); ++y)
      for (int x=0; x<cells->width(); ++x)
        put_pixel_fast<RgbTraits>(cellsT.get(), y, x, get_pixel_fast<RgbTraits>(cells, x, y));

    ImageRef dstT(Image::create(IMAGE_RGB, dst->height(), dst->width()));
    rasterize_trixels(dstT.get(), swap_xy(canvasOrigin),
                      cellsT.get(), swap_xy(cellsOrigin),
                      swap_xy(spriteBounds), proj.horizontal(), outsideColor);

    // Swap in tiles, so both images are read and written near each other.
    const int T = 32;
    for (int ty=0; ty<dst->height(); ty+=T)
      for (int tx=0; tx<dst->width(); tx+=T)
        for (int y=ty; y<std::min(ty+T, dst->height()); ++y) {
          auto dstPtr = get_pixel_address_fast<RgbTraits>(dst, 0, y);
          for (int x=tx; x<std::min(tx+T, dst->width()); ++x)
            dstPtr[x] = get_pixel_fast<RgbTraits>(dstT.get(), y, x);
        }
    return;
  }

  const gfx::Rect cellsBounds(cellsOrigin.x, cellsOrigin.y,
                              cells->width(), cells->height());

  auto colorOf = [&](const gfx::Point& c) -> color_t {
    if (spriteBounds.contains(c) && cellsBounds.contains(c))
      return get_pixel_fast<RgbTraits>(cells, c.x - cellsOrigin.x, c.y - cellsOrigin.y);
    return outsideColor;
  };

  if (!proj.isSquare()) {
    // 1) Runs: in one pixel row, cells follow each other from left to
    //    right. For each trixel we estimate where the next one starts,
    //    then check that pixel and the one before it with the exact
    //    per-pixel test (proj.cellAt()).
    // 2) Period: moving num*2 pixels to the right moves the pixel
    //    centres by exactly 2*den half-edges, which maps trixel (x,y) to
    //    (x+2*den, y). Hexels repeat after 3 times that (hexel q+2*den).
    //    So only the first period of each row is computed with (1); the
    //    rest of the row repeats it with shifted cells.
    const double s = proj.zoom().scale();
    const int w = dst->width();
    const int periodPx = proj.zoom().num() * (proj.isHexel() ? 6: 2);
    const int periodCells = 2 * proj.zoom().den();

    struct Run { int x1, x2; gfx::Point cell; };
    std::vector<Run> runs;

    for (int y=0; y<dst->height(); ++y) {
      const int py = canvasOrigin.y + y;
      const double wy = (py + 0.5) / s;
      const double rowf = wy / doc::trixel::kRowHeight;
      const int row = int(std::floor(rowf));
      const double fy = rowf - std::floor(rowf);
      auto trixelAt = [&](int x) {
        return doc::trixel::cellAt(proj.pixelCenterToWorld(canvasOrigin.x + x, py));
      };

      const int first = std::min(w, periodPx);
      runs.clear();
      int x = 0;
      gfx::Point t = trixelAt(0);
      while (x < first) {
        // Left edge (world X) of the next trixel in this row.
        const int k = t.x + 1;
        const double b = k + (doc::trixel::isUp(k, row) ? 1.0 - fy: fy);
        int e = int(std::ceil(b * s - 0.5)) - canvasOrigin.x;
        e = std::max(x + 1, std::min(first, e));
        while (e > x + 1 && trixelAt(e - 1) != t) --e;
        gfx::Point next;
        while (e < first && (next = trixelAt(e)) == t) ++e;

        runs.push_back(Run{ x, e, proj.isHexel() ? doc::hex::hexOfTrixel(t): t });
        x = e;
        if (x < first)
          t = (next == t ? trixelAt(x): next);
      }

      auto dstPtr = get_pixel_address_fast<RgbTraits>(dst, 0, y);
      for (int p=0, shift=0; p < w; p += periodPx, shift += periodCells) {
        for (const Run& r : runs) {
          const int x1 = p + r.x1;
          if (x1 >= w)
            break;
          const int x2 = std::min(w, p + r.x2);
          std::fill(dstPtr + x1, dstPtr + x2,
                    colorOf(gfx::Point(r.cell.x + shift, r.cell.y)));
        }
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
