# Holds the starter to what the front page says of it: copied, it is told where Zengine is in one
# line, says so when that is no Zengine, and is well once the line is mended, in the build folder it
# has already.
#
#   cmake -DIN=<an empty folder> -DGENERATOR=<CMake's generator> -P tests/check_starter.cmake
#
# A few words stand in for Zengine, so that this builds nothing and needs no network.
cmake_minimum_required(VERSION 3.25)

file(REMOVE_RECURSE "${IN}")
file(COPY "${CMAKE_CURRENT_LIST_DIR}/../starter/" DESTINATION "${IN}/game")
file(MAKE_DIRECTORY "${IN}/not zengine")
file(WRITE "${IN}/zengine/CMakeLists.txt" "function(zen_add_game)\nendfunction()\nfunction(zen_add_test)\nendfunction()\n")
file(WRITE "${IN}/zengine/cmake/ZengineGame.cmake" "")

function(configure_with folder)
  file(READ "${CMAKE_CURRENT_LIST_DIR}/../starter/CMakeLists.txt" text)
  string(REPLACE "\${CMAKE_CURRENT_SOURCE_DIR}/.." "${folder}" text "${text}")
  file(WRITE "${IN}/game/CMakeLists.txt" "${text}")
  execute_process(COMMAND "${CMAKE_COMMAND}" -G "${GENERATOR}" -S "${IN}/game" -B "${IN}/game/build"
    OUTPUT_VARIABLE said ERROR_VARIABLE said RESULT_VARIABLE code)
  string(REGEX REPLACE "[ \n]+" " " said "${said}")
  set(said "${said}" PARENT_SCOPE)
  set(code "${code}" PARENT_SCOPE)
endfunction()

configure_with("${IN}/not zengine")
if(code EQUAL 0 OR NOT said MATCHES "There is no Zengine at")
  message(FATAL_ERROR "A wrong folder is not called one: ${said}")
endif()
configure_with("${IN}/zengine")
if(NOT code EQUAL 0)
  message(FATAL_ERROR "Mended, it still does not configure: ${said}")
endif()
file(REMOVE_RECURSE "${IN}")
