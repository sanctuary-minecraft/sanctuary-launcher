#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Plan or prepare the next Sanctuary Launcher release without publishing it."""

import argparse
import json
from pathlib import Path
import re
import subprocess
import sys
import urllib.request

ROOT = Path(__file__).resolve().parents[1]
CHANNEL = "https://sanctuary-minecraft.net/launcher-updates/stable/summary.json"
VERSION = r"(?:0|[1-9][0-9]*)\.(?:0|[1-9][0-9]*)\.(?:0|[1-9][0-9]*)"
SETTING = re.compile(r'^set\(Launcher_RELEASE_VERSION "(' + VERSION + r')" CACHE STRING', re.MULTILINE)

# Stable channel archives before the counter. Some predate GitHub and some
# historical Git tags (e.g. v0.2.6) never made it to the signed channel.
HISTORY = (
    "0.1.0", "0.1.1", "0.1.2", "0.1.3", "0.1.4", "0.1.5", "0.1.6", "0.1.7", "0.1.9",
    "0.2.0", "0.2.1", "0.2.2", "0.2.5", "0.2.7", "0.2.8", "0.2.9", "0.2.10",
)


def next_version(tags):
    versions = [tuple(map(int, tag[1:].split("."))) for tag in tags if re.fullmatch("v" + VERSION, tag)]
    if not versions:
        raise ValueError("No Sanctuary vX.Y.Z tags found. Fetch the launcher tags first.")
    major, minor, patch = max(versions)
    latest = f"{major}.{minor}.{patch}"
    if latest != HISTORY[-1] and (major != 0 or minor <= len(HISTORY) or patch != 0):
        raise ValueError(f"Unexpected launcher history ending at {latest}. Check the checkout and tags.")
    return latest, f"0.{max(len(HISTORY), minor) + 1}.0"


def git(*args):
    return subprocess.check_output(["git", *args], cwd=ROOT, text=True).splitlines()


def run(args):
    tags = git("tag", "--list", "v*")
    stable = None
    if args.remote:
        refs = git("ls-remote", "--refs", "--tags", "--exit-code", "origin", "v*")
        tags.extend(line.split("refs/tags/", 1)[1] for line in refs)
        request = urllib.request.Request(CHANNEL, headers={"User-Agent": "Sanctuary-Update/1.0"})
        with urllib.request.urlopen(request, timeout=15) as response:
            stable = json.loads(response.read(8192)).get("version")
        if not isinstance(stable, str) or not re.fullmatch(VERSION, stable):
            raise ValueError("Missing or invalid stable launcher version")
    latest, candidate = next_version(tags)
    cmake = ROOT / "CMakeLists.txt"
    source = cmake.read_text(encoding="utf-8")
    matches = list(SETTING.finditer(source))
    if len(matches) != 1:
        raise ValueError("Expected one Launcher_RELEASE_VERSION in CMakeLists.txt")
    match = matches[0]
    current = match[1]
    print(f"stable={stable or 'unchecked'} latest_tag=v{latest} source={current} next={candidate}")
    if args.prepare or args.check:
        if stable and stable != latest:
            raise ValueError("Stable channel and tags differ. Check the pending release before starting another.")
        if current == candidate:
            return
        if args.check or current != latest:
            raise ValueError(f"Expected {candidate} for the next release. Check the source version {current}.")
        cmake.write_text(source[:match.start(1)] + candidate + source[match.end(1):], encoding="utf-8")
        print(f"Prepared Launcher_RELEASE_VERSION={candidate}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--remote", action="store_true", help="Also check origin tags and the signed channel's summary")
    action = parser.add_mutually_exclusive_group()
    action.add_argument("--prepare", action="store_true", help="Set CMake to the next version, once")
    action.add_argument("--check", action="store_true", help="Fail unless CMake contains the next version")
    try:
        run(parser.parse_args())
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        sys.exit(str(error))
