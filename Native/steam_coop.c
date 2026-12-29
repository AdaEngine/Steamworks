#include "steam_coop.h"
#include "steam_coop_abi.h"

#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <shellapi.h>

enum { LOBBY_CAPACITY = 2, PORT = 0, MAX_CALLS = 8, TIMEOUT_MS = 20000, TEXT_LIMIT = 256, INBOX_LIMIT = 16 };

typedef enum CoopState {
    COOP_IDLE, COOP_CREATING, COOP_WAITING, COOP_JOINING, COOP_CONNECTING, COOP_CONNECTED,
    COOP_FULL, COOP_UNAVAILABLE_LOBBY, COOP_INCOMPATIBLE, COOP_TIMEOUT, COOP_DISCONNECTED, COOP_FAILED, COOP_BUSY
} CoopState;

typedef struct CoopAPI {
    uint64_t (*user_id)(void *);
    uint64_t (*create_lobby)(void *, int32_t, int32_t);
    uint64_t (*join_lobby)(void *, uint64_t);
    void (*leave_lobby)(void *, uint64_t);
    uint64_t (*lobby_owner)(void *, uint64_t);
    int32_t (*member_count)(void *, uint64_t);
    uint64_t (*member_at)(void *, uint64_t, int32_t);
    bool (*set_lobby_data)(void *, uint64_t, const char *, const char *);
    const char *(*get_lobby_data)(void *, uint64_t, const char *);
    bool (*overlay_enabled)(void *);
    void (*invite_dialog)(void *, uint64_t);
    bool (*call_result)(int32_t, uint64_t, void *, int32_t, int32_t, bool *);
    uint32_t (*listen)(void *, int32_t, int32_t, const void *);
    uint32_t (*connect)(void *, const SteamIdentity *, int32_t, int32_t, const void *);
    int32_t (*accept)(void *, uint32_t);
    bool (*close)(void *, uint32_t, int32_t, const char *, bool);
    bool (*close_listener)(void *, uint32_t);
    int32_t (*send)(void *, uint32_t, const void *, uint32_t, int32_t, int64_t *);
    int32_t (*receive)(void *, uint32_t, SteamMessage **, int32_t);
    void (*release_message)(SteamMessage *);
    void (*set_identity)(SteamIdentity *, uint64_t);
    uint64_t (*get_identity)(const SteamIdentity *);
} CoopAPI;

typedef struct LobbyCall {
    uint64_t handle;
    uint64_t target;
} LobbyCall;

typedef struct CoopText {
    uint32_t size;
    uint8_t bytes[TEXT_LIMIT];
} CoopText;

struct SteamCoop {
    CoopAPI api;
    void *matchmaking;
    void *sockets;
    void *friends;
    void *utils;
    int32_t pipe;
    uint64_t self;
    uint64_t lobby;
    uint64_t lobby_host;
    uint64_t peer;
    uint64_t deadline;
    uint64_t candidate_deadline;
    uint64_t candidate_peer;
    uint64_t active_call;
    LobbyCall calls[MAX_CALLS];
    uint32_t listener;
    uint32_t connection;
    uint32_t candidate;
    CoopState state;
    CoopText inbox[INBOX_LIMIT];
    uint32_t inbox_read;
    uint32_t inbox_count;
};

static const char protocol_key[] = "ada_coop_protocol";
static const char protocol_version[] = "1";

