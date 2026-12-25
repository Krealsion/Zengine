# The memory check: AddressSanitizer, which ends a program at its first wrong use of memory, such as
# a read of what was deleted, and says where. Without it such a program may well seem to work.
#
#   zen_check_memory()
#
# has everything that is added after it, in this folder and those below, built so, and lets CTest
# find the library that a checked program needs. Zengine does it for itself and for the Loom it
# brings, with -DZENGINE_ASAN=ON. A project with Zengine inside it does it for its own parts, before
# it adds them:
#
#   if(ZENGINE_ASAN)
#     zen_check_memory()
#   endif()
option(ZENGINE_ASAN "Have memory checked, by AddressSanitizer, in all that is built" OFF)

function(zen_check_memory)
  if(MSVC)
    cmake_path(GET CMAKE_CXX_COMPILER PARENT_PATH beside_compiler)
    file(GLOB checker "${beside_compiler}/clang_rt.asan_dynamic-*.dll")
    if(NOT checker)
      message(FATAL_ERROR "The memory check needs AddressSanitizer, which is not installed with "
        "this compiler. Visual Studio's installer has it under Individual components, as "
        "\"C++ AddressSanitizer\".")
    endif()
    add_compile_options(/fsanitize=address /Zi) # /Zi and /DEBUG, for a report to name the line
    add_link_options(/DEBUG)
    set(CMAKE_TEST_LAUNCHER "${CMAKE_COMMAND}" -E env
      --modify "PATH=path_list_prepend:${beside_compiler}" -- PARENT_SCOPE)
  else()
    add_compile_options(-fsanitize=address -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address)
  endif()
endfunction()
