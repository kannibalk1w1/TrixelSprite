// TriSprite Document Library
// Copyright (c) 2026 TriSprite contributors
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <gtest/gtest.h>

#include "doc/trixel_geometry.h"

#include <cmath>
#include <random>
#include <set>
#include <utility>

using namespace doc;
using namespace doc::trixel;
using gfx::Point;
using gfx::PointF;

namespace {

// Sign of the cross product (b-a) x (p-a) in world space.
double edgeSide(const PointF& a, const PointF& b, const PointF& p)
{
  return (b.x-a.x)*(p.y-a.y) - (b.y-a.y)*(p.x-a.x);
}

// Geometric point-in-triangle test, independent of cellAt().
bool insideCell(const Point& cell, const PointF& p, double eps = 1e-9)
{
  Point v[3];
  cellVertices(cell, v);
  PointF a = vertexToWorld(v[0]);
  PointF b = vertexToWorld(v[1]);
  PointF c = vertexToWorld(v[2]);
  double d1 = edgeSide(a, b, p);
  double d2 = edgeSide(b, c, p);
  double d3 = edgeSide(c, a, p);
  // Clockwise on screen (Y down) gives positive cross products.
  return d1 >= -eps && d2 >= -eps && d3 >= -eps;
}

double dist(const PointF& a, const PointF& b)
{
  return std::hypot(a.x-b.x, a.y-b.y);
}

} // anonymous namespace

TEST(TrixelGeometry, OrientationAlternates)
{
  EXPECT_TRUE(isUp(0, 0));
  EXPECT_FALSE(isUp(1, 0));
  EXPECT_FALSE(isUp(0, 1));
  EXPECT_TRUE(isUp(1, 1));
  for (int y=-7; y<=7; ++y) {
    for (int x=-7; x<=7; ++x) {
      EXPECT_NE(isUp(x, y), isUp(x+1, y)) << x << "," << y;
      EXPECT_NE(isUp(x, y), isUp(x, y+1)) << x << "," << y;
    }
  }
  // Negative coordinates keep the same parity rule.
  EXPECT_TRUE(isUp(-1, -1));
  EXPECT_FALSE(isUp(-1, 0));
  EXPECT_TRUE(isUp(-2, 0));
}

TEST(TrixelGeometry, VerticesAreIntegerLatticePointsAndEquilateral)
{
  for (int y=-5; y<=5; ++y) {
    for (int x=-5; x<=5; ++x) {
      Point v[3];
      cellVertices(Point(x, y), v);
      for (auto& p : v)
        EXPECT_EQ(1, std::abs(p.x + p.y) % 2) << "vertex parity";

      PointF a = vertexToWorld(v[0]);
      PointF b = vertexToWorld(v[1]);
      PointF c = vertexToWorld(v[2]);
      EXPECT_NEAR(2.0, dist(a, b), 1e-12);
      EXPECT_NEAR(2.0, dist(b, c), 1e-12);
      EXPECT_NEAR(2.0, dist(c, a), 1e-12);
      // Clockwise on screen.
      EXPECT_GT(edgeSide(a, b, c), 0.0);
    }
  }
}

TEST(TrixelGeometry, CentroidMapsBackToCell)
{
  for (int y=-20; y<=20; ++y) {
    for (int x=-20; x<=20; ++x) {
      Point c(x, y);
      EXPECT_EQ(c, cellAt(cellCentroid(c))) << x << "," << y;
      EXPECT_TRUE(insideCell(c, cellCentroid(c)));
    }
  }
}

TEST(TrixelGeometry, CellAtAgreesWithGeometricContainment)
{
  std::mt19937 rng(1234);
  std::uniform_real_distribution<double> ux(-40.0, 40.0);
  std::uniform_real_distribution<double> uy(-40.0, 40.0);
  for (int i=0; i<200000; ++i) {
    PointF p(ux(rng), uy(rng));
    Point c = cellAt(p);
    ASSERT_TRUE(insideCell(c, p, 1e-9))
      << "point " << p.x << "," << p.y << " -> " << c.x << "," << c.y;
  }
}

