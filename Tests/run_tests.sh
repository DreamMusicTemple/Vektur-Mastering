#!/usr/bin/env bash
# Builds the core the way Xcode builds Release (-O3) and runs every measurement. SAN=1 adds address/undefined-behaviour checks.
set -euo pipefail
cd "$(dirname "$0")"; mkdir -p build
CXX=${CXX:-clang++}; FLAGS="-O3 -Werror"; if [ "${SAN:-0}" = 1 ]; then CXX=g++; FLAGS="-O1 -g -Wno-misleading-indentation -Wno-mismatched-new-delete -fsanitize=address,undefined -fno-sanitize-recover=all"; fi
$CXX -std=c++20 $FLAGS -Wall -Wextra -o build/core_test core_test.cpp ../Core/Interstellar/InterstellarEngine.cpp
./build/core_test
$CXX -std=c++20 $FLAGS -Wall -Wextra -o build/reverb_test reverb_test.cpp ../Core/Interstellar/InterstellarEngine.cpp
./build/reverb_test
$CXX -std=c++20 $FLAGS -Wall -Wextra -o build/vocal_test vocal_test.cpp ../Core/Interstellar/InterstellarEngine.cpp
./build/vocal_test ${SPEECH:-}   # SPEECH / SINGING = file.raw (48 kHz mono float) add the checks on real voices
$CXX -std=c++20 $FLAGS -Wall -Wextra -o build/choir_test choir_test.cpp ../Core/Interstellar/InterstellarEngine.cpp
./build/choir_test ${SINGING:-}
