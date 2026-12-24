# Spotify PS5 ad media experiment

This experiment targets Spotify 01.016.000, frontend 85582b5, on the PS5 11.60 installation examined here. It is unverified for ad skipping. Do not use it on a different build.

## Findings

The previous queue and state graph experiments did not skip the reported ads. A read-only native HTTP observer reached the formatter and saw the generic audio path. The earlier ad-endpoint filter did not identify that traffic.

A bounded read-only correlation matched an audio file-key fingerprint to a selected `spotify:ad:` entry. Ordinary `spotify:track:` entries also matched their own file keys. A separate layout check found the 20-byte key at offset `0x294` in both entry types. The logs contain counts and offsets, not URLs, credentials, audio or raw file keys.

## Candidate behavior

The native guard checks the pinned local metadata for the exact key in an `audio/<40 hex digits>` request. It returns an error at the HTTP formatter only for a key identified as an ad and not also identified as a track. Unknown layouts and unmatched keys pass through. The guard makes no playback commands or account changes.

It is unknown whether Spotify advances after the error, retries the ad, or stops playback. A matching key and successful installation do not establish ad skipping. This is an experimental test build.

## Test

1. Fully close Spotify on the PS5 and reopen it. This clears earlier in-memory hooks and their reserved pages.
2. Launch `Spotless-AdMedia-v2-UNVERIFIED.elf` using the payload manager. The copy on the console is in `/data/spotless-adskip-v20/`. A desktop copy can also be sent with the payload manager.
3. Check `/data/spotless-ad-media/install.log` in Web File Manager. The installer refuses an unexpected build or occupied code page. If it refuses, do not force it.
4. Use Spotify normally and observe an ad break. Record whether the ad plays, retries, becomes silent, or music resumes. Check another break before calling it successful.
5. To undo the guard, launch `Spotless-AdMediaRestore-v2.elf` or fully close Spotify. The restore leaves inert code until the process exits.

The test files have the following SHA-256 values.

- `Spotless-AdMedia-v2-UNVERIFIED.elf` - `954d4503c23d493f10cd7084b0cf3014044220eaee7596105a19167e8692d36d`
- `Spotless-AdMediaRestore-v2.elf` - `ccbe991869c609b12447120d4c9d370c5371731995ceeca60ca42c349f523a29`

## Build and tests

Set `PS5_PAYLOAD_SDK` to the PS5 payload SDK root and run `sh tools/build_ad_media.sh` under Linux or WSL. The output is in `build/016-ad-media/`.

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -fno-strict-aliasing tools/ad_media_match.test.c -o /tmp/ad-media-match-test
/tmp/ad-media-match-test
cc -std=c11 -O2 -Wall -Wextra -Werror tools/ad_media_entry.test.c tools/ad_media_invoke.test.S tools/http_ad_media_entry.S -o /tmp/ad-media-entry-test
/tmp/ad-media-entry-test
```

These synthetic tests cover matching, shared keys, malformed paths, unknown counts, and the entry wrapper. They do not test Spotify's response to a rejected request.
