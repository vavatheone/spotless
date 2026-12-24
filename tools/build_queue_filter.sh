#!/bin/sh
set -eu
: "${PS5_PAYLOAD_SDK:?Set PS5_PAYLOAD_SDK}"
cd "$(dirname "$0")/.."
out=build/016-queue-filter
mkdir -p "$out"
cc="$PS5_PAYLOAD_SDK/bin/clang"
"$cc" -target x86_64-unknown-freebsd13.0 -c tools/queue_filter_entry.S -o "$out/entry.o"
"$cc" -target x86_64-unknown-freebsd13.0 -std=c11 -O2 -Wall -Wextra -Werror \
  -ffreestanding -fno-builtin -fno-stack-protector -fno-pic -fno-pie -fno-strict-aliasing \
  -fno-asynchronous-unwind-tables -fno-unwind-tables -mno-red-zone \
  -c tools/queue_filter_trace.c -o "$out/trace.o"
"$PS5_PAYLOAD_SDK/bin/ld.lld" -m elf_x86_64 -nostdlib --defsym=SPOTLESS_STUB_BASE=0x59f000 \
  -T tools/http_trace_stub.ld --entry=spotless_queue_filter_entry "$out/entry.o" "$out/trace.o" -o "$out/stub.elf"
test -z "$("$PS5_PAYLOAD_SDK/bin/llvm-nm" -u "$out/stub.elf")"
"$PS5_PAYLOAD_SDK/bin/llvm-objcopy" --only-section=.stub -O binary "$out/stub.elf" "$out/stub.bin"
test "$(wc -c < "$out/stub.bin")" -le 4096
python3 tools/embed_binary_header.py "$out/stub.bin" "$out/queue_filter_stub.h"
cc="$PS5_PAYLOAD_SDK/bin/prospero-clang"
"$cc" -std=c11 -O2 -Wall -Wextra -Werror -I payload -I "$out" tools/native_queue_filter.c -o "$out/Spotless-QueueFilter-v1-UNVERIFIED.elf" \
  -DSPOTLESS_GRAPH_RESTORE 2>/dev/null || true
# build installer from native_graph_observe.c template with substitutions
sed -e 's#0x59f000#0x59f000#g' \
    -e 's#Spotless-GraphObserve#Spotless-QueueFilter#g' \
    -e 's#/data/spotless-graph-observe#/data/spotless-queue-filter#g' \
    -e 's#0x4923e6#0x49203e#g' -e 's#0x4924f8#0x49a29c#g' \
    -e 's#0x496f70#0x499320#g' \
    -e 's#{0xe8, 0x85, 0x4b, 0x00, 0x00}, {0xe8, 0x73, 0x4a, 0x00, 0x00}#{0xe8, 0xdd, 0x72, 0x00, 0x00}, {0xe8, 0x7f, 0xf0, 0xff, 0xff}#' \
    -e 's#graph_stub.h#queue_filter_stub.h#g' \
    -e 's#spotless_graph_observe_entry#spotless_queue_filter_entry#g' \
    -e 's#spotless_graph_observe#spotless_queue_filter#g' \
    -e 's#spotless_http_stub#spotless_http_stub#g' \
    tools/native_graph_observe.c > "$out/native_queue_filter.c"
"$cc" -std=c11 -O2 -Wall -Wextra -Werror -I payload -I "$out" "$out/native_queue_filter.c" -o "$out/Spotless-QueueFilter-v1-UNVERIFIED.elf"
"$cc" -std=c11 -O2 -Wall -Wextra -Werror -DSPOTLESS_GRAPH_RESTORE -I payload -I "$out" "$out/native_queue_filter.c" -o "$out/Spotless-QueueFilterRestore-v1.elf"
"$cc" -std=c11 -O2 -Wall -Wextra -Werror tools/copy_spotify_queue_filter.c -o "$out/Spotless-QueueFilterCopy.elf"
