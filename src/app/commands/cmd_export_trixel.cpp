// TriSprite | Copyright (C) 2026  TriSprite contributors
//
// This program is free software; you can redistribute it and/or modify
// it under the terms of the GNU General Public License version 2 as
// published by the Free Software Foundation.

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "app/commands/command.h"
#include "app/commands/params.h"
#include "app/context.h"
#include "app/document.h"
#include "app/file_selector.h"
#include "base/path.h"
#include "base/string.h"
#include "doc/site.h"
#include "doc/sprite.h"
#include "export_trixel_png.xml.h"
#include "trisprite/cells_json.h"
#include "trisprite/raster_export.h"
#include "trisprite/vector_export.h"
#include "ui/alert.h"

#include <cstdlib>
#include <fstream>

namespace app {

// Asks for the render scale. Returns 0 when cancelled.
static int ask_render_scale(const doc::Sprite* sprite, const char* title, const char* note)
{
  app::gen::ExportTrixelPng window;
  window.setText(title);
  window.note()->setText(note);
  static int lastScale = 16;
  window.scale()->setTextf("%d", lastScale);
  auto updateSize = [&]{
    int s = std::max(1, window.scale()->textInt());
    gfx::Size sz = trisprite::raster_size(sprite, s);
    window.resultSize()->setTextf("%d x %d px", sz.w, sz.h);
  };
  updateSize();
  window.scale()->Change.connect(updateSize);
  window.openWindowInForeground();
  if (window.closer() != window.okButton())
    return 0;
  return lastScale = std::max(1, std::min(4096, window.scale()->textInt()));
}

// Exports the active sprite as engine-independent cell JSON, a rendered
// PNG at a chosen scale, an SVG, or a mesh (OBJ, glTF, GLB). See
// FILE_FORMAT.md §4 to §6.
class ExportTrixelCommand : public Command {
public:
  enum class Kind { Json, Png, Svg, Mesh };

  ExportTrixelCommand(const char* id, const char* name, Kind kind)
    : Command(id, name, CmdRecordableFlag), m_kind(kind), m_png(kind == Kind::Png) { }
  Command* clone() const override { return new ExportTrixelCommand(*this); }

protected:
  void onLoadParams(const Params& params) override {
    m_filename = params.get("filename");
    std::string scale = params.get("scale");
    m_scale = (scale.empty() ? 0: std::atoi(scale.c_str()));
  }

  std::vector<CommandParamInfo> onDescribeParams() const override {
    std::vector<CommandParamInfo> info = {
      {"filename", "Output file. Empty opens the file dialog.", false, ""},
    };
    if (m_png)
      info.push_back({"scale", "Pixels per cell column. Empty opens the options dialog.", false, ""});
    return info;
  }

  bool onEnabled(Context* context) override {
    return context->checkFlags(ContextFlags::ActiveDocumentIsReadable |
                               ContextFlags::HasActiveSprite);
  }

