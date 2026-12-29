#include <cstddef>
#include <cstdio>
#include <cstring>

#include "modloader.h"
#include "subdivision.h"

// The unnamed namespace gives these symbols internal linkage.
// They are private implementation details of this translation unit.
namespace {

// The mod ID must match the installed folder name and the settings manifest.
constexpr char modId[] = "grade_subdivision";
constexpr char probeKey[] = "probe site";
constexpr char supportedBuild[] = "8bc760ee0dcf";

// Borrowed pointer to the loader's C ABI function table. The loader owns it.
// Do not delete it or retain pointers to game objects beyond their valid lifetime.
const MLApi* api = nullptr;

// ML_TICK runs on the game's main simulation thread. Keep this callback short.
// The site value is an opaque address supplied by the loader, not a C++ object
// that we own or whose layout we know. The probe only calls documented SDK functions.
void onTick(std::uintptr_t site) {
    // KeyPressed detects the rising edge, so holding the key does not flood the log.
    // A missing site means there is no active world to inspect.
    if (!site || !api->KeyPressed(modId, probeKey)) {
        return;
    }

    // The prototype targets single player. Multiplayer ownership and replication
    // must be understood before adding any operation that changes the world.
    int player = -1;
    if (api->Session(&player)) {
        api->Toast("Grade Subdivision probe: single-player only");
        return;
    }

    // PlayerPos writes three coordinates to a caller-owned buffer.
    // Check its status before interpreting the result.
    double position[3] = {};
    if (!api->PlayerPos(site, position)) {
        api->Log(modId, "probe: player position unavailable");
        api->Toast("Grade Subdivision probe: no player position");
        return;
    }

    char controlledName[64] = {};
    const auto controlled = api->Controlled(site);
    if (controlled && api->MachineName(controlled, controlledName, sizeof controlledName) <= 0) {
        controlledName[0] = '\0';
    }
    // Ensure the buffer is null-terminated before passing it to a C string API.
    controlledName[sizeof controlledName - 1] = '\0';

    // Casting the opaque address to void* makes it compatible with printf's %p.
    // This address is diagnostic only and can change between runs because of ASLR and heap allocation.
    api->Log(modId, "probe: build %s, site %p, player (%.3f, %.3f, %.3f), controlled=%s",
        api->game_id, reinterpret_cast<void*>(site), position[0], position[1], position[2],
        controlledName[0] ? controlledName : "(unknown)");

    // Stack-owned buffer: the SDK consumes the text during the Toast call.
    char message[128] = {};
    std::snprintf(message, sizeof message, "Grade Subdivision probe: X %.2f Z %.2f", position[0], position[2]);
    api->Toast(message);
}

} // namespace

// Windows calls DllMain when the DLL is loaded and unloaded. Community Loader's
// SDK explicitly supports binding and subscribing during process attach.
// Do not introduce expensive work, blocking operations or new DLL loads here.
BOOL WINAPI DllMain(HINSTANCE, DWORD reason, LPVOID) {
    if (reason != DLL_PROCESS_ATTACH) {
        return TRUE;
    }

    api = MLBind();
    // MLBind may fall back to an older ABI. Session was introduced in version 5,
    // so accessing that field without checking the version would be unsafe.
    if (!api || api->version < 5) {
        return TRUE;
    }
    // Fail closed on unknown builds. Later memory research is build-specific.
    if (!api->engine || !api->game_id || std::strcmp(api->game_id, supportedBuild) != 0) {
        api->Log(modId, "probe disabled: unsupported game build");
        return TRUE;
    }
    // The C SDK accepts an untyped function pointer; our callback must have
    // the exact signature specified for ML_TICK in modloader.h.
    if (!api->Subscribe(modId, ML_TICK, reinterpret_cast<void*>(&onTick))) {
        api->Log(modId, "probe disabled: tick event unavailable");
        return TRUE;
    }

    api->Log(modId, "ready: read-only SDK probe (Ctrl+Alt+G)");
    return TRUE;
}
