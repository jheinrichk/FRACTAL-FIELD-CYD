#!/bin/bash
# builds the PC simulator: tools/build_sim.sh [asan]
cd "$(dirname "$0")/.."
FLAGS="-O2"
OUT=sim/ffsim
if [ "$1" = "asan" ]; then FLAGS="-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer"; OUT=sim/ffsim_asan; fi
g++ -std=c++17 $FLAGS -Wall -Wextra -Wno-unused-function -Wno-unused-variable -Wno-unused-parameter -Wno-misleading-indentation -DFF_SIM -I sim -I FractalField -pthread sim/main.cpp -o $OUT 2>&1 | grep -E "error|warning" | head -${2:-60}
ls -la $OUT 2>/dev/null | awk '{print $5, $9}'
