cmake_minimum_required(VERSION 3.28...4.2) # what Ubuntu 24.04 has
if(CMAKE_HOST_WIN32 AND CMAKE_VERSION VERSION_LESS 4.2)
  message(FATAL_ERROR "On Windows this takes CMake 4.2 or newer, the first that knows Visual Studio 2026, and here is ${CMAKE_VERSION}.")
endif()

project(zengine VERSION 0.3.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Debug or Release" FORCE)
endif()

# All of it is linked into libraries too: a game's code, and a program that has the player in one.
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

include(cmake/ZengineCompiler.cmake)

# Before Loom: what is in one program is all checked, or none of it.
include(cmake/ZengineMemory.cmake)
if(ZENGINE_ASAN)
  zen_check_memory()
endif()

# What Zengine stands on.
include(cmake/ZengineLoom.cmake)

add_library(zengine-warnings INTERFACE)
if(MSVC)
  # Not 4100: an update that has no use for `dt` is nothing to be warned of.
  target_compile_options(zengine-warnings INTERFACE /W4 /wd4100 /utf-8 /permissive- /MP)
else()
  # Not for an update that has no use for `dt`; nor for a look with a few of its parts said, which is how they are
  # written here; nor for a reference to what is kept for good, which GCC takes for one to something passing.
  target_compile_options(zengine-warnings INTERFACE -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers
                         $<$<CXX_COMPILER_ID:GNU>:-Wno-dangling-reference>)
endif()

# ---- the engine: everything a game is made with, and no window ----

# The font Zengine carries, as bytes in the program.
set(font_cpp "${CMAKE_CURRENT_BINARY_DIR}/basic_font.cpp")
set(font_ttf "${CMAKE_CURRENT_SOURCE_DIR}/third_party/Basic/Basic-Regular.ttf")
add_custom_command(OUTPUT "${font_cpp}"
  COMMAND "${CMAKE_COMMAND}" "-DFROM=${font_ttf}" "-DTO=${font_cpp}"
          -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed_font.cmake"
  DEPENDS "${font_ttf}" "${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed_font.cmake")

add_library(zengine STATIC
  "${font_cpp}"
  src/assets.cpp src/bitmap.cpp src/font.cpp src/machine_fonts.cpp src/graphics.cpp src/grid.cpp
  src/input.cpp src/kept.cpp src/shade.cpp src/stage.cpp src/ui_components.cpp src/ui_interface.cpp src/ui_layout.cpp
  src/waker.cpp src/words.cpp)
add_library(zengine::zengine ALIAS zengine)
target_include_directories(zengine PUBLIC include)
target_link_libraries(zengine PUBLIC loom::core loom::switchboard PRIVATE zengine-warnings)
# It is linked into code that is loaded and unloaded while the game runs.
loom_weave_build_contract(zengine)

# What a test plays a game with.
add_library(zengine-testing STATIC src/rehearsal.cpp src/test_main.cpp)
target_link_libraries(zengine-testing PUBLIC zengine PRIVATE zengine-warnings)

# ---- the player: the window, the sound, the saves, and the code as it changes ----

if(WIN32 AND NOT TARGET SDL3::SDL3)
  # SDL's own build, carried here so that nothing has to be fetched.
  set(sdl "${CMAKE_CURRENT_SOURCE_DIR}/third_party/SDL3")
  add_library(SDL3::SDL3 SHARED IMPORTED GLOBAL)
  set_target_properties(SDL3::SDL3 PROPERTIES
    IMPORTED_LOCATION "${sdl}/bin/SDL3.dll"
    IMPORTED_IMPLIB "${sdl}/lib/libSDL3.dll.a"
    INTERFACE_INCLUDE_DIRECTORIES "${sdl}/include")
elseif(NOT TARGET SDL3::SDL3)
  find_package(SDL3 REQUIRED)
endif()

add_library(zengine-player STATIC
  player/clock.cpp player/handed.cpp player/main.cpp player/painter.cpp player/player.cpp player/screen.cpp player/shelf.cpp
  player/sounder.cpp player/watch.cpp player/workbench.cpp player/workshop.cpp)
target_include_directories(zengine-player PUBLIC player)
target_link_libraries(zengine-player
  PUBLIC zengine SDL3::SDL3 loom::kernel loom::host-policy PRIVATE zengine-warnings)

include(cmake/ZengineGame.cmake)

# zengine's own cases also run inside a project that builds zengine as a part of it, when asked.
option(ZENGINE_TESTS "zengine's own cases, when zengine is built inside another project" OFF)
if(PROJECT_IS_TOP_LEVEL)
  enable_testing()
  add_subdirectory(games)
  add_subdirectory(examples)
  add_subdirectory(tests)
elseif(ZENGINE_TESTS)
  add_subdirectory(games) # some cases play them
  add_subdirectory(tests)
endif()
