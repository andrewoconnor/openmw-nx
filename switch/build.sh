#!/bin/bash
# Configures and builds OpenMW for Nintendo Switch 2, with -O3.
#
#     switch/build.sh [build directory]
#
# DEVKITPRO has to be set, with libounce and OunceVK installed. The result is <build directory>/sdcard,
# whose contents go to the root of the SD card. The default build directory is build-switch2.

set -e

source_dir="$(cd "$(dirname "$0")/.." && pwd)"
build_dir="${1:-$source_dir/build-switch2}"
jobs="${JOBS:-$(nproc 2>/dev/null || echo 4)}"

if [ -z "$DEVKITPRO" ]; then
    echo "DEVKITPRO is not set." >&2
    exit 1
fi

launcher=()
if command -v ccache > /dev/null; then
    launcher=(-DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache)
fi

cmake -S "$source_dir" -B "$build_dir" -G "Unix Makefiles" \
    "${launcher[@]}" \
    -DCMAKE_TOOLCHAIN_FILE="$source_dir/switch/cmake/SwitchToolchain.cmake" \
    -DCMAKE_BUILD_TYPE=Release \
    "-DCMAKE_C_FLAGS_RELEASE=-g -O3 -DNDEBUG" \
    "-DCMAKE_CXX_FLAGS_RELEASE=-g -O3 -DNDEBUG" \
    -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
    -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
    -DBUILD_LAUNCHER=OFF \
    -DBUILD_WIZARD=OFF \
    -DBUILD_OPENCS=OFF \
    -DBUILD_MWINIIMPORTER=OFF \
    -DBUILD_ESSIMPORTER=OFF \
    -DBUILD_BSATOOL=OFF \
    -DBUILD_ESMTOOL=OFF \
    -DBUILD_NIFTEST=OFF \
    -DBUILD_NAVMESHTOOL=OFF \
    -DBUILD_BULLETOBJECTTOOL=OFF \
    -DOPENMW_USE_SYSTEM_BULLET=OFF \
    -DOPENMW_USE_SYSTEM_OSG=OFF \
    -DOPENMW_USE_SYSTEM_MYGUI=OFF \
    -DOPENMW_USE_SYSTEM_SQLITE3=OFF \
    -DOPENMW_USE_SYSTEM_YAML_CPP=OFF \
    -DOPENMW_USE_SYSTEM_ICU=OFF \
    -DUSE_LUAJIT=OFF

cmake --build "$build_dir" -- -j"$jobs"

echo
echo "Done. Copy the contents of $build_dir/sdcard to the root of the SD card."
