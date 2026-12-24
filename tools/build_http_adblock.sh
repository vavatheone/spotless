#!/bin/sh
set -eu
: "${PS5_PAYLOAD_SDK:?Set PS5_PAYLOAD_SDK to the existing PS5 payload SDK}"
cd "$(dirname "$0")/.."
out=build/016-adskip-v18
mkdir -p "$out"

"$PS5_PAYLOAD_SDK/bin/clang" -target x86_64-unknown-freebsd13.0 -c \
  tools/http_filter_stub.S -o "$out/http_filter_stub.o"
"$PS5_PAYLOAD_SDK/bin/ld.lld" -m elf_x86_64 -nostdlib \
  --entry=spotless_http_filter -Ttext=0x59d000 \
  -o "$out/http_filter_stub.elf" "$out/http_filter_stub.o"
"$PS5_PAYLOAD_SDK/bin/llvm-objcopy" --only-section=.text -O binary \
  "$out/http_filter_stub.elf" "$out/http_filter_stub.bin"
python3 tools/embed_binary_header.py "$out/http_filter_stub.bin" \
  "$out/http_filter_stub.h"

"$PS5_PAYLOAD_SDK/bin/prospero-clang" -std=c11 -O2 -Wall -Wextra -Werror \
  -I payload -I "$out" tools/native_http_filter.c \
  -o "$out/Spotless-HttpAdBlock.elf"
"$PS5_PAYLOAD_SDK/bin/prospero-clang" -std=c11 -O2 -Wall -Wextra -Werror \
  -DSPOTLESS_HTTP_RESTORE -I payload -I "$out" tools/native_http_filter.c \
  -o "$out/Spotless-HttpRestore.elf"
