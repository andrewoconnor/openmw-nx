# Libraries for the Nintendo Switch 2 build that devkitPro does not package.
# Added from cmake/SwitchPlatform.cmake. Nothing here is built unless OpenMW links against it.

set_directory_properties(PROPERTIES EXCLUDE_FROM_ALL ON)
set(CMAKE_CXX_CLANG_TIDY "")

set(OPENMW_SWITCH_DOWNLOAD_DIR "${CMAKE_BINARY_DIR}/switch-downloads" CACHE PATH
    "Directory where source archives fetched for the Switch build are kept")
set(_deps_dir "${CMAKE_BINARY_DIR}/switch-deps")

# Downloads an archive (unless a copy with the right hash is already in the download directory) and
# extracts the given paths from it. MARKER is a file that exists once the extraction is complete.
function(openmw_switch_fetch)
    cmake_parse_arguments(PARSE_ARGV 0 FETCH "" "NAME;URL;SHA256;MARKER" "PATTERNS")
    if(EXISTS "${FETCH_MARKER}")
        return()
    endif()
    get_filename_component(_archive_name "${FETCH_URL}" NAME)
    set(_archive "${OPENMW_SWITCH_DOWNLOAD_DIR}/${_archive_name}")
    message(STATUS "Fetching ${FETCH_NAME}")
    file(DOWNLOAD "${FETCH_URL}" "${_archive}" EXPECTED_HASH SHA256=${FETCH_SHA256} STATUS _status)
    list(GET _status 0 _status_code)
    if(NOT _status_code EQUAL 0)
        message(FATAL_ERROR "Failed to download ${FETCH_URL}: ${_status}")
    endif()
    file(ARCHIVE_EXTRACT INPUT "${_archive}" DESTINATION "${_deps_dir}" PATTERNS ${FETCH_PATTERNS})
    if(NOT EXISTS "${FETCH_MARKER}")
        message(FATAL_ERROR "${FETCH_NAME}: ${FETCH_MARKER} is missing after extraction")
    endif()
endfunction()

# -----------------------------------------------------------------------------------------------------------
# POSIX functions missing from devkitA64's C library.

# An object library, so that it is always part of the executable: the libraries that need these functions
# only come up later on the link line, and pthread_create is wrapped rather than referenced.
add_library(nxcompat OBJECT compat/nxcompat.c)
target_include_directories(nxcompat SYSTEM PUBLIC compat/include)

add_library(nxfsguard OBJECT compat/nxfsguard.c compat/nxfspolicy.c)
target_include_directories(nxfsguard SYSTEM PUBLIC compat/include)
set_target_properties(nxfsguard PROPERTIES C_STANDARD 11 C_EXTENSIONS ON)

add_library(nxcrash OBJECT compat/nxcrash.c)
target_include_directories(nxcrash SYSTEM PUBLIC compat/include)
set_target_properties(nxcrash PROPERTIES C_STANDARD 11 C_EXTENSIONS ON)

# -----------------------------------------------------------------------------------------------------------
# Boost. Only program_options needs compiling; iostreams and geometry are used header-only.

set(_boost_name boost_1_88_0)
set(_boost_root "${_deps_dir}/${_boost_name}")
openmw_switch_fetch(
    NAME "Boost 1.88.0 (headers and program_options)"
    URL "https://archives.boost.io/release/1.88.0/source/${_boost_name}.tar.bz2"
    SHA256 46d9d2c06637b219270877c9e16155cbd015b6dc84349af064c088e9b5b12f7b
    MARKER "${_boost_root}/libs/program_options/src/variables_map.cpp"
    PATTERNS
        "${_boost_name}/boost"
        "${_boost_name}/LICENSE_1_0.txt"
        "${_boost_name}/libs/program_options/src"
)

add_library(boost_headers INTERFACE)
target_include_directories(boost_headers SYSTEM INTERFACE "${_boost_root}")
# Do not try to auto-link or to use platform facilities that do not exist here.
target_compile_definitions(boost_headers INTERFACE BOOST_ALL_NO_LIB)

file(GLOB _boost_program_options_sources "${_boost_root}/libs/program_options/src/*.cpp")
add_library(boost_program_options STATIC ${_boost_program_options_sources})
target_link_libraries(boost_program_options PUBLIC boost_headers)

add_library(Boost::headers ALIAS boost_headers)
add_library(Boost::program_options ALIAS boost_program_options)
# Only boost/iostreams/stream.hpp is used, which needs no compiled code.
add_library(Boost::iostreams ALIAS boost_headers)

# -----------------------------------------------------------------------------------------------------------
# ICU. Its own build system needs autotools and a host build of its tools to generate the data library.
# Instead the library sources are compiled directly and the prebuilt data archive that ships in the source
# tarball is loaded from the SD card at runtime (see OPENMW_SWITCH_ICU_DATA_FILE).

set(_icu_source "${_deps_dir}/icu/source")
openmw_switch_fetch(
    NAME "ICU 70.1"
    URL "https://github.com/unicode-org/icu/releases/download/release-70-1/icu4c-70_1-src.tgz"
    SHA256 8d205428c17bf13bb535300669ed28b338a157b1c01ae66d31d0d3e2d47c3fd5
    MARKER "${_icu_source}/data/in/icudt70l.dat"
    PATTERNS
        "icu/LICENSE"
        "icu/source/common"
        "icu/source/i18n"
        "icu/source/stubdata"
        "icu/source/data/in/icudt70l.dat"
)

file(GLOB _icu_common_sources "${_icu_source}/common/*.cpp")
file(GLOB _icu_i18n_sources "${_icu_source}/i18n/*.cpp")

add_library(icuuc STATIC ${_icu_common_sources})
target_include_directories(icuuc SYSTEM PUBLIC "${_icu_source}/common")
target_compile_definitions(icuuc
    PUBLIC
        U_STATIC_IMPLEMENTATION
        # The platform is not one ICU knows, so say explicitly that char* strings are UTF-8. Without this
        # ICU would go looking for converter data, which OpenMW does not ship.
        U_CHARSET_IS_UTF8=1
    PRIVATE
        U_COMMON_IMPLEMENTATION
        U_ENABLE_DYLOAD=0
        U_HAVE_MMAP=0
)

add_library(icui18n STATIC ${_icu_i18n_sources})
target_include_directories(icui18n SYSTEM PUBLIC "${_icu_source}/i18n")
target_compile_definitions(icui18n PRIVATE U_I18N_IMPLEMENTATION)
target_link_libraries(icui18n PUBLIC icuuc)

# An empty data library: the real data is read from a file.
add_library(icudata STATIC "${_icu_source}/stubdata/stubdata.cpp")
target_link_libraries(icudata PUBLIC icuuc)

set_target_properties(icuuc icui18n icudata PROPERTIES CXX_STANDARD 17 CXX_EXTENSIONS ON)

set(ICU_LIBRARIES icui18n icuuc icudata PARENT_SCOPE)
set(ICU_INCLUDE_DIRS "${_icu_source}/common" "${_icu_source}/i18n" PARENT_SCOPE)
set(OPENMW_SWITCH_ICU_DATA_FILE "${_icu_source}/data/in/icudt70l.dat" PARENT_SCOPE)
