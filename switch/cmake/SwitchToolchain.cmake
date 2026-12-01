if(NOT DEFINED ENV{DEVKITPRO})
    message(FATAL_ERROR "DEVKITPRO is not set. Configure from a devkitPro shell (see switch/README.md).")
endif()

include("$ENV{DEVKITPRO}/libounce/cmake/Switch2.cmake")

set(CMAKE_DEPENDS_USE_COMPILER FALSE)
set(CMAKE_FIND_PACKAGE_PREFER_CONFIG FALSE)
