// TriSprite
// Copyright (c) 2026 TriSprite contributors
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

#pragma once

#include "doc/anidir.h"
#include "doc/color.h"
#include "doc/layer.h"
#include "doc/trixel_geometry.h"

#include <cstdio>
#include <string>

namespace trisprite {

  // Names shared by the native format and the exports.

  inline std::string color_to_hex(doc::color_t c) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "#%02x%02x%02x%02x",
                  doc::rgba_getr(c), doc::rgba_getg(c),
                  doc::rgba_getb(c), doc::rgba_geta(c));
    return buf;
  }

  // Returns nullptr for an unknown shape.
  inline const char* cell_shape_name(doc::CellShape s) {
    switch (s) {
      case doc::CellShape::Square: return "square";
      case doc::CellShape::Triangle: return "triangle";
      case doc::CellShape::Hexagon: return "hexagon";
    }
    return nullptr;
  }

  inline const char* lattice_name(const doc::Lattice& l) {
    const bool v = l.isVertical();
    switch (l.shape) {
      case doc::CellShape::Square: return "square";
      case doc::CellShape::Triangle: return v ? "columns-v1": "rows-v1";
      case doc::CellShape::Hexagon: return v ? "hex-pointy-v1": "hex-flat-v1";
    }
    return nullptr;
  }

  inline const char* ani_dir_name(doc::AniDir d) {
    switch (d) {
      case doc::AniDir::FORWARD: return "forward";
      case doc::AniDir::REVERSE: return "reverse";
      case doc::AniDir::PING_PONG: return "pingpong";
    }
    return "forward";
  }

  // Calls f(layer, index, parentIndex) for each layer, depth-first,
  // bottom to top inside each folder. This is the layer order of the
  // native format and of the JSON export.
  template<typename F>
  int for_each_layer(const doc::LayerFolder* folder, F&& f, int parent = -1, int next = 0) {
    for (auto it=folder->getLayerBegin(); it!=folder->getLayerEnd(); ++it) {
      const int index = next++;
      f(*it, index, parent);
      if ((*it)->isFolder())
        next = for_each_layer(static_cast<const doc::LayerFolder*>(*it), f, index, next);
    }
    return next;
  }

} // namespace trisprite
