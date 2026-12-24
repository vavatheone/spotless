#!/bin/sh
set -eu
: "${PS5_PAYLOAD_SDK:?Set PS5_PAYLOAD_SDK}"
cd "$(dirname "$0")/.."
out=build/016-advance-observe
mkdir -p "$out"
cc="$PS5_PAYLOAD_SDK/bin/clang"
"$cc" -target x86_64-unknown-freebsd13.0 -c tools/advance_observe_entry.S -o "$out/entry.o"
"$cc" -target x86_64-unknown-freebsd13.0 -std=c11 -O2 -Wall -Wextra -Werror \
  -ffreestanding -fno-builtin -fno-stack-protector -fno-pic -fno-pie -fno-strict-aliasing \
  -fno-asynchronous-unwind-tables -fno-unwind-tables -mno-red-zone \
  -c tools/advance_observe_trace.c -o "$out/trace.o"
"$PS5_PAYLOAD_SDK/bin/ld.lld" -m elf_x86_64 -nostdlib --defsym=SPOTLESS_STUB_BASE=0x59f000 \
  -T tools/http_trace_stub.ld --entry=spotless_advance_observe_entry "$out/entry.o" "$out/trace.o" -o "$out/stub.elf"
test -z "$("$PS5_PAYLOAD_SDK/bin/llvm-nm" -u "$out/stub.elf")"
"$PS5_PAYLOAD_SDK/bin/llvm-objcopy" --only-section=.stub -O binary "$out/stub.elf" "$out/stub.bin"
test "$(wc -c < "$out/stub.bin")" -le 4096
python3 tools/embed_binary_header.py "$out/stub.bin" "$out/advance_stub.h"
cc="$PS5_PAYLOAD_SDK/bin/prospero-clang"
"$cc" -std=c11 -O2 -Wall -Wextra -Werror -I payload -I "$out" tools/native_advance_observe.c -o "$out/Spotless-AdvanceObserve.elf"
"$cc" -std=c11 -O2 -Wall -Wextra -Werror -DSPOTLESS_GRAPH_RESTORE -I payload -I "$out" tools/native_advance_observe.c -o "$out/Spotless-AdvanceObserveRestore.elf"
"$cc" -std=c11 -O2 -Wall -Wextra -Werror tools/copy_spotify_advance_observe.c -o "$out/Spotless-AdvanceObserveCopy.elf"
