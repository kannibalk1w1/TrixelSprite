// TriSprite
// Copyright (c) 2026 TriSprite contributors
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <gtest/gtest.h>

#include "doc/cel.h"
#include "doc/image.h"
#include "doc/layer.h"
#include "doc/palette.h"
#include "doc/primitives.h"
#include "doc/sprite.h"
#include "trisprite/cells_json.h"

#include "JSON.hpp"

#include <map>
#include <memory>
#include <set>
#include <tuple>

using namespace doc;
using namespace trisprite;

namespace {

JSON::Value& at(JSON::Value& v, const std::string& key)
{
  auto& map = v.object().map;
  auto it = map.find(key);
  if (it == map.end())
    throw std::runtime_error("missing " + key);
  return it->second;
}

int num(JSON::Value& v) { return int(v.number()); }

std::unique_ptr<Sprite> makeSprite(PixelFormat format)
{
  std::unique_ptr<Sprite> spr(Sprite::createBasicSprite(format, 8, 5, 16));
  spr->setCellShape(CellShape::Triangle);
  spr->setTotalFrames(2);
  LayerImage* base = static_cast<LayerImage*>(spr->folder()->getFirstLayer());
  Image* img = base->cel(0)->image();
  if (format == IMAGE_INDEXED) {
    put_pixel(img, 0, 0, 3);
    put_pixel(img, 7, 4, 9);
  }
  else {
    put_pixel(img, 0, 0, rgba(255, 0, 0, 255));
    put_pixel(img, 1, 0, rgba(0, 255, 0, 255));
    put_pixel(img, 7, 4, rgba(255, 0, 0, 255));
  }

  // Second layer: cel with an offset, linked into frame 1.
  auto top = new LayerImage(spr.get());
  top->setName("top");
  spr->folder()->addLayer(top);
  ImageRef small(Image::create(format, 2, 2));
  clear_image(small.get(), 0);
  put_pixel(small.get(), 1, 1, format == IMAGE_INDEXED ? 5: rgba(1, 2, 3, 200));
  auto cel = std::make_shared<Cel>(0, small);
  cel->setPosition(3, 2);
  top->addCel(cel);
  auto link = Cel::createLink(cel);
  link->setFrame(1);
  top->addCel(link);
  return spr;
}

} // anonymous namespace

TEST(CellsJson, RebuildsEveryTriangleFromTheExportAlone)
{
  auto spr = makeSprite(IMAGE_RGB);
  JSON::Value root = JSON::parse(export_cells_json(spr.get()));

  EXPECT_EQ("trisprite-cells", at(root, "format").string());
  JSON::Value& geo = at(root, "geometry");
  EXPECT_EQ("triangle", at(geo, "cellShape").string());
  const double rowHeight = at(geo, "rowHeight").number();
  EXPECT_DOUBLE_EQ(trixel::kRowHeight, rowHeight);

  // Templates from the JSON only.
  auto tmpl = [&](const char* orient) {
    std::vector<gfx::Point> out;
    for (auto& p : at(at(geo, "vertices"), orient).array())
      out.push_back(gfx::Point(num(p.array()[0]), num(p.array()[1])));
    return out;
  };
  auto up = tmpl("up"), down = tmpl("down");

  JSON::Array& colors = at(root, "colors").array();
  std::set<std::tuple<int,int,std::string>> seen;
  for (auto& d : at(root, "celData").array()) {
    for (auto& c : at(d, "cells").array()) {
      int x = num(c.array()[0]), y = num(c.array()[1]), ci = num(c.array()[2]);
      // Rule from the JSON: up when (x + y) is even.
      const auto& t = ((x + y) % 2 == 0) ? up: down;
      gfx::Point expected[3];
      trixel::cellVertices(gfx::Point(x, y), expected);
      for (int k=0; k<3; ++k)
        EXPECT_EQ(expected[k], gfx::Point(x + t[k].x, y + t[k].y)) << x << "," << y;
      seen.insert({x, y, colors[ci].string()});
    }
  }

  std::set<std::tuple<int,int,std::string>> expected = {
    {0, 0, "#ff0000ff"}, {1, 0, "#00ff00ff"}, {7, 4, "#ff0000ff"},
    {4, 3, "#010203c8"},   // cel (3,2) + image (1,1)
  };
  EXPECT_EQ(expected, seen);
}

TEST(CellsJson, LinkedCelsShareCellData)
{
  auto spr = makeSprite(IMAGE_RGB);
  JSON::Value root = JSON::parse(export_cells_json(spr.get()));
  JSON::Array& frames = at(root, "frames").array();
  ASSERT_EQ(2u, frames.size());
  std::map<int, int> topData;   // frame -> data id of layer 1
  for (int f=0; f<2; ++f)
    for (auto& c : at(frames[f], "cels").array())
      if (num(at(c, "layer")) == 1)
        topData[f] = num(at(c, "data"));
  ASSERT_EQ(2u, topData.size());
  EXPECT_EQ(topData[0], topData[1]);
}

TEST(CellsJson, IndexedKeepsPaletteIndices)
{
  auto spr = makeSprite(IMAGE_INDEXED);
  JSON::Value root = JSON::parse(export_cells_json(spr.get()));
  EXPECT_EQ("indexed", at(root, "colorMode").string());
  EXPECT_EQ(1u, at(root, "palettes").array().size());
  std::set<std::tuple<int,int,int>> seen;
  for (auto& d : at(root, "celData").array())
    for (auto& c : at(d, "cells").array())
      seen.insert({num(c.array()[0]), num(c.array()[1]), num(c.array()[2])});
  std::set<std::tuple<int,int,int>> expected = { {0, 0, 3}, {7, 4, 9}, {4, 3, 5} };
  EXPECT_EQ(expected, seen);
}

TEST(CellsJson, Deterministic)
{
  auto a = makeSprite(IMAGE_RGB);
  auto b = makeSprite(IMAGE_RGB);
  EXPECT_EQ(export_cells_json(a.get()), export_cells_json(b.get()));
}

int main(int argc, char** argv)
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
