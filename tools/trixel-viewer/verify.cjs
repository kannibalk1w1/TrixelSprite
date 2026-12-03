#!/usr/bin/env node
// Cross-checks the reference decoder (trixel.js) against the C++ exports.
// Usage: node verify.cjs <fixtures-dir>
// Uses only Node built-ins. Exit code 0 when every check passes.
'use strict';

const fs = require('fs');
const path = require('path');
const zlib = require('zlib');
const T = require('./trixel.js');

const dir = process.argv[2] || path.join(__dirname, '../../tests/fixtures');
let failures = 0, checks = 0;
function check(cond, msg) {
  ++checks;
  if (!cond) { ++failures; console.error('FAIL: ' + msg); }
}

// Minimal decoder for 8-bit RGBA, non-interlaced PNGs (what TriSprite writes).
function readPng(file) {
  const buf = fs.readFileSync(file);
  let pos = 8, width, height, idat = [];
  while (pos < buf.length) {
    const len = buf.readUInt32BE(pos);
    const type = buf.toString('ascii', pos + 4, pos + 8);
    const body = buf.subarray(pos + 8, pos + 8 + len);
    if (type === 'IHDR') {
      width = body.readUInt32BE(0); height = body.readUInt32BE(4);
      if (body[8] !== 8 || body[9] !== 6 || body[12] !== 0) throw new Error('Unsupported PNG ' + file);
    } else if (type === 'IDAT') idat.push(body);
    pos += 12 + len;
  }
  const raw = zlib.inflateSync(Buffer.concat(idat));
  const stride = width * 4, out = new Uint8Array(width * height * 4);
  for (let y = 0; y < height; ++y) {
    const filter = raw[y * (stride + 1)];
    for (let x = 0; x < stride; ++x) {
      const v = raw[y * (stride + 1) + 1 + x];
      const a = x >= 4 ? out[y * stride + x - 4] : 0;
      const b = y > 0 ? out[(y - 1) * stride + x] : 0;
      const c = (x >= 4 && y > 0) ? out[(y - 1) * stride + x - 4] : 0;
      let p;
      switch (filter) {
        case 0: p = 0; break;
        case 1: p = a; break;
        case 2: p = b; break;
        case 3: p = (a + b) >> 1; break;
        case 4: { const q = a + b - c, pa = Math.abs(q - a), pb = Math.abs(q - b), pc = Math.abs(q - c);
                  p = (pa <= pb && pa <= pc) ? a : (pb <= pc ? b : c); break; }
        default: throw new Error('Bad PNG filter');
      }
      out[y * stride + x] = (v + p) & 0xff;
    }
  }
  return { width, height, data: out };
}

function samePixels(a, b) {
  if (a.width !== b.width || a.height !== b.height) return 'size ' + a.width + 'x' + a.height + ' vs ' + b.width + 'x' + b.height;
  for (let i = 0; i < a.data.length; i += 4) {
    const ta = a.data[i + 3] === 0, tb = b.data[i + 3] === 0;
    if (ta && tb) continue; // fully transparent: color does not matter
    for (let k = 0; k < 4; ++k)
      if (a.data[i + k] !== b.data[i + k])
        return 'pixel ' + ((i / 4) % a.width) + ',' + Math.floor(i / 4 / a.width);
  }
  return null;
}

const files = fs.readdirSync(dir).filter(f => f.endsWith('.json')).sort();
check(files.length >= 12, 'expected at least 10 fixtures in ' + dir);

