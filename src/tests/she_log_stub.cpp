// TriSprite | Copyright (C) 2026  TriSprite contributors
//
// This program is free software; you can redistribute it and/or modify
// it under the terms of the GNU General Public License version 2 as
// published by the Free Software Foundation.

// base/log.cpp calls she::log(), but most tests do not link the "she"
// library. This weak, empty version is used only when she is not linked.

#include <string>

namespace she {
#if defined(__GNUC__) || defined(__clang__)
__attribute__((weak))
#endif
void log(const std::string&) { }
}
