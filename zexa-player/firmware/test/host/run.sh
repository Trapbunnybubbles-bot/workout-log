#!/bin/sh
# Host tests for the hardware-free code. Needs only gcc.
set -eu
cd "$(dirname "$0")"
mkdir -p build/screens
L=../../components/logic
M=../../components/minimp3
FLAGS="-std=gnu11 -g -O1 -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all"
gcc $FLAGS -I$L/include -I. -o build/test_logic test_logic.c $L/*.c -lm
./build/test_logic build/screens
gcc $FLAGS -I$M/include -I$L/include -I. -o build/test_decoder test_decoder.c $M/minimp3.c $M/mp3stream.c $L/mp3info.c -lm
./build/test_decoder
echo "ALL HOST TESTS PASSED"
