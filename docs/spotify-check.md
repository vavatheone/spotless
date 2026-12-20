# Spotify Check for PS5

This diagnostic build targets the symptoms reported on firmware 11.60 with
Spotify PPSA05688 01.012.000 and nanoDNS. It was also tested with Spotify 01.016.000 on firmware 11.60. For that build, expect other_js=1 and example=85582b5.
It does not install Spotless, change Spotify, contact any server, or edit DNS
settings. It creates /data/spotless if needed and appends to startup.log there.

1. Keep nanoDNS running with your usual settings. Fully close Spotify. Wait
   for any running Spotless watcher to finish. Keep the existing cache and backups.
2. Run Spotify-Check.elf once through your usual loader. When prompted, open
   Spotify 01.012.000 and leave it open until the completion notification
   (about 90 seconds). If Spotify crashes, note its error code and let the
   check finish. Do not start Spotless or Restore during the check.
3. Copy the last section of /data/spotless/startup.log beginning with
   "--- Spotify startup check". Include what appeared on screen. No need to
   share your DNS log, pairing codes, account information or cache.

## Read the last run

Samples are taken at roughly 0, 5, 10, 15, 40, 65 and 90 seconds. Missing files
before you open Spotify are normal. Look for changes across samples.

- Records_errno=2 means the expected cache directory was absent at that moment.
  A versions list shows other numeric WebKit cache versions if visible.
  diskcache_errno=2 can also mean the app closed or uses a different path.
- salt=present checks the file type and length only. No salt value is read.
- files counts candidate records. decoded counts recognized format-16 metadata.
  read_errors or limited=1 means the scan was incomplete.
- ad3ec52 is the frontend expected by the issue 16 ZIP. js, vendor and css
  count records with matching names and space for nonempty bodies.
  A different example with js=0 suggests a frontend mismatch. Cached files can
  be stale. This check does not verify body hashes or establish patch compatibility.
- backend=undetected means the existing Spotless music service check did not
  pass. The service could be absent, stopped, or invisible to the check.
- DNS counts cover only new responses in the last 256 KiB of the default
  /data/nanodns/nanodns.log during the test. An override may redirect or block
  a host. An answer does not prove HTTPS succeeded. Empty IPv6 answers can be
  normal. Zero counts may reflect caching, quiet logging, another DNS path,
  a different log format, or no requests. Check repeated upstream failures.

## Rebuild and test from the source tree

With the PS5 payload SDK and its supported LLVM toolchain installed, run

    "$PS5_PAYLOAD_SDK/bin/prospero-clang" -std=c11 -O2 -Wall -Wextra -Werror -Wno-unused-function payload/diagnose.c -o Spotify-Check.elf
    python3 -m unittest discover -s tests -p test_diagnose.py -v

The host tests use synthetic fixtures. They do not test the console APIs.
The diagnostic uses the project's existing backend check and WebKit parser.
Source and binary are distributed under the included GPL license.
