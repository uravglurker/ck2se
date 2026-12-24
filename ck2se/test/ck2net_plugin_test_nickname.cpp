// The nickname registration: the 0x38-byte DB on DAT_141667350, its definition vector at +0x10 and
// its name hash at +0x28, the 0x148-byte definition and its name-only shape. The real content
// applier runs over a stand-in of the engine's seam, so the descriptor, the writers and the refusal
// are the shipped ones.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

namespace nickdef = ck2net::content::nickname;

namespace {

std::uint32_t U32At(const void* object, std::size_t offset) {
    std::uint32_t value = 0;
    std::memcpy(&value, static_cast<const unsigned char*>(object) + offset, sizeof(value));
    return value;
}

// The std::string at an object's +0x10, MSVC layout: inline up to 15 bytes, size at +0x20,
// capacity at +0x28.
bool NameIs(const void* object, const char* expected) {
    const auto* bytes = static_cast<const unsigned char*>(object);
    std::uint64_t size = 0;
    std::uint64_t capacity = 0;
    std::memcpy(&size, bytes + 0x20, sizeof(size));
    std::memcpy(&capacity, bytes + 0x28, sizeof(capacity));
    const char* data = reinterpret_cast<const char*>(bytes + 0x10);
    if (capacity > 15) std::memcpy(&data, bytes + 0x10, sizeof(data));
    return data != nullptr && std::strlen(expected) == size &&
           std::memcmp(data, expected, static_cast<std::size_t>(size)) == 0;
}

}  // namespace

void RunNicknameTests(HMODULE module) {
    std::printf("\n[nickname: the 0x38 DB on DAT_141667350, a name and nothing else]\n");
    using namespace ck2net;
    using namespace ck2net::content;

    auto declareContent = reinterpret_cast<int (*)(const char*, const char*, const char*, int,
                                                   int, const DeclaredField*, int)>(
        GetProcAddress(module, "Ck2NetTest_DeclareContent"));
    auto applyContent = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ApplyContent"));
    auto resetApplied = reinterpret_cast<void (*)()>(
        GetProcAddress(module, "Ck2NetTest_ResetContentApplied"));
    auto clearPending = reinterpret_cast<void (*)()>(
        GetProcAddress(module, "Ck2NetTest_ClearPendingContent"));
    auto setContentRegistry = reinterpret_cast<void (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_SetContentRegistry"));
    auto nicknameObject = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_NicknameObject"));
    Check(declareContent != nullptr && applyContent != nullptr && resetApplied != nullptr &&
              clearPending != nullptr && setContentRegistry != nullptr &&
              nicknameObject != nullptr,
          "the nickname seams are exported");
    if (declareContent == nullptr || applyContent == nullptr || resetApplied == nullptr ||
        clearPending == nullptr || setContentRegistry == nullptr || nicknameObject == nullptr)
        return;

    // The descriptor the applier reads: the ids and offsets the reverse proved, so a swapped id in
    // kinds.csv fails here before a run.
    Check(nickdef::kLoaderId == 15326 && nickdef::kDirIndex == 0x14u &&
              nickdef::kWrapper == Ck2NetWrapper::W4,
          "the nickname loader is 15326 (0x140876A10) at dir 0x14, from the W4 body 0x140808EE0");
    Check(nickdef::kCtorId == 15308 && nickdef::kSize == 0x148u &&
              std::strcmp(nickdef::kKind.ctorArgs, "$name") == 0,
          "the ctor is 15308 (0x140875F70), 0x148 bytes, and takes the name and nothing else");
    Check(nickdef::kKind.shape == Ck2NetShape::A1 &&
              nickdef::kKind.insert.kind == Ck2NetInsert::HashVector &&
              nickdef::kInsertId == 4373 && nickdef::kPushId == 2710,
          "the shape is A1: the name hash 4373 and the vector push 2710, the canonical registry");
    Check(nickdef::kRegistryRva == 0x1667350u && nickdef::kKind.registry.indirect == 1 &&
              nickdef::kKind.registry.count == 0x28u && nickdef::kKind.registry.begin == 0x10u,
          "the DB is the singleton behind DAT_141667350, hash at +0x28 and vector at +0x10");
    Check(nickdef::kFieldCount == 0u && nickdef::kKind.fields == nullptr,
          "the kind carries no field: an empty block is a whole definition");
    Check(nickdef::kKind.save == Ck2NetSave::Name,
          "a character's nickname is saved by name and resolved through this registry");

    auto prime = [&]() {
        ResetNicknameStandIn();
        setContentRegistry(NicknameDbSlot());
        clearPending();
        resetApplied();
    };

    // nick_the_cuckoo, as 00_personal_nicknames.txt writes it: name and no field at all.
    {
        prime();
        Check(declareContent("nickname", "testmod", "nick_the_cuckoo", 0, 0, nullptr, 0) == 1,
              "the nickname declares through the table's DeclareContent entry with no field");
        applyContent();
        void* object = nicknameObject("nick_the_cuckoo");
        Check(object != nullptr && NicknameCtorCalls() == 1,
              "one definition is built: the DB's by-name lookup answers it after the append");
        if (object != nullptr) {
            Check(U32At(object, 0x08) == 0x18eu,
                  "the ctor's 0x18e stamp sits at +0x08, as 0x140875F70#L12 writes it");
            Check(NameIs(object, "nick_the_cuckoo"),
                  "the name reads back from the std::string at +0x10");
            Check(static_cast<const unsigned char*>(object)[0x50] == 1,
                  "the ctor's no-chance flag at +0x50 starts set (0x140875F70#L33)");
            Check(U32At(object, 0x140) == 1u,
                  "and the factor at +0x140 starts at 1 (0x140875F70#L38)");
        }
        Check(NicknameVectorCount() == 1,
              "the definition is in the vector at +0x10, not only in the hash");
    }

    // A name the engine's registry already has: nothing to write, so the declaration is refused
    // with one line and the kind builds nothing.
    {
        prime();
        void* shipped = SeedNicknameStandIn("nick_the_hunter");
        Check(shipped != nullptr, "the stand-in DB carries one shipped nickname");
        Check(declareContent("nickname", "testmod", "nick_the_hunter", 0, 0, nullptr, 0) == 1,
              "declaring a name the registry already holds still records");
        applyContent();
        Check(PluginLogged("the registry already holds a definition with that name"),
              "and the refusal is one line saying the registry already holds it");
        Check(NicknameCtorCalls() == 0,
              "nothing is constructed: a no-field kind cannot replace a definition");
        Check(nicknameObject("nick_the_hunter") == shipped,
              "the shipped definition is the one the registry still answers");
    }

    clearPending();
    resetApplied();
    setContentRegistry(nullptr);
    ResetNicknameStandIn();
}

}  // namespace ck2net_test
