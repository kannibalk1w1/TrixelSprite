// TriSprite Document Library
// Copyright (c) 2026 TriSprite contributors
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "doc/hex_geometry.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace doc {
namespace hex {

namespace {

int floorDiv(int a, int b)
{
  int q = a / b;
  if ((a % b != 0) && ((a < 0) != (b < 0)))
    --q;
  return q;
}

// Cube coordinates for odd-q offset coordinates.
struct Cube { int x, y, z; };

Cube toCube(const gfx::Point& c)
{
  int x = c.x;
  int z = c.y - (c.x - (c.x & 1)) / 2;
  return Cube{ x, -x-z, z };
}

gfx::Point fromCube(const Cube& c)
{
  return gfx::Point(c.x, c.z + (c.x - (c.x & 1)) / 2);
}

int cubeDistance(const Cube& a, const Cube& b)
{
  return std::max({ std::abs(a.x-b.x), std::abs(a.y-b.y), std::abs(a.z-b.z) });
}

Cube cubeRound(double fx, double fy, double fz)
{
  double rx = std::round(fx), ry = std::round(fy), rz = std::round(fz);
  double dx = std::abs(rx-fx), dy = std::abs(ry-fy), dz = std::abs(rz-fz);
  if (dx > dy && dx > dz) rx = -ry-rz;
  else if (dy > dz) ry = -rx-rz;
  else rz = -rx-ry;
  return Cube{ int(rx), int(ry), int(rz) };
}

} // anonymous namespace

gfx::Point centerVertex(const gfx::Point& c)
{
  return gfx::Point(3*c.x + 2, 2*c.y + (c.x & 1) + 1);
}

void cellVertices(const gfx::Point& c, gfx::Point out[6])
{
  const gfx::Point v = centerVertex(c);
  out[0] = gfx::Point(v.x-2, v.y);
  out[1] = gfx::Point(v.x-1, v.y-1);
  out[2] = gfx::Point(v.x+1, v.y-1);
  out[3] = gfx::Point(v.x+2, v.y);
  out[4] = gfx::Point(v.x+1, v.y+1);
  out[5] = gfx::Point(v.x-1, v.y+1);
}

gfx::PointF cellCenter(const gfx::Point& c)
{
  return trixel::vertexToWorld(centerVertex(c));
}

gfx::RectF cellBounds(const gfx::Point& c)
{
  gfx::PointF m = cellCenter(c);
  return gfx::RectF(m.x - 2, m.y - trixel::kRowHeight, 4, 2*trixel::kRowHeight);
}

void trixelsOfHex(const gfx::Point& c, gfx::Point out[6])
{
  const gfx::Point v = centerVertex(c);
  out[0] = gfx::Point(v.x-2, v.y-1);
  out[1] = gfx::Point(v.x-1, v.y-1);
  out[2] = gfx::Point(v.x,   v.y-1);
  out[3] = gfx::Point(v.x-2, v.y);
  out[4] = gfx::Point(v.x-1, v.y);
  out[5] = gfx::Point(v.x,   v.y);
}

gfx::Point hexOfTrixel(const gfx::Point& t)
{
  // Exactly one vertex of every trixel is a hex centre.
  gfx::Point v[3];
  trixel::cellVertices(t, v);
  for (const gfx::Point& p : v) {
    if (((p.x - 2) % 3 + 3) % 3 != 0)
      continue;
    const int q = floorDiv(p.x - 2, 3);
    const int rr = p.y - 1 - (q & 1);
    if ((rr & 1) == 0)
      return gfx::Point(q, rr / 2);
  }
  ASSERT(false);
  return gfx::Point(0, 0);
}

gfx::Point cellAt(const gfx::PointF& world)
{
  return hexOfTrixel(trixel::cellAt(world));
}

void cellNeighbours(const gfx::Point& c, gfx::Point out[6])
{
  static const Cube dirs[6] = {
    { 0, 1,-1}, { 1, 0,-1}, { 1,-1, 0}, { 0,-1, 1}, {-1, 0, 1}, {-1, 1, 0},
  };
  const Cube a = toCube(c);
  for (int k=0; k<6; ++k)
    out[k] = fromCube(Cube{ a.x+dirs[k].x, a.y+dirs[k].y, a.z+dirs[k].z });
}

bool sharesEdge(const gfx::Point& a, const gfx::Point& b)
{
  return cubeDistance(toCube(a), toCube(b)) == 1;
}

gfx::SizeF canvasSize(int w, int h)
{
  if (w <= 0 || h <= 0)
    return gfx::SizeF(0, 0);
  // Odd columns are half a hex lower.
  return gfx::SizeF(3.0*w + 1.0, (2.0*h + (w > 1 ? 1.0: 0.0)) * trixel::kRowHeight);
}

gfx::Rect cellsTouchingRect(const gfx::RectF& world)
{
  const double rowStep = 2.0 * trixel::kRowHeight;
  int q1 = int(std::floor(world.x / 3.0)) - 1;
  int q2 = int(std::ceil((world.x + world.w) / 3.0)) + 1;
  int r1 = int(std::floor(world.y / rowStep)) - 1;
  int r2 = int(std::ceil((world.y + world.h) / rowStep)) + 1;
  return gfx::Rect(q1, r1, std::max(0, q2 - q1), std::max(0, r2 - r1));
}

std::vector<gfx::Point> lineCells(const gfx::Point& a, const gfx::Point& b)
{
  std::vector<gfx::Point> out;
  const Cube ca = toCube(a), cb = toCube(b);
  const int n = cubeDistance(ca, cb);
  if (n == 0) {
    out.push_back(a);
    return out;
  }
  // A tiny offset avoids exact ties between two hexes.
  const double ex = 1e-6, ey = 2e-6, ez = -3e-6;
  for (int i=0; i<=n; ++i) {
    const double t = double(i) / n;
    Cube c = cubeRound(ca.x + ex + (cb.x - ca.x) * t,
                       ca.y + ey + (cb.y - ca.y) * t,
                       ca.z + ez + (cb.z - ca.z) * t);
    out.push_back(fromCube(c));
  }
  out.front() = a;
  out.back() = b;
  return out;
}

} // namespace hex

