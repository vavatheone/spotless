#!/bin/sh
set -eu
: "${PS5_PAYLOAD_SDK:?Set PS5_PAYLOAD_SDK to the PS5 payload SDK}"
cd "$(dirname "$0")/../.."
out=experiments/ad-timing-v2/out
mkdir -p "$out"
cc="$PS5_PAYLOAD_SDK/bin/clang"
"$cc" -target x86_64-unknown-freebsd13.0 -c experiments/ad-timing-v2/entry.S -o "$out/entry.o"
"$cc" -target x86_64-unknown-freebsd13.0 -std=c11 -Os -Wall -Wextra -Werror \
  -fno-strict-aliasing -ffreestanding -fno-builtin -fno-stack-protector -fno-pic -fno-pie \
  -fno-asynchronous-unwind-tables -fno-unwind-tables -mno-red-zone -I tools \
  -c experiments/ad-timing-v2/observer.c -o "$out/observer.o"
"$PS5_PAYLOAD_SDK/bin/ld.lld" -m elf_x86_64 -nostdlib --defsym=SPOTLESS_STUB_BASE=0x59d000 \
  -T tools/http_trace_stub.ld --entry=spotless_ad_media_entry "$out/entry.o" "$out/observer.o" -o "$out/stub.elf"
test -z "$("$PS5_PAYLOAD_SDK/bin/llvm-nm" -u "$out/stub.elf")"
"$PS5_PAYLOAD_SDK/bin/llvm-objcopy" --only-section=.stub -O binary "$out/stub.elf" "$out/stub.bin"
test "$(wc -c < "$out/stub.bin")" -le 4096
python3 tools/embed_binary_header.py "$out/stub.bin" "$out/http_filter_stub.h"
cc="$PS5_PAYLOAD_SDK/bin/prospero-clang"
for mode in install restore; do
  flags="-DSPOTLESS_HTTP_TRACE -DSPOTLESS_HTTP_APPDATA"
  if [ "$mode" = restore ]; then flags="$flags -DSPOTLESS_HTTP_RESTORE"; fi
  "$cc" -std=c11 -Os -Wall -Wextra -Werror $flags -I payload -I "$out" \
    experiments/ad-timing-v2/installer.c -o "$out/Spotless-AdTimingV2-$mode.elf"
done
"$cc" -std=c11 -O2 -Wall -Wextra -Werror experiments/ad-timing-v2/copy_trace.c \
  -o "$out/Spotless-AdTimingV2-copy.elf"
