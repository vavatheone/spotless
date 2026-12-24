#!/bin/sh
set -eu
: "${PS5_PAYLOAD_SDK:?Set PS5_PAYLOAD_SDK to the existing PS5 payload SDK}"
cd "$(dirname "$0")/.."
mkdir -p build/016-adskip-v16
cc="$PS5_PAYLOAD_SDK/bin/prospero-clang"
"$cc" -std=c11 -O2 -Wall -Wextra -Werror -I payload \
  tools/native_skip_hook.c -o build/016-adskip-v16/Spotless-Native-SkipHook.elf
"$cc" -std=c11 -O2 -Wall -Wextra -Werror -Wno-unused-function -I payload \
  -DSPOTLESS_NATIVE_RESTORE tools/native_skip_hook.c \
  -o build/016-adskip-v16/Spotless-Native-SkipRestore.elf
