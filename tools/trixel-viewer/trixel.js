// TriSprite reference decoder for the "trisprite-cells" JSON export.
// Copyright (c) 2026 TriSprite contributors. MIT license.
//
// Independent of LibreSprite/TriSprite: it rebuilds trixel artwork from
// the exported cell data only (see FILE_FORMAT.md §4, TRIXEL_GEOMETRY.md).
// Works in browsers (global `Trixel`) and in Node (`require`).
(function (root) {
  'use strict';

  // ---------------------------------------------------------------- model

  function parseColor(hex) {
    // "#rrggbbaa" -> [r, g, b, a]
    return [1, 3, 5, 7].map(i => parseInt(hex.substr(i, 2), 16));
  }

  // Loads an exported document. Throws on unsupported input.
  function load(json) {
    const doc = typeof json === 'string' ? JSON.parse(json) : json;
    if (doc.format !== 'trisprite-cells')
      throw new Error('Not a trisprite-cells export');
    if (doc.formatVersion > 1)
      throw new Error('Unsupported export version ' + doc.formatVersion);
    const g = doc.geometry;
    if (!(g.cellShape === 'triangle' && (g.lattice === 'rows-v1' || g.lattice === 'columns-v1')) &&
        !(g.cellShape === 'hexagon' && (g.lattice === 'hex-flat-v1' || g.lattice === 'hex-pointy-v1')) &&
        !(g.cellShape === 'square' && g.lattice === 'square'))
      throw new Error('Unsupported geometry ' + g.cellShape + '/' + g.lattice);

    const model = {
      doc,
      shape: g.cellShape,
      // Vertical lattice: the horizontal one with X and Y swapped.
      vertical: g.lattice === 'columns-v1' || g.lattice === 'hex-pointy-v1',
      width: doc.width,
      height: doc.height,
      rowHeight: g.rowHeight,
      frames: doc.frames,
      layers: doc.layers,
      // celData cells as editable maps: key "x,y" -> color value
      celData: doc.celData.map(d => {
        const m = new Map();
        for (const [x, y, c] of d.cells) m.set(x + ',' + y, c);
        return m;
      }),
    };
    if (doc.colorMode === 'indexed') {
      model.palettes = doc.palettes.map(p => ({ frame: p.frame, colors: p.colors.map(parseColor) }));
      model.transparentIndex = doc.transparentIndex;
    } else {
      model.colors = doc.colors.map(parseColor);
    }
    return model;
  }

  function colorOf(model, frame, value) {
    if (model.colors) return model.colors[value];
    // Indexed: the palette that is active at this frame.
    let pal = model.palettes[0];
    for (const p of model.palettes) if (p.frame <= frame) pal = p;
    return pal.colors[value] || [0, 0, 0, 0];
  }

  // ------------------------------------------------------------- geometry

  function isUp(model, x, y) {
    return model.shape === 'triangle' && ((x + y) & 1) === 0;
  }

  // Centre lattice vertex of a hexel (the "centerRule" in the export).
  function hexCenter(model, x, y) {
    if (model.vertical) return [2 * x + (y & 1) + 1, 3 * y + 2];
    return [3 * x + 2, 2 * y + (x & 1) + 1];
  }

  // Lattice vertices of a cell, from the templates in the export.
  function cellVertices(model, x, y) {
    const v = model.doc.geometry.vertices;
    if (model.shape === 'hexagon') {
      const [ci, cj] = hexCenter(model, x, y);
      return v.hexagon.map(([i, j]) => [ci + i, cj + j]);
    }
    const t = model.shape === 'square' ? v.square :
              model.vertical ? (isUp(model, x, y) ? v.left : v.right) :
              (isUp(model, x, y) ? v.up : v.down);
    return t.map(([i, j]) => [x + i, y + j]);
  }

  // Trixel triangles that make up a cell, as lattice vertex triples.
  function cellTriangles(model, x, y) {
    if (model.shape === 'hexagon') {
      const [ci, cj] = hexCenter(model, x, y);
      // Clockwise on screen. Vertical: left/right pointing trixels.
      const UP = model.vertical ? [[1, 0], [1, 2], [0, 1]] : [[1, 0], [2, 1], [0, 1]];
      const DOWN = model.vertical ? [[1, 1], [0, 2], [0, 0]] : [[0, 0], [2, 0], [1, 1]];
      return model.doc.geometry.trixels.hexagon.map(([dx, dy]) => {
        const tx = ci + dx, ty = cj + dy;
        const t = ((tx + ty) & 1) === 0 ? UP : DOWN;
        return t.map(([i, j]) => [tx + i, ty + j]);
      });
    }
    const v = cellVertices(model, x, y);
    return v.length === 4 ? [[v[0], v[1], v[2]], [v[0], v[2], v[3]]] : [v];
  }

  function vertexToWorld(model, i, j) {
    if (model.vertical) return [i * model.rowHeight, j];
    return [i, j * model.rowHeight];
  }

  function neighbors(model, x, y) {
    const n = model.doc.geometry.neighbors;
    const t = model.shape === 'square' ? n.square :
              model.shape === 'hexagon' ?
                (model.vertical ? ((y & 1) ? n.oddRow : n.evenRow) : ((x & 1) ? n.oddColumn : n.evenColumn)) :
              model.vertical ? (isUp(model, x, y) ? n.left : n.right) :
              (isUp(model, x, y) ? n.up : n.down);
    return t.map(([dx, dy]) => [x + dx, y + dy]);
  }

  // Cell under a world point (same rule as the editor and the C++ renderer).
  function cellAt(model, wx, wy) {
    if (model.shape === 'square') return [Math.floor(wx), Math.floor(wy)];
    if (model.vertical) {
      const t = trixelAt(model.rowHeight, wy, wx);
      const c = model.shape === 'hexagon' ? hexOfTrixel(t[0], t[1]) : t;
      return [c[1], c[0]];
    }
    const t = trixelAt(model.rowHeight, wx, wy);
    return model.shape === 'hexagon' ? hexOfTrixel(t[0], t[1]) : t;
  }

  function trixelAt(rowHeight, wx, wy) {
    const rowf = wy / rowHeight;
    const row = Math.floor(rowf);
    const fy = rowf - row;
    const k = Math.floor(wx);
    const fx = wx - k;
    const up = ((k + row) & 1) === 0;
    const inK = up ? (fx + fy >= 1) : (fx >= fy);
    return [inK ? k : k - 1, row];
  }

  // The hexel that contains a trixel: exactly one trixel vertex is a
  // hexel centre (3q+2, 2r+(q&1)+1).
  function hexOfTrixel(x, y) {
    const v = ((x + y) & 1) === 0 ? [[x + 1, y], [x + 2, y + 1], [x, y + 1]]
                                  : [[x, y], [x + 2, y], [x + 1, y + 1]];
    for (const [i, j] of v) {
      if ((((i - 2) % 3) + 3) % 3 !== 0) continue;
      const q = Math.floor((i - 2) / 3);
      const rr = j - 1 - (q & 1);
      if ((rr & 1) === 0) return [q, rr / 2];
    }
    throw new Error('no hexel for trixel ' + x + ',' + y);
  }

  function canvasSize(model, scale) {
    if (model.vertical) {
      const [h, w] = canvasSize(Object.assign({}, model, { vertical: false,
                                width: model.height, height: model.width }), scale);
      return [w, h];
    }
    if (model.shape === 'square')
      return [model.width * scale, model.height * scale];
    if (model.shape === 'hexagon')
      return [Math.floor((3 * model.width + 1) * scale),
              Math.floor(((2 * model.height + (model.width > 1 ? 1 : 0)) * model.rowHeight) * scale)];
    return [(model.width + 1) * scale, Math.floor(model.height * (scale * model.rowHeight))];
  }

  // ----------------------------------------------------------- compositing
  // Integer formulas ported from LibreSprite doc/blend_funcs.cpp so the
  // result matches the editor exactly.

  function mulUn8(a, b) {
    const t = a * b + 0x80;
    return ((t >> 8) + t) >> 8;
  }

  function blendNormal(dst, src, opacity) {
    if (dst[3] === 0) return [src[0], src[1], src[2], mulUn8(src[3], opacity)];
    if (src[3] === 0) return dst;
    const Sa = mulUn8(src[3], opacity);
    const Ra = dst[3] + Sa - mulUn8(dst[3], Sa);
    const ch = k => dst[k] + Math.trunc((src[k] - dst[k]) * Sa / Ra);
    return [ch(0), ch(1), ch(2), Ra];
  }

  // Layer blend modes, the same integer and double formulas as LibreSprite
  // (doc/blend_funcs.cpp), including its quirks.
  function hardLight(b, s) {
    if (s < 128) return mulUn8(b, s << 1);
    const s2 = (s << 1) - 255;
    return b + s2 - mulUn8(b, s2);
  }

  const CHANNEL = {
    multiply: (b, s) => mulUn8(b, s),
    screen: (b, s) => b + s - mulUn8(b, s),
    overlay: (b, s) => hardLight(s, b),
    darken: (b, s) => Math.min(b, s),
    lighten: (b, s) => Math.max(b, s),
    color_dodge: (b, s) => {
      if (b === 0) return 0;
      const t = 255 - s;
      return b >= t ? 255 : Math.floor((b * 255 + Math.floor(t / 2)) / t);
    },
    color_burn: (b, s) => {
      if (b === 255) return 255;
      const t = 255 - b;
      return t >= s ? 0 : 255 - Math.floor((t * 255 + Math.floor(s / 2)) / s);
    },
    hard_light: hardLight,
    soft_light: (b, s) => {   // the same formula on both sides of 0.5
      const fb = b / 255, fs = s / 255;
      return Math.trunc((fb - (1 - 2 * fs) * fb * (1 - fb)) * 255 + 0.5);
    },
    difference: (b, s) => Math.abs(b - s),
    exclusion: (b, s) => b + s - 2 * mulUn8(b, s),
  };

  const lum = c => 0.3 * c[0] + 0.59 * c[1] + 0.11 * c[2];
  const sat = c => Math.max(c[0], c[1], c[2]) - Math.min(c[0], c[1], c[2]);

  function setLum(c, l) {
    const d = l - lum(c);
    c[0] += d; c[1] += d; c[2] += d;
    const L = lum(c), n = Math.min(c[0], c[1], c[2]), x = Math.max(c[0], c[1], c[2]);
    if (n < 0) for (let k = 0; k < 3; ++k) c[k] = L + (((c[k] - L) * L) / (L - n));
    if (x > 1) for (let k = 0; k < 3; ++k) c[k] = L + (((c[k] - L) * (1 - L)) / (x - L));
  }

  // MIN/MID/MAX in LibreSprite select variables: keep its tie rules.
  function setSat(c, s) {
    const gbMin = c[1] < c[2] ? 1 : 2, mn = c[0] < c[gbMin] ? 0 : gbMin;
    const gbMax = c[1] > c[2] ? 1 : 2, mx = c[0] > c[gbMax] ? 0 : gbMax;
    const md = c[0] > c[1] ? (c[1] > c[2] ? 1 : (c[0] > c[2] ? 2 : 0))
                           : (c[1] > c[2] ? (c[2] > c[0] ? 2 : 0) : 1);
    if (c[mx] > c[mn]) {
      c[md] = ((c[md] - c[mn]) * s) / (c[mx] - c[mn]);
      c[mx] = s;
    } else {
      c[md] = 0; c[mx] = 0;
    }
    c[mn] = 0;
  }

  function blendSource(mode, dst, src) {
    if (CHANNEL[mode])
      return [0, 1, 2].map(k => CHANNEL[mode](dst[k], src[k]) & 0xff);
    const back = dst.slice(0, 3).map(v => v / 255), s = src.slice(0, 3).map(v => v / 255);
    let c;
    if (mode === 'hsl_hue') { c = s; setSat(c, sat(back)); setLum(c, lum(back)); }
    else if (mode === 'hsl_saturation') { const l = lum(back); c = back; setSat(c, sat(s)); setLum(c, l); }
    else if (mode === 'hsl_color') { c = s; setLum(c, lum(back)); }
    else { c = back; setLum(c, lum(s)); }
    return c.map(v => Math.trunc(255 * v) & 0xff);
  }

  const BLENDERS = { normal: blendNormal };
  for (const mode of ['multiply', 'screen', 'overlay', 'darken', 'lighten', 'color_dodge',
                      'color_burn', 'hard_light', 'soft_light', 'difference', 'exclusion',
                      'hsl_hue', 'hsl_saturation', 'hsl_color', 'hsl_luminosity'])
    BLENDERS[mode] = (dst, src, opacity) =>
      blendNormal(dst, [...blendSource(mode, dst, src), src[3]], opacity);

  function layerVisible(model, index) {
    for (let i = index; i >= 0; i = model.layers[i].parent)
      if (!model.layers[i].visible) return false;
    return true;
  }

  // Composites all visible layers of a frame. Returns a Map "x,y" -> rgba
  // with one color per cell (cells with alpha 0 are left out).
  function compose(model, frame) {
    const out = new Map();
    const f = model.frames[frame];
    for (let li = 0; li < model.layers.length; ++li) {
      const layer = model.layers[li];
      if (layer.type !== 'image' || !layerVisible(model, li)) continue;
      const blend = BLENDERS[layer.blendMode];
      if (!blend) throw new Error('Blend mode not supported by the reference decoder: ' + layer.blendMode);
      for (const cel of f.cels) {
        if (cel.layer !== li) continue;
        const opacity = mulUn8(cel.opacity, layer.opacity);
        for (const [key, value] of model.celData[cel.data]) {
          const [x, y] = key.split(',').map(Number);
          if (x < 0 || y < 0 || x >= model.width || y >= model.height) continue;
          const dst = out.get(key) || [0, 0, 0, 0];
          out.set(key, blend(dst, colorOf(model, frame, value), opacity));
        }
      }
    }
    for (const [k, c] of out) if (c[3] === 0) out.delete(k);
    return out;
  }

  // ------------------------------------------------------------- outputs

  // Raster image (RGBA bytes) at "scale" pixels per cell column. Each pixel
  // gets the cell under its center: crisp edges, no seams.
  function rasterize(model, frame, scale, composed) {
    composed = composed || compose(model, frame);
    const [w, h] = canvasSize(model, scale);
    const data = new Uint8ClampedArray(w * h * 4);
    for (let py = 0; py < h; ++py) {
      for (let px = 0; px < w; ++px) {
        const [x, y] = cellAt(model, (px + 0.5) / scale, (py + 0.5) / scale);
        const c = composed.get(x + ',' + y);
        if (c) data.set(c, (py * w + px) * 4);
      }
    }
    return { width: w, height: h, data };
  }

  // Triangle mesh built directly from the cells (no rasterisation).
  //   shared=false: 3 vertices per trixel with vertex colors, so each
  //                 trixel can move on its own (dynamic geometry).
  //   shared=true:  lattice vertices are shared; colors are per face.
  // cellOfFace[i] gives the cell [x, y] of face i (addressable trixels).
  function buildMesh(model, frame, options) {
    const shared = options && options.shared;
    const composed = compose(model, frame);
    const positions = [], colors = [], indices = [], cellOfFace = [], faceColors = [];
    const vertexIndex = new Map();
    for (const [key, c] of composed) {
      const [x, y] = key.split(',').map(Number);
      // Squares become two triangles, hexels their six trixels.
      for (const tri of cellTriangles(model, x, y)) {
        for (const [i, j] of tri) {
          if (shared) {
            const vk = i + ',' + j;
            if (!vertexIndex.has(vk)) {
              vertexIndex.set(vk, positions.length / 2);
              positions.push(...vertexToWorld(model, i, j));
            }
            indices.push(vertexIndex.get(vk));
          } else {
            indices.push(positions.length / 2);
            positions.push(...vertexToWorld(model, i, j));
            colors.push(c[0] / 255, c[1] / 255, c[2] / 255, c[3] / 255);
          }
        }
        cellOfFace.push([x, y]);
        faceColors.push(c);
      }
    }
    return { positions, colors, indices, cellOfFace, faceColors };
  }

  // Wavefront OBJ with vertex colors (Blender, MeshLab, Godot importers).
  function meshToObj(mesh) {
    const lines = ['# TriSprite trixel mesh (unshared vertices, vertex colors)'];
    for (let v = 0; v < mesh.positions.length / 2; ++v) {
      const c = mesh.faceColors[Math.floor(v / 3)];
      lines.push('v ' + mesh.positions[v * 2] + ' ' + (-mesh.positions[v * 2 + 1]) + ' 0 ' +
                 (c[0] / 255).toFixed(6) + ' ' + (c[1] / 255).toFixed(6) + ' ' + (c[2] / 255).toFixed(6));
    }
    // Y is flipped for a Y-up world, so reverse the winding to keep faces front-facing.
    for (let f = 0; f < mesh.indices.length; f += 3)
      lines.push('f ' + (mesh.indices[f] + 1) + ' ' + (mesh.indices[f + 2] + 1) + ' ' + (mesh.indices[f + 1] + 1));
    return lines.join('\n') + '\n';
  }

  // Changes one trixel in the cel data of a layer and frame. value is a
  // color table / palette index; null makes the cell transparent.
  function setCell(model, frame, layer, x, y, value) {
    const cel = model.frames[frame].cels.find(c => c.layer === layer);
    if (!cel) throw new Error('No cel on layer ' + layer + ' in frame ' + frame);
    const m = model.celData[cel.data];
    if (value === null) m.delete(x + ',' + y);
    else m.set(x + ',' + y, value);
  }

  const api = {
    load, isUp, cellVertices, cellTriangles, vertexToWorld, neighbors, cellAt, canvasSize,
    compose, rasterize, buildMesh, meshToObj, setCell, colorOf, mulUn8,
  };
  if (typeof module === 'object' && module.exports) module.exports = api;
  else root.Trixel = api;
})(typeof self !== 'undefined' ? self : this);
