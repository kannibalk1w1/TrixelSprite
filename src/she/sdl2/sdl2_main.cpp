// SHE library
// Copyright (C) 2021-2026 LibreSprite contributors
//
// This file is released under the terms of the MIT license.
// Read LICENSE.txt for more information.

// The program entry point. It is in its own file, so that a program or
// test that uses other parts of she (and has its own main) does not get
// this main too.

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#undef HAVE_STDINT_H
#if __has_include(<SDL2/SDL.h>)
#include <SDL2/SDL.h>
#include <SDL2/SDL_hints.h>
#include <SDL2/SDL_image.h>
#else
#include <SDL.h>
#include <SDL_hints.h>
#include <SDL_image.h>
#endif

#include <iostream>

// It must be defined by the user program code.
extern int app_main(int argc, char* argv[]);

int main(const int argc, char* argv[]) {
  // --batch and --shell never start the UI; use SDL's dummy video driver
  // so no real display is needed. Keep a user-set SDL_VIDEODRIVER value.
  for (int i = 1; i < argc; ++i) {
    if (SDL_strcmp(argv[i], "--batch") == 0 ||
        SDL_strcmp(argv[i], "-b") == 0 ||
        SDL_strcmp(argv[i], "--shell") == 0) {
      SDL_setenv("SDL_VIDEODRIVER", "dummy", 0);
      break;
    }
  }

  #ifdef SDL_HINT_VIDEO_X11_NET_WM_BYPASS_COMPOSITOR
  SDL_SetHint(SDL_HINT_VIDEO_X11_NET_WM_BYPASS_COMPOSITOR, "0");
  #endif
  SDL_SetHint(SDL_HINT_VIDEO_ALLOW_SCREENSAVER, "1");

  // If the requested DPI awareness is not available on the currently running OS,
  // SDL will try to request the best available match.
  // https://wiki.libsdl.org/SDL2/SDL_HINT_WINDOWS_DPI_AWARENESS
  SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");

#ifdef __EMSCRIPTEN__
  // Fingers become gestures (onTouchPointer), not a mouse.
  SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
#endif

  if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
    std::cerr << "Critical: Could not initialize SDL2. Aborting." << std::endl;
    return -1;
  }
  if (!IMG_Init(-1)) {
    std::cerr << "Critical: Could not initialize SDL2_image (" << IMG_GetError() << "). Aborting." << std::endl;
    return -2;
  }
  SDL_EventState(SDL_FINGERMOTION, SDL_ENABLE);
  return app_main(argc, argv);
}
