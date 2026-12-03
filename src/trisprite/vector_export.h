// TriSprite
// Copyright (c) 2026 TriSprite contributors
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

#pragma once

#include "doc/color.h"
#include "doc/frame.h"
#include "gfx/point.h"

#include <cstdint>
#include <string>
#include <vector>

namespace doc {
  class Sprite;
}

// Vector and mesh exports of one composed frame. Geometry comes straight
// from the cells (exact triangle vertices), never from a raster.
//
// World coordinates are the ones of FILE_FORMAT.md: lattice vertex (i, j)
// is at (i, j*sqrt(3)) for trixel and hexel sprites (edge length 2) and
// at (i, j) for square sprites. Y points down.
namespace trisprite {

  // ---------------------------------------------------------------- SVG

  struct SvgOptions {
    int scale = 16;          // Output pixels per world unit (half an edge).
    bool mergeRegions = true;// One path per color, else one per cell.
    bool seamStroke = true;  // Thin stroke on opaque paths (hides seams).
  };

  // A filled area of one color: closed loops of world points. Filling
  // them with the even-odd rule gives exactly the cells of that color.
  struct ColorRegion {
    doc::color_t color;      // RGBA, alpha > 0
    std::vector<std::vector<gfx::PointF>> loops;
  };

  // Regions in a fixed order (by color value). With mergeRegions false,
  // each cell is its own region (one loop).
  std::vector<ColorRegion> color_regions(const doc::Sprite* sprite, doc::frame_t frame,
                                         bool mergeRegions);

  std::string export_svg(const doc::Sprite* sprite, doc::frame_t frame,
                         const SvgOptions& options = SvgOptions());

  // --------------------------------------------------------------- Mesh

  struct MeshOptions {
    double scale = 1.0;      // Output units per world unit (half an edge).
    bool centerPivot = true; // Origin at the canvas centre, else top-left.
    bool gltfVertexColors = false; // glTF: COLOR_0 instead of a palette texture.
  };

  // Triangles in a Y-up plane (z = 0), counter-clockwise seen from +Z.
  // Trixels give 1 triangle, hexels 6 (their trixels), squares 2.
  // Vertices are shared only between faces of the same color.
  struct Mesh {
    std::vector<float> positions;        // x, y, z per vertex
    std::vector<doc::color_t> colors;    // RGBA (sRGB) per vertex
    std::vector<uint32_t> indices;       // 3 per face
    std::vector<gfx::Point> cellOfFace;  // source cell of each face
  };

  Mesh build_mesh(const doc::Sprite* sprite, doc::frame_t frame,
                  const MeshOptions& options = MeshOptions());

  // Wavefront OBJ. Vertex colors as "v x y z r g b" (sRGB, 0-1; no alpha
  // in OBJ). Vertices are not shared, so colors stay flat.
  std::string export_obj(const doc::Sprite* sprite, doc::frame_t frame,
                         const MeshOptions& options = MeshOptions());

  // glTF 2.0 with an unlit, double sided material (KHR_materials_unlit).
  // Colors come from a small palette texture (one texel per color, sRGB
  // PNG, nearest filtering, each vertex UV at the center of its texel),
  // so they are exact and engines show them with the default material.
  // With gltfVertexColors, colors are COLOR_0 (linear) and there is no
  // texture; some engines (Godot 4) then need "vertex color as albedo"
  // set on the material. "binary" gives a .glb file, else a .gltf JSON
  // file with the buffer embedded as base64.
  std::string export_gltf(const doc::Sprite* sprite, doc::frame_t frame,
                          bool binary, const MeshOptions& options = MeshOptions());

} // namespace trisprite
