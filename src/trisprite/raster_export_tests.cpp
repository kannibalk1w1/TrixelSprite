// TriSprite
// Copyright (c) 2026 TriSprite contributors
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <gtest/gtest.h>

#include "base/fs.h"
#include "base/path.h"
#include "doc/cel.h"
#include "doc/image.h"
#include "doc/layer.h"
#include "doc/primitives.h"
#include "doc/sprite.h"
#include "render/projection.h"
#include "trisprite/native_format.h"
#include "trisprite/raster_export.h"

#include <png.h>

#include <cstdio>
#include <memory>

using namespace doc;
using namespace trisprite;

namespace {

std::unique_ptr<Sprite> makeSprite(CellShape shape)
{
  std::unique_ptr<Sprite> spr(Sprite::createBasicSprite(IMAGE_RGB, 7, 4, 256));
  spr->setCellShape(shape);
  Image* img = spr->folder()->getFirstLayer()->cel(0)->image();
  for (int y=0; y<4; ++y)
    for (int x=0; x<7; ++x)
      if ((x * 3 + y) % 4 != 0)   // leave some cells transparent
        put_pixel(img, x, y, rgba(x*30, y*60, 100 + x + y, 255));
  return spr;
}

ImageRef readPng(const std::string& filename)
{
  FILE* f = std::fopen(filename.c_str(), "rb");
  EXPECT_TRUE(f);
  png_structp png = png_create_read_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
  png_infop info = png_create_info_struct(png);
  png_init_io(png, f);
  png_read_info(png, info);
  int w = png_get_image_width(png, info);
  int h = png_get_image_height(png, info);
  EXPECT_EQ(PNG_COLOR_TYPE_RGB_ALPHA, png_get_color_type(png, info));
  ImageRef img(Image::create(IMAGE_RGB, w, h));
  std::vector<uint8_t> row(w * 4);
  for (int y=0; y<h; ++y) {
    png_read_row(png, row.data(), nullptr);
    for (int x=0; x<w; ++x)
      put_pixel(img.get(), x, y, rgba(row[x*4], row[x*4+1], row[x*4+2], row[x*4+3]));
  }
  png_destroy_read_struct(&png, &info, nullptr);
  std::fclose(f);
  return img;
}

} // anonymous namespace

TEST(RasterExport, SameCellsAtEveryResolution)
{
  for (CellShape shape : { CellShape::Triangle, CellShape::Square }) {
    auto spr = makeSprite(shape);
    const Image* src = spr->folder()->getFirstLayer()->cel(0)->image();
    const std::vector<uint8_t> before = encode_native(spr.get());

    for (int scale : { 1, 4, 9, 32, 128 }) {
      ImageRef out = render_frame(spr.get(), 0, scale);
      EXPECT_EQ(raster_size(spr.get(), scale), gfx::Size(out->width(), out->height()));

      render::Projection proj(render::Zoom(scale, 1), shape);
      for (int py=0; py<out->height(); ++py)
        for (int px=0; px<out->width(); ++px) {
          gfx::Point c = proj.cellAt(px, py);
          color_t expected = spr->bounds().contains(c) ? get_pixel(src, c.x, c.y): 0;
          if (rgba_geta(expected) == 0)
            expected = 0;
          ASSERT_EQ(expected, get_pixel(out.get(), px, py))
            << "scale " << scale << " pixel " << px << "," << py;
        }
    }
    // Rendering never changes the document.
    EXPECT_EQ(before, encode_native(spr.get()));
  }
}

TEST(RasterExport, TrixelSizeIsEquilateral)
{
  auto spr = makeSprite(CellShape::Triangle);
  gfx::Size sz = raster_size(spr.get(), 64);
  EXPECT_EQ(64 * 8, sz.w);                                   // (7+1) half edges
  EXPECT_EQ(int(4 * doc::trixel::kRowHeight * 64), sz.h);    // 443
}

TEST(RasterExport, PngRoundTrip)
{
  auto spr = makeSprite(CellShape::Triangle);
  ImageRef out = render_frame(spr.get(), 0, 6);
  std::string fn = base::join_path(base::get_temp_path(), "trisprite_raster_test.png");
  write_png(out.get(), fn);
  ImageRef back = readPng(fn);
  ASSERT_EQ(out->width(), back->width());
  ASSERT_EQ(out->height(), back->height());
  for (int y=0; y<out->height(); ++y)
    for (int x=0; x<out->width(); ++x)
      ASSERT_EQ(get_pixel(out.get(), x, y), get_pixel(back.get(), x, y));
  base::delete_file(fn);
}

int main(int argc, char** argv)
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
