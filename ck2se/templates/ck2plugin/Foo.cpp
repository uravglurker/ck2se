#include "ck2se_plugin_api.h"

#include <cstdio>

namespace {

constexpr const char* kPluginName = "ModName";
constexpr const char* kPluginAuthor = "Your Name";

}  // namespace

CK2SE_PLUGIN_EXPORT Ck2sePluginVersionData Ck2sePlugin_Version = [] {
    Ck2sePluginVersionData data{};
    data.dataVersion = kCk2sePluginVersionDataVersion;
    data.pluginVersion = MakeVersion(1, 0, 0, 0);
    data.minimumCk2seVersion = kCk2seVersion;
    data.compatibleBuilds[0] = kCk2RuntimeVersion;
    std::snprintf(data.name, sizeof(data.name), "%s", kPluginName);
    std::snprintf(data.author, sizeof(data.author), "%s", kPluginAuthor);
    return data;
}();

CK2SE_PLUGIN_EXPORT bool Ck2sePlugin_Load(const Ck2seInterface* ck2se) {
    if (ck2se == nullptr) return false;
    const PluginHandle handle = ck2se->GetPluginHandle();

    const auto* logging =
        static_cast<const Ck2seLoggingInterface*>(ck2se->QueryInterface(kInterface_Logging));
    if (logging == nullptr || logging->interfaceVersion < 1) return false;

    logging->Log(handle, kLogLevel_Info, "load: ModName ready");
    return true;
}
