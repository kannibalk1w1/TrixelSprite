# TriSprite — native trixel art editor (LibreSprite fork)

[![TriSprite](https://github.com/kannibalk1w1/TrixelSprite/actions/workflows/trisprite.yml/badge.svg)](https://github.com/kannibalk1w1/TrixelSprite/actions/workflows/trisprite.yml)

TriSprite is a fork of [LibreSprite](https://github.com/LibreSprite/LibreSprite)
that adds **native triangular pixel (trixel) and hexagon (hexel) editing**. A
trixel sprite stores one colour per equilateral triangle; a hexel sprite
stores one colour per hexagon (exactly 6 trixels). Cells are
addressed by integer coordinates and are never baked into a square-pixel
bitmap.
Conventional pixel sprites keep working as in LibreSprite.

![Trixel canvas with grid](docs/trisprite/m1-trixel-canvas.png)

**Status: 0.1 development version (milestones M0–M5 done, M6 release work
in progress).** You can:
- create pixel, trixel or hexel sprites (*File › New › Sprite Type*), with a
  horizontal or vertical lattice (*Orientation*: vertical trixels point
  left/right and have straight left and right canvas edges; vertical
  hexels are pointy-top);
- draw with edge-connected strokes, lattice brushes, flood fill, selections,
  symmetry (mirror, 3× and 6× rotation), and flip/rotate by 60° steps
  (a 90° canvas rotation switches between horizontal and vertical);
- save and reopen losslessly as `.trixel`;
- export rendered PNGs at any scale, sprite sheets, engine-independent cell
  JSON, SVG, and meshes as glTF/GLB or OBJ (*File › Export …*).

Tools for pipelines:
- `trisprite-cli` (export, render, inspect);
- `godot/addons/trisprite/`: a Godot 4 importer for `.trixel` files
  (dynamic 2D, mesh 2D/3D and raster backends), see its
  [README](godot/addons/trisprite/README.md);
- `tools/trixel-viewer/` (a standalone reference decoder and viewer with a
  mesh/OBJ export);
- `examples/` (example artwork: a trixel character, a landscape, a hexel
  map and a vertical-lattice icon) and `tests/fixtures/` (test files).

![Examples](examples/slime.png) ![Examples](examples/gem.png)

## Download and install

Packages are built by CI for every push (Actions › TriSprite › artifacts)
and attached to a draft release for every `v*` tag:

| Package | Use |
|---------|-----|
| `TriSprite-<version>-linux-x86_64.AppImage` | One file. `chmod +x` and run. |
| `TriSprite-<version>-linux-x86_64.tar.gz` | The same app as a folder: run `TriSprite/AppRun` (or `TriSprite/bin/trisprite-cli`). |
| `TriSprite-<version>-windows-x86_64.zip` | Portable: unzip and run `trisprite.exe`. |
| `TriSprite-<version>-windows-x86_64-installer.exe` | Windows installer (tags only); opens `.trixel` files. |
| `trisprite-godot-addon-<version>.zip` | Godot 4 addon: unzip into your project (it contains `addons/trisprite/`), then enable it in *Project Settings › Plugins*. |

Settings are kept apart from LibreSprite: `~/.config/trisprite/`
(Linux), `%AppData%\TriSprite` (Windows). To build from source, see
[BUILDING.md](BUILDING.md).

| Document | Contents |
|----------|----------|
| [ROADMAP.md](ROADMAP.md) | Milestones and status |
| [ARCHITECTURE.md](ARCHITECTURE.md) | LibreSprite investigation and design decisions |
| [TRIXEL_GEOMETRY.md](TRIXEL_GEOMETRY.md) | Coordinate system specification |
| [FILE_FORMAT.md](FILE_FORMAT.md) | `.trixel`, JSON and export formats |
| [BUILDING.md](BUILDING.md) | Verified build instructions, CI and packaging |
| [KNOWN_ISSUES.md](KNOWN_ISSUES.md) | Current limitations |
| [DEVELOPMENT_LOG.md](DEVELOPMENT_LOG.md) | What was done and verified |
| [tools/trixel-viewer/README.md](tools/trixel-viewer/README.md) | Reference decoder, viewer and cross-check |

TriSprite is distributed under the same terms as LibreSprite (GPL-2.0, see
[LICENSE.txt](LICENSE.txt)). All upstream copyright notices are kept. The
Godot addon and the `src/trisprite` library are MIT licensed. The original
LibreSprite README follows; its build badges and download links are for
LibreSprite, not TriSprite.

---

# LibreSprite [![Liberapay](https://i.imgur.com/UOLKpPA.png "Support our work")](https://liberapay.com/LibreSprite/)
[![Linux](https://github.com/LibreSprite/LibreSprite/actions/workflows/cmakeLinux.yml/badge.svg)](https://github.com/LibreSprite/LibreSprite/actions/workflows/cmakeLinux.yml) [![Windows x64](https://github.com/LibreSprite/LibreSprite/actions/workflows/cmakeWin64.yml/badge.svg?branch=master)](https://github.com/LibreSprite/LibreSprite/actions/workflows/cmakeWin64.yml) [![MacOS](https://github.com/LibreSprite/LibreSprite/actions/workflows/cmakeMacOs.yml/badge.svg)](https://github.com/LibreSprite/LibreSprite/actions/workflows/cmakeMacOs.yml) [![Android](https://github.com/LibreSprite/LibreSprite/actions/workflows/cmakeAndroid.yml/badge.svg)](https://github.com/LibreSprite/LibreSprite/actions/workflows/cmakeAndroid.yml)

## Introduction
LibreSprite is a free and open source program for creating and animating your sprites.
* Real-time animation previews.
* Onion skinning.
* Multiple sprites can be edited at once.
* Ready to use palettes, or make your own.
* Sprites are composed of both layers & frames.
* Tiled drawing mode, useful to draw patterns and textures.
* Pixel precise tools like filled contour, polygon, shading mode, etc.
* Several file types supported for your sprites and animations.

## Download
Get the [latest release](https://github.com/LibreSprite/LibreSprite/releases/latest) for Linux, MacOS, Windows or Android.

## History
LibreSprite originated as a fork of [Aseprite](https://www.aseprite.org), developed by [David Capello](https://github.com/dacap). Aseprite used to be distributed under the GNU General Public License version 2, but was moved to a proprietary license on [August 26th, 2016](https://github.com/aseprite/aseprite/commit/5ecc356a41c8e29977f8608d8826489d24f5fa6c).

This fork was made on the [last commit](https://github.com/aseprite/aseprite/commit/03be4aa23db465219962f4c62410f628e7392545) covered by the GPL version 2 license, and is now developed independently of Aseprite.

## Contributing
As LibreSprite has a newly budding community, we need help building the infrastructure of our development, support, and news networks. If you would like to help, please make yourself known at our [Discord](https://discord.gg/95gbyU5) or [Matrix](https://matrix.to/#/%23libresprite:matrix.org), and checkout our guide on [contributing](CONTRIBUTING.md).

## Compiling
Don't worry, it isn't as hard as you might think! Just follow the instructions [here](INSTALL.md).

## Theming
Don't like the default look of LibreSprite? Don't panic, you can download from the LibreSprite [resources](https://libresprite.github.io/#!/resources) repo. 

## License
This program is distributed under the [GNU General Public License Version 2](LICENSE.txt).

## Credits
An ***enormous*** thank you to the original developers of [Aseprite](https://www.aseprite.org), without them and their original licensing this project wouldn’t exist. Additional shout-outs are given in the [list of contributors](CONTRIBUTORS.md). If you have submitted work to LibreSprite and would like to have your name on the list, please create a pull request or get in touch and we’ll make it happen.
