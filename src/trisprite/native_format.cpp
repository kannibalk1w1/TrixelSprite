// TriSprite
// Copyright (c) 2026 TriSprite contributors
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "trisprite/native_format.h"

#include "doc/blend_mode.h"
#include "doc/cel.h"
#include "doc/cel_data.h"
#include "doc/frame_tag.h"
#include "doc/image.h"
#include "doc/image_impl.h"
#include "doc/layer.h"
#include "doc/palette.h"
#include "doc/primitives_fast.h"
#include "doc/sprite.h"
#include "doc/user_data.h"
#include "trisprite/json_writer.h"

#include "JSON.hpp"

#include <archive.h>
#include <archive_entry.h>

#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>

namespace trisprite {

using namespace doc;

const char* const kManifestEntry = "manifest.json";

namespace {

// Limits that protect the reader from broken or hostile files.
constexpr int kMaxSize = 65535;
constexpr uint64_t kMaxEntryBytes = 1ull << 30;   // 1 GiB per entry
constexpr int kMaxLayers = 65535;
constexpr int kMaxFrames = 65535;

const char kCelMagic[4] = { 'T', 'R', 'X', 'C' };
constexpr int kCelVersion = 1;
constexpr int kCelHeaderSize = 4 + 2 + 1 + 1 + 4 + 4;

[[noreturn]] void fail(const std::string& msg)
{
  throw NativeFormatError(msg);
}

//////////////////////////////////////////////////////////////////////
// Names

const char* colorModeName(PixelFormat f)
{
  switch (f) {
    case IMAGE_RGB: return "rgba";
    case IMAGE_GRAYSCALE: return "grayscale";
    case IMAGE_INDEXED: return "indexed";
    default: fail("Unsupported color mode");
  }
}

PixelFormat colorModeFromName(const std::string& s)
{
  if (s == "rgba") return IMAGE_RGB;
  if (s == "grayscale") return IMAGE_GRAYSCALE;
  if (s == "indexed") return IMAGE_INDEXED;
  fail("Unknown color mode \"" + s + "\"");
}

int bytesPerCell(PixelFormat f)
{
  switch (f) {
    case IMAGE_RGB: return 4;
    case IMAGE_GRAYSCALE: return 2;
    case IMAGE_INDEXED: return 1;
    default: fail("Unsupported color mode");
  }
}

const char* cellShapeName(CellShape s)
{
  switch (s) {
    case CellShape::Square: return "square";
    case CellShape::Triangle: return "triangle";
  }
  fail("Unsupported cell shape");
}

const char* latticeName(CellShape s)
{
  switch (s) {
    case CellShape::Square: return "square";
    case CellShape::Triangle: return "rows-v1";
  }
  fail("Unsupported cell shape");
}

CellShape cellShapeFromNames(const std::string& shape, const std::string& lattice)
{
  if (shape == "square" && lattice == "square")
    return CellShape::Square;
  if (shape == "triangle" && lattice == "rows-v1")
    return CellShape::Triangle;
  // Never fall back to square cells: the artwork would be wrong.
  fail("Unsupported cell geometry \"" + shape + "\" / \"" + lattice + "\"");
}

const char* aniDirName(AniDir d)
{
  switch (d) {
    case AniDir::FORWARD: return "forward";
    case AniDir::REVERSE: return "reverse";
    case AniDir::PING_PONG: return "pingpong";
  }
  return "forward";
}

AniDir aniDirFromName(const std::string& s)
{
  if (s == "forward") return AniDir::FORWARD;
  if (s == "reverse") return AniDir::REVERSE;
  if (s == "pingpong") return AniDir::PING_PONG;
  fail("Unknown tag direction \"" + s + "\"");
}

BlendMode blendModeFromName(const std::string& s)
{
  for (int i=int(BlendMode::NORMAL); i<=int(BlendMode::HSL_LUMINOSITY); ++i)
    if (blend_mode_to_string(BlendMode(i)) == s)
      return BlendMode(i);
  fail("Unknown blend mode \"" + s + "\"");
}

std::string colorToHex(color_t c)
{
  char buf[16];
  std::snprintf(buf, sizeof(buf), "#%02x%02x%02x%02x",
                rgba_getr(c), rgba_getg(c), rgba_getb(c), rgba_geta(c));
  return buf;
}

color_t colorFromHex(const std::string& s)
{
  unsigned r, g, b, a;
  if (s.size() != 9 || s[0] != '#' ||
      std::sscanf(s.c_str()+1, "%2x%2x%2x%2x", &r, &g, &b, &a) != 4)
    fail("Invalid color \"" + s + "\"");
  return rgba(r, g, b, a);
}

//////////////////////////////////////////////////////////////////////
// ZIP container

using Entries = std::map<std::string, std::vector<uint8_t>>;

la_ssize_t writeToVector(struct archive*, void* data, const void* buf, size_t n)
{
  auto out = static_cast<std::vector<uint8_t>*>(data);
  auto p = static_cast<const uint8_t*>(buf);
  out->insert(out->end(), p, p+n);
  return la_ssize_t(n);
}

std::vector<uint8_t> writeZip(const std::vector<std::pair<std::string, std::vector<uint8_t>>>& entries)
{
  std::vector<uint8_t> out;
  struct archive* a = archive_write_new();
  archive_write_set_format_zip(a);
  archive_write_set_options(a, "zip:compression=deflate");
  archive_write_set_bytes_in_last_block(a, 1);
  if (archive_write_open(a, &out, nullptr, writeToVector, nullptr) != ARCHIVE_OK) {
    std::string err = archive_error_string(a) ? archive_error_string(a): "?";
    archive_write_free(a);
    fail("Cannot create archive: " + err);
  }

  for (const auto& e : entries) {
    struct archive_entry* entry = archive_entry_new();
    archive_entry_set_pathname(entry, e.first.c_str());
    archive_entry_set_filetype(entry, AE_IFREG);
    archive_entry_set_perm(entry, 0644);
    archive_entry_set_size(entry, la_int64_t(e.second.size()));
    // Fixed time stamp (1980-01-01) so the output is deterministic.
    archive_entry_set_mtime(entry, 315532800, 0);
    if (archive_write_header(a, entry) != ARCHIVE_OK ||
        (!e.second.empty() &&
         archive_write_data(a, e.second.data(), e.second.size()) != la_ssize_t(e.second.size()))) {
      std::string err = archive_error_string(a) ? archive_error_string(a): "?";
      archive_entry_free(entry);
      archive_write_free(a);
      fail("Cannot write archive entry: " + err);
    }
    archive_entry_free(entry);
  }
  archive_write_close(a);
  archive_write_free(a);
  return out;
}

Entries readZip(const std::vector<uint8_t>& bytes)
{
  Entries entries;
  struct archive* a = archive_read_new();
  archive_read_support_format_zip(a);
  if (archive_read_open_memory(a, bytes.data(), bytes.size()) != ARCHIVE_OK) {
    archive_read_free(a);
    fail("Not a .trixel container (ZIP expected)");
  }

  struct archive_entry* entry;
  int r;
  while ((r = archive_read_next_header(a, &entry)) == ARCHIVE_OK) {
    if (archive_entry_filetype(entry) != AE_IFREG)
      continue;
    std::string name = archive_entry_pathname(entry);
    std::vector<uint8_t> data;
    uint8_t buf[64*1024];
    la_ssize_t n;
    while ((n = archive_read_data(a, buf, sizeof(buf))) > 0) {
      if (data.size() + size_t(n) > kMaxEntryBytes) {
        archive_read_free(a);
        fail("Archive entry too large: " + name);
      }
      data.insert(data.end(), buf, buf+n);
    }
    if (n < 0) {
      archive_read_free(a);
      fail("Corrupt archive entry: " + name);
    }
    entries[name] = std::move(data);
  }
  if (r != ARCHIVE_EOF) {
    archive_read_free(a);
    fail("Corrupt .trixel container");
  }
  archive_read_free(a);
  return entries;
}

//////////////////////////////////////////////////////////////////////
// Cell images

void put16(std::vector<uint8_t>& v, uint32_t x) { v.push_back(x & 0xff); v.push_back((x >> 8) & 0xff); }
void put32(std::vector<uint8_t>& v, uint32_t x) { put16(v, x & 0xffff); put16(v, x >> 16); }
uint32_t get16(const uint8_t* p) { return p[0] | (p[1] << 8); }
uint32_t get32(const uint8_t* p) { return get16(p) | (get16(p+2) << 16); }

std::vector<uint8_t> encodeCells(const Image* image)
{
  const PixelFormat f = image->pixelFormat();
  std::vector<uint8_t> out;
  out.reserve(kCelHeaderSize + size_t(image->width()) * image->height() * bytesPerCell(f));
  out.insert(out.end(), kCelMagic, kCelMagic+4);
  put16(out, kCelVersion);
  out.push_back(uint8_t(f));
  out.push_back(0);   // encoding 0: dense rows
  put32(out, image->width());
  put32(out, image->height());

  for (int y=0; y<image->height(); ++y) {
    for (int x=0; x<image->width(); ++x) {
      switch (f) {
        case IMAGE_RGB: {
          color_t c = get_pixel_fast<RgbTraits>(image, x, y);
          out.push_back(rgba_getr(c));
          out.push_back(rgba_getg(c));
          out.push_back(rgba_getb(c));
          out.push_back(rgba_geta(c));
          break;
        }
        case IMAGE_GRAYSCALE: {
          color_t c = get_pixel_fast<GrayscaleTraits>(image, x, y);
          out.push_back(graya_getv(c));
          out.push_back(graya_geta(c));
          break;
        }
        case IMAGE_INDEXED:
          out.push_back(uint8_t(get_pixel_fast<IndexedTraits>(image, x, y)));
          break;
        default:
          fail("Unsupported cel image format");
      }
    }
  }
  return out;
}

ImageRef decodeCells(const std::vector<uint8_t>& data, PixelFormat spriteFormat, const std::string& name)
{
  if (data.size() < size_t(kCelHeaderSize) ||
      std::memcmp(data.data(), kCelMagic, 4) != 0)
    fail("Invalid cell data header in " + name);

  const uint8_t* p = data.data();
  if (int(get16(p+4)) > kCelVersion)
    fail("Unsupported cell data version in " + name);
  PixelFormat f = PixelFormat(p[6]);
  if (f != spriteFormat)
    fail("Cell data color mode does not match the sprite in " + name);
  if (p[7] != 0)
    fail("Unsupported cell data encoding in " + name);
  uint32_t w = get32(p+8);
  uint32_t h = get32(p+12);
  if (w < 1 || h < 1 || w > uint32_t(kMaxSize) || h > uint32_t(kMaxSize))
    fail("Invalid cell data size in " + name);
  const int bpc = bytesPerCell(f);
  if (data.size() != size_t(kCelHeaderSize) + size_t(w) * h * bpc)
    fail("Cell data length does not match its size in " + name);

  ImageRef image(Image::create(f, int(w), int(h)));
  const uint8_t* s = p + kCelHeaderSize;
  for (int y=0; y<int(h); ++y) {
    for (int x=0; x<int(w); ++x, s += bpc) {
      switch (f) {
        case IMAGE_RGB:
          put_pixel_fast<RgbTraits>(image.get(), x, y, rgba(s[0], s[1], s[2], s[3]));
          break;
        case IMAGE_GRAYSCALE:
          put_pixel_fast<GrayscaleTraits>(image.get(), x, y, graya(s[0], s[1]));
          break;
        case IMAGE_INDEXED:
          put_pixel_fast<IndexedTraits>(image.get(), x, y, s[0]);
          break;
        default:
          break;
      }
    }
  }
  return image;
}

//////////////////////////////////////////////////////////////////////
// JSON reading helpers

using JValue = JSON::Value;

JValue* member(JValue& obj, const std::string& key)
{
  if (!obj.isObject())
    return nullptr;
  auto& map = obj.object().map;
  auto it = map.find(key);
  return (it == map.end() ? nullptr: &it->second);
}

JValue& required(JValue& obj, const std::string& key)
{
  JValue* v = member(obj, key);
  if (!v)
    fail("Missing field \"" + key + "\"");
  return *v;
}

int getInt(JValue& obj, const std::string& key, int minValue, int maxValue)
{
  JValue& v = required(obj, key);
  if (!v.isNumber())
    fail("Field \"" + key + "\" must be a number");
  double d = v.number();
  if (d != double(int64_t(d)) || d < minValue || d > maxValue)
    fail("Field \"" + key + "\" is out of range");
  return int(d);
}

std::string getString(JValue& obj, const std::string& key)
{
  JValue& v = required(obj, key);
  if (!v.isString())
    fail("Field \"" + key + "\" must be a string");
  return v.string();
}

bool getBool(JValue& obj, const std::string& key)
{
  JValue& v = required(obj, key);
  if (!v.isBoolean())
    fail("Field \"" + key + "\" must be true or false");
  return v.boolean();
}

JSON::Array& getArray(JValue& obj, const std::string& key)
{
  JValue& v = required(obj, key);
  if (!v.isArray())
    fail("Field \"" + key + "\" must be an array");
  return v.array();
}

void writeUserData(JsonWriter& w, const UserData& ud)
{
  if (ud.text().empty() && ud.color() == 0)
    return;
  w.key("userData").beginObject();
  w.field("text", ud.text());
  w.field("color", colorToHex(ud.color()));
  w.endObject();
}

UserData readUserData(JValue& obj)
{
  UserData ud;
  if (JValue* v = member(obj, "userData")) {
    ud.setText(getString(*v, "text"));
    ud.setColor(colorFromHex(getString(*v, "color")));
  }
  return ud;
}

//////////////////////////////////////////////////////////////////////
// Encoder

struct Encoder {
  const Sprite* sprite;
  JsonWriter w;
  std::vector<std::pair<std::string, std::vector<uint8_t>>> files;
  std::map<const CelData*, int> celDataIds;
  std::vector<const CelData*> celDataList;
  struct CelRef { int layer; frame_t frame; int data; };
  std::vector<CelRef> cels;
  int layerCount = 0;

