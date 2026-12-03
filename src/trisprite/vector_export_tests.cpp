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
#include "doc/hex_geometry.h"
#include "doc/image.h"
#include "doc/layer.h"
#include "doc/primitives.h"
#include "doc/sprite.h"
#include "doc/trixel_geometry.h"
#include "trisprite/raster_export.h"
#include "trisprite/vector_export.h"

#include <cmath>
#include <cstring>
#include <memory>
#include <random>

using namespace doc;
using namespace trisprite;

namespace {

// Few colors, so same-color regions join, wrap around holes and touch
// at single vertices.
std::unique_ptr<Sprite> randomSprite(CellShape shape, int w, int h, std::mt19937& rng)
{
  std::unique_ptr<Sprite> spr(Sprite::createBasicSprite(IMAGE_RGB, w, h, 256));
  spr->setCellShape(shape);
  Image* img = spr->folder()->getFirstLayer()->cel(0)->image();
  const color_t colors[] = { 0, rgba(200, 30, 30, 255), rgba(30, 200, 30, 255), rgba(30, 30, 200, 128) };
  for (int y=0; y<h; ++y)
    for (int x=0; x<w; ++x)
      put_pixel(img, x, y, colors[rng() % 4]);
  return spr;
}

std::vector<gfx::PointF> cellWorldPolygon(CellShape shape, int x, int y)
{
  std::vector<gfx::PointF> out;
  if (shape == CellShape::Triangle) {
    gfx::Point v[3];
    trixel::cellVertices(gfx::Point(x, y), v);
    for (auto& p : v) out.push_back(trixel::vertexToWorld(p));
  }
  else if (shape == CellShape::Hexagon) {
    gfx::Point v[6];
    hex::cellVertices(gfx::Point(x, y), v);
    for (auto& p : v) out.push_back(trixel::vertexToWorld(p));
  }
  else
    out = { { double(x), double(y) }, { x+1.0, double(y) }, { x+1.0, y+1.0 }, { double(x), y+1.0 } };
  return out;
}

gfx::Point cellAtWorld(CellShape shape, const gfx::PointF& p)
{
  switch (shape) {
    case CellShape::Triangle: return trixel::cellAt(p);
    case CellShape::Hexagon: return hex::cellAt(p);
    default: return gfx::Point(int(std::floor(p.x)), int(std::floor(p.y)));
  }
}

bool insideEvenOdd(const std::vector<std::vector<gfx::PointF>>& loops, const gfx::PointF& q)
{
  bool inside = false;
  for (auto& loop : loops)
    for (size_t i=0, j=loop.size()-1; i<loop.size(); j=i++) {
      const gfx::PointF& a = loop[i];
      const gfx::PointF& b = loop[j];
      if ((a.y > q.y) != (b.y > q.y) &&
          q.x < (b.x - a.x) * (q.y - a.y) / (b.y - a.y) + a.x)
        inside = !inside;
    }
  return inside;
}

} // anonymous namespace

TEST(VectorExport, RegionsCoverExactlyTheirCells)
{
  std::mt19937 rng(7);
  for (CellShape shape : { CellShape::Triangle, CellShape::Hexagon, CellShape::Square }) {
    for (int iter=0; iter<6; ++iter) {
      auto spr = randomSprite(shape, 3 + rng() % 12, 2 + rng() % 9, rng);
      ImageRef cells = compose_frame(spr.get(), 0);
      for (bool merge : { true, false }) {
        auto regions = color_regions(spr.get(), 0, merge);
        if (merge)
          for (size_t r=1; r<regions.size(); ++r)
            EXPECT_LT(regions[r-1].color, regions[r].color);

        // Sample the centroid of each cell and points close to its corners.
        for (int y=0; y<spr->height(); ++y)
          for (int x=0; x<spr->width(); ++x) {
            const color_t expected = get_pixel(cells.get(), x, y);
            auto poly = cellWorldPolygon(shape, x, y);
            gfx::PointF cen(0, 0);
            for (auto& p : poly) { cen.x += p.x / poly.size(); cen.y += p.y / poly.size(); }
            std::vector<gfx::PointF> samples = { cen };
            for (auto& p : poly)
              samples.push_back(gfx::PointF(cen.x + 0.9 * (p.x - cen.x), cen.y + 0.9 * (p.y - cen.y)));
            for (auto& q : samples) {
              int hits = 0;
              for (auto& r : regions)
                if (insideEvenOdd(r.loops, q)) {
                  ++hits;
                  EXPECT_EQ(expected, r.color) << "shape " << int(shape) << " cell " << x << "," << y;
                }
              EXPECT_EQ(rgba_geta(expected) ? 1: 0, hits)
                << "shape " << int(shape) << " merge " << merge << " cell " << x << "," << y;
            }
          }
      }
    }
  }
}

