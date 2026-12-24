#!/usr/bin/env bash
#
# gcc 32-bit release build (linux). Mirrors tools/build gcc - release32.bat.
#
# On linux a 32-bit build needs a gcc that accepts -m32 (multilib). The
# ultralowend variant repeats the preset's -m32 -msse2 -mfpmath=sse flags.
#
set -e
cd "$(dirname "$0")/.."

if [ "${1,,}" = "clean" ]; then
    if [ -d "build/gcc32-release" ]; then rm -rf "build/gcc32-release"; fi
fi

if ! gcc -m32 -E - </dev/null >/dev/null 2>&1; then
    echo "ERROR: no 32-bit-capable gcc (needs -m32)."
    echo "       Install multilib gcc, e.g. gcc-multilib."
    exit 1
fi

cmake --preset gcc32-release -DCMAKE_MAKE_PROGRAM="$(command -v ninja)" "-DCMAKE_CXX_FLAGS=-m32 -msse2 -mfpmath=sse"
cmake --build --preset gcc32-release --parallel

read -r -p "Press Enter to continue..." || true
