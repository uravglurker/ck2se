// The plugin loader's shared seam: the registry record, the discovery types and the few helpers
// the three translation units call across. plugin_loader.cpp keeps the registry and the interface
// thunks; plugin_discovery.cpp owns the path helpers, the .mod descriptors and the source scan;
// plugin_load.cpp owns the validation and the load sequence.
#pragma once

#include "plugin_loader.h"

#include "event_bus.h"
#include "host_image.h"
#include "log.h"
#include "save_hook.h"
#include "user_directory.h"
#include "config.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <climits>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cwctype>
#include <mutex>
#include <string>
#include <vector>

namespace ck2se {
namespace plugin_loader_detail {

// Fixed buffers, not std::string: the fault reporter runs where the heap may be dead.
constexpr std::size_t kPluginFaultNameMax = 64;
constexpr std::size_t kPluginFaultModNameMax = 64;

struct PluginFaultIdentity {
    char name[kPluginFaultNameMax];
    char modName[kPluginFaultModNameMax];
};

struct PluginRecord {
    PluginHandle handle;
    std::string name;
    std::string modName;
    HMODULE module;
    PluginFaultIdentity* faultIdentity;
    std::wstring dllPath;
    std::wstring configPath;  // full path of the config file actually used, empty when absent
    PluginConfig config;
};

struct PluginIdentity {
    std::string name;
    std::string modName;
};

inline std::mutex g_registryMutex;
inline std::vector<PluginRecord> g_plugins;
inline PluginHandle g_nextHandle = 1;

inline std::atomic<AddressLookupFn> g_addressLookup{nullptr};

constexpr std::size_t kMaxPluginHooks = 256;

struct OwnedHook {
    HookHandle handle{};
    PluginHandle plugin = kPluginHandle_Invalid;
};

inline std::mutex g_hookMutex;
inline OwnedHook g_ownedHooks[kMaxPluginHooks];

inline thread_local PluginHandle t_currentPlugin = kPluginHandle_Invalid;

struct PluginSource {
    std::wstring path;
    std::wstring fileName;
    std::string modName;  // empty for a core plugin
};

struct SeenSource {
    std::wstring path;
    std::string origin;
};

struct ModDescriptor {
    std::wstring descriptorPath;
    std::wstring directory;
    std::wstring folderName;
    std::string name;
};

constexpr std::size_t kMaxDescriptorBytes = 1024u * 1024u;

enum class FileRead { Ok, TooLarge, Missing, Failed };

struct EnabledModList {
    bool known = false;
    bool unreadable = false;
    std::string source;
    std::vector<std::wstring> tokens;
};

constexpr std::size_t kMaxSettingsBytes = 1024u * 1024u;

enum class SettingsSet { Missing, Unreadable, NotStated, Stated };

enum class DirScan { Ok, Missing, Failed };

constexpr unsigned long kCppExceptionCode = 0xE06D7363ul;

constexpr DWORD kEnvironmentValueMax = 4096;

void CopyFaultLabel(char* out, std::size_t capacity, const std::string& text);
PluginFaultIdentity* NewFaultIdentity(const std::string& name, const std::string& modName);
PluginIdentity IdentityOf(PluginHandle handle);
PluginFaultIdentity* FaultIdentityOf(PluginHandle handle);
const char* ExceptionText(std::uint32_t code) noexcept;
const char* FaultAccessText(HookFaultAccess access) noexcept;
const char* FaultSiteText(HookFaultSite site) noexcept;
std::string FormatVersion(std::uint32_t version);
std::string BoundedString(const char* data, std::size_t capacity);
std::wstring JoinPath(const std::wstring& directory, const std::wstring& leaf);
std::string FileStem(const std::wstring& fileName);
void LogPluginLine(LogLevel level, const std::string& label, const std::string& modName,
                   const char* format, ...);
void LogPluginHandle(LogLevel level, PluginHandle plugin, const char* format, ...);
const Ck2seInterface& HostInterface();
void HookFaultThunk(void* context, const HookFaultDetails& fault,
                    bool chain_continues) noexcept;
void RemoveRecord(PluginHandle handle);
void ReleasePluginHooks(PluginHandle plugin);

std::wstring TrimSpaces(const std::wstring& text);
bool IsAbsolutePath(const std::wstring& path);
std::wstring FullPath(const std::wstring& path);
std::wstring LeafName(const std::wstring& path);
std::wstring ParentDirectory(const std::wstring& path);
bool DirectoryExists(const std::wstring& path);
bool SamePath(const std::wstring& left, const std::wstring& right);
FileRead ReadSmallFile(const std::wstring& path, std::size_t maxBytes, std::string& bytes,
                       DWORD* errorOut);
std::wstring DecodeText(const std::string& bytes);
bool ResolveModDescriptor(const std::wstring& descriptorPath, const std::wstring& baseDirectory,
                          ModDescriptor& out, bool quiet);
void SortFileNames(std::vector<std::wstring>& names);
std::vector<ModDescriptor> ReadModDescriptors(const std::wstring& modDirectory,
                                              const std::wstring& baseDirectory, bool quiet);
std::vector<std::wstring> SplitList(const std::wstring& text);
std::vector<std::wstring> CommandLineTokens(const wchar_t* commandLine);
bool FindLastModsValue(const std::wstring& text, std::wstring& value);
std::vector<std::wstring> QuotedListTokens(const std::wstring& value);
SettingsSet ReadSettingsEnabledMods(const std::wstring& userDirectory,
                                    std::vector<std::wstring>& tokens);
EnabledModList ReadEnabledModList();
bool DescriptorMatchesToken(const ModDescriptor& descriptor, const std::wstring& baseDirectory,
                            const std::wstring& token);
bool DescriptorIsEnabled(const ModDescriptor& descriptor, const std::wstring& baseDirectory,
                         const std::vector<std::wstring>& tokens);
DirScan ListDllFiles(const std::wstring& directory, std::vector<std::wstring>& fileNames,
                     DWORD& errorOut);
void CollectModPluginSources(std::vector<PluginSource>& sources);

bool CallPluginLoad(Ck2sePluginLoadFn load, const Ck2seInterface* host,
                    unsigned long& exceptionCode);
bool LoadOne(const std::wstring& path, const std::wstring& fileName,
             const std::string& modName, std::string* reasonOut);
void FormatFaultSite(char* out, std::size_t capacity,
                     const HookFaultDetails& fault) noexcept;

}  // namespace plugin_loader_detail
}  // namespace ck2se
