// TriSprite Render Library
// Copyright (c) 2026 TriSprite contributors
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <gtest/gtest.h>

#include "doc/image_impl.h"
#include "doc/primitives.h"
#include "render/projection.h"
#include "render/trixel_raster.h"

#include <map>
#include <memory>
#include <random>

using namespace doc;
using namespace render;

namespace {

color_t cellColor(int x, int y)
{
  return rgba(10 + x*20, 10 + y*20, 200, 255);
}

const color_t kOutside = rgba(1, 2, 3, 255);

} // anonymous namespace

TEST(Projection, SquareMatchesZoom)
{
  // Regression: square sprites must keep the exact Zoom behavior.
  for (int den : {1, 2, 3, 4}) {
    for (int num : {1, 2, 3, 5, 8, 16, 32}) {
      Zoom zoom(num, den);
      Projection proj(zoom, CellShape::Square);
      for (int v=-100; v<=100; ++v) {
        EXPECT_EQ(zoom.apply(v), proj.applyX(v));
        EXPECT_EQ(zoom.apply(v), proj.applyY(v));
        EXPECT_EQ(zoom.remove(v), proj.removeX(v));
        EXPECT_EQ(zoom.remove(v), proj.removeY(v));
        EXPECT_EQ(gfx::Point(zoom.remove(v), zoom.remove(-v)), proj.cellAt(v, -v));
      }
      gfx::Rect r(-3, 4, 17, 9);
      EXPECT_EQ(zoom.apply(r), proj.apply(r));
      EXPECT_EQ(gfx::Size(zoom.apply(32), zoom.apply(24)), proj.canvasSize(32, 24));
    }
  }
}

TEST(Projection, TrixelCanvasSize)
{
  Projection proj(Zoom(10, 1), CellShape::Triangle);
  gfx::Size sz = proj.canvasSize(6, 4);
  EXPECT_EQ(70, sz.w);                              // (6+1) half-edges * 10
  EXPECT_EQ(int(4 * trixel::kRowHeight * 10), sz.h); // 69
}

TEST(TrixelRaster, EveryPixelTakesTheColorOfItsCell)
{
  const int W = 7, H = 5;   // odd sizes on purpose
  std::unique_ptr<Image> cells(Image::create(IMAGE_RGB, W, H));
  for (int y=0; y<H; ++y)
    for (int x=0; x<W; ++x)
      put_pixel(cells.get(), x, y, cellColor(x, y));

  for (int z : {1, 2, 3, 7, 8, 16, 33}) {
    Projection proj(Zoom(z, 1), CellShape::Triangle);
    gfx::Size sz = proj.canvasSize(W, H);
    std::unique_ptr<Image> dst(Image::create(IMAGE_RGB, sz.w, sz.h));
    rasterize_trixels(dst.get(), gfx::Point(0, 0), cells.get(), gfx::Point(0, 0),
                      gfx::Rect(0, 0, W, H), proj, kOutside);

    std::map<color_t, int> area;
    for (int py=0; py<sz.h; ++py) {
      for (int px=0; px<sz.w; ++px) {
        gfx::Point c = trixel::cellAt(proj.pixelCenterToWorld(px, py));
        color_t expected = (gfx::Rect(0, 0, W, H).contains(c) ? cellColor(c.x, c.y): kOutside);
        ASSERT_EQ(expected, get_pixel(dst.get(), px, py))
          << "zoom " << z << " pixel " << px << "," << py;
        ++area[get_pixel(dst.get(), px, py)];
      }
    }

    // From zoom 3 up every cell is visible and gets a fair share of pixels.
    if (z >= 3) {
      double ideal = z * z * trixel::kRowHeight;   // triangle area in pixels
      for (int y=0; y<H; ++y)
        for (int x=0; x<W; ++x) {
          int a = area[cellColor(x, y)];
          EXPECT_GT(a, 0) << "cell " << x << "," << y << " zoom " << z;
          EXPECT_NEAR(ideal, a, ideal*0.5 + 2) << "cell " << x << "," << y << " zoom " << z;
        }
    }
  }
}

TEST(TrixelRaster, PartialRectMatchesFullRender)
{
  const int W = 9, H = 6;
  std::unique_ptr<Image> cells(Image::create(IMAGE_RGB, W, H));
  for (int y=0; y<H; ++y)
    for (int x=0; x<W; ++x)
      put_pixel(cells.get(), x, y, cellColor(x, y));

  Projection proj(Zoom(12, 1), CellShape::Triangle);
  gfx::Size sz = proj.canvasSize(W, H);
  std::unique_ptr<Image> full(Image::create(IMAGE_RGB, sz.w, sz.h));
  rasterize_trixels(full.get(), gfx::Point(0, 0), cells.get(), gfx::Point(0, 0),
                    gfx::Rect(0, 0, W, H), proj, kOutside);

  // Render one sub rectangle using only the cells it needs, as the editor does.
  gfx::Rect rc(37, 25, 50, 41);
  gfx::Rect need = trixel_cells_for_canvas_rect(rc, proj).createIntersection(gfx::Rect(0, 0, W, H));
  std::unique_ptr<Image> sub(Image::create(IMAGE_RGB, need.w, need.h));
  for (int y=0; y<need.h; ++y)
    for (int x=0; x<need.w; ++x)
      put_pixel(sub.get(), x, y, cellColor(need.x+x, need.y+y));

  std::unique_ptr<Image> part(Image::create(IMAGE_RGB, rc.w, rc.h));
  rasterize_trixels(part.get(), rc.origin(), sub.get(), need.origin(),
                    gfx::Rect(0, 0, W, H), proj, kOutside);

  for (int y=0; y<rc.h; ++y)
    for (int x=0; x<rc.w; ++x)
      ASSERT_EQ(get_pixel(full.get(), rc.x+x, rc.y+y), get_pixel(part.get(), x, y))
        << x << "," << y;
}

