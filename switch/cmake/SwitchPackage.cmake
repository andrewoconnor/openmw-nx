# Final link adjustments and packaging for the Nintendo Switch 2 build.
# Included from the top-level CMakeLists.txt once the openmw target exists.

# nxcompat stands in front of three functions: pthread_create, to raise libnx's 128 KiB default stack
# size; SDL's choice of thread priority, which leaves its audio thread at the lowest one; and rename,
# which does not replace an existing file here.
target_sources(openmw PRIVATE $<TARGET_OBJECTS:nxcompat>)
target_link_options(openmw PRIVATE
    "-Wl,--wrap=pthread_create"
    "-Wl,--wrap=SDL_SYS_SetThreadPriority"
    "-Wl,--wrap=rename"
)

target_sources(openmw PRIVATE $<TARGET_OBJECTS:nxfsguard> $<TARGET_OBJECTS:nxcrash>)
target_link_options(openmw PRIVATE "-Wl,--wrap=abort")
foreach(_function
        fsFsCreateFile fsFsDeleteFile fsFsCreateDirectory fsFsDeleteDirectory fsFsDeleteDirectoryRecursively
        fsFsCleanDirectoryRecursively fsFsRenameFile fsFsRenameDirectory fsFsOpenFile
        fsFsSetConcatenationFileAttribute)
    target_link_options(openmw PRIVATE "-Wl,--wrap=${_function}")
endforeach()

# The packaged libraries are static, so whatever they depend on has to be named here. pkg-config knows.
find_package(PkgConfig REQUIRED)
pkg_check_modules(OPENMW_SWITCH_STATIC REQUIRED
    libavformat libavcodec libswscale libswresample libavutil
    openal
    freetype2 libpng
)
target_link_directories(openmw PRIVATE ${OPENMW_SWITCH_STATIC_STATIC_LIBRARY_DIRS})
target_link_libraries(openmw ${OPENMW_SWITCH_STATIC_STATIC_LIBRARIES})

# Default settings that differ on the console. They are baked into defaults.bin rather than shipped as a
# settings.cfg, so that updating the installation on the SD card never overwrites the user's own settings.
set(_setting_overrides
    "vsync mode=1"
    "controller menus=true"
    "enable nav mesh disk cache=true"
    "write to navmeshdb=false"
    "transparent postpass=false"
    "lighting method=shaders"
    "gc steps per frame=25"
    "distant terrain=true"
    "shader=true"
    "camera y multiplier=0.66"
    "antialiasing=2"
    "antialias alpha test=true"
    "maximum light distance=4096"
    "[Water] small feature culling pixel size=40"
    "enable shadows=true"
    "actor shadows=true"
    "player shadows=true"
    "object shadows=true"
    "number of shadow maps=2"
    "maximum shadow map distance=4096"
    "shadow map resolution=2048"
    "shadow update interval=2"
    "stagger shadow map updates=true"
    "buffer cache min=144"
    "buffer cache max=160"
    "preload sound effects=true"
    "view reuse distance=512"
)
file(READ "${OpenMW_SOURCE_DIR}/files/settings-default.cfg" _settings)
foreach(_override IN LISTS _setting_overrides)
    string(REGEX MATCH "^(\\[([A-Za-z ]+)\\] )?([^=]+)=(.*)$" _match "${_override}")
    set(_section "${CMAKE_MATCH_2}")
    set(_name "${CMAKE_MATCH_3}")
    set(_value "${CMAKE_MATCH_4}")
    set(_before "")
    set(_scope "${_settings}")
    set(_after "")
    if(_section)
        string(FIND "${_settings}" "\n[${_section}]\n" _start)
        if(_start EQUAL -1)
            message(FATAL_ERROR "Switch default for '${_override}': no section [${_section}] in files/settings-default.cfg")
        endif()
        math(EXPR _start "${_start} + 1")
        string(SUBSTRING "${_settings}" 0 ${_start} _before)
        string(SUBSTRING "${_settings}" ${_start} -1 _scope)
        string(FIND "${_scope}" "\n[" _end)
        if(NOT _end EQUAL -1)
            string(SUBSTRING "${_scope}" ${_end} -1 _after)
            string(SUBSTRING "${_scope}" 0 ${_end} _scope)
        endif()
    endif()
    string(REGEX MATCHALL "\n${_name} = " _found "${_scope}")
    list(LENGTH _found _count)
    if(_count EQUAL 0)
        message(FATAL_ERROR "Switch default for '${_override}': no such setting in files/settings-default.cfg")
    elseif(_count GREATER 1)
        message(FATAL_ERROR "Switch default for '${_override}': the setting is in more than one section, name one as in \"[Water] ${_name}=...\"")
    endif()
    string(REGEX REPLACE "(\n${_name} = )[^\n]*" "\\1${_value}" _scope "${_scope}")
    set(_settings "${_before}${_scope}${_after}")
endforeach()
file(WRITE "${CMAKE_BINARY_DIR}/switch/settings-default.cfg" "${_settings}")
pack_resource_file("${CMAKE_BINARY_DIR}/switch/settings-default.cfg" "${OpenMW_BINARY_DIR}" "defaults.bin")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${OpenMW_SOURCE_DIR}/files/settings-default.cfg")

# openmw.nro
nx_generate_nacp(
    OUTPUT "${CMAKE_BINARY_DIR}/openmw.nacp"
    NAME "OpenMW"
    AUTHOR "OpenMW contributors"
    VERSION "${OPENMW_VERSION}"
)
nx_create_nro(openmw
    OUTPUT "${CMAKE_BINARY_DIR}/openmw.nro"
    NACP "${CMAKE_BINARY_DIR}/openmw.nacp"
    ICON "${CMAKE_SOURCE_DIR}/switch/icon.jpg"
)

# A folder laid out the way it goes onto the SD card: copy the contents of sdcard/ to the card's root.
# Nothing in it is user data, so it can be copied over an existing installation.
set(_sd_root "${CMAKE_BINARY_DIR}/sdcard")
set(_sd_dir "${_sd_root}/switch/openmw")
add_custom_target(openmw_sdcard ALL
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${_sd_dir}/data"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${CMAKE_BINARY_DIR}/openmw.nro"
        "${OpenMW_BINARY_DIR}/openmw.cfg"
        "${OpenMW_BINARY_DIR}/defaults.bin"
        "${OpenMW_BINARY_DIR}/gamecontrollerdb.txt"
        "${OPENMW_SWITCH_ICU_DATA_FILE}"
        "${_sd_dir}"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory "${OpenMW_BINARY_DIR}/resources" "${_sd_dir}/resources"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${CMAKE_SOURCE_DIR}/switch/sdcard/data/README.txt"
        "${_sd_dir}/data"
    COMMENT "Assembling SD card folder in ${_sd_root}"
    VERBATIM
)
add_dependencies(openmw_sdcard openmw_nro)