  void layers(const LayerFolder* folder, int parent) {
    for (auto it=folder->getLayerBegin(); it!=folder->getLayerEnd(); ++it) {
      const Layer* layer = *it;
      const int index = layerCount++;
      w.beginObject();
      w.field("name", layer->name());
      w.field("type", layer->isFolder() ? "folder": "image");
      w.field("parent", parent);
      w.field("visible", layer->isVisible());
      w.field("editable", layer->isEditable());
      w.field("movable", layer->isMovable());
      w.field("background", layer->isBackground());
      w.field("continuous", layer->isContinuous());
      if (layer->isImage()) {
        auto img = static_cast<const LayerImage*>(layer);
        w.field("opacity", img->opacity());
        w.field("blendMode", blend_mode_to_string(img->blendMode()));
        for (auto c=img->getCelBegin(); c!=img->getCelEnd(); ++c) {
          const CelData* data = (*c)->data();
          auto found = celDataIds.find(data);
          int id;
          if (found == celDataIds.end()) {
            id = int(celDataList.size());
            celDataIds[data] = id;
            celDataList.push_back(data);
          }
          else
            id = found->second;
          cels.push_back(CelRef{ index, (*c)->frame(), id });
        }
      }
      writeUserData(w, layer->userData());
      w.endObject();

      if (layer->isFolder())
        layers(static_cast<const LayerFolder*>(layer), index);
    }
  }

