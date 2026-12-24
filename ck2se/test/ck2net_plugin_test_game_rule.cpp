// The game-rule registration: the rule DB's by-value vector at +0x10 (0x90 stride), the identity
// id at +0x10 of a record, the options inline at +0x18 (0x60 stride) and the identity u32 vector
// at +0x28. The real content applier runs over a stand-in of the engine's seam, so the descriptor,
// the writers and the refusals are the shipped ones.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

namespace ruledef = ck2net::content::game_rule;

namespace {

const char* const kNames[] = {"dynasty", "realm", "all"};
const char* const kTexts[] = {"RULE_CHILDHOOD_TARGETS_DYNASTY", "RULE_CHILDHOOD_TARGETS_REALM",
                              "RULE_CHILDHOOD_TARGETS_ALL"};
const char* const kDescs[] = {"RULE_CHILDHOOD_TARGETS_DYNASTY_DESC",
                              "RULE_CHILDHOOD_TARGETS_REALM_DESC",
                              "RULE_CHILDHOOD_TARGETS_ALL_DESC"};

// One row of the engine DLC vector (0x28 stride): std::string name at +0, the bit mask at +0x20.
struct DlcRowStandIn {
    std::string name;
    std::uint32_t bit;
    std::uint32_t reserved;
};
static_assert(sizeof(DlcRowStandIn) == 0x28, "the DLC list row is 0x28 bytes");

std::uint32_t U32At(const void* object, std::size_t offset) {
    std::uint32_t value = 0;
    std::memcpy(&value, static_cast<const unsigned char*>(object) + offset, sizeof(value));
    return value;
}

const char* TextAt(const void* object, std::size_t offset) {
    const auto* bytes = static_cast<const unsigned char*>(object);
    std::uint64_t capacity = 0;
    std::memcpy(&capacity, bytes + offset + 0x18, sizeof(capacity));
    if (capacity < 16) return reinterpret_cast<const char*>(bytes + offset);
    const char* data = nullptr;
    std::memcpy(&data, bytes + offset, sizeof(data));
    return data;
}

struct Vector {
    const unsigned char* begin = nullptr;
    const unsigned char* end = nullptr;
};

Vector VectorAt(const void* object, std::size_t offset) {
    Vector vector;
    std::memcpy(&vector.begin, static_cast<const unsigned char*>(object) + offset,
                sizeof(vector.begin));
    std::memcpy(&vector.end, static_cast<const unsigned char*>(object) + offset + 8,
                sizeof(vector.end));
    if (vector.begin == nullptr || vector.end == nullptr) vector = Vector{};
    return vector;
}

std::size_t OptionCount(const void* record) {
    Vector options = VectorAt(record, 0x18);
    if (options.begin == nullptr) return 0;
    return static_cast<std::size_t>(options.end - options.begin) / 0x60u;
}

const unsigned char* OptionAt(const void* record, std::size_t index) {
    Vector options = VectorAt(record, 0x18);
    if (options.begin == nullptr || index >= OptionCount(record)) return nullptr;
    return options.begin + index * 0x60u;
}

// The three declared fields rich_childhood_rules.txt writes: the title key, the group and the
// option triplets. items[0..8] is name, text, desc per option.
struct Declaration {
    ck2net::content::DeclaredField fields[3] = {};
    const char* groups[1] = {"RULE_GROUP_RICH_CHILDHOOD"};
    const char* options[9] = {};
};

void FillDeclaration(Declaration& declaration, const char* const* optionItems, int optionCount) {
    using namespace ck2net;
    declaration.fields[0].field = "name";
    declaration.fields[0].type = static_cast<std::uint32_t>(Ck2NetValueType::LocKey);
    declaration.fields[0].text = "CHILDHOOD_TARGETS";
    declaration.fields[1].field = "group";
    declaration.fields[1].type = static_cast<std::uint32_t>(Ck2NetValueType::StringList);
    declaration.fields[1].items = declaration.groups;
    declaration.fields[1].itemCount = 1;
    for (int index = 0; index < optionCount * 3; ++index)
        declaration.options[index] = optionItems[index];
    declaration.fields[2].field = "option";
    declaration.fields[2].type = static_cast<std::uint32_t>(Ck2NetValueType::OptionList);
    declaration.fields[2].items = declaration.options;
    declaration.fields[2].itemCount = static_cast<std::uint32_t>(optionCount * 3);
}

void FillThreeOptions(Declaration& declaration) {
    const char* items[9] = {};
    for (int index = 0; index < 3; ++index) {
        items[index * 3] = kNames[index];
        items[index * 3 + 1] = kTexts[index];
        items[index * 3 + 2] = kDescs[index];
    }
    FillDeclaration(declaration, items, 3);
}

}  // namespace

