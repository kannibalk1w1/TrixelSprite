// Aseprite
// Copyright (C) 2001-2015  David Capello
//
// This program is free software; you can redistribute it and/or modify
// it under the terms of the GNU General Public License version 2 as
// published by the Free Software Foundation.

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "app/tools/intertwine.h"

#include "app/tools/point_shape.h"
#include "app/tools/stroke.h"
#include "app/tools/symmetry.h"
#include "app/tools/tool_loop.h"
#include "doc/algo.h"
#include "doc/sprite.h"
#include "doc/hex_geometry.h"
#include "doc/trixel_geometry.h"

#include <algorithm>

namespace app {
namespace tools {

using namespace gfx;
using namespace doc;

void Intertwine::doPointshapePoint(int x, int y, float pressure, ToolLoop* loop)
{
  Symmetry* symmetry = loop->getSymmetry();
  if (symmetry) {
    // Convert the point to the sprite position so we can apply the
    // symmetry transformation.
    Stroke main_stroke;
    main_stroke.addPoint({x, y, pressure});

    Strokes strokes;
    symmetry->generateStrokes(main_stroke, strokes, loop);
    for (const auto& stroke : strokes) {
      // We call transformPoint() moving back each point to the cel
      // origin.
      loop->getPointShape()->transformPoint(
        loop, stroke[0].x, stroke[0].y, pressure);
    }
  }
  else {
    loop->getPointShape()->transformPoint(loop, x, y, pressure);
  }
}

void Intertwine::doPointshapeHline(int x1, int y, int x2, float pressure, ToolLoop* loop)
{
  algo_line(x1, y, x2, y, [&](auto x, auto y){doPointshapePoint(x, y, pressure, loop);});
}

void Intertwine::doPointshapeLine(int x1, int y1, int x2, int y2, float pressure, ToolLoop* loop)
{
  forEachLineCell(loop, x1, y1, x2, y2, [&](int x, int y, float){
    doPointshapePoint(x, y, pressure, loop);
  });
}

bool Intertwine::hasLatticeCells(ToolLoop* loop)
{
  // True for any non-square cell shape (trixels and hexels).
  return loop->sprite() && !loop->sprite()->isSquare();
}

void Intertwine::forEachLineCell(ToolLoop* loop, int x1, int y1, int x2, int y2,
                                 const std::function<void(int, int, float)>& f)
{
  if (!hasLatticeCells(loop)) {
    algo_line_float(x1, y1, x2, y2, [&](int x, int y, float t){ f(x, y, t); });
    return;
  }

  // Points are relative to the cel origin, but the triangle orientation
  // depends on sprite coordinates.
  const gfx::Point origin = loop->getCelOrigin();
  const gfx::Point a = gfx::Point(x1, y1) + origin;
  const gfx::Point b = gfx::Point(x2, y2) + origin;
  std::vector<gfx::Point> cells = (loop->sprite()->isHexel() ?
                                   doc::hex::lineCells(a, b):
                                   doc::trixel::lineCells(a, b));
  const float n = float(std::max<size_t>(1, cells.size()-1));
  for (size_t i=0; i<cells.size(); ++i)
    f(cells[i].x - origin.x, cells[i].y - origin.y, float(i) / n);
}

} // namespace tools
} // namespace app
