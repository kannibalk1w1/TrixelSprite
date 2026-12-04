// TriSprite
// Copyright (c) 2026 TriSprite contributors
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "trisprite/examples.h"

#include "doc/cel.h"
#include "doc/frame_tag.h"
#include "doc/hex_geometry.h"
#include "doc/image.h"
#include "doc/layer.h"
#include "doc/palette.h"
#include "doc/primitives.h"
#include "doc/sprite.h"

#include <cmath>
#include <functional>

namespace trisprite {

using namespace doc;

namespace {

const double kPi = 3.14159265358979323846;

// Color of a cell from its centre in world units (one unit is half a
// triangle edge; X right, Y down). Return 0 for an empty cell.
using Painter = std::function<color_t(double x, double y, const gfx::Point& cell)>;

std::unique_ptr<Sprite> newSprite(const Lattice& lattice, int w, int h, int frames)
{
  std::unique_ptr<Sprite> spr(Sprite::createBasicSprite(IMAGE_RGB, w, h, 32));
  spr->setCellShape(lattice.shape);
  spr->setLatticeOrientation(lattice.orientation);
  spr->setTotalFrames(frames);
  auto layer = static_cast<LayerImage*>(spr->folder()->getFirstLayer());
  layer->removeCel(layer->cel(0));
  spr->folder()->removeLayer(layer);
  delete layer;
  return spr;
}

ImageRef paintImage(const Sprite* spr, const Painter& paint)
{
  ImageRef img(Image::create(IMAGE_RGB, spr->width(), spr->height()));
  clear_image(img.get(), 0);
  for (int y=0; y<spr->height(); ++y)
    for (int x=0; x<spr->width(); ++x) {
      const gfx::PointF c = lattice_cell_center(spr->lattice(), gfx::Point(x, y));
      put_pixel(img.get(), x, y, paint(c.x, c.y, gfx::Point(x, y)));
    }
  return img;
}

// A layer with one painted cel per frame. "frames" painters are used in
// turn; one painter gives a single cel linked to every frame.
LayerImage* addLayer(Sprite* spr, const char* name, const std::vector<Painter>& frames, int opacity = 255)
{
  auto layer = new LayerImage(spr);
  layer->setName(name);
  layer->setOpacity(opacity);
  spr->folder()->addLayer(layer);
  std::shared_ptr<Cel> first;
  for (frame_t f=0; f<spr->totalFrames(); ++f) {
    if (frames.size() == 1 && first) {
      auto link = Cel::createLink(first);
      link->setFrame(f);
      layer->addCel(link);
    }
    else {
      auto cel = std::make_shared<Cel>(f, paintImage(spr, frames[f % frames.size()]));
      layer->addCel(cel);
      if (!first)
        first = cel;
    }
  }
  return layer;
}

void addTag(Sprite* spr, const char* name, frame_t from, frame_t to, AniDir dir)
{
  auto tag = new FrameTag(from, to);
  tag->setName(name);
  tag->setAniDir(dir);
  spr->frameTags().add(tag);
}

// Deterministic smooth noise from a few sine waves, about -1..1.
double waves(double x, double y)
{
  return (std::sin(x*0.23 + 1.3) + std::sin(y*0.31 - 0.7) +
          std::sin((x + y)*0.17 + 2.1) + std::sin((x - y)*0.11 + 0.4)) / 4.0;
}

color_t shade(int r, int g, int b, double k)
{
  auto c = [k](int v){ return std::max(0, std::min(255, int(std::lround(v*k)))); };
  return rgba(c(r), c(g), c(b), 255);
}

// ---------------------------------------------------------------- slime

// Trixel character: a slime that bounces (squash and stretch).
std::unique_ptr<Sprite> slime()
{
  const int W = 43, H = 19, F = 6;
  auto spr = newSprite(Lattice(CellShape::Triangle), W, H, F);
  const double cx = (W + 1) / 2.0, floor = H * std::sqrt(3.0) - 1.0;
  static const double squash[F] = { 1.00, 1.12, 1.25, 1.12, 1.00, 0.86 };
  static const double lift[F] = { 0.0, 0.0, 0.0, 0.0, 2.5, 5.5 };
  std::vector<Painter> body, shadow;
  for (int f=0; f<F; ++f) {
    const double rx = 13.0 * squash[f], ry = 11.5 / squash[f];
    const double cy = floor - ry - lift[f];
    body.push_back([=](double x, double y, const gfx::Point& c) -> color_t {
      // Dome: a half ellipse on top of a flat bottom.
      const double dx = (x - cx) / rx, dy = (y - cy) / ry;
      const bool inside = (y <= cy) ? (dx*dx + dy*dy <= 1.0)
                                    : (std::abs(dx) <= std::sqrt(std::max(0.0, 1.0 - dy*dy*0.25)) && y <= cy + ry);
      if (!inside)
        return 0;
      // Eyes, mouth and a highlight.
      const double ex = std::abs(x - cx) - 4.5*squash[f], ey = y - (cy - 1.5);
      if (ex*ex + ey*ey*1.4 < 5.0)
        return (ex < 0.2 && ey < -0.6) ? rgba(250, 250, 255, 255): rgba(30, 24, 48, 255);
      const double mx = (x - cx) / 3.0, my = y - (cy + 3.0);
      if (std::abs(mx) < 1.0 && my > -0.2 && my < 1.6 - mx*mx*1.4)
        return rgba(120, 30, 60, 255);
      const double hx = x - (cx - rx*0.5), hy = y - (cy - ry*0.55);
      if (hx*hx + hy*hy*2.0 < 5.0)
        return rgba(235, 255, 225, 255);
      // Light from the top left; up and down triangles give facets.
      const double light = 1.05 - 0.35*((x - cx)/rx + (y - cy)/ry) * 0.5;
      const bool up = ((c.x + c.y) & 1) == 0;
      return shade(90, 200, 110, light * (up ? 1.0: 0.92));
    });
    shadow.push_back([=](double x, double y, const gfx::Point&) -> color_t {
      const double dx = (x - cx) / (rx * (1.0 - lift[f]*0.06)), dy = (y - floor) / 1.6;
      return (dx*dx + dy*dy <= 1.0) ? rgba(20, 30, 40, 110): 0;
    });
  }
  addLayer(spr.get(), "shadow", shadow);
  addLayer(spr.get(), "body", body);
  for (frame_t f=0; f<F; ++f)
    spr->setFrameDuration(f, f < 3 ? 90: 120);
  addTag(spr.get(), "bounce", 0, F-1, AniDir::FORWARD);
  addTag(spr.get(), "squash", 0, 2, AniDir::PING_PONG);
  return spr;
}

// --------------------------------------------------------- mountain lake

// Trixel landscape: sky, two mountain ranges and a lake with ripples.
// 63 x 18 cells: the splash image of the editor at scale 5.
std::unique_ptr<Sprite> mountainLake()
{
  const int W = 63, H = 18, F = 4;
  auto spr = newSprite(Lattice(CellShape::Triangle), W, H, F);
  const double sh = H * std::sqrt(3.0), horizon = sh * 0.62;
  auto ridge = [](double x, double base, double amp, double phase) {
    // Peaks as straight slopes, which suit triangles.
    const double t = std::fmod(x * 0.09 + phase, 2.0);
    const double tri = (t < 1.0 ? t: 2.0 - t);
    return base - amp * tri - 2.0*std::sin(x*0.21 + phase*3.0);
  };
  auto mountains = [=](double x, double y, const gfx::Point& c) -> color_t {
    if (y > horizon)
      return 0;
    const double far = ridge(x, horizon - 4.0, 11.0, 0.4);
    const double nearR = ridge(x + 17.0, horizon + 1.0, 8.0, 1.3);
    const bool up = ((c.x + c.y) & 1) == 0;
    if (y >= nearR)
      return shade(70, 96, 88, up ? 1.0: 0.85);
    if (y >= far) {
      if (y < far + 2.5)
        return shade(236, 240, 250, up ? 1.0: 0.9);   // snow
      return shade(110, 120, 160, up ? 1.0: 0.86);
    }
    return 0;
  };
  auto sky = [=](double x, double y, const gfx::Point&) -> color_t {
    if (y > horizon)
      return 0;
    const double sx = x - W*0.72, sy = y - horizon*0.35;
    if (sx*sx + sy*sy < 16.0)
      return rgba(255, 236, 160, 255);
    const int band = int(y / horizon * 5.0);          // banded gradient
    static const color_t bands[] = { rgba(60, 90, 170, 255), rgba(80, 120, 190, 255),
      rgba(110, 150, 205, 255), rgba(150, 180, 215, 255), rgba(200, 200, 210, 255), rgba(230, 200, 190, 255) };
    return bands[std::min(band, 5)];
  };
  std::vector<Painter> lake;
  for (int f=0; f<F; ++f) {
    lake.push_back([=](double x, double y, const gfx::Point& c) -> color_t {
      if (y <= horizon)
        return 0;
      // A calm, darker mirror of the land and sky, with moving highlights.
      const double my = 2.0*horizon - y;
      color_t m = mountains(x, my, c);
      if (!m)
        m = sky(x, my, c);
      const bool glint = std::sin(x*0.45 + c.y*1.9 - f*kPi/2.0) > 0.93;
      if (glint)
        return rgba(215, 230, 245, 255);
      return shade(rgba_getr(m)*0.55 + 15, rgba_getg(m)*0.65 + 25, rgba_getb(m)*0.75 + 45, 1.0);
    });
  }
  addLayer(spr.get(), "sky", { sky });
  addLayer(spr.get(), "mountains", { mountains });
  addLayer(spr.get(), "lake", lake);
  for (frame_t f=0; f<F; ++f)
    spr->setFrameDuration(f, 160);
  addTag(spr.get(), "ripple", 0, F-1, AniDir::FORWARD);
  return spr;
}

// --------------------------------------------------------------- hex map

// Hexel tile map: terrain from smooth noise, with a markers layer.
std::unique_ptr<Sprite> hexMap()
{
  const int W = 20, H = 12;
  auto spr = newSprite(Lattice(CellShape::Hexagon), W, H, 1);
  auto terrain = [](double x, double y, const gfx::Point&) -> color_t {
    const double h = waves(x*0.55, y*0.55) + 0.15;
    if (h < -0.25) return rgba(40, 80, 160, 255);    // deep water
    if (h < -0.05) return rgba(60, 120, 200, 255);   // water
    if (h <  0.05) return rgba(225, 205, 140, 255);  // sand
    if (h <  0.30) return rgba(110, 175, 80, 255);   // grass
    if (h <  0.48) return rgba(50, 120, 60, 255);    // forest
    if (h <  0.62) return rgba(130, 120, 110, 255);  // rock
    return rgba(240, 245, 250, 255);                 // snow
  };
  auto markers = [](double, double, const gfx::Point& c) -> color_t {
    static const gfx::Point towns[] = { {4, 3}, {11, 7}, {16, 2} };
    for (auto& t : towns)
      if (c == t)
        return rgba(200, 40, 40, 255);
    return 0;
  };
  addLayer(spr.get(), "terrain", { terrain });
  addLayer(spr.get(), "markers", { markers });
  return spr;
}

// ------------------------------------------------------------------- gem

// Vertical-lattice icon: a cut gem with straight left and right edges,
// and a sparkle that moves over it.
std::unique_ptr<Sprite> gem()
{
  const int W = 16, H = 27, F = 4;
  auto spr = newSprite(Lattice(CellShape::Triangle, LatticeOrientation::Vertical), W, H, F);
  const gfx::SizeF size = lattice_canvas_size(spr->lattice(), W, H);
  const double cx = size.w / 2.0, cy = size.h / 2.0;
  std::vector<Painter> frames;
  for (int f=0; f<F; ++f) {
    frames.push_back([=](double x, double y, const gfx::Point& c) -> color_t {
      const double dx = x - cx, dy = y - cy;
      // Hexagon with points left and right.
      const double s3 = std::sqrt(3.0) / 2.0;
      const double R = std::min(cx, cy / s3) - 0.6;
      const double r = std::max(std::abs(dy) / s3, std::abs(dx) + std::abs(dy) / (2.0*s3));
      if (r > R)
        return 0;
      const bool left = ((c.x + c.y) & 1) == 0;
      const double a = std::atan2(dy, dx);
      const int facet = int(std::floor((a + kPi) / (kPi/3.0))) % 6;
      static const double light[6] = { 0.80, 0.95, 1.10, 1.20, 1.00, 0.70 };
      double k = light[facet] * (r < R*0.5 ? 1.15: 1.0) * (left ? 1.0: 0.9);
      // Sparkle: a bright band that moves across.
      if (std::abs(dx + dy*0.6 - (f - 1.5) * 4.0) < 1.1)
        k = 1.55;
      return shade(80, 170, 230, k);
    });
  }
  addLayer(spr.get(), "gem", frames);
  for (frame_t f=0; f<F; ++f)
    spr->setFrameDuration(f, f == 0 ? 600: 90);
  addTag(spr.get(), "sparkle", 0, F-1, AniDir::FORWARD);
  return spr;
}

} // anonymous namespace

std::vector<Fixture> make_examples()
{
  std::vector<Fixture> list;
  list.push_back({ "slime", "Trixel character: bounce and squash animation tags, shadow layer", slime() });
  list.push_back({ "mountain_lake", "Trixel landscape: sky, mountains and an animated lake (the editor splash)", mountainLake() });
  list.push_back({ "hex_map", "Hexel tile map: terrain and a markers layer", hexMap() });
  list.push_back({ "gem", "Vertical trixels: a cut gem icon with a sparkle animation", gem() });
  return list;
}

} // namespace trisprite
