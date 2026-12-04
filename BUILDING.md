# Building TriSprite

TriSprite builds exactly like LibreSprite (see also `INSTALL.md`, upstream's
guide). This file records the build that was **verified** for this fork, and
the workarounds it needed.

## Verified environment (2026-12-03)

- CachyOS (Arch-based) Linux, x86_64, kernel 7.3
- GCC 16.2.1, CMake 4.5.0, Ninja
- System packages present: SDL2 (sdl2-compat 2.32), freetype2, libpng, zlib,
  libcurl, libjpeg-turbo, pixman, libwebp, giflib, gtest 1.18, libarchive
- **Missing:** `sdl2_image` and `tinyxml2`. No root access was available,
  so both were built into a local prefix, as shown below.

## Get the source

```sh
git clone <this repository> TriSprite
cd TriSprite
git submodule update --init --recursive
```

## Dependencies

Install the packages listed in `INSTALL.md` for your distribution. On Arch
and CachyOS:

```sh
sudo pacman -S cmake ninja gcc sdl2 sdl2_image freetype2 libpng zlib \
  libjpeg-turbo pixman libwebp giflib gtest libarchive tinyxml2
```

### Workaround: no root access (what was used here)

```sh
mkdir -p build/_deps && cd build/_deps
# SDL2_image 2.8
git clone --depth 1 --branch release-2.8.8 https://github.com/libsdl-org/SDL_image.git sdl_image-src
cmake -S sdl_image-src -B sdl_image-build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX=$PWD/prefix -DSDL2IMAGE_VENDORED=OFF -DSDL2IMAGE_AVIF=OFF \
  -DSDL2IMAGE_JXL=OFF -DSDL2IMAGE_TIF=OFF -DSDL2IMAGE_WEBP=OFF \
  -DSDL2IMAGE_SAMPLES=OFF -DSDL2IMAGE_TESTS=OFF
cmake --build sdl_image-build && cmake --install sdl_image-build
# tinyxml2 from the vendored copy in third_party/
cmake -S ../../third_party/tinyxml2 -B tinyxml2-build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX=$PWD/prefix -DBUILD_SHARED_LIBS=OFF \
  -Dtinyxml2_BUILD_TESTING=OFF -DCMAKE_POSITION_INDEPENDENT_CODE=ON
cmake --build tinyxml2-build && cmake --install tinyxml2-build
cd ../..
```

## Configure and build

```sh
cd build
PKG_CONFIG_PATH=$PWD/_deps/prefix/lib/pkgconfig \
cmake -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DENABLE_TESTS=ON \
  -DCMAKE_PREFIX_PATH=$PWD/_deps/prefix \
  -DCMAKE_BUILD_RPATH=$PWD/_deps/prefix/lib ..
ninja libresprite             # the editor: build/bin/trisprite (CMake target "libresprite")
```

Omit `PKG_CONFIG_PATH`, `CMAKE_PREFIX_PATH` and `CMAKE_BUILD_RPATH` if the
system packages are installed.

## Tests

```sh
ninja -k 0                    # builds every test that compiles
ctest                         # runs them
./bin/trixel_geometry_tests   # TriSprite geometry tests
./bin/trixel_raster_tests     # projection and rasteriser tests
```

Expected result today: 39 of 50 pass. The 11 failures are upstream test
binaries that do not compile or link on unmodified upstream `master`
(KNOWN_ISSUES.md; CI skips exactly these). All TriSprite tests pass.
Also run `node tools/trixel-viewer/verify.cjs tests/fixtures` and the
Godot addon tests (`godot/addons/trisprite/README.md`).

## Running headless (for automated UI checks)

```sh
Xvfb :99 -screen 0 1280x800x24 &
DISPLAY=:99 HOME=/tmp/trisprite-home ./bin/trisprite
```

A separate `HOME` keeps your real TriSprite preferences untouched. On
first start, the bundled format scripts (`c_array.js`, `ppm.js`, …) ask for
file permissions; cancelling them is fine for testing.

