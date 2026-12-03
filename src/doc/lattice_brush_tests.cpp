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
#include "doc/lattice_brush.h"

#include <set>

using namespace doc;
using gfx::Point;

namespace {

std::set<std::pair<int,int>> asSet(const std::vector<Point>& v)
{
  std::set<std::pair<int,int>> s;
  for (auto& p : v) s.insert({p.x, p.y});
  return s;
}

bool connected(CellShape shape, const std::vector<Point>& cells)
{
  auto s = asSet(cells);
  std::set<std::pair<int,int>> seen{{cells[0].x, cells[0].y}};
  std::vector<Point> stack{cells[0]};
  while (!stack.empty()) {
    Point c = stack.back(); stack.pop_back();
    for (auto& d : cells) {
      if (seen.count({d.x, d.y})) continue;
      bool edge = (shape == CellShape::Hexagon ? hex::sharesEdge(c, d): trixel::sharesEdge(c, d));
      if (edge) { seen.insert({d.x, d.y}); stack.push_back(d); }
    }
  }
  return seen.size() == s.size();
}

} // anonymous namespace

TEST(LatticeBrush, SizeOneIsTheCell)
{
  for (CellShape shape : { CellShape::Triangle, CellShape::Hexagon })
    for (auto kind : { LatticeBrushShape::Round, LatticeBrushShape::Triangle })
      EXPECT_EQ(std::vector<Point>{Point(3, -2)}, lattice_brush_cells(shape, kind, 1, Point(3, -2)));
}

TEST(LatticeBrush, TriangleHasSizeSquaredCellsAndOneOrientationOfTip)
{
  for (Point c : { Point(4, 2), Point(5, 2) })      // up and down tips
    for (int n=1; n<=6; ++n) {
      auto cells = lattice_brush_cells(CellShape::Triangle, LatticeBrushShape::Triangle, n, c);
      EXPECT_EQ(size_t(n*n), asSet(cells).size());
      EXPECT_TRUE(connected(CellShape::Triangle, cells));
      // A big triangle has n(n+1)/2 cells pointing like the tip.
      int same = 0;
      for (auto& p : cells) same += (trixel::isUp(p.x, p.y) == trixel::isUp(c.x, c.y));
      EXPECT_EQ(n*(n+1)/2, same);
    }
}

TEST(LatticeBrush, RoundIsConnectedAndThreeFoldSymmetric)
{
  EXPECT_EQ(4u, lattice_brush_cells(CellShape::Triangle, LatticeBrushShape::Round, 2, Point(0, 0)).size());
  for (int n=2; n<=7; ++n) {
    for (Point c : { Point(0, 0), Point(1, 0) }) {
      auto cells = lattice_brush_cells(CellShape::Triangle, LatticeBrushShape::Round, n, c);
      EXPECT_TRUE(connected(CellShape::Triangle, cells));
      // Closed under 120-degree rotation about the centre cell centroid:
      // the centroid distance is kept, so the cell count per orientation
      // class must match the counts in each third. Check with geometry.
      auto s = asSet(cells);
      gfx::PointF c0 = trixel::cellCentroid(c);
      for (auto& p : cells) {
        gfx::PointF q = trixel::cellCentroid(p);
        double dx = q.x - c0.x, dy = q.y - c0.y;
        double a = 2*M_PI/3;
        gfx::PointF r(c0.x + dx*std::cos(a) - dy*std::sin(a), c0.y + dx*std::sin(a) + dy*std::cos(a));
        Point rc = trixel::cellAt(gfx::PointF(r.x + 1e-7, r.y + 1e-7));
        EXPECT_TRUE(s.count({rc.x, rc.y})) << "size " << n;
      }
    }
  }
}

TEST(LatticeBrush, HexelBrushIsAHexagon)
{
  for (int n=1; n<=5; ++n) {
    const int r = n - 1;
    for (Point c : { Point(4, 3), Point(5, 3) }) {
      auto cells = lattice_brush_cells(CellShape::Hexagon, LatticeBrushShape::Round, n, c);
      EXPECT_EQ(size_t(3*r*(r+1) + 1), asSet(cells).size());
      EXPECT_TRUE(connected(CellShape::Hexagon, cells));
    }
  }
}

int main(int argc, char** argv)
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
