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
#include "render/render.h"
#include "trisprite/fixtures.h"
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

TEST(RasterExport, VerticalFixturesAreTransposedImages)
{
  // A vertical sprite with swapped cells renders as the swapped image of
  // the horizontal sprite, pixel for pixel, at every scale.
  auto fixtures = make_fixtures();
  auto find = [&](const char* name) -> const Sprite* {
    for (auto& f : fixtures)
      if (f.name == name)
        return f.sprite.get();
    return nullptr;
  };
  const std::pair<const char*, const char*> pairs[] = {
    { "iso_cubes", "columns_iso_cubes" }, { "hexels", "hexels_pointy" } };
  for (auto& p : pairs) {
    const Sprite* h = find(p.first);
    const Sprite* v = find(p.second);
    ASSERT_TRUE(h && v);
    ASSERT_TRUE(v->lattice().isVertical());
    for (int scale : { 1, 3, 8, 13 }) {
      ImageRef a = render_frame(h, 0, scale);
      ImageRef b = render_frame(v, 0, scale);
      ASSERT_EQ(a->width(), b->height());
      ASSERT_EQ(a->height(), b->width());
      for (int y=0; y<a->height(); ++y)
        for (int x=0; x<a->width(); ++x)
          ASSERT_EQ(get_pixel(a.get(), x, y), get_pixel(b.get(), y, x))
            << p.second << " scale " << scale << " pixel " << x << "," << y;
    }
  }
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

TEST(RasterExport, RenderToPixelSpriteMatchesEveryFrame)
{
  for (auto& fx : make_fixtures()) {
    SCOPED_TRACE(fx.name);
    const Sprite* src = fx.sprite.get();
    const int scale = 5;
    auto px = render_to_pixel_sprite(src, scale);

    EXPECT_TRUE(px->isSquare());
    EXPECT_EQ(IMAGE_RGB, px->pixelFormat());
    EXPECT_EQ(raster_size(src, scale), gfx::Size(px->width(), px->height()));
    ASSERT_EQ(src->totalFrames(), px->totalFrames());
    EXPECT_EQ(src->frameTags().size(), px->frameTags().size());
    EXPECT_EQ(src->folder()->getLayersCount(), px->folder()->getLayersCount());

    for (frame_t f=0; f<src->totalFrames(); ++f) {
      EXPECT_EQ(src->frameDuration(f), px->frameDuration(f));
      // Compositing the rendered layers gives the rendered composite.
      ImageRef expected = render_frame(src, f, scale);
      ImageRef actual(Image::create(IMAGE_RGB, px->width(), px->height()));
      clear_image(actual.get(), 0);
      render::Render().renderSprite(actual.get(), px.get(), f);
      for (int y=0; y<actual->height(); ++y)
        for (int x=0; x<actual->width(); ++x) {
          color_t a = get_pixel(expected.get(), x, y), b = get_pixel(actual.get(), x, y);
          if (rgba_geta(a) == 0 && rgba_geta(b) == 0)
            continue;
          ASSERT_EQ(a, b) << "frame " << f << " pixel " << x << "," << y;
        }
    }
  }
}

TEST(RasterExport, RenderToPixelSpriteKeepsLinkedCels)
{
  for (auto& fx : make_fixtures()) {
    if (fx.name != "animation")
      continue;
    auto px = render_to_pixel_sprite(fx.sprite.get(), 3);
    auto layer = static_cast<LayerImage*>(px->folder()->getLastLayer());
    ASSERT_EQ("linked", layer->name());
    EXPECT_EQ(4u, layer->cel(0)->links() + 1);   // 4 cels share one CelData
    EXPECT_EQ(layer->cel(0)->data(), layer->cel(3)->data());
  }
}

TEST(RasterExport, SpriteSheetHoldsEveryFrame)
{
  for (auto& fx : make_fixtures()) {
    if (fx.name != "animation")
      continue;
    const Sprite* spr = fx.sprite.get();
    auto sheet = render_sheet(spr, 4, 3, "anim.png");
    gfx::Size fs = raster_size(spr, 4);
    ASSERT_EQ(fs.w * 3, sheet.image->width());    // 4 frames, 3 per row
    ASSERT_EQ(fs.h * 2, sheet.image->height());
    for (frame_t f=0; f<spr->totalFrames(); ++f) {
      ImageRef img = render_frame(spr, f, 4);
      const int ox = (f % 3) * fs.w, oy = (f / 3) * fs.h;
      for (int y=0; y<fs.h; ++y)
        for (int x=0; x<fs.w; ++x)
          ASSERT_EQ(get_pixel(img.get(), x, y), get_pixel(sheet.image.get(), ox+x, oy+y));
    }
    EXPECT_NE(std::string::npos, sheet.json.find("\"duration\": 140"));
    EXPECT_NE(std::string::npos, sheet.json.find("\"name\":\"move\""));
    EXPECT_NE(std::string::npos, sheet.json.find("\"cellShape\": \"triangle\""));
  }
}

int main(int argc, char** argv)
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
