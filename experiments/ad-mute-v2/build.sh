#!/bin/sh
set -eu
: "${PS5_PAYLOAD_SDK:?Set PS5_PAYLOAD_SDK}"
cd "$(dirname "$0")/../.."
python3 experiments/ad-mute-v2/payload.py
out=experiments/ad-mute-v2/out
for mode in install restore; do
  flag=
  if [ "$mode" = restore ]; then flag=-DSPOTLESS_RESTORE; fi
  "$PS5_PAYLOAD_SDK/bin/prospero-clang" -std=c11 -O2 -Wall -Wextra -Werror \
    -Wno-unused-function $flag -I payload "$out/payload/watcher.c" \
    -o "$out/Spotless-AdMuteV2-$mode.elf"
done
for mode in preflight install restore; do
  flag=
  if [ "$mode" = preflight ]; then flag=-DSPOTLESS_MUTE_PREFLIGHT; fi
  if [ "$mode" = restore ]; then flag=-DSPOTLESS_MUTE_RESTORE; fi
  "$PS5_PAYLOAD_SDK/bin/prospero-clang" -std=c11 -O2 -Wall -Wextra -Werror \
    -Wno-unused-function $flag -I payload experiments/ad-mute-v2/migrate.c \
    -o "$out/Spotless-AdMuteV2-migrate-$mode.elf"
done
