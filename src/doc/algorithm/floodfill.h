// Aseprite Document Library
// Copyright (c) 2001-2015 David Capello
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

#pragma once

#include "doc/algorithm/hline.h"
#include "doc/trixel_geometry.h"
#include "gfx/fwd.h"
#include "gfx/point.h"

namespace doc {

  class Image;
  class Mask;

  namespace algorithm {

    void floodfill(const Image* image,
                   const Mask* mask,
                   int x, int y,
                   const gfx::Rect& bounds,
                   int tolerance, bool contiguous,
                   void* data,
                   AlgoHLine proc);

    // Flood fill that follows edge connectivity of the cell shape:
    // 4 neighbours for squares (same result as floodfill()), 3 for
    // trixels and 6 for hexels. "origin" is the sprite position of image
    // pixel (0,0); trixel and hexel neighbours depend on sprite
    // coordinates. Filled cells are reported as horizontal spans.
    void floodfill_cells(const Image* image,
                         const Mask* mask,
                         int x, int y,
                         const gfx::Rect& bounds,
                         int tolerance, bool contiguous,
                         const Lattice& lattice, const gfx::Point& origin,
                         void* data,
                         AlgoHLine proc);

  }
}
