// TriSprite
// Copyright (c) 2026 TriSprite contributors
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "trisprite/vector_export.h"

#include "base/base64.h"
#include "doc/hex_geometry.h"
#include "doc/image.h"
#include "doc/image_ref.h"
#include "doc/primitives.h"
#include "doc/sprite.h"
#include "doc/trixel_geometry.h"
#include "trisprite/common.h"
#include "trisprite/json_writer.h"
#include "trisprite/raster_export.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <stdexcept>
#include <utility>

namespace trisprite {

using namespace doc;

namespace {

using LPoint = std::pair<int, int>;   // lattice vertex (i, j)

// Outline of a cell as lattice vertices, clockwise on screen.
std::vector<LPoint> cellPolygon(const Lattice& lattice, int x, int y)
{
  std::vector<LPoint> out;
  if (lattice.isSquare())
    return { { x, y }, { x+1, y }, { x+1, y+1 }, { x, y+1 } };
  for (auto& p : cell_outline(lattice, gfx::Point(x, y)))
    out.push_back({ p.x, p.y });
  return out;
}

// Triangles that cover a cell, as lattice vertices.
std::vector<std::array<LPoint, 3>> cellTriangles(const Lattice& lattice, int x, int y)
{
  std::vector<std::array<LPoint, 3>> out;
  switch (lattice.shape) {
    case CellShape::Triangle: {
      auto v = cellPolygon(lattice, x, y);
      out.push_back({ v[0], v[1], v[2] });
      break;
    }
    case CellShape::Hexagon: {
      // The 6 trixels of the hexel, in the same orientation.
      const Lattice trixels(CellShape::Triangle, lattice.orientation);
      gfx::Point t[6];
      hex::trixelsOfHex(lattice.isVertical() ? swap_xy(gfx::Point(x, y)): gfx::Point(x, y), t);
      for (auto& c : t) {
        const gfx::Point cell = (lattice.isVertical() ? swap_xy(c): c);
        auto v = cellPolygon(trixels, cell.x, cell.y);
        out.push_back({ v[0], v[1], v[2] });
      }
      break;
    }
    case CellShape::Square: {
      auto v = cellPolygon(lattice, x, y);
      out.push_back({ v[0], v[1], v[2] });
      out.push_back({ v[0], v[2], v[3] });
      break;
    }
  }
  return out;
}

gfx::PointF toWorld(const Lattice& lattice, const LPoint& p)
{
  if (lattice.isSquare())
    return gfx::PointF(p.first, p.second);
  return lattice_vertex_to_world(lattice, gfx::Point(p.first, p.second));
}

gfx::SizeF worldSize(const Sprite* sprite)
{
  return lattice_canvas_size(sprite->lattice(), sprite->width(), sprite->height());
}

void checkFrame(const Sprite* sprite, frame_t frame)
{
  if (frame < 0 || frame >= sprite->totalFrames())
    throw std::runtime_error("Frame out of range");
}

// Joins undirected edges into closed loops. Every vertex of a region
// outline has an even number of edges, so the walk always closes.
std::vector<std::vector<LPoint>> chainLoops(const std::vector<std::pair<LPoint, LPoint>>& edges)
{
  std::map<LPoint, std::vector<int>> at;
  for (int e=0; e<int(edges.size()); ++e) {
    at[edges[e].first].push_back(e);
    at[edges[e].second].push_back(e);
  }
  std::vector<bool> used(edges.size(), false);
  std::vector<std::vector<LPoint>> loops;
  for (int start=0; start<int(edges.size()); ++start) {
    if (used[start])
      continue;
    used[start] = true;
    std::vector<LPoint> loop = { edges[start].first };
    LPoint cur = edges[start].second;
    while (cur != loop.front()) {
      loop.push_back(cur);
      int next = -1;
      for (int e : at[cur])
        if (!used[e]) { next = e; break; }
      if (next < 0)
        throw std::runtime_error("Open region outline");
      used[next] = true;
      cur = (edges[next].first == cur ? edges[next].second: edges[next].first);
    }

    // Remove vertices in the middle of straight runs.
    std::vector<LPoint> simple;
    const int n = int(loop.size());
    for (int k=0; k<n; ++k) {
      const LPoint& a = loop[(k+n-1) % n];
      const LPoint& b = loop[k];
      const LPoint& c = loop[(k+1) % n];
      const long cross = long(b.first - a.first) * (c.second - b.second) -
                         long(b.second - a.second) * (c.first - b.first);
      if (cross != 0)
        simple.push_back(b);
    }
    loops.push_back(simple);
  }
  return loops;
}

std::string num(double v)
{
  char buf[64];
  std::snprintf(buf, sizeof(buf), "%.6f", v);
  std::string s = buf;
  s.erase(s.find_last_not_of('0') + 1);
  if (s.back() == '.')
    s.pop_back();
  if (s == "-0")
    s = "0";
  return s;
}

float srgbToLinear(int c8)
{
  const double c = c8 / 255.0;
  return float(c <= 0.04045 ? c / 12.92: std::pow((c + 0.055) / 1.055, 2.4));
}

} // anonymous namespace

std::vector<ColorRegion> color_regions(const Sprite* sprite, frame_t frame, bool mergeRegions)
{
  checkFrame(sprite, frame);
  const Lattice shape = sprite->lattice();
  ImageRef cells = compose_frame(sprite, frame);

  std::vector<ColorRegion> regions;
  auto toWorldLoops = [shape](const std::vector<std::vector<LPoint>>& loops) {
    std::vector<std::vector<gfx::PointF>> out;
    for (auto& loop : loops) {
      out.emplace_back();
      for (auto& p : loop)
        out.back().push_back(toWorld(shape, p));
    }
    return out;
  };

  if (!mergeRegions) {
    for (int y=0; y<cells->height(); ++y)
      for (int x=0; x<cells->width(); ++x) {
        const color_t c = get_pixel(cells.get(), x, y);
        if (rgba_geta(c) == 0)
          continue;
        regions.push_back(ColorRegion{ c, toWorldLoops({ cellPolygon(shape, x, y) }) });
      }
    return regions;
  }

  // Edges of every cell of a color. An edge between two cells of the same
  // color appears twice and cancels, so only the outline stays.
  std::map<color_t, std::map<std::pair<LPoint, LPoint>, int>> edgesByColor;
  for (int y=0; y<cells->height(); ++y)
    for (int x=0; x<cells->width(); ++x) {
      const color_t c = get_pixel(cells.get(), x, y);
      if (rgba_geta(c) == 0)
        continue;
      auto& edges = edgesByColor[c];
      auto poly = cellPolygon(shape, x, y);
      for (size_t k=0; k<poly.size(); ++k) {
        LPoint a = poly[k], b = poly[(k+1) % poly.size()];
        if (b < a) std::swap(a, b);
        auto it = edges.find({ a, b });
        if (it == edges.end())
          edges[{ a, b }] = 1;
        else
          edges.erase(it);
      }
    }

  for (auto& kv : edgesByColor) {
    std::vector<std::pair<LPoint, LPoint>> edges;
    for (auto& e : kv.second)
      edges.push_back(e.first);
    regions.push_back(ColorRegion{ kv.first, toWorldLoops(chainLoops(edges)) });
  }
  return regions;
}

std::string export_svg(const Sprite* sprite, frame_t frame, const SvgOptions& options)
{
  if (options.scale < 1)
    throw std::runtime_error("Scale must be 1 or more");
  const gfx::SizeF ws = worldSize(sprite);
  const auto regions = color_regions(sprite, frame, options.mergeRegions);

  std::string out;
  out += "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
  out += "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" + num(ws.w * options.scale) +
         "\" height=\"" + num(ws.h * options.scale) + "\" viewBox=\"0 0 " + num(ws.w) + " " + num(ws.h) + "\">\n";
  out += "<!-- TriSprite " + std::string(cell_shape_name(sprite->cellShape())) +
         (sprite->lattice().isVertical() ? " vertical": "") + " sprite " +
         std::to_string(sprite->width()) + "x" + std::to_string(sprite->height()) +
         ", frame " + std::to_string(frame) + " -->\n";
  out += "<g fill-rule=\"evenodd\">\n";
  for (const ColorRegion& r : regions) {
    std::string hex = color_to_hex(r.color).substr(0, 7);
    const int a = rgba_geta(r.color);
    out += "<path fill=\"" + hex + "\"";
    if (a < 255)
      out += " fill-opacity=\"" + num(a / 255.0) + "\"";
    else if (options.seamStroke)
      out += " stroke=\"" + hex + "\" stroke-width=\"0.05\" stroke-linejoin=\"round\"";
    out += " d=\"";
    bool firstLoop = true;
    for (auto& loop : r.loops) {
      if (!firstLoop) out += " ";
      firstLoop = false;
      for (size_t k=0; k<loop.size(); ++k)
        out += (k == 0 ? "M": " L") + num(loop[k].x) + " " + num(loop[k].y);
      out += "Z";
    }
    out += "\"/>\n";
  }
  out += "</g>\n</svg>\n";
  return out;
}

Mesh build_mesh(const Sprite* sprite, frame_t frame, const MeshOptions& options)
{
  checkFrame(sprite, frame);
  const Lattice shape = sprite->lattice();
  ImageRef cells = compose_frame(sprite, frame);
  const gfx::SizeF ws = worldSize(sprite);
  const double px = (options.centerPivot ? ws.w / 2: 0.0);
  const double py = (options.centerPivot ? ws.h / 2: 0.0);

  Mesh mesh;
  std::map<std::pair<LPoint, color_t>, uint32_t> vertexIndex;
  for (int y=0; y<cells->height(); ++y)
    for (int x=0; x<cells->width(); ++x) {
      const color_t c = get_pixel(cells.get(), x, y);
      if (rgba_geta(c) == 0)
        continue;
      for (auto tri : cellTriangles(shape, x, y)) {
        // Counter-clockwise in the Y-up output.
        auto out = [&](const LPoint& p) {
          gfx::PointF w = toWorld(shape, p);
          return gfx::PointF((w.x - px) * options.scale, (py - w.y) * options.scale);
        };
        gfx::PointF a = out(tri[0]), b = out(tri[1]), d = out(tri[2]);
        if ((b.x - a.x) * (d.y - a.y) - (b.y - a.y) * (d.x - a.x) < 0)
          std::swap(tri[1], tri[2]);

        for (const LPoint& p : tri) {
          auto key = std::make_pair(p, c);
          auto it = vertexIndex.find(key);
          if (it == vertexIndex.end()) {
            const uint32_t index = uint32_t(mesh.colors.size());
            gfx::PointF o = out(p);
            mesh.positions.insert(mesh.positions.end(), { float(o.x), float(o.y), 0.0f });
            mesh.colors.push_back(c);
            it = vertexIndex.emplace(key, index).first;
          }
          mesh.indices.push_back(it->second);
        }
        mesh.cellOfFace.push_back(gfx::Point(x, y));
      }
    }
  return mesh;
}

std::string export_obj(const Sprite* sprite, frame_t frame, const MeshOptions& options)
{
  const Mesh mesh = build_mesh(sprite, frame, options);
  std::string out = "# TriSprite " + std::string(cell_shape_name(sprite->cellShape())) +
                    (sprite->lattice().isVertical() ? " vertical": "") +
    " sprite " + std::to_string(sprite->width()) + "x" + std::to_string(sprite->height()) +
    ", frame " + std::to_string(frame) + "\n"
    "# One triangle per face, vertex colors (sRGB 0-1) after x y z.\n"
    "o trisprite\n";
  char buf[160];
  for (uint32_t idx : mesh.indices) {
    const float* p = &mesh.positions[idx * 3];
    const color_t c = mesh.colors[idx];
    std::snprintf(buf, sizeof(buf), "v %s %s %s %.6f %.6f %.6f\n",
                  num(p[0]).c_str(), num(p[1]).c_str(), num(p[2]).c_str(),
                  rgba_getr(c) / 255.0, rgba_getg(c) / 255.0, rgba_getb(c) / 255.0);
    out += buf;
  }
  for (size_t f=0; f<mesh.indices.size(); f+=3)
    out += "f " + std::to_string(f+1) + " " + std::to_string(f+2) + " " + std::to_string(f+3) + "\n";
  return out;
}

std::string export_gltf(const Sprite* sprite, frame_t frame, bool binary, const MeshOptions& options)
{
  const Mesh mesh = build_mesh(sprite, frame, options);
  const uint32_t nv = uint32_t(mesh.colors.size());
  const uint32_t ni = uint32_t(mesh.indices.size());
  const bool texture = !options.gltfVertexColors;

  bool translucent = false;
  for (color_t c : mesh.colors)
    translucent |= (rgba_geta(c) < 255);

  // Palette: colors in order of first use, up to 64 per texture row.
  std::map<color_t, int> paletteIndex;
  std::vector<color_t> palette;
  for (color_t c : mesh.colors)
    if (paletteIndex.emplace(c, int(palette.size())).second)
      palette.push_back(c);
  const int texW = std::max(1, std::min(64, int(palette.size())));
  const int texH = std::max(1, (int(palette.size()) + texW - 1) / texW);

  // Binary buffer parts, each 4-byte aligned. Each entry: offset, length,
  // target (0 for none).
  std::vector<uint8_t> bin;
  struct View { uint32_t offset, length; int target; };
  std::vector<View> views;
  auto addView = [&bin, &views](const void* data, size_t size, int target) {
    while (bin.size() % 4) bin.push_back(0);
    const uint8_t* p = static_cast<const uint8_t*>(data);
    views.push_back(View{ uint32_t(bin.size()), uint32_t(size), target });
    bin.insert(bin.end(), p, p + size);
    return int(views.size()) - 1;
  };

  int posView = -1, attrView = -1, idxView = -1, imgView = -1;
  if (ni > 0) {
    posView = addView(mesh.positions.data(), mesh.positions.size() * sizeof(float), 34962);
    std::vector<float> attr;
    if (texture) {
      for (color_t c : mesh.colors) {
        const int k = paletteIndex[c];
        attr.push_back(float((k % texW + 0.5) / texW));
        attr.push_back(float((k / texW + 0.5) / texH));
      }
    }
    else {
      for (color_t c : mesh.colors)
        attr.insert(attr.end(), { srgbToLinear(rgba_getr(c)), srgbToLinear(rgba_getg(c)),
                                  srgbToLinear(rgba_getb(c)), rgba_geta(c) / 255.0f });
    }
    attrView = addView(attr.data(), attr.size() * sizeof(float), 34962);
    idxView = addView(mesh.indices.data(), mesh.indices.size() * sizeof(uint32_t), 34963);
    if (texture) {
      ImageRef img(Image::create(IMAGE_RGB, texW, texH));
      clear_image(img.get(), 0);
      for (size_t k=0; k<palette.size(); ++k)
        put_pixel(img.get(), int(k % texW), int(k / texW), palette[k]);
      const std::vector<uint8_t> png = encode_png(img.get(), true);   // same bytes with any zlib
      imgView = addView(png.data(), png.size(), 0);
    }
  }

  float mn[3] = { 0, 0, 0 }, mx[3] = { 0, 0, 0 };
  for (uint32_t v=0; v<nv; ++v)
    for (int k=0; k<3; ++k) {
      const float f = mesh.positions[v*3 + k];
      mn[k] = (v == 0 ? f: std::min(mn[k], f));
      mx[k] = (v == 0 ? f: std::max(mx[k], f));
    }

  JsonWriter w;
  w.beginObject();
  w.key("asset").beginObject(true);
  w.field("version", "2.0");
  w.field("generator", "TriSprite");
  w.endObject();
  w.key("extensionsUsed").beginArray(true).value("KHR_materials_unlit").endArray();
  w.field("scene", 0);
  w.key("scenes").beginArray().beginObject(true);
  w.key("nodes").beginArray(true).value(0).endArray();
  w.endObject().endArray();

  w.key("nodes").beginArray().beginObject();
  w.field("name", "trisprite");
  if (ni > 0)
    w.field("mesh", 0);
  w.key("extras").beginObject(true);
  w.field("cellShape", cell_shape_name(sprite->cellShape()));
  if (sprite->lattice().isVertical())
    w.field("lattice", lattice_name(sprite->lattice()));
  w.field("width", sprite->width());
  w.field("height", sprite->height());
  w.field("frame", int(frame));
  w.endObject();
  w.endObject().endArray();

  if (ni > 0) {
    w.key("meshes").beginArray().beginObject();
    w.field("name", "trisprite");
    w.key("primitives").beginArray().beginObject();
    w.key("attributes").beginObject(true);
    w.field("POSITION", 0);
    w.field(texture ? "TEXCOORD_0": "COLOR_0", 1);
    w.endObject();
    w.field("indices", 2);
    w.field("material", 0);
    w.field("mode", 4);
    w.endObject().endArray();
    w.endObject().endArray();

    w.key("materials").beginArray().beginObject();
    w.field("name", texture ? "TriSprite palette": "TriSprite vertex colors");
    w.key("pbrMetallicRoughness").beginObject(true);
    w.key("baseColorFactor").beginArray(true).value(1).value(1).value(1).value(1).endArray();
    if (texture) {
      w.key("baseColorTexture").beginObject(true);
      w.field("index", 0);
      w.endObject();
    }
    w.field("metallicFactor", 0);
    w.field("roughnessFactor", 1);
    w.endObject();
    w.field("doubleSided", true);
    w.field("alphaMode", translucent ? "BLEND": "OPAQUE");
    w.key("extensions").beginObject(true);
    w.key("KHR_materials_unlit").beginObject(true).endObject();
    w.endObject();
    w.endObject().endArray();

    if (texture) {
      w.key("textures").beginArray().beginObject(true);
      w.field("sampler", 0);
      w.field("source", 0);
      w.endObject().endArray();
      w.key("samplers").beginArray().beginObject(true);
      w.field("magFilter", 9728);   // NEAREST
      w.field("minFilter", 9728);   // NEAREST, no mipmaps
      w.field("wrapS", 33071);      // CLAMP_TO_EDGE
      w.field("wrapT", 33071);
      w.endObject().endArray();
      w.key("images").beginArray().beginObject(true);
      w.field("name", "palette");
      w.field("bufferView", imgView);
      w.field("mimeType", "image/png");
      w.endObject().endArray();
    }

    w.key("accessors").beginArray();
    w.beginObject(true);
    w.field("bufferView", posView); w.field("componentType", 5126);
    w.field("count", int(nv)); w.field("type", "VEC3");
    w.key("min").beginArray(true).value(double(mn[0])).value(double(mn[1])).value(double(mn[2])).endArray();
    w.key("max").beginArray(true).value(double(mx[0])).value(double(mx[1])).value(double(mx[2])).endArray();
    w.endObject();
    w.beginObject(true);
    w.field("bufferView", attrView); w.field("componentType", 5126);
    w.field("count", int(nv)); w.field("type", texture ? "VEC2": "VEC4");
    w.endObject();
    w.beginObject(true);
    w.field("bufferView", idxView); w.field("componentType", 5125);
    w.field("count", int(ni)); w.field("type", "SCALAR");
    w.endObject();
    w.endArray();

    w.key("bufferViews").beginArray();
    for (const View& v : views) {
      w.beginObject(true);
      w.field("buffer", 0); w.field("byteOffset", int(v.offset)); w.field("byteLength", int(v.length));
      if (v.target)
        w.field("target", v.target);
      w.endObject();
    }
    w.endArray();

    w.key("buffers").beginArray().beginObject(true);
    w.field("byteLength", int(bin.size()));
    if (!binary) {
      base::buffer input(bin.begin(), bin.end());
      std::string b64;
      base::encode_base64(input, b64);
      w.field("uri", "data:application/octet-stream;base64," + b64);
    }
    w.endObject().endArray();
  }
  w.endObject();

  std::string json = w.str() + "\n";
  if (!binary)
    return json;

  // GLB: 12-byte header, JSON chunk (space padded), BIN chunk (zero padded).
  while (json.size() % 4) json += ' ';
  while (bin.size() % 4) bin.push_back(0);
  std::string out;
  auto u32 = [&out](uint32_t v) {
    for (int k=0; k<4; ++k) out += char((v >> (8*k)) & 0xff);
  };
  const bool hasBin = (ni > 0);
  const uint32_t total = 12 + 8 + uint32_t(json.size()) + (hasBin ? 8 + uint32_t(bin.size()): 0);
  u32(0x46546C67); u32(2); u32(total);
  u32(uint32_t(json.size())); u32(0x4E4F534A);
  out += json;
  if (hasBin) {
    u32(uint32_t(bin.size())); u32(0x004E4942);
    out.append(reinterpret_cast<const char*>(bin.data()), bin.size());
  }
  return out;
}

} // namespace trisprite
