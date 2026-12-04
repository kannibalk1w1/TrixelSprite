// TriSprite
// Copyright (c) 2026 TriSprite contributors
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

// trisprite-cli: export, render and inspect .trixel files without the
// editor. Used by tests, build pipelines and game-engine importers.

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "doc/layer.h"
#include "doc/sprite.h"
#include "trisprite/cells_json.h"
#include "trisprite/common.h"
#include "trisprite/examples.h"
#include "trisprite/fixtures.h"
#include "trisprite/native_format.h"
#include "trisprite/raster_export.h"
#include "trisprite/vector_export.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>

using namespace trisprite;

namespace {

int usage()
{
  std::cerr <<
    "Usage:\n"
    "  trisprite-cli info FILE.trixel\n"
    "  trisprite-cli export-json FILE.trixel OUT.json\n"
    "  trisprite-cli export-png FILE.trixel OUT.png [--scale N] [--frame F]\n"
    "  trisprite-cli export-sheet FILE.trixel OUT.png [--scale N] [--columns C]\n"
    "      (also writes OUT.json: frames, durations, tags; Aseprite array layout)\n"
    "  trisprite-cli export-svg FILE.trixel OUT.svg [--scale N] [--frame F] [--cells] [--no-seam-stroke]\n"
    "  trisprite-cli export-mesh FILE.trixel OUT.(obj|gltf|glb) [--frame F] [--unit U] [--origin top-left] [--vertex-colors]\n"
    "      (--unit: output units per half triangle edge, default 1)\n"
    "  trisprite-cli resave FILE.trixel OUT.trixel\n"
    "  trisprite-cli make-fixtures DIR [--scale N]\n"
    "  trisprite-cli make-examples DIR [--scale N]\n"
    "\n"
    "--scale is the number of pixels per cell column (default 16):\n"
    "per half triangle edge for trixel sprites, per pixel for pixel sprites.\n";
  return 2;
}

void writeText(const std::string& filename, const std::string& text)
{
  std::ofstream f(filename, std::ios::binary | std::ios::trunc);
  if (!f)
    throw std::runtime_error("Cannot open \"" + filename + "\" for writing");
  f << text;
}

int intOption(int argc, char** argv, const char* name, int def)
{
  for (int i=0; i+1<argc; ++i)
    if (std::strcmp(argv[i], name) == 0)
      return std::atoi(argv[i+1]);
  return def;
}

double doubleOption(int argc, char** argv, const char* name, double def)
{
  for (int i=0; i+1<argc; ++i)
    if (std::strcmp(argv[i], name) == 0)
      return std::atof(argv[i+1]);
  return def;
}

const char* stringOption(int argc, char** argv, const char* name, const char* def)
{
  for (int i=0; i+1<argc; ++i)
    if (std::strcmp(argv[i], name) == 0)
      return argv[i+1];
  return def;
}

bool flag(int argc, char** argv, const char* name)
{
  for (int i=0; i<argc; ++i)
    if (std::strcmp(argv[i], name) == 0)
      return true;
  return false;
}

bool endsWith(const std::string& s, const std::string& end)
{
  return s.size() >= end.size() && s.compare(s.size() - end.size(), end.size(), end) == 0;
}

int info(const std::string& fn)
{
  auto spr = load_native_file(fn);
  std::cout << "cell shape: " << cell_shape_name(spr->cellShape()) << "\n"
            << "size:       " << spr->width() << " x " << spr->height() << " cells\n"
            << "frames:     " << spr->totalFrames() << "\n";
  for_each_layer(spr->folder(), [](const doc::Layer* l, int index, int parent) {
    std::cout << "layer " << index << ": \"" << l->name() << "\""
              << (l->isFolder() ? " (folder)": "")
              << (parent >= 0 ? " in " + std::to_string(parent): std::string())
              << (l->isVisible() ? "": " hidden") << "\n";
  });
  return 0;
}

} // anonymous namespace

