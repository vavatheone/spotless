# Ad mute v2

This separate experimental variant mutes the local Spotify player when the
frontend reports an ad and restores the previous volume when the ad state ends.
It leaves the native AdReplace v1 files untouched. It starts from the verified
session-only frontend, so it does not include the audio-swap hook.

The controller requires a known local volume before muting. It serializes
volume commands and preserves an observed intervening nonzero volume change.
It does not issue playback or media-download commands. It cannot shorten the
ad break, and audio can remain audible until the frontend reports the ad.
Volume restoration can fail if the bridge or frontend stops responding.

## Outputs

The SDK build creates `out/Spotless-AdMuteV2-install.elf` and
`out/Spotless-AdMuteV2-restore.elf`, along with the frontend and manifest.
The installer uses the existing pinned cache validation and backup logic.
It expects the original Spotify cache or its own installed version. It does
not migrate the session-only or AdReplace cache in place. The matching
restore returns its own installation to the original cache.

Build from the repository root with `PS5_PAYLOAD_SDK` set.

```sh
sh experiments/ad-mute-v2/build.sh
node --check experiments/ad-mute-v2/out/spotifytv.ad-mute-v2.js
node --test experiments/ad-mute-v2/controller.test.js
```

The build requires the existing verified `build/016` session-only staging
files. No payload was uploaded or installed. The generated frontend passed
syntax checking and the controller passed host tests. The native volume range,
event timing, and actual console behavior remain unverified. Installing would
change the cached frontend and should be treated as a separate live experiment.
