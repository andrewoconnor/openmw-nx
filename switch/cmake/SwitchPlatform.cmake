# Platform setup for the Nintendo Switch 2 build. Included from the top-level CMakeLists.txt, right after
# project(), so that everything below it (including the bundled dependencies in extern/) sees these settings.

# devkitA64's newlib only declares POSIX functions when GNU extensions are enabled.
set(CMAKE_CXX_EXTENSIONS ON)

set(CMAKE_DISABLE_PRECOMPILE_HEADERS ON)

find_path(OPENMW_SWITCH_PORTLIBS_INCLUDE_DIR NAMES EGL/egl.h REQUIRED)
include_directories(SYSTEM
    "${CMAKE_CURRENT_LIST_DIR}/../compat/include"
    "${OPENMW_SWITCH_PORTLIBS_INCLUDE_DIR}"
)

find_library(OPENMW_SWITCH_EGL_LIBRARY EGL REQUIRED)
set(OPENGL_gl_LIBRARY "${OPENMW_SWITCH_EGL_LIBRARY}" CACHE STRING "OpenGL entry points for Nintendo Switch" FORCE)

# OpenAL Soft is a static library here.
add_compile_definitions(AL_LIBTYPE_STATIC)

# devkitPro's SDL2 package only defines the static target.
find_package(SDL2 REQUIRED CONFIG)
if(NOT TARGET SDL2::SDL2)
    add_library(SDL2::SDL2 INTERFACE IMPORTED)
    set_target_properties(SDL2::SDL2 PROPERTIES INTERFACE_LINK_LIBRARIES SDL2::SDL2-static)
endif()

add_subdirectory("${CMAKE_CURRENT_LIST_DIR}/.." "${CMAKE_BINARY_DIR}/switch")

# The executable is linked from several dozen static archives with circular dependencies between some
# of them (freetype and harfbuzz, for one). Let the linker resolve the order.
set(CMAKE_CXX_LINK_EXECUTABLE
    "<CMAKE_CXX_COMPILER> <FLAGS> <CMAKE_CXX_LINK_FLAGS> <LINK_FLAGS> <OBJECTS> -o <TARGET> -Wl,--start-group <LINK_LIBRARIES> -Wl,--end-group")