## Timing log (performance reports)

Set `TRISPRITE_PROFILE` to measure where time goes while you work:

```sh
TRISPRITE_PROFILE=1 ./build/bin/trisprite 2> profile.log      # Linux/macOS (stderr)
TRISPRITE_PROFILE=/path/to/profile.log ./build/bin/trisprite  # any OS (appends to a file)
```

At startup it logs the SDL video driver and renderer, and the window size
and UI scale. When the sprite, zoom, view size or grid changes, it logs a
context line. Then, once per second of activity, it prints one line per
step: sample count, average, maximum and total.

| Entry | Meaning |
|-------|---------|
| `input-age-at-poll` / `input-age-at-ui` | Age of a mouse event when SDL hands it over / when the UI handles it. Values that keep growing mean input is piling up. |
| `mouse-moves-merged` | Mouse moves merged into a later move in the same batch (high-rate mice). |
| `editor-mouse-move` | Handling one mouse move in the editor (tools, synchronous repaint, cursor). |
| `editor-incremental-paint`, `incremental-rects`, `incremental-area-px` | Repaints of changed areas while drawing. |
| `editor-paint` | Full widget repaints (scrolling, zooming, exposing). |
| `trixel-compose-cells`, `trixel-rasterize(-px)`, `trixel-convert-blit` | Parts of a trixel/hexel repaint. |
| `square-render(-px)`, `square-convert-blit` | The same for pixel sprites, for comparison. |
| `lattice-grid` | Drawing the trixel/hexel grid. |
| `view-scroll` | Scrolling/panning the view. |
| `ui-pump-messages`, `ui-flip-display` | The UI loop: processing messages, and copying changed areas to the window. |
| `screen-flip-rect`, `screen-flip-px`, `screen-present` | The SDL backend copying to the window, and presenting the frame. |

Without the variable nothing is measured or printed.

## Windows

Built in CI with MSYS2 UCRT64 (`.github/workflows/trisprite.yml`, job
`windows`): the packages listed there, then

```sh
cmake -G Ninja -DCMAKE_BUILD_TYPE=Release ..
ninja libresprite trisprite-cli
node ../packaging/windows/package_win.js bin/trisprite.exe       # copies the DLLs
node ../packaging/windows/package_win.js bin/trisprite-cli.exe
```

Not run on a Windows machine by hand yet.

## CI

`.github/workflows/trisprite.yml` runs on every push to `master`, on `v*`
tags and by hand (*Run workflow*):

- Linux (Ubuntu 24.04): build, C++ tests (all but the 11 known broken
  upstream ones), fixture and example text outputs, `verify.cjs`, Godot
  addon tests (headless Godot 4.7.1), packages, and a package smoke test.
- Windows (MSYS2 UCRT64): build, `trisprite-cli` smoke test, zip; the
  Inno Setup installer on tags.
- Tags `v*`: a **draft** GitHub release with every package attached.

LibreSprite's workflows (macOS, Android, Wasm, CodeQL, submodules) were
removed. On a private repository each run uses Actions minutes (Windows
runners count twice).

## Packaging

| Script | Output |
|--------|--------|
| `packaging/linux/package_linux.sh VERSION` (run in `build/bin`) | `TriSprite-VERSION-linux-ARCH.AppImage` and `.tar.gz`. Bundles both programs and their libraries with sharun; needs network access, `xvfb-run`, `strace` and `patchelf`. |
| `packaging/windows/package_win.js EXE` | Copies the DLLs that `EXE` needs next to it. |
| `packaging/windows/WindowsInstaller.iss` | Inno Setup installer (`.trixel` association). |
| `packaging/godot/package_addon.sh VERSION [DIR]` | `trisprite-godot-addon-VERSION.zip` with `addons/trisprite/` at the top. |

The Linux and Windows packages were only built in CI; the Godot zip was
tested locally (unzipped into a new project, plugin enabled, examples
imported).
