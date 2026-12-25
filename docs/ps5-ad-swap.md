# Spotify PS5 Ad Audio Replacement

## What it does

Replaces advertisement audio with music audio in Spotify's native player on
PS5 (firmware 11.60, Spotify 01.016.000, frontend 85582b5).

When an ad break starts, the player still shows the advertisement on screen,
but the sound is the last song that played. Each ad slot lasts a few seconds
(a fixed player timeout) and then advances to the next track. Result: no ad
audio is heard.

## How it works

Spotify's native player (CustomMusicCore / eboot2.bin) fetches every audio
file as `audio/<40 hex file id>`. Advertisements are identifiable from the
player's own queue metadata: their track entries have `spotify:ad:` URIs and
their file keys match only ad entries.

The patch hooks the HTTP formatter at `eboot2.bin+0xa1811` (callsite of
`httpio_format_request_header`). When an advertisement's audio is requested,
it rewrites the 40 hexadecimal characters of the file id in the request
string to the id of the most recently requested music track. The request
succeeds normally with music audio instead of ad audio.

The patch also remembers the last music file id in writable storage inside
its own image (the installer maps the reserved page read/write/execute).

## Files

| File | Purpose |
|---|---|
| `tools/http_ad_replace.c` | The patch stub (freestanding x86-64, runs inside the player) |
| `tools/native_ad_replace.c` | Installer: validates the pinned build, stages the stub, patches the callsite |
| `tools/build_ad_swap.sh` | Build script (produces 3 ELFs) |
| `tools/ad_replace.test.c` | Host tests for the matching logic |
| `tools/copy_spotify_ad_replace.c` | Log reader (activity counts + stage codes) |
| `tools/select_observe_entry.S` | Entry stub (reused, ABI-tested for stack alignment) |

## Build

Requires the PS5 payload SDK (prospero-clang, clang, ld.lld).

```sh
PS5_PAYLOAD_SDK=/path/to/ps5-payload-sdk sh tools/build_ad_swap.sh
```

Output in `build/016-ad-swap/`:
- `Spotless-AdSwap.elf` — installer (waits up to 120 s for Spotify to open)
- `Spotless-AdSwapRestore.elf` — removes the patch
- `Spotless-AdSwapCopy.elf` — reads activity counts and stage log

## Install

1. Open Spotify on the PS5.
2. Launch `Spotless-AdSwap.elf` with Payload Manager or an ELF loader.
3. The installer waits for the Spotify player process, verifies the pinned
   build, stages the stub, and patches the callsite.
4. Play at least one song before the first ad break (so the patch has a
   music file id to use).

The patch is in-memory only. It is cleared when Spotify closes or the
console reboots. Re-launch the ELF after each restart.

## Restore

Launch `Spotless-AdSwapRestore.elf`, or fully close Spotify.

## Verification

Host tests: `cc -std=c11 -O2 -Wall -Wextra -Werror -fno-strict-aliasing tools/ad_replace.test.c -o /tmp/ar-test && /tmp/ar-test`

Live verification: the patch logged 12 music requests saved and 3 ad requests
replaced in the first test, then 142 music and 114 ad in the second. User
confirmed ads play as ~3 seconds of silence and then skip to the next song.

## Limitations

- Ads still appear on screen during the break.
- Each ad slot lasts a few seconds (fixed player timeout, not controllable).
- The patch must be re-applied after every Spotify restart or console reboot.
- Ad-break size (number of ads) is chosen by Spotify's server and varies.
- Requires the session patch (`/data/spotless/`) for Spotify to work without PSN.

## Related

- `docs/ps5-adskip-investigation.md` — full investigation history
- `docs/ps5-ad-media-experiment.md` — earlier ad-media guard experiment
- `AGENTS.md` — investigation handoff notes (items 21-27)