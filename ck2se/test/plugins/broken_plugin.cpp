#include "ck2se_plugin_api.h"

#if !defined(BROKEN_MODE)
#error "define BROKEN_MODE"
#endif

namespace {

#if BROKEN_MODE == 1
constexpr const char* kPluginName = "BrokenMissingLoad";
constexpr std::uint32_t kDataVersion = kCk2sePluginVersionDataVersion;
constexpr std::uint32_t kMinimumCk2se = kCk2seVersion;
constexpr std::uint32_t kCompatibleBuild = 0x03030000u;  // 3.3.0.0, unused
#elif BROKEN_MODE == 2
#elif BROKEN_MODE == 3
constexpr const char* kPluginName = "BrokenBadBuild";
constexpr std::uint32_t kDataVersion = kCk2sePluginVersionDataVersion;
constexpr std::uint32_t kMinimumCk2se = kCk2seVersion;
constexpr std::uint32_t kCompatibleBuild = 0x03030200u;  // 3.3.2.0
#elif BROKEN_MODE == 4
constexpr const char* kPluginName = "BrokenLoadFalse";
constexpr std::uint32_t kDataVersion = kCk2sePluginVersionDataVersion;
constexpr std::uint32_t kMinimumCk2se = kCk2seVersion;
constexpr std::uint32_t kCompatibleBuild = 0x03030300u;
#elif BROKEN_MODE == 5
constexpr const char* kPluginName = "BrokenThrow";
constexpr std::uint32_t kDataVersion = kCk2sePluginVersionDataVersion;
constexpr std::uint32_t kMinimumCk2se = kCk2seVersion;
constexpr std::uint32_t kCompatibleBuild = 0x03030300u;
#elif BROKEN_MODE == 6
constexpr const char* kPluginName = "BrokenCrash";
constexpr std::uint32_t kDataVersion = kCk2sePluginVersionDataVersion;
constexpr std::uint32_t kMinimumCk2se = kCk2seVersion;
constexpr std::uint32_t kCompatibleBuild = 0x03030300u;
#elif BROKEN_MODE == 7
constexpr const char* kPluginName = "BrokenNewExtender";
constexpr std::uint32_t kDataVersion = kCk2sePluginVersionDataVersion;
constexpr std::uint32_t kMinimumCk2se = 0x09000000u;  // 9.0.0.0
constexpr std::uint32_t kCompatibleBuild = 0x03030300u;
#elif BROKEN_MODE == 8
constexpr const char* kPluginName = "BrokenNewDataVersion";
constexpr std::uint32_t kDataVersion = kCk2sePluginVersionDataVersion + 1;
constexpr std::uint32_t kMinimumCk2se = kCk2seVersion;
constexpr std::uint32_t kCompatibleBuild = 0x03030300u;
#elif BROKEN_MODE == 9
constexpr const char* kPluginName = "BrokenNoBuilds";
constexpr std::uint32_t kDataVersion = kCk2sePluginVersionDataVersion;
constexpr std::uint32_t kMinimumCk2se = kCk2seVersion;
constexpr std::uint32_t kCompatibleBuild = 0;  // empty list: declares nothing
#elif BROKEN_MODE == 10
constexpr const char* kPluginName = "BrokenHookThenFail";
constexpr std::uint32_t kDataVersion = kCk2sePluginVersionDataVersion;
constexpr std::uint32_t kMinimumCk2se = kCk2seVersion;
constexpr std::uint32_t kCompatibleBuild = 0x03030300u;
#elif BROKEN_MODE == 11
constexpr const char* kPluginName = "BrokenFunctionVersion";
constexpr std::uint32_t kDataVersion = kCk2sePluginVersionDataVersion;
constexpr std::uint32_t kMinimumCk2se = kCk2seVersion;
constexpr std::uint32_t kCompatibleBuild = 0x03030300u;
#else
#error "unknown BROKEN_MODE"
#endif

#if BROKEN_MODE != 2
void CopyText(char* destination, std::size_t capacity, const char* source) {
    if (capacity == 0) return;
    std::size_t index = 0;
    while (index + 1 < capacity && source[index] != '\0') {
        destination[index] = source[index];
        ++index;
    }
    destination[index] = '\0';
}

Ck2sePluginVersionData BuildVersionData() {
    Ck2sePluginVersionData data{};
    data.dataVersion = kDataVersion;
    data.pluginVersion = MakeVersion(0, 1, 0, 0);
    data.minimumCk2seVersion = kMinimumCk2se;
    data.compatibleBuilds[0] = kCompatibleBuild;
    CopyText(data.name, kPluginNameMax, kPluginName);
    CopyText(data.author, kPluginAuthorMax, "fixture");
    return data;
}
#endif

#if BROKEN_MODE == 10
constexpr std::uint64_t kHookId = 0xB2B2ull;
void HookDetour() {}
#endif

}  // namespace

#if BROKEN_MODE != 2
#if BROKEN_MODE == 11
CK2SE_PLUGIN_EXPORT const Ck2sePluginVersionData* Ck2sePlugin_Version() {
    static const Ck2sePluginVersionData data = BuildVersionData();
    return &data;
}
#else
CK2SE_PLUGIN_EXPORT Ck2sePluginVersionData Ck2sePlugin_Version = BuildVersionData();
#endif
#endif

#if BROKEN_MODE != 1
#if BROKEN_MODE == 5
#pragma warning(push)
#pragma warning(disable : 4297)  // extern "C" is not assumed nothrow in this fixture
#endif
CK2SE_PLUGIN_EXPORT bool Ck2sePlugin_Load(const Ck2seInterface* ck2se) {
    static_cast<void>(ck2se);  // the modes that never touch the interface
#if BROKEN_MODE == 3
    return true;
#elif BROKEN_MODE == 4
    return false;
#elif BROKEN_MODE == 5
    throw 42;
#elif BROKEN_MODE == 6
    *reinterpret_cast<volatile int*>(0) = 1;
    return false;
#elif BROKEN_MODE == 10
    if (ck2se == nullptr) return false;
    void* trampoline = ck2se->QueryInterface(kInterface_Trampoline);
    if (trampoline == nullptr) return false;
    const auto* interface = static_cast<const Ck2seTrampolineInterface*>(trampoline);
    ck2se::HookHandle installed{};
    if (!interface->InstallByID(ck2se->GetPluginHandle(), kHookId,
                                reinterpret_cast<void*>(&HookDetour), &installed)) {
        return false;
    }
    return false;
#else
    return true;
#endif
}
#if BROKEN_MODE == 5
#pragma warning(pop)
#endif
#endif
