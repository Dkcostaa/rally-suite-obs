# Rally Suite (plugin for OBS Studio)

Free, native plugin that adds a **Rally Suite** dock to OBS Studio 30+ (64-bit).

**v0.1 (2026-11-29): Multistream.** Dock design: B (Suite hub with tabs) with C's platform tiles.
- Rally header, tabs for Multistream, Docks and Scenes (soon). The Docks tab points to the Rally Suite page until account pairing ships.
- One tile per platform, with an on/off switch, live bitrate and uptime, and a tile for the main OBS stream. A banner shows when one stops.
- Add any number of RTMP/RTMPS destinations (YouTube, Kick, Twitch, any custom server).
- Each one shares the main stream's encoder by default (no extra CPU/GPU) or uses its own x264 encoder at its own bitrate.
- "Go live with OBS" (on by default) starts and stops every platform with OBS; each tile also has its own switch.
- Live status per destination: Off, Connecting, Live, Reconnecting, Stopped with the reason shown in the dock.
- Auto-reconnect (up to 20 tries, 10 s apart).
- "Open Rally" link to the Rally Suite web page.

**Stream keys stay on this PC.** They're saved in OBS's own config folder
(`plugin_config/rally-suite/targets.json`), the same way OBS saves its own stream key. The plugin makes no
network calls to Rally.

Shared-encoder note: an extra destination joins at the main stream's next keyframe, so it can start up to one
keyframe interval late (2 s with the usual setting).

## Build (Linux, verified)

```bash
sudo apt install cmake g++ libobs-dev qt6-base-dev libsimde-dev
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
cmake --install build --prefix ~/.config/obs-studio/plugins
```

Windows and macOS builds come next, using the official obs-plugintemplate build scripts in CI.

## Tested

On Ubuntu 24.04 with OBS 30.0.2: the plugin loads and the dock appears. With three local RTMP receivers, the main stream, a
shared-encoder destination and an own-encoder destination all delivered video. An unreachable server showed
"Couldn't reach the server". Stop with the main stream stopped every destination.

## License

GPL-2.0-or-later (see `LICENSE`), because OBS plugins link libobs. Anyone who receives the plugin binary must be
able to get this source code.

## Roadmap

1. Windows and macOS builds, signed installers.
2. Pair with your Rally account (device code, no passwords or stream keys sent). Then add Rally docks in one click and
   show plugin status on the Rally Suite page.
3. Scene control from Rally (go live, switch scenes) with the account pairing above.
4. Vertical (9:16) canvas output for TikTok/Shorts.
