#include "AdaNativeExtension.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

static void check(int success, const char *message) {
    if (!success) {
        fprintf(stderr, "%s\n", message);
        exit(1);
    }
}

static void status(AdaLoadedExtension *plugin, const char *method, const char *name, const char *expected) {
    AdaExtensionValueV1 argument = {0};
    AdaExtensionValueV1 result = {0};
    uint8_t bytes[40];
    argument.type = ADA_EXTENSION_STRING;
    argument.bytes = (const uint8_t *)name;
    argument.byte_count = (uint32_t)strlen(name);
    check(ada_extension_invoke(plugin, method, &argument, 1, &result, bytes, sizeof(bytes)) == 0 &&
          result.type == ADA_EXTENSION_STRING && result.byte_count == strlen(expected) &&
          memcmp(bytes, expected, result.byte_count) == 0, expected);
}

static void coop_status(AdaLoadedExtension *plugin, const char *expected) {
    AdaExtensionValueV1 result = {0};
    uint8_t bytes[64];
    check(ada_extension_invoke(plugin, "coopState", NULL, 0, &result, bytes, sizeof(bytes)) == 0 &&
          result.type == ADA_EXTENSION_STRING && result.byte_count == strlen(expected) &&
          memcmp(bytes, expected, result.byte_count) == 0, "co-op reports its capability independently of achievements");
}

static int value(HMODULE library, const char *name) {
    FARPROC pointer = GetProcAddress(library, name);
    int (*function)(void);
    check(pointer != NULL, name);
    memcpy(&function, &pointer, sizeof(function));
    return function();
}

int wmain(int argc, wchar_t **argv) {
    check(argc == 4, "expected Steam fixture, adapter path, and launch mode");
    const int developer = wcscmp(argv[3], L"developer") == 0;
    check(ada_extension_load_dependency((const uint16_t *)argv[1]), "load the pinned fixture");
    HMODULE valve = GetModuleHandleW(L"steam_api64.dll");
    check(valve != NULL, "fixture is process resident");
    const AdaExtensionIntegerV2 setting = {.key = "appID", .value = 73};
    const AdaExtensionHostV2 host = {
        .struct_size = sizeof(host), .run_mode = developer ? ADA_EXTENSION_RUN_WINDOW_PLAY : ADA_EXTENSION_RUN_EXPORTED,
        .integers = &setting, .integer_count = 1
    };
    int32_t failure = 0;
    AdaLoadedExtension *plugin = ada_extension_open((const uint16_t *)argv[2], "adaengine.steamworks", 2, ADA_EXTENSION_ABI_V2, &host, &failure);
    check(plugin != NULL, "negotiate the native extension ABI");
    check((GetFileAttributesW(L"steam_appid.txt") != INVALID_FILE_ATTRIBUTES) == developer, "developer file is mode scoped");
    AdaExtensionValueV1 available = {0};
    check(ada_extension_invoke(plugin, "isAvailable", NULL, 0, &available, NULL, 0) == 0 &&
          available.type == ADA_EXTENSION_BOOL && available.integer == 1, "available");
    coop_status(plugin, "unavailable");
    status(plugin, "achievementStatus", "FIRST_CRYSTALS", "idle");
    status(plugin, "unlockAchievement", "FIRST_CRYSTALS", "pending");
    status(plugin, "achievementStatus", "FIRST_CRYSTALS", "pending");
    ada_extension_tick(plugin);
    status(plugin, "achievementStatus", "FIRST_CRYSTALS", "pending");
    ada_extension_tick(plugin);
    status(plugin, "achievementStatus", "FIRST_CRYSTALS", "confirmed");
    status(plugin, "unlockAchievement", "FIRST_CRYSTALS", "confirmed");
    status(plugin, "unlockAchievement", "UNKNOWN", "pending");
    ada_extension_tick(plugin);
    status(plugin, "achievementStatus", "UNKNOWN", "failed");
    check(value(valve, "AdaFixtureStores") == 1, "only one Steam store");
    if (developer) {
        check(CreateDirectoryW(L"other", NULL) && SetCurrentDirectoryW(L"other"), "change game working directory");
        HANDLE unrelated = CreateFileW(L"steam_appid.txt", GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
        check(unrelated != INVALID_HANDLE_VALUE, "create a similarly named file in a different directory");
        CloseHandle(unrelated);
    }
    ada_extension_close(plugin);
    if (developer) {
        check(GetFileAttributesW(L"steam_appid.txt") != INVALID_FILE_ATTRIBUTES, "preserve unrelated file");
        check(SetCurrentDirectoryW(L".."), "restore fixture working directory");
    }
    check(value(valve, "AdaFixtureClosures") == 1, "one Steam shutdown");
    check(GetFileAttributesW(L"steam_appid.txt") == INVALID_FILE_ATTRIBUTES, "development file cleanup");
    puts("verified native Steamworks lifecycle");
    return 0;
}