  void onExecute(Context* context) override;

private:
  Kind m_kind;
  bool m_png;
  std::string m_filename;
  int m_scale = 0;
};

void ExportTrixelCommand::onExecute(Context* context)
{
  const Document* document = context->activeDocument();
  const doc::Sprite* sprite = document->sprite();
  const doc::frame_t frame = context->activeSite().frame();
  const bool ui = context->isUIAvailable();

  int scale = m_scale;
  if (m_png && scale <= 0) {
    if (!ui)
      return;
    scale = ask_render_scale(sprite, "Export Rendered PNG",
                             "Exports the current frame with a transparent background.");
    if (scale <= 0)
      return;
  }

  std::string filename = m_filename;
  if (filename.empty()) {
    if (!ui)
      return;
    const char* ext = "json";
    const char* exts = "json";
    switch (m_kind) {
      case Kind::Png: ext = exts = "png"; break;
      case Kind::Svg: ext = exts = "svg"; break;
      case Kind::Mesh: ext = "glb"; exts = "glb,gltf,obj"; break;
      default: break;
    }
    std::string initial = base::replace_extension(document->filename(), ext);
    filename = app::show_file_selector(friendlyName(), initial, exts, FileSelectorType::Save);
    if (filename.empty())
      return;
  }

  try {
    if (m_png) {
      doc::ImageRef img = trisprite::render_frame(sprite, frame, scale);
      trisprite::write_png(img.get(), filename);
    }
    else {
      std::string data;
      if (m_kind == Kind::Svg)
        data = trisprite::export_svg(sprite, frame);
      else if (m_kind == Kind::Mesh) {
        const std::string ext = base::string_to_lower(base::get_file_extension(filename));
        if (ext == "obj")
          data = trisprite::export_obj(sprite, frame);
        else if (ext == "gltf" || ext == "glb")
          data = trisprite::export_gltf(sprite, frame, ext == "glb");
        else
          throw std::runtime_error("Use a .glb, .gltf or .obj file name");
      }
      else
        data = trisprite::export_cells_json(sprite);
      std::ofstream f(filename, std::ios::binary | std::ios::trunc);
      f << data;
      if (!f)
        throw std::runtime_error("Cannot write the file");
    }
  }
  catch (const std::exception& e) {
    if (ui)
      ui::Alert::show("Export Error<<Cannot export \"%s\"<<%s||&OK",
                      base::get_file_name(filename).c_str(), e.what());
    return;
  }
}

// Creates a new square-pixel document that shows the active trixel or
// hexel sprite at a chosen scale, with layers and frames kept. Normal
// exports (GIF, sprite sheet, ...) can then be used on it.
class RenderToPixelSpriteCommand : public Command {
public:
  RenderToPixelSpriteCommand()
    : Command("RenderToPixelSprite", "Render to Pixel Sprite", CmdRecordableFlag) { }
  Command* clone() const override { return new RenderToPixelSpriteCommand(*this); }

protected:
  void onLoadParams(const Params& params) override {
    std::string scale = params.get("scale");
    m_scale = (scale.empty() ? 0: std::atoi(scale.c_str()));
  }
  std::vector<CommandParamInfo> onDescribeParams() const override {
    return { {"scale", "Pixels per cell column. Empty opens the options dialog.", false, ""} };
  }
  bool onEnabled(Context* context) override {
    return context->checkFlags(ContextFlags::ActiveDocumentIsReadable |
                               ContextFlags::HasActiveSprite) &&
      !context->activeDocument()->sprite()->isSquare();
  }
  void onExecute(Context* context) override {
    const Document* document = context->activeDocument();
    const doc::Sprite* sprite = document->sprite();
    int scale = m_scale;
    if (scale <= 0) {
      if (!context->isUIAvailable())
        return;
      scale = ask_render_scale(sprite, "Render to Pixel Sprite",
                               "Creates a new pixel sprite. Layers and frames are kept.");
      if (scale <= 0)
        return;
    }
    std::unique_ptr<doc::Sprite> rendered = trisprite::render_to_pixel_sprite(sprite, scale);
    std::unique_ptr<Document> doc(new Document(rendered.get()));
    rendered.release();
    doc->setFilename(base::get_file_title(document->filename()) + "-x" + std::to_string(scale));
    doc->setContext(context);
    doc.release();
  }

private:
  int m_scale = 0;
};

Command* CommandFactory::createRenderToPixelSpriteCommand()
{
  return new RenderToPixelSpriteCommand;
}

Command* CommandFactory::createExportTrixelPngCommand()
{
  return new ExportTrixelCommand("ExportTrixelPng", "Export Rendered PNG", ExportTrixelCommand::Kind::Png);
}

Command* CommandFactory::createExportTrixelSvgCommand()
{
  return new ExportTrixelCommand("ExportTrixelSvg", "Export SVG", ExportTrixelCommand::Kind::Svg);
}

Command* CommandFactory::createExportTrixelMeshCommand()
{
  return new ExportTrixelCommand("ExportTrixelMesh", "Export Mesh (glTF/OBJ)", ExportTrixelCommand::Kind::Mesh);
}

Command* CommandFactory::createExportTrixelJsonCommand()
{
  return new ExportTrixelCommand("ExportTrixelJson", "Export Cell Data (JSON)", ExportTrixelCommand::Kind::Json);
}

} // namespace app
