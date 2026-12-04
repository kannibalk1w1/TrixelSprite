// TriSprite | Copyright (C) 2026  TriSprite contributors
//
// This program is free software; you can redistribute it and/or modify
// it under the terms of the GNU General Public License version 2 as
// published by the Free Software Foundation.

#pragma once

#include "app/cmd.h"
#include "app/cmd/with_sprite.h"
#include "doc/trixel_geometry.h"

namespace app {
namespace cmd {
  using namespace doc;

  class SetLatticeOrientation : public Cmd
                              , public WithSprite {
  public:
    SetLatticeOrientation(Sprite* sprite, LatticeOrientation newOrientation);

  protected:
    void onExecute() override;
    void onUndo() override;
    void onFireNotifications() override;
    size_t onMemSize() const override {
      return sizeof(*this);
    }

  private:
    LatticeOrientation m_oldOrientation;
    LatticeOrientation m_newOrientation;
  };

} // namespace cmd
} // namespace app
