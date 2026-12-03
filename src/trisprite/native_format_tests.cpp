// TriSprite
// Copyright (c) 2026 TriSprite contributors
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <gtest/gtest.h>

#include "doc/blend_mode.h"
#include "doc/cel.h"
#include "doc/frame_tag.h"
#include "doc/image.h"
#include "doc/layer.h"
#include "doc/palette.h"
#include "doc/primitives.h"
#include "doc/sprite.h"
#include "trisprite/native_format.h"

#include <archive.h>
#include <archive_entry.h>

#include <map>
#include <memory>
#include <string>
#include <vector>

using namespace doc;
using namespace trisprite;

namespace {

// Depth-first list of layers, same order as the format uses.
void collectLayers(const LayerFolder* folder, std::vector<const Layer*>& out)
{
  for (auto it=folder->getLayerBegin(); it!=folder->getLayerEnd(); ++it) {
    out.push_back(*it);
    if ((*it)->isFolder())
      collectLayers(static_cast<const LayerFolder*>(*it), out);
  }
}

void expectSameImage(const Image* a, const Image* b)
{
  ASSERT_EQ(a->pixelFormat(), b->pixelFormat());
  ASSERT_EQ(a->width(), b->width());
  ASSERT_EQ(a->height(), b->height());
  for (int y=0; y<a->height(); ++y)
    for (int x=0; x<a->width(); ++x)
      ASSERT_EQ(get_pixel(a, x, y), get_pixel(b, x, y)) << "cell " << x << "," << y;
}

// Compares everything the format promises to keep.
void expectSameSprite(const Sprite* a, const Sprite* b)
{
  EXPECT_EQ(a->cellShape(), b->cellShape());
  EXPECT_EQ(a->pixelFormat(), b->pixelFormat());
  EXPECT_EQ(a->width(), b->width());
  EXPECT_EQ(a->height(), b->height());
  EXPECT_EQ(a->transparentColor(), b->transparentColor());

  ASSERT_EQ(a->totalFrames(), b->totalFrames());
  for (frame_t f=0; f<a->totalFrames(); ++f)
    EXPECT_EQ(a->frameDuration(f), b->frameDuration(f));

  ASSERT_EQ(a->getPalettes().size(), b->getPalettes().size());
  for (size_t i=0; i<a->getPalettes().size(); ++i) {
    EXPECT_EQ(a->getPalettes()[i]->frame(), b->getPalettes()[i]->frame());
    EXPECT_TRUE(*a->getPalettes()[i] == *b->getPalettes()[i]);
  }

  std::vector<const FrameTag*> ta(a->frameTags().begin(), a->frameTags().end());
  std::vector<const FrameTag*> tb(b->frameTags().begin(), b->frameTags().end());
  ASSERT_EQ(ta.size(), tb.size());
  for (size_t i=0; i<ta.size(); ++i) {
    EXPECT_EQ(ta[i]->name(), tb[i]->name());
    EXPECT_EQ(ta[i]->fromFrame(), tb[i]->fromFrame());
    EXPECT_EQ(ta[i]->toFrame(), tb[i]->toFrame());
    EXPECT_EQ(ta[i]->aniDir(), tb[i]->aniDir());
    EXPECT_EQ(ta[i]->color(), tb[i]->color());
  }

  std::vector<const Layer*> la, lb;
  collectLayers(a->folder(), la);
  collectLayers(b->folder(), lb);
  ASSERT_EQ(la.size(), lb.size());
  for (size_t i=0; i<la.size(); ++i) {
    const Layer* x = la[i];
    const Layer* y = lb[i];
    EXPECT_EQ(x->name(), y->name());
    EXPECT_EQ(x->type(), y->type());
    EXPECT_EQ(int(x->flags()), int(y->flags()));
    EXPECT_EQ(x->userData().text(), y->userData().text());
    EXPECT_EQ(x->userData().color(), y->userData().color());
    EXPECT_EQ(x->parent() == a->folder(), y->parent() == b->folder());
    if (!x->isImage())
      continue;
    auto xi = static_cast<const LayerImage*>(x);
    auto yi = static_cast<const LayerImage*>(y);
    EXPECT_EQ(xi->opacity(), yi->opacity());
    EXPECT_EQ(xi->blendMode(), yi->blendMode());
    ASSERT_EQ(xi->getCelsCount(), yi->getCelsCount());
    for (frame_t f=0; f<a->totalFrames(); ++f) {
      auto cx = xi->cel(f);
      auto cy = yi->cel(f);
      ASSERT_EQ(bool(cx), bool(cy)) << "frame " << f;
      if (!cx)
        continue;
      EXPECT_EQ(cx->position(), cy->position());
      EXPECT_EQ(cx->opacity(), cy->opacity());
      EXPECT_EQ(cx->data()->userData().text(), cy->data()->userData().text());
      EXPECT_EQ(cx->links(), cy->links()) << "linked cels must stay linked";
      expectSameImage(cx->image(), cy->image());
    }
  }
}

// A sprite that uses every stored feature.
std::unique_ptr<Sprite> makeRichSprite(PixelFormat format, CellShape shape, int w, int h)
{
  std::unique_ptr<Sprite> spr(new Sprite(format, w, h, 32));
  spr->setCellShape(shape);
  spr->setTotalFrames(3);
  spr->setFrameDuration(0, 100);
  spr->setFrameDuration(1, 40);
  spr->setFrameDuration(2, 250);
  if (format == IMAGE_INDEXED)
    spr->setTransparentColor(3);

  for (int i=0; i<spr->palette(0)->size(); ++i)
    spr->palette(0)->setEntry(i, rgba(i*7, 255-i*5, i*3, i == 0 ? 0: 255));
  auto pal2 = Palette::create(16);
  pal2->setFrame(2);
  for (int i=0; i<16; ++i)
    pal2->setEntry(i, rgba(i*15, 0, 128, 200));
  spr->setPalette(*pal2, true);

  auto tag = new FrameTag(0, 1);
  tag->setName("walk \"left\"");
  tag->setAniDir(AniDir::PING_PONG);
  tag->setColor(rgba(10, 20, 30, 255));
  spr->frameTags().add(tag);

  // Background layer, a folder with two layers, and a top layer.
  auto bg = new LayerImage(spr.get());
  bg->setName("Background");
  spr->folder()->addLayer(bg);
  bg->configureAsBackground();

  auto folder = new LayerFolder(spr.get());
  folder->setName("Body");
  folder->setVisible(false);
  UserData ud; ud.setText("notes ✓"); ud.setColor(rgba(1, 2, 3, 4));
  folder->setUserData(ud);
  spr->folder()->addLayer(folder);

  auto arm = new LayerImage(spr.get());
  arm->setName("Arm");
  arm->setOpacity(128);
  arm->setBlendMode(BlendMode::MULTIPLY);
  folder->addLayer(arm);

  auto leg = new LayerImage(spr.get());
  leg->setName("Leg");
  leg->setEditable(false);
  leg->setContinuous(true);
  folder->addLayer(leg);

  auto top = new LayerImage(spr.get());
  top->setName("Top");
  spr->folder()->addLayer(top);

  auto fill = [&](Image* img, int seed) {
    for (int y=0; y<img->height(); ++y)
      for (int x=0; x<img->width(); ++x) {
        int v = (x*31 + y*17 + seed*13) & 0xff;
        switch (format) {
          case IMAGE_RGB: put_pixel(img, x, y, rgba(v, 255-v, (v*3)&0xff, (x+y) % 3 ? 255: 0)); break;
          case IMAGE_GRAYSCALE: put_pixel(img, x, y, graya(v, (x % 2) ? 255: 90)); break;
          default: put_pixel(img, x, y, v % 32); break;
        }
      }
  };

  for (frame_t f=0; f<3; ++f) {
    ImageRef img(Image::create(format, w, h));
    fill(img.get(), f);
    bg->addCel(std::make_shared<Cel>(f, img));
  }

  // Arm: cel with a negative offset and opacity, then a linked cel.
  ImageRef armImg(Image::create(format, 5, 3));
  fill(armImg.get(), 7);
  auto armCel = std::make_shared<Cel>(0, armImg);
  armCel->setPosition(-2, 4);
  armCel->setOpacity(77);
  UserData cud; cud.setText("cel note");
  armCel->data()->setUserData(cud);
  arm->addCel(armCel);
  auto link = Cel::createLink(armCel);
  link->setFrame(2);
  arm->addCel(link);

  // Leg: an odd offset, in frame 1 only.
  ImageRef legImg(Image::create(format, 4, 7));
  fill(legImg.get(), 3);
  auto legCel = std::make_shared<Cel>(1, legImg);
  legCel->setPosition(3, 0);
  leg->addCel(legCel);

  return spr;
}

// Builds a ZIP with the given entries, for malformed-input tests.
std::vector<uint8_t> makeZip(const std::map<std::string, std::string>& files)
{
  std::vector<uint8_t> out(1 << 20);
  size_t used = 0;
  struct archive* a = archive_write_new();
  archive_write_set_format_zip(a);
  archive_write_open_memory(a, out.data(), out.size(), &used);
  for (const auto& f : files) {
    struct archive_entry* e = archive_entry_new();
    archive_entry_set_pathname(e, f.first.c_str());
    archive_entry_set_filetype(e, AE_IFREG);
    archive_entry_set_perm(e, 0644);
    archive_entry_set_size(e, la_int64_t(f.second.size()));
    archive_write_header(a, e);
    archive_write_data(a, f.second.data(), f.second.size());
    archive_entry_free(e);
  }
  archive_write_close(a);
  archive_write_free(a);
  out.resize(used);
  return out;
}

std::string manifestText(const std::vector<uint8_t>& bytes)
{
  std::string text;
  struct archive* a = archive_read_new();
  archive_read_support_format_zip(a);
  archive_read_open_memory(a, bytes.data(), bytes.size());
  struct archive_entry* e;
  while (archive_read_next_header(a, &e) == ARCHIVE_OK) {
    if (std::string(archive_entry_pathname(e)) == kManifestEntry) {
      char buf[4096];
      la_ssize_t n;
      while ((n = archive_read_data(a, buf, sizeof(buf))) > 0)
        text.append(buf, n);
    }
  }
  archive_read_free(a);
  return text;
}

} // anonymous namespace

