#ifndef ADA_STEAM_COOP_ABI_H
#define ADA_STEAM_COOP_ABI_H

#include <stdbool.h>
#include <stdint.h>

/* Fixed Windows x64 prefixes of the Steamworks flat API records used here. */
enum {
    STEAM_OK = 1,
    STEAM_PRIVATE_LOBBY = 0,
    STEAM_LOBBY_FULL = 4,
    STEAM_RELIABLE = 8,
    STEAM_CONNECTION_CONNECTING = 1,
    STEAM_CONNECTION_CONNECTED = 3,
    STEAM_CONNECTION_CLOSED = 4,
    STEAM_CONNECTION_FAILED = 5,
    STEAM_JOIN_REQUESTED = 333,
    STEAM_LOBBY_ENTER = 504,
    STEAM_LOBBY_CREATED = 513,
    STEAM_API_CALL_COMPLETED = 703,
    STEAM_CONNECTION_CHANGED = 1221
};

typedef struct SteamApiCallCompleted {
    uint64_t call;
    int32_t callback;
    uint32_t size;
} SteamApiCallCompleted;

typedef struct SteamLobbyCreated {
    int32_t result;
    uint64_t lobby;
} SteamLobbyCreated;

typedef struct SteamLobbyEnter {
    uint64_t lobby;
    uint32_t permissions;
    bool locked;
    uint32_t response;
} SteamLobbyEnter;

typedef struct SteamLobbyInvite {
    uint64_t lobby;
    uint64_t friend_id;
} SteamLobbyInvite;

#pragma pack(push, 1)
typedef struct SteamIdentity {
    int32_t type;
    int32_t size;
    uint8_t bytes[128];
} SteamIdentity;
#pragma pack(pop)

typedef struct SteamConnectionEvent {
    uint32_t connection;
    uint32_t reserved_alignment;
    SteamIdentity remote;
    int64_t user_data;
    uint32_t listener;
    uint8_t addresses[28];
    int32_t state;
} SteamConnectionEvent;

typedef struct SteamMessage {
    void *data;
    int32_t size;
    uint32_t connection;
} SteamMessage;

#endif
