// TriSprite
// Copyright (c) 2026 TriSprite contributors
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "trisprite/cells_json.h"

#include "doc/blend_mode.h"
#include "doc/cel.h"
#include "doc/frame_tag.h"
#include "doc/hex_geometry.h"
#include "doc/image.h"
#include "doc/layer.h"
#include "doc/palette.h"
#include "doc/primitives.h"
#include "doc/sprite.h"
#include "trisprite/common.h"
#include "trisprite/json_writer.h"

#include <algorithm>
#include <map>
#include <stdexcept>
#include <vector>

namespace trisprite {

using namespace doc;

namespace {

void writePairs(JsonWriter& w, const std::vector<std::pair<int,int>>& pts)
{
  w.beginArray(true);
  for (auto& p : pts) {
    w.beginArray(true);
    w.value(p.first);
    w.value(p.second);
    w.endArray();
  }
  w.endArray();
}

void writeGeometry(JsonWriter& w, const Sprite* sprite)
{
  const Lattice lattice = sprite->lattice();
  const CellShape shape = lattice.shape;
  const char* shapeName = cell_shape_name(shape);
  if (!shapeName)
    throw std::runtime_error("Unsupported cell shape");

  // Vertical lattice: the horizontal templates with X and Y swapped.
  // Outlines are also reversed, so they stay clockwise on screen.
  const bool vertical = lattice.isVertical();
  using Pairs = std::vector<std::pair<int,int>>;
  auto sw = [vertical](Pairs p, bool outline = false) {
    if (vertical) {
      for (auto& q : p)
        std::swap(q.first, q.second);
      if (outline)
        std::reverse(p.begin(), p.end());
    }
    return p;
  };
  const char* vertexToWorld = (vertical ? "[i * rowHeight, j]": "[i, j * rowHeight]");

  w.key("geometry").beginObject();
  w.field("cellShape", shapeName);
  w.field("lattice", lattice_name(lattice));

  if (shape == CellShape::Triangle) {
    w.field("orientationRule", vertical ? "left when (x + y) is even":
                                          "up when (x + y) is even");
    w.field("vertexToWorld", vertexToWorld);
    w.field("edgeLength", 2);
    w.field("rowHeight", trixel::kRowHeight);

    gfx::Point up[3], down[3];
    trixel::cellVertices(gfx::Point(0, 0), up);
    trixel::cellVertices(gfx::Point(1, 0), down);
    w.key("vertices").beginObject();
    w.key(vertical ? "left": "up");
    writePairs(w, sw({ {up[0].x, up[0].y}, {up[1].x, up[1].y}, {up[2].x, up[2].y} }, true));
    w.key(vertical ? "right": "down");
    // Offsets relative to the cell (x, y): subtract the (1, 0) origin.
    writePairs(w, sw({ {down[0].x-1, down[0].y}, {down[1].x-1, down[1].y}, {down[2].x-1, down[2].y} }, true));
    w.endObject();

    w.key("neighbors").beginObject();
    w.key(vertical ? "left": "up");
    writePairs(w, sw({ {-1, 0}, {1, 0}, {0, 1} }));
    w.key(vertical ? "right": "down");
    writePairs(w, sw({ {-1, 0}, {1, 0}, {0, -1} }));
    w.endObject();

    gfx::SizeF sz = lattice_canvas_size(lattice, sprite->width(), sprite->height());
    w.key("bounds").beginObject(true);
    w.field("x", 0); w.field("y", 0);
    w.field("width", sz.w); w.field("height", sz.h);
    w.endObject();
    w.key("pivot").beginObject(true);
    w.field("x", sz.w/2); w.field("y", sz.h/2);
    w.field("source", "canvas-center");
    w.endObject();
  }
  else if (shape == CellShape::Hexagon) {
    w.field("centerRule", vertical ? "center vertex of (x, y) = (2x + (y & 1) + 1, 3y + 2)":
                                     "center vertex of (x, y) = (3x + 2, 2y + (x & 1) + 1)");
    w.field("vertexToWorld", vertexToWorld);
    w.field("edgeLength", 2);
    w.field("rowHeight", trixel::kRowHeight);

    // Templates relative to the centre vertex.
    gfx::Point v[6], t[6];
    const gfx::Point c = hex::centerVertex(gfx::Point(0, 0));
    hex::cellVertices(gfx::Point(0, 0), v);
    hex::trixelsOfHex(gfx::Point(0, 0), t);
    Pairs vs, ts;
    for (int k=0; k<6; ++k) {
      vs.push_back({ v[k].x - c.x, v[k].y - c.y });
      ts.push_back({ t[k].x - c.x, t[k].y - c.y });
    }
    w.key("vertices").beginObject();
    w.key("hexagon");
    writePairs(w, sw(vs, true));
    w.endObject();
    // The 6 trixels of each hexel (cell = centre + offset), for
    // converting hexel art to trixel art.
    w.key("trixels").beginObject();
    w.key("hexagon");
    writePairs(w, sw(ts));
    w.endObject();

    w.key("neighbors").beginObject();
    for (int parity=0; parity<2; ++parity) {
      gfx::Point n[6];
      hex::cellNeighbours(gfx::Point(parity, 0), n);
      Pairs ns;
      for (auto& p : n)
        ns.push_back({ p.x - parity, p.y });
      if (vertical)
        w.key(parity ? "oddRow": "evenRow");
      else
        w.key(parity ? "oddColumn": "evenColumn");
      writePairs(w, sw(ns));
    }
    w.endObject();

    gfx::SizeF sz = lattice_canvas_size(lattice, sprite->width(), sprite->height());
    w.key("bounds").beginObject(true);
    w.field("x", 0); w.field("y", 0);
    w.field("width", sz.w); w.field("height", sz.h);
    w.endObject();
    w.key("pivot").beginObject(true);
    w.field("x", sz.w/2); w.field("y", sz.h/2);
    w.field("source", "canvas-center");
    w.endObject();
  }
  else {
    w.field("vertexToWorld", "[i, j]");
    w.field("edgeLength", 1);
    w.field("rowHeight", 1.0);
    w.key("vertices").beginObject();
    w.key("square");
    writePairs(w, { {0, 0}, {1, 0}, {1, 1}, {0, 1} });
    w.endObject();
    w.key("neighbors").beginObject();
    w.key("square");
    writePairs(w, { {-1, 0}, {1, 0}, {0, -1}, {0, 1} });
    w.endObject();
    w.key("bounds").beginObject(true);
    w.field("x", 0); w.field("y", 0);
    w.field("width", sprite->width()); w.field("height", sprite->height());
    w.endObject();
    w.key("pivot").beginObject(true);
    w.field("x", sprite->width()/2.0); w.field("y", sprite->height()/2.0);
    w.field("source", "canvas-center");
    w.endObject();
  }
  w.endObject();
}

} // anonymous namespace

std::string export_cells_json(const Sprite* sprite)
{
  const PixelFormat format = sprite->pixelFormat();
  const bool indexed = (format == IMAGE_INDEXED);
  JsonWriter w;

  w.beginObject();
  w.field("format", "trisprite-cells");
  w.field("formatVersion", kCellsJsonVersion);
  writeGeometry(w, sprite);
  w.field("width", sprite->width());
  w.field("height", sprite->height());
  w.field("colorMode", indexed ? "indexed": "rgba");

  // Collect cel data first, so the color table is known before cells.
  struct CelInfo { const CelData* data; const LayerImage* layer; };
  std::vector<CelInfo> celData;
  std::map<const CelData*, int> celIds;
  struct FrameCel { int layer; int data; };
  std::vector<std::vector<FrameCel>> frameCels(sprite->totalFrames());

  w.key("layers").beginArray();
  for_each_layer(sprite->folder(), [&](const Layer* layer, int index, int parent) {
    w.beginObject(true);
    w.field("name", layer->name());
    w.field("type", layer->isFolder() ? "folder": "image");
    w.field("parent", parent);
    w.field("visible", layer->isVisible());
    if (layer->isImage()) {
      auto img = static_cast<const LayerImage*>(layer);
      w.field("opacity", img->opacity());
      w.field("blendMode", blend_mode_to_string(img->blendMode()));
      w.field("background", img->isBackground());
      for (auto it=img->getCelBegin(); it!=img->getCelEnd(); ++it) {
        const CelData* d = (*it)->data();
        auto found = celIds.find(d);
        int id;
        if (found == celIds.end()) {
          id = int(celData.size());
          celIds[d] = id;
          celData.push_back({ d, img });
        }
        else
          id = found->second;
        frameCels[(*it)->frame()].push_back({ index, id });
      }
    }
    w.endObject();
  });
  w.endArray();

  // Color table. Indexed sprites keep their palette indices, so the
  // palette can be swapped at run time. Other modes get a table of the
  // colors that are used.
  std::map<color_t, int> colorIndex;
  std::vector<color_t> colors;
  auto rgbaOf = [&](color_t c) -> color_t {
    if (format == IMAGE_GRAYSCALE)
      return rgba(graya_getv(c), graya_getv(c), graya_getv(c), graya_geta(c));
    return c;
  };

  struct Cell { int x, y, c; };
  std::vector<std::vector<Cell>> cells(celData.size());
  for (size_t id=0; id<celData.size(); ++id) {
    const CelData* d = celData[id].data;
    const Image* img = d->image();
    for (int y=0; y<img->height(); ++y) {
      for (int x=0; x<img->width(); ++x) {
        color_t v = get_pixel(img, x, y);
        int value;
        if (indexed) {
          // The renderer never draws the transparent index, not even
          // on background layers.
          if (v == sprite->transparentColor())
            continue;
          value = int(v);
        }
        else {
          color_t c = rgbaOf(v);
          if (rgba_geta(c) == 0)
            continue;
          auto it = colorIndex.find(c);
          if (it == colorIndex.end()) {
            value = int(colors.size());
            colorIndex[c] = value;
            colors.push_back(c);
          }
          else
            value = it->second;
        }
        cells[id].push_back({ x + d->position().x, y + d->position().y, value });
      }
    }
  }

  if (indexed) {
    w.field("transparentIndex", int(sprite->transparentColor()));
    w.key("palettes").beginArray();
    for (const auto& pal : sprite->getPalettes()) {
      w.beginObject();
      w.field("frame", int(pal->frame()));
      w.key("colors").beginArray(true);
      for (int i=0; i<pal->size(); ++i)
        w.value(color_to_hex(pal->entry(i)));
      w.endArray();
      w.endObject();
    }
    w.endArray();
  }
  else {
    w.key("colors").beginArray(true);
    for (color_t c : colors)
      w.value(color_to_hex(c));
    w.endArray();
  }

  w.key("tags").beginArray();
  for (const FrameTag* tag : sprite->frameTags()) {
    w.beginObject(true);
    w.field("name", tag->name());
    w.field("from", int(tag->fromFrame()));
    w.field("to", int(tag->toFrame()));
    w.field("direction", ani_dir_name(tag->aniDir()));
    w.endObject();
  }
  w.endArray();

  w.key("frames").beginArray();
  for (frame_t f=0; f<sprite->totalFrames(); ++f) {
    w.beginObject();
    w.field("duration", sprite->frameDuration(f));
    w.key("cels").beginArray();
    for (const FrameCel& fc : frameCels[f]) {
      w.beginObject(true);
      w.field("layer", fc.layer);
      w.field("data", fc.data);
      w.field("opacity", celData[fc.data].data->opacity());
      w.endObject();
    }
    w.endArray();
    w.endObject();
  }
  w.endArray();

  // Cells in sprite coordinates: [x, y, color]. Transparent cells are
  // left out. Linked cels share one entry.
  w.key("celData").beginArray();
  for (size_t id=0; id<cells.size(); ++id) {
    w.beginObject();
    w.key("cells").beginArray(true);
    for (const Cell& c : cells[id]) {
      w.beginArray(true);
      w.value(c.x); w.value(c.y); w.value(c.c);
      w.endArray();
    }
    w.endArray();
    w.endObject();
  }
  w.endArray();

  w.endObject();
  return w.str() + "\n";
}

} // namespace trisprite
