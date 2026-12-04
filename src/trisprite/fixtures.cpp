// TriSprite
// Copyright (c) 2026 TriSprite contributors
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "trisprite/fixtures.h"

#include "doc/blend_mode.h"
#include "doc/cel.h"
#include "doc/frame_tag.h"
#include "doc/image.h"
#include "doc/layer.h"
#include "doc/palette.h"
#include "doc/primitives.h"
#include "doc/sprite.h"

namespace trisprite {

using namespace doc;

namespace {

std::unique_ptr<Sprite> blank(int w, int h, CellShape shape = CellShape::Triangle,
                              PixelFormat format = IMAGE_RGB)
{
  std::unique_ptr<Sprite> spr(Sprite::createBasicSprite(format, w, h, 32));
  spr->setCellShape(shape);
  // A fixed palette, so fixtures do not depend on application defaults.
  for (int i=0; i<32; ++i)
    spr->palette(0)->setEntry(i, rgba((i*37) & 0xff, (i*91) & 0xff, (i*53) & 0xff, i == 0 ? 0: 255));
  return spr;
}

Image* firstImage(Sprite* spr)
{
  return spr->folder()->getFirstLayer()->cel(0)->image();
}

// The 6 trixels around lattice vertex (i, j), where i + j is odd.
// Order: upper-left, upper-middle, upper-right, lower-left,
// lower-middle, lower-right.
void hexagonCells(int i, int j, gfx::Point out[6])
{
  out[0] = gfx::Point(i-2, j-1); out[1] = gfx::Point(i-1, j-1); out[2] = gfx::Point(i, j-1);
  out[3] = gfx::Point(i-2, j);   out[4] = gfx::Point(i-1, j);   out[5] = gfx::Point(i, j);
}

// Isometric cube: the hexagon split into three rhombi.
void cube(Image* img, int i, int j, color_t top, color_t left, color_t right)
{
  gfx::Point h[6];
  hexagonCells(i, j, h);
  put_pixel(img, h[0].x, h[0].y, top);    // top rhombus: upper-left + upper-middle
  put_pixel(img, h[1].x, h[1].y, top);
  put_pixel(img, h[2].x, h[2].y, right);  // right rhombus: upper-right + lower-right
  put_pixel(img, h[5].x, h[5].y, right);
  put_pixel(img, h[3].x, h[3].y, left);   // left rhombus: lower-left + lower-middle
  put_pixel(img, h[4].x, h[4].y, left);
}

} // anonymous namespace

std::vector<Fixture> make_fixtures()
{
  std::vector<Fixture> list;
  const color_t red = rgba(220, 40, 40, 255);
  const color_t green = rgba(40, 180, 60, 255);
  const color_t blue = rgba(40, 80, 220, 255);
  const color_t yellow = rgba(250, 220, 40, 255);

  {
    auto s = blank(5, 3);
    Image* img = firstImage(s.get());
    put_pixel(img, 0, 0, red);     // up
    put_pixel(img, 1, 0, green);   // down
    put_pixel(img, 3, 1, blue);    // up
    put_pixel(img, 4, 2, yellow);  // up, bottom-right corner
    list.push_back({ "single_triangles", "Up and down triangles at even and odd positions", std::move(s) });
  }
  {
    auto s = blank(8, 4);
    gfx::Point h[6];
    hexagonCells(3, 2, h);
    for (auto& p : h)
      put_pixel(firstImage(s.get()), p.x, p.y, rgba(60, 200, 230, 255));
    list.push_back({ "hexagon", "Six trixels around one lattice vertex", std::move(s) });
  }
  {
    auto s = blank(6, 4);
    Image* img = firstImage(s.get());
    put_pixel(img, 2, 0, red);     // vertical diamond: (2,0) up over (2,1) down
    put_pixel(img, 2, 1, red);
    put_pixel(img, 3, 2, blue);    // horizontal diamond: (3,2) down + (4,2) up
    put_pixel(img, 4, 2, blue);
    list.push_back({ "diamonds", "Two-trixel rhombi in two directions", std::move(s) });
  }
  {
    auto s = blank(14, 6);
    Image* img = firstImage(s.get());
    const color_t top = rgba(240, 200, 120, 255);
    const color_t left = rgba(180, 120, 60, 255);
    const color_t right = rgba(110, 70, 30, 255);
    cube(img, 3, 2, top, left, right);
    cube(img, 7, 2, top, left, right);
    cube(img, 5, 4, top, left, right);
    cube(img, 9, 4, top, left, right);
    list.push_back({ "iso_cubes", "Isometric cubes from three shaded rhombi", std::move(s) });
  }
  {
    auto s = blank(6, 3);
    Image* img = firstImage(s.get());
    for (int x=0; x<6; ++x)
      put_pixel(img, x, 1, rgba(30, 30, 200, 40 + x*43));
    list.push_back({ "transparency", "Alpha from 40 to 255 along one row", std::move(s) });
  }
  {
    auto s = blank(8, 4);
    Image* img = firstImage(s.get());
    for (int y=0; y<4; ++y)
      for (int x=0; x<8; ++x)
        put_pixel(img, x, y, rgba(200, 200, 200, 255));
    static_cast<LayerImage*>(s->folder()->getFirstLayer())->setName("base");

    auto folder = new LayerFolder(s.get());
    folder->setName("group");
    s->folder()->addLayer(folder);
    auto overlay = new LayerImage(s.get());
    overlay->setName("multiply");
    overlay->setBlendMode(BlendMode::MULTIPLY);
    overlay->setOpacity(200);
    folder->addLayer(overlay);
    ImageRef o(Image::create(IMAGE_RGB, 4, 2));
    clear_image(o.get(), rgba(255, 100, 100, 255));
    auto cel = std::make_shared<Cel>(0, o);
    cel->setPosition(2, 1);   // even offset keeps orientation
    overlay->addCel(cel);

    auto hidden = new LayerImage(s.get());
    hidden->setName("hidden");
    hidden->setVisible(false);
    s->folder()->addLayer(hidden);
    ImageRef hi(Image::create(IMAGE_RGB, 8, 4));
    clear_image(hi.get(), rgba(0, 0, 0, 255));
    hidden->addCel(std::make_shared<Cel>(0, hi));
    list.push_back({ "layers", "Folder, multiply layer with offset cel, hidden layer", std::move(s) });
  }
  {
    auto s = blank(6, 2);
    s->setTotalFrames(4);
    LayerImage* layer = static_cast<LayerImage*>(s->folder()->getFirstLayer());
    for (frame_t f=0; f<4; ++f) {
      s->setFrameDuration(f, 80 + f*20);
      ImageRef img(Image::create(IMAGE_RGB, 6, 2));
      clear_image(img.get(), 0);
      put_pixel(img.get(), f, 0, red);
      put_pixel(img.get(), f+1, 0, red);
      if (f == 0)
        layer->cel(0)->data()->setImage(img);
      else
        layer->addCel(std::make_shared<Cel>(f, img));
    }
    auto marker = new LayerImage(s.get());
    marker->setName("linked");
    s->folder()->addLayer(marker);
    ImageRef m(Image::create(IMAGE_RGB, 1, 1));
    put_pixel(m.get(), 0, 0, blue);
    auto mc = std::make_shared<Cel>(0, m);
    mc->setPosition(5, 1);
    marker->addCel(mc);
    for (frame_t f=1; f<4; ++f) {
      auto link = Cel::createLink(mc);
      link->setFrame(f);
      marker->addCel(link);
    }
    auto tag = new FrameTag(0, 3);
    tag->setName("move");
    tag->setAniDir(AniDir::PING_PONG);
    s->frameTags().add(tag);
    list.push_back({ "animation", "4 frames, durations, tag, linked cel", std::move(s) });
  }
  for (auto size : { gfx::Size(7, 5), gfx::Size(8, 6) }) {
    auto s = blank(size.w, size.h);
    Image* img = firstImage(s.get());
    for (int y=0; y<size.h; ++y)
      for (int x=0; x<size.w; ++x)
        if (x == 0 || y == 0 || x == size.w-1 || y == size.h-1)
          put_pixel(img, x, y, trixel::isUp(x, y) ? green: blue);
    std::string name = (size.w % 2 ? "border_odd_7x5": "border_even_8x6");
    list.push_back({ name, "Every border cell painted; up green, down blue", std::move(s) });
  }
  {
    auto s = blank(6, 3, CellShape::Triangle, IMAGE_INDEXED);
    Image* img = firstImage(s.get());
    for (int x=0; x<6; ++x)
      put_pixel(img, x, 1, 1 + x);
    list.push_back({ "indexed", "Indexed colour mode, palette indices 1-6", std::move(s) });
  }
  {
    auto s = blank(7, 4, CellShape::Hexagon);
    Image* img = firstImage(s.get());
    for (int r=0; r<4; ++r)
      for (int q=0; q<7; ++q)
        if (q == 0 || r == 0 || q == 6 || r == 3 || (q + r) % 3 == 0)
          put_pixel(img, q, r, rgba(40 + q*30, 220 - r*50, 120 + ((q+r)&1)*100, 255));
    list.push_back({ "hexels", "Hexel sprite 7x4: border, diagonal stripes, odd columns lower", std::move(s) });
  }
  {
    // Every layer blend mode: row k of a mode layer covers row k of a
    // varied base. Colors include gray and equal channels (HSL ties).
    const int W = 24, H = 16;
    auto s = blank(W, H);
    static const color_t base[] = {
      rgba(200, 120, 40, 255), rgba(30, 30, 30, 255), rgba(250, 250, 250, 255),
      rgba(128, 128, 64, 255), rgba(0, 200, 200, 180), rgba(90, 10, 160, 255),
      rgba(255, 0, 0, 255), rgba(17, 140, 140, 90), rgba(0, 0, 0, 0),
      rgba(127, 128, 129, 255), rgba(64, 64, 64, 255), rgba(220, 220, 30, 255) };
    static const color_t top[] = {
      rgba(40, 160, 220, 255), rgba(128, 128, 128, 255), rgba(255, 255, 255, 255),
      rgba(0, 0, 0, 255), rgba(250, 60, 60, 120), rgba(60, 200, 60, 255),
      rgba(200, 200, 90, 255), rgba(10, 10, 250, 200), rgba(127, 127, 200, 255),
      rgba(255, 128, 0, 0), rgba(90, 90, 90, 64), rgba(230, 40, 230, 255) };
    Image* img = firstImage(s.get());
    for (int y=0; y<H; ++y)
      for (int x=0; x<W; ++x)
        put_pixel(img, x, y, base[(x + 5*y) % 12]);
    for (int m=1; m<=15; ++m) {
      auto layer = new LayerImage(s.get());
      layer->setName(blend_mode_to_string(BlendMode(m)));
      layer->setBlendMode(BlendMode(m));
      layer->setOpacity(m % 3 == 0 ? 160: 255);
      s->folder()->addLayer(layer);
      ImageRef row(Image::create(IMAGE_RGB, W, 1));
      for (int x=0; x<W; ++x)
        put_pixel(row.get(), x, 0, top[(x + m) % 12]);
      auto cel = std::make_shared<Cel>(0, row);
      cel->setPosition(0, m);
      cel->setOpacity(m % 4 == 0 ? 200: 255);
      layer->addCel(cel);
    }
    list.push_back({ "blend_modes", "Each layer blend mode on its own row, with layer and cel opacity", std::move(s) });
  }
  {
    // The iso_cubes cells with X and Y swapped, on a vertical lattice:
    // the same art turned 90 degrees and mirrored.
    auto s = blank(6, 14);
    s->setLatticeOrientation(LatticeOrientation::Vertical);
    const Image* src = nullptr;
    for (auto& f : list)
      if (f.name == "iso_cubes")
        src = firstImage(f.sprite.get());
    Image* img = firstImage(s.get());
    for (int y=0; y<src->height(); ++y)
      for (int x=0; x<src->width(); ++x)
        put_pixel(img, y, x, get_pixel(src, x, y));
    list.push_back({ "columns_iso_cubes", "Vertical trixel lattice: iso_cubes with X and Y swapped", std::move(s) });
  }
  {
    auto s = blank(4, 7, CellShape::Hexagon);
    s->setLatticeOrientation(LatticeOrientation::Vertical);
    Image* img = firstImage(s.get());
    for (int r=0; r<4; ++r)
      for (int q=0; q<7; ++q)
        if (q == 0 || r == 0 || q == 6 || r == 3 || (q + r) % 3 == 0)
          put_pixel(img, r, q, rgba(40 + q*30, 220 - r*50, 120 + ((q+r)&1)*100, 255));
    list.push_back({ "hexels_pointy", "Pointy-top hexels: the hexels fixture with X and Y swapped", std::move(s) });
  }
  {
    auto s = blank(4, 4, CellShape::Square);
    Image* img = firstImage(s.get());
    put_pixel(img, 0, 0, red);
    put_pixel(img, 3, 3, blue);
    list.push_back({ "square_pixels", "Conventional pixel sprite (regression)", std::move(s) });
  }
  return list;
}

} // namespace trisprite
