# Ad timing probe v2

This is a separate, pass-through diagnostic prototype for PS5 Spotify
01.016.000. It does not replace audio, skip tracks, or change request contents.
The existing AdReplace v1 files and the supplied conversation export remain
unchanged.

The reported result is that each ad was audible for a few seconds. The v1
trace only counted saved and rewritten requests. It cannot establish when
audio started, whether a rewrite affected a particular ad, or why the initial
audio was audible. Buffering and late classification are possibilities that
remain unverified.

## What it measures

The probe records monotonic timestamps and the existing classifier's stage
mask at the native HTTP formatter. It stores no URLs, file IDs, audio, account
data, or track identifiers. It caps the trace at approximately 32 KiB.
The analyzer groups consecutive observations of selected-ad state and reports
the delay to the first ad-only-key match in each group.

These are formatter observations. They cannot measure audible onset, separate
consecutive ads without an intervening observed state, or establish that a
replacement would succeed. A missing event may reflect a path the formatter
does not observe. The probe does not run alongside v1 at the same hook site.

## Build and tests

From the repository root in the tested WSL environment, set
`PS5_PAYLOAD_SDK` to the SDK directory and run:

```sh
sh experiments/ad-timing-v2/build.sh
cc -std=c11 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -I tools \
  experiments/ad-timing-v2/observer.test.c -o /tmp/spotless-timing-v2-test
/tmp/spotless-timing-v2-test
python3 -m unittest discover -s experiments/ad-timing-v2 -p 'test_*.py' -v
```

The build produces separate install, restore, and validated-copy ELF files
under `out/`. The installer checks the pinned binary and hook page and refuses
an occupied page. It also requires `clock_gettime` to resolve in the target's
libkernel. That resolution has not been tested on the console.

## Deployment status

Nothing was uploaded or installed. Installing this probe changes the native
HTTP call site in the shared CustomMusicCore process and can affect other
clients. It requires the existing hook to be absent and the reserved page to be
clear. Do not overwrite or stack hooks. The matching restore restores the call
site and leaves inert code until the process exits. A full Spotify restart
clears that process state. Do not run a restore for a different build.

The copy utility accepts only the fixed timestamp and stage format and writes
`/data/spotless-ad-timing-v2/trace.log`. The console trace is append-only across
sessions, so use a fresh trace for each observation. Once a validated trace
has been copied locally, analyze it with
`python3 experiments/ad-timing-v2/analyze.py PATH_TO_TRACE`.

The host tests and SDK build passed. No audible improvement or live console
behavior has been verified.
