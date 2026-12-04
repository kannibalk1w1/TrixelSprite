// TriSprite | Copyright (C) 2026  TriSprite contributors
//
// This program is free software; you can redistribute it and/or modify
// it under the terms of the GNU General Public License version 2 as
// published by the Free Software Foundation.

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "app/cmd/set_lattice_orientation.h"

#include "app/document.h"
#include "doc/document_event.h"
#include "doc/sprite.h"

namespace app {
namespace cmd {

SetLatticeOrientation::SetLatticeOrientation(Sprite* sprite, LatticeOrientation newOrientation)
  : WithSprite(sprite)
  , m_oldOrientation(sprite->latticeOrientation())
  , m_newOrientation(newOrientation)
{
}

void SetLatticeOrientation::onExecute()
{
  sprite()->setLatticeOrientation(m_newOrientation);
  sprite()->incrementVersion();
}

void SetLatticeOrientation::onUndo()
{
  sprite()->setLatticeOrientation(m_oldOrientation);
  sprite()->incrementVersion();
}

// The canvas shape changes: the editors use the size event to update.
void SetLatticeOrientation::onFireNotifications()
{
  Sprite* sprite = this->sprite();
  DocumentEvent ev(sprite->document());
  ev.sprite(sprite);
  sprite->document()->notifyObservers<DocumentEvent&>(&DocumentObserver::onSpriteSizeChanged, ev);
}

} // namespace cmd
} // namespace app
