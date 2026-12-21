# Loom, which Zengine stands on, built along with it and with its own tests left out.
#
# There are two ways to it:
#
#   nothing said                  Loom is fetched from GitHub at the commit below, once for each
#                                 build folder.
#   -DZENGINE_LOOM_DIR=<folder>   the Loom source in that folder is used as it stands, and nothing
#                                 is fetched.
#
# The commit is named here and nowhere else. To move Zengine to another Loom, change it.
set(zengine_loom_commit f96f6cea7b28e13d12df0cedcc009217b68353cc)

set(ZENGINE_LOOM_DIR "" CACHE PATH "Where Loom's source is; empty to fetch it from GitHub")

if(ZENGINE_LOOM_DIR)
  if(NOT EXISTS "${ZENGINE_LOOM_DIR}/CMakeLists.txt")
    message(FATAL_ERROR
      "There is no Loom at ${ZENGINE_LOOM_DIR}. Give the folder with Loom's CMakeLists.txt in "
      "ZENGINE_LOOM_DIR, or leave it empty (-DZENGINE_LOOM_DIR=) to have Loom fetched.")
  endif()
  set(zengine_loom_source "${ZENGINE_LOOM_DIR}")
else()
  include(FetchContent)
  # SOURCE_SUBDIR names a folder Loom does not have, so that this only fetches: both ways are built
  # by the one add_subdirectory below.
  FetchContent_Declare(loom
    GIT_REPOSITORY https://github.com/Krealsion/Loom.git
    GIT_TAG ${zengine_loom_commit}
    SOURCE_SUBDIR fetched-only)
  message(STATUS "Loom: ${zengine_loom_commit}, from GitHub")
  FetchContent_MakeAvailable(loom)
  set(zengine_loom_source "${loom_SOURCE_DIR}")
endif()

set(ZEN_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(ZEN_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(ZEN_WERROR OFF CACHE BOOL "" FORCE)
if(WIN32)
  set(LOOM_ENABLE_WINDOWS_KERNEL ON CACHE BOOL "" FORCE)
endif()
add_subdirectory("${zengine_loom_source}" loom EXCLUDE_FROM_ALL SYSTEM)
