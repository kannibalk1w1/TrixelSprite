// TriSprite Render Library
// Copyright (c) 2026 TriSprite contributors
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

#pragma once

#include "doc/trixel_geometry.h"
#include "gfx/point.h"
#include "gfx/rect.h"
#include "render/zoom.h"

#include <cmath>

namespace render {

  // Converts sprite cell coordinates to zoomed canvas pixels and back.
  //
  // For square cells this is the same as Zoom. For triangle cells one
  // cell column is one half-edge wide and one row is sqrt(3) half-edges
  // tall (see doc/trixel_geometry.h). Use cellAt() to find the exact
  // triangle under a canvas pixel; removeX/removeY only give a box.
  class Projection {
  public:
    Projection() : m_zoom(1, 1), m_shape(doc::CellShape::Square) { }
    Projection(const Zoom& zoom, doc::CellShape shape)
      : m_zoom(zoom), m_shape(shape) { }

    const Zoom& zoom() const { return m_zoom; }
    void setZoom(const Zoom& zoom) { m_zoom = zoom; }
    doc::CellShape cellShape() const { return m_shape; }
    void setCellShape(doc::CellShape shape) { m_shape = shape; }
    bool isTrixel() const { return m_shape == doc::CellShape::Triangle; }

    double scaleX() const { return m_zoom.scale(); }
    double scaleY() const {
      return m_zoom.scale() * (isTrixel() ? doc::trixel::kRowHeight: 1.0);
    }

    int applyX(int x) const {
      return isTrixel() ? int(std::floor(x * scaleX())): m_zoom.apply(x);
    }
    int applyY(int y) const {
      return isTrixel() ? int(std::floor(y * scaleY())): m_zoom.apply(y);
    }
    int removeX(int x) const {
      return isTrixel() ? int(std::floor(x / scaleX())): m_zoom.remove(x);
    }
    int removeY(int y) const {
      return isTrixel() ? int(std::floor(y / scaleY())): m_zoom.remove(y);
    }

    gfx::Rect apply(const gfx::Rect& r) const {
      int x = applyX(r.x), y = applyY(r.y);
      return gfx::Rect(x, y, applyX(r.x+r.w) - x, applyY(r.y+r.h) - y);
    }
    gfx::Rect remove(const gfx::Rect& r) const {
      int x = removeX(r.x), y = removeY(r.y);
      return gfx::Rect(x, y, removeX(r.x+r.w) - x, removeY(r.y+r.h) - y);
    }

    // Size in canvas pixels of a sprite with w x h cells. A trixel
    // canvas is one half-edge wider than its cell count.
    gfx::Size canvasSize(int w, int h) const {
      if (isTrixel())
        return gfx::Size(applyX(w+1), applyY(h));
      return gfx::Size(m_zoom.apply(w), m_zoom.apply(h));
    }

    // World position (in cell units) of the center of a canvas pixel.
    gfx::PointF pixelCenterToWorld(int px, int py) const {
      return gfx::PointF((px + 0.5) / m_zoom.scale(),
                         (py + 0.5) / m_zoom.scale());
    }

    // Cell under the center of a canvas pixel. Editor hit tests and the
    // trixel rasterizer both use this, so they always agree.
    gfx::Point cellAt(int px, int py) const {
      if (isTrixel())
        return doc::trixel::cellAt(pixelCenterToWorld(px, py));
      return gfx::Point(m_zoom.remove(px), m_zoom.remove(py));
    }

  private:
    Zoom m_zoom;
    doc::CellShape m_shape;
  };

} // namespace render
