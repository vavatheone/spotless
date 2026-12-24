# PS5 ad skipping investigation

## Status

No build has been confirmed to skip Spotify ads. The investigation targets
PPSA05688 01.016.000, frontend 85582b5, on firmware 11.60. Treat the ad related
payloads as experiments; the [installation guide](spotify-016.md) covers the
separate session patch.

The v22 HTTP hook installed and was then restored. It produced no request trace
records during observation. The restore log confirmed the original formatter
call was restored; inert code remains in the running process until it exits.
The existing v16 skip check patch was present before this investigation and was
left in place. Fully closing and reopening Spotify clears process memory patches.

## Findings

- Previous frontend Next and seek requests were acknowledged, but the ad
  continued. The frontend reported no queued song in some attempts.
- A read-only native snapshot found `is_ad_playing=1`, a ready state, one skip
  slot with bit 8 set, and `ad_disallow_bit=0`. The v16 patch was present. These
  are state values, not proof of audible playback or server acceptance.
- The local skip check therefore had no ad restriction bit to remove at that
  instant. A server or player state decision may still prevent a transition.
- A separate read of the native track playback list found zero entries and
  index zero while the ad flag was set. This list is used by the native track
  selection code. The snapshot does not establish why it was empty.
- Spotify documents the ad restriction as mask 8 (bit 3) and the no-next-track
  restriction as value 32. The native snapshot showed zero for the restriction
  field. Spotify notes that a skip can fail or have no effect when restrictions
  apply. See [Connect basics](https://developer.spotify.com/partner/documentation/commercial-hardware/implementation/guides/connect-basics)
  and the [eSDK reference](https://developer.spotify.com/business/documentation/commercial-hardware/implementation/reference/3.205).
- The `spotify:ad:` and `is_ad_playing` references examined in the native binary
  were used in telemetry serialization. Altering those fields alone does not
  establish that audio stops.
- [EeveeSpotifyReincarnated](https://github.com/SideloadLabs/EeveeSpotifyReincarnated)
  modifies user data responses on iOS. Its platform hooks do not directly map
  to the PS5 native player. The PS5 frontend product callback refreshes the
  session; changing its displayed product is not evidence of a playback change.
- The v21 frontend request filter was built and checked offline, but was not
  installed. It can reject selected API requests; the audio path has not been
  shown to use those requests. Do not treat it as a working release.

## Diagnostics and recovery

The PS5 Web File Manager can list and launch ELFs over the console's local
address. The Payload Manager is on port 8084 in the tested setup; Web File
Manager was on port 8888. Use the actual addresses on your network. The v22
installer and matching restore are in `/data/spotless-adskip-v20/`; the
installer writes its status to `/data/spotless-adskip-v22/http-filter.log`.
The restore checks the pinned code and restores the original call without
clearing potentially executing instructions. Do not run these on another
Spotify build. A process restart removes the native hook.

`Spotless-AdStateProbe.elf` samples the telemetry flag for up to ten minutes.
`Spotless-AdStateDetail.elf` takes a read only snapshot of the local skip
prechecks. Its output is under `/data/spotless-adskip-v22/`. The probes do not
start playback or read credentials. The HTTP trace records only bounded host and
path information and omits query strings and headers. A missing trace does not
prove that no ad traffic exists.

`Spotless-PlaybackMonitor-v22.elf` samples the ad flag and local playback list
size for up to ten minutes. It records changes in `playback-state-trace.log` in
the same directory and reads no track identifiers. The source is
`tools/monitor_spotify_playback_state.c`.

## Build

With the PS5 payload SDK configured:

```sh
PS5_PAYLOAD_SDK=/path/to/ps5-payload-sdk sh tools/build_http_trace.sh appdata
```

The output is in `build/016-adskip-v22/`. Host checks cover request classification
and trace redaction. Successful compilation and installation do not demonstrate
ad skipping. Verification still requires observing an actual ad break and the
subsequent player state on the console.


## Native state graph experiment

A later read-only snapshot taken while the user reported two ads contained
four states and four tracks. The selected state (index 2) had a
`spotify:ad:` URI prefix and its advance link pointed to state 3, whose URI
had a `spotify:track:` prefix. There were no incoming forward links to the ad
in that snapshot. An earlier snapshot had eight track states and no ad states.
These observations describe local metadata only. The telemetry ad flag was
also set in the earlier snapshot, so it is insufficient to identify the
selected ad by itself.

The first graph experiment rewrote forward links that led into ads. Its local
dry run made zero changes on the observed ad graph because selection entered
the ad directly. The second experiment instead checks the incoming state
reference used by the native selector. It changes the local reference index
only when the referenced state has the ad URI prefix and a validated advance
path reaches a track. Unknown types, broken links, cycles and missing targets
are left alone. No account data or server acknowledgements are changed.

The candidate is `build/016-adskip-graph-v2/Spotless-GraphExperimental.elf`.
It is **unverified and has not been installed**. The candidate and restore
were copied to `/data/spotless-adskip-v20/` on the console as
`Spotless-GraphExperimental-v2-UNVERIFIED.elf` and
`Spotless-GraphRestore-v2.elf`. Their SHA-256 hashes were verified after
upload. A read-only preflight on the current Spotify process validated the
pinned text, both original calls and the empty reserved page. This only
establishes installation prerequisites. The matching
`Spotless-GraphRestore.elf` restores the two patched calls and leaves the
stub in place until Spotify exits. The installer checks the pinned text hash
and requires an empty reserved page. An earlier HTTP experiment can leave
that page occupied until Spotify fully exits. Do not overwrite an occupied
page or use these payloads on a different application build.

The local reference change may be ignored or rejected by the server, or the
incoming reference may not be populated at the interception point. The
experiment has not demonstrated an audible ad skip. The PS5 self-test uses
synthetic data and does not access Spotify. A read-only graph dry run copies
the graph locally and can replay the selected ad as an incoming reference.
Its replay result does not prove that the live hook receives that reference.
The bounded monitor stops after capturing an ad or after ten minutes.

### Rebuild and verify

With the PS5 payload SDK configured, run
```sh
PS5_PAYLOAD_SDK=/path/to/ps5-payload-sdk sh tools/build_state_graph_filter.sh
cc -std=c11 -O2 -Wall -Wextra -Werror -fno-strict-aliasing \
  tools/state_graph_filter.test.c -o /tmp/spotless-graph-test
/tmp/spotless-graph-test
cc -std=c11 -O2 -Wall -Wextra -Werror \
  tools/state_graph_entry.test.c tools/state_graph_entry.S -o /tmp/spotless-entry-test
/tmp/spotless-entry-test
```

The build also produces `Spotless-GraphSelfTest.elf` and the read-only
`probe_spotify_graph_dryrun.elf` and `monitor_spotify_graph_dryrun.elf`.
The monitor writes `/data/spotless-adskip-v22/graph-monitor.log` and its
snapshot writes `graph-dryrun.log` in the same directory. The installer and
restore log to `/data/spotless-adskip-graph/`. A full Spotify process restart
clears native memory patches. The separate session patch is managed by the
installation guide.

The [EeveeSpotifyReincarnated](https://github.com/SideloadLabs/EeveeSpotifyReincarnated)
approach informed the investigation of client-side response handling. Its iOS
hooks and user response fields do not establish that the PS5 native player
accepts an altered state reference. A successful install or synthetic test
does not establish ad skipping.
### Waiting for the Spotify process

The v2 installation attempt reported `Pinned Spotify process unavailable.
No changes made.` A later read-only target probe found one active
CustomMusicCore process with the expected eboot base. The reason for the
earlier unavailability was not established.

`Spotless-GraphExperimental-v3-WAIT-UNVERIFIED.elf` waits up to 120 seconds
for the pinned process and eboot handle before performing the same checked
installation as v2. It remains unverified for actual ad skipping. It is
available on the Desktop and was copied to `/data/spotless-adskip-v20/` on
the console. After sending it, open Spotify within the waiting period.
Check `/data/spotless-adskip-graph/install.log` for the result. The matching
restore remains `Spotless-GraphRestore-v2.elf`; fully closing Spotify also
clears the process patch. A timeout or failed preflight makes no changes.
### Live test of the waiting installer

The v3 installer found Spotify and installed the graph hook. The user
reported that ad 1 of 2 was still visible. A read-only snapshot at that time
showed three states, all ad URI prefixes, with no reachable track through the
selected state's advance link. The local dry run made no redirect. A later
sample showed track states again. The incoming reference was `-1` in the
snapshot, which does not establish its value at the hook's invocation.

The matching restore was run and a read-only preflight confirmed both
original calls were restored. The inert stub remains until Spotify exits.
The experiment did not demonstrate ad skipping. The transition monitor
`tools/monitor_spotify_graph_transitions.c` records only structural counts
and URI categories for up to 120 seconds in
`/data/spotless-adskip-graph/transitions.log`.