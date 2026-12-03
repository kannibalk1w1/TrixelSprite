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

#include <fstream>
#include <iterator>

using namespace trisprite;

namespace {

std::vector<uint8_t> readFile(const std::string& fn)
{
  std::ifstream f(fn, std::ios::binary);
  EXPECT_TRUE(f.good()) << fn;
  return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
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
    EXPECT_EQ(trixel, encode_native(fx.sprite.get()));

    auto json = readFile(dir + "/" + fx.name + ".json");
    EXPECT_EQ(std::string(json.begin(), json.end()), export_cells_json(fx.sprite.get()));

    auto svg = readFile(dir + "/" + fx.name + ".svg");
    EXPECT_EQ(std::string(svg.begin(), svg.end()), export_svg(fx.sprite.get(), 0));

    auto gltf = readFile(dir + "/" + fx.name + ".gltf");
    EXPECT_EQ(std::string(gltf.begin(), gltf.end()), export_gltf(fx.sprite.get(), 0, false));

    // Loading the committed file and saving it again gives the same bytes.
    EXPECT_EQ(trixel, encode_native(decode_native(trixel).get()));
  }
}

int main(int argc, char** argv)
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
