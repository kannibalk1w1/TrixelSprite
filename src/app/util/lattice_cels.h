// TriSprite | Copyright (C) 2026  TriSprite contributors
//
// This program is free software; you can redistribute it and/or modify
// it under the terms of the GNU General Public License version 2 as
// published by the Free Software Foundation.

#pragma once

#include "doc/cel_list.h"
#include "doc/lattice_transform.h"

namespace doc {
  class Sprite;
}

namespace app {
  class Context;

  // Lattice transform about a vertex near the canvas centre.
  // angle: clockwise degrees, a multiple of 60. mirror: 0 none,
  // 1 left-right, 2 top-bottom (applied before the rotation).
  doc::LatticeTransform canvas_lattice_transform(const doc::Sprite* sprite,
                                                 int angle, int mirror);

  // Same, for a lattice and canvas size.
  doc::LatticeTransform canvas_lattice_transform(const doc::Lattice& lattice, int w, int h,
                                                 int angle, int mirror);

  // Turns a whole trixel or hexel sprite by 90 degrees. The result uses
  // the other lattice orientation (horizontal <-> vertical), so no cell
  // is resampled. One undoable transaction. Returns false when nothing
  // was done.
  bool rotate_lattice_sprite_90(Context* context, bool clockwise);

  // Applies a lattice transform to the cels of a trixel or hexel sprite
  // in one undoable transaction. Each shared (linked) cel data is
  // changed once. Normal cels may grow or move outside the canvas, so
  // nothing is lost. Background layers stay on the canvas: when cells
  // would fall outside, the user is asked first. Returns false when
  // nothing was done.
  bool transform_lattice_cels(Context* context, const doc::CelList& cels,
                              const doc::LatticeTransform& t, const char* label);

} // namespace app
