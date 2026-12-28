# Steamworks for Ada Studio

Set up Steam achievements in an AdaScript game on Windows x64. The preview
requires a build of Ada Studio with Steamworks game addon support.

[Download the plugin ZIP](https://github.com/AdaEngine/Steamworks/releases/download/v1.0.0/steamworks-1.0.0.zip)

With your game project open, use **Install local plugin ZIP** in Ada Asset Store, or
**Project Settings → Studio Tools → Install Plugin ZIP**.

Open **Project Settings → Project → Steamworks**, enable the integration, enter your
game's Steam App ID and choose the unpacked Steamworks SDK folder. Save the settings.
Obtain a Steamworks SDK compatible with client ABI 1.64 from
[Valve](https://partner.steamgames.com/doc/sdk).

`AchievementExample.ada` is an optional sample to copy into your game's script sources.
Replace `FIRST_CRYSTALS` with the API name of an achievement configured in your Steamworks
partner dashboard. In **Project Settings → Input Bindings**, add an action named
`SteamworksCollect` and bind it to a key such as K. Open Window Play, focus the game,
and press the key three times. Stop the game and check **Output** for the crystal
count, goal completion and achievement status. With Steam unavailable, the goal
still completes.

See the [Steamworks guide](https://docs.adaengine.org/adaengine/studiosteamworks/)
for Window Play, achievement status and exporting a Steam build.

## Build the ZIP locally

Run these commands from the repository root with Python 3.11 or newer.

```sh
python -m unittest test_package_addon.py
python package_addon.py dist/steamworks-1.0.0.zip
```
