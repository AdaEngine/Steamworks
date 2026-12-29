import { CrystalCoopRound } from "../Sources/CrystalCoopRound.ada";

@test func bothPlayersSeeThreeCrystals() {
    var host = CrystalCoopRound();
    var guest = CrystalCoopRound();
    var first = host.snapshot(1);
    expectEqual(host.applySnapshot(first), true);
    expectEqual(guest.applySnapshot(first), true);
    expectEqual(host.acceptGuestRequest(guest.request(1)), true);
    expectEqual(host.acceptGuestRequest(guest.request(1)), false);
    var second = host.snapshot(2);
    expectEqual(host.applySnapshot(second), true);
    expectEqual(guest.applySnapshot(second), true);
    expectEqual(guest.applySnapshot(first), false);
    var third = host.snapshot(3);
    expectEqual(host.applySnapshot(third), true);
    expectEqual(guest.applySnapshot(third), true);
    expectEqual(host.acceptGuestRequest(guest.request(2)), false);
    expectEqual(guest.applySnapshot(third), false);
    expectEqual(host.applySnapshot(host.snapshot(4)), false);
    expectEqual(host.crystals, 3);
    expectEqual(guest.crystals, 3);
    var fresh = CrystalCoopRound();
    expectEqual(fresh.crystals, 0);
    expectEqual(fresh.acceptGuestRequest(fresh.request(1)), true);
}
