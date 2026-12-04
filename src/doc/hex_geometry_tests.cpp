// TriSprite Document Library
// Copyright (c) 2026 TriSprite contributors
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <gtest/gtest.h>

#include "doc/hex_geometry.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <random>
#include <set>

using namespace doc;
using gfx::Point;
using gfx::PointF;

namespace {

// Independent point-in-convex-polygon test (clockwise on screen).
bool insideHex(const Point& cell, const PointF& p, double eps = 1e-9)
{
  Point v[6];
  hex::cellVertices(cell, v);
  for (int k=0; k<6; ++k) {
    PointF a = trixel::vertexToWorld(v[k]);
    PointF b = trixel::vertexToWorld(v[(k+1)%6]);
    double side = (b.x-a.x)*(p.y-a.y) - (b.y-a.y)*(p.x-a.x);
    if (side < -eps)
      return false;
  }
  return true;
}

} // anonymous namespace

TEST(HexGeometry, CentresAreLatticeVertices)
{
  for (int r=-6; r<=6; ++r)
    for (int q=-6; q<=6; ++q) {
      Point v = hex::centerVertex(Point(q, r));
      EXPECT_EQ(1, std::abs(v.x + v.y) % 2) << q << "," << r;
    }
}

TEST(HexGeometry, HexagonsAreSixTrixelsAndTileThePlane)
{
  // Every trixel in a window belongs to exactly one hex, and that hex
  // lists it among its 6 trixels.
  std::map<std::pair<int,int>, int> perHex;
  for (int y=-15; y<=15; ++y)
    for (int x=-15; x<=15; ++x) {
      Point h = hex::hexOfTrixel(Point(x, y));
      Point t[6];
      hex::trixelsOfHex(h, t);
      int found = 0;
      for (auto& p : t) found += (p == Point(x, y));
      ASSERT_EQ(1, found) << "trixel " << x << "," << y;
      ++perHex[{h.x, h.y}];
    }
  // The 6 trixels of a hex surround its centre vertex.
  for (int r=-3; r<=3; ++r)
    for (int q=-3; q<=3; ++q) {
      Point t[6];
      hex::trixelsOfHex(Point(q, r), t);
      Point c = hex::centerVertex(Point(q, r));
      for (auto& p : t) {
        Point v[3];
        trixel::cellVertices(p, v);
        EXPECT_TRUE(v[0] == c || v[1] == c || v[2] == c);
        EXPECT_EQ(Point(q, r), hex::hexOfTrixel(p));
      }
    }
}

TEST(HexGeometry, CellAtAgreesWithGeometricContainment)
{
  std::mt19937 rng(42);
  std::uniform_real_distribution<double> u(-50.0, 50.0);
  for (int i=0; i<200000; ++i) {
    PointF p(u(rng), u(rng));
    Point c = hex::cellAt(p);
    ASSERT_TRUE(insideHex(c, p)) << p.x << "," << p.y << " -> " << c.x << "," << c.y;
  }
}

TEST(HexGeometry, CentreMapsBackToCell)
{
  for (int r=-10; r<=10; ++r)
    for (int q=-10; q<=10; ++q) {
      // A point just inside the centre (the centre itself is a vertex
      // shared by 6 trixels of the same hex).
      PointF c = hex::cellCenter(Point(q, r));
      EXPECT_EQ(Point(q, r), hex::cellAt(PointF(c.x + 0.01, c.y + 0.01)));
      EXPECT_EQ(Point(q, r), hex::cellAt(PointF(c.x - 0.3, c.y - 0.2)));
    }
}

TEST(HexGeometry, NeighboursShareOneEdge)
{
  for (int r=-5; r<=5; ++r)
    for (int q=-5; q<=5; ++q) {
      Point c(q, r), n[6];
      hex::cellNeighbours(c, n);
      Point vc[6];
      hex::cellVertices(c, vc);
      std::set<std::pair<int,int>> cs;
      for (auto& p : vc) cs.insert({p.x, p.y});
      std::set<std::pair<int,int>> distinct;
      for (auto& nb : n) {
        distinct.insert({nb.x, nb.y});
        EXPECT_TRUE(hex::sharesEdge(c, nb));
        Point vn[6];
        hex::cellVertices(nb, vn);
        int shared = 0;
        for (auto& p : vn) shared += cs.count({p.x, p.y});
        EXPECT_EQ(2, shared) << q << "," << r << " vs " << nb.x << "," << nb.y;
      }
      EXPECT_EQ(6u, distinct.size());
      EXPECT_FALSE(hex::sharesEdge(c, c));
    }
}