  std::vector<uint8_t> run() {
    const CellShape shape = sprite->cellShape();
    w.beginObject();
    w.field("format", "trisprite");
    w.field("formatVersion", kNativeFormatVersion);
    w.field("generator", "TriSprite");

    w.key("geometry").beginObject();
    w.field("cellShape", cellShapeName(shape));
    w.field("lattice", latticeName(shape));
    w.endObject();

    w.field("width", sprite->width());
    w.field("height", sprite->height());
    w.field("colorMode", colorModeName(sprite->pixelFormat()));
    w.field("transparentIndex", int(sprite->transparentColor()));

    w.key("frames").beginArray();
    for (frame_t f=0; f<sprite->totalFrames(); ++f) {
      w.beginObject(); w.field("duration", sprite->frameDuration(f)); w.endObject();
    }
    w.endArray();

    w.key("palettes").beginArray();
    for (const auto& pal : sprite->getPalettes()) {
      w.beginObject();
      w.field("frame", int(pal->frame()));
      w.key("colors").beginArray(true);
      for (int i=0; i<pal->size(); ++i)
        w.value(colorToHex(pal->entry(i)));
      w.endArray();
      w.endObject();
    }
    w.endArray();

    w.key("tags").beginArray();
    for (const FrameTag* tag : sprite->frameTags()) {
      w.beginObject();
      w.field("name", tag->name());
      w.field("from", int(tag->fromFrame()));
      w.field("to", int(tag->toFrame()));
      w.field("direction", aniDirName(tag->aniDir()));
      w.field("color", colorToHex(tag->color()));
      w.endObject();
    }
    w.endArray();

    w.key("layers").beginArray();
    layers(sprite->folder(), -1);
    w.endArray();

    w.key("celData").beginArray();
    for (int id=0; id<int(celDataList.size()); ++id) {
      const CelData* data = celDataList[id];
      const std::string name = "cels/" + std::to_string(id) + ".bin";
      w.beginObject();
      w.field("image", name);
      w.field("x", data->position().x);
      w.field("y", data->position().y);
      w.field("opacity", data->opacity());
      writeUserData(w, data->userData());
      w.endObject();
      files.push_back({ name, encodeCells(data->image()) });
    }
    w.endArray();

    w.key("cels").beginArray();
    for (const CelRef& c : cels) {
      w.beginObject(true); // one line per cel keeps large files readable
      w.field("layer", c.layer);
      w.field("frame", int(c.frame));
      w.field("data", c.data);
      w.endObject();
    }
    w.endArray();

    w.endObject();

    std::string manifest = w.str() + "\n";
    files.insert(files.begin(),
                 { kManifestEntry, std::vector<uint8_t>(manifest.begin(), manifest.end()) });
    return writeZip(files);
  }
};

} // anonymous namespace

std::vector<uint8_t> encode_native(const Sprite* sprite)
{
  Encoder enc;
  enc.sprite = sprite;
  return enc.run();
}

std::unique_ptr<Sprite> decode_native(const std::vector<uint8_t>& bytes)
{
  Entries entries = readZip(bytes);
  auto mit = entries.find(kManifestEntry);
  if (mit == entries.end())
    fail("Missing manifest.json");

  JValue root;
  try {
    root = JSON::parse(std::string(mit->second.begin(), mit->second.end()));
  }
  catch (const std::exception& e) {
    fail(std::string("Invalid manifest.json: ") + e.what());
  }
  if (!root.isObject())
    fail("Invalid manifest.json");

  if (getString(root, "format") != "trisprite")
    fail("Not a TriSprite document");
  const int version = getInt(root, "formatVersion", 1, 1 << 30);
  if (version > kNativeFormatVersion)
    fail("This file needs a newer TriSprite (format version " +
         std::to_string(version) + ")");

  JValue& geometry = required(root, "geometry");
  const CellShape shape = cellShapeFromNames(getString(geometry, "cellShape"),
                                             getString(geometry, "lattice"));
  const int width = getInt(root, "width", 1, kMaxSize);
  const int height = getInt(root, "height", 1, kMaxSize);
  const PixelFormat format = colorModeFromName(getString(root, "colorMode"));

  std::unique_ptr<Sprite> sprite(new Sprite(format, width, height, 256));
  sprite->setCellShape(shape);
  sprite->setTransparentColor(getInt(root, "transparentIndex", 0, 255));

  // Frames
  JSON::Array& frames = getArray(root, "frames");
  if (frames.empty() || int(frames.size()) > kMaxFrames)
    fail("Invalid number of frames");
  sprite->setTotalFrames(frame_t(frames.size()));
  for (int f=0; f<int(frames.size()); ++f)
    sprite->setFrameDuration(f, getInt(frames[f], "duration", 1, 65535));

  // Palettes
  for (JValue& p : getArray(root, "palettes")) {
    const int frame = getInt(p, "frame", 0, int(frames.size())-1);
    JSON::Array& colors = getArray(p, "colors");
    if (colors.empty() || colors.size() > 65536)
      fail("Invalid palette size");
    auto pal = Palette::create(int(colors.size()));
    pal->setFrame(frame);
    for (int i=0; i<int(colors.size()); ++i) {
      if (!colors[i].isString())
        fail("Palette colors must be strings");
      pal->setEntry(i, colorFromHex(colors[i].string()));
    }
    sprite->setPalette(*pal, true);
  }

  // Tags
  for (JValue& t : getArray(root, "tags")) {
    const int from = getInt(t, "from", 0, int(frames.size())-1);
    const int to = getInt(t, "to", from, int(frames.size())-1);
    FrameTag* tag = new FrameTag(from, to);
    tag->setName(getString(t, "name"));
    tag->setAniDir(aniDirFromName(getString(t, "direction")));
    tag->setColor(colorFromHex(getString(t, "color")));
    sprite->frameTags().add(tag);
  }

  // Layers (depth-first; a parent always comes before its children)
  std::vector<Layer*> layers;
  JSON::Array& jlayers = getArray(root, "layers");
  if (int(jlayers.size()) > kMaxLayers)
    fail("Too many layers");
  for (JValue& l : jlayers) {
    const int parent = getInt(l, "parent", -1, int(layers.size())-1);
    LayerFolder* parentFolder = sprite->folder();
    if (parent >= 0) {
      if (!layers[parent]->isFolder())
        fail("Layer parent is not a folder");
      parentFolder = static_cast<LayerFolder*>(layers[parent]);
    }

    const std::string type = getString(l, "type");
    Layer* layer;
    if (type == "image") {
      auto img = new LayerImage(sprite.get());
      img->setOpacity(getInt(l, "opacity", 0, 255));
      img->setBlendMode(blendModeFromName(getString(l, "blendMode")));
      layer = img;
    }
    else if (type == "folder")
      layer = new LayerFolder(sprite.get());
    else
      fail("Unknown layer type \"" + type + "\"");

    layer->setName(getString(l, "name"));
    layer->setVisible(getBool(l, "visible"));
    layer->setEditable(getBool(l, "editable"));
    layer->setMovable(getBool(l, "movable"));
    layer->setBackground(getBool(l, "background"));
    layer->setContinuous(getBool(l, "continuous"));
    layer->setUserData(readUserData(l));
    parentFolder->addLayer(layer);
    layers.push_back(layer);
  }

  // Cel data (shared by linked cels)
  std::vector<CelDataRef> celData;
  for (JValue& d : getArray(root, "celData")) {
    const std::string name = getString(d, "image");
    auto it = entries.find(name);
    if (it == entries.end())
      fail("Missing cell data entry " + name);
    CelDataRef data(new CelData(decodeCells(it->second, format, name)));
    data->setPosition(getInt(d, "x", -kMaxSize*4, kMaxSize*4),
                      getInt(d, "y", -kMaxSize*4, kMaxSize*4));
    data->setOpacity(getInt(d, "opacity", 0, 255));
    data->setUserData(readUserData(d));
    celData.push_back(data);
  }

  // Cels
  for (JValue& c : getArray(root, "cels")) {
    const int li = getInt(c, "layer", 0, int(layers.size())-1);
    const int frame = getInt(c, "frame", 0, int(frames.size())-1);
    const int di = getInt(c, "data", 0, int(celData.size())-1);
    if (!layers[li]->isImage())
      fail("Cel on a folder layer");
    auto img = static_cast<LayerImage*>(layers[li]);
    if (img->cel(frame))
      fail("Two cels on the same layer and frame");
    img->addCel(std::make_shared<Cel>(frame, celData[di]));
  }

  return sprite;
}

void save_native_file(const Sprite* sprite, const std::string& filename)
{
  std::vector<uint8_t> bytes = encode_native(sprite);
  std::ofstream f(filename, std::ios::binary | std::ios::trunc);
  if (!f)
    fail("Cannot open \"" + filename + "\" for writing");
  f.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
  if (!f)
    fail("Cannot write \"" + filename + "\"");
}

std::unique_ptr<Sprite> load_native_file(const std::string& filename)
{
  std::ifstream f(filename, std::ios::binary);
  if (!f)
    fail("Cannot open \"" + filename + "\"");
  std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)),
                             std::istreambuf_iterator<char>());
  return decode_native(bytes);
}

} // namespace trisprite
