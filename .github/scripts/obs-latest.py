#!/usr/bin/env python3
"""Point buildspec.json at the newest stable OBS release, for the daily compatibility check only.

Releases keep building against the oldest supported OBS (the committed buildspec.json), so streamers on
older OBS can still load them. This script rewrites the workspace copy in CI and is never committed.

Usage: obs-latest.py [--check-only]
Writes obs_version=<tag> and newer=<true|false> to $GITHUB_OUTPUT when it is set.
"""
import hashlib
import json
import os
import re
import sys
import urllib.request

API = "https://api.github.com/repos/obsproject/obs-studio"
RAW = "https://raw.githubusercontent.com/obsproject/obs-studio"
ARCHIVE = "https://github.com/obsproject/obs-studio/archive/refs/tags"
# OBS's own dependency keys -> the plugin template's keys
PLATFORM_KEYS = {"macos-universal": "macos", "windows-x64": "windows-x64"}


def fetch(url, binary=False):
    headers = {"User-Agent": "rally-suite-obs-watch"}
    token = os.environ.get("GITHUB_TOKEN")
    if token and url.startswith("https://api.github.com/"):
        headers["Authorization"] = "Bearer " + token
    with urllib.request.urlopen(urllib.request.Request(url, headers=headers), timeout=120) as response:
        data = response.read()
    return data if binary else data.decode("utf-8")


def version_tuple(tag):
    return tuple(int(part) for part in tag.split("."))


def obs_dependencies(tag):
    """OBS 31+ keeps its build dependencies in CMakePresets.json; older releases used buildspec.json."""
    try:
        presets = json.loads(fetch(f"{RAW}/{tag}/CMakePresets.json"))
        for preset in presets.get("configurePresets", []):
            if preset.get("name") == "dependencies":
                return preset["vendor"]["obsproject.com/obs-studio"]["dependencies"]
    except Exception:
        pass
    return json.loads(fetch(f"{RAW}/{tag}/buildspec.json"))["dependencies"]


def output(**values):
    path = os.environ.get("GITHUB_OUTPUT")
    for key, value in values.items():
        print(f"{key}={value}")
        if path:
            with open(path, "a", encoding="utf-8") as handle:
                handle.write(f"{key}={value}\n")


def main():
    release = json.loads(fetch(f"{API}/releases/latest"))
    tag = release["tag_name"]
    if release.get("prerelease") or release.get("draft") or not re.fullmatch(r"\d+\.\d+\.\d+", tag):
        sys.exit(f"Latest OBS release {tag!r} isn't a plain stable version; refusing to use it.")

    with open("buildspec.json", encoding="utf-8") as handle:
        spec = json.load(handle)
    current = spec["dependencies"]["obs-studio"]["version"]
    output(obs_version=tag, base_version=current, newer=str(version_tuple(tag) > version_tuple(current)).lower())
    if "--check-only" in sys.argv:
        return

    upstream = obs_dependencies(tag)
    for name in ("prebuilt", "qt6"):
        source, target = upstream[name], spec["dependencies"][name]
        target["version"] = source["version"]
        target["hashes"] = {ours: source["hashes"][theirs] for theirs, ours in PLATFORM_KEYS.items() if theirs in source.get("hashes", {})}
        if "revision" in source:
            target["revision"] = {PLATFORM_KEYS.get(k, k): v for k, v in source["revision"].items()}
        else:
            target.pop("revision", None)
        target.pop("debugSymbols", None)

    # Source archives: hash them ourselves; the build verifies every download against these.
    obs = spec["dependencies"]["obs-studio"]
    obs["version"] = tag
    obs["hashes"] = {
        "windows-x64": hashlib.sha256(fetch(f"{ARCHIVE}/{tag}.zip", binary=True)).hexdigest(),
        "macos": hashlib.sha256(fetch(f"{ARCHIVE}/{tag}.tar.gz", binary=True)).hexdigest(),
    }

    with open("buildspec.json", "w", encoding="utf-8") as handle:
        json.dump(spec, handle, indent=4)
        handle.write("\n")
    print(f"buildspec.json now targets OBS {tag} (workspace only)")


if __name__ == "__main__":
    main()
