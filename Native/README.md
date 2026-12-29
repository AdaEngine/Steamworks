# Steamworks for AdaEngine 1.0

Install the Steamworks ZIP in **Project → Project Settings → Native Extensions** in compatible Windows x64 Ada Studio. Open **Configure…**, enter your Steam App ID and choose the Valve Steamworks SDK, then review the extension and enable it.

```adascript
import { SteamAchievements as Steamworks } from "@adaengine.steamworks/api.ada";

func awardFirstCrystals() {
    return Steamworks.unlockAchievement("FIRST_CRYSTALS");
}
```

Use the API name of an achievement published for your game. Run Window Play with Steam open and an account entitled to the game. `Steamworks.achievementStatus(name)` returns `confirmed` after Steam confirms the store.

See the [Steamworks guide](https://github.com/AdaEngine/Steamworks#install) and the [Steamworks repository](https://github.com/AdaEngine/Steamworks) for the setup and runnable example.

## Play co-op with a friend

Install Steamworks 1.0.1, configure the same Steam App ID in both copies of the game, and enable the Steam Overlay. Use two Steam accounts with access to that App ID.

1. Copy `CrystalCoop.ada` and `CrystalCoopRound.ada` from the [Steamworks example folder](https://github.com/AdaEngine/Steamworks/tree/main/Native) into the same game sources folder.
2. Add these input actions in the game's project settings.

   | Action | Suggested key |
   | --- | --- |
   | `SteamworksHost` | H |
   | `SteamworksInvite` | I |
   | `SteamworksCollect` | C |
   | `SteamworksLeave` | L |

3. Start the game. The host presses H and waits for `Steam co-op: waiting` in the game output.
4. The host presses I, then selects the friend in Steam's invite dialog. The friend accepts through Steam. Both games print `Steam co-op: connected` when they can exchange messages.
5. Press C in either game to collect a crystal. Both copies print the host's confirmed total. At `Team crystals: 3 / 3`, both print `Team goal complete!` once.
6. Either player can press L to leave. A dropped connection also ends the round. Create a new lobby for a fresh counter.

Use Window Play on two PCs with Steam already open to test invitations in a running game. For a friend joining from a closed game, configure Steam to launch the exported Windows game with its packaged DLLs and accept an invite from the Steam client.

The existing `SteamAchievements` import also exposes `createLobby()`, `inviteFriend()`, `coopState()`, `isLobbyHost()`, and `leaveLobby()`. A successful `createLobby()` means Steam accepted the request. The state switches to `waiting` after creation completes. `inviteFriend()` returns `overlay_opened` after requesting the Steam dialog and `overlay_unavailable` when Steam's Overlay is disabled or still starting. `lobby_full`, `lobby_unavailable`, `incompatible`, and `timeout` report failures to enter or establish the session.

If Steam is still completing a canceled request, the game reports `busy`. Wait briefly and accept the invitation again.

Once `coopState()` returns `connected`, use `sendCoopText(text)` and `receiveCoopText()` to exchange reliable messages of up to 256 UTF-8 bytes. An empty receive means the queue is empty. The crystal example uses this channel for collection requests and confirmed totals.

## Build the ZIP

From an x64 Visual Studio developer shell in AdaEngine, run:

```powershell
python Native/build_extension.py steamworks-native-1.0.1.zip --engine-root D:/Development/AdaEngine
```

Supply `--engine-root` with the path to the compatible AdaEngine checkout. The build uses the public native extension ABI header and ZIP packer from that checkout.

For the optional Windows ABI layout tests, set `STEAMWORKS_SDK_HEADERS` to the SDK's `public/steam` directory before running the native test suite. For the sample's AdaScript test, put `CrystalCoopRound.ada` in a scratch game's `Sources/` and `CrystalCoopRoundTests.ada` from the [Steamworks tests](https://github.com/AdaEngine/Steamworks/tree/main/Native/Tests) in its `Tests/`, then run `adastudio test --filter bothPlayersSeeThreeCrystals`.

The Windows fixture exercises host and guest setup, both forms of invitation, cancellation and retry, and reliable text delivery. Ada Studio CLI validates the packaged extension import and runs the counter test. Live invitation and relay acceptance requires a Steam session with two accounts entitled to the same test App ID.
