// TriSprite
// Copyright (c) 2026 TriSprite contributors
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <gtest/gtest.h>

#include "doc/sprite.h"
#include "trisprite/cells_json.h"
#include "trisprite/fixtures.h"
#include "trisprite/native_format.h"
#include "trisprite/vector_export.h"

#include <archive.h>
#include <archive_entry.h>

#include <fstream>
#include <iterator>
#include <utility>

using namespace trisprite;

namespace {

std::vector<uint8_t> readFile(const std::string& fn)
{
  std::ifstream f(fn, std::ios::binary);
  EXPECT_TRUE(f.good()) << fn;
  return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}

// Entry names and uncompressed contents of a ZIP archive, in order.
// ZIP header bytes depend on the libarchive version; this does not.
std::vector<std::pair<std::string, std::vector<uint8_t>>> zipEntries(const std::vector<uint8_t>& bytes)
{
  std::vector<std::pair<std::string, std::vector<uint8_t>>> entries;
  struct archive* a = archive_read_new();
  archive_read_support_format_zip(a);
  EXPECT_EQ(ARCHIVE_OK, archive_read_open_memory(a, bytes.data(), bytes.size()));
  struct archive_entry* entry;
  while (archive_read_next_header(a, &entry) == ARCHIVE_OK) {
    std::vector<uint8_t> data(archive_entry_size(entry));
    if (!data.empty())
      archive_read_data(a, data.data(), data.size());
    entries.emplace_back(archive_entry_pathname(entry), std::move(data));
  }
  archive_read_free(a);
  return entries;
}

} // anonymous namespace

// The committed files in tests/fixtures/ are golden files. A change in
// the .trixel encoding or the JSON export makes this test fail. If the
// change is intended, bump the format version where needed and run:
//   trisprite-cli make-fixtures tests/fixtures
TEST(Fixtures, MatchCommittedGoldenFiles)
{
  const std::string dir = TRISPRITE_FIXTURES_DIR;
  auto fixtures = make_fixtures();
  ASSERT_GE(fixtures.size(), 10u);
  for (auto& fx : fixtures) {
    SCOPED_TRACE(fx.name);
    auto trixel = readFile(dir + "/" + fx.name + ".trixel");
    const auto encoded = encode_native(fx.sprite.get());
    EXPECT_GE(zipEntries(trixel).size(), 2u);   // manifest and cels
    EXPECT_EQ(zipEntries(trixel), zipEntries(encoded));
    // The same document gives the same bytes (with one libarchive build).
    EXPECT_EQ(encoded, encode_native(fx.sprite.get()));

    auto json = readFile(dir + "/" + fx.name + ".json");
    EXPECT_EQ(std::string(json.begin(), json.end()), export_cells_json(fx.sprite.get()));

    auto svg = readFile(dir + "/" + fx.name + ".svg");
    EXPECT_EQ(std::string(svg.begin(), svg.end()), export_svg(fx.sprite.get(), 0));

    auto gltf = readFile(dir + "/" + fx.name + ".gltf");
    EXPECT_EQ(std::string(gltf.begin(), gltf.end()), export_gltf(fx.sprite.get(), 0, false));

    // Loading the committed file and saving it again gives the same data.
    EXPECT_EQ(zipEntries(trixel), zipEntries(encode_native(decode_native(trixel).get())));
  }
}

int main(int argc, char** argv)
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