void RunGameRuleTests(HMODULE module) {
    std::printf("\n[game rule: the DB at 0x1413d6c70, one record, three options]\n");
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
    auto setContentRva = reinterpret_cast<void (*)(std::uint32_t, void*)>(
        GetProcAddress(module, "Ck2NetTest_SetContentRva"));
    auto ruleObject = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_GameRuleObject"));
    auto hasGameRule = reinterpret_cast<int (*)(void*, const char*, const char*)>(
        GetProcAddress(module, "Ck2NetTest_HasGameRule"));
    Check(declareContent != nullptr && applyContent != nullptr && resetApplied != nullptr &&
              clearPending != nullptr && setContentRegistry != nullptr &&
              setContentRva != nullptr && ruleObject != nullptr && hasGameRule != nullptr,
          "the game-rule seams are exported");
    if (declareContent == nullptr || applyContent == nullptr || resetApplied == nullptr ||
        clearPending == nullptr || setContentRegistry == nullptr || setContentRva == nullptr ||
        ruleObject == nullptr || hasGameRule == nullptr)
        return;

    Check(ruledef::kLoaderId == 13342 && ruledef::kDirIndex == 0x38u &&
              ruledef::kWrapper == Ck2NetWrapper::W2,
          "the rule loader is 13342 (0x14072FB30) at dir 0x38 in the W2 step");
    Check(ruledef::kCtorId == 13348 && ruledef::kSize == 0x90u &&
              std::strcmp(ruledef::kKind.ctorArgs, "$id") == 0,
          "the ctor is 13348 (0x1407307E0), 0x90 bytes, and takes the identity id and nothing else");
    Check(ruledef::kKind.shape == Ck2NetShape::E &&
              ruledef::kKind.insert.kind == Ck2NetInsert::Value &&
              ruledef::kPushId == 13371 && ruledef::kKind.idVector == 0x28u,
          "the shape is E: the records are copied by value (grow 13371) and the identity u32 "
          "vector sits at +0x28");
    Check(ruledef::kKind.registry.rva == 0x13d6c70u && ruledef::kKind.registry.indirect == 0u &&
              ruledef::kKind.registry.begin == 0x10u,
          "the DB is the static at 0x1413d6c70, its record vector at +0x10");
    Check(ruledef::kKind.finaliser == 13347 &&
              ruledef::kKind.finaliserScope == Ck2NetScope::Collection,
          "the loader's tail (13347) is a collection pass over the DB");
    Check(ruledef::kFieldCount == 3u && ruledef::kOffsetOptions == 0x18u &&
              ruledef::kWidthOptions == 0x18u && ruledef::kOffsetTitle == 0x30u &&
              ruledef::kWidthTitle == 0x20u && ruledef::kOffsetGroup == 0x70u,
          "the three fields are the options at +0x18, the title at +0x30 and the group at +0x70");

    auto prime = [&]() {
        ResetGameRuleStandIn();
        setContentRegistry(GameRuleDbSlot());
        setContentRva(0x1067290u, GameRuleClassWord());
        clearPending();
        resetApplied();
    };

    // One rule, three options, as rich_childhood_rules.txt writes it.
    {
        prime();
        Declaration declaration;
        FillThreeOptions(declaration);

        Check(declareContent("game_rule", "richchildhood", "childhood_event_targets", 0, 0,
                             declaration.fields, 3) == 1,
              "the rule is declared through the real DeclareContent entry");
        applyContent();
        void* record = ruleObject("childhood_event_targets");
        Check(record != nullptr && g_gameRuleCtorCalls == 1,
              "one rule appends: the DB's by-name lookup answers it after the append");
        Check(g_gameRuleValueGrows == 1,
              "the empty record vector grew once for the by-value append");

        if (record != nullptr) {
            Check(U32At(record, 0x10) == 404u,
                  "the record's identity at +0x10 is the token id of its own name (404)");
            Check(U32At(record, 0x08) == 0x18eu,
                  "the ctor's stamp 0x18e sits at +0x08, as 0x1407307E0#L6 writes it");
            Check(std::strcmp(TextAt(record, 0x30), "CHILDHOOD_TARGETS") == 0,
                  "the title key reads back from the std::string at +0x30");
            const Vector group = VectorAt(record, 0x70);
            Check(group.begin != nullptr && group.end - group.begin == 0x20 &&
                      std::strcmp(TextAt(group.begin, 0), "RULE_GROUP_RICH_CHILDHOOD") == 0,
                  "the group reads back from the 0x20-stride vector at +0x70");

            Check(OptionCount(record) == 3,
                  "three option records sit in the vector at +0x18, 0x60 bytes each");
            const std::uint32_t expected[3] = {407u, 405u, 406u};
            bool optionsMatch = OptionCount(record) == 3;
            for (std::size_t index = 0; optionsMatch && index < 3; ++index) {
                const unsigned char* option = OptionAt(record, index);
                optionsMatch = option != nullptr && U32At(option, 0x10) == expected[index] &&
                               U32At(option, 0x08) == 0x18eu &&
                               std::strcmp(TextAt(option, 0x18), kTexts[index]) == 0 &&
                               std::strcmp(TextAt(option, 0x38), kDescs[index]) == 0 &&
                               option[0x58] == 1 && option[0x59] == 1;
            }
            Check(optionsMatch,
                  "each option carries its own name id at +0x10 (dynasty 407, realm 405, all 406), "
                  "its text at +0x18, its desc at +0x38 and the two flags at +0x58/+0x59");
        }

        // The identity vector beside the records: the save walk indexes it with the same index it
        // uses for the records (0x1407155F0#L24-L30), so the two must move together.
        const auto* db = static_cast<const unsigned char*>(GameRuleDbSlot());
        Vector ids;
        std::memcpy(&ids.begin, db + 0x28, sizeof(ids.begin));
        std::memcpy(&ids.end, db + 0x30, sizeof(ids.end));
        std::uint32_t firstId = 0;
        if (ids.begin != nullptr && ids.end - ids.begin >= 4)
            std::memcpy(&firstId, ids.begin, sizeof(firstId));
        Check(ids.begin != nullptr && ids.end - ids.begin == 4 && firstId == 404u,
              "the identity u32 vector at +0x28 carries the same id, in the records' order");
    }

    // has_game_rule, through the engine's own selected-option reader over the record we built.
    {
        prime();
        Declaration declaration;
        FillThreeOptions(declaration);
        Check(declareContent("game_rule", "richchildhood", "childhood_event_targets", 0, 0,
                             declaration.fields, 3) == 1,
              "the rule is declared for the check");
        applyContent();
        Check(ruleObject("childhood_event_targets") != nullptr,
              "the rule appends for the check");

        // The state object the world carries at +0x530: the {rule id, option id} pairs at +0x10
        // and the default-flag byte at +0x46 (0x140730F40#L10-L27).
        auto* state = g_world + ck2net::kWorldGameRulesOffset;
        std::memset(state, 0, 0x60);
        g_worldCell = g_world;
        int selection[2] = {404, 405};  // the player chose `realm`
        int* begin = selection;
        int* end = selection + 2;
        int* cap = selection + 2;
        std::memcpy(state + 0x10, &begin, sizeof(begin));
        std::memcpy(state + 0x18, &end, sizeof(end));
        std::memcpy(state + 0x20, &cap, sizeof(cap));
        g_gameRuleSelectedFromDb = true;

        Check(hasGameRule(g_character, "childhood_event_targets", "realm") == 1,
              "has_game_rule answers true for the option the player chose");
        Check(hasGameRule(g_character, "childhood_event_targets", "all") == 0 &&
                  hasGameRule(g_character, "childhood_event_targets", "dynasty") == 0,
              "and false for the two the player did not choose");
        Check(g_gameRuleSelectedRule == 404,
              "the rule name reached the reader as the name's token id, not as text");
        Check(g_gameRuleSelectedManager == static_cast<void*>(state),
              "the reader's manager is the world's game-rule block at +0x530");

        // No pair and no default flag: index 0 is the answer (0x140730C60#L24-L30).
        std::memset(state, 0, 0x60);
        Check(hasGameRule(g_character, "childhood_event_targets", "dynasty") == 1,
              "with no choice recorded the first option answers, as 0x140730C60 returns index 0");
        Check(hasGameRule(g_character, "childhood_event_targets", "realm") == 0,
              "and the other options answer false");

        // The default flag with alt_start_default = all (id 406 at the rule's +0x14).
        std::memset(state, 0, 0x60);
        state[0x46] = 1;
        void* record = ruleObject("childhood_event_targets");
        if (record != nullptr) {
            const std::uint32_t fallback = 406u;
            std::memcpy(static_cast<unsigned char*>(record) + 0x14, &fallback, sizeof(fallback));
        }
        Check(record != nullptr && hasGameRule(g_character, "childhood_event_targets", "all") == 1,
              "with the default flag set the rule's +0x14 picks the option (alt_start_default)");
        g_gameRuleSelectedFromDb = false;
        std::memset(state, 0, 0x60);
    }

    // The three refusals, one line each.
    {
        prime();
        DeclaredField name{};
        name.field = "name";
        name.type = static_cast<std::uint32_t>(Ck2NetValueType::LocKey);
        name.text = "CHILDHOOD_TARGETS";
        DeclaredField group{};
        group.field = "group";
        group.type = static_cast<std::uint32_t>(Ck2NetValueType::StringList);
        const char* groups[] = {"RULE_GROUP_RICH_CHILDHOOD"};
        group.items = groups;
        group.itemCount = 1;
        DeclaredField withoutOption[2] = {name, group};
        Check(declareContent("game_rule", "richchildhood", "no_options", 0, 0, withoutOption, 2) ==
                  1,
              "a rule with no options is declared");
        applyContent();
        Check(ruleObject("no_options") == nullptr && g_gameRuleCtorCalls == 0,
              "and it appends nothing");
        Check(PluginLogged("required field 'option' is missing"),
              "and the refusal is one line naming the field");

        prime();
        DeclaredField empty{};
        empty.field = "option";
        empty.type = static_cast<std::uint32_t>(Ck2NetValueType::OptionList);
        empty.itemCount = 0;
        DeclaredField emptyOptions[2] = {name, empty};
        Check(declareContent("game_rule", "richchildhood", "empty_options", 0, 0, emptyOptions,
                             2) == 1,
              "a rule whose option list is empty is declared");
        applyContent();
        Check(ruleObject("empty_options") == nullptr,
              "and it appends nothing: the write refuses before the record is inserted");
        Check(PluginLogged("a rule needs at least one option"),
              "and that refusal is one line too");

        prime();
        const char* twice[6] = {"realm", "RULE_CHILDHOOD_TARGETS_REALM",
                                "RULE_CHILDHOOD_TARGETS_REALM_DESC", "realm",
                                "RULE_CHILDHOOD_TARGETS_REALM", "RULE_CHILDHOOD_TARGETS_REALM_DESC"};
        DeclaredField duplicate[2] = {name, empty};
        duplicate[1].items = twice;
        duplicate[1].itemCount = 6;
        Check(declareContent("game_rule", "richchildhood", "childhood_event_targets", 0, 0,
                             duplicate, 2) == 1,
              "a rule with one option name twice is declared");
        applyContent();
        Check(ruleObject("childhood_event_targets") == nullptr,
              "and it appends nothing: the write refuses before the record is inserted");
        Check(PluginLogged("option 'realm' is declared twice"),
              "and the duplicate option is one line naming it");

        prime();
        const char* options[3] = {"realm", "RULE_CHILDHOOD_TARGETS_REALM",
                                  "RULE_CHILDHOOD_TARGETS_REALM_DESC"};
        DeclaredField one[2] = {name, empty};
        one[1].items = options;
        one[1].itemCount = 3;
        Check(declareContent("game_rule", "richchildhood", "childhood_event_targets", 0, 0, one,
                             2) == 1 &&
                  declareContent("game_rule", "othermod", "childhood_event_targets", 0, 0, one,
                                 2) == 1,
              "two declarations of one rule name are recorded");
        applyContent();
        Check(ruleObject("childhood_event_targets") == nullptr && g_gameRuleCtorCalls == 0,
              "and they append nothing");
        Check(PluginLogged("name already declared by 'richchildhood'"),
              "and the duplicate rule is one line naming the earlier mod");
    }

    // GET /game/gamerules (ABI 182) and GET /game/dlc (ABI 183): the rule read resolves names
    // through the token array and the value through the engine's selected-option reader; the DLC
    // read walks the registry vector and asks the engine's HasDlc per row, aliases included.
    {
        auto readGameRules = reinterpret_cast<unsigned char (*)(const char*, void*, int, int*)>(
            GetProcAddress(module, "Ck2NetTest_ReadGameRules"));
        auto readDlc = reinterpret_cast<unsigned char (*)(const char*, void*, int, int*)>(
            GetProcAddress(module, "Ck2NetTest_ReadDlc"));
        auto setDlcList = reinterpret_cast<void (*)(void*)>(
            GetProcAddress(module, "Ck2NetTest_SetDlcList"));
        auto setDlcListUnavailable = reinterpret_cast<void (*)(int)>(
            GetProcAddress(module, "Ck2NetTest_SetDlcListUnavailable"));
        Check(readGameRules != nullptr && readDlc != nullptr && setDlcList != nullptr &&
                  setDlcListUnavailable != nullptr,
              "the game-rule and DLC read seams are exported");
        if (readGameRules == nullptr || readDlc == nullptr || setDlcList == nullptr ||
            setDlcListUnavailable == nullptr) {
            ResetGameRuleStandIn();
            return;
        }

        auto intAt = [](const std::vector<unsigned char>& bytes, std::size_t at) {
            int value = 0;
            if (at + 4 <= bytes.size()) std::memcpy(&value, bytes.data() + at, sizeof(value));
            return value;
        };
        auto stringAt = [](const std::vector<unsigned char>& bytes, int offset) {
            if (offset < 0 || static_cast<std::size_t>(offset) >= bytes.size())
                return std::string();
            return std::string(reinterpret_cast<const char*>(bytes.data() + offset));
        };
        auto loadBuffer = [](auto read, const char* name,
                             std::vector<unsigned char>& bytes) -> unsigned char {
            bytes.clear();
            int required = 0;
            unsigned char status = read(name, nullptr, 0, &required);
            if (status != 4 || required <= 0) return status;
            bytes.assign(static_cast<std::size_t>(required), 0);
            int got = 0;
            status = read(name, bytes.data(), required, &got);
            if (got != required) return 5;
            return status;
        };

        prime();
        Declaration declaration;
        FillThreeOptions(declaration);
        Check(declareContent("game_rule", "richchildhood", "childhood_event_targets", 0, 0,
                             declaration.fields, 3) == 1,
              "the rule is declared for the read check");
        applyContent();
        Check(ruleObject("childhood_event_targets") != nullptr,
              "the rule appends for the read check");

        static std::string ruleName = "childhood_event_targets";
        static std::string dynastyName = "dynasty";
        static std::string realmName = "realm";
        static std::string allName = "all";
        g_tier2NameArray[404] = &ruleName;
        g_tier2NameArray[407] = &dynastyName;
        g_tier2NameArray[405] = &realmName;
        g_tier2NameArray[406] = &allName;

        auto* state = g_world + ck2net::kWorldGameRulesOffset;
        std::memset(state, 0, 0x60);
        g_worldCell = g_world;
        int selection[2] = {404, 405};
        int* begin = selection;
        int* end = selection + 2;
        int* cap = selection + 2;
        std::memcpy(state + 0x10, &begin, sizeof(begin));
        std::memcpy(state + 0x18, &end, sizeof(end));
        std::memcpy(state + 0x20, &cap, sizeof(cap));
        g_gameRuleSelectedFromDb = true;

        std::vector<unsigned char> bytes;
        Check(loadBuffer(readGameRules, nullptr, bytes) == 0, "the game-rule list reads");
        Check(intAt(bytes, 0) == 1 && intAt(bytes, 4) == 24 && intAt(bytes, 8) == 48 &&
                  intAt(bytes, 12) == 24 && intAt(bytes, 16) == 1 && intAt(bytes, 20) == 24,
              "the rule buffer header is version 1, 24 bytes, record 48, option 24, one rule");
        Check(intAt(bytes, 24) >= 24 &&
                  stringAt(bytes, intAt(bytes, 24)) == "childhood_event_targets",
              "the rule name comes from the token name array");
        Check(intAt(bytes, 28) == 404, "the rule id is the record's token id");
        Check(stringAt(bytes, intAt(bytes, 32)) == "CHILDHOOD_TARGETS",
              "the rule title key reads from +0x30");
        Check(intAt(bytes, 36) == -1, "an absent dlc gate reads as -1");
        Check(intAt(bytes, 40) == 405 && intAt(bytes, 44) == 1,
              "the selected option is the engine's answer: id 405 at index 1");
        Check(stringAt(bytes, intAt(bytes, 48)) == "realm" &&
                  stringAt(bytes, intAt(bytes, 52)) == "RULE_CHILDHOOD_TARGETS_REALM",
              "the selected option name and text key are copied");
        Check(intAt(bytes, 56) == 3 && intAt(bytes, 60) >= 24 && intAt(bytes, 64) == 1,
              "three options follow and the rule participates");
        const int optionsAt = intAt(bytes, 60);
        const std::uint32_t expectedIds[3] = {407u, 405u, 406u};
        const char* expectedNames[3] = {"dynasty", "realm", "all"};
        bool optionsMatch = optionsAt >= 0 &&
                            static_cast<std::size_t>(optionsAt) + 3 * 24 <= bytes.size();
        for (int index = 0; optionsMatch && index < 3; ++index) {
            const std::size_t at = static_cast<std::size_t>(optionsAt) + index * 24;
            optionsMatch = intAt(bytes, at) == static_cast<int>(expectedIds[index]) &&
                           stringAt(bytes, intAt(bytes, at + 4)) == expectedNames[index] &&
                           stringAt(bytes, intAt(bytes, at + 8)) == kTexts[index] &&
                           stringAt(bytes, intAt(bytes, at + 12)) == kDescs[index] &&
                           (intAt(bytes, at + 16) & 0xff) == 1;
        }
        Check(optionsMatch,
              "the three options carry their ids, names, text and desc keys in order");

        Check(loadBuffer(readGameRules, "childhood_event_targets", bytes) == 0 &&
                  intAt(bytes, 16) == 1,
              "a rule named by its script name answers one rule");
        Check(loadBuffer(readGameRules, "no_such_rule", bytes) == 7,
              "an unknown rule name answers 7 (the route maps it to 404)");
        const std::string longName(257, 'a');
        Check(loadBuffer(readGameRules, longName.c_str(), bytes) == 6,
              "a name over the 256-byte limit answers 6");
        unsigned char smallBuffer[4] = {};
        int written = 0;
        Check(readGameRules(nullptr, smallBuffer, static_cast<int>(sizeof(smallBuffer)),
                            &written) == 4 &&
                  written > static_cast<int>(sizeof(smallBuffer)),
              "a small buffer answers 4 and reports the required bytes");
        g_worldCell = nullptr;
        Check(loadBuffer(readGameRules, nullptr, bytes) == 5,
              "a missing world cell fails closed with 5");
        g_worldCell = g_world;
        g_gameRuleSelectedFromDb = false;
        std::memset(state, 0, 0x60);

        // The live shape: a name interned at load has an id above the static token table's last
        // id (0x141667588) yet inside the 0x141667590 array's 0x1fffe cells
        // (0x140C37D50#L64-L65). The stand-in id 20000 stands above the stand-in static max 10405.
        {
            prime();
            Declaration dynamicDeclaration;
            FillThreeOptions(dynamicDeclaration);
            Check(declareContent("game_rule", "richchildhood", "dynasty_choice", 0, 0,
                                 dynamicDeclaration.fields, 3) == 1,
                  "a rule for the dynamic-token read check is declared");
            applyContent();
            void* dynamicRecord = ruleObject("dynasty_choice");
            const std::uint32_t dynamicId =
                dynamicRecord != nullptr ? U32At(dynamicRecord, 0x10) : 0u;
            Check(dynamicRecord != nullptr && dynamicId > g_tier2NameMaxCell &&
                      dynamicId <= kTokenSpaceMaxId,
                  "the rule's token id sits above the static-max cell and inside the token space");
            static std::string dynamicRuleName = "dynasty_choice";
            if (dynamicId <= kTokenSpaceMaxId) g_tier2NameArray[dynamicId] = &dynamicRuleName;

            std::memset(state, 0, 0x60);
            g_worldCell = g_world;
            int dynamicSelection[2] = {static_cast<int>(dynamicId), 405};
            int* begin = dynamicSelection;
            int* end = dynamicSelection + 2;
            int* cap = dynamicSelection + 2;
            std::memcpy(state + 0x10, &begin, sizeof(begin));
            std::memcpy(state + 0x18, &end, sizeof(end));
            std::memcpy(state + 0x20, &cap, sizeof(cap));
            g_gameRuleSelectedFromDb = true;

            std::vector<unsigned char> dynamicBytes;
            Check(loadBuffer(readGameRules, nullptr, dynamicBytes) == 0 &&
                      intAt(dynamicBytes, 16) == 1 &&
                      stringAt(dynamicBytes, intAt(dynamicBytes, 24)) == "dynasty_choice" &&
                      static_cast<std::uint32_t>(intAt(dynamicBytes, 28)) == dynamicId,
                  "the list reads a rule whose token id is above the static max");
            Check(loadBuffer(readGameRules, "dynasty_choice", dynamicBytes) == 0 &&
                      intAt(dynamicBytes, 16) == 1 && intAt(dynamicBytes, 40) == 405,
                  "the named read resolves it and its selected option");
            Check(loadBuffer(readGameRules, "no_such_rule_xyz", dynamicBytes) == 7,
                  "an unknown name answers 7 even with a dynamic-id rule in the DB");

            if (dynamicId <= kTokenSpaceMaxId) g_tier2NameArray[dynamicId] = nullptr;
            Check(loadBuffer(readGameRules, nullptr, dynamicBytes) == 5 &&
                      PluginLogged("has token id") && PluginLogged("no interned name"),
                  "a rule id with no name in the array fails closed with a log line naming it");
            g_gameRuleSelectedFromDb = false;
            std::memset(state, 0, 0x60);
            prime();
        }

        DlcRowStandIn rows[3] = {};
        rows[0].name = "Ruler Designer";
        rows[0].bit = 1;
        rows[1].name = "The Reaper's Due";
        rows[1].bit = 0x4000;
        rows[2].name = "Monks And Mystics";
        rows[2].bit = 0x10000;
        void* listHeader[3] = {&rows[0], &rows[3], &rows[3]};
        setDlcList(listHeader);
        g_dlcActiveNames.clear();
        g_dlcActiveNames.push_back("The Reaper's Due");
        g_dlcPresentCalls = 0;

        Check(loadBuffer(readDlc, nullptr, bytes) == 0, "the DLC list reads");
        Check(intAt(bytes, 0) == 1 && intAt(bytes, 4) == 20 && intAt(bytes, 8) == 12 &&
                  intAt(bytes, 12) == 3 && intAt(bytes, 16) == 20,
              "the DLC buffer header is version 1, 20 bytes, record 12, three rows");
        Check(stringAt(bytes, intAt(bytes, 20)) == "Ruler Designer" &&
                  intAt(bytes, 24) == 0,
              "the first DLC row reads its name and inactive flag");
        Check(stringAt(bytes, intAt(bytes, 32)) == "The Reaper's Due" &&
                  intAt(bytes, 36) == 1,
              "the DLC the game holds answers active through HasDlc");
        Check(stringAt(bytes, intAt(bytes, 44)) == "Monks And Mystics" &&
                  intAt(bytes, 48) == 0,
              "the third row is inactive");
        Check(g_dlcPresentCalls == 6,
              "HasDlc is asked once per known DLC on each pass (size probe and read)");

        Check(loadBuffer(readDlc, "Reapers", bytes) == 0 && intAt(bytes, 12) == 1 &&
                  intAt(bytes, 24) == 1 &&
                  stringAt(bytes, intAt(bytes, 20)) == "The Reaper's Due",
              "the Reapers alias resolves to The Reaper's Due and reads active");
        Check(g_dlcPresentName == "The Reaper's Due",
              "the engine test received the list's canonical name");
        Check(loadBuffer(readDlc, "Mystics", bytes) == 0 && intAt(bytes, 24) == 0 &&
                  stringAt(bytes, intAt(bytes, 20)) == "Monks And Mystics",
              "the Mystics alias resolves to Monks And Mystics and reads inactive");
        Check(loadBuffer(readDlc, "Monks and Mystics", bytes) == 0 &&
                  stringAt(bytes, intAt(bytes, 20)) == "Monks And Mystics",
              "the lower-case and Monks and Mystics spelling maps the same way");
        Check(loadBuffer(readDlc, "No Such Dlc", bytes) == 7,
              "an unknown DLC name answers 7 (the route maps it to 404)");
        const std::string longDlc(257, 'd');
        Check(loadBuffer(readDlc, longDlc.c_str(), bytes) == 6,
              "a DLC name over the 256-byte limit answers 6");

        setDlcList(nullptr);
        setDlcListUnavailable(1);
        Check(loadBuffer(readDlc, nullptr, bytes) == 5,
              "an unresolved DLC list fails closed with 5");
        setDlcListUnavailable(0);
        setDlcList(nullptr);
        g_dlcActiveNames.clear();
    }

    ResetGameRuleStandIn();
}

}  // namespace ck2net_test
