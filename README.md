# Rally Suite

A free plugin for OBS Studio that adds a **Rally Suite** dock: go live on several platforms at once from inside OBS.
Made by [Rally](https://costachat.gg). Rally isn't affiliated with or endorsed by the OBS Project.

**Stream keys stay on your PC.** The plugin never sends them anywhere except to the platform you're streaming to.

## What it does (v0.1)
- **Multistream:** add YouTube, Kick, Twitch, Facebook or any RTMP/RTMPS server alongside your main OBS stream.
- **One tile per platform:** on/off switch, live bitrate and uptime, plus a tile for your main OBS stream.
- **Shares your encoder by default:** extra platforms cost no extra CPU or GPU. Optionally give one its own encoder and bitrate.
- **Go live with OBS:** every platform starts and stops with OBS's Start Streaming button.
- **Clear problems:** if a platform stops, the dock says why ("Kick refused the stream key") and that your main stream is fine. Platforms reconnect on their own, up to 20 tries.
- **Docks tab:** points to your Rally docks. Connecting your Rally account from inside OBS is coming next.
- **Update notice:** once a day the dock asks GitHub for the latest Rally Suite version number and shows "Rally Suite X is out" with a **Get it** button that opens the official Releases page. It never downloads or installs anything, sends nothing about you, and can be turned off in the Docks tab.

## Requirements
- OBS Studio 31.1 or newer, 64-bit
- Windows 10/11, macOS 12+, or Ubuntu 24.04

## Install
Download **only** from this repository's [Releases](https://github.com/Dkcostaa/rally-suite-obs/releases) page or the link on costachat.gg.
Check the SHA-256 checksum listed with each release. Each release also has a build-provenance attestation proving it was built from this code by GitHub Actions.

## Before you multistream
Each platform has its own rules about streaming to other services at the same time, and some partner agreements limit it.
Check your platforms' current rules before you turn on more than one.

## Security
See [SECURITY.md](SECURITY.md). What the plugin promises:
- stream keys are stored only in OBS's settings folder for your user, hidden in the dialog by default, and never logged
- one network request only: the once-a-day version check to this repo's public release page (can be turned off)
- no open network ports, no other programs run, no self-updater
- every server address and key is checked before use; plain `rtmp://` gets a warning

These promises are enforced by `tests/guards.mjs` and `tests/validation.cpp` on every change.

## Build from source
Uses the official [obs-plugintemplate](https://github.com/obsproject/obs-plugintemplate) build system.

```bash
# Ubuntu 24.04
sudo apt install cmake ninja-build libobs-dev qt6-base-dev libsimde-dev
cmake --preset ubuntu-x86_64
cmake --build --preset ubuntu-x86_64
```

Windows (`windows-x64` preset) and macOS (`macos` preset) download OBS sources and dependencies automatically, as set in `buildspec.json`.
Every push builds all three in GitHub Actions; version tags (`0.1.0`) create a draft release with checksums.

## Keeping up with OBS
Every day at 3:23 am Mountain, the **OBS compatibility watch** checks the newest OBS release:
- builds Rally Suite against it for Windows and macOS
- loads it in the real, newest OBS on Linux and goes live to three test platforms (two must receive video, one must fail cleanly)

If anything breaks, it opens one GitHub issue for that OBS version, and closes it again once a fix passes.
Releases stay built for the oldest supported OBS (31.1) so streamers who haven't updated OBS can still use them.
The plugin never updates itself. New versions are announced on the Releases page and on costachat.gg.

## License
GPL-2.0-or-later. See [LICENSE](LICENSE).