for (const f of files) {
  const name = f.replace(/\.json$/, '');
  const model = T.load(fs.readFileSync(path.join(dir, f), 'utf8'));

  // 1. Same image as the C++ renderer (fixture PNGs use scale 16).
  const png = readPng(path.join(dir, name + '.png'));
  const js = T.rasterize(model, 0, 16);
  const diff = samePixels(js, png);
  check(!diff, name + ': JS raster differs from C++ PNG: ' + diff);

  // 2. Resolution independence: every scale shows the same cells.
  const composed = T.compose(model, 0);
  for (const scale of [1, 3, 8, 50]) {
    const img = T.rasterize(model, 0, scale, composed);
    const [w, h] = T.canvasSize(model, scale);
    check(img.width === w && img.height === h, name + ': size at scale ' + scale);
    if (scale >= 3) {
      for (const [key, c] of composed) {
        const [x, y] = key.split(',').map(Number);
        const vs = T.cellVertices(model, x, y).map(([i, j]) => T.vertexToWorld(model, i, j));
        const cx = vs.reduce((s, v) => s + v[0], 0) / vs.length;
        const cy = vs.reduce((s, v) => s + v[1], 0) / vs.length;
        const px = Math.floor(cx * scale), py = Math.floor(cy * scale);
        const o = (py * img.width + px) * 4;
        check(img.data[o] === c[0] && img.data[o + 1] === c[1] && img.data[o + 2] === c[2] && img.data[o + 3] === c[3],
              name + ': centroid color of ' + key + ' at scale ' + scale);
      }
    }
  }

  // 3. Geometry built straight from cell data.
  const mesh = T.buildMesh(model, 0);
  const perCell = { square: 2, triangle: 1, hexagon: 6 }[model.shape];
  check(mesh.indices.length / 3 === composed.size * perCell, name + ': one face per trixel');
  const edge = model.doc.geometry.edgeLength;
  for (let fi = 0; fi < mesh.indices.length; fi += 3) {
    const p = k => [mesh.positions[mesh.indices[fi + k] * 2], mesh.positions[mesh.indices[fi + k] * 2 + 1]];
    const [a, b, c] = [p(0), p(1), p(2)];
    const area = Math.abs((b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1])) / 2;
    const expected = model.shape === 'square' ? 0.5 : edge * edge * Math.sqrt(3) / 4;
    check(Math.abs(area - expected) < 1e-9, name + ': face area');
    // The face contains the centroid of its cell (it is that trixel).
    const [x, y] = mesh.cellOfFace[fi / 3];
    const cen = [(a[0] + b[0] + c[0]) / 3, (a[1] + b[1] + c[1]) / 3];
    const hit = T.cellAt(model, cen[0], cen[1]);
    check(hit[0] === x && hit[1] === y, name + ': face ' + fi / 3 + ' maps to its cell');
  }
  // The mesh, drawn on its own with a point-in-triangle test (no cellAt),
  // gives the same picture as the C++ renderer.
  {
    const scale = 16;
    const [w, h] = T.canvasSize(model, scale);
    const img = { width: w, height: h, data: new Uint8Array(w * h * 4) };
    for (let fi = 0; fi < mesh.indices.length; fi += 3) {
      const p = k => [mesh.positions[mesh.indices[fi + k] * 2] * scale, mesh.positions[mesh.indices[fi + k] * 2 + 1] * scale];
      const [a, b, c] = [p(0), p(1), p(2)];
      const side = (u, v, q) => (v[0] - u[0]) * (q[1] - u[1]) - (v[1] - u[1]) * (q[0] - u[0]);
      const x0 = Math.max(0, Math.floor(Math.min(a[0], b[0], c[0]))), x1 = Math.min(w - 1, Math.ceil(Math.max(a[0], b[0], c[0])));
      const y0 = Math.max(0, Math.floor(Math.min(a[1], b[1], c[1]))), y1 = Math.min(h - 1, Math.ceil(Math.max(a[1], b[1], c[1])));
      for (let py = y0; py <= y1; ++py)
        for (let px = x0; px <= x1; ++px) {
          const q = [px + 0.5, py + 0.5];
          const s1 = side(a, b, q), s2 = side(b, c, q), s3 = side(c, a, q);
          if ((s1 >= 0 && s2 >= 0 && s3 >= 0) || (s1 <= 0 && s2 <= 0 && s3 <= 0))
            img.data.set(mesh.faceColors[fi / 3], (py * w + px) * 4);
        }
    }
    const meshDiff = samePixels(img, png);
    check(!meshDiff, name + ': mesh drawn alone differs from C++ PNG: ' + meshDiff);
  }

  const sharedMesh = T.buildMesh(model, 0, { shared: true });
  check(sharedMesh.indices.length === mesh.indices.length, name + ': shared mesh face count');
  check(sharedMesh.positions.length <= mesh.positions.length, name + ': shared mesh has fewer vertices');

  // 4. Edge neighbours share exactly two vertices.
  for (const key of composed.keys()) {
    const [x, y] = key.split(',').map(Number);
    const mine = new Set(T.cellVertices(model, x, y).map(v => v.join(',')));
    for (const [nx, ny] of T.neighbors(model, x, y)) {
      const shared = T.cellVertices(model, nx, ny).filter(v => mine.has(v.join(','))).length;
      check(shared === 2, name + ': neighbour edge ' + key);
    }
  }
}

// 5. Individually addressable trixels: changing one cell changes only its pixels.
{
  const model = T.load(fs.readFileSync(path.join(dir, 'hexagon.json'), 'utf8'));
  const before = T.rasterize(model, 0, 10);
  const [x, y] = [2, 1];
  T.setCell(model, 0, 0, x, y, null);   // remove one trixel of the hexagon
  const after = T.rasterize(model, 0, 10);
  let changed = 0, outside = 0;
  for (let py = 0; py < before.height; ++py)
    for (let px = 0; px < before.width; ++px) {
      const o = (py * before.width + px) * 4;
      if (before.data[o + 3] !== after.data[o + 3]) {
        ++changed;
        const c = T.cellAt(model, (px + 0.5) / 10, (py + 0.5) / 10);
        if (c[0] !== x || c[1] !== y) ++outside;
      }
    }
  check(changed > 0 && outside === 0, 'setCell changes exactly one trixel (changed ' + changed + ', outside ' + outside + ')');
  check(T.buildMesh(model, 0).indices.length / 3 === 5, 'mesh has 5 faces after removing one trixel');
}

console.log((failures ? 'FAILED ' : 'OK ') + (checks - failures) + '/' + checks + ' checks, ' + files.length + ' fixtures');
process.exit(failures ? 1 : 0);
