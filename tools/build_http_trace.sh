#!/bin/sh
set -eu
: "${PS5_PAYLOAD_SDK:?Set PS5_PAYLOAD_SDK to the existing PS5 payload SDK}"
cd "$(dirname "$0")/.."
variant=${1:-data}
case "$variant" in
  data) out=build/016-adskip-v19; cflags=; ldflags=; installer_flags= ;;
  sandbox)
    out=build/016-adskip-v20
    cflags=-DSPOTLESS_TRACE_SANDBOX
    ldflags=--defsym=SPOTLESS_STUB_BASE=0x59e000
    installer_flags=-DSPOTLESS_HTTP_SANDBOX
    ;;
  appdata)
    out=build/016-adskip-v22
    cflags=-DSPOTLESS_TRACE_APPDATA
    ldflags=--defsym=SPOTLESS_STUB_BASE=0x59f000
    installer_flags=-DSPOTLESS_HTTP_APPDATA
    ;;
  *) echo "Use data, sandbox or appdata" >&2; exit 1 ;;
esac
mkdir -p "$out"
cc="$PS5_PAYLOAD_SDK/bin/clang"
"$cc" -target x86_64-unknown-freebsd13.0 -c tools/http_trace_entry.S -o "$out/entry.o"
"$cc" -target x86_64-unknown-freebsd13.0 -std=c11 -O2 -Wall -Wextra -Werror \
  $cflags -ffreestanding -fno-builtin -fno-stack-protector -fno-pic -fno-pie \
  -fno-asynchronous-unwind-tables -fno-unwind-tables -mno-red-zone \
  -c tools/http_trace_filter.c -o "$out/filter.o"
"$PS5_PAYLOAD_SDK/bin/ld.lld" -m elf_x86_64 -nostdlib $ldflags -T tools/http_trace_stub.ld \
  --entry=spotless_http_filter "$out/entry.o" "$out/filter.o" -o "$out/stub.elf"
test -z "$("$PS5_PAYLOAD_SDK/bin/llvm-nm" -u "$out/stub.elf")"
"$PS5_PAYLOAD_SDK/bin/llvm-objcopy" --only-section=.stub -O binary \
  "$out/stub.elf" "$out/stub.bin"
test "$(wc -c < "$out/stub.bin")" -le 4096
python3 tools/embed_binary_header.py "$out/stub.bin" "$out/http_filter_stub.h"
for mode in install restore; do
  flags="-DSPOTLESS_HTTP_TRACE $installer_flags"
  name=Spotless-HttpTraceBlock
  if [ "$mode" = restore ]; then
    flags="$flags -DSPOTLESS_HTTP_RESTORE"
    name=Spotless-HttpTraceRestore
  fi
  "$PS5_PAYLOAD_SDK/bin/prospero-clang" -std=c11 -O2 -Wall -Wextra -Werror \
    $flags -I payload -I "$out" tools/native_http_filter.c -o "$out/$name.elf"
done
if [ "$variant" = appdata ]; then
  "$PS5_PAYLOAD_SDK/bin/prospero-clang" -std=c11 -O2 -Wall -Wextra -Werror \
    -I payload tools/probe_spotify_ad_state.c -o "$out/Spotless-AdStateProbe.elf"
  "$PS5_PAYLOAD_SDK/bin/prospero-clang" -std=c11 -O2 -Wall -Wextra -Werror \
    -DSPOTLESS_AD_STATE_DETAIL -I payload tools/probe_spotify_ad_state.c \
    -o "$out/Spotless-AdStateDetail.elf"
fi