static bool resolve(CoopAPI *api, void *library, SteamCoopLookup get) {
    return get(library, "SteamAPI_ISteamUser_GetSteamID", &api->user_id) &&
        get(library, "SteamAPI_ISteamMatchmaking_CreateLobby", &api->create_lobby) &&
        get(library, "SteamAPI_ISteamMatchmaking_JoinLobby", &api->join_lobby) &&
        get(library, "SteamAPI_ISteamMatchmaking_LeaveLobby", &api->leave_lobby) &&
        get(library, "SteamAPI_ISteamMatchmaking_GetLobbyOwner", &api->lobby_owner) &&
        get(library, "SteamAPI_ISteamMatchmaking_GetNumLobbyMembers", &api->member_count) &&
        get(library, "SteamAPI_ISteamMatchmaking_GetLobbyMemberByIndex", &api->member_at) &&
        get(library, "SteamAPI_ISteamMatchmaking_SetLobbyData", &api->set_lobby_data) &&
        get(library, "SteamAPI_ISteamMatchmaking_GetLobbyData", &api->get_lobby_data) &&
        get(library, "SteamAPI_ISteamUtils_IsOverlayEnabled", &api->overlay_enabled) &&
        get(library, "SteamAPI_ISteamFriends_ActivateGameOverlayInviteDialog", &api->invite_dialog) &&
        get(library, "SteamAPI_ManualDispatch_GetAPICallResult", &api->call_result) &&
        get(library, "SteamAPI_ISteamNetworkingSockets_CreateListenSocketP2P", &api->listen) &&
        get(library, "SteamAPI_ISteamNetworkingSockets_ConnectP2P", &api->connect) &&
        get(library, "SteamAPI_ISteamNetworkingSockets_AcceptConnection", &api->accept) &&
        get(library, "SteamAPI_ISteamNetworkingSockets_CloseConnection", &api->close) &&
        get(library, "SteamAPI_ISteamNetworkingSockets_CloseListenSocket", &api->close_listener) &&
        get(library, "SteamAPI_ISteamNetworkingSockets_SendMessageToConnection", &api->send) &&
        get(library, "SteamAPI_ISteamNetworkingSockets_ReceiveMessagesOnConnection", &api->receive) &&
        get(library, "SteamAPI_SteamNetworkingMessage_t_Release", &api->release_message) &&
        get(library, "SteamAPI_SteamNetworkingIdentity_SetSteamID64", &api->set_identity) &&
        get(library, "SteamAPI_SteamNetworkingIdentity_GetSteamID64", &api->get_identity);
}

static void discard_candidate(SteamCoop *coop) {
    if (coop->candidate) coop->api.close(coop->sockets, coop->candidate, 0, NULL, false);
    coop->candidate = 0;
    coop->candidate_peer = 0;
    coop->candidate_deadline = 0;
}

static void reset(SteamCoop *coop, CoopState next) {
    discard_candidate(coop);
    if (coop->connection) coop->api.close(coop->sockets, coop->connection, 0, NULL, false);
    if (coop->listener) coop->api.close_listener(coop->sockets, coop->listener);
    if (coop->lobby) coop->api.leave_lobby(coop->matchmaking, coop->lobby);
    coop->connection = 0;
    coop->listener = 0;
    coop->lobby = 0;
    coop->lobby_host = 0;
    coop->peer = 0;
    coop->active_call = 0;
    coop->deadline = 0;
    coop->inbox_read = 0;
    coop->inbox_count = 0;
    coop->state = next;
}

static bool start_lobby(SteamCoop *coop, uint64_t target, uint64_t now) {
    if (!coop || coop->active_call || coop->lobby) return false;
    LobbyCall *slot = NULL;
    for (size_t i = 0; i < MAX_CALLS; ++i) {
        if (!coop->calls[i].handle && !slot) slot = &coop->calls[i];
        if (target && coop->calls[i].handle && coop->calls[i].target == target) {
            coop->state = COOP_BUSY;
            return false;
        }
    }
    if (!slot) {
        coop->state = COOP_BUSY;
        return false;
    }
    uint64_t call = target ? coop->api.join_lobby(coop->matchmaking, target) :
        coop->api.create_lobby(coop->matchmaking, STEAM_PRIVATE_LOBBY, LOBBY_CAPACITY);
    if (!call) {
        coop->state = COOP_FAILED;
        return false;
    }
    *slot = (LobbyCall){call, target};
    coop->active_call = call;
    coop->deadline = now + TIMEOUT_MS;
    coop->state = target ? COOP_JOINING : COOP_CREATING;
    return true;
}

static uint64_t launch_lobby(void) {
    int count = 0;
    wchar_t **arguments = CommandLineToArgvW(GetCommandLineW(), &count);
    if (!arguments) return 0;
    uint64_t lobby = 0;
    for (int i = 1; i < count; ++i) {
        if (wcscmp(arguments[i], L"+connect_lobby") != 0) continue;
        if (lobby || ++i == count) {
            lobby = 0;
            break;
        }
        for (const wchar_t *digit = arguments[i]; *digit; ++digit) {
            if (*digit < L'0' || *digit > L'9' || lobby > (UINT64_MAX - (uint64_t)(*digit - L'0')) / 10) {
                lobby = 0;
                break;
            }
            lobby = lobby * 10 + (uint64_t)(*digit - L'0');
        }
        if (!lobby) break;
    }
    LocalFree(arguments);
    return lobby;
}

