// Aseprite    | Copyright (C) 2001-2016  David Capello
// LibreSprite | Copyright (C) 2018-2021  LibreSprite contributors
//
// This program is free software; you can redistribute it and/or modify
// it under the terms of the GNU General Public License version 2 as
// published by the Free Software Foundation.

#ifdef __ASE_CONFIG_H
#error You cannot use config.h two times
#endif

#define __ASE_CONFIG_H

// In MSVC
#ifdef _MSC_VER
  // Avoid warnings about insecure standard C++ functions
  #ifndef _CRT_SECURE_NO_WARNINGS
  #define _CRT_SECURE_NO_WARNINGS
  #endif

  // Disable warning C4355 in MSVC: 'this' used in base member initializer list
  #pragma warning(disable:4355)
#endif

// General information
#define PACKAGE "TriSprite"
#define COMMIT  "local build"
#ifndef RELEASE_TAG
    #define VERSION "0.1-dev (" COMMIT ")"
#else
    #define VERSION RELEASE_VERSION
#endif
#define PACKAGE_AND_VERSION PACKAGE " " VERSION

#define WEBSITE                 "https://github.com/kannibalk1w1/TrixelSprite/"
#define WEBSITE_DOWNLOAD        WEBSITE "releases/"
// TriSprite is based on LibreSprite: its contributors are credited in About.
#define WEBSITE_UPSTREAM        "https://github.com/LibreSprite/LibreSprite/"
#define WEBSITE_CONTRIBUTORS    WEBSITE_UPSTREAM "graphs/contributors/"
#define COPYRIGHT               "Copyright (C) 2001-2016 David Capello, 2016-2024 LibreSprite contributors, 2026 TriSprite contributors"

#include "base/base.h"
#include "base/debug.h"
#include "base/log.h"
