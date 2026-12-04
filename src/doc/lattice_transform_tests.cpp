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
#include "doc/image_impl.h"
#include "doc/lattice_transform.h"
#include "doc/primitives.h"

#include <cmath>
#include <map>
#include <memory>
#include <set>

using namespace doc;
using gfx::Point;
using gfx::PointF;

namespace {

// The same transform done with floating point rotation in world space.
PointF worldTransform(const LatticeTransform& t, PointF p)
{
  PointF c = trixel::vertexToWorld(t.center);
  double x = p.x - c.x, y = p.y - c.y;
  if (t.mirror) x = -x;
  const double a = t.rotation * M_PI / 3.0;   // clockwise on screen (Y down)
  const double rx = x*std::cos(a) - y*std::sin(a);
  const double ry = x*std::sin(a) + y*std::cos(a);
  return PointF(c.x + rx, c.y + ry);
}

std::vector<LatticeTransform> allTransforms(Point center)
{
  std::vector<LatticeTransform> list;
  for (int m=0; m<2; ++m)
    for (int r=0; r<6; ++r) {
      LatticeTransform t;
      t.rotation = r; t.mirror = (m == 1); t.center = center;
      list.push_back(t);
    }
  return list;
}

} // anonymous namespace

TEST(LatticeTransform, VerticesMatchWorldRotation)
{
  for (Point center : { Point(1, 0), Point(4, 3), Point(-3, -2) })
    for (auto& t : allTransforms(center))
      for (int j=-4; j<=4; ++j)
        for (int i=-5; i<=5; ++i) {
          if (((i + j) & 1) == 0) continue;
          Point v = transform_vertex(t, Point(i, j));
          EXPECT_EQ(1, std::abs(v.x + v.y) % 2);
          PointF expected = worldTransform(t, trixel::vertexToWorld(Point(i, j)));
          PointF actual = trixel::vertexToWorld(v);
          ASSERT_NEAR(expected.x, actual.x, 1e-9);
          ASSERT_NEAR(expected.y, actual.y, 1e-9);
        }
}

TEST(LatticeTransform, TrixelCellsMapToTheRotatedTriangle)
{
  for (auto& t : allTransforms(Point(3, 2))) {
    ASSERT_TRUE(is_valid_transform(CellShape::Triangle, t));
    std::set<std::pair<int,int>> image;
    for (int y=-6; y<=6; ++y)
      for (int x=-6; x<=6; ++x) {
        Point c = transform_cell(CellShape::Triangle, t, Point(x, y));
        image.insert({c.x, c.y});
        // The new cell's centroid is the moved centroid.
        PointF expected = worldTransform(t, trixel::cellCentroid(Point(x, y)));
        PointF actual = trixel::cellCentroid(c);
        ASSERT_NEAR(expected.x, actual.x, 1e-9);
        ASSERT_NEAR(expected.y, actual.y, 1e-9);
      }
    EXPECT_EQ(13u*13u, image.size());   // one-to-one
  }
}

TEST(LatticeTransform, HexelCellsMapToTheRotatedHexagon)
{
  const Point center = hex::centerVertex(Point(2, 1));
  for (auto& t : allTransforms(center)) {
    ASSERT_TRUE(is_valid_transform(CellShape::Hexagon, t));
    for (int r=-4; r<=4; ++r)
      for (int q=-4; q<=4; ++q) {
        Point c = transform_cell(CellShape::Hexagon, t, Point(q, r));
        PointF expected = worldTransform(t, hex::cellCenter(Point(q, r)));
        PointF actual = hex::cellCenter(c);
        ASSERT_NEAR(expected.x, actual.x, 1e-9);
        ASSERT_NEAR(expected.y, actual.y, 1e-9);
      }
  }
  // A vertex that is not a hexel centre is rejected.
  LatticeTransform bad; bad.center = Point(1, 0);
  EXPECT_FALSE(is_valid_transform(CellShape::Hexagon, bad));
  EXPECT_TRUE(is_valid_transform(CellShape::Triangle, bad));
  bad.center = Point(2, 2);   // i+j even: not a vertex
  EXPECT_FALSE(is_valid_transform(CellShape::Triangle, bad));
}

TEST(LatticeTransform, VerticalLatticeUsesScreenDirections)
{
  // Rotations stay clockwise and mirrors stay left-right on screen.
  for (CellShape shape : { CellShape::Triangle, CellShape::Hexagon }) {
    const Lattice lattice(shape, LatticeOrientation::Vertical);
    const Point center = (shape == CellShape::Hexagon ? swap_xy(hex::centerVertex(Point(1, 2))):
                                                        Point(2, 3));
    for (auto t : allTransforms(center)) {
      ASSERT_TRUE(is_valid_transform(lattice, t));
      const PointF c = lattice_vertex_to_world(lattice, t.center);
      for (int y=-4; y<=4; ++y)
        for (int x=-4; x<=4; ++x) {
          const PointF p = lattice_cell_center(lattice, Point(x, y));
          double dx = p.x - c.x, dy = p.y - c.y;
          if (t.mirror) dx = -dx;
          const double a = t.rotation * M_PI / 3.0;
          const PointF expected(c.x + dx*std::cos(a) - dy*std::sin(a),
                                c.y + dx*std::sin(a) + dy*std::cos(a));
          const PointF actual = lattice_cell_center(lattice, transform_cell(lattice, t, Point(x, y)));
          ASSERT_NEAR(expected.x, actual.x, 1e-9);
          ASSERT_NEAR(expected.y, actual.y, 1e-9);
        }
    }
  }
}