SteamCoop *steam_coop_start(void *library, SteamCoopLookup get, void *utils, int32_t pipe, bool read_launch_invite) {
    void *(*matchmaking)(void);
    void *(*friends)(void);
    void *(*sockets)(void);
    void *(*user)(void);
    CoopAPI api = {0};
    if (!get(library, "SteamAPI_SteamMatchmaking_v009", &matchmaking) ||
        !(get(library, "SteamAPI_SteamFriends_v018", &friends) || get(library, "SteamAPI_SteamFriends_v017", &friends)) ||
        !(get(library, "SteamAPI_SteamNetworkingSockets_SteamAPI_v013", &sockets) ||
          get(library, "SteamAPI_SteamNetworkingSockets_SteamAPI_v012", &sockets)) ||
        !get(library, "SteamAPI_SteamUser_v023", &user) || !resolve(&api, library, get)) return NULL;

    void *local_user = user();
    void *local_matchmaking = matchmaking();
    void *local_friends = friends();
    void *local_sockets = sockets();
    uint64_t self = local_user ? api.user_id(local_user) : 0;
    if (!local_matchmaking || !local_friends || !local_sockets || !self) return NULL;

    SteamCoop *coop = calloc(1, sizeof(*coop));
    if (!coop) return NULL;
    coop->api = api;
    coop->matchmaking = local_matchmaking;
    coop->friends = local_friends;
    coop->sockets = local_sockets;
    coop->utils = utils;
    coop->pipe = pipe;
    coop->self = self;
    uint64_t invite = read_launch_invite ? launch_lobby() : 0;
    if (invite) start_lobby(coop, invite, GetTickCount64());
    return coop;
}

static bool is_member(const SteamCoop *coop, uint64_t steam_id) {
    if (!steam_id || steam_id == coop->self) return false;
    int32_t members = coop->api.member_count(coop->matchmaking, coop->lobby);
    if (members != LOBBY_CAPACITY) return false;
    for (int32_t i = 0; i < members; ++i) {
        if (coop->api.member_at(coop->matchmaking, coop->lobby, i) == steam_id) return true;
    }
    return false;
}

static void connect_to_host(SteamCoop *coop) {
    uint64_t owner = coop->api.lobby_owner(coop->matchmaking, coop->lobby);
    if (!coop->lobby_host) coop->lobby_host = owner;
    const char *version = coop->api.get_lobby_data(coop->matchmaking, coop->lobby, protocol_key);
    if (!version || !*version || !owner) return;
    if (strcmp(version, protocol_version) != 0) {
        reset(coop, COOP_INCOMPATIBLE);
        return;
    }
    if (!is_member(coop, coop->lobby_host)) return;
    SteamIdentity identity = {0};
    coop->api.set_identity(&identity, coop->lobby_host);
    coop->connection = coop->api.connect(coop->sockets, &identity, PORT, 0, NULL);
    if (!coop->connection) {
        reset(coop, COOP_FAILED);
        return;
    }
    coop->peer = coop->lobby_host;
}

static void enter_lobby(SteamCoop *coop, uint64_t lobby, bool creating, uint64_t now) {
    coop->lobby = lobby;
    if (!creating) {
        coop->state = COOP_CONNECTING;
        coop->deadline = now + TIMEOUT_MS;
        return;
    }
    coop->lobby_host = coop->self;
    coop->listener = coop->api.listen(coop->sockets, PORT, 0, NULL);
    if (!coop->listener || !coop->api.set_lobby_data(coop->matchmaking, lobby, protocol_key, protocol_version)) {
        reset(coop, COOP_FAILED);
        return;
    }
    coop->state = COOP_WAITING;
    coop->deadline = 0;
}

static void complete_lobby_call(SteamCoop *coop, const SteamApiCallCompleted *completion, uint64_t now) {
    for (size_t i = 0; i < MAX_CALLS; ++i) {
        LobbyCall call = coop->calls[i];
        if (!call.handle || completion->call != call.handle) continue;
        coop->calls[i] = (LobbyCall){0};
        bool creating = !call.target;
        bool failed = false;
        uint64_t lobby = 0;
        CoopState error = COOP_FAILED;
        if (creating && completion->callback == STEAM_LOBBY_CREATED && completion->size == sizeof(SteamLobbyCreated)) {
            SteamLobbyCreated result = {0};
            if (coop->api.call_result(coop->pipe, call.handle, &result, sizeof(result), STEAM_LOBBY_CREATED, &failed) &&
                !failed && result.result == STEAM_OK) lobby = result.lobby;
        } else if (!creating && completion->callback == STEAM_LOBBY_ENTER && completion->size == sizeof(SteamLobbyEnter)) {
            SteamLobbyEnter result = {0};
            if (coop->api.call_result(coop->pipe, call.handle, &result, sizeof(result), STEAM_LOBBY_ENTER, &failed) && !failed) {
                if (result.response == STEAM_OK) lobby = result.lobby;
                else error = result.response == STEAM_LOBBY_FULL ? COOP_FULL : COOP_UNAVAILABLE_LOBBY;
            }
        }
        if (coop->active_call == call.handle) {
            coop->active_call = 0;
            if (lobby && (creating || lobby == call.target)) {
                enter_lobby(coop, lobby, creating, now);
                return;
            }
            reset(coop, error);
        }
        if (lobby && lobby != coop->lobby) coop->api.leave_lobby(coop->matchmaking, lobby);
        return;
    }
}

