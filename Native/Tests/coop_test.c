#include "AdaNativeExtension.h"
#include "coop_fixture.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

static void (*fixture_action)(int);
static int (*fixture_value)(int);

static void check(bool passed, const char *description) {
    if (!passed) {
        fprintf(stderr, "%s\n", description);
        exit(1);
    }
}

static AdaExtensionValueV1 argument(const char *text) {
    return (AdaExtensionValueV1){.type = ADA_EXTENSION_STRING, .bytes = (const uint8_t *)text, .byte_count = (uint32_t)strlen(text)};
}

static bool call_bool(AdaLoadedExtension *plugin, const char *method, const AdaExtensionValueV1 *input) {
    AdaExtensionValueV1 result = {0};
    check(ada_extension_invoke(plugin, method, input, input ? 1u : 0u, &result, NULL, 0) == 0 &&
          result.type == ADA_EXTENSION_BOOL, method);
    return result.integer != 0;
}

static void expect_text(AdaLoadedExtension *plugin, const char *method, const char *expected) {
    AdaExtensionValueV1 result = {0};
    uint8_t bytes[256];
    check(ada_extension_invoke(plugin, method, NULL, 0, &result, bytes, sizeof(bytes)) == 0 &&
          result.type == ADA_EXTENSION_STRING, method);
    if (result.byte_count != strlen(expected) || memcmp(bytes, expected, result.byte_count) != 0) {
        fprintf(stderr, "%s expected %s, got %.*s\n", method, expected, (int)result.byte_count, (const char *)bytes);
        exit(1);
    }
}

static void tick_with(AdaLoadedExtension *plugin, int event) {
    fixture_action(event);
    ada_extension_tick(plugin);
}

static void exercise_connected_text(AdaLoadedExtension *plugin) {
    expect_text(plugin, "coopState", "connected");
    const AdaExtensionValueV1 input = argument("collect");
    check(call_bool(plugin, "sendCoopText", &input) && fixture_value(FIXTURE_SENDS) == 1, "send reliable gameplay text");
    const AdaExtensionValueV1 nul = {.type = ADA_EXTENSION_STRING, .bytes = (const uint8_t *)"\0", .byte_count = 1};
    check(!call_bool(plugin, "sendCoopText", &nul), "reject embedded NUL without sending");
    expect_text(plugin, "receiveCoopText", "");
    tick_with(plugin, FIXTURE_MESSAGE);
    expect_text(plugin, "receiveCoopText", "collect");
    expect_text(plugin, "receiveCoopText", "");
    check(fixture_value(FIXTURE_RELEASES) == 1, "release the Steam message");
}

static void host(AdaLoadedExtension *plugin) {
    expect_text(plugin, "coopState", "idle");
    check(call_bool(plugin, "createLobby", NULL), "request a private lobby with two slots");
    check(!call_bool(plugin, "createLobby", NULL) && fixture_value(FIXTURE_CREATES) == 1, "block duplicate lobby creation");
    check(call_bool(plugin, "leaveLobby", NULL), "cancel creation");
    check(call_bool(plugin, "createLobby", NULL), "start another operation before the canceled callback returns");
    tick_with(plugin, FIXTURE_COMPLETE);
    expect_text(plugin, "coopState", "creating");
    check(fixture_value(FIXTURE_LEFT) == 1, "leave the stale lobby without replacing the new session");
    tick_with(plugin, FIXTURE_COMPLETE);
    expect_text(plugin, "coopState", "waiting");
    check(call_bool(plugin, "isLobbyHost", NULL), "recognize the lobby owner");
    expect_text(plugin, "inviteFriend", "overlay_unavailable");
    fixture_action(FIXTURE_ENABLE_OVERLAY);
    expect_text(plugin, "inviteFriend", "overlay_opened");
    check(fixture_value(FIXTURE_INVITES) == 1, "open Steam's invite dialog once");
    tick_with(plugin, FIXTURE_CONNECTING_STRANGER);
    expect_text(plugin, "coopState", "waiting");
    check(fixture_value(FIXTURE_ACCEPTS) == 0 && fixture_value(FIXTURE_CLOSED) == 1, "reject a nonmember");
    tick_with(plugin, FIXTURE_EARLY_GUEST);
    expect_text(plugin, "coopState", "waiting");
    check(fixture_value(FIXTURE_ACCEPTS) == 0, "wait for the asynchronously updated lobby roster");
    tick_with(plugin, FIXTURE_ROSTER_READY);
    expect_text(plugin, "coopState", "connecting");
    check(fixture_value(FIXTURE_ACCEPTS) == 1, "accept the invited lobby member");
    tick_with(plugin, FIXTURE_CONNECTED);
    exercise_connected_text(plugin);
    tick_with(plugin, FIXTURE_INVALID_MESSAGE);
    expect_text(plugin, "coopState", "failed");
    check(fixture_value(FIXTURE_RELEASES) == 2, "release invalid packets");
    check(fixture_value(FIXTURE_LISTENERS_CLOSED) == 1 && fixture_value(FIXTURE_LEFT) == 2, "leave the failed round cleanly");
    check(call_bool(plugin, "createLobby", NULL), "create a fresh round");
    tick_with(plugin, FIXTURE_COMPLETE);
    expect_text(plugin, "coopState", "waiting");
    tick_with(plugin, FIXTURE_CONNECTING_GUEST);
    tick_with(plugin, FIXTURE_CONNECTED);
    expect_text(plugin, "coopState", "connected");
}

