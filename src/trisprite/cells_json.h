// TriSprite
// Copyright (c) 2026 TriSprite contributors
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

#pragma once

#include <string>

namespace doc {
  class Sprite;
}

namespace trisprite {

  // Version of the "trisprite-cells" JSON export. See FILE_FORMAT.md §4.
  constexpr int kCellsJsonVersion = 1;

  // Engine-independent JSON with the logical cells of every layer and
  // frame. It has enough geometry to rebuild every triangle without
  // rasterising anything.
  std::string export_cells_json(const doc::Sprite* sprite);

} // namespace trisprite
