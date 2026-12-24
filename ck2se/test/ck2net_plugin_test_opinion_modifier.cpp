// The opinion-modifier registration: the 0x12 registry, the ctor at +0x10/+0x50 and the
// opinion at +0x54, through the table's DeclareContent entry (ABI 44).
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

namespace opiniondef = ck2net::content::opinion_modifier;

void RunOpinionModifierTests(HMODULE module) {
    std::printf("\n[opinion modifier: the 0x12 registry and the opinion at +0x54]\n");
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
    auto object = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_OpinionModifierObject"));
    Check(declareContent != nullptr && applyContent != nullptr && resetApplied != nullptr &&
              clearPending != nullptr && setContentRegistry != nullptr && object != nullptr,
          "the opinion-modifier seams are exported");
    if (declareContent == nullptr || applyContent == nullptr || resetApplied == nullptr ||
        clearPending == nullptr || setContentRegistry == nullptr || object == nullptr)
        return;

    // The descriptor the applier reads: the registry root, ctor and insert ids are the ones the
    // reverse proved, so a swapped id in kinds.csv fails here before a run.
    Check(opiniondef::kCtorId == 15649,
          "the opinion-modifier ctor id is 15649 (0x1408B0CB0)");
    Check(opiniondef::kInsertId == 4373,
          "the opinion-modifier insert id is 4373 (FUN_1401AC860, the name hash)");
    Check(opiniondef::kPushId == 2710,
          "the opinion-modifier push id is 2710 (FUN_1400B21E0, the vector append)");
    Check(opiniondef::kRegistryRva == 0x1667390u &&
              opiniondef::kKind.registry.indirect == 1 &&
              opiniondef::kKind.registry.add == 0x240u,
          "the registry root is DAT_141667390 dereferenced, then +0x240");
    Check(opiniondef::kKind.nameOffset == 0x10u && opiniondef::kKind.idField == 0x50u &&
              opiniondef::kKind.idWidth == 4u,
          "the name is the std::string at +0x10 and the loader ordinal the u32 at +0x50");
    Check(opiniondef::kFieldCount == 1 && opiniondef::kOffsetOpinion == 0x54u &&
              opiniondef::kWidthOpinion == 4u,
          "the only carried field is opinion at +0x54, four bytes");

    // The end-to-end path: one shipped definition takes ordinal 1034, the two declared ones are
    // built by the ctor stand-in (name at +0x10, ordinal at +0x50), written at +0x54, hashed and
    // pushed, then found by name and read back.
    ResetOpinionModifierStandIn();
    void* shipped = SeedOpinionModifierStandIn("opinion_friend", 1034, 25);
    Check(shipped != nullptr, "the stand-in registry carries one shipped definition at 1034");
    setContentRegistry(OpinionModifierStandInSlot());
    clearPending();
    resetApplied();

    DeclaredField fields[1] = {};
    fields[0].field = "opinion";
    fields[0].type = static_cast<std::uint32_t>(Ck2NetValueType::Int32);

    fields[0].integer = 5;
    Check(declareContent("opinion_modifier", "testmod", "library_pos", 0, 0, fields, 1) == 1,
          "library_pos declares through the table's DeclareContent entry (ABI 44)");
    fields[0].integer = -50;
    Check(declareContent("opinion_modifier", "testmod", "throw_book_neg", 0, 0, fields, 1) == 1,
          "throw_book_neg declares through the same entry");

    applyContent();
    Check(PluginLogged("content append: 1 kind(s)"),
          "the real applier runs the opinion-modifier kind");
    Check(OpinionModifierStandInInserts() == 3,
          "both definitions went through the hash insert, not only the vector (the seeded "
          "shipped one plus two declarations)");

    void* positive = object("library_pos");
    void* negative = object("throw_book_neg");
    Check(positive != nullptr && negative != nullptr,
          "both declarations are found by name in the registry");
    if (positive != nullptr) {
        const char* name = MsStringText(static_cast<unsigned char*>(positive) + 0x10);
        int opinion = 0;
        unsigned int ordinal = 0;
        std::memcpy(&opinion, static_cast<unsigned char*>(positive) + 0x54, sizeof(opinion));
        std::memcpy(&ordinal, static_cast<unsigned char*>(positive) + 0x50, sizeof(ordinal));
        Check(std::strcmp(name, "library_pos") == 0,
              "library_pos carries its own name at +0x10");
        Check(opinion == 5, "library_pos reads back opinion 5 at +0x54");
        Check(ordinal == 1035,
              "library_pos takes the next loader ordinal, 1035, above the shipped 1034");
    }
    if (negative != nullptr) {
        const char* name = MsStringText(static_cast<unsigned char*>(negative) + 0x10);
        int opinion = 0;
        unsigned int ordinal = 0;
        std::memcpy(&opinion, static_cast<unsigned char*>(negative) + 0x54, sizeof(opinion));
        std::memcpy(&ordinal, static_cast<unsigned char*>(negative) + 0x50, sizeof(ordinal));
        Check(std::strcmp(name, "throw_book_neg") == 0,
              "throw_book_neg carries its own name at +0x10");
        Check(opinion == -50, "throw_book_neg reads back opinion -50 at +0x54");
        Check(ordinal == 1036, "throw_book_neg takes the ordinal after library_pos, 1036");
    }
    Check(FindOpinionModifierStandIn("library_pos") == positive,
          "the registry's own finder answers the same object the seam read");

    // A key the object does not accept is one line naming the field and no object.
    clearPending();
    resetApplied();
    DeclaredField bogus[1] = {};
    bogus[0].field = "icon";
    bogus[0].type = static_cast<std::uint32_t>(Ck2NetValueType::Int32);
    bogus[0].integer = 45;
    Check(declareContent("opinion_modifier", "testmod", "not_a_modifier", 0, 0, bogus, 1) == 1,
          "a declaration naming a field the object does not carry still records");
    applyContent();
    Check(PluginLogged("field 'icon' is not in the descriptor"),
          "the refusal is one line naming the field 'icon'");
    Check(object("not_a_modifier") == nullptr,
          "a declaration refused for an unknown field appends no object");

    clearPending();
    resetApplied();
    setContentRegistry(nullptr);
    ResetOpinionModifierStandIn();
}

}  // namespace ck2net_test