TEST(VectorExport, MeshFacesAreTheCells)
{
  std::mt19937 rng(11);
  for (CellShape shape : { CellShape::Triangle, CellShape::Hexagon, CellShape::Square }) {
    auto spr = randomSprite(shape, 9, 6, rng);
    ImageRef cells = compose_frame(spr.get(), 0);
    MeshOptions opts;
    opts.scale = 2.5;
    Mesh mesh = build_mesh(spr.get(), 0, opts);

    int visible = 0;
    for (int y=0; y<6; ++y)
      for (int x=0; x<9; ++x)
        visible += (rgba_geta(get_pixel(cells.get(), x, y)) ? 1: 0);
    const int perCell = (shape == CellShape::Hexagon ? 6: shape == CellShape::Square ? 2: 1);
    ASSERT_EQ(size_t(visible * perCell * 3), mesh.indices.size());

    // Undo the pivot, scale and Y flip to get world coordinates back.
    gfx::SizeF ws = (shape == CellShape::Triangle ? trixel::canvasSize(9, 6):
                     shape == CellShape::Hexagon ? hex::canvasSize(9, 6): gfx::SizeF(9, 6));
    auto world = [&](uint32_t v) {
      return gfx::PointF(mesh.positions[v*3] / opts.scale + ws.w/2, ws.h/2 - mesh.positions[v*3+1] / opts.scale);
    };
    const double triArea = (shape == CellShape::Square ? 0.5: std::sqrt(3.0));  // edge 2
    for (size_t f=0; f<mesh.indices.size(); f+=3) {
      const uint32_t i0 = mesh.indices[f], i1 = mesh.indices[f+1], i2 = mesh.indices[f+2];
      // Counter-clockwise in output space (Y up).
      const float* a = &mesh.positions[i0*3];
      const float* b = &mesh.positions[i1*3];
      const float* c = &mesh.positions[i2*3];
      const double cross = (b[0]-a[0]) * (c[1]-a[1]) - (b[1]-a[1]) * (c[0]-a[0]);
      EXPECT_GT(cross, 0);
      EXPECT_NEAR(triArea * opts.scale * opts.scale, cross / 2, 1e-3);

      gfx::PointF wa = world(i0), wb = world(i1), wc = world(i2);
      gfx::PointF cen((wa.x + wb.x + wc.x) / 3, (wa.y + wb.y + wc.y) / 3);
      const gfx::Point cell = mesh.cellOfFace[f/3];
      EXPECT_EQ(cell, cellAtWorld(shape, cen)) << "face " << f/3;
      const color_t expected = get_pixel(cells.get(), cell.x, cell.y);
      EXPECT_EQ(expected, mesh.colors[i0]);
      EXPECT_EQ(expected, mesh.colors[i1]);
      EXPECT_EQ(expected, mesh.colors[i2]);
    }
  }
}

TEST(VectorExport, FileStructure)
{
  std::mt19937 rng(3);
  auto spr = randomSprite(CellShape::Triangle, 6, 4, rng);
  const size_t faces = build_mesh(spr.get(), 0).indices.size() / 3;

  // OBJ: three unshared vertices and one face line per triangle.
  std::string obj = export_obj(spr.get(), 0);
  size_t vLines = 0, fLines = 0;
  for (size_t p=0; p<obj.size(); p=obj.find('\n', p)+1) {
    vLines += (obj.compare(p, 2, "v ") == 0);
    fLines += (obj.compare(p, 2, "f ") == 0);
  }
  EXPECT_EQ(3 * faces, vLines);
  EXPECT_EQ(faces, fLines);

  // GLB: header, JSON chunk, BIN chunk, lengths that add up.
  std::string glb = export_gltf(spr.get(), 0, true);
  auto u32 = [&glb](size_t at) {
    uint32_t v; std::memcpy(&v, glb.data() + at, 4); return v;
  };
  ASSERT_GE(glb.size(), 28u);
  EXPECT_EQ(0x46546C67u, u32(0));
  EXPECT_EQ(2u, u32(4));
  EXPECT_EQ(glb.size(), u32(8));
  const uint32_t jsonLen = u32(12);
  EXPECT_EQ(0x4E4F534Au, u32(16));
  EXPECT_EQ(0u, jsonLen % 4);
  EXPECT_EQ('{', glb[20]);
  EXPECT_EQ(0x004E4942u, u32(20 + jsonLen + 4));
  EXPECT_EQ(glb.size(), 20 + jsonLen + 8 + u32(20 + jsonLen));

  // .gltf: embedded buffer with a palette texture; the transparent
  // color needs blending.
  std::string gltf = export_gltf(spr.get(), 0, false);
  EXPECT_NE(std::string::npos, gltf.find("data:application/octet-stream;base64,"));
  EXPECT_NE(std::string::npos, gltf.find("\"BLEND\""));
  EXPECT_NE(std::string::npos, gltf.find("\"TEXCOORD_0\""));
  EXPECT_NE(std::string::npos, gltf.find("\"image/png\""));
  EXPECT_EQ(std::string::npos, gltf.find("\"COLOR_0\""));

  MeshOptions vc;
  vc.gltfVertexColors = true;
  std::string gltfVc = export_gltf(spr.get(), 0, false, vc);
  EXPECT_NE(std::string::npos, gltfVc.find("\"COLOR_0\""));
  EXPECT_EQ(std::string::npos, gltfVc.find("\"images\""));

  // An empty sprite still gives a valid file, without a mesh.
  std::unique_ptr<Sprite> empty(Sprite::createBasicSprite(IMAGE_RGB, 4, 4, 256));
  empty->setCellShape(CellShape::Triangle);
  clear_image(empty->folder()->getFirstLayer()->cel(0)->image(), 0);
  EXPECT_EQ(std::string::npos, export_gltf(empty.get(), 0, false).find("\"meshes\""));
  std::string emptyGlb = export_gltf(empty.get(), 0, true);
  uint32_t emptyJsonLen;
  std::memcpy(&emptyJsonLen, emptyGlb.data() + 12, 4);
  EXPECT_EQ(emptyGlb.size(), 20 + emptyJsonLen);   // no BIN chunk
  EXPECT_EQ(std::string::npos, export_svg(empty.get(), 0).find("<path"));
}

int main(int argc, char** argv)
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
