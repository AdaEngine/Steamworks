class CrystalCoopRound {
    var crystals = 0;
    var guestRequests = 0;

    func snapshot(count) {
        return "count:" + count;
    }

    func request(sequence) {
        return "collect:" + sequence;
    }

    func acceptGuestRequest(message) {
        if (crystals >= 3 || message != request(guestRequests + 1)) { return false; }
        guestRequests += 1;
        return true;
    }

    func applySnapshot(message) {
        if (crystals >= 3 || message != snapshot(crystals + 1)) { return false; }
        crystals += 1;
        return true;
    }
}
