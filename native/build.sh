set -eu
export ZIG_GLOBAL_CACHE_DIR=${ZIG_GLOBAL_CACHE_DIR:-/tmp/zigcache} ZIG_LOCAL_CACHE_DIR=${ZIG_LOCAL_CACHE_DIR:-/tmp/ziglocal}
${ZIG:-zig} c++ -target x86_64-windows-gnu -shared -O2 -s -std=c++17 -I. main.cpp -lgdi32 -luser32 -o Humming.vst3