gfx::PointF lattice_vertex_to_world(const Lattice& lattice, const gfx::Point& v)
{
  if (lattice.isVertical())
    return swap_xy(trixel::vertexToWorld(swap_xy(v)));
  return trixel::vertexToWorld(v);
}

gfx::Point lattice_cell_at(const Lattice& lattice, const gfx::PointF& world)
{
  if (lattice.isVertical())
    return swap_xy(lattice_cell_at(lattice.horizontal(), swap_xy(world)));
  switch (lattice.shape) {
    case CellShape::Triangle: return trixel::cellAt(world);
    case CellShape::Hexagon: return hex::cellAt(world);
    default: return gfx::Point(int(std::floor(world.x)), int(std::floor(world.y)));
  }
}

gfx::PointF lattice_cell_center(const Lattice& lattice, const gfx::Point& cell)
{
  if (lattice.isVertical())
    return swap_xy(lattice_cell_center(lattice.horizontal(), swap_xy(cell)));
  switch (lattice.shape) {
    case CellShape::Triangle: return trixel::cellCentroid(cell);
    case CellShape::Hexagon: return hex::cellCenter(cell);
    default: return gfx::PointF(cell.x + 0.5, cell.y + 0.5);
  }
}

gfx::SizeF lattice_canvas_size(const Lattice& lattice, int w, int h)
{
  if (lattice.isVertical())
    return swap_xy(lattice_canvas_size(lattice.horizontal(), h, w));
  switch (lattice.shape) {
    case CellShape::Triangle: return trixel::canvasSize(w, h);
    case CellShape::Hexagon: return hex::canvasSize(w, h);
    default: return gfx::SizeF(w, h);
  }
}

gfx::Rect lattice_cells_touching_rect(const Lattice& lattice, const gfx::RectF& world)
{
  if (lattice.isVertical())
    return swap_xy(lattice_cells_touching_rect(lattice.horizontal(), swap_xy(world)));
  switch (lattice.shape) {
    case CellShape::Triangle: return trixel::cellsTouchingRect(world);
    case CellShape::Hexagon: return hex::cellsTouchingRect(world);
    default: {
      const int x1 = int(std::floor(world.x)), y1 = int(std::floor(world.y));
      const int x2 = int(std::ceil(world.x2())), y2 = int(std::ceil(world.y2()));
      return gfx::Rect(x1, y1, x2 - x1, y2 - y1);
    }
  }
}

int lattice_neighbours(const Lattice& lattice, const gfx::Point& cell, gfx::Point out[6])
{
  if (lattice.isVertical()) {
    const int n = lattice_neighbours(lattice.horizontal(), swap_xy(cell), out);
    for (int k=0; k<n; ++k)
      out[k] = swap_xy(out[k]);
    return n;
  }
  switch (lattice.shape) {
    case CellShape::Triangle: trixel::cellNeighbours(cell, out); return 3;
    case CellShape::Hexagon: hex::cellNeighbours(cell, out); return 6;
    default:
      out[0] = gfx::Point(cell.x-1, cell.y); out[1] = gfx::Point(cell.x+1, cell.y);
      out[2] = gfx::Point(cell.x, cell.y-1); out[3] = gfx::Point(cell.x, cell.y+1);
      return 4;
  }
}

