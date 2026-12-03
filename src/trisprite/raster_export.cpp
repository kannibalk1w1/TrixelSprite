// TriSprite
// Copyright (c) 2026 TriSprite contributors
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "trisprite/raster_export.h"

#include "doc/image.h"
#include "doc/image_impl.h"
#include "doc/primitives.h"
#include "doc/primitives_fast.h"
#include "doc/sprite.h"
#include "render/projection.h"
#include "render/render.h"
#include "render/trixel_raster.h"

#include <png.h>

#include <cstdio>
#include <memory>
#include <stdexcept>
#include <vector>

namespace trisprite {

using namespace doc;

gfx::Size raster_size(const Sprite* sprite, int scale)
{
  render::Projection proj(render::Zoom(scale, 1), sprite->cellShape());
  return proj.canvasSize(sprite->width(), sprite->height());
}

ImageRef render_frame(const Sprite* sprite, frame_t frame, int scale)
{
  if (scale < 1)
    throw std::runtime_error("Scale must be 1 or more");

  // 1. Compose all visible layers in cell space (one color per cell).
  ImageRef cells(Image::create(IMAGE_RGB, sprite->width(), sprite->height()));
  clear_image(cells.get(), 0);
  render::Render().renderSprite(cells.get(), sprite, frame);

  // 2. Draw the cells at the requested scale.
  render::Projection proj(render::Zoom(scale, 1), sprite->cellShape());
  gfx::Size sz = proj.canvasSize(sprite->width(), sprite->height());
  ImageRef out(Image::create(IMAGE_RGB, sz.w, sz.h));
  render::rasterize_trixels(out.get(), gfx::Point(0, 0),
                            cells.get(), gfx::Point(0, 0),
                            sprite->bounds(), proj, rgba(0, 0, 0, 0));
  return out;
}

void write_png(const Image* image, const std::string& filename)
{
  if (image->pixelFormat() != IMAGE_RGB)
    throw std::runtime_error("write_png needs an RGB image");

  std::unique_ptr<FILE, int(*)(FILE*)> f(std::fopen(filename.c_str(), "wb"), &std::fclose);
  if (!f)
    throw std::runtime_error("Cannot open \"" + filename + "\" for writing");

  png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
  png_infop info = (png ? png_create_info_struct(png): nullptr);
  if (!png || !info) {
    png_destroy_write_struct(&png, &info);
    throw std::runtime_error("Cannot create PNG writer");
  }
  if (setjmp(png_jmpbuf(png))) {
    png_destroy_write_struct(&png, &info);
    throw std::runtime_error("Error writing \"" + filename + "\"");
  }

  png_init_io(png, f.get());
  png_set_IHDR(png, info, image->width(), image->height(), 8,
               PNG_COLOR_TYPE_RGB_ALPHA, PNG_INTERLACE_NONE,
               PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
  png_write_info(png, info);

  std::vector<uint8_t> row(size_t(image->width()) * 4);
  for (int y=0; y<image->height(); ++y) {
    for (int x=0; x<image->width(); ++x) {
      color_t c = get_pixel_fast<RgbTraits>(image, x, y);
      row[x*4+0] = rgba_getr(c);
      row[x*4+1] = rgba_getg(c);
      row[x*4+2] = rgba_getb(c);
      row[x*4+3] = rgba_geta(c);
    }
    png_write_row(png, row.data());
  }
  png_write_end(png, info);
  png_destroy_write_struct(&png, &info);
}

} // namespace trisprite