TEST(TrixelRaster, RunFillMatchesPerPixelLookup)
{
  // Any shape, zoom (also fractional) and canvas offset gives the same
  // result as asking proj.cellAt() for every pixel.
  std::mt19937 rng(23);
  const auto V = LatticeOrientation::Vertical;
  for (Lattice shape : { Lattice(CellShape::Triangle), Lattice(CellShape::Hexagon),
                         Lattice(CellShape::Triangle, V), Lattice(CellShape::Hexagon, V) }) {
    const int W = 9, H = 7;
    std::unique_ptr<Image> cells(Image::create(IMAGE_RGB, W, H));
    for (int y=0; y<H; ++y)
      for (int x=0; x<W; ++x)
        put_pixel(cells.get(), x, y, cellColor(x, y));
    for (auto zoom : { Zoom(1, 3), Zoom(1, 2), Zoom(2, 3), Zoom(1, 1), Zoom(3, 2),
                       Zoom(5, 1), Zoom(12, 1), Zoom(40, 1) }) {
      Projection proj(zoom, shape);
      for (int iter=0; iter<5; ++iter) {
        gfx::Point origin(int(rng() % 200) - 60, int(rng() % 200) - 60);
        std::unique_ptr<Image> dst(Image::create(IMAGE_RGB, 1 + rng() % 120, 1 + rng() % 90));
        rasterize_trixels(dst.get(), origin, cells.get(), gfx::Point(0, 0),
                          gfx::Rect(0, 0, W, H), proj, kOutside);
        for (int y=0; y<dst->height(); ++y)
          for (int x=0; x<dst->width(); ++x) {
            gfx::Point c = proj.cellAt(origin.x + x, origin.y + y);
            color_t expected = (gfx::Rect(0, 0, W, H).contains(c) ? cellColor(c.x, c.y): kOutside);
            ASSERT_EQ(expected, get_pixel(dst.get(), x, y))
              << "shape " << int(shape.shape) << " vertical " << shape.isVertical()
              << " zoom " << zoom.scale() << " pixel " << x << "," << y;
          }
      }
    }
  }
}

TEST(TrixelRaster, PeriodicRowsMatchPerPixelLookupOnWideImages)
{
  // Wide rows use the repeated first period. Every cell has a unique
  // color, so a wrong cell cannot hide behind an equal color.
  auto unique = [](int x, int y) { return rgba(x & 255, y & 255, (x >> 8) & 255, 255); };
  const int W = 400, H = 60;
  std::unique_ptr<Image> cells(Image::create(IMAGE_RGB, W, H));
  for (int y=0; y<H; ++y)
    for (int x=0; x<W; ++x)
      put_pixel(cells.get(), x, y, unique(x, y));

  std::mt19937 rng(99);
  for (CellShape shape : { CellShape::Triangle, CellShape::Hexagon }) {
    for (auto zoom : { Zoom(1, 3), Zoom(2, 3), Zoom(1, 1), Zoom(3, 2), Zoom(2, 1),
                       Zoom(3, 1), Zoom(6, 1), Zoom(7, 1), Zoom(16, 1), Zoom(40, 1) }) {
      Projection proj(zoom, shape);
      for (int iter=0; iter<3; ++iter) {
        gfx::Point origin(int(rng() % 400) - 100, int(rng() % 300) - 50);
        std::unique_ptr<Image> dst(Image::create(IMAGE_RGB, 1800 + rng() % 800, 40));
        rasterize_trixels(dst.get(), origin, cells.get(), gfx::Point(0, 0),
                          gfx::Rect(0, 0, W, H), proj, kOutside);
        for (int y=0; y<dst->height(); ++y)
          for (int x=0; x<dst->width(); ++x) {
            gfx::Point c = proj.cellAt(origin.x + x, origin.y + y);
            color_t expected = (gfx::Rect(0, 0, W, H).contains(c) ? unique(c.x, c.y): kOutside);
            ASSERT_EQ(expected, get_pixel(dst.get(), x, y))
              << "shape " << int(shape) << " zoom " << zoom.scale()
              << " origin " << origin.x << "," << origin.y << " pixel " << x << "," << y;
          }
      }
    }
  }
}

int main(int argc, char** argv)
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
