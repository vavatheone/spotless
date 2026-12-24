#!/bin/sh
set -eu
: "${PS5_PAYLOAD_SDK:?Set PS5_PAYLOAD_SDK}"
cd "$(dirname "$0")/.."
for mode in preflight install restore; do
  case "$mode" in
    preflight) flag=-DSPOTLESS_SELECTION_PREFLIGHT ;;
    install) flag= ;;
    restore) flag=-DSPOTLESS_SELECTION_RESTORE ;;
  esac
  "$PS5_PAYLOAD_SDK/bin/prospero-clang" -std=c11 -O2 -Wall -Wextra -Werror \
    -Wno-unused-function $flag -I build/016-selection-diag/payload tools/recover_selection_diagnostic.c \
    -o "build/016-selection-diag/Spotless-SelectionDiagnostic-$mode.elf"
done
