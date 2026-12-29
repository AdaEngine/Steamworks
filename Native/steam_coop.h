#ifndef ADA_STEAM_COOP_H
#define ADA_STEAM_COOP_H

#include "AdaNativeExtension.h"
#include <stdbool.h>

typedef struct SteamCoop SteamCoop;
typedef bool (*SteamCoopLookup)(void *library, const char *name, void *target);

SteamCoop *steam_coop_start(void *library, SteamCoopLookup lookup, void *utils, int32_t pipe, bool read_launch_invite);
void steam_coop_callback(SteamCoop *coop, int32_t code, const void *payload, int32_t size, uint64_t now);
void steam_coop_tick(SteamCoop *coop, uint64_t now);
int32_t steam_coop_invoke(SteamCoop *coop, const char *method, const AdaExtensionValueV1 *arguments, uint32_t count,
                          AdaExtensionValueV1 *result, uint8_t *buffer, uint32_t capacity);
void steam_coop_stop(SteamCoop *coop);

#endif
