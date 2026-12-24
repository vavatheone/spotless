#!/bin/sh
set -eu
: "${PS5_PAYLOAD_SDK:?Set PS5_PAYLOAD_SDK}"
cd "$(dirname "$0")/.."
out=build/016-ad-swap
mkdir -p "$out"
cc="$PS5_PAYLOAD_SDK/bin/clang"
"$cc" -target x86_64-unknown-freebsd13.0 -c tools/http_ad_media_entry.S -o "$out/entry.o"
"$cc" -target x86_64-unknown-freebsd13.0 -std=c11 -Os -Wall -Wextra -Werror \
  -fno-strict-aliasing -ffreestanding -fno-builtin -fno-stack-protector -fno-pic -fno-pie \
  -fno-asynchronous-unwind-tables -fno-unwind-tables -mno-red-zone \
  -c tools/http_ad_replace.c -o "$out/trace.o"
"$PS5_PAYLOAD_SDK/bin/ld.lld" -m elf_x86_64 -nostdlib --defsym=SPOTLESS_STUB_BASE=0x59d000 \
  -T tools/http_trace_stub.ld --entry=spotless_ad_media_entry "$out/entry.o" "$out/trace.o" -o "$out/stub.elf"
test -z "$("$PS5_PAYLOAD_SDK/bin/llvm-nm" -u "$out/stub.elf")"
"$PS5_PAYLOAD_SDK/bin/llvm-objcopy" --only-section=.stub -O binary "$out/stub.elf" "$out/stub.bin"
test "$(wc -c < "$out/stub.bin")" -le 4096
python3 tools/embed_binary_header.py "$out/stub.bin" "$out/http_filter_stub.h"
cc="$PS5_PAYLOAD_SDK/bin/prospero-clang"
"$cc" -std=c11 -Os -Wall -Wextra -Werror -DSPOTLESS_HTTP_TRACE -DSPOTLESS_HTTP_APPDATA -DSPOTLESS_WAIT_PROCESS \
  -I payload -I "$out" tools/native_ad_replace.c -o "$out/Spotless-AdSwap.elf"
"$cc" -std=c11 -Os -Wall -Wextra -Werror -DSPOTLESS_HTTP_TRACE -DSPOTLESS_HTTP_APPDATA -DSPOTLESS_HTTP_RESTORE \
  -I payload -I "$out" tools/native_ad_replace.c -o "$out/Spotless-AdSwapRestore.elf"
"$cc" -std=c11 -O2 -Wall -Wextra -Werror tools/copy_spotify_ad_replace.c -o "$out/Spotless-AdSwapCopy.elf"
