# Loom, which Zengine stands on, built along with it and with its own tests left out.
#
# There are two ways to it:
#
#   nothing said                  Loom is fetched from where stands-on.json says, at the commit it
#                                 names, once for each build folder.
#   -DZENGINE_LOOM_DIR=<folder>   the Loom source in that folder is used as it stands, and nothing
#                                 is fetched.
#
# The commit is named there and nowhere else. To move Zengine to another Loom, change it. What stands
# on Zengine has a file of the same form, and a build of that reads the whole chain.
cmake_path(SET zengine_stands_on NORMALIZE "${CMAKE_CURRENT_LIST_DIR}/../stands-on.json")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${zengine_stands_on}")
file(READ "${zengine_stands_on}" zengine_said)
string(JSON zengine_loom_repo GET "${zengine_said}" on loom repo)
string(JSON zengine_loom_commit GET "${zengine_said}" on loom ref)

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
    GIT_REPOSITORY "${zengine_loom_repo}"
    GIT_TAG ${zengine_loom_commit}
    SOURCE_SUBDIR fetched-only)
  message(STATUS "Loom: ${zengine_loom_commit}, from ${zengine_loom_repo}")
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
