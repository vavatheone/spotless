# Spotless for Spotify 01.016.000 on PS5

This build targets PPSA05688 and only the Spotify TV frontend 85582b5.
Installation was verified on firmware 11.60 with nanoDNS enabled. The firmware
minimum in the package is 11.40. The frontend is downloaded separately and can
change independently of the app version. A different frontend needs its own build.

## Set up from scratch

1. Use a PS5 with a working ELF loader, a Spotify account and internet access.
   This release does not install a jailbreak. The tested setup used Payload
   Manager, PS5 Web File Manager and nanoDNS. No DNS settings were changed.
2. Get the **Spotless-11.60-01.016.000-85582b5.zip** from the
   [GitHub release](https://github.com/vavatheone/spotless/releases/tag/v0.1.0-fw11.60) and extract it. The GitHub-generated source archives do not include ELFs.
   Check the ELF hashes against SHA256SUMS before loading them.
3. If 01.016.000 is already installed, skip to step 5. Otherwise obtain your
   own copy of [Spotify PPSA05688, EU](https://prosperopatches.com/PPSA05688).
   Select **01.016.000**, dated July 15, 2025. Keep Piece 0, SC and CRC in
   one folder called `pieces` next to `merge_pkg.py`. Leave DP out.
4. Run the command below from the extracted directory with Python 3.9 or newer.
   Install the resulting PKG using your console's package installer. In PS5 Web
   File Manager, upload the merged file, select it and choose Install PKG.
   Verify the installed version. Avoid overwriting a newer app or clearing
   existing data without first considering loss of local sessions and backups.
5. Launch Spotify and leave the login screen open. Run **Spotless.elf** once
   with the loader. Wait for **UI patch installed** or **UI patch already
   installed**. Allow up to ten minutes on a fresh install.
6. Use Options → Close App, then reopen Spotify. Sign in with the on-screen
   code or Spotify Connect. Play a song and check the console audio. Use the
   app itself for sign-in. The system Music Sources link still opens Sony's flow.

### Prepare and verify the PKG

```text
pieces/EP4950-PPSA05688_00-SPOTIFYMUSIC0000.pkg
pieces/EP4950-PPSA05688_00-SPOTIFYMUSIC0000_sc.pkg
pieces/EP4950-PPSA05688_00-SPOTIFYMUSIC0000.crc
```

```sh
python merge_pkg.py pieces --output Spotify-01.016.000-MERGED.pkg --expect-version 01.016.000
```

From a repository checkout use `python tools/merge_pkg.py` with the same arguments.
The merger verified 641 CRC32C blocks and produced 42,008,576 bytes. Expected SHA-256
is `877b515ff30937bb8cce1834f808cb59f25ca0f4d21574f776e9650260bb3e9a`.
Stop if the version or hash differs. The merger joins the files without changing
their contents. Spotify and its frontend are not redistributed.

## What changed and how we tested it

The upstream 01.017.000 package requires firmware 12.00. The community build
in [issue 16](https://github.com/abhi245y/spotless/issues/16) expects frontend
`ad3ec52`. On our 11.60 console the 01.016.000 app loaded `85582b5`. The
watcher only recognizes exact asset names, so its waiting message can appear
even when all required downloads have finished.

We checked nanoDNS responses for tv.scdn.co and api-partner.spotify.com.
Both resolved. Spotify's backend was running and the diagnostic decoded nine
cache records. The new staging script targets the matching JS, vendor and CSS
assets, updates the minified module references and regenerates the edit table
with pinned input and output hashes. The upstream default build remains separate.
The watcher and diagnostic share the backend detection code.

The build passed 13 JavaScript, three builder and nine native tests. We reran
the nine native tests with address and undefined behavior sanitizers. The PS5
reported a successful install and saved both recovery records. We did not
test restore on the live console or independently confirm playback after restart.

If it stalls, run Spotify-Check.elf before opening Spotify. Read
`/data/spotless/startup.log` after 90 seconds. This diagnostic compares against
the older issue 16 version, so **other_js=1 example=85582b5** is expected here.
Zero DNS counts can mean cached answers. See the included Spotify-Check.md or
[diagnostic guide](https://github.com/vavatheone/spotless/blob/main/docs/spotify-check.md).
Keep pairing codes, cache contents and account details private.

## Using the installed copy

After the first successful installation, fully close Spotify and reopen it.
Use the normal Spotify pairing screen or Connect with your own account. Keep
pairing codes private. There is no need to run an ELF on every boot.

If reinstalling on the same supported version, open Spotify and let the login
screen load, then run Spotless.elf once. Wait for the installation notification.
Afterwards close and reopen Spotify. Check /data/spotless/watcher.log for errors.
If the frontend changes, keep the hash checks in place. A timeout can mean the
cache version is different even when DNS and the music backend are working.

## Undo

With Spotify open use the matching Spotless-Restore.elf once. Wait for the
restore confirmation and fully close and reopen the app. Keep the original.record,
patched.record and record-path files in /data/spotless on the console. They belong
to that installation. Do not copy them between consoles or upload them anywhere.

## Building the 85582b5 version

In the release ZIP, the Source folder contains the fork's default source and the staging script.
Run the following inside Source or at the root of a repository checkout with Python 3, Node, a C compiler and a configured
PS5 payload SDK. The script checks the downloaded source digest before generating
the variant and leaves the default build intact.

    mkdir -p build
    curl -fsS --compressed https://tv.scdn.co/ps5/v2/85582b5/js/spotifytv.js -o build/85582b5.js
    python3 tools/stage_85582b5.py
    cd build/016
    node --check frontend/standalone/spotifytv.standalone.js
    node --test frontend/standalone/test_patch.js
    python3 -m unittest discover -s frontend/standalone -p test_builder.py
    python3 -m unittest discover -s tests -p test_watcher.py
    sh tools/build_payload.sh

The two ELF files are written to build/016/payload. The original Spotify
package, downloaded JavaScript, and console records are excluded from the ZIP.
Based on abhi245y/spotless, fork vavatheone/spotless at ba6981d. See LICENSE.
