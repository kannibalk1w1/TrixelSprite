// Aseprite    | Copyright (C) 2015       David Capello
// LibreSprite | Copyright (C) 2021-2026  LibreSprite contributors
//
// This program is free software; you can redistribute it and/or modify
// it under the terms of the GNU General Public License version 2 as
// published by the Free Software Foundation.

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "app/tools/symmetry.h"

#include "app/pref/preferences.h"
#include "app/tools/stroke.h"
#include "app/tools/tool_loop.h"
#include "doc/brush.h"
#include "doc/hex_geometry.h"

#include "app/pref/preferences.h"

namespace app {
namespace tools {

void HorizontalSymmetry::generateStrokes(const Stroke& mainStroke, Strokes& strokes,
                                         ToolLoop* loop)
{
  int adjust = (loop->getBrush()->bounds().w % 2);

  strokes.push_back(mainStroke);

  Stroke stroke2;
  for (const auto& pt : mainStroke)
    stroke2.addPoint({m_x - (pt.x - m_x + adjust), pt.y, pt.pressure});
  strokes.push_back(stroke2);
}

void VerticalSymmetry::generateStrokes(const Stroke& mainStroke, Strokes& strokes,
                                       ToolLoop* loop)
{
  int adjust = (loop->getBrush()->bounds().h % 2);

  strokes.push_back(mainStroke);

  Stroke stroke2;
  for (const auto& pt : mainStroke)
    stroke2.addPoint({pt.x, m_y - (pt.y - m_y + adjust), pt.pressure});
  strokes.push_back(stroke2);
}

void Diagonal45Symmetry::generateStrokes(const Stroke& mainStroke, Strokes& strokes,
                                         ToolLoop* loop)
{
  int adjustX = (loop->getBrush()->bounds().w % 2);
  int adjustY = (loop->getBrush()->bounds().h % 2);

  strokes.push_back(mainStroke);

  Stroke stroke2;
  for (const auto& pt : mainStroke)
    stroke2.addPoint({m_x - (pt.y - m_y) - adjustX, m_y - (pt.x - m_x) - adjustY, pt.pressure});
  strokes.push_back(stroke2);
}

void Diagonal135Symmetry::generateStrokes(const Stroke& mainStroke, Strokes& strokes,
                                          ToolLoop* loop)
{
  strokes.push_back(mainStroke);

  Stroke stroke2;
  for (const auto& pt : mainStroke)
    stroke2.addPoint({m_x + (pt.y - m_y), m_y + (pt.x - m_x), pt.pressure});
  strokes.push_back(stroke2);
}

void Rotational180Symmetry::generateStrokes(const Stroke& mainStroke, Strokes& strokes,
                                          ToolLoop* loop)
{
  int adjustX = (loop->getBrush()->bounds().w % 2);
  int adjustY = (loop->getBrush()->bounds().h % 2);

  strokes.push_back(mainStroke);

  Stroke stroke2;
  for (const auto& pt : mainStroke)
    stroke2.addPoint({m_x - (pt.x - m_x + adjustX), m_y - (pt.y - m_y + adjustY), pt.pressure});
  strokes.push_back(stroke2);
}

void Rotational90Symmetry::generateStrokes(const Stroke& mainStroke, Strokes& strokes,
                                         ToolLoop* loop)
{
  int adjustX = (loop->getBrush()->bounds().w % 2);

  strokes.push_back(mainStroke);

  // Each of the 3 companion strokes is the previous quadrant's stroke
  // rotated 90deg clockwise about (m_x, m_y): (dx,dy) -> (-dy,dx).
  Stroke prev = mainStroke;
  for (int quadrant = 0; quadrant < 3; ++quadrant) {
    Stroke stroke;
    for (const auto& pt : prev) {
      int dx = pt.x - m_x;
      int dy = pt.y - m_y;
      stroke.addPoint({m_x - dy - adjustX, m_y + dx, pt.pressure});
    }
    strokes.push_back(stroke);
    prev = stroke;
  }
}

void CompositeSymmetry::generateStrokes(const Stroke& mainStroke, Strokes& strokes,
                                        ToolLoop* loop)
{
  strokes.push_back(mainStroke);

  auto reflect = [&](Symmetry& axis) {
    Strokes reflected;
    for (const Stroke& stroke : strokes) {
      Strokes tmp;
      axis.generateStrokes(stroke, tmp, loop);
      // Each of the axis classes above always pushes the input stroke
      // first, followed by its mirrored copy.
      reflected.push_back(tmp[1]);
    }
    strokes.insert(strokes.end(), reflected.begin(), reflected.end());
  };

  if (m_flags & (int)app::gen::SymmetryMode::HORIZONTAL) {
    HorizontalSymmetry axis(m_x);
    reflect(axis);
  }
  if (m_flags & (int)app::gen::SymmetryMode::VERTICAL) {
    VerticalSymmetry axis(m_y);
    reflect(axis);
  }
  if (m_flags & (int)app::gen::SymmetryMode::DIAGONAL_45) {
    Diagonal45Symmetry axis(m_x, m_y);
    reflect(axis);
  }
  if (m_flags & (int)app::gen::SymmetryMode::DIAGONAL_135) {
    Diagonal135Symmetry axis(m_x, m_y);
    reflect(axis);
  }
}

void LatticeSymmetry::generateStrokes(const Stroke& mainStroke, Strokes& strokes,
                                      ToolLoop* loop)
{
  // Points are relative to the cel origin; the lattice needs sprite
  // coordinates.
  const gfx::Point origin = loop->getCelOrigin();
  for (const doc::LatticeTransform& t : m_group) {
    Stroke stroke;
    for (const auto& pt : mainStroke) {
      gfx::Point c = doc::transform_cell(m_shape, t, gfx::Point(pt.x, pt.y) + origin) - origin;
      stroke.addPoint({c.x, c.y, pt.pressure});
    }
    strokes.push_back(stroke);
  }
}

gfx::Point LatticeSymmetry::centerFor(const doc::Lattice& shape, int mode, int x, int y)
{
  // The symmetry point as a lattice vertex (or the nearest hexel centre).
  gfx::Point center(x, y);
  if (shape.isHexel()) {
    const gfx::Point cell = doc::lattice_cell_at(
      shape, doc::lattice_vertex_to_world(shape, center));
    center = (shape.isVertical() ? doc::swap_xy(doc::hex::centerVertex(doc::swap_xy(cell))):
                                   doc::hex::centerVertex(cell));
  }
  else if (((x + y) & 1) == 0) {
    // Keep the axis that a single mirror uses on the guide line.
    if ((mode & (int)gen::SymmetryMode::VERTICAL) && !(mode & (int)gen::SymmetryMode::HORIZONTAL))
      center.x += 1;
    else
      center.y += 1;
  }
  return center;
}

std::vector<doc::LatticeTransform> LatticeSymmetry::groupForMode(
  const doc::Lattice& shape, int mode, int x, int y)
{
  const gfx::Point center = centerFor(shape, mode, x, y);

  auto make = [&](int rotation, bool mirror) {
    doc::LatticeTransform t;
    t.rotation = rotation;
    t.mirror = mirror;
    t.center = center;
    return t;
  };

  std::vector<doc::LatticeTransform> gens;
  if (mode & (int)gen::SymmetryMode::ROTATIONAL_60)
    gens.push_back(make(1, false));
  else if (mode & (int)gen::SymmetryMode::ROTATIONAL_120)
    gens.push_back(make(2, false));
  else if (mode & ((int)gen::SymmetryMode::ROTATIONAL_180 | (int)gen::SymmetryMode::ROTATIONAL_90))
    gens.push_back(make(3, false));
  else {
    if (mode & (int)gen::SymmetryMode::HORIZONTAL) gens.push_back(make(0, true));
    if (mode & (int)gen::SymmetryMode::VERTICAL) gens.push_back(make(3, true));
    if (mode & (int)gen::SymmetryMode::DIAGONAL_45) gens.push_back(make(1, true));
    if (mode & (int)gen::SymmetryMode::DIAGONAL_135) gens.push_back(make(5, true));
  }
  return doc::symmetry_group(gens);
}

} // namespace tools
} // namespace app