TEST(HexGeometry, CanvasHoldsAllCells)
{
  for (int w : {1, 2, 5, 6})
    for (int h : {1, 3, 4}) {
      gfx::SizeF sz = hex::canvasSize(w, h);
      double maxX = 0, maxY = 0;
      for (int r=0; r<h; ++r)
        for (int q=0; q<w; ++q) {
          gfx::RectF b = hex::cellBounds(Point(q, r));
          EXPECT_GE(b.x, -1e-9);
          EXPECT_GE(b.y, -1e-9);
          maxX = std::max(maxX, b.x + b.w);
          maxY = std::max(maxY, b.y + b.h);
        }
      EXPECT_NEAR(sz.w, maxX, 1e-9);
      EXPECT_NEAR(sz.h, maxY, 1e-9);
    }
}

TEST(HexGeometry, LineCellsAreEdgeConnected)
{
  std::mt19937 rng(5);
  std::uniform_int_distribution<int> u(-25, 25);
  for (int i=0; i<20000; ++i) {
    Point a(u(rng), u(rng)), b(u(rng), u(rng));
    auto line = hex::lineCells(a, b);
    ASSERT_EQ(a, line.front());
    ASSERT_EQ(b, line.back());
    for (size_t k=1; k<line.size(); ++k)
      ASSERT_TRUE(hex::sharesEdge(line[k-1], line[k])) << a.x << "," << a.y << " -> " << b.x << "," << b.y;
  }
  EXPECT_EQ(1u, hex::lineCells(Point(2, 3), Point(2, 3)).size());
}

TEST(HexGeometry, CellsTouchingRectCoversEveryHit)
{
  std::mt19937 rng(3);
  std::uniform_real_distribution<double> u(-20.0, 20.0);
  for (int i=0; i<500; ++i) {
    gfx::RectF r(u(rng), u(rng), std::abs(u(rng)), std::abs(u(rng)));
    gfx::Rect cells = hex::cellsTouchingRect(r);
    for (int s=0; s<49; ++s) {
      PointF p(r.x + r.w * (s % 7) / 6.0, r.y + r.h * double(s / 7) / 6.0);
      EXPECT_TRUE(cells.contains(hex::cellAt(p)));
    }
  }
}

TEST(HexGeometry, Outline)
{
  EXPECT_EQ(3u, cell_outline(CellShape::Triangle, Point(0, 0)).size());
  EXPECT_EQ(6u, cell_outline(CellShape::Hexagon, Point(0, 0)).size());
  EXPECT_TRUE(cell_outline(CellShape::Square, Point(0, 0)).empty());
}

TEST(LatticeTranslation, KeepsEveryCellShape)
{
  for (int dy=-5; dy<=5; ++dy)
    for (int dx=-5; dx<=5; ++dx) {
      Point d(dx, dy);
      // Trixels: a valid move keeps every triangle's orientation and
      // moves all vertices by one fixed lattice vector.
      Point t = lattice_translation(CellShape::Triangle, d);
      EXPECT_TRUE(is_lattice_translation(CellShape::Triangle, t));
      EXPECT_LE(std::abs(t.x - d.x), 1);
      EXPECT_EQ(d.y, t.y);
      for (int y=-3; y<=3; ++y)
        for (int x=-3; x<=3; ++x)
          EXPECT_EQ(trixel::isUp(x, y), trixel::isUp(x + t.x, y + t.y));

      // Hexels: a valid move shifts every centre by the same world vector.
      Point h = lattice_translation(CellShape::Hexagon, d);
      EXPECT_TRUE(is_lattice_translation(CellShape::Hexagon, h));
      Point v0 = hex::centerVertex(Point(0, 0));
      Point v1 = hex::centerVertex(h);
      for (int r=-3; r<=3; ++r)
        for (int q=-3; q<=3; ++q) {
          Point a = hex::centerVertex(Point(q, r));
          Point b = hex::centerVertex(Point(q, r) + h);
          EXPECT_EQ(v1 - v0, b - a) << q << "," << r;
        }

      EXPECT_EQ(d, lattice_translation(CellShape::Square, d));
    }
  // Odd moves really do break the lattice (the rule is not too strict).
  EXPECT_NE(trixel::isUp(0, 0), trixel::isUp(1, 0));
  EXPECT_NE(hex::centerVertex(Point(1, 0)) - hex::centerVertex(Point(0, 0)),
            hex::centerVertex(Point(2, 0)) - hex::centerVertex(Point(1, 0)));
}

