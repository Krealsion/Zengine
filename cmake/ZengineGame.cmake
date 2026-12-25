# What a project says to have a game.
#
#   zen_add_game(pong pong.cpp)
#
# makes three targets:
#
#   pong        the program to run while the game is being made. It loads the game's code as a Loom
#               weave and takes in new code as soon as it is built, without stopping.
#   pong-code   that code. The program has it built when a source file is saved; build it
#               yourself, from an IDE say, and it is taken in just the same.
#   pong-ship   the game as it is handed to people: one program with the code in it, its assets,
#               the licences of what is in it, and nothing that watches or builds. It ends up in
#               <build>/ship/pong.
#
# ASSETS <folder>   the files the game reads by name; `assets` beside the CMakeLists.txt unless told
#                   otherwise, and that one may be made later, or never
# WEAVES <target>=<role> ...   other Loom weaves the game speaks with, each made with zen_add_weave
set(ZENGINE_DIR "${CMAKE_CURRENT_LIST_DIR}/.." CACHE INTERNAL "")

function(zen_add_game name)
  cmake_parse_arguments(PARSE_ARGV 1 game "" "ASSETS" "WEAVES")
  set(sources "")
  foreach(source IN LISTS game_UNPARSED_ARGUMENTS)
    cmake_path(ABSOLUTE_PATH source NORMALIZE)
    list(APPEND sources "${source}")
  endforeach()
  if(NOT sources)
    message(FATAL_ERROR "zen_add_game(${name}): name the game's .cpp files after it.")
  endif()
  set(may_be_missing OFF)
  if(NOT game_ASSETS)
    set(game_ASSETS assets)
    set(may_be_missing ON)
  endif()
  cmake_path(ABSOLUTE_PATH game_ASSETS NORMALIZE)

  add_library(${name}-code SHARED ${sources})
  target_link_libraries(${name}-code PRIVATE zengine zengine-warnings)
  target_compile_definitions(${name}-code PRIVATE ZENGINE_AS_WEAVE)
  loom_weave_build_contract(${name}-code)
  # Read once, and not again for each change: it is most of the time a change takes.
  target_precompile_headers(${name}-code PRIVATE <zengine.hpp>)

  add_executable(${name} "${ZENGINE_DIR}/player/game_main.cpp")
  target_link_libraries(${name} PRIVATE zengine-player zengine-warnings)
  target_compile_definitions(${name} PRIVATE "ZENGINE_GAME_NAME=\"${name}\"")
  add_dependencies(${name} ${name}-code)
  zen_detail_same_runtime(${name})
  zen_detail_utf8_names(${name})

  # What the running program needs to know to build its own code again.
  set(weaves "$<TARGET_FILE:${name}-code>|zengine.game")
  set(targets "${name}-code")
  set(shipped "")
  set(shipped_targets "")
  foreach(each IN LISTS game_WEAVES)
    if(NOT each MATCHES "^([^=]+)=(.+)$")
      message(FATAL_ERROR "zen_add_game(${name}): WEAVES takes <target>=<role>, not '${each}'.")
    endif()
    list(APPEND weaves "$<TARGET_FILE:${CMAKE_MATCH_1}>|${CMAKE_MATCH_2}")
    list(APPEND targets "${CMAKE_MATCH_1}")
    list(APPEND shipped "$<TARGET_FILE_NAME:${CMAKE_MATCH_1}>|${CMAKE_MATCH_2}")
    list(APPEND shipped_targets "${CMAKE_MATCH_1}")
    get_target_property(more ${CMAKE_MATCH_1} ZENGINE_SOURCES)
    list(APPEND sources ${more})
    add_dependencies(${name} ${CMAKE_MATCH_1})
  endforeach()
  file(GENERATE OUTPUT "$<TARGET_FILE_DIR:${name}>/${name}.zengine" CONTENT
"{
  \"name\": \"${name}\",
  \"cmake\": \"${CMAKE_COMMAND}\",
  \"build\": \"${CMAKE_BINARY_DIR}\",
  \"config\": \"$<CONFIG>\",
  \"targets\": \"${targets}\",
  \"sources\": \"${sources}\",
  \"assets\": \"${game_ASSETS}\",
  \"weaves\": \"${weaves}\"
}
")
  zen_detail_copy_sdl(${name})

  add_executable(${name}-ship EXCLUDE_FROM_ALL "${ZENGINE_DIR}/player/game_main.cpp" ${sources})
  target_link_libraries(${name}-ship PRIVATE zengine-player zengine-warnings)
  target_compile_definitions(${name}-ship PRIVATE "ZENGINE_GAME_NAME=\"${name}\""
  "ZENGINE_WEAVES=\"$<JOIN:${shipped},$<SEMICOLON>>\"" ZENGINE_BUILT_IN)
  zen_detail_same_runtime(${name}-ship)
  zen_detail_utf8_names(${name}-ship)
  set_target_properties(${name}-ship PROPERTIES
    OUTPUT_NAME ${name}
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/ship/${name}/$<0:>"
    PDB_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
  if(MSVC) # a window, and no console behind it
    target_link_options(${name}-ship PRIVATE /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup)
  endif()
  zen_detail_copy_sdl(${name}-ship)
  zen_detail_copy_licences(${name}-ship)
  # A target of its own, because it is done each time: files may be new when the program is not.
  add_custom_target(${name}-ship-assets
    COMMAND "${CMAKE_COMMAND}" "-DFROM=${game_ASSETS}" "-DTO=${CMAKE_BINARY_DIR}/ship/${name}/assets"
            -DMAY_BE_MISSING=${may_be_missing} -P "${ZENGINE_DIR}/cmake/copy_assets.cmake"
    COMMENT "" VERBATIM)
  add_dependencies(${name}-ship ${name}-ship-assets)
  foreach(weave IN LISTS shipped_targets)
    add_custom_command(TARGET ${name}-ship POST_BUILD
      COMMAND "${CMAKE_COMMAND}" -E copy_if_different $<TARGET_FILE:${weave}> "$<TARGET_FILE_DIR:${name}-ship>")
  endforeach()
endfunction()

# zen_add_weave(<name> <sources...>)
#
# Another Loom weave for a game to speak with: an opponent, a narrator, a link to something else.
# It is an ordinary weave ending in ZEN_EXPORT_WEAVE(Class), and is reloaded with the game.
function(zen_add_weave name)
  set(sources "")
  foreach(source IN LISTS ARGN)
    cmake_path(ABSOLUTE_PATH source NORMALIZE)
    list(APPEND sources "${source}")
  endforeach()
  add_library(${name} SHARED ${sources})
  target_link_libraries(${name} PRIVATE loom::core loom::switchboard zengine-warnings)
  set_target_properties(${name} PROPERTIES ZENGINE_SOURCES "${sources}")
  loom_weave_build_contract(${name})
endfunction()

# zen_add_test(<name> <sources...>)
#
# A program of ZEN_TESTs, run by ctest. A test of a game includes the game's .cpp file: in a test
# ZEN_GAME makes nothing, and the test plays the states itself with a zen::Rehearsal.
function(zen_add_test name)
  zen_detail_test_program(${name} ${ARGN})
  add_test(NAME ${name} COMMAND ${name})
endfunction()

function(zen_detail_test_program name)
  add_executable(${name} ${ARGN})
  target_link_libraries(${name} PRIVATE zengine-testing zengine-warnings)
  target_compile_definitions(${name} PRIVATE ZENGINE_IN_TEST)
  zen_detail_same_runtime(${name})
  zen_detail_utf8_names(${name})
endfunction()

# Every part of a game has to be built for the same C++ runtime as Loom, wherever in a project the
# game is.
function(zen_detail_same_runtime)
  get_property(runtime GLOBAL PROPERTY LOOM_MSVC_RUNTIME_LIBRARY)
  if(runtime)
    set_property(TARGET ${ARGN} PROPERTY MSVC_RUNTIME_LIBRARY "${runtime}")
  endif()
endfunction()

# Names are UTF-8 in Zengine, and in Loom they are in the program's code page. This makes that UTF-8
# too, whatever the machine's is.
function(zen_detail_utf8_names name)
  if(MSVC)
    target_sources(${name} PRIVATE "${ZENGINE_DIR}/cmake/utf8.manifest")
  endif()
endfunction()

# What the licences ask to go with a program that has Zengine in it, in the folders where the
# notices say each is.
function(zen_detail_copy_licences name)
  set(to "$<TARGET_FILE_DIR:${name}>/licences")
  add_custom_command(TARGET ${name} POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${to}/third_party/Basic" "${to}/third_party/SDL3"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${ZENGINE_DIR}/LICENSE" "${ZENGINE_DIR}/THIRD_PARTY_NOTICES.md" "${to}"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${ZENGINE_DIR}/third_party/Basic/OFL.txt" "${to}/third_party/Basic"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${ZENGINE_DIR}/third_party/SDL3/LICENSE.txt" "${to}/third_party/SDL3")
endfunction()

# SDL's library, beside each program that needs it. The programs of one folder are built side by
# side, and of several copies to one place at once some fail. So a folder has one target that puts
# it there, and its programs wait for that one.
function(zen_detail_copy_sdl name)
  if(WIN32)
    get_target_property(folder ${name} RUNTIME_OUTPUT_DIRECTORY)
    if(NOT folder)
      set(folder "${CMAKE_CURRENT_BINARY_DIR}")
    endif()
    string(SHA1 of_folder "${folder}")
    string(SUBSTRING "${of_folder}" 0 8 of_folder)
    if(NOT TARGET zengine-sdl-${of_folder})
      set(to "$<TARGET_FILE_DIR:${name}>")
      add_custom_target(zengine-sdl-${of_folder}
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${to}"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different $<TARGET_FILE:SDL3::SDL3> "${to}"
        COMMENT "" VERBATIM)
    endif()
    add_dependencies(${name} zengine-sdl-${of_folder})
  endif()
endfunction()
