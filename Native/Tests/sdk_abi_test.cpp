#include "steam_api.h"
#include "steam_api_flat.h"
#include "../steam_coop_abi.h"
#include <cstddef>

static_assert(sizeof(SteamApiCallCompleted) == sizeof(SteamAPICallCompleted_t));
static_assert(sizeof(SteamLobbyCreated) == sizeof(LobbyCreated_t));
static_assert(offsetof(SteamLobbyCreated, lobby) == offsetof(LobbyCreated_t, m_ulSteamIDLobby));
static_assert(sizeof(SteamLobbyEnter) == sizeof(LobbyEnter_t));
static_assert(offsetof(SteamLobbyEnter, response) == offsetof(LobbyEnter_t, m_EChatRoomEnterResponse));
static_assert(sizeof(SteamLobbyInvite) == sizeof(GameLobbyJoinRequested_t));
static_assert(sizeof(SteamIdentity) == sizeof(SteamNetworkingIdentity));
static_assert(alignof(SteamIdentity) == alignof(SteamNetworkingIdentity));
static_assert(offsetof(SteamConnectionEvent, remote) == offsetof(SteamNetConnectionStatusChangedCallback_t, m_info));
static_assert(offsetof(SteamConnectionEvent, listener) == offsetof(SteamNetConnectionStatusChangedCallback_t, m_info) +
    offsetof(SteamNetConnectionInfo_t, m_hListenSocket));
static_assert(offsetof(SteamConnectionEvent, state) == offsetof(SteamNetConnectionStatusChangedCallback_t, m_info) +
    offsetof(SteamNetConnectionInfo_t, m_eState));
static_assert(offsetof(SteamMessage, data) == offsetof(SteamNetworkingMessage_t, m_pData));
static_assert(offsetof(SteamMessage, size) == offsetof(SteamNetworkingMessage_t, m_cbSize));
static_assert(offsetof(SteamMessage, connection) == offsetof(SteamNetworkingMessage_t, m_conn));
static_assert(int(STEAM_LOBBY_CREATED) == int(LobbyCreated_t::k_iCallback));
static_assert(int(STEAM_LOBBY_ENTER) == int(LobbyEnter_t::k_iCallback));
static_assert(int(STEAM_API_CALL_COMPLETED) == int(SteamAPICallCompleted_t::k_iCallback));
static_assert(int(STEAM_JOIN_REQUESTED) == int(GameLobbyJoinRequested_t::k_iCallback));
static_assert(int(STEAM_CONNECTION_CHANGED) == int(SteamNetConnectionStatusChangedCallback_t::k_iCallback));
static_assert(int(STEAM_RELIABLE) == k_nSteamNetworkingSend_Reliable);
static_assert(int(STEAM_LOBBY_FULL) == int(k_EChatRoomEnterResponseFull));
static_assert(int(STEAM_PRIVATE_LOBBY) == int(k_ELobbyTypePrivate));
