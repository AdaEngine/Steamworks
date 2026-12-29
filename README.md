# Steamworks 1.0 for Ada Studio

Steamworks adds achievements and two-player friends co-op to Windows x64 AdaScript games. It ships as a native extension ZIP built from this repository. Use a Studio release that supports native extension ABI v2 and portable Windows export.

## Install

1. Download the Steamworks native ZIP from Ada Asset Store when the release is available, or build it from this repository.
2. Open the game in Windows Ada Studio and install the ZIP from **Project Settings → Native Extensions**.
3. Choose **Configure…**. Enter the game's Steam App ID and choose the unpacked SDK folder obtained from Valve. The extension requires the Windows x64 redistributable at `redistributable_bin/win64/steam_api64.dll`.
4. Save, review the listed DLLs, and enable the extension for this project.

The public plugin ZIP contains the standalone adapter and its metadata. The Windows game export includes the approved SDK redistributable from the folder you selected. Obtain the SDK and configure achievements in Steamworks using your authorized publisher account. [Valve's setup guide](https://partner.steamgames.com/doc/sdk/api)

## Award an achievement

```adascript
import { SteamAchievements as Steamworks } from "@adaengine.steamworks/api.ada";

func awardFirstCrystals() {
    return Steamworks.unlockAchievement("FIRST_CRYSTALS");
}
```

Use the published API name of an achievement for your App ID. `Steamworks.achievementStatus(name)` returns `pending` while Steam processes a request and `confirmed` after Steam confirms it. Check `Steamworks.isAvailable()` to show availability without blocking progress in the game. The [example system](Native/AchievementExample.ada) uses the same API.

For Window Play, keep the Steam client running with an account that can access the game. For a release, export with **Build → Export AdaScript to Windows…** and launch the uploaded game through Steam. The adapter creates its App ID hint only in the private working folder for Window Play and cleans it up on stop.

## Play co-op with a Steam friend

The [co-op guide](Native/README.md#play-co-op-with-a-friend) walks through the private lobby, Steam invitation, and shared crystal counter. Use the same Steam App ID and game build for both players.

## Build from source

Use an x64 MSVC developer shell and an AdaEngine checkout with the published ABI v2 header and ZIP packer. Building the adapter does not build AdaEngine.

```powershell
python Native/build_extension.py dist/steamworks-native-1.0.1.zip --engine-root D:/Development/AdaEngine
$env:ADAENGINE_SOURCE = 'D:/Development/AdaEngine'
python -m unittest discover -s Native -p test_native_steamworks.py
```

The tests build local fixture DLLs to exercise the adapter in both launch modes, including lobby creation, a running-game invite and a launch invite. Live Steam verification uses two accounts with access to the same test App ID. Achievement verification also uses a published achievement.
