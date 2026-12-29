#include "ck2net_internal.h"

namespace ck2net_internal {

namespace {

// The MSVC std::string layout the engine objects carry: size at +0x10, capacity at +0x18,
// inline buffer below 16 bytes or a heap pointer otherwise.
std::string ReadObjectName(const void* object, std::size_t offset) {
    std::string text;
    if (object == nullptr) return text;
    const auto* bytes = static_cast<const unsigned char*>(object) + offset;
    std::size_t size = 0;
    std::size_t capacity = 0;
    std::memcpy(&size, bytes + 0x10, sizeof(size));
    std::memcpy(&capacity, bytes + 0x18, sizeof(capacity));
    if (size > 4096) return text;
    if (capacity < 16) {
        if (size > 15) return text;
        text.assign(reinterpret_cast<const char*>(bytes), size);
        return text;
    }
    const char* heap = nullptr;
    std::memcpy(&heap, bytes, sizeof(heap));
    if (heap != nullptr && size > 0) text.assign(heap, size);
    return text;
}

struct LawCacheSlot {
    const char* name;
    std::size_t managerOffset;
};

constexpr LawCacheSlot kLawCacheSlots[] = {
    {"agnatic_succession", 0x2c0},
    {"cognatic_succession", 0x2c8},
    {"true_cognatic_succession", 0x2d0},
    {"enatic_succession", 0x2d8},
    {"enatic_cognatic_succession", 0x2e0},
    {"succ_seniority", 0x2e8},
    {"succ_primogeniture", 0x2f0},
    {"succ_ultimogeniture", 0x2f8},
    {"succ_nomad_succession", 0x300},
    {"imperial_administration", 0x308},
    {"build_hospital", 0x310},
    {"request_sponsored_baptism", 0x318},
};

void PushOnce(void* vector, void* object, const ck2net::Ck2NetKindDesc& kind) {
    if (vector == nullptr || object == nullptr || VectorHas(vector, object)) return;
    PushBackFn push = g_pushBack;
    if (push == nullptr) push = reinterpret_cast<PushBackFn>(ContentResolveId(kind.insert.push));
    if (push != nullptr) {
        void* value = object;
        push(vector, &value);
    }
}

}  // namespace

bool ContentLinkParent(const ck2net::Ck2NetKindDesc& kind, void* registry, void* object,
                       const char* parentName) {
    if (registry == nullptr || object == nullptr) return false;
    if (std::strcmp(kind.kind, "law") != 0) return false;
    auto* manager = static_cast<unsigned char*>(registry) - kind.registry.add;
    if (parentName != nullptr && parentName[0] != '\0') {
        auto attach = reinterpret_cast<void(__cdecl*)(void*, void*, void*)>(
            ContentResolveId(kind.parent.createId));
        auto assign = reinterpret_cast<void(__cdecl*)(void*, const char*, std::size_t)>(
            ContentResolveId(kIdContentStringAssign));
        if (attach == nullptr || assign == nullptr) return false;
        alignas(16) unsigned char text[0x20] = {};
        *reinterpret_cast<std::size_t*>(text + 0x18) = 15;
        assign(text, parentName, std::strlen(parentName));
        attach(manager, object, text);
        return true;
    }
    void* cell = ContentResolveRva(kLawDefaultGroupCellRva);
    if (cell == nullptr) return false;
    void* defaultGroup = *static_cast<void**>(cell);
    if (defaultGroup == nullptr) return false;
    auto attach = reinterpret_cast<void(__cdecl*)(void*, void*)>(
        ContentResolveId(kIdLawAttachDefaultGroup));
    if (attach == nullptr) return false;
    attach(object, defaultGroup);
    return true;
}

void ContentAfterInsertLawAndGroup(const ck2net::Ck2NetKindDesc& kind, void* registry,
                                   void* object) {
    if (registry == nullptr || object == nullptr) return;
    auto* manager = static_cast<unsigned char*>(registry) - kind.registry.add;
    if (std::strcmp(kind.kind, "law") == 0) {
        const std::string name = ReadObjectName(object, kind.nameOffset);
        for (const LawCacheSlot& slot : kLawCacheSlots) {
            if (name == slot.name) {
                std::memcpy(manager + slot.managerOffset, &object, sizeof(object));
                break;
            }
        }
        if (static_cast<unsigned char*>(object)[0x92c] != 0)
            PushOnce(manager + 0x2a8, object, kind);
        return;
    }
    if (std::strcmp(kind.kind, "law_group") == 0) {
        const std::string name = ReadObjectName(object, kind.nameOffset);
        if (name == "crown_authority")
            std::memcpy(manager + 0x320, &object, sizeof(object));
        if (static_cast<unsigned char*>(object)[0xd0] != 0)
            PushOnce(manager + 0x290, object, kind);
    }
}

}  // namespace ck2net_internal
