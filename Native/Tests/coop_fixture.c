#include "coop_fixture.h"
#include "../steam_coop_abi.h"
#include <string.h>

enum { SELF = 1001, FRIEND = 1002, STRANGER = 1003, LISTENER = 901, CONNECTION = 902, REJECTED = 903 };

typedef struct PendingCall {
    uint64_t lobby;
    bool host;
} PendingCall;

static PendingCall calls[16];
static int counters[FIXTURE_LEFT + 1];
static uint32_t count;
static uint32_t next_call;
static int callback;
static int members;
static bool overlay;
static bool guest;
static bool wrong_version;
static bool full;
static bool has_message;
static SteamApiCallCompleted completed;
static SteamLobbyInvite invite = {FIXTURE_INVITED_LOBBY, FRIEND};
static SteamConnectionEvent event;
static SteamMessage message;
static uint8_t sample[] = "collect";
static uint8_t invalid[] = {0xff};

#define EXPORT __declspec(dllexport)

EXPORT void AdaFixtureCoopAction(int action) {
    switch (action) {
        case FIXTURE_COMPLETE: {
            uint32_t index = next_call++;
            PendingCall call = calls[index];
            callback = STEAM_API_CALL_COMPLETED;
            completed = (SteamApiCallCompleted){index + 1, call.host ? STEAM_LOBBY_CREATED : STEAM_LOBBY_ENTER,
                call.host ? sizeof(SteamLobbyCreated) : sizeof(SteamLobbyEnter)};
            break;
        }
        case FIXTURE_INVITE: callback = STEAM_JOIN_REQUESTED; break;
        case FIXTURE_ENABLE_OVERLAY: overlay = true; break;
        case FIXTURE_CONNECTING_STRANGER:
        case FIXTURE_CONNECTING_GUEST:
        case FIXTURE_EARLY_GUEST:
        case FIXTURE_CONNECTED:
        case FIXTURE_DISCONNECTED: {
            bool stranger = action == FIXTURE_CONNECTING_STRANGER;
            uint64_t id = stranger ? STRANGER : FRIEND;
            members = action == FIXTURE_EARLY_GUEST ? 1 : 2;
            event = (SteamConnectionEvent){.connection = stranger ? REJECTED : CONNECTION, .listener = guest ? 0 : LISTENER,
                .state = action == FIXTURE_CONNECTED ? STEAM_CONNECTION_CONNECTED :
                    action == FIXTURE_DISCONNECTED ? STEAM_CONNECTION_CLOSED : STEAM_CONNECTION_CONNECTING};
            memcpy(event.remote.bytes, &id, sizeof(id));
            callback = STEAM_CONNECTION_CHANGED;
            break;
        }
        case FIXTURE_MESSAGE:
        case FIXTURE_INVALID_MESSAGE:
            has_message = true;
            message = (SteamMessage){action == FIXTURE_MESSAGE ? sample : invalid,
                action == FIXTURE_MESSAGE ? sizeof(sample) - 1 : sizeof(invalid), CONNECTION};
            break;
        case FIXTURE_LOBBY_FULL: full = true; break;
        case FIXTURE_WRONG_VERSION: wrong_version = true; break;
        case FIXTURE_ROSTER_READY: members = 2; break;
    }
}

EXPORT int AdaFixtureCoopValue(int index) { return counters[index]; }

bool fixture_coop_next(int32_t *code, void **data, int32_t *size) {
    switch (callback) {
        case STEAM_API_CALL_COMPLETED: *data = &completed; *size = sizeof(completed); break;
        case STEAM_JOIN_REQUESTED: *data = &invite; *size = sizeof(invite); break;
        case STEAM_CONNECTION_CHANGED: *data = &event; *size = sizeof(event); break;
        default: return false;
    }
    *code = callback;
    callback = 0;
    return true;
}

EXPORT void *SteamAPI_SteamUser_v023(void) { return counters; }
EXPORT void *SteamAPI_SteamMatchmaking_v009(void) { return counters; }
EXPORT void *SteamAPI_SteamFriends_v018(void) { return counters; }
EXPORT void *SteamAPI_SteamNetworkingSockets_SteamAPI_v013(void) { return counters; }
EXPORT uint64_t SteamAPI_ISteamUser_GetSteamID(void *user) { return user ? SELF : 0; }

EXPORT uint64_t SteamAPI_ISteamMatchmaking_CreateLobby(void *api, int32_t type, int32_t limit) {
    if (!api || type != STEAM_PRIVATE_LOBBY || limit != 2 || count >= 16) return 0;
    counters[FIXTURE_CREATES]++;
    calls[count] = (PendingCall){FIXTURE_INVITED_LOBBY + 1 + count, true};
    return ++count;
}

EXPORT uint64_t SteamAPI_ISteamMatchmaking_JoinLobby(void *api, uint64_t lobby) {
    if (!api || lobby != FIXTURE_INVITED_LOBBY || count >= 16) return 0;
    counters[FIXTURE_JOINS]++;
    calls[count] = (PendingCall){lobby, false};
    return ++count;
}