TEST(LatticeTransform, RepeatedTransformsAreExact)
{
  LatticeTransform r60; r60.rotation = 1; r60.center = Point(5, 2);
  for (int y=-5; y<=5; ++y)
    for (int x=-5; x<=5; ++x) {
      Point c(x, y), h(x, y);
      for (int k=0; k<600; ++k) {      // 100 full turns
        c = transform_cell(CellShape::Triangle, r60, c);
      }
      EXPECT_EQ(Point(x, y), c);
      // Mirror twice, and transform + inverse.
      for (auto& t : allTransforms(Point(5, 2))) {
        EXPECT_EQ(Point(x, y), transform_cell(CellShape::Triangle, inverse(t),
                                              transform_cell(CellShape::Triangle, t, Point(x, y))));
      }
      LatticeTransform tb = mirror_top_bottom(Point(5, 2));
      Point m = transform_cell(CellShape::Triangle, tb, Point(x, y));
      EXPECT_EQ(x, m.x);                // top-bottom mirror keeps columns
      EXPECT_EQ(Point(x, y), transform_cell(CellShape::Triangle, tb, m));
    }
}

TEST(LatticeTransform, CanvasMirrorsAreInPlaceWhenTheSizeAllows)
{
  // Trixels: left-right needs odd w, top-bottom needs even h.
  for (int w : {3, 5, 9})
    for (int h : {2, 3, 4}) {
      Point c = canvas_center(CellShape::Triangle, w, h, CanvasCenterFor::MirrorLeftRight);
      LatticeTransform t; t.mirror = true; t.center = c;
      for (int y=0; y<h; ++y)
        for (int x=0; x<w; ++x) {
          Point m = transform_cell(CellShape::Triangle, t, Point(x, y));
          EXPECT_TRUE(gfx::Rect(0, 0, w, h).contains(m)) << w << "x" << h;
        }
    }
  for (int w : {2, 3, 6})
    for (int h : {2, 4, 6}) {
      LatticeTransform t = mirror_top_bottom(
        canvas_center(CellShape::Triangle, w, h, CanvasCenterFor::MirrorTopBottom));
      for (int y=0; y<h; ++y)
        for (int x=0; x<w; ++x)
          EXPECT_TRUE(gfx::Rect(0, 0, w, h).contains(transform_cell(CellShape::Triangle, t, Point(x, y))));
    }
}

TEST(LatticeTransform, ImageRoundTrip)
{
  std::unique_ptr<Image> img(Image::create(IMAGE_RGB, 7, 4));
  for (int y=0; y<4; ++y)
    for (int x=0; x<7; ++x)
      put_pixel(img.get(), x, y, rgba(x*30, y*60, 90, 255));
  const Point origin(2, 1);
  for (CellShape shape : { CellShape::Triangle, CellShape::Hexagon }) {
    Point center = (shape == CellShape::Hexagon ? hex::centerVertex(Point(3, 2)): Point(4, 1));
    for (auto& t : allTransforms(center)) {
      Point o1, o2;
      ImageRef a = transform_cells_image(img.get(), origin, shape, t, 0, o1);
      ImageRef b = transform_cells_image(a.get(), o1, shape, inverse(t), 0, o2);
      // The inverse brings every cell back (the box may be larger).
      for (int y=0; y<4; ++y)
        for (int x=0; x<7; ++x) {
          Point p = Point(x, y) + origin - o2;
          ASSERT_TRUE(b->bounds().contains(p));
          ASSERT_EQ(get_pixel(img.get(), x, y), get_pixel(b.get(), p.x, p.y));
        }
    }
  }
}

TEST(LatticeTransform, ComposeMatchesApplyingTwice)
{
  const Point c(3, 2);
  for (auto& a : allTransforms(c))
    for (auto& b : allTransforms(c))
      for (int j=-3; j<=3; ++j)
        for (int i=-3; i<=4; ++i) {
          if (((i + j) & 1) == 0) continue;
          ASSERT_EQ(transform_vertex(a, transform_vertex(b, Point(i, j))),
                    transform_vertex(compose(a, b), Point(i, j)));
        }
}

TEST(LatticeTransform, SymmetryGroups)
{
  auto t = [](int r, bool m) { LatticeTransform x; x.rotation = r; x.mirror = m; return x; };
  EXPECT_EQ(1u, symmetry_group({}).size());
  EXPECT_EQ(2u, symmetry_group({ t(0, true) }).size());           // mirror
  EXPECT_EQ(2u, symmetry_group({ t(3, false) }).size());          // 180
  EXPECT_EQ(3u, symmetry_group({ t(2, false) }).size());          // 3-way
  EXPECT_EQ(6u, symmetry_group({ t(1, false) }).size());          // 6-way
  EXPECT_EQ(4u, symmetry_group({ t(0, true), t(3, true) }).size()); // two perpendicular mirrors
  EXPECT_EQ(6u, symmetry_group({ t(0, true), t(2, false) }).size()); // D3
  EXPECT_EQ(12u, symmetry_group({ t(0, true), t(1, false) }).size()); // D6
}

int main(int argc, char** argv)
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
