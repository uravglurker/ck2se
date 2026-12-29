// Plugin loading: enumeration, export resolution, version negotiation, Load.
#pragma once

#include "ck2se_plugin_api.h"

#include <cstddef>
#include <string>
#include <vector>

namespace ck2se {

struct PluginLoadSummary {
    std::size_t candidates = 0;
    std::size_t loaded = 0;
    std::size_t rejected = 0;
};

struct EnabledModFolder {
    std::wstring directory;
    std::string name;
};

struct EnabledModFolders {
    bool listKnown = false;
    std::string source;  // where the enabled list came from; empty when none is stated
    std::vector<EnabledModFolder> mods;
};

EnabledModFolders EnabledModFoldersInModOrder();

PluginLoadSummary LoadCorePlugins(const wchar_t* pluginsDirectory);

PluginLoadSummary LoadModPlugins(const wchar_t* pluginsDirectory,
                                 const PluginLoadSummary& coreSummary);

std::size_t EnabledNetFolders(char* buffer, std::size_t capacity);
// Bundled mods live in <core directory>\mods\<id>\ck2se\net, beside ck2se.dll and plugins.
std::vector<std::wstring> BundledNetFoldersIn(const std::wstring& coreDirectory);
std::size_t EnabledNetFoldersFor(const std::wstring& coreDirectory, char* buffer,
                                 std::size_t capacity);

bool IsPluginNamedLoaded(const char* name);

PluginLoadSummary LoadAllPlugins(const wchar_t* pluginsDirectory);

std::string PluginNameOf(PluginHandle handle);
bool IsLoadedPlugin(PluginHandle handle);

PluginHandle CurrentPluginHandle() noexcept;

using AddressLookupFn = bool (*)(std::uint64_t id, std::uintptr_t& address);
void SetAddressLookup(AddressLookupFn lookup);

// Allocation-free: it runs inside a vectored exception handler.
void FormatHookFaultMessage(char* out, std::size_t capacity,
                            const HookFaultDetails& fault,
                            bool chainContinues) noexcept;

void HoldRegistryLocksForTest(bool hold) noexcept;

const Ck2seInterface& HostInterfaceForPlugins();

class PluginContextScope {
public:
    explicit PluginContextScope(PluginHandle handle) noexcept;
    ~PluginContextScope();

    PluginContextScope(const PluginContextScope&) = delete;
    PluginContextScope& operator=(const PluginContextScope&) = delete;

private:
    PluginHandle previous_;
};

}  // namespace ck2se
