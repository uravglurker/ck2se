// Seven detours on the CK2 3.3.3 save and load paths, one listener each.
#pragma once

#include "ck2se_plugin_api.h"

#include <cstddef>
#include <cstdint>

namespace ck2se {

struct SaveHookAddresses {
    void* serialiser = nullptr;        // 0x140C369D0, compressed stream writer
    void* magic_serialiser = nullptr;  // 0x140C36F10, plain payload writer
    void* save_call = nullptr;         // 0x140680E40, named save; event on return
    void* console_save = nullptr;      // 0x140681100, console save body; event on return
    void* auto_save = nullptr;         // 0x14065B490, autosave body; event on return
    void* load_begin = nullptr;        // 0x14077E900, local load entry
    void* load_payload = nullptr;      // 0x14077ED90, payload loader; event on return
    void* world_global = nullptr;      // &DAT_141666CA0
};

bool SaveHookStart();
void SaveHookStop();

bool SaveHookAddListener(PluginHandle plugin, const char* plugin_name,
                         Ck2seSaveEventCallback callback);
void SaveHookRemoveListeners(PluginHandle plugin);
std::size_t SaveHookListenerCount();

// The harness installs on stand-in functions and supplies the write directory.
bool SaveHookStartForTests(const SaveHookAddresses& addresses, const char* write_dir);
void SaveHookStopForTests();
const char* SaveHookLastError();

}  // namespace ck2se