static void accept_member(SteamCoop *coop, uint32_t connection, uint64_t member, uint64_t now) {
    if (coop->candidate == connection) coop->candidate = 0;
    discard_candidate(coop);
    if (coop->api.accept(coop->sockets, connection) != STEAM_OK) {
        coop->api.close(coop->sockets, connection, 0, NULL, false);
        return;
    }
    coop->connection = connection;
    coop->peer = member;
    coop->state = COOP_CONNECTING;
    coop->deadline = now + TIMEOUT_MS;
}

static void connection_changed(SteamCoop *coop, const SteamConnectionEvent *event, uint64_t now) {
    if (!event->connection) return;
    if (event->state == STEAM_CONNECTION_CONNECTING && event->listener && event->listener == coop->listener) {
        if (event->connection == coop->connection || event->connection == coop->candidate) return;
        uint64_t member = coop->api.get_identity(&event->remote);
        if (coop->state == COOP_WAITING && is_member(coop, member)) {
            accept_member(coop, event->connection, member, now);
        } else if (coop->state == COOP_WAITING && !coop->candidate && member && member != coop->self &&
                   coop->api.member_count(coop->matchmaking, coop->lobby) == 1) {
            // Steam's connection event and lobby roster update can arrive in either order.
            coop->candidate = event->connection;
            coop->candidate_peer = member;
            coop->candidate_deadline = now + TIMEOUT_MS;
        } else {
            coop->api.close(coop->sockets, event->connection, 0, NULL, false);
        }
    } else if (event->connection == coop->candidate &&
               (event->state == STEAM_CONNECTION_CLOSED || event->state == STEAM_CONNECTION_FAILED)) {
        discard_candidate(coop);
    } else if (event->connection == coop->connection) {
        if (event->state == STEAM_CONNECTION_CONNECTED && coop->state == COOP_CONNECTING) {
            uint64_t member = coop->api.get_identity(&event->remote);
            if (member != coop->peer || !is_member(coop, member)) reset(coop, COOP_FAILED);
            else {
                coop->state = COOP_CONNECTED;
                coop->deadline = 0;
            }
        } else if (event->state == STEAM_CONNECTION_CLOSED || event->state == STEAM_CONNECTION_FAILED) {
            reset(coop, COOP_DISCONNECTED);
        }
    }
}

void steam_coop_callback(SteamCoop *coop, int32_t code, const void *payload, int32_t size, uint64_t now) {
    if (!coop || !payload || size < 0) return;
    if (code == STEAM_JOIN_REQUESTED && size == sizeof(SteamLobbyInvite)) {
        SteamLobbyInvite invite;
        memcpy(&invite, payload, sizeof(invite));
        if (invite.lobby) start_lobby(coop, invite.lobby, now);
    } else if (code == STEAM_API_CALL_COMPLETED && size == sizeof(SteamApiCallCompleted)) {
        SteamApiCallCompleted completion;
        memcpy(&completion, payload, sizeof(completion));
        complete_lobby_call(coop, &completion, now);
    } else if (code == STEAM_CONNECTION_CHANGED && (size_t)size >= sizeof(SteamConnectionEvent)) {
        SteamConnectionEvent event;
        memcpy(&event, payload, sizeof(event));
        connection_changed(coop, &event, now);
    }
}

static bool valid_text(const void *data, uint32_t size) {
    return data && size > 0 && size <= TEXT_LIMIT && !memchr(data, 0, size) &&
        MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, data, (int)size, NULL, 0) > 0;
}

