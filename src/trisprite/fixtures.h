// TriSprite
// Copyright (c) 2026 TriSprite contributors
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

#pragma once

#include <memory>
#include <string>
#include <vector>

namespace doc {
  class Sprite;
}

namespace trisprite {

  struct Fixture {
    std::string name;
    std::string description;
    std::unique_ptr<doc::Sprite> sprite;
  };

  // Deterministic test and example sprites: single triangles, hexagon,
  // diamonds, isometric cubes, transparency, layers, animation, odd and
  // even sizes, indexed colour, and a square-pixel sprite.
  std::vector<Fixture> make_fixtures();

} // namespace trisprite