static void guest(AdaLoadedExtension *plugin, const wchar_t *mode) {
    if (wcscmp(mode, L"cold") != 0) {
        expect_text(plugin, "coopState", "idle");
        tick_with(plugin, FIXTURE_INVITE);
    }
    expect_text(plugin, "coopState", "joining");
    check(fixture_value(FIXTURE_JOINS) == 1, "join the Steam invitation once");
    bool retry = wcscmp(mode, L"retry") == 0;
    if (retry) {
        check(call_bool(plugin, "leaveLobby", NULL), "cancel the previous join");
        tick_with(plugin, FIXTURE_INVITE);
        expect_text(plugin, "coopState", "busy");
        tick_with(plugin, FIXTURE_COMPLETE);
        check(fixture_value(FIXTURE_LEFT) == 1, "leave the abandoned join");
        tick_with(plugin, FIXTURE_INVITE);
        expect_text(plugin, "coopState", "joining");
        check(fixture_value(FIXTURE_JOINS) == 2, "retry after Steam completes the cancellation");
    }
    if (wcscmp(mode, L"full") == 0) {
        fixture_action(FIXTURE_LOBBY_FULL);
        tick_with(plugin, FIXTURE_COMPLETE);
        expect_text(plugin, "coopState", "lobby_full");
        return;
    }
    if (wcscmp(mode, L"incompatible") == 0) {
        fixture_action(FIXTURE_WRONG_VERSION);
        tick_with(plugin, FIXTURE_COMPLETE);
        expect_text(plugin, "coopState", "incompatible");
        check(fixture_value(FIXTURE_LEFT) == 1, "release an incompatible lobby before connecting");
        return;
    }
    tick_with(plugin, FIXTURE_COMPLETE);
    expect_text(plugin, "coopState", "connecting");
    check(!call_bool(plugin, "isLobbyHost", NULL), "guest is never treated as the host");
    tick_with(plugin, FIXTURE_CONNECTED);
    exercise_connected_text(plugin);
    tick_with(plugin, FIXTURE_DISCONNECTED);
    expect_text(plugin, "coopState", "disconnected");
    check(fixture_value(FIXTURE_LEFT) == (retry ? 2 : 1), "leave after the peer connection closes");
}

int wmain(int argc, wchar_t **argv) {
    check(argc == 4 || argc == 6, "expected Steam fixture, native adapter, and mode");
    check(ada_extension_load_dependency((const uint16_t *)argv[1]), "load the Steam fixture");
    HMODULE steam = GetModuleHandleW(L"steam_api64.dll");
    check(steam != NULL, "fixture is process resident");
    FARPROC action = GetProcAddress(steam, "AdaFixtureCoopAction");
    FARPROC value = GetProcAddress(steam, "AdaFixtureCoopValue");
    check(action && value, "resolve fixture controls");
    memcpy(&fixture_action, &action, sizeof(action));
    memcpy(&fixture_value, &value, sizeof(value));
    const AdaExtensionIntegerV2 setting = {.key = "appID", .value = 73};
    const AdaExtensionHostV2 host_context = {
        .struct_size = sizeof(host_context), .run_mode = ADA_EXTENSION_RUN_EXPORTED, .integers = &setting, .integer_count = 1
    };
    int32_t failure = 0;
    AdaLoadedExtension *plugin = ada_extension_open((const uint16_t *)argv[2], "adaengine.steamworks", 2, ADA_EXTENSION_ABI_V2, &host_context, &failure);
    check(plugin != NULL, "negotiate the native extension ABI");
    bool hosting = wcscmp(argv[3], L"host") == 0;
    if (hosting) host(plugin);
    else guest(plugin, argv[3]);
    ada_extension_close(plugin);
    if (hosting) check(fixture_value(FIXTURE_LEFT) == 3 && fixture_value(FIXTURE_LISTENERS_CLOSED) == 2 &&
                       fixture_value(FIXTURE_CLOSED) == 3, "release the peer connection, listener, and lobby at game shutdown");
    puts("verified native Steam co-op lifecycle");
    return 0;
}