void steam_coop_tick(SteamCoop *coop, uint64_t now) {
    if (!coop) return;
    if (coop->deadline && now >= coop->deadline) {
        reset(coop, COOP_TIMEOUT);
        return;
    }
    if (coop->lobby && ((coop->lobby_host && coop->api.lobby_owner(coop->matchmaking, coop->lobby) != coop->lobby_host) ||
        (coop->peer && !is_member(coop, coop->peer)))) {
        reset(coop, COOP_DISCONNECTED);
        return;
    }
    if (coop->state == COOP_CONNECTING && !coop->connection) connect_to_host(coop);
    if (coop->candidate) {
        if (now >= coop->candidate_deadline) discard_candidate(coop);
        else if (is_member(coop, coop->candidate_peer)) accept_member(coop, coop->candidate, coop->candidate_peer, now);
        else if (coop->api.member_count(coop->matchmaking, coop->lobby) >= LOBBY_CAPACITY) discard_candidate(coop);
    }
    if (coop->state != COOP_CONNECTED) return;
    for (int i = 0; i < INBOX_LIMIT; ++i) {
        SteamMessage *message = NULL;
        int32_t received = coop->api.receive(coop->sockets, coop->connection, &message, 1);
        if (!received) break;
        if (received != 1 || !message) {
            reset(coop, COOP_DISCONNECTED);
            break;
        }
        bool valid = message->connection == coop->connection && message->size > 0 &&
            valid_text(message->data, (uint32_t)message->size) && coop->inbox_count < INBOX_LIMIT;
        if (valid) {
            CoopText *entry = &coop->inbox[(coop->inbox_read + coop->inbox_count++) % INBOX_LIMIT];
            entry->size = (uint32_t)message->size;
            memcpy(entry->bytes, message->data, entry->size);
        }
        coop->api.release_message(message);
        if (!valid) {
            reset(coop, COOP_FAILED);
            break;
        }
    }
}

static int32_t text_result(AdaExtensionValueV1 *result, uint8_t *buffer, uint32_t capacity, const void *text, uint32_t size) {
    if (size > capacity || (size && !buffer)) return 1;
    if (size) memcpy(buffer, text, size);
    *result = (AdaExtensionValueV1){.type = ADA_EXTENSION_STRING, .byte_count = size};
    return 0;
}

static const char *invite_friend(SteamCoop *coop) {
    if (!coop || coop->state != COOP_WAITING) return "not_waiting";
    if (!coop->api.overlay_enabled(coop->utils)) return "overlay_unavailable";
    coop->api.invite_dialog(coop->friends, coop->lobby);
    return "overlay_opened";
}

static bool send_text(SteamCoop *coop, const AdaExtensionValueV1 *argument) {
    if (!coop || coop->state != COOP_CONNECTED || !valid_text(argument->bytes, argument->byte_count)) return false;
    if (coop->api.send(coop->sockets, coop->connection, argument->bytes, argument->byte_count, STEAM_RELIABLE, NULL) == STEAM_OK) return true;
    reset(coop, COOP_DISCONNECTED);
    return false;
}

int32_t steam_coop_invoke(SteamCoop *coop, const char *method, const AdaExtensionValueV1 *arguments, uint32_t count,
                          AdaExtensionValueV1 *result, uint8_t *buffer, uint32_t capacity) {
    const char *text;
    bool value;
    if (count == 0 && strcmp(method, "coopState") == 0) {
        static const char *const names[] = {"idle", "creating", "waiting", "joining", "connecting", "connected",
            "lobby_full", "lobby_unavailable", "incompatible", "timeout", "disconnected", "failed", "busy"};
        text = coop ? names[coop->state] : "unavailable";
        return text_result(result, buffer, capacity, text, (uint32_t)strlen(text));
    }
    if (count == 0 && strcmp(method, "inviteFriend") == 0) {
        text = invite_friend(coop);
        return text_result(result, buffer, capacity, text, (uint32_t)strlen(text));
    }
    if (count == 0 && strcmp(method, "receiveCoopText") == 0) {
        if (!coop || !coop->inbox_count) return text_result(result, buffer, capacity, NULL, 0);
        const CoopText *message = &coop->inbox[coop->inbox_read];
        if (text_result(result, buffer, capacity, message->bytes, message->size) != 0) return 1;
        coop->inbox_read = (coop->inbox_read + 1) % INBOX_LIMIT;
        --coop->inbox_count;
        return 0;
    }
    if (count == 0 && strcmp(method, "createLobby") == 0) value = start_lobby(coop, 0, GetTickCount64());
    else if (count == 0 && strcmp(method, "isLobbyHost") == 0) value = coop && coop->lobby && coop->lobby_host == coop->self;
    else if (count == 0 && strcmp(method, "leaveLobby") == 0) {
        value = coop && (coop->active_call || coop->lobby);
        if (coop) reset(coop, COOP_IDLE);
    } else if (count == 1 && arguments && arguments[0].type == ADA_EXTENSION_STRING && strcmp(method, "sendCoopText") == 0) {
        value = send_text(coop, &arguments[0]);
    } else return 1;
    *result = (AdaExtensionValueV1){.type = ADA_EXTENSION_BOOL, .integer = value};
    return 0;
}

void steam_coop_stop(SteamCoop *coop) {
    if (!coop) return;
    reset(coop, COOP_IDLE);
    free(coop);
}
