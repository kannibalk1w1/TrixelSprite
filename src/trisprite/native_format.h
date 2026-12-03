// TriSprite
// Copyright (c) 2026 TriSprite contributors
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

#pragma once

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace doc {
  class Sprite;
}

namespace trisprite {

  // Native ".trixel" project format. See FILE_FORMAT.md.
  constexpr int kNativeFormatVersion = 1;

  class NativeFormatError : public std::runtime_error {
  public:
    explicit NativeFormatError(const std::string& msg)
      : std::runtime_error(msg) { }
  };

  // Encodes a sprite as a ".trixel" ZIP container. The output is
  // deterministic: the same sprite gives the same bytes.
  std::vector<uint8_t> encode_native(const doc::Sprite* sprite);

  // Decodes a ".trixel" container. Throws NativeFormatError when the
  // data is invalid or uses an unsupported version or cell shape.
  std::unique_ptr<doc::Sprite> decode_native(const std::vector<uint8_t>& bytes);

  void save_native_file(const doc::Sprite* sprite, const std::string& filename);
  std::unique_ptr<doc::Sprite> load_native_file(const std::string& filename);

  // Name of the manifest entry inside the container.
  extern const char* const kManifestEntry;

} // namespace trisprite
