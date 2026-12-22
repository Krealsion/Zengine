# An older compiler is refused in words that say what to do, unless it is asked for. Run by CTest:
#   cmake -P tests/check_compiler.cmake

set(module "${CMAKE_CURRENT_LIST_DIR}/../cmake/ZengineCompiler.cmake")

function(try expected label)
  execute_process(COMMAND "${CMAKE_COMMAND}" ${ARGN} -P "${module}"
    RESULT_VARIABLE result ERROR_VARIABLE said OUTPUT_QUIET)
  string(REGEX REPLACE "[ \n]+" " " said "${said}")
  if(expected STREQUAL "refused")
    if(result EQUAL 0 OR NOT said MATCHES "Visual Studio 2026" OR NOT said MATCHES "ZENGINE_ANY_COMPILER=ON")
      message(FATAL_ERROR "${label} was not refused in words: ${result} ${said}")
    endif()
  elseif(NOT result EQUAL 0)
    message(FATAL_ERROR "${label} was refused: ${said}")
  endif()
endfunction()

try(refused "Visual Studio 2022" -DMSVC=1 -DMSVC_VERSION=1944)
try(taken "Visual Studio 2022, asked for" -DMSVC=1 -DMSVC_VERSION=1944 -DZENGINE_ANY_COMPILER=ON)
try(taken "Visual Studio 2026" -DMSVC=1 -DMSVC_VERSION=1950)
try(taken "a compiler of somebody else's")
