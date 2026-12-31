#!/bin/sh
# Compile and run the host-free DC-9 DSP kernel tests.
# Works on Linux (g++) and macOS (clang++). AddressSanitizer checks leaks
# and reads past the end of an input block.
set -eu
ROOT="$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

CXX="${CXX:-g++}"
if ! command -v "$CXX" >/dev/null 2>&1; then
    CXX=clang++
fi

"$CXX" -std=c++17 -DKERNEL_TEST \
    -fsanitize=address,undefined -fno-omit-frame-pointer -g \
    -I"$ROOT/tests/shim" \
    -I"$ROOT/DC9/AudioUnit/DC9Framework" \
    -I"$ROOT/DC9/Simulation" \
    -x c++ "$ROOT/tests/kernel_block_test.cpp" \
    -x c++ "$ROOT/DC9/AudioUnit/DC9Framework/dsp.cpp" \
    -x c++ "$ROOT/DC9/AudioUnit/DC9Framework/circular.cpp" \
    -x c++ "$ROOT/DC9/AudioUnit/DC9Framework/resample.cpp" \
    -x c++ "$ROOT/DC9/AudioUnit/DC9Framework/simulation.cpp" \
    -x c++ "$ROOT/DC9/AudioUnit/DC9Framework/DSPKernel.mm" \
    -lm \
    -o /tmp/dc9_kernel_block_test

/tmp/dc9_kernel_block_test
