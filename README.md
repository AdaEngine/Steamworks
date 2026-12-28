# Steamworks 1.0 for Ada Studio

Steamworks adds Windows x64 achievements to AdaScript games. It ships as a native extension ZIP built from this repository. Use a Studio release that supports native extension ABI v2 and portable Windows export.

## Install

1. Download `steamworks-native-1.0.0.zip` from the Steamworks entry in Ada Asset Store when the release is available.
2. Open the game in Windows Ada Studio and install the ZIP from **Project Settings â†’ Native Extensions**.
3. Choose **Configureâ€¦**. Enter the game's Steam App ID and choose the unpacked SDK folder obtained from Valve. The extension requires the Windows x64 redistributable at `redistributable_bin/win64/steam_api64.dll`.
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

For Window Play, keep the Steam client running with an account that can access the game. For a release, export with **Build â†’ Export AdaScript to Windowsâ€¦** and launch the uploaded game through Steam. The adapter creates its App ID hint only in the private working folder for Window Play and cleans it up on stop.

## Build from source

Use an x64 MSVC developer shell and an AdaEngine checkout with the published ABI v2 header and ZIP packer. Building the adapter does not build AdaEngine.

```powershell
python Native/build_extension.py dist/steamworks-native-1.0.0.zip --engine-root D:/Development/AdaEngine
$env:ADAENGINE_SOURCE = 'D:/Development/AdaEngine'
python -m unittest discover -s Native -p test_native_steamworks.py
```

The test builds a local fixture DLL to exercise the adapter in both launch modes. Public release verification uses an authorized Steam App ID and a published achievement.