std::vector<gfx::Point> lattice_line_cells(const Lattice& lattice,
                                           const gfx::Point& a, const gfx::Point& b)
{
  std::vector<gfx::Point> out;
  if (lattice.isVertical()) {
    out = lattice_line_cells(lattice.horizontal(), swap_xy(a), swap_xy(b));
    for (auto& p : out)
      p = swap_xy(p);
    return out;
  }
  switch (lattice.shape) {
    case CellShape::Triangle: return trixel::lineCells(a, b);
    case CellShape::Hexagon: return hex::lineCells(a, b);
    default:
      out.push_back(a);
      if (b != a)
        out.push_back(b);
      return out;
  }
}

gfx::Point lattice_hex_of_trixel(const Lattice& lattice, const gfx::Point& t)
{
  if (lattice.isVertical())
    return swap_xy(hex::hexOfTrixel(swap_xy(t)));
  return hex::hexOfTrixel(t);
}

std::vector<gfx::Point> cell_outline(const Lattice& lattice, const gfx::Point& cell)
{
  std::vector<gfx::Point> out;
  if (lattice.isVertical()) {
    // The swap is a mirror, so reverse the order to stay clockwise.
    out = cell_outline(lattice.horizontal(), swap_xy(cell));
    std::reverse(out.begin(), out.end());
    for (auto& v : out)
      v = swap_xy(v);
    return out;
  }
  switch (lattice.shape) {
    case CellShape::Triangle: {
      gfx::Point v[3];
      trixel::cellVertices(cell, v);
      out.assign(v, v+3);
      break;
    }
    case CellShape::Hexagon: {
      gfx::Point v[6];
      hex::cellVertices(cell, v);
      out.assign(v, v+6);
      break;
    }
    default:
      break;
  }
  return out;
}

std::vector<LatticeEdge> region_outline(const Lattice& lattice, const gfx::Rect& bounds,
                                        const std::function<bool(int, int)>& selected)
{
  std::vector<LatticeEdge> edges;
  if (lattice.isSquare())
    return edges;

  if (lattice.isVertical()) {
    edges = region_outline(lattice.horizontal(), swap_xy(bounds),
                           [&selected](int x, int y) { return selected(y, x); });
    for (auto& e : edges)
      e = LatticeEdge(swap_xy(e.second), swap_xy(e.first));
    return edges;
  }

  auto isSelected = [&](const gfx::Point& c) {
    return bounds.contains(c) && selected(c.x, c.y);
  };

  for (int y=bounds.y; y<bounds.y2(); ++y)
    for (int x=bounds.x; x<bounds.x2(); ++x) {
      const gfx::Point cell(x, y);
      if (!selected(x, y))
        continue;
      const std::vector<gfx::Point> v = cell_outline(lattice, cell);

      // The neighbours, found by their shared edge.
      gfx::Point n[6];
      const int count = lattice_neighbours(lattice, cell, n);

      for (size_t k=0; k<v.size(); ++k) {
        const gfx::Point a = v[k], b = v[(k+1) % v.size()];
        bool inside = false;
        for (int m=0; m<count && !inside; ++m) {
          const std::vector<gfx::Point> nv = cell_outline(lattice, n[m]);
          const bool hasA = std::find(nv.begin(), nv.end(), a) != nv.end();
          const bool hasB = std::find(nv.begin(), nv.end(), b) != nv.end();
          if (hasA && hasB)
            inside = isSelected(n[m]);
        }
        if (!inside)
          edges.push_back(LatticeEdge(a, b));
      }
    }
  return edges;
}

bool is_lattice_translation(const Lattice& lattice, const gfx::Point& d)
{
  if (lattice.isVertical())
    return is_lattice_translation(lattice.horizontal(), swap_xy(d));
  switch (lattice.shape) {
    case CellShape::Triangle: return ((d.x + d.y) & 1) == 0;
    case CellShape::Hexagon: return (d.x & 1) == 0;
    default: return true;
  }
}

gfx::Point lattice_translation(const Lattice& lattice, const gfx::Point& d)
{
  if (lattice.isVertical())
    return swap_xy(lattice_translation(lattice.horizontal(), swap_xy(d)));
  if (is_lattice_translation(lattice, d))
    return d;
  return gfx::Point(d.x > 0 ? d.x - 1: d.x < 0 ? d.x + 1: 1, d.y);
}

gfx::Rect lattice_aligned_rect(const Lattice& lattice, const gfx::Rect& rect)
{
  if (lattice.isVertical())
    return swap_xy(lattice_aligned_rect(lattice.horizontal(), swap_xy(rect)));
  if (is_lattice_translation(lattice, rect.origin()))
    return rect;
  return gfx::Rect(rect.x - 1, rect.y, rect.w + 1, rect.h);
}

} // namespace doc
