#!/bin/sh
# Builds and runs upload_run.cpp. SDK is the folder of the ReXGlue toolkit's sources (the same version as the ready-made DLLs).
#   SDK=~/rexglue-sdk sh tests/vulkan/run.sh
# Without a graphics card: VK_ICD_FILENAMES=/usr/share/vulkan/icd.d/lvp_icd.json (Mesa's lavapipe).
set -e
here=$(cd "$(dirname "$0")" && pwd)
: "${SDK:?set SDK to the toolkit's sources}"
out=${OUT:-/tmp/upload_run}
mkdir -p "$out"
T=$SDK/thirdparty
FLAGS="-std=gnu++23 -msse4.1 -O1 -DREX_HAS_VULKAN=1 -DFMT_HEADER_ONLY -DNDEBUG -isystem $T/vulkan-headers/include -isystem $T/renderdoc -isystem $SDK/include
 -isystem $SDK/src -isystem $T/spdlog/include -isystem $T/fmt/include -isystem $T/tomlplusplus/include -isystem $T/simde -isystem $T/utfcpp/source
 -I$here/../../src ${EXTRA_FLAGS:-}"
for file in $SDK/src/ui/vulkan/vulkan_instance.cpp $SDK/src/ui/vulkan/vulkan_device.cpp $SDK/src/ui/vulkan/vulkan_util.cpp \
    $SDK/src/ui/vulkan/vulkan_upload_buffer_pool.cpp $SDK/src/ui/graphics_upload_buffer_pool.cpp $SDK/src/core/dynlib_posix.cpp $SDK/src/core/math_gcc.cpp \
    "$here/stubs.cpp" "$here/upload_run.cpp" "$here/../../src/video/large_pictures_pool.cpp" "$here/../../src/video/large_pictures.cpp"; do
    object=$out/$(basename "$file" .cpp).o
    [ "$object" -nt "$file" ] || ${CXX:-clang++} $FLAGS -c "$file" -o "$object"
done
${CXX:-clang++} -o "$out/upload_run" "$out"/*.o -ldl -lpthread
echo "The engine by itself (pictures of over 2 MB get no piece):"
"$out/upload_run" engine | tail -1 || true
echo "With ours, one picture and then twenty for each submission:"
"$out/upload_run" ours | tail -2
"$out/upload_run" ours 20 | tail -2
