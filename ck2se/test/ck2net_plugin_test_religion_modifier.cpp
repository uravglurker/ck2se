// The religion-modifier registration: the opinion manager's second registry at +0x268, the
// shared 0x70 class (ctor FUN_1408B0CB0: name at +0x10, running ordinal at +0x50, authority and
// opinion sharing +0x54, months at +0x58, the reason/behaviour booleans at +0x5c..+0x6f),
// through the table's DeclareContent entry (ABI 44).
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

namespace religionmoddef = ck2net::content::religion_modifier;

void RunReligionModifierTests(HMODULE module) {
    std::printf("\n[religion modifier: the +0x268 registry and the 0x70 class]\n");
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
        GetProcAddress(module, "Ck2NetTest_ReligionModifierObject"));
    Check(declareContent != nullptr && applyContent != nullptr && resetApplied != nullptr &&
              clearPending != nullptr && setContentRegistry != nullptr && object != nullptr,
          "the religion-modifier seams are exported");
    if (declareContent == nullptr || applyContent == nullptr || resetApplied == nullptr ||
        clearPending == nullptr || setContentRegistry == nullptr || object == nullptr)
        return;

    Check(religionmoddef::kCtorId == 15649,
          "the religion-modifier ctor id is 15649 (0x1408B0CB0, the shared modifier class)");
    Check(religionmoddef::kLoaderId == 15665,
          "the religion-modifier loader id is 15665 (0x1408B35E0, dir 0x21)");
    Check(religionmoddef::kInsertId == 4373,
          "the religion-modifier insert id is 4373 (FUN_1401AC860, the name hash)");
    Check(religionmoddef::kPushId == 2710,
          "the religion-modifier push id is 2710 (FUN_1400B21E0, the vector append)");
    Check(religionmoddef::kRegistryRva == 0x1667390u &&
              religionmoddef::kKind.registry.indirect == 1 &&
              religionmoddef::kKind.registry.add == 0x268u &&
              religionmoddef::kKind.registry.count == 0u &&
              religionmoddef::kKind.registry.begin == 0x10u,
          "the registry root is DAT_141667390 dereferenced, then +0x268 (relative count 0, vector +0x10)");
    Check(religionmoddef::kKind.nameOffset == 0x10u && religionmoddef::kKind.idField == 0x50u &&
              religionmoddef::kKind.idWidth == 4u &&
              religionmoddef::kKind.idRule == Ck2NetIdRule::NextOrdinal &&
              religionmoddef::kKind.save == Ck2NetSave::None,
          "the name is the std::string at +0x10 and the ordinal the u32 at +0x50; not saved, continues above the shipped ordinal");
    Check(religionmoddef::kFindId == 4374 &&
              religionmoddef::kKind.find == Ck2NetFind::NameHash,
          "the name finder is FUN_1401AC900 on the same manager+0x268 hash");
    Check(religionmoddef::kFieldCount == 21 &&
              religionmoddef::kOffsetOpinion == 0x54u &&
              religionmoddef::kWidthOpinion == 4u &&
              religionmoddef::kOffsetMonths == 0x58u &&
              religionmoddef::kWidthMonths == 4u &&
              religionmoddef::kOffsetAuthority == 0x54u &&
              religionmoddef::kWidthAuthority == 0u &&
              religionmoddef::kOffsetYears == 0x58u &&
              religionmoddef::kWidthYears == 0u,
          "the 21 rows carry opinion/authority (width 4 + width-0 alias at +0x54) and months/years (width 4 + width-0 alias at +0x58)");

    // End to end: one shipped definition takes ordinal 42; two declared ones are built by the
    // shared ctor stand-in and inserted into the +0x268 hash and the +0x278 vector.
    ResetOpinionModifierStandIn();
    ResetReligionModifierStandIn();
    void* shipped = SeedReligionModifierStandIn("won_crusade", 42, 10);
    Check(shipped != nullptr, "the stand-in registry carries one shipped religion modifier at 42");
    setContentRegistry(OpinionModifierStandInSlot());
    clearPending();
    resetApplied();

    DeclaredField fields[7] = {};
    fields[0].field = "opinion";
    fields[0].type = static_cast<std::uint32_t>(Ck2NetValueType::Int32);
    fields[0].integer = 5;
    fields[1].field = "months";
    fields[1].type = static_cast<std::uint32_t>(Ck2NetValueType::Int32);
    fields[1].integer = 12;
    fields[2].field = "prison_reason";
    fields[2].type = static_cast<std::uint32_t>(Ck2NetValueType::Bool);
    fields[2].integer = 1;
    fields[3].field = "execute_reason";
    fields[3].type = static_cast<std::uint32_t>(Ck2NetValueType::Bool);
    fields[3].integer = 1;
    fields[4].field = "inherit";
    fields[4].type = static_cast<std::uint32_t>(Ck2NetValueType::Bool);
    fields[4].integer = 1;
    fields[5].field = "stacking";
    fields[5].type = static_cast<std::uint32_t>(Ck2NetValueType::Bool);
    fields[5].integer = 1;
    fields[6].field = "non_interference";
    fields[6].type = static_cast<std::uint32_t>(Ck2NetValueType::Bool);
    fields[6].integer = 1;
    Check(declareContent("religion_modifier", "testmod", "hearthlight_authority", 0, 0, fields,
                         7) == 1,
          "hearthlight_authority declares through the table's DeclareContent entry (ABI 44)");

    DeclaredField aliases[3] = {};
    aliases[0].field = "authority";
    aliases[0].type = static_cast<std::uint32_t>(Ck2NetValueType::Int32);
    aliases[0].integer = 7;
    aliases[1].field = "years";
    aliases[1].type = static_cast<std::uint32_t>(Ck2NetValueType::Int32);
    aliases[1].integer = 2;
    aliases[2].field = "enemy";
    aliases[2].type = static_cast<std::uint32_t>(Ck2NetValueType::Bool);
    aliases[2].integer = 1;
    Check(declareContent("religion_modifier", "testmod", "hearthlight_oath_breaker", 0, 0,
                         aliases, 3) == 1,
          "hearthlight_oath_breaker declares through the same entry (authority/years aliases)");

    // Omits months and stacking: the ctor defaults proved at 0x1408B0CB0 (-1 at +0x58, 1 at +0x6d)
    // must read back unchanged.
    DeclaredField minimal[1] = {};
    minimal[0].field = "opinion";
    minimal[0].type = static_cast<std::uint32_t>(Ck2NetValueType::Int32);
    minimal[0].integer = 3;
    Check(declareContent("religion_modifier", "testmod", "hearthlight_default", 0, 0, minimal, 1) ==
              1,
          "hearthlight_default declares with only opinion set");

    applyContent();
    Check(PluginLogged("content append: 1 kind(s)"),
          "the real applier runs the religion-modifier kind");
    Check(ReligionModifierStandInInserts() == 4,
          "all three definitions went through the hash insert (the seeded shipped one plus three declarations)");

    void* declarative = object("hearthlight_authority");
    void* aliased = object("hearthlight_oath_breaker");
    void* defaulted = object("hearthlight_default");
    Check(declarative != nullptr && aliased != nullptr && defaulted != nullptr,
          "all declarations are found by name in the manager+0x268 registry");
    if (defaulted != nullptr) {
        int months = 0;
        unsigned int ordinal = 0;
        std::memcpy(&months, static_cast<unsigned char*>(defaulted) + 0x58, sizeof(months));
        std::memcpy(&ordinal, static_cast<unsigned char*>(defaulted) + 0x50, sizeof(ordinal));
        Check(months == -1, "hearthlight_default keeps the ctor default months -1 at +0x58");
        Check(static_cast<unsigned char*>(defaulted)[0x6d] == 1,
              "hearthlight_default keeps the ctor default stacking 1 at +0x6d");
        Check(ordinal == 45, "hearthlight_default takes the ordinal after oath_breaker, 45");
    }
    if (declarative != nullptr) {
        const char* name = MsStringText(static_cast<unsigned char*>(declarative) + 0x10);
        int opinion = 0;
        int months = 0;
        unsigned int ordinal = 0;
        std::memcpy(&opinion, static_cast<unsigned char*>(declarative) + 0x54, sizeof(opinion));
        std::memcpy(&months, static_cast<unsigned char*>(declarative) + 0x58, sizeof(months));
        std::memcpy(&ordinal, static_cast<unsigned char*>(declarative) + 0x50, sizeof(ordinal));
        const auto* flags = static_cast<unsigned char*>(declarative);
        Check(std::strcmp(name, "hearthlight_authority") == 0,
              "hearthlight_authority carries its own name at +0x10");
        Check(opinion == 5, "hearthlight_authority reads back opinion 5 at +0x54");
        Check(months == 12, "hearthlight_authority reads back months 12 at +0x58");
        Check(ordinal == 43,
              "hearthlight_authority takes the next ordinal, 43, above the shipped 42");
        Check(flags[0x5c] == 1 && flags[0x5e] == 1 && flags[0x61] == 1 && flags[0x6d] == 1 &&
                  flags[0x6f] == 1,
              "prison_reason/execute_reason/inherit/stacking/non_interference write their bytes at +0x5c/+0x5e/+0x61/+0x6d/+0x6f");
    }
    if (aliased != nullptr) {
        int authority = 0;
        int months = 0;
        unsigned int ordinal = 0;
        std::memcpy(&authority, static_cast<unsigned char*>(aliased) + 0x54, sizeof(authority));
        std::memcpy(&months, static_cast<unsigned char*>(aliased) + 0x58, sizeof(months));
        std::memcpy(&ordinal, static_cast<unsigned char*>(aliased) + 0x50, sizeof(ordinal));
        Check(authority == 7,
              "authority (width-0 alias) stores its integer 7 in the shared +0x54 slot");
        Check(months == 24,
              "years (width-0 alias) stores value*12 = 24 in the shared +0x58 months slot");
        Check(ordinal == 44, "hearthlight_oath_breaker takes the ordinal after it, 44");
        Check(static_cast<unsigned char*>(aliased)[0x68] == 1,
              "enemy writes its byte at +0x68");
    }
    Check(FindReligionModifierStandIn("hearthlight_authority") == declarative,
          "the registry's own finder answers the same object the seam read");

    // Modify existing: a name the registry already answers writes into that object with no
    // construct, no insert and no ordinal consumed.
    clearPending();
    resetApplied();
    DeclaredField rewrite[2] = {};
    rewrite[0].field = "authority";
    rewrite[0].type = static_cast<std::uint32_t>(Ck2NetValueType::Int32);
    rewrite[0].integer = 23;
    rewrite[1].field = "months";
    rewrite[1].type = static_cast<std::uint32_t>(Ck2NetValueType::Int32);
    rewrite[1].integer = 30;
    Check(declareContent("religion_modifier", "testmod", "won_crusade", 0, 0, rewrite, 2) == 1,
          "a declaration naming the shipped modifier records");
    applyContent();
    Check(ReligionModifierStandInInserts() == 4,
          "the existing-name write constructs and inserts nothing");
    Check(object("won_crusade") == shipped,
          "the shipped object is still the one the registry answers");
    {
        int authority = 0;
        int months = 0;
        unsigned int ordinal = 0;
        std::memcpy(&authority, static_cast<unsigned char*>(shipped) + 0x54, sizeof(authority));
        std::memcpy(&months, static_cast<unsigned char*>(shipped) + 0x58, sizeof(months));
        std::memcpy(&ordinal, static_cast<unsigned char*>(shipped) + 0x50, sizeof(ordinal));
        Check(authority == 23 && months == 30 && ordinal == 42,
              "won_crusade is rewritten in place (authority 23, months 30) and keeps ordinal 42");
    }

    // A key the object does not accept is one line naming the field and no object.
    clearPending();
    resetApplied();
    DeclaredField bogus[1] = {};
    bogus[0].field = "icon";
    bogus[0].type = static_cast<std::uint32_t>(Ck2NetValueType::Int32);
    bogus[0].integer = 45;
    Check(declareContent("religion_modifier", "testmod", "not_a_religion_modifier", 0, 0, bogus,
                         1) == 1,
          "a declaration naming a field the object does not carry still records");
    applyContent();
    Check(PluginLogged("field 'icon' is not in the descriptor"),
          "the refusal is one line naming the field 'icon'");
    Check(object("not_a_religion_modifier") == nullptr,
          "a declaration refused for an unknown field appends no object");

    clearPending();
    resetApplied();
    setContentRegistry(nullptr);
    ResetReligionModifierStandIn();
    ResetOpinionModifierStandIn();
}

}  // namespace ck2net_test
