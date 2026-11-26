# GDDL Routine

A Geode mod for Geometry Dash 2.2081 and 2.2091 that picks your next demons from [GDDL](https://gdladder.com) tiers and skill tags.

Set your hardest and your best progress from any level page. The mod then builds a routine of new hardests, skill builders that train your weakest skill and break levels in between. Every pick comes with a startpos copy found through GD search. The Custom Difficulty menu recommends a fun level at any demon difficulty from Easy Demon to Extreme Extreme.

![The routine popup](resources/routine.png)

## Install

1. Install [Geode](https://geode-sdk.org).
2. Download the file for your GD version from the latest release:
   - GD 2.2081 with Geode 5.11.2 or newer: `gddl-routine-2.2081.geode`
   - GD 2.2091 with Geode 6.0.0 or newer: `gddl-routine-2.2091.geode`
3. Put it in your `Geometry Dash/geode/mods` folder and restart the game. Use only one of the two files.

The mod needs the Node IDs mod, which Geode installs for you.

## Build

Follow the [Geode setup guide](https://docs.geode-sdk.org/getting-started/), then run `geode build` in this folder. The `main` branch builds for GD 2.2081. The `gd-2.2091` branch builds for GD 2.2091 and differs only in `mod.json`.

## Notes

This mod was written with help from Claude, an AI assistant. It is not on the Geode index.

It reads GDDL's public website API. GDDL is not affiliated with this mod.