TEST(LatticeTranslation, AlignedRect)
{
  EXPECT_EQ(gfx::Rect(2, 2, 5, 4), lattice_aligned_rect(CellShape::Triangle, gfx::Rect(2, 2, 5, 4)));
  EXPECT_EQ(gfx::Rect(0, 2, 6, 4), lattice_aligned_rect(CellShape::Triangle, gfx::Rect(1, 2, 5, 4)));
  EXPECT_EQ(gfx::Rect(3, 1, 4, 4), lattice_aligned_rect(CellShape::Triangle, gfx::Rect(3, 1, 4, 4)));
  EXPECT_EQ(gfx::Rect(2, 7, 4, 3), lattice_aligned_rect(CellShape::Hexagon, gfx::Rect(3, 7, 3, 3)));
  EXPECT_EQ(gfx::Rect(3, 7, 3, 3), lattice_aligned_rect(CellShape::Square, gfx::Rect(3, 7, 3, 3)));
}

TEST(RegionOutline, CountsBoundaryEdges)
{
  auto only = [](std::set<std::pair<int,int>> cells) {
    return [cells](int x, int y) { return cells.count({x, y}) > 0; };
  };
  const gfx::Rect all(-10, -10, 30, 30);
  // Single cells.
  EXPECT_EQ(3u, region_outline(CellShape::Triangle, all, only({{0, 0}})).size());
  EXPECT_EQ(6u, region_outline(CellShape::Hexagon, all, only({{0, 0}})).size());
  // Two edge neighbours share one edge: 3 + 3 - 2.
  EXPECT_EQ(4u, region_outline(CellShape::Triangle, all, only({{0, 0}, {1, 0}})).size());
  // Vertex-only contact shares no edge.
  EXPECT_EQ(6u, region_outline(CellShape::Triangle, all, only({{1, 0}, {1, 1}})).size());
  // The 6 trixels of a hexel have the hexel's 6 edges as outline.
  Point t[6];
  hex::trixelsOfHex(Point(1, 1), t);
  std::set<std::pair<int,int>> hexCells;
  for (auto& p : t) hexCells.insert({p.x, p.y});
  auto outline = region_outline(CellShape::Triangle, all, only(hexCells));
  EXPECT_EQ(6u, outline.size());
  Point hv[6];
  hex::cellVertices(Point(1, 1), hv);
  for (auto& e : outline) {
    bool a = false, b = false;
    for (auto& v : hv) { a |= (v == e.first); b |= (v == e.second); }
    EXPECT_TRUE(a && b);
  }
  // Two neighbouring hexels: 6 + 6 - 2.
  EXPECT_EQ(10u, region_outline(CellShape::Hexagon, all, only({{0, 0}, {1, 0}})).size());
  // A region clipped by bounds: cells outside bounds count as unselected.
  EXPECT_EQ(3u, region_outline(CellShape::Triangle, gfx::Rect(0, 0, 1, 1),
                               [](int, int) { return true; }).size());
}

int main(int argc, char** argv)
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}

