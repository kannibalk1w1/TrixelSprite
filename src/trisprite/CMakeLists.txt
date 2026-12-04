# TriSprite native data library
# Copyright (C) 2026 TriSprite contributors

add_library(trisprite-lib
  cells_json.cpp
  examples.cpp
  fixtures.cpp
  native_format.cpp
  raster_export.cpp
  vector_export.cpp)

target_include_directories(trisprite-lib PRIVATE
  ${CMAKE_SOURCE_DIR}/third_party/delta)

target_link_libraries(trisprite-lib
  render-lib
  doc-lib
  gfx-lib
  base-lib
  ${LibArchive_LIBRARY}
  ${PNG_LIBRARIES})

# Command line tool: export, render and inspect .trixel files.
add_executable(trisprite-cli cli/main.cpp)
target_link_libraries(trisprite-cli trisprite-lib ${ZLIB_LIBRARIES} ${PLATFORM_LIBS})
install(TARGETS trisprite-cli RUNTIME DESTINATION bin)