class NativeRoundTrip : public testing::TestWithParam<std::tuple<PixelFormat, CellShape, int, int>> { };

TEST_P(NativeRoundTrip, LosslessAndDeterministic)
{
  auto [format, shape, w, h] = GetParam();
  auto original = makeRichSprite(format, shape, w, h);

  std::vector<uint8_t> bytes = encode_native(original.get());
  auto decoded = decode_native(bytes);
  expectSameSprite(original.get(), decoded.get());

  // Encoding the decoded sprite again gives identical bytes.
  EXPECT_EQ(bytes, encode_native(decoded.get()));
}

INSTANTIATE_TEST_SUITE_P(
  Formats, NativeRoundTrip,
  testing::Values(
    std::make_tuple(IMAGE_RGB, CellShape::Triangle, 16, 8),
    std::make_tuple(IMAGE_RGB, CellShape::Triangle, 7, 5),      // odd sizes
    std::make_tuple(IMAGE_INDEXED, CellShape::Triangle, 9, 4),
    std::make_tuple(IMAGE_GRAYSCALE, CellShape::Triangle, 3, 3),
    std::make_tuple(IMAGE_RGB, CellShape::Hexagon, 7, 4),       // hexels
    std::make_tuple(IMAGE_RGB, CellShape::Square, 32, 32),      // pixel sprites too
    std::make_tuple(IMAGE_INDEXED, CellShape::Square, 1, 1)));

