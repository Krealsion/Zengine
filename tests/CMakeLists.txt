zen_add_test(test-kept test_kept.cpp)
zen_add_test(test-grid test_grid.cpp)
zen_add_test(test-drawing test_drawing.cpp)
zen_add_test(test-layout test_layout.cpp)
zen_add_test(test-shade test_shade.cpp)
zen_add_test(test-stage test_stage.cpp)
zen_add_test(test-messages test_messages.cpp)
target_compile_definitions(test-messages PRIVATE
  "ZENGINE_SOURCE=\"${CMAKE_CURRENT_SOURCE_DIR}/..\"")

# The player, with a game whose code is replaced twice while it runs.
foreach(version 1 2 3)
  add_library(live-${version} SHARED live/live_game.cpp)
  target_link_libraries(live-${version} PRIVATE zengine zengine-warnings)
  target_compile_definitions(live-${version} PRIVATE ZENGINE_AS_WEAVE LIVE_VERSION=${version})
  loom_weave_build_contract(live-${version})
endforeach()
add_library(live-away SHARED live/away_game.cpp)
target_link_libraries(live-away PRIVATE zengine zengine-warnings)
target_compile_definitions(live-away PRIVATE ZENGINE_AS_WEAVE)
loom_weave_build_contract(live-away)
add_library(live-early SHARED live/early_game.cpp)
target_link_libraries(live-early PRIVATE zengine zengine-warnings)
loom_weave_build_contract(live-early)
zen_add_test(test-stranger test_stranger.cpp)
target_link_libraries(test-stranger PRIVATE zengine-player)
target_compile_definitions(test-stranger PRIVATE "ZENGINE_SOURCE=\"${CMAKE_CURRENT_SOURCE_DIR}/..\"")
zen_detail_copy_sdl(test-stranger)
zen_detail_test_program(test-player test_player.cpp)
target_link_libraries(test-player PRIVATE zengine-player)
target_compile_definitions(test-player PRIVATE
  "LIVE_1=\"$<TARGET_FILE:live-1>\"" "LIVE_2=\"$<TARGET_FILE:live-2>\"" "LIVE_3=\"$<TARGET_FILE:live-3>\""
  "LIVE_AWAY=\"$<TARGET_FILE:live-away>\"" "LIVE_EARLY=\"$<TARGET_FILE:live-early>\"" "PONG_CODE=\"$<TARGET_FILE:pong-code>\"" "PONG_SHIP=\"$<TARGET_FILE:pong-ship>\"")
add_dependencies(test-player live-away live-early live-1 live-2 live-3 pong-code pong-ship)
zen_detail_copy_sdl(test-player)
if(ZENGINE_ASAN)
  # Each case in a program of its own. Once one has unloaded a game's library, the checker itself
  # trips over what went with it, and a later case is taken for the one at fault.
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS test_player.cpp)
  file(STRINGS test_player.cpp cases REGEX "^ZEN_TEST" ENCODING UTF-8)
  foreach(case IN LISTS cases)
    string(REGEX REPLACE "^ZEN_TEST\\(\"(.*)\"\\).*$" "\\1" case "${case}")
    add_test(NAME "test-player: ${case}" COMMAND test-player "${case}")
  endforeach()
else()
  add_test(NAME test-player COMMAND test-player)
endif()

# The examples on the pages.
include(../cmake/cut_examples.cmake)
cut_examples(../README.md readme)
cut_examples(../docs/making-a-game.md making)
cut_examples(../docs/screens.md screens)
cut_examples(../docs/input.md input)
cut_examples(../docs/keeping-state.md keeping)
cut_examples(../docs/testing-a-game.md testing)
cut_examples(../docs/reference/game-state.md state)
cut_examples(../docs/reference/components.md components)
cut_examples(../docs/reference/keeping.md kept)
cut_examples(../docs/reference/values.md values)
zen_add_test(test-docs test_docs.cpp)
target_include_directories(test-docs PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")

# What the pages point at.
add_test(NAME check-pages
  COMMAND "${CMAKE_COMMAND}" -P "${CMAKE_CURRENT_SOURCE_DIR}/check_pages.cmake")

# `play`, on a small repository made of the file itself and games that stand in for Zengine's.
if(WIN32 AND CMAKE_GENERATOR MATCHES "Visual Studio")
  add_test(NAME check-play
    COMMAND "${CMAKE_COMMAND}" "-DIN=${CMAKE_CURRENT_BINARY_DIR}/play it (here)"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/check_play.cmake")
endif()

add_test(NAME check-compiler
  COMMAND "${CMAKE_COMMAND}" -P "${CMAKE_CURRENT_SOURCE_DIR}/check_compiler.cmake")

# The memory check says how to get what it needs. Where it is on, it has to catch a program that
# reads what was deleted: so a build that checks nothing is not taken for a clean one.
add_test(NAME check-memory-refused
  COMMAND "${CMAKE_COMMAND}" -P "${CMAKE_CURRENT_SOURCE_DIR}/check_memory.cmake")
if(ZENGINE_ASAN)
  add_executable(reads-what-is-gone reads_what_is_gone.cpp)
  zen_detail_same_runtime(reads-what-is-gone)
  add_test(NAME check-memory COMMAND reads-what-is-gone)
  set_tests_properties(check-memory PROPERTIES PASS_REGULAR_EXPRESSION "heap-use-after-free")
endif()

# A game's files, in a folder made after the project was configured.
add_test(NAME check-assets
  COMMAND "${CMAKE_COMMAND}" "-DIN=${CMAKE_CURRENT_BINARY_DIR}/assets" "-DGENERATOR=${CMAKE_GENERATOR}"
          -P "${CMAKE_CURRENT_SOURCE_DIR}/check_assets.cmake")

# What the front page says of the starter.
add_test(NAME check-starter
  COMMAND "${CMAKE_COMMAND}" "-DIN=${CMAKE_CURRENT_BINARY_DIR}/starter" "-DGENERATOR=${CMAKE_GENERATOR}"
          -P "${CMAKE_CURRENT_SOURCE_DIR}/check_starter.cmake")
