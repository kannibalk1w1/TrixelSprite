// TriSprite | Copyright (C) 2026  TriSprite contributors
//
// This program is free software; you can redistribute it and/or modify
// it under the terms of the GNU General Public License version 2 as
// published by the Free Software Foundation.

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "app/util/lattice_cels.h"

#include "app/cmd/deselect_mask.h"
#include "app/cmd/set_lattice_orientation.h"
#include "app/context.h"
#include "app/context_access.h"
#include "app/document.h"
#include "app/document_api.h"
#include "app/modules/gui.h"
#include "app/transaction.h"
#include "doc/cel.h"
#include "doc/cels_range.h"
#include "doc/image.h"
#include "doc/layer.h"
#include "doc/mask.h"
#include "doc/primitives.h"
#include "doc/sprite.h"
#include "ui/alert.h"

#include <set>

namespace app {

using namespace doc;

LatticeTransform canvas_lattice_transform(const Sprite* sprite, int angle, int mirror)
{
  return canvas_lattice_transform(sprite->lattice(), sprite->width(), sprite->height(), angle, mirror);
}

LatticeTransform canvas_lattice_transform(const Lattice& shape, int w, int h, int angle, int mirror)
{
  const int steps = ((angle / 60) % 6 + 6) % 6;

  if (mirror == 2 && steps == 0)
    return mirror_top_bottom(canvas_center(shape, w, h, CanvasCenterFor::MirrorTopBottom));

  LatticeTransform t;
  t.rotation = steps;
  t.mirror = (mirror != 0);
  if (mirror == 2)
    t.rotation = (steps + 3) % 6;     // top-bottom = left-right + half turn
  t.center = canvas_center(shape, w, h,
                           mirror == 1 ? CanvasCenterFor::MirrorLeftRight:
                           mirror == 2 ? CanvasCenterFor::MirrorTopBottom:
                                         CanvasCenterFor::Rotation);
  return t;
}

bool transform_lattice_cels(Context* context, const CelList& cels,
                            const LatticeTransform& t, const char* label)
{
  ContextWriter writer(context);
  Document* document = writer.document();
  Sprite* sprite = writer.sprite();
  if (!document || !sprite || sprite->isSquare() ||
      !is_valid_transform(sprite->lattice(), t))
    return false;

  // Unique cel data (linked cels share one).
  std::set<const CelData*> seen;
  CelList unique;
  bool clipsBackground = false;
  for (auto& cel : cels) {
    if (!cel || !seen.insert(cel->data()).second)
      continue;
    unique.push_back(cel);
    if (cel->layer()->isBackground() && !clipsBackground) {
      for (int y=0; y<sprite->height() && !clipsBackground; ++y)
        for (int x=0; x<sprite->width(); ++x)
          if (!sprite->bounds().contains(transform_cell(sprite->lattice(), t, gfx::Point(x, y)))) {
            clipsBackground = true;
            break;
          }
    }
  }
  if (unique.empty())
    return false;

  if (clipsBackground && context->isUIAvailable() &&
      ui::Alert::show("Transform Cells"
                      "<<Some cells of the background layer move outside the canvas"
                      "<<and will be lost. Other layers keep all their cells."
                      "||&Continue||&Cancel") != 1)
    return false;

  Transaction transaction(writer.context(), label);
  DocumentApi api = document->getApi(transaction);

  for (auto& cel : unique) {
    const Image* image = cel->image();
    const bool bg = cel->layer()->isBackground();
    gfx::Point origin;
    ImageRef moved = transform_cells_image(
      image, cel->position(), sprite->lattice(), t,
      bg ? document->bgColor(cel->layer()): image->maskColor(), origin);

    if (bg) {
      // Background cels cover exactly the canvas.
      ImageRef canvas(Image::create(image->pixelFormat(), sprite->width(), sprite->height()));
      canvas->setMaskColor(image->maskColor());
      clear_image(canvas.get(), document->bgColor(cel->layer()));
      copy_image(canvas.get(), moved.get(), origin.x, origin.y);
      api.replaceImage(sprite, cel->imageRef(), canvas);
    }
    else {
      api.replaceImage(sprite, cel->imageRef(), moved);
      api.setCelPosition(sprite, cel, origin.x, origin.y);
    }
  }

  // The selection is not transformed yet; remove it so it does not
  // point at the old cells.
  if (document->isMaskVisible())
    transaction.execute(new cmd::DeselectMask(document));

  transaction.commit();
  document->generateMaskBoundaries();
  update_screen_for_document(document);
  return true;
}

// Image with X and Y swapped.
static ImageRef transposed(const Image* src)
{
  ImageRef dst(Image::create(src->pixelFormat(), src->height(), src->width()));
  dst->setMaskColor(src->maskColor());
  for (int y=0; y<src->height(); ++y)
    for (int x=0; x<src->width(); ++x)
      put_pixel(dst.get(), y, x, get_pixel(src, x, y));
  return dst;
}

// A turn by 90 degrees is a swap of X and Y (which gives the other
// orientation, see TRIXEL_GEOMETRY.md section 9) and then a mirror:
// left-right for clockwise, top-bottom for counter-clockwise.
bool rotate_lattice_sprite_90(Context* context, bool clockwise)
{
  ContextWriter writer(context);
  Document* document = writer.document();
  Sprite* sprite = writer.sprite();
  if (!document || !sprite || sprite->isSquare())
    return false;

  const Lattice lattice(sprite->lattice().shape,
                        sprite->lattice().isVertical() ? LatticeOrientation::Horizontal:
                                                         LatticeOrientation::Vertical);
  const int w = sprite->height(), h = sprite->width();
  const LatticeTransform t = canvas_lattice_transform(lattice, w, h, 0, clockwise ? 1: 2);
  if (!is_valid_transform(lattice, t))
    return false;

  // Cells that leave the canvas (when the canvas is not symmetric).
  bool clipsBackground = false;
  for (int y=0; y<h && !clipsBackground; ++y)
    for (int x=0; x<w; ++x)
      if (!gfx::Rect(0, 0, w, h).contains(transform_cell(lattice, t, gfx::Point(x, y)))) {
        clipsBackground = true;
        break;
      }
  std::set<const CelData*> seen;
  CelList unique;
  bool hasBackground = false;
  for (auto cel : sprite->uniqueCels()) {
    if (seen.insert(cel->data()).second) {
      unique.push_back(cel);
      hasBackground |= cel->layer()->isBackground();
    }
  }
  if (clipsBackground && hasBackground && context->isUIAvailable() &&
      ui::Alert::show("Rotate Canvas"
                      "<<Some cells of the background layer move outside the canvas"
                      "<<and will be lost. Other layers keep all their cells."
                      "||&Continue||&Cancel") != 1)
    return false;

  Transaction transaction(writer.context(), "Rotate Canvas");
  DocumentApi api = document->getApi(transaction);

  if (document->isMaskVisible())
    transaction.execute(new cmd::DeselectMask(document));
  api.setSpriteSize(sprite, w, h);
  transaction.execute(new cmd::SetLatticeOrientation(sprite, lattice.orientation));

  for (auto& cel : unique) {
    const bool bg = cel->layer()->isBackground();
    const Image* image = cel->image();
    ImageRef swapped = transposed(image);
    gfx::Point origin;
    ImageRef moved = transform_cells_image(
      swapped.get(), gfx::Point(cel->position().y, cel->position().x), lattice, t,
      bg ? document->bgColor(cel->layer()): image->maskColor(), origin);

    if (bg) {
      ImageRef canvas(Image::create(image->pixelFormat(), w, h));
      canvas->setMaskColor(image->maskColor());
      clear_image(canvas.get(), document->bgColor(cel->layer()));
      copy_image(canvas.get(), moved.get(), origin.x, origin.y);
      api.replaceImage(sprite, cel->imageRef(), canvas);
    }
    else {
      api.replaceImage(sprite, cel->imageRef(), moved);
      api.setCelPosition(sprite, cel, origin.x, origin.y);
    }
  }

  transaction.commit();
  document->generateMaskBoundaries();
  update_screen_for_document(document);
  return true;
}

} // namespace app
