# Without the checker's library, the memory check is refused in words that say how to get it. Run by
# CTest:
#   cmake -P tests/check_memory.cmake

if(ASK_FOR_IT)
  include("${CMAKE_CURRENT_LIST_DIR}/../cmake/ZengineMemory.cmake")
  zen_check_memory()
  return()
endif()

# A compiler with nothing beside it.
execute_process(COMMAND "${CMAKE_COMMAND}" -DASK_FOR_IT=ON -DMSVC=1
    "-DCMAKE_CXX_COMPILER=${CMAKE_CURRENT_LIST_DIR}/cl.exe" -P "${CMAKE_CURRENT_LIST_FILE}"
  RESULT_VARIABLE result ERROR_VARIABLE said OUTPUT_QUIET)
string(REGEX REPLACE "[ \n]+" " " said "${said}")
if(result EQUAL 0 OR NOT said MATCHES "is not installed"
   OR NOT said MATCHES "C\\+\\+ AddressSanitizer")
  message(FATAL_ERROR "It was not refused in words: ${result} ${said}")
endif()
