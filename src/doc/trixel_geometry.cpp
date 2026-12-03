// TriSprite Document Library
// Copyright (c) 2026 TriSprite contributors
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "doc/trixel_geometry.h"

#include <algorithm>
#include <cmath>

namespace doc {
namespace trixel {

void cellVertices(const gfx::Point& c, gfx::Point out[3])
{
  if (isUp(c.x, c.y)) {
    out[0] = gfx::Point(c.x+1, c.y);
    out[1] = gfx::Point(c.x+2, c.y+1);
    out[2] = gfx::Point(c.x,   c.y+1);
  }
  else {
    out[0] = gfx::Point(c.x,   c.y);
    out[1] = gfx::Point(c.x+2, c.y);
    out[2] = gfx::Point(c.x+1, c.y+1);
  }
}

gfx::PointF cellCentroid(const gfx::Point& c)
{
  double fy = (isUp(c.x, c.y) ? 2.0/3.0 : 1.0/3.0);
  return gfx::PointF(c.x + 1.0, (c.y + fy) * kRowHeight);
}

gfx::RectF cellBounds(const gfx::Point& c)
{
  return gfx::RectF(c.x, c.y * kRowHeight, 2.0, kRowHeight);
}

gfx::Point cellAt(const gfx::PointF& world)
{
  double rowf = world.y / kRowHeight;
  double row = std::floor(rowf);
  double fy = rowf - row;              // 0 at row top, 1 at row bottom
  double k = std::floor(world.x);
  double fx = world.x - k;

  int x = int(k);
  int y = int(row);

  // Column strip [k, k+1) is split by one diagonal edge of cell k.
  bool inK = (isUp(x, y) ? (fx + fy >= 1.0) : (fx >= fy));
  if (!inK)
    --x;
  return gfx::Point(x, y);
}

void cellNeighbours(const gfx::Point& c, gfx::Point out[3])
{
  out[0] = gfx::Point(c.x-1, c.y);
  out[1] = gfx::Point(c.x+1, c.y);
  out[2] = gfx::Point(c.x, isUp(c.x, c.y) ? c.y+1: c.y-1);
}

bool sharesEdge(const gfx::Point& a, const gfx::Point& b)
{
  gfx::Point n[3];
  cellNeighbours(a, n);
  return (b == n[0] || b == n[1] || b == n[2]);
}

gfx::SizeF canvasSize(int w, int h)
{
  if (w <= 0 || h <= 0)
    return gfx::SizeF(0, 0);
  return gfx::SizeF(w + 1.0, h * kRowHeight);
}

gfx::Rect cellsTouchingRect(const gfx::RectF& world)
{
  // Cell x covers X in [x, x+2], so it touches X range [x1, x2) when
  // x+2 > x1 and x < x2.
  int x1 = int(std::floor(world.x)) - 1;
  int x2 = int(std::ceil(world.x + world.w));
  int y1 = int(std::floor(world.y / kRowHeight));
  int y2 = int(std::ceil((world.y + world.h) / kRowHeight));
  return gfx::Rect(x1, y1, std::max(0, x2 - x1), std::max(0, y2 - y1));
}

} // namespace trixel
} // namespace doc
