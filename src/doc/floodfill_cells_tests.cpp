// TriSprite Document Library
// Copyright (c) 2026 TriSprite contributors
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <gtest/gtest.h>

#include "doc/algorithm/floodfill.h"
#include "doc/hex_geometry.h"
#include "doc/image_impl.h"
#include "doc/primitives.h"

#include <memory>
#include <random>
#include <set>

using namespace doc;
using gfx::Point;

namespace {

using Cells = std::set<std::pair<int,int>>;

void collect(int x1, int y, int x2, void* data)
{
  auto cells = static_cast<Cells*>(data);
  for (int x=x1; x<=x2; ++x)
    cells->insert({x, y});
}

Cells fill(const Image* img, int x, int y, CellShape shape, Point origin = Point(0, 0))
{
  Cells out;
  algorithm::floodfill_cells(img, nullptr, x, y, img->bounds(), 0, true,
                             shape, origin, &out, collect);
  return out;
}

std::unique_ptr<Image> image(int w, int h, const std::vector<Point>& marked)
{
  std::unique_ptr<Image> img(Image::create(IMAGE_INDEXED, w, h));
  clear_image(img.get(), 0);
  for (auto& p : marked)
    put_pixel(img.get(), p.x, p.y, 1);
  return img;
}

bool edgeNeighbours(CellShape shape, Point a, Point b)
{
  switch (shape) {
    case CellShape::Triangle: return trixel::sharesEdge(a, b);
    case CellShape::Hexagon: return hex::sharesEdge(a, b);
    default: return std::abs(a.x-b.x) + std::abs(a.y-b.y) == 1;
  }
}

} // anonymous namespace

TEST(FloodFillCells, TrixelVerticalContactDependsOnOrientation)
{
  // (1,0) points down: its vertical neighbour is (1,-1), not (1,1).
  auto img = image(4, 2, { Point(1, 0), Point(1, 1) });
  EXPECT_EQ((Cells{{1, 0}}), fill(img.get(), 1, 0, CellShape::Triangle));
  EXPECT_EQ((Cells{{1, 0}, {1, 1}}), fill(img.get(), 1, 0, CellShape::Square));

  // With an odd origin the same image cells are up triangles: connected.
  EXPECT_EQ((Cells{{1, 0}, {1, 1}}), fill(img.get(), 1, 0, CellShape::Triangle, Point(1, 0)));
}

TEST(FloodFillCells, VertexContactDoesNotLeak)
{
  // (1,0) and (2,1) touch only at vertex (2,1).
  auto img = image(4, 2, { Point(1, 0), Point(2, 1) });
  EXPECT_EQ((Cells{{1, 0}}), fill(img.get(), 1, 0, CellShape::Triangle));
}

TEST(FloodFillCells, HexelColumnParity)
{
  // Even column 0: (1,0) is a neighbour, (1,1) is not.
  auto img = image(3, 3, { Point(0, 0), Point(1, 0), Point(1, 1) });
  EXPECT_EQ((Cells{{0, 0}, {1, 0}, {1, 1}}), fill(img.get(), 0, 0, CellShape::Hexagon));
  auto img2 = image(3, 3, { Point(0, 0), Point(1, 1) });
  EXPECT_EQ((Cells{{0, 0}}), fill(img2.get(), 0, 0, CellShape::Hexagon));
}

TEST(FloodFillCells, MatchesIndependentConnectedComponents)
{
  std::mt19937 rng(17);
  for (CellShape shape : { CellShape::Triangle, CellShape::Hexagon, CellShape::Square }) {
    for (int iter=0; iter<200; ++iter) {
      const int w = 3 + rng() % 9, h = 3 + rng() % 7;
      const Point origin(int(rng() % 5) - 2, int(rng() % 5) - 2);
      std::unique_ptr<Image> img(Image::create(IMAGE_INDEXED, w, h));
      for (int y=0; y<h; ++y)
        for (int x=0; x<w; ++x)
          put_pixel(img.get(), x, y, rng() % 3 == 0 ? 1: 0);
      const Point seed(rng() % w, rng() % h);
      const int seedColor = get_pixel(img.get(), seed.x, seed.y);

      // Independent component: repeat until stable, using only the
      // pairwise edge test from the geometry modules.
      Cells expected{{seed.x, seed.y}};
      bool grew = true;
      while (grew) {
        grew = false;
        for (int y=0; y<h; ++y)
          for (int x=0; x<w; ++x) {
            if (expected.count({x, y}) || int(get_pixel(img.get(), x, y)) != seedColor)
              continue;
            for (auto& e : expected)
              if (edgeNeighbours(shape, Point(x, y) + origin, Point(e.first, e.second) + origin)) {
                expected.insert({x, y});
                grew = true;
                break;
              }
          }
      }
      ASSERT_EQ(expected, fill(img.get(), seed.x, seed.y, shape, origin))
        << "shape " << int(shape) << " iter " << iter;
    }
  }
}

int main(int argc, char** argv)
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
