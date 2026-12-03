// TriSprite
// Copyright (c) 2026 TriSprite contributors
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

#pragma once

#include "doc/frame.h"
#include "doc/image_ref.h"
#include "gfx/size.h"

#include <memory>
#include <string>

namespace doc {
  class Sprite;
}

namespace trisprite {

  // Size in pixels of a rendered frame. "scale" is the number of pixels
  // per cell column: per half-edge for trixel sprites, per pixel for
  // square sprites.
  gfx::Size raster_size(const doc::Sprite* sprite, int scale);

  // Renders one frame (visible layers, normal compositing) to an
  // IMAGE_RGB image with a transparent background. Every output pixel
  // takes the color of the cell under its center, so edges are crisp
  // and there are no seams. The sprite is not changed.
  doc::ImageRef render_frame(const doc::Sprite* sprite, doc::frame_t frame, int scale);

  // Builds a new square-pixel RGBA sprite that shows the cells at the
  // given scale. Layers and folders, visibility, opacity, blend modes,
  // frames, durations, tags, cel opacity and linked cels are kept, so
  // every normal export (GIF, sprite sheet, PNG sequence) can be used on
  // the result. Background layers become normal layers, because the
  // area outside the cells is transparent.
  std::unique_ptr<doc::Sprite> render_to_pixel_sprite(const doc::Sprite* sprite, int scale);

  // Writes an IMAGE_RGB image as an 8-bit RGBA PNG. Throws on error.
  void write_png(const doc::Image* image, const std::string& filename);

} // namespace trisprite
