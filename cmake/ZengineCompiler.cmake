# The compiler Zengine is built with. An older one of Microsoft's has not been tried, and would answer
# with a page of errors that name none of this.

option(ZENGINE_ANY_COMPILER "Try a compiler that Zengine has not been built with" OFF)

if(MSVC AND MSVC_VERSION LESS 1950 AND NOT ZENGINE_ANY_COMPILER)
  message(FATAL_ERROR "Zengine is built with the C++ tools of Visual Studio 2026, and these are older "
    "(MSVC_VERSION ${MSVC_VERSION}). Install those, or try these with -DZENGINE_ANY_COMPILER=ON.")
endif()