TEST(NativeFormat, EveryCellKeepsPositionOrientationAndColor)
{
  // The amendment's proof-of-concept: paint a few cells, save, reload.
  std::unique_ptr<Sprite> spr(Sprite::createBasicSprite(IMAGE_RGB, 6, 4, 256));
  spr->setCellShape(CellShape::Triangle);
  Image* img = spr->folder()->getFirstLayer()->cel(0)->image();
  struct Cell { int x, y; color_t c; };
  const std::vector<Cell> painted = {
    { 0, 0, rgba(255, 0, 0, 255) },     // up
    { 1, 0, rgba(0, 255, 0, 255) },     // down
    { 5, 3, rgba(0, 0, 255, 128) },     // down, semi-transparent
    { 2, 2, rgba(9, 8, 7, 255) },       // up
  };
  for (auto& p : painted)
    put_pixel(img, p.x, p.y, p.c);

  auto reloaded = decode_native(encode_native(spr.get()));
  ASSERT_EQ(CellShape::Triangle, reloaded->cellShape());
  const Image* out = reloaded->folder()->getFirstLayer()->cel(0)->image();
  for (int y=0; y<4; ++y)
    for (int x=0; x<6; ++x) {
      color_t expected = 0;
      for (auto& p : painted)
        if (p.x == x && p.y == y)
          expected = p.c;
      EXPECT_EQ(expected, get_pixel(out, x, y)) << x << "," << y;
      // Orientation is derived from the unchanged coordinates.
      EXPECT_EQ(trixel::isUp(x, y), (x + y) % 2 == 0);
    }
}

