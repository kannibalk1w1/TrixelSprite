// TriSprite
// Copyright (c) 2026 TriSprite contributors
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "trisprite/raster_export.h"

#include "doc/cel.h"
#include "doc/cel_data.h"
#include "doc/frame_tag.h"
#include "doc/image.h"
#include "doc/image_impl.h"
#include "doc/primitives.h"
#include "doc/layer.h"
#include "doc/palette.h"
#include "doc/primitives_fast.h"
#include "doc/sprite.h"
#include "render/projection.h"
#include "render/render.h"
#include "render/trixel_raster.h"
#include "trisprite/common.h"
#include "trisprite/json_writer.h"

#include <png.h>

#include <cstdio>
#include <map>
#include <memory>
#include <stdexcept>
#include <vector>

namespace trisprite {

using namespace doc;

gfx::Size raster_size(const Sprite* sprite, int scale)
{
  render::Projection proj(render::Zoom(scale, 1), sprite->lattice());
  return proj.canvasSize(sprite->width(), sprite->height());
}

ImageRef compose_frame(const Sprite* sprite, frame_t frame)
{
  ImageRef cells(Image::create(IMAGE_RGB, sprite->width(), sprite->height()));
  clear_image(cells.get(), 0);
  render::Render().renderSprite(cells.get(), sprite, frame);
  return cells;
}

ImageRef render_frame(const Sprite* sprite, frame_t frame, int scale)
{
  if (scale < 1)
    throw std::runtime_error("Scale must be 1 or more");

  // 1. Compose all visible layers in cell space (one color per cell).
  ImageRef cells = compose_frame(sprite, frame);

  // 2. Draw the cells at the requested scale.
  render::Projection proj(render::Zoom(scale, 1), sprite->lattice());
  gfx::Size sz = proj.canvasSize(sprite->width(), sprite->height());
  ImageRef out(Image::create(IMAGE_RGB, sz.w, sz.h));
  render::rasterize_trixels(out.get(), gfx::Point(0, 0),
                            cells.get(), gfx::Point(0, 0),
                            sprite->bounds(), proj, rgba(0, 0, 0, 0));
  return out;
}

namespace {

// RGBA colour of one cel cell, or 0 when it is transparent.
color_t cellRgba(const Sprite* sprite, const Image* img, int x, int y, frame_t frame)
{
  color_t v = get_pixel(img, x, y);
  switch (img->pixelFormat()) {
    case IMAGE_RGB:
      return v;
    case IMAGE_GRAYSCALE:
      return rgba(graya_getv(v), graya_getv(v), graya_getv(v), graya_geta(v));
    case IMAGE_INDEXED:
      if (v == sprite->transparentColor())
        return 0;
      return sprite->palette(frame)->getEntry(v);
    default:
      return 0;
  }
}

struct PixelSpriteBuilder {
  const Sprite* src;
  Sprite* dst;
  render::Projection proj;
  std::map<const CelData*, CelDataRef> rendered;

  CelDataRef renderCelData(const Cel* cel) {
    auto it = rendered.find(cel->data());
    if (it != rendered.end())
      return it->second;

    // Place the cel cells in sprite cell space, then draw them.
    ImageRef cells(Image::create(IMAGE_RGB, src->width(), src->height()));
    clear_image(cells.get(), 0);
    const Image* img = cel->image();
    for (int y=0; y<img->height(); ++y)
      for (int x=0; x<img->width(); ++x) {
        const int sx = x + cel->x(), sy = y + cel->y();
        if (src->bounds().contains(gfx::Point(sx, sy)))
          put_pixel(cells.get(), sx, sy, cellRgba(src, img, x, y, cel->frame()));
      }

    gfx::Size sz = proj.canvasSize(src->width(), src->height());
    ImageRef out(Image::create(IMAGE_RGB, sz.w, sz.h));
    render::rasterize_trixels(out.get(), gfx::Point(0, 0), cells.get(), gfx::Point(0, 0),
                              src->bounds(), proj, 0);

    CelDataRef data(new CelData(out));
    data->setOpacity(cel->opacity());
    data->setUserData(cel->data()->userData());
    rendered[cel->data()] = data;
    return data;
  }

