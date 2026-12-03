# TriSprite native data library
# Copyright (C) 2026 TriSprite contributors

add_library(trisprite-lib
  native_format.cpp)

target_include_directories(trisprite-lib PRIVATE
  ${CMAKE_SOURCE_DIR}/third_party/delta)

target_link_libraries(trisprite-lib
  doc-lib
  gfx-lib
  base-lib
  ${LibArchive_LIBRARY})