TEST(NativeFormat, ManifestIsReadableJson)
{
  auto spr = makeRichSprite(IMAGE_RGB, CellShape::Triangle, 4, 2);
  std::string m = manifestText(encode_native(spr.get()));
  EXPECT_NE(std::string::npos, m.find("\"format\": \"trisprite\""));
  EXPECT_NE(std::string::npos, m.find("\"cellShape\": \"triangle\""));
  EXPECT_NE(std::string::npos, m.find("\"lattice\": \"rows-v1\""));
  EXPECT_NE(std::string::npos, m.find("\"name\": \"walk \\\"left\\\"\""));
}

TEST(NativeFormat, RejectsInvalidInput)
{
  auto spr = makeRichSprite(IMAGE_RGB, CellShape::Triangle, 4, 2);
  std::string good = manifestText(encode_native(spr.get()));
  auto replaced = [&](const std::string& from, const std::string& to) {
    std::string m = good;
    size_t i = m.find(from);
    EXPECT_NE(std::string::npos, i) << from;
    m.replace(i, from.size(), to);
    return m;
  };

  // Not a ZIP at all.
  EXPECT_THROW(decode_native(std::vector<uint8_t>{1, 2, 3}), NativeFormatError);
  // ZIP without manifest.
  EXPECT_THROW(decode_native(makeZip({{"other.txt", "x"}})), NativeFormatError);
  // Invalid JSON.
  EXPECT_THROW(decode_native(makeZip({{kManifestEntry, "{ nope"}})), NativeFormatError);
  // Newer format version.
  EXPECT_THROW(decode_native(makeZip({{kManifestEntry,
    replaced("\"formatVersion\": 1", "\"formatVersion\": 2")}})), NativeFormatError);
  // Unknown cell shape must not fall back to square cells.
  EXPECT_THROW(decode_native(makeZip({{kManifestEntry,
    replaced("\"cellShape\": \"triangle\"", "\"cellShape\": \"octagon\"")}})), NativeFormatError);
  // Missing cell data entry.
  EXPECT_THROW(decode_native(makeZip({{kManifestEntry, good}})), NativeFormatError);
  // Truncated cell data.
  EXPECT_THROW(decode_native(makeZip({{kManifestEntry, good},
                                      {"cels/0.bin", "TRXC\x01"}})), NativeFormatError);
}

int main(int argc, char** argv)
{
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