  void copyLayers(const LayerFolder* from, LayerFolder* to) {
    for (auto it=from->getLayerBegin(); it!=from->getLayerEnd(); ++it) {
      const Layer* layer = *it;
      Layer* copy;
      if (layer->isFolder()) {
        auto folder = new LayerFolder(dst);
        copyLayers(static_cast<const LayerFolder*>(layer), folder);
        copy = folder;
      }
      else {
        auto srcImg = static_cast<const LayerImage*>(layer);
        auto img = new LayerImage(dst);
        img->setOpacity(srcImg->opacity());
        img->setBlendMode(srcImg->blendMode());
        for (auto c=srcImg->getCelBegin(); c!=srcImg->getCelEnd(); ++c)
          img->addCel(std::make_shared<Cel>((*c)->frame(), renderCelData(c->get())));
        copy = img;
      }
      copy->setName(layer->name());
      copy->setVisible(layer->isVisible());
      copy->setEditable(layer->isEditable());
      copy->setContinuous(layer->isContinuous());
      copy->setUserData(layer->userData());
      to->addLayer(copy);
    }
  }
};

} // anonymous namespace

std::unique_ptr<Sprite> render_to_pixel_sprite(const Sprite* sprite, int scale)
{
  if (scale < 1)
    throw std::runtime_error("Scale must be 1 or more");

  render::Projection proj(render::Zoom(scale, 1), sprite->lattice());
  gfx::Size sz = proj.canvasSize(sprite->width(), sprite->height());
  std::unique_ptr<Sprite> dst(new Sprite(IMAGE_RGB, sz.w, sz.h, 256));
  dst->setCellShape(CellShape::Square);

  dst->setTotalFrames(sprite->totalFrames());
  for (frame_t f=0; f<sprite->totalFrames(); ++f)
    dst->setFrameDuration(f, sprite->frameDuration(f));
  for (const FrameTag* tag : sprite->frameTags()) {
    dst->frameTags().add(new FrameTag(*tag));
  }
  sprite->palette(0)->copyColorsTo(*dst->palette(0));

  PixelSpriteBuilder builder{ sprite, dst.get(), proj, {} };
  builder.copyLayers(sprite->folder(), dst->folder());
  return dst;
}

SpriteSheet render_sheet(const Sprite* sprite, int scale, int columns,
                         const std::string& imageName)
{
  const int n = sprite->totalFrames();
  const gfx::Size fs = raster_size(sprite, scale);
  if (columns <= 0 || columns > n)
    columns = n;
  const int rows = (n + columns - 1) / columns;

  SpriteSheet sheet;
  sheet.image.reset(Image::create(IMAGE_RGB, fs.w * columns, fs.h * rows));
  clear_image(sheet.image.get(), 0);

  JsonWriter w;
  w.beginObject();
  w.key("frames").beginArray();
  for (frame_t f=0; f<n; ++f) {
    const int x = (f % columns) * fs.w;
    const int y = (f / columns) * fs.h;
    ImageRef img = render_frame(sprite, f, scale);
    copy_image(sheet.image.get(), img.get(), x, y);

    w.beginObject();
    w.field("filename", "frame " + std::to_string(f));
    w.key("frame").beginObject(true);
    w.field("x", x); w.field("y", y); w.field("w", fs.w); w.field("h", fs.h);
    w.endObject();
    w.field("rotated", false);
    w.field("trimmed", false);
    w.key("spriteSourceSize").beginObject(true);
    w.field("x", 0); w.field("y", 0); w.field("w", fs.w); w.field("h", fs.h);
    w.endObject();
    w.key("sourceSize").beginObject(true);
    w.field("w", fs.w); w.field("h", fs.h);
    w.endObject();
    w.field("duration", sprite->frameDuration(f));
    w.endObject();
  }
  w.endArray();

  w.key("meta").beginObject();
  w.field("app", "TriSprite");
  w.field("version", "1");
  w.field("image", imageName);
  w.field("format", "RGBA8888");
  w.key("size").beginObject(true);
  w.field("w", sheet.image->width()); w.field("h", sheet.image->height());
  w.endObject();
  w.field("scale", "1");
  w.key("frameTags").beginArray();
  for (const FrameTag* tag : sprite->frameTags()) {
    w.beginObject(true);
    w.field("name", tag->name());
    w.field("from", int(tag->fromFrame()));
    w.field("to", int(tag->toFrame()));
    w.field("direction", tag->aniDir() == AniDir::REVERSE ? "reverse":
                         tag->aniDir() == AniDir::PING_PONG ? "pingpong": "forward");
    w.endObject();
  }
  w.endArray();
  w.field("cellShape", cell_shape_name(sprite->cellShape()));
  if (sprite->lattice().isVertical())
    w.field("lattice", lattice_name(sprite->lattice()));
  w.field("cellScale", scale);
  w.endObject();
  w.endObject();
  sheet.json = w.str() + "\n";
  return sheet;
}

std::vector<uint8_t> encode_png(const Image* image, bool stored)
{
  if (image->pixelFormat() != IMAGE_RGB)
    throw std::runtime_error("encode_png needs an RGB image");

  png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
  png_infop info = (png ? png_create_info_struct(png): nullptr);
  if (!png || !info) {
    png_destroy_write_struct(&png, &info);
    throw std::runtime_error("Cannot create PNG writer");
  }
  std::vector<uint8_t> out;
  if (setjmp(png_jmpbuf(png))) {
    png_destroy_write_struct(&png, &info);
    throw std::runtime_error("Error encoding PNG");
  }

  png_set_write_fn(png, &out,
    [](png_structp p, png_bytep data, png_size_t size) {
      auto* v = static_cast<std::vector<uint8_t>*>(png_get_io_ptr(p));
      v->insert(v->end(), data, data + size);
    },
    [](png_structp) { });
  png_set_IHDR(png, info, image->width(), image->height(), 8,
               PNG_COLOR_TYPE_RGB_ALPHA, PNG_INTERLACE_NONE,
               PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
  if (stored) {
    png_set_compression_level(png, 0);
    png_set_filter(png, PNG_FILTER_TYPE_BASE, PNG_FILTER_NONE);
  }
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
  return out;
}

void write_png(const Image* image, const std::string& filename)
{
  const std::vector<uint8_t> data = encode_png(image);
  std::unique_ptr<FILE, int(*)(FILE*)> f(std::fopen(filename.c_str(), "wb"), &std::fclose);
  if (!f)
    throw std::runtime_error("Cannot open \"" + filename + "\" for writing");
  if (std::fwrite(data.data(), 1, data.size(), f.get()) != data.size())
    throw std::runtime_error("Error writing \"" + filename + "\"");
}

} // namespace trisprite