TEST(TrixelGeometry, PointsOnSharedEdgesHaveOneOwner)
{
  // Midpoint of the edge between (0,0) up and (1,0) down: owned by the right cell.
  Point v[3];
  cellVertices(Point(0, 0), v);
  PointF mid((vertexToWorld(v[0]).x + vertexToWorld(v[1]).x)/2,
             (vertexToWorld(v[0]).y + vertexToWorld(v[1]).y)/2);
  EXPECT_EQ(Point(1, 0), cellAt(mid));

  // Row boundary belongs to the lower row.
  EXPECT_EQ(1, cellAt(PointF(1.0, kRowHeight)).y);
  EXPECT_EQ(0, cellAt(PointF(1.0, kRowHeight - 1e-9)).y);
}

TEST(TrixelGeometry, NeighboursShareExactlyOneEdge)
{
  for (int y=-6; y<=6; ++y) {
    for (int x=-6; x<=6; ++x) {
      Point c(x, y);
      Point n[3];
      cellNeighbours(c, n);

      Point vc[3];
      cellVertices(c, vc);
      std::set<std::pair<int,int>> cs;
      for (auto& p : vc) cs.insert({p.x, p.y});

      for (auto& nb : n) {
        // Symmetric relation.
        EXPECT_TRUE(sharesEdge(nb, c));
        // Opposite orientation.
        EXPECT_NE(isUp(c.x, c.y), isUp(nb.x, nb.y));
        // Exactly two shared vertices: one shared edge.
        Point vn[3];
        cellVertices(nb, vn);
        int shared = 0;
        for (auto& p : vn)
          shared += cs.count({p.x, p.y});
        EXPECT_EQ(2, shared) << x << "," << y << " vs " << nb.x << "," << nb.y;
      }
      EXPECT_FALSE(sharesEdge(c, c));
      EXPECT_FALSE(sharesEdge(c, Point(x+2, y)));
    }
  }
}

TEST(TrixelGeometry, VertexOnlyContactIsNotEdgeContact)
{
  // (0,0) is up; (0,-1) is down and touches only at the apex.
  EXPECT_FALSE(sharesEdge(Point(0, 0), Point(0, -1)));
  EXPECT_TRUE(sharesEdge(Point(0, 0), Point(0, 1)));
  EXPECT_FALSE(sharesEdge(Point(0, 0), Point(1, 1)));
}

TEST(TrixelGeometry, CanvasSize)
{
  EXPECT_EQ(gfx::SizeF(0, 0), canvasSize(0, 4));
  gfx::SizeF s = canvasSize(5, 3);
  EXPECT_DOUBLE_EQ(6.0, s.w);
  EXPECT_DOUBLE_EQ(3*kRowHeight, s.h);

  // All cells of an odd and an even canvas fit inside the canvas size.
  for (int w : {1, 2, 7, 8}) {
    for (int h : {1, 2, 5, 6}) {
      gfx::SizeF sz = canvasSize(w, h);
      for (int y=0; y<h; ++y)
        for (int x=0; x<w; ++x) {
          gfx::RectF b = cellBounds(Point(x, y));
          EXPECT_GE(b.x, 0.0);
          EXPECT_LE(b.x + b.w, sz.w + 1e-12);
          EXPECT_LE(b.y + b.h, sz.h + 1e-9);
        }
    }
  }
}

TEST(TrixelGeometry, CellsTouchingRectCoversEveryHit)
{
  std::mt19937 rng(99);
  std::uniform_real_distribution<double> u(-10.0, 10.0);
  for (int i=0; i<500; ++i) {
    gfx::RectF r(u(rng), u(rng), std::abs(u(rng)), std::abs(u(rng)));
    gfx::Rect cells = cellsTouchingRect(r);
    for (int s=0; s<49; ++s) {
      PointF p(r.x + r.w * (s % 7) / 6.0, r.y + r.h * double(s / 7) / 6.0);
      Point c = cellAt(p);
      EXPECT_TRUE(cells.contains(c)) << c.x << "," << c.y;
    }
  }
}

int main(int argc, char** argv)
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
