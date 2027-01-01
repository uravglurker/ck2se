// Ck2NetModifierProvider: see ck2net_modifier_provider.h.

#include "ck2net_modifier_provider.h"

#include <cstring>
#include <string>
#include <vector>

namespace
{
    struct Provider
    {
        std::string modId;
        std::string id;
        void* body = nullptr;
        void* state = nullptr;
    };

    std::vector<Provider> g_providers;

    bool TextMatches(const std::string& text, const char* other) noexcept
    {
        return other != nullptr && text == other;
    }
}

int Ck2NetModifierProvider_Register(const char* modId, const char* id, void* body, void* state)
{
    if (modId == nullptr || modId[0] == '\0' || id == nullptr || id[0] == '\0' || body == nullptr)
        return CK2NET_MODIFIER_PROVIDER_REFUSED;
    if (std::strlen(id) > CK2NET_MODIFIER_PROVIDER_ID_MAX)
        return CK2NET_MODIFIER_PROVIDER_REFUSED;

    for (const Provider& existing : g_providers)
        if (TextMatches(existing.modId, modId) && TextMatches(existing.id, id))
            return CK2NET_MODIFIER_PROVIDER_DUPLICATE;

    if (static_cast<int>(g_providers.size()) >= CK2NET_MODIFIER_PROVIDER_MAX)
        return CK2NET_MODIFIER_PROVIDER_FULL;

    try
    {
        g_providers.push_back(Provider{modId, id, body, state});
    }
    catch (...)
    {
        return CK2NET_MODIFIER_PROVIDER_FULL;
    }
    return CK2NET_MODIFIER_PROVIDER_REGISTERED;
}

int Ck2NetModifierProvider_Count(void)
{
    return static_cast<int>(g_providers.size());
}

int Ck2NetModifierProvider_At(int index, const char** modId, const char** id, void** body,
                              void** state)
{
    if (index < 0 || index >= static_cast<int>(g_providers.size()))
        return 0;
    const Provider& provider = g_providers[static_cast<std::size_t>(index)];
    if (modId != nullptr) *modId = provider.modId.c_str();
    if (id != nullptr) *id = provider.id.c_str();
    if (body != nullptr) *body = provider.body;
    if (state != nullptr) *state = provider.state;
    return 1;
}

void Ck2NetModifierProvider_Reset(void)
{
    g_providers.clear();
}
