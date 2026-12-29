import { SteamAchievements as Steamworks } from "@adaengine.steamworks/api.ada";
import { CrystalCoopRound } from "./CrystalCoopRound.ada";

@system(id: "steamworks.crystal-coop", scheduler: "update")
class SteamworksCrystalCoop {
    @res var input: Input;
    var round = CrystalCoopRound();
    var state = "";
    var requestsSent = 0;

    func printCount() {
        System.print("Team crystals: " + round.crystals + " / 3");
        if (round.crystals == 3) { System.print("Team goal complete!"); }
    }

    func collectAsHost() {
        if (round.crystals == 3) { return; }
        var confirmed = round.snapshot(round.crystals + 1);
        if (Steamworks.sendCoopText(confirmed) && round.applySnapshot(confirmed)) { printCount(); }
    }

    func update(context) {
        if (input.isActionJustPressed("SteamworksHost")) { Steamworks.createLobby(); }
        if (input.isActionJustPressed("SteamworksInvite")) {
            System.print("Steam invitation: " + Steamworks.inviteFriend());
        }
        if (input.isActionJustPressed("SteamworksLeave")) { Steamworks.leaveLobby(); }

        var next = Steamworks.coopState();
        if (next != state) {
            state = next;
            System.print("Steam co-op: " + next);
            round = CrystalCoopRound();
            requestsSent = 0;
            if (next == "connected") { printCount(); }
        }
        if (state != "connected") { return; }

        var host = Steamworks.isLobbyHost();
        var remaining = 16;
        while (remaining > 0) {
            remaining -= 1;
            var message = Steamworks.receiveCoopText();
            if (message == "") { break; }
            if (host) {
                if (round.acceptGuestRequest(message)) { collectAsHost(); }
            } else if (round.applySnapshot(message)) {
                printCount();
            }
        }

        if (round.crystals == 3 || !input.isActionJustPressed("SteamworksCollect")) { return; }
        if (host) {
            collectAsHost();
        } else if (requestsSent < 3 && Steamworks.sendCoopText(round.request(requestsSent + 1))) {
            requestsSent += 1;
        }
    }
}
