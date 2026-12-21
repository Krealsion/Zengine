# A game of your own. Copy this folder anywhere, and say where Zengine is.
cmake_minimum_required(VERSION 3.25)
project(my-game LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(ZENGINE "${CMAKE_CURRENT_SOURCE_DIR}/..")
if(NOT EXISTS "${ZENGINE}/cmake/ZengineGame.cmake")
  message(FATAL_ERROR "There is no Zengine at ${ZENGINE}. In ${CMAKE_CURRENT_LIST_FILE}, in the line "
    "that begins set(ZENGINE, write the folder of your clone of it.")
endif()
enable_testing()
add_subdirectory("${ZENGINE}" zengine)

zen_add_game(my-game game.cpp)
zen_add_test(test-my-game test.cpp)