EXPORT bool SteamAPI_ManualDispatch_GetAPICallResult(int32_t pipe, uint64_t handle, void *result, int32_t size,
                                                      int32_t expected, bool *failed) {
    if (pipe != 1 || !handle || handle > count) return false;
    *failed = false;
    PendingCall call = calls[handle - 1];
    if (call.host && expected == STEAM_LOBBY_CREATED && size == sizeof(SteamLobbyCreated)) {
        SteamLobbyCreated created = {STEAM_OK, call.lobby};
        memcpy(result, &created, sizeof(created));
        members = 1;
        return true;
    }
    if (!call.host && expected == STEAM_LOBBY_ENTER && size == sizeof(SteamLobbyEnter)) {
        SteamLobbyEnter entered = {.lobby = call.lobby, .locked = true, .response = full ? STEAM_LOBBY_FULL : STEAM_OK};
        memcpy(result, &entered, sizeof(entered));
        guest = true;
        members = 2;
        return true;
    }
    return false;
}

EXPORT void SteamAPI_ISteamMatchmaking_LeaveLobby(void *api, uint64_t lobby) {
    if (api && lobby) counters[FIXTURE_LEFT]++;
}
EXPORT uint64_t SteamAPI_ISteamMatchmaking_GetLobbyOwner(void *api, uint64_t lobby) {
    return api && lobby ? (guest ? FRIEND : SELF) : 0;
}
EXPORT int32_t SteamAPI_ISteamMatchmaking_GetNumLobbyMembers(void *api, uint64_t lobby) { return api && lobby ? members : 0; }
EXPORT uint64_t SteamAPI_ISteamMatchmaking_GetLobbyMemberByIndex(void *api, uint64_t lobby, int32_t index) {
    return api && lobby && index < members ? (index == 0 ? SELF : FRIEND) : 0;
}
EXPORT bool SteamAPI_ISteamMatchmaking_SetLobbyData(void *api, uint64_t lobby, const char *key, const char *text) {
    return api && lobby && strcmp(key, "ada_coop_protocol") == 0 && strcmp(text, "1") == 0;
}
EXPORT const char *SteamAPI_ISteamMatchmaking_GetLobbyData(void *api, uint64_t lobby, const char *key) {
    return api && lobby && strcmp(key, "ada_coop_protocol") == 0 ? (wrong_version ? "2" : "1") : "";
}
EXPORT bool SteamAPI_ISteamUtils_IsOverlayEnabled(void *api) { return api && overlay; }
EXPORT void SteamAPI_ISteamFriends_ActivateGameOverlayInviteDialog(void *api, uint64_t lobby) {
    if (api && lobby && overlay) counters[FIXTURE_INVITES]++;
}
EXPORT void SteamAPI_SteamNetworkingIdentity_SetSteamID64(SteamIdentity *identity, uint64_t peer) {
    memcpy(identity->bytes, &peer, sizeof(peer));
}
EXPORT uint64_t SteamAPI_SteamNetworkingIdentity_GetSteamID64(const SteamIdentity *identity) {
    uint64_t peer;
    memcpy(&peer, identity->bytes, sizeof(peer));
    return peer;
}
EXPORT uint32_t SteamAPI_ISteamNetworkingSockets_CreateListenSocketP2P(void *api, int32_t port, int32_t options, const void *values) {
    return api && port == 0 && !options && !values ? LISTENER : 0;
}
EXPORT uint32_t SteamAPI_ISteamNetworkingSockets_ConnectP2P(void *api, const SteamIdentity *peer, int32_t port,
                                                          int32_t options, const void *values) {
    return api && peer && SteamAPI_SteamNetworkingIdentity_GetSteamID64(peer) == FRIEND &&
        port == 0 && !options && !values ? CONNECTION : 0;
}
EXPORT int32_t SteamAPI_ISteamNetworkingSockets_AcceptConnection(void *api, uint32_t connection) {
    counters[FIXTURE_ACCEPTS]++;
    return api && connection == CONNECTION ? STEAM_OK : 0;
}
EXPORT bool SteamAPI_ISteamNetworkingSockets_CloseConnection(void *api, uint32_t connection, int32_t reason, const char *text, bool linger) {
    if (!api || !connection || reason != 0 || text || linger) return false;
    counters[FIXTURE_CLOSED]++;
    return true;
}
EXPORT bool SteamAPI_ISteamNetworkingSockets_CloseListenSocket(void *api, uint32_t listener) {
    if (!api || listener != LISTENER) return false;
    counters[FIXTURE_LISTENERS_CLOSED]++;
    return true;
}
EXPORT int32_t SteamAPI_ISteamNetworkingSockets_SendMessageToConnection(void *api, uint32_t connection, const void *data, uint32_t size,
                                                                        int32_t flags, int64_t *number) {
    if (!api || connection != CONNECTION || flags != STEAM_RELIABLE || !data || !size || number) return 0;
    counters[FIXTURE_SENDS]++;
    return STEAM_OK;
}
EXPORT int32_t SteamAPI_ISteamNetworkingSockets_ReceiveMessagesOnConnection(void *api, uint32_t connection, SteamMessage **buffer, int32_t limit) {
    if (!api || connection != CONNECTION || limit != 1) return -1;
    if (!has_message) return 0;
    *buffer = &message;
    has_message = false;
    return 1;
}
EXPORT void SteamAPI_SteamNetworkingMessage_t_Release(SteamMessage *value) {
    if (value == &message) counters[FIXTURE_RELEASES]++;
}
