// TriSprite Document Library
// Copyright (c) 2026 TriSprite contributors
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "doc/lattice_transform.h"

#include "doc/hex_geometry.h"
#include "doc/image.h"
#include "doc/primitives.h"

#include <algorithm>
#include <climits>
#include <cmath>

namespace doc {

namespace {

int floorDiv(int a, int b)
{
  int q = a / b;
  if ((a % b != 0) && ((a < 0) != (b < 0)))
    --q;
  return q;
}

} // anonymous namespace

// Vertices relative to the centre are written as m*a + n*b, with
// a = (2, 0) (one edge to the right) and b = (1, 1) (one edge down-right
// at 60 degrees). Then di = 2m + n and dj = n.

LatticeTransform mirror_top_bottom(const gfx::Point& center)
{
  // A left-right mirror followed by a half turn.
  LatticeTransform t;
  t.mirror = true;
  t.rotation = 3;
  t.center = center;
  return t;
}

LatticeTransform compose(const LatticeTransform& a, const LatticeTransform& b)
{
  // a = R^ra M^ma, b = R^rb M^mb, and M R^k = R^-k M.
  LatticeTransform r;
  r.center = a.center;
  r.mirror = (a.mirror != b.mirror);
  r.rotation = (((a.rotation + (a.mirror ? -b.rotation: b.rotation)) % 6) + 6) % 6;
  return r;
}

std::vector<LatticeTransform> symmetry_group(const std::vector<LatticeTransform>& generators)
{
  std::vector<LatticeTransform> group;
  LatticeTransform id;
  if (!generators.empty())
    id.center = generators[0].center;
  group.push_back(id);
  auto contains = [&](const LatticeTransform& t) {
    for (auto& g : group)
      if (g.mirror == t.mirror && ((g.rotation - t.rotation) % 6 + 6) % 6 == 0)
        return true;
    return false;
  };
  for (size_t i=0; i<group.size(); ++i)
    for (auto g : generators) {
      g.rotation = ((g.rotation % 6) + 6) % 6;
      LatticeTransform c = compose(g, group[i]);
      if (!contains(c))
        group.push_back(c);
    }
  return group;
}

LatticeTransform inverse(const LatticeTransform& t)
{
  LatticeTransform r = t;
  if (t.mirror)
    r.rotation = t.rotation;            // a reflection is its own inverse
  else
    r.rotation = (6 - ((t.rotation % 6) + 6) % 6) % 6;
  return r;
}

gfx::Point transform_vertex(const LatticeTransform& t, const gfx::Point& v)
{
  const int di = v.x - t.center.x;
  const int dj = v.y - t.center.y;
  int n = dj;
  int m = (di - dj) / 2;               // exact: di + dj is even

  if (t.mirror) {                      // x -> -x: a -> -a, b -> b - a
    m = -m - n;
  }
  const int steps = ((t.rotation % 6) + 6) % 6;
  for (int k=0; k<steps; ++k) {        // 60 deg clockwise: a -> b, b -> b - a
    const int m2 = -n;
    const int n2 = m + n;
    m = m2;
    n = n2;
  }
  return gfx::Point(t.center.x + 2*m + n, t.center.y + n);
}

LatticeTransform to_horizontal(const Lattice& lattice, const LatticeTransform& t)
{
  if (!lattice.isVertical())
    return t;
  // Swap * R^r M^m * swap = R^-r (R^3 M)^m.
  LatticeTransform r;
  r.mirror = t.mirror;
  r.rotation = (((t.mirror ? 3: 0) - t.rotation) % 6 + 6) % 6;
  r.center = swap_xy(t.center);
  return r;
}

bool is_valid_transform(const Lattice& lattice, const LatticeTransform& screenT)
{
  const CellShape shape = lattice.shape;
  const LatticeTransform t = to_horizontal(lattice, screenT);
  if (((t.center.x + t.center.y) & 1) == 0)
    return false;                      // not a lattice vertex
  if (shape == CellShape::Hexagon) {
    // The centre must be a hexel centre (3q+2, 2r+(q&1)+1).
    const int qi = t.center.x - 2;
    if (qi - 3*floorDiv(qi, 3) != 0)
      return false;
    const int q = floorDiv(qi, 3);
    return ((t.center.y - 1 - (q & 1)) & 1) == 0;
  }
  return shape == CellShape::Triangle;
}

static gfx::Point transform_horizontal_cell(CellShape shape, const LatticeTransform& t, const gfx::Point& cell)
{
  if (shape == CellShape::Hexagon) {
    // The centre vertex moves to another centre vertex.
    const gfx::Point c = transform_vertex(t, hex::centerVertex(cell));
    const int q = floorDiv(c.x - 2, 3);
    return gfx::Point(q, floorDiv(c.y - 1 - (q & 1), 2));
  }

  // A trixel is (min i, min j) of its three vertices.
  gfx::Point v[3];
  trixel::cellVertices(cell, v);
  int x = INT_MAX, y = INT_MAX;
  for (auto& p : v) {
    gfx::Point q = transform_vertex(t, p);
    x = std::min(x, q.x);
    y = std::min(y, q.y);
  }
  return gfx::Point(x, y);
}

gfx::Point transform_cell(const Lattice& lattice, const LatticeTransform& t, const gfx::Point& cell)
{
  if (lattice.isVertical())
    return swap_xy(transform_horizontal_cell(lattice.shape, to_horizontal(lattice, t), swap_xy(cell)));
  return transform_horizontal_cell(lattice.shape, t, cell);
}

gfx::Point canvas_center(const Lattice& lattice, int w, int h, CanvasCenterFor use)
{
  if (lattice.isVertical()) {
    // Swap the canvas, and a left-right mirror with a top-bottom mirror.
    if (use == CanvasCenterFor::MirrorLeftRight) use = CanvasCenterFor::MirrorTopBottom;
    else if (use == CanvasCenterFor::MirrorTopBottom) use = CanvasCenterFor::MirrorLeftRight;
    return swap_xy(canvas_center(lattice.horizontal(), h, w, use));
  }
  const CellShape shape = lattice.shape;
  if (shape == CellShape::Hexagon) {
    // Hexel centres: choose the middle column and row.
    const int q = (w - 1) / 2;
    const int r = (h - 1) / 2;
    return hex::centerVertex(gfx::Point(q, r));
  }

  // Trixel canvas: X from 0 to w+1, rows from 0 to h.
  int i = (w + 1) / 2;
  int j = h / 2;
  switch (use) {
    case CanvasCenterFor::MirrorLeftRight:
      // Only i matters for the mirror; fix the parity with j.
      if (((i + j) & 1) == 0) ++j;
      break;
    case CanvasCenterFor::MirrorTopBottom:
      // Only j matters; fix the parity with i.
      if (((i + j) & 1) == 0) ++i;
      break;
    default:
      if (((i + j) & 1) == 0) ++i;
      break;
  }
  return gfx::Point(i, j);
}

ImageRef transform_cells_image(const Image* src, const gfx::Point& srcOrigin,
                               const Lattice& lattice, const LatticeTransform& t,
                               color_t background, gfx::Point& newOrigin)
{
  // Bounding box of the moved cells.
  int x1 = INT_MAX, y1 = INT_MAX, x2 = INT_MIN, y2 = INT_MIN;
  for (int y=0; y<src->height(); ++y)
    for (int x=0; x<src->width(); ++x) {
      gfx::Point c = transform_cell(lattice, t, gfx::Point(x, y) + srcOrigin);
      x1 = std::min(x1, c.x); y1 = std::min(y1, c.y);
      x2 = std::max(x2, c.x); y2 = std::max(y2, c.y);
    }

  newOrigin = gfx::Point(x1, y1);
  ImageRef out(Image::create(src->pixelFormat(), x2 - x1 + 1, y2 - y1 + 1));
  out->setMaskColor(src->maskColor());
  clear_image(out.get(), background);
  for (int y=0; y<src->height(); ++y)
    for (int x=0; x<src->width(); ++x) {
      gfx::Point c = transform_cell(lattice, t, gfx::Point(x, y) + srcOrigin) - newOrigin;
      put_pixel(out.get(), c.x, c.y, get_pixel(src, x, y));
    }
  return out;
}

} // namespace doc
