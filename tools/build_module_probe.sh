#!/bin/sh
set -eu
: "${PS5_PAYLOAD_SDK:?Set PS5_PAYLOAD_SDK to the existing PS5 payload SDK}"
cd "$(dirname "$0")/.."
mkdir -p build/016-adskip-v17
"$PS5_PAYLOAD_SDK/bin/prospero-clang" -std=c11 -O2 -Wall -Wextra -Werror -I payload \
  tools/probe_spotify_modules.c -o build/016-adskip-v17/Spotless-ModuleProbe.elf
