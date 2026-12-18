#!/usr/bin/env sh
set -eu
cd "$(dirname "$0")"
if [ ! -f build/CMakeCache.txt ]; then
    cmake -S . -B build
fi
cmake --build build --target ffgui-images --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-6}"
exec ./build/ffgui-images "$@"
