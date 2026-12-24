# PS5 11.60 playback investigation

Spotify 01.016.000 uses frontend `85582b5` and the CustomMusicCore backend. The frontend selection request can resolve while the actual song remains silent. The latest user test also showed rapid track changes followed by a Spotify ad. A resolved request does not establish playback or ad skipping.

## Findings

- The session-only frontend was restored from a validated original record before the selection diagnostic was added. The diagnostic preserves the original request promise and does not issue playback commands.
- The bounded state monitor observed both track and ad states. Its queue count stayed at zero in the samples. This is a limited view of one structure and does not establish the entire queue state.
- An HTTP result observer was installed and then restored. No readable numeric result trace was produced, including when checked through the application sandbox. This does not establish whether the network succeeded or failed.
- The current playback-event diagnostic observes the frontend's playback and initialization error handlers. It displays only a numeric code and a coarse component label for 15 seconds. The user must fully close and reopen Spotify to load it. It has not yet been verified on the live playback path.

## Files and rollback

The installed cache is backed up under `/data/spotless-playback-event/`. The matching restore is `/data/spotless-adskip-v20/Spotless-PlaybackEvent-restore.elf`. Launch it with the payload manager or Web File Manager, then fully close and reopen Spotify. It validates the saved records before restoring the preceding selection diagnostic. The previous diagnostic has its own `Spotless-SelectionDiagnostic-restore.elf` rollback to the session-only frontend. Native HTTP observer entry code was restored; inert code remains mapped until the backend exits.

## Rebuild locally

The build requires the locally obtained, digest-pinned frontend at `build/85582b5.js` and the PS5 payload SDK. From the repository root run the following in order.

```sh
python tools/stage_session_only.py
python tools/stage_selection_diagnostic.py
python tools/stage_playback_event.py
node --check build/016-playback-event/frontend/standalone/spotifytv.standalone.js
node --test tools/selection-observer.test.js tools/playback-event-observer.test.js
PS5_PAYLOAD_SDK=/path/to/ps5-payload-sdk sh tools/build_playback_event.sh
```

The build is a diagnostic. No ad-skipping release has been verified. Avoid publishing the cached Spotify frontend, account data, or console records.

## Follow-up with music playing

The user confirmed music played, followed by ads and a break of four ads. A read-only sample while music was playing showed the native ad flag set to 1 with a selected track. This flag cannot reliably identify the current audible ad. A later snapshot showed an ad state with an advance link to a track, while another snapshot had no validated advance path. A local metadata link does not establish that Spotify will accept a skip.

A reversible observer was added at the two pinned graph resolver call sites. Its synthetic ABI test passed, but no structural trace was captured during the observation window. The original calls were restored and a preflight confirmed both original calls. The playback-event and selection diagnostics were then rolled back to the session-only frontend. The currently running frontend may retain the diagnostic until Spotify is next fully closed and reopened. No ad-skipping behavior has been verified.

The topology sampler is `tools/probe_spotify_graph_topology.c`. It records only state kinds and validated edge indices. The resolver observer is built with `PS5_PAYLOAD_SDK=/path/to/sdk sh tools/build_graph_observe.sh`. Its matching restore is `Spotless-GraphObserveRestore.elf`. The sampler and observer do not request playback.
