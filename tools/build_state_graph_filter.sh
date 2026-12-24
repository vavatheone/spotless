#!/bin/sh
set -eu
: "${PS5_PAYLOAD_SDK:?Set PS5_PAYLOAD_SDK to the existing PS5 payload SDK}"
cd "$(dirname "$0")/.."
out=build/016-adskip-graph-v2
mkdir -p "$out"
cc="$PS5_PAYLOAD_SDK/bin/clang"
"$cc" -target x86_64-unknown-freebsd13.0 -c tools/state_graph_entry.S -o "$out/entry.o"
"$cc" -target x86_64-unknown-freebsd13.0 -std=c11 -O2 -Wall -Wextra -Werror \
  -ffreestanding -fno-builtin -fno-stack-protector -fno-pic -fno-pie \
  -fno-strict-aliasing -fno-asynchronous-unwind-tables -fno-unwind-tables -mno-red-zone \
  -c tools/state_graph_stub.c -o "$out/filter.o"
"$PS5_PAYLOAD_SDK/bin/ld.lld" -m elf_x86_64 -nostdlib --defsym=SPOTLESS_STUB_BASE=0x59f000 \
  -T tools/http_trace_stub.ld --entry=spotless_graph_entry "$out/entry.o" "$out/filter.o" -o "$out/stub.elf"
test -z "$("$PS5_PAYLOAD_SDK/bin/llvm-nm" -u "$out/stub.elf")"
"$PS5_PAYLOAD_SDK/bin/llvm-objcopy" --only-section=.stub -O binary "$out/stub.elf" "$out/stub.bin"
python3 tools/embed_binary_header.py "$out/stub.bin" "$out/graph_stub.h"
cc="$PS5_PAYLOAD_SDK/bin/prospero-clang"
"$cc" -std=c11 -O2 -Wall -Wextra -Werror -I payload -I "$out" tools/native_state_graph_filter.c -o "$out/Spotless-GraphExperimental.elf"
"$cc" -std=c11 -O2 -Wall -Wextra -Werror -DSPOTLESS_GRAPH_WAIT -I payload -I "$out" tools/native_state_graph_filter.c -o "$out/Spotless-GraphExperimental-v3-WAIT-UNVERIFIED.elf"
"$cc" -std=c11 -O2 -Wall -Wextra -Werror -Wno-unused-function -DSPOTLESS_GRAPH_PREFLIGHT -I payload -I "$out" tools/native_state_graph_filter.c -o "$out/Spotless-GraphPreflight.elf"
"$cc" -std=c11 -O2 -Wall -Wextra -Werror -DSPOTLESS_GRAPH_RESTORE -I payload -I "$out" tools/native_state_graph_filter.c -o "$out/Spotless-GraphRestore.elf"

"$cc" -std=c11 -O2 -Wall -Wextra -Werror -fno-strict-aliasing \
  tools/ps5_state_graph_selftest.c -o "$out/Spotless-GraphSelfTest.elf"

for probe in probe_spotify_state_machine_shape probe_spotify_graph_dryrun monitor_spotify_graph_dryrun; do
  "$cc" -std=c11 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -I payload \
    "tools/$probe.c" -o "$out/$probe.elf"
done
"$cc" -std=c11 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -I payload \
  tools/monitor_spotify_graph_transitions.c -o "$out/Spotless-GraphTransitions.elf"