int main(int argc, char** argv)
{
  if (argc < 3)
    return usage();
  const std::string cmd = argv[1];
  try {
    if (cmd == "info")
      return info(argv[2]);

    if (cmd == "export-json" && argc >= 4) {
      auto spr = load_native_file(argv[2]);
      writeText(argv[3], export_cells_json(spr.get()));
      return 0;
    }

    if (cmd == "export-png" && argc >= 4) {
      auto spr = load_native_file(argv[2]);
      const int scale = intOption(argc, argv, "--scale", 16);
      const int frame = intOption(argc, argv, "--frame", 0);
      if (frame < 0 || frame >= spr->totalFrames())
        throw std::runtime_error("Frame out of range");
      auto img = render_frame(spr.get(), frame, scale);
      write_png(img.get(), argv[3]);
      return 0;
    }

    if (cmd == "export-sheet" && argc >= 4) {
      auto spr = load_native_file(argv[2]);
      const std::string png = argv[3];
      std::string json = png;
      size_t dot = json.find_last_of('.');
      json = (dot == std::string::npos ? json: json.substr(0, dot)) + ".json";
      size_t slash = png.find_last_of("/\\");
      auto sheet = render_sheet(spr.get(), intOption(argc, argv, "--scale", 16),
                                intOption(argc, argv, "--columns", 0),
                                slash == std::string::npos ? png: png.substr(slash + 1));
      write_png(sheet.image.get(), png);
      writeText(json, sheet.json);
      return 0;
    }

    if (cmd == "export-svg" && argc >= 4) {
      auto spr = load_native_file(argv[2]);
      SvgOptions opts;
      opts.scale = intOption(argc, argv, "--scale", 16);
      opts.mergeRegions = !flag(argc, argv, "--cells");
      opts.seamStroke = !flag(argc, argv, "--no-seam-stroke");
      writeText(argv[3], export_svg(spr.get(), intOption(argc, argv, "--frame", 0), opts));
      return 0;
    }

    if (cmd == "export-mesh" && argc >= 4) {
      auto spr = load_native_file(argv[2]);
      const std::string out = argv[3];
      const int frame = intOption(argc, argv, "--frame", 0);
      MeshOptions opts;
      opts.scale = doubleOption(argc, argv, "--unit", 1.0);
      const std::string origin = stringOption(argc, argv, "--origin", "center");
      if (origin != "center" && origin != "top-left")
        throw std::runtime_error("--origin must be center or top-left");
      opts.centerPivot = (origin == "center");
      opts.gltfVertexColors = flag(argc, argv, "--vertex-colors");
      if (!(opts.scale > 0))
        throw std::runtime_error("--unit must be more than 0");
      if (endsWith(out, ".obj"))
        writeText(out, export_obj(spr.get(), frame, opts));
      else if (endsWith(out, ".glb"))
        writeText(out, export_gltf(spr.get(), frame, true, opts));
      else if (endsWith(out, ".gltf"))
        writeText(out, export_gltf(spr.get(), frame, false, opts));
      else
        throw std::runtime_error("Mesh file must end with .obj, .gltf or .glb");
      return 0;
    }

    if (cmd == "resave" && argc >= 4) {
      auto spr = load_native_file(argv[2]);
      save_native_file(spr.get(), argv[3]);
      return 0;
    }

    if (cmd == "make-examples") {
      const std::string dir = argv[2];
      const int scale = intOption(argc, argv, "--scale", 8);
      std::string index = "# TriSprite examples\n\nGenerated by `trisprite-cli make-examples`.\n\n"
                          "| File | Description |\n|------|-------------|\n";
      for (auto& ex : make_examples()) {
        const std::string base = dir + "/" + ex.name;
        save_native_file(ex.sprite.get(), base + ".trixel");
        auto img = render_frame(ex.sprite.get(), 0, scale);
        write_png(img.get(), base + ".png");
        index += "| `" + ex.name + ".trixel` | " + ex.description + " |\n";
      }
      index += "\nEach `.png` is frame 0 at scale " + std::to_string(scale) + ". Open the "
               "`.trixel` files in TriSprite, or import them with the Godot addon.\n";
      writeText(dir + "/README.md", index);
      return 0;
    }

    if (cmd == "make-fixtures") {
      const std::string dir = argv[2];
      const int scale = intOption(argc, argv, "--scale", 16);
      std::string index = "# TriSprite fixtures\n\nGenerated by `trisprite-cli make-fixtures`.\n\n"
                          "| Name | Description |\n|------|-------------|\n";
      for (auto& fx : make_fixtures()) {
        const std::string base = dir + "/" + fx.name;
        save_native_file(fx.sprite.get(), base + ".trixel");
        writeText(base + ".json", export_cells_json(fx.sprite.get()));
        auto img = render_frame(fx.sprite.get(), 0, scale);
        write_png(img.get(), base + ".png");
        writeText(base + ".svg", export_svg(fx.sprite.get(), 0));
        writeText(base + ".gltf", export_gltf(fx.sprite.get(), 0, false));
        index += "| `" + fx.name + "` | " + fx.description + " |\n";
      }
      index += "\nEach fixture has: `.trixel` (native), `.json` (cells export), "
               "`.png` (frame 0, scale " + std::to_string(scale) + "), `.svg` (frame 0, merged "
               "regions) and `.gltf` (frame 0 mesh, centre origin, unit 1).\n";
      writeText(dir + "/README.md", index);
      return 0;
    }
  }
  catch (const std::exception& e) {
    std::cerr << "trisprite-cli: " << e.what() << "\n";
    return 1;
  }
  return usage();
}
