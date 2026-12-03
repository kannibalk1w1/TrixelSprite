// TriSprite | Copyright (C) 2026  TriSprite contributors
//
// This program is free software; you can redistribute it and/or modify
// it under the terms of the GNU General Public License version 2 as
// published by the Free Software Foundation.

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "app/document.h"
#include "app/file/file.h"
#include "app/file/file_format.h"
#include "doc/sprite.h"
#include "trisprite/native_format.h"

namespace app {

// Native TriSprite project format (FILE_FORMAT.md). It stores pixel
// and trixel sprites without loss.
class TrixelFormat : public FileFormat {
  const char* onGetName() const override { return "trixel"; }
  const char* onGetExtensions() const override { return "trixel"; }
  int onGetFlags() const override {
    return
      FILE_SUPPORT_LOAD |
      FILE_SUPPORT_SAVE |
      FILE_SUPPORT_RGB |
      FILE_SUPPORT_RGBA |
      FILE_SUPPORT_GRAY |
      FILE_SUPPORT_GRAYA |
      FILE_SUPPORT_INDEXED |
      FILE_SUPPORT_LAYERS |
      FILE_SUPPORT_FRAMES |
      FILE_SUPPORT_PALETTES |
      FILE_SUPPORT_FRAME_TAGS |
      FILE_SUPPORT_BIG_PALETTES |
      FILE_SUPPORT_PALETTE_WITH_ALPHA |
      FILE_SUPPORT_TRIXEL;
  }

  bool onLoad(FileOp* fop) override;
  bool onSave(FileOp* fop) override;
};

static FileFormat::Regular<TrixelFormat> ff{"trixel"};

bool TrixelFormat::onLoad(FileOp* fop)
{
  try {
    std::unique_ptr<doc::Sprite> sprite = trisprite::load_native_file(fop->filename());
    fop->createDocument(sprite.get());
    sprite.release();
    return true;
  }
  catch (const std::exception& e) {
    fop->setError("Error loading .trixel file:\n%s\n", e.what());
    return false;
  }
}

bool TrixelFormat::onSave(FileOp* fop)
{
  try {
    trisprite::save_native_file(fop->document()->sprite(), fop->filename());
    return true;
  }
  catch (const std::exception& e) {
    fop->setError("Error saving .trixel file:\n%s\n", e.what());
    return false;
  }
}

} // namespace app
