#include "ck2net_internal.h"

namespace ck2net_internal {

namespace {

constexpr std::size_t kTraitNameOffset = 0x368;
constexpr std::size_t kTraitOrdinalOffset = 0xE8C;
constexpr std::size_t kTraitInheritChanceOffset = 0xEDC;
constexpr std::size_t kTraitCasteTierOffset = 0xEF8;

// The MSVC std::string layout the engine objects carry: size at +0x10, capacity at +0x18,
// inline buffer below 16 bytes or a heap pointer otherwise.
std::string ReadTraitString(const void* object, std::size_t offset) {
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

void SetCachedPointer(void* database, std::size_t offset, void* object) {
    std::memcpy(static_cast<unsigned char*>(database) + offset, &object, sizeof(object));
}

void PushTraitVector(void* database, std::size_t vectorOffset, void* object,
                     const ck2net::Ck2NetKindDesc& kind) {
    void* vector = static_cast<unsigned char*>(database) + vectorOffset;
    if (VectorHas(vector, object)) return;
    PushBackFn push = g_pushBack;
    if (push == nullptr) push = reinterpret_cast<PushBackFn>(ContentResolveId(kind.insert.push));
    if (push != nullptr) {
        void* value = object;
        push(vector, &value);
    }
}

}  // namespace

// The loader's post-parse fan-out (0x140AAA0C0#L339-L395 and #L396-L643): the independent
// category vectors, the cached special-trait pointers and the special-name flags are built from
// the flags and the script name. The all-traits vector and the name hash are inserted by the
// generic hash+vector insert; this pass is not idempotent and runs for new traits only.
void ContentAfterInsertTrait(const ck2net::Ck2NetKindDesc& kind, void* registry, void* object) {
    if (registry == nullptr || object == nullptr) return;
    auto* database = static_cast<unsigned char*>(registry) - kind.registry.add;
    auto* trait = static_cast<unsigned char*>(object);

    std::int32_t inheritChance = 0;
    std::memcpy(&inheritChance, trait + kTraitInheritChanceOffset, sizeof(inheritChance));
    if (inheritChance > 0) PushTraitVector(database, 0xD0, object, kind);
    if (trait[0xF15] != 0) PushTraitVector(database, 0xE8, object, kind);
    if (trait[0xF04] != 0) PushTraitVector(database, 0x100, object, kind);
    if (trait[0xF05] != 0) PushTraitVector(database, 0x118, object, kind);
    if (trait[0xF06] != 0) PushTraitVector(database, 0x130, object, kind);
    if (trait[0xF16] != 0 && trait[0xF17] == 0) PushTraitVector(database, 0x148, object, kind);
    if (trait[0xF2D] != 0) PushTraitVector(database, 0x190, object, kind);
    if (trait[0xF30] != 0) PushTraitVector(database, 0x1A8, object, kind);

    std::int32_t casteTier = 0;
    std::memcpy(&casteTier, trait + kTraitCasteTierOffset, sizeof(casteTier));
    if (casteTier != 0) {
        PushTraitVector(database, 0x160, object, kind);
        if (casteTier == 1) SetCachedPointer(database, 0x240, object);
        else if (casteTier == 3) SetCachedPointer(database, 0x248, object);
        else if (casteTier == 2) SetCachedPointer(database, 0x250, object);
    }
    if (!ReadTraitString(object, 0xE68).empty())
        PushTraitVector(database, 0x178, object, kind);

    if (trait[0xF0D] != 0) SetCachedPointer(database, 0x1C0, object);
    if (trait[0xF0E] != 0) SetCachedPointer(database, 0x1C8, object);

    const std::string name = ReadTraitString(object, kTraitNameOffset);
    if (name == "bastard") {
        SetCachedPointer(database, 0x1D0, object);
        trait[0xF1A] = 1;
    } else if (name == "legit_bastard") {
        SetCachedPointer(database, 0x1D8, object);
    }
    if (name == "pregnant") {
        SetCachedPointer(database, 0x1E0, object);
        trait[0xF1C] = 1;
    } else if (name == "excommunicated") {
        SetCachedPointer(database, 0x1E8, object);
        trait[0xF1D] = 1;
    } else if (name == "kinslayer") {
        SetCachedPointer(database, 0x1F0, object);
        trait[0xF1E] = 1;
    } else if (name == "homosexual") {
        SetCachedPointer(database, 0x1F8, object);
        trait[0xF1F] = 1;
    }
    if (name == "crusader" || name == "mujahid") trait[0xF20] = 1;
    if (name == "imbecile") trait[0xF2F] = 1;
    if (name == "twin") {
        SetCachedPointer(database, 0x200, object);
        trait[0xF21] = 1;
    }
    if (name == "sayyid") {
        SetCachedPointer(database, 0x208, object);
        trait[0xF24] = 1;
    }
    if (name == "mirza") {
        SetCachedPointer(database, 0x210, object);
        trait[0xF23] = 1;
    }
    if (name == "born_in_the_purple") {
        SetCachedPointer(database, 0x218, object);
        trait[0xF25] = 1;
    }
    if (name == "siege_leader") SetCachedPointer(database, 0x220, object);
    if (name == "monk") SetCachedPointer(database, 0x228, object);
    if (name == "nun") SetCachedPointer(database, 0x230, object);

    if (trait[0xF19] != 0) {
        SetCachedPointer(database, 0x238, object);
    } else if (trait[0xF14] != 0) {
        PushTraitVector(database, 0xA0, object, kind);
        std::uint32_t attribute = 0;
        std::memcpy(&attribute, trait + 0xF10, sizeof(attribute));
        static constexpr std::size_t kAttributeVectors[5] = {0x40, 0x70, 0x58, 0x28, 0x88};
        PushTraitVector(database, attribute < 5 ? kAttributeVectors[attribute] : 0x40u, object,
                        kind);
    } else if (trait[0xF0A] == 0) {
        PushTraitVector(database, 0xB8, object, kind);
    }
}

}  // namespace ck2net_internal
