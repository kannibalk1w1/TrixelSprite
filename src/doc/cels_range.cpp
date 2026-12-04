// Aseprite Document Library
// Copyright (c) 2001-2015 David Capello
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "doc/cels_range.h"

#include "doc/cel.h"
#include "doc/layer.h"
#include "doc/sprite.h"

namespace doc {

// Next layer in tree order. Unlike Layer::getNext(), it also goes into
// folders, so cels of layers in folders are included.
static Layer* next_layer(Layer* layer)
{
  if (layer->isFolder()) {
    auto folder = static_cast<LayerFolder*>(layer);
    if (folder->getLayerBegin() != folder->getLayerEnd())
      return *folder->getLayerBegin();
  }
  for (; layer; layer = layer->parent()) {
    if (Layer* next = layer->getNext())
      return next;
  }
  return nullptr;
}

CelsRange::CelsRange(const Sprite* sprite,
  frame_t first, frame_t last, Flags flags)
  : m_begin(sprite, first, last, flags)
  , m_end()
{
}

CelsRange::iterator::iterator()
  : m_cel(nullptr)
{
}

CelsRange::iterator::iterator(const Sprite* sprite, frame_t first, frame_t last, CelsRange::Flags flags)
  : m_cel(nullptr)
  , m_first(first)
  , m_last(last)
  , m_flags(flags)
{
  // Get first cel
  Layer* layer = sprite->layer(sprite->firstLayer());
  while (layer && !m_cel) {
    for (frame_t f=first; f<=last; ++f) {
      m_cel = layer->cel(f);
      if (m_cel)
        break;
      m_cel = nullptr;
    }
    layer = next_layer(layer);
  }
  if (m_cel && flags == CelsRange::UNIQUE)
    m_visited.insert(m_cel->data()->id());
}

CelsRange::iterator& CelsRange::iterator::operator++()
{
  if (!m_cel)
    return *this;

  // Get next cel
  Layer* layer = m_cel->layer();
  frame_t first = m_cel->frame()+1;
  m_cel = nullptr;

  while (layer && !m_cel) {
    for (frame_t f=first; f<=m_last; ++f) {
      m_cel = layer->cel(f);
      if (m_cel) {
        if (m_flags == CelsRange::UNIQUE) {
          if (m_visited.find(m_cel->data()->id()) == m_visited.end()) {
            m_visited.insert(m_cel->data()->id());
            break;
          }
          else
            m_cel = nullptr;
        }
        else
          break;
      }
    }
    layer = next_layer(layer);
    first = m_first;
  }
  return *this;
}

} // namespace doc
