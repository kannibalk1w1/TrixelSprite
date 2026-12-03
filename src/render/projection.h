// TriSprite Render Library
// Copyright (c) 2026 TriSprite contributors
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

#pragma once

#include "doc/hex_geometry.h"
#include "doc/trixel_geometry.h"
#include "gfx/point.h"
#include "gfx/rect.h"
#include "render/zoom.h"

#include <cmath>

namespace render {

  // Converts sprite cell coordinates to zoomed canvas pixels and back.
  //
  // Square cells: the same as Zoom.
  // Triangle cells: a cell column is one half-edge wide, a row is
  //   sqrt(3) half-edges tall (doc/trixel_geometry.h).
  // Hexagon cells: a column is 3 half-edges wide, a row is 2*sqrt(3)
  //   tall; odd columns are half a row lower (doc/hex_geometry.h).
  //
  // applyX/applyY and apply() give cell bounding boxes, which is enough
  // for scrolling and UI boxes. Use cellAt() for the exact cell under a
  // canvas pixel.
  class Projection {
  public:
    Projection() : m_zoom(1, 1), m_shape(doc::CellShape::Square) { }
    Projection(const Zoom& zoom, doc::CellShape shape)
      : m_zoom(zoom), m_shape(shape) { }

    const Zoom& zoom() const { return m_zoom; }
    void setZoom(const Zoom& zoom) { m_zoom = zoom; }
    doc::CellShape cellShape() const { return m_shape; }
    void setCellShape(doc::CellShape shape) { m_shape = shape; }
    bool isSquare() const { return m_shape == doc::CellShape::Square; }
    bool isTrixel() const { return m_shape == doc::CellShape::Triangle; }
    bool isHexel() const { return m_shape == doc::CellShape::Hexagon; }

    // Canvas pixels per cell column / row.
    double scaleX() const { return m_zoom.scale() * (isHexel() ? 3.0: 1.0); }
    double scaleY() const {
      switch (m_shape) {
        case doc::CellShape::Triangle: return m_zoom.scale() * doc::trixel::kRowHeight;
        case doc::CellShape::Hexagon: return m_zoom.scale() * 2.0 * doc::trixel::kRowHeight;
        default: return m_zoom.scale();
      }
    }

    int applyX(int x) const {
      return isSquare() ? m_zoom.apply(x): int(std::floor(x * scaleX()));
    }
    int applyY(int y) const {
      return isSquare() ? m_zoom.apply(y): int(std::floor(y * scaleY()));
    }
    int removeX(int x) const {
      return isSquare() ? m_zoom.remove(x): int(std::floor(x / scaleX()));
    }
    int removeY(int y) const {
      return isSquare() ? m_zoom.remove(y): int(std::floor(y / scaleY()));
    }

    gfx::Rect apply(const gfx::Rect& r) const {
      int x = applyX(r.x), y = applyY(r.y);
      return gfx::Rect(x, y, applyX(r.x+r.w) - x, applyY(r.y+r.h) - y);
    }
    gfx::Rect remove(const gfx::Rect& r) const {
      int x = removeX(r.x), y = removeY(r.y);
      return gfx::Rect(x, y, removeX(r.x+r.w) - x, removeY(r.y+r.h) - y);
    }

    // Size in canvas pixels of a sprite with w x h cells.
    gfx::Size canvasSize(int w, int h) const {
      const double s = m_zoom.scale();
      switch (m_shape) {
        case doc::CellShape::Triangle:
          return gfx::Size(applyX(w+1), applyY(h));
        case doc::CellShape::Hexagon: {
          gfx::SizeF sz = doc::hex::canvasSize(w, h);
          return gfx::Size(int(std::floor(sz.w * s)), int(std::floor(sz.h * s)));
        }
        default:
          return gfx::Size(m_zoom.apply(w), m_zoom.apply(h));
      }
    }

    // Canvas pixel rectangle that contains every cell of a cell rectangle.
    gfx::Rect cellsToCanvas(const gfx::Rect& cells) const {
      const double s = m_zoom.scale();
      switch (m_shape) {
        case doc::CellShape::Triangle: {
          int x = applyX(cells.x), y = applyY(cells.y);
          return gfx::Rect(x, y, applyX(cells.x2()+1) - x, applyY(cells.y2()) - y);
        }
        case doc::CellShape::Hexagon: {
          const double rh = doc::trixel::kRowHeight;
          int x1 = int(std::floor(3.0*cells.x * s));
          int x2 = int(std::ceil((3.0*cells.x2() + 1.0) * s));
          int y1 = int(std::floor(2.0*cells.y * rh * s));
          int y2 = int(std::ceil((2.0*cells.y2() + 1.0) * rh * s));
          return gfx::Rect(x1, y1, x2 - x1, y2 - y1);
        }
        default:
          return m_zoom.apply(cells);
      }
    }

    // Cells that may be visible in a canvas pixel rectangle.
    gfx::Rect canvasToCells(const gfx::Rect& canvas) const {
      const double s = m_zoom.scale();
      const gfx::RectF w(canvas.x / s, canvas.y / s, canvas.w / s, canvas.h / s);
      switch (m_shape) {
        case doc::CellShape::Triangle: return doc::trixel::cellsTouchingRect(w);
        case doc::CellShape::Hexagon: return doc::hex::cellsTouchingRect(w);
        default: {
          gfx::Rect r = m_zoom.remove(canvas);
          r.enlarge(1);
          return r;
        }
      }
    }

    // World position (in half-edge units) of the centre of a canvas pixel.
    gfx::PointF pixelCenterToWorld(int px, int py) const {
      return gfx::PointF((px + 0.5) / m_zoom.scale(),
                         (py + 0.5) / m_zoom.scale());
    }

    // Cell under the centre of a canvas pixel. Editor hit tests and the
    // rasterizer both use this, so they always agree.
    gfx::Point cellAt(int px, int py) const {
      switch (m_shape) {
        case doc::CellShape::Triangle:
          return doc::trixel::cellAt(pixelCenterToWorld(px, py));
        case doc::CellShape::Hexagon:
          return doc::hex::cellAt(pixelCenterToWorld(px, py));
        default:
          return gfx::Point(m_zoom.remove(px), m_zoom.remove(py));
      }
    }

  private:
    Zoom m_zoom;
    doc::CellShape m_shape;
  };

} // namespace render