TEST(VerticalLattice, CellsMatchTheirOutlines)
{
  // Checks the vertical lattice from its outlines only: each outline is
  // clockwise on screen, its centre maps back to the cell, and each
  // neighbour shares exactly one edge (two vertices).
  for (CellShape shape : { CellShape::Triangle, CellShape::Hexagon }) {
    for (auto o : { LatticeOrientation::Horizontal, LatticeOrientation::Vertical }) {
      const Lattice lattice(shape, o);
      for (int y=-5; y<=5; ++y)
        for (int x=-5; x<=5; ++x) {
          const Point cell(x, y);
          const auto v = cell_outline(lattice, cell);
          ASSERT_EQ(shape == CellShape::Triangle ? 3u: 6u, v.size());
          double area2 = 0, cx = 0, cy = 0;
          for (size_t k=0; k<v.size(); ++k) {
            const PointF a = lattice_vertex_to_world(lattice, v[k]);
            const PointF b = lattice_vertex_to_world(lattice, v[(k+1) % v.size()]);
            area2 += a.x*b.y - b.x*a.y;
            cx += a.x / v.size();
            cy += a.y / v.size();
          }
          EXPECT_GT(area2, 0);      // clockwise with Y down
          const PointF c = lattice_cell_center(lattice, cell);
          EXPECT_NEAR(cx, c.x, 1e-9);
          EXPECT_NEAR(cy, c.y, 1e-9);
          EXPECT_EQ(cell, lattice_cell_at(lattice, c));

          Point n[6];
          const int count = lattice_neighbours(lattice, cell, n);
          for (int m=0; m<count; ++m) {
            const auto nv = cell_outline(lattice, n[m]);
            int shared = 0;
            for (auto& p : v)
              shared += int(std::find(nv.begin(), nv.end(), p) != nv.end());
            EXPECT_EQ(2, shared);
          }
        }
    }
  }
}

TEST(VerticalLattice, LeftAndRightCanvasEdgesAreStraight)
{
  // Just inside the left (right) canvas edge, every height is in the
  // first (last) cell column. The horizontal lattice has zigzag sides.
  const Lattice vertical(CellShape::Triangle, LatticeOrientation::Vertical);
  const int w = 5, h = 8;
  const gfx::SizeF size = lattice_canvas_size(vertical, w, h);
  EXPECT_NEAR(w * trixel::kRowHeight, size.w, 1e-9);
  EXPECT_NEAR(h + 1, size.h, 1e-9);
  for (double y=1.01; y<size.h-1; y+=0.05) {
    const Point left = lattice_cell_at(vertical, PointF(1e-6, y));
    const Point right = lattice_cell_at(vertical, PointF(size.w - 1e-6, y));
    EXPECT_EQ(0, left.x);
    EXPECT_EQ(w-1, right.x);
    EXPECT_TRUE(left.y >= 0 && left.y < h && right.y >= 0 && right.y < h) << y;
  }
  int zigzag = 0;
  const Lattice horizontal(CellShape::Triangle);
  for (double y=0.01; y<4; y+=0.05)
    zigzag += int(lattice_cell_at(horizontal, PointF(0.2, y)).x != 0);
  EXPECT_GT(zigzag, 0);
}

TEST(VerticalLattice, TranslationsAndAlignedRects)
{
  const Lattice tri(CellShape::Triangle, LatticeOrientation::Vertical);
  const Lattice hexel(CellShape::Hexagon, LatticeOrientation::Vertical);
  EXPECT_TRUE(is_lattice_translation(hexel, Point(1, 2)));
  EXPECT_FALSE(is_lattice_translation(hexel, Point(2, 1)));
  EXPECT_EQ(Point(3, 2), lattice_translation(hexel, Point(3, 3)));
  EXPECT_EQ(Point(2, 2), lattice_translation(tri, Point(2, 3)));
  EXPECT_EQ(gfx::Rect(2, 0, 4, 6), lattice_aligned_rect(tri, gfx::Rect(2, 1, 4, 5)));
  EXPECT_EQ(gfx::Rect(7, 2, 3, 4), lattice_aligned_rect(hexel, gfx::Rect(7, 3, 3, 3)));
  // A lattice translation keeps every neighbour offset.
  for (const Lattice& l : { tri, hexel })
    for (Point d : { Point(2, 0), Point(1, 1), Point(-3, 2), Point(0, -2) }) {
      if (!is_lattice_translation(l, d))
        continue;
      Point a[6], b[6];
      const int n = lattice_neighbours(l, Point(1, 1), a);
      lattice_neighbours(l, Point(1, 1) + d, b);
      for (int k=0; k<n; ++k)
        EXPECT_EQ(a[k] + d, b[k]);
    }
}
