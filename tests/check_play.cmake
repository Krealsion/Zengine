# Holds `play` to what it says: a game is played by its name, however its line in CMakeLists.txt is
# written and whichever letters are large, also one added after the last time; and a name there is
# no game for is answered with those there are.
#
#   cmake -DIN=<an empty folder> -P tests/check_play.cmake
#
# A few words stand in for Zengine, so that this needs no network and builds in seconds.
cmake_minimum_required(VERSION 3.25)

file(REMOVE_RECURSE "${IN}")
file(COPY "${CMAKE_CURRENT_LIST_DIR}/../play.cmd" DESTINATION "${IN}")
file(WRITE "${IN}/CMakeLists.txt" [=[
cmake_minimum_required(VERSION 3.25)
project(small LANGUAGES CXX)
function(zen_add_game name)
  file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/${name}.cpp" "#include <cstdio>\nint main(int n, char** w) { std::printf(\"${name} played %s\\n\", n > 1 ? w[1] : \"\"); }\n")
  add_executable(${name} "${CMAKE_CURRENT_BINARY_DIR}/${name}.cpp")
  add_executable(${name}-ship EXCLUDE_FROM_ALL "${CMAKE_CURRENT_BINARY_DIR}/${name}.cpp")
endfunction()
add_subdirectory(games)
add_subdirectory(examples)
]=])
file(WRITE "${IN}/games/CMakeLists.txt" "zen_add_game(one one.cpp)\n  zen_add_game( two\n  two.cpp)\n")
file(WRITE "${IN}/examples/CMakeLists.txt" "# zen_add_game(none none.cpp)\nzen_add_game(three three.cpp)\n")

function(play expected_code)
  execute_process(COMMAND "${IN}/play.cmd" ${ARGN} WORKING_DIRECTORY "${IN}"
    OUTPUT_VARIABLE said ERROR_VARIABLE said RESULT_VARIABLE code)
  if(NOT code EQUAL expected_code)
    message(FATAL_ERROR "play ${ARGN} ended with ${code}: ${said}")
  endif()
  set(said "${said}" PARENT_SCOPE)
endfunction()
function(is_said words)
  if(NOT said MATCHES "${words}")
    message(FATAL_ERROR "'${words}' was not said: ${said}")
  endif()
endfunction()

foreach(game one two three)
  play(0 ${game} hello)
  is_said("${game} played hello")
endforeach()
play(0 TWO)
is_said("two played")
play(1 none)
is_said("no game called none")
foreach(game one two three)
  is_said("  ${game}[\r\n]")
endforeach()
if(said MATCHES "ship|MSB|played")
  message(FATAL_ERROR "More was said than the games there are: ${said}")
endif()
file(APPEND "${IN}/games/CMakeLists.txt" "zen_add_game(four four.cpp)\n")
play(0 four)
is_said("four played")
file(REMOVE_RECURSE "${IN}")
