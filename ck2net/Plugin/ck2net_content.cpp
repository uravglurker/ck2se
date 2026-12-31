#include "ck2net_internal.h"
#include "ck2net_character_internal.h"
#include "ck2net_content_self_check.h"
#include "ck2net_modifier_table.g.h"

#include <algorithm>
#include <utility>
#include <unordered_map>

namespace ck2net_internal {

namespace {

struct DeferredContentFieldWrite {
    const ck2net::Ck2NetKindDesc* kind = nullptr;
    void* object = nullptr;
    const ck2net::Ck2NetFieldDesc* field = nullptr;
    bool existing = false;
    std::uint32_t type = 0;
    std::int64_t integer = 0;
    std::string text;
    std::vector<std::string> items;
};

std::vector<DeferredContentFieldWrite> g_deferredContentFieldWrites;
bool g_resolvingDeferredContentFields = false;

// The kind apply order is fixed by the manifest, so a reference field naming a declaration of a
// kind that has not appended yet is deferred until every kind in the window has been appended.
bool ContentDeclaredInThisWindow(const char* kind, const char* name) {
    if (g_resolvingDeferredContentFields || kind == nullptr || name == nullptr ||
        name[0] == '\0')
        return false;
    for (const PendingContentDeclaration& pending : g_pendingContent) {
        if (pending.kind == kind && pending.name == name) return true;
    }
    return false;
}

void DeferContentField(const ck2net::Ck2NetKindDesc& kind, void* object,
                       const ck2net::Ck2NetFieldDesc& field,
                       const ck2net::content::DeclaredField& value, bool existing) {
    DeferredContentFieldWrite write;
    write.kind = &kind;
    write.object = object;
    write.field = &field;
    write.existing = existing;
    write.type = value.type;
    write.integer = value.integer;
    if (value.text != nullptr) write.text = value.text;
    for (std::uint32_t index = 0; index < value.itemCount; ++index) {
        if (value.items != nullptr && value.items[index] != nullptr)
            write.items.emplace_back(value.items[index]);
    }
    g_deferredContentFieldWrites.push_back(std::move(write));
}

}  // namespace

void ContentClearDeferredFields() {
    g_deferredContentFieldWrites.clear();
    g_resolvingDeferredContentFields = false;
}

// The embedded modifier block sits at offset 0 for most kinds; job_action's is at +0x188:
// an i32[191] at block+0x28, stored as block+0x28+4*slot. A store must also clear the
// block+0x391 byte, or the value is in the slot and never read (0x14086D420#L77).
constexpr std::size_t kModifierSlotArrayOffset = 0x28;   // i32[191]
constexpr std::size_t kModifierSlotCount = 191;
constexpr std::size_t kModifierHasValueOffset = 0x391;   // 0 = the block holds a value

struct ModifierBlockKindRow {
    const char* kind;
    const char* locator;
    std::uint32_t blockOffset = 0;
};

// Hand-written on purpose: modifier-keys.csv carries the key -> descriptor slot evidence, not
// the claim that this kind's object embeds the block at +0, which needs its own ctor or
// loader body per kind.
constexpr ModifierBlockKindRow kModifierBlockKinds[] = {
    {"artifact",
     "0x140177430#L8 (the ctor calls FUN_14086ffd0 on the object) -> 0x14086FFD0#L19 "
     "(FUN_14086cd20(param_1), so the block is at +0); 0x140177E70#L248 (the handler's "
     "default arm hands the object to FUN_14086D420, whose store is #L91)"},
    {"bloodline",
     "0x1401816D0#L14 (the ctor calls FUN_14086ffd0 on the object) -> 0x14086FFD0#L19 "
     "(FUN_14086cd20(param_1), so the block is at +0); 0x140181B40#L253 (the default arm "
     "tail-jumps through the shim 0x140870C40 to FUN_14086D420, store #L91)"},
    {"building",
     "0x140188160#L27 (the ctor calls FUN_14086cd20 on the object, so the block is at +0); "
     "0x140189DF0#L233 (the handler's default arm calls FUN_14086D420, store #L91); "
     "0x14086F6E0#L28-L37 (the holding's accumulation adds the object's 191 slots into its "
     "own block, per active building at 0x1409FD020#L313, into holding+0xf*8 at #L319)"},
    {"event_modifier",
     "0x140872BF0#L235-L236 (the event_modifiers loader allocates the 0x420 entry and calls "
     "FUN_1408700e0(entry, name)) -> 0x1408700E0#L19 (FUN_14086cd20(param_1), so the block "
     "is at +0); the 0x398 instance class of the same kind reaches the same layout the other "
     "way - 0x140866A00#L14 allocates its own object and copies a built block into it through "
     "0x14086F3D0#L18-L23, which writes the slots at +0x28. That ctor takes no name and "
     "returns a new object, so it is not the in-place contract ContentConstruct calls: "
     "register the 0x420 definition (0x1408700E0), never 0x140866A00. 0x14086FCF0#L15 (the "
     "per-key handler hands every key but `tag` to FUN_14086D420, store #L91)"},
    {"job_action",
     "0x140332120#L80 (the ctor passes param_1+0x31 to FUN_1408700e0, so the 0x420-byte "
     "block is at object+0x188); 0x140332710#L88 (the parser's default arm tail-jumps through "
     "the shim 0x140870C40; 0x140870C40#L25 reaches FUN_14086D420, store #L91); the block's "
     "has-value byte is read at object+0x519 (0x1401EDC10#L208) and the whole block is "
     "accumulated at 0x1401EF8C0#L1025",
     0x188u},
    {"government",
     "0x1407AE330#L13 (the ctor calls the base 0x940 decision ctor, whose event_modifier block "
     "sits at object+0: slots at +0x28, has-value at +0x391) -> 0x140464340#L30; "
     "0x1407AEF70#L141-L143 (the parser default arm forwards to 0x140466370#L385 -> "
     "0x14086D420#L91)"},
    {"culture",
     "0x14045DD90#L219 (the culture ctor calls FUN_14086FFD0 on object+0x400) -> "
     "0x14086FFD0#L19 (FUN_14086CD20(param_1), so the 0x420 block is at +0x400); "
     "0x14045EAC0#L420-L428 (the parser's character_modifier arm resets and names it); "
     "the modifier keys accumulate through 0x14086D420#L91; the has-value byte is at +0x791",
     0x400u},
    {"law",
     "0x140464340#L30 (the ctor calls FUN_14086cd20 on the object, so the block is at +0); "
     "0x140466370#L385 (the handler's default arm calls FUN_14086D420, store #L91)"},
    {"offmap_policy",
     "0x14038DE10#L212 (the loader calls FUN_1408700e0(obj, name) on the 0x440 object it "
     "just allocated) -> 0x1408700E0#L19 (FUN_14086cd20(param_1), so the block is at +0); "
     "0x140897EC0#L222 (the handler's default arm tail-jumps through the shim 0x140870C40 to "
     "FUN_14086D420, store #L91)"},
    {"offmap_status",
     "0x14038E480#L212 (the loader calls FUN_1408700e0(obj, name) on the 0x440 object it "
     "just allocated) -> 0x1408700E0#L19 (FUN_14086cd20(param_1), so the block is at +0); "
     "0x140897EC0#L222 (the handler's default arm tail-jumps through the shim 0x140870C40 to "
     "FUN_14086D420, store #L91)"},
    {"objective",
     "0x140367250#L6-L14 (the objective ctor calls FUN_14086CD20 on the object and resets the "
     "191 i32 slots at +0x28), so the 0x420 modifier block is at +0; 0x1403690E0#L91-L93 (the "
     "parser's default arm hands any other key to FUN_14086D420, store #L91)"},
    {"society",
     "0x140367250#L28 (the ctor calls FUN_14086cd20 on the object, so the block is at +0); "
     "0x1403690E0#L92 (the handler's default arm calls FUN_14086D420, store #L91)"},
    {"trait",
     "0x140AA4300#L25 (the ctor calls FUN_1408700e0 on the object) -> 0x1408700E0#L19 "
     "(FUN_14086cd20(param_1), so the block is at +0); the same ctor builds two more blocks at "
     "param_1 + 0xb8 and +0x13c (#L122-L123, qwords, so +0x5c0 and +0x9e0), and the one the "
     "vocabulary keys land in is the first: 0x140AA4C00#L772 hands param_1 - not a member - "
     "to the shim 0x140870C40, whose tail jump reaches FUN_14086D420's store at #L91"},
    {"triggered_modifier",
     "0x140874280#L340 (the loader calls FUN_1408700e0(obj, name) on the 0x4e8 object it "
     "just allocated) -> 0x1408700E0#L19 (FUN_14086cd20(param_1), so the block is at +0); "
     "0x140873EA0#L37 (the handler's default arm calls FUN_14086D420, store #L91)"},
    {"retinue_subunit",
     "0x1409D1AE0#L42 (the ctor calls FUN_14086FFD0 on object+0x48) -> 0x14086FFD0#L19 "
     "(FUN_14086cd20(param_1), so the 0x420 block is at +0x48); 0x1409D1CC0#L30-L33 "
     "(the parser arm hands the block to its handler vtable slot 0x18, which reaches "
     "FUN_14086D420's store at #L91); the ctor names it from the retinue name via "
     "FUN_140870910 at #L52; the has-value byte is at object+0x3d9",
     0x48u},
    {"wonder_upgrade",
     "0x140C0AA60#L62 (the ctor calls FUN_14086CD20 on object+0x218) and #L67 (object+0x5b0) "
     "-> the two 0x398 modifier blocks at +0x218/+0x5b0; 0x140C0ADE0#L174-L176 (local_modifier) "
     "and #L196-L198 (owner_modifier) hand the blocks to their handler; bare modifier keys route "
     "to the first block at +0x218, and prefixed keys use the named-block table for both",
     0x218u},
    {"wonder_stage",
     "0x140BF73D0#L22-L26 (the ctor calls FUN_14086CD20 on object+0x10) and #L37 (object+0x3a8) "
     "-> local_modifier +0x10 and owner_modifier +0x3a8; the stage key handler 0x140BF75A0 has no "
     "decompiled body, so the key-to-offset map is inferred and stage fields are refused first cut",
     0x10u},
    {"trade_route",
     "0x140A9ECE0#L45 (the ctor calls FUN_14086CD20 on object+0x50) -> the 0x398 modifier block at "
     "+0x50; 0x140A9F130#L55-L57 (token 0x287a) hands the block to its handler; the second block "
     "at +0x3e8 has no key or reader",
     0x50u},
};
constexpr std::size_t kModifierBlockKindRows =
    sizeof(kModifierBlockKinds) / sizeof(kModifierBlockKinds[0]);
// execution_method has no name identity; its declaration key maps to the appended vector entry
// for the clause and weighted-block entries of the same declaration.
std::unordered_map<std::string, void*> g_executionMethodByName;

void ContentDiscardContent(const ck2net::Ck2NetKindDesc& kind, const char* name) {
    if (name != nullptr && std::strcmp(kind.kind, "execution_method") == 0)
        g_executionMethodByName.erase(name);
}

void ContentClearExecutionMethodNames() { g_executionMethodByName.clear(); }

// A kind that embeds several named 0x420 blocks (religion: province, character,
// unit_modifier, unit_home_modifier, character_modifier). A declaration key is "<block>.<slot>"
// and each block has its own base offset; the slot is the shared modifier vocabulary.
struct NamedModifierBlockRow {
    const char* kind;
    const char* prefix;
    std::uint32_t blockOffset = 0;
};

constexpr NamedModifierBlockRow kNamedModifierBlockKinds[] = {
    {"religion", "province.", 0x338u},
    {"religion", "character.", 0x758u},
    {"religion", "unit_modifier.", 0xbb8u},
    {"religion", "unit_home_modifier.", 0xfd8u},
    {"religion", "character_modifier.", 0x13f8u},
    {"government", "unit_modifier.", 0xc88u},
    {"government", "unit_home_modifier.", 0x10a8u},
    {"government", "character_modifier.", 0x14c8u},
    {"wonder_upgrade", "local_modifier.", 0x218u},
    {"wonder_upgrade", "owner_modifier.", 0x5b0u},
    {"wonder_stage", "local_modifier.", 0x10u},
    {"wonder_stage", "owner_modifier.", 0x3a8u},
};
constexpr std::size_t kNamedModifierBlockKindRows =
    sizeof(kNamedModifierBlockKinds) / sizeof(kNamedModifierBlockKinds[0]);

constexpr bool ModifierSlotsFitTheArray() {
    for (std::size_t index = 0; index < kModifierSlotRows; ++index) {
        if (kModifierSlots[index].slot >= kModifierSlotCount) return false;
    }
    return true;
}
static_assert(ModifierSlotsFitTheArray(), "a modifier slot must be inside the i32[191] array");

const ModifierSlotRow* FindModifierSlot(const char* script) {
    if (script == nullptr) return nullptr;
    for (std::size_t index = 0; index < kModifierSlotRows; ++index) {
        if (std::strcmp(kModifierSlots[index].script, script) == 0)
            return &kModifierSlots[index];
    }
    return nullptr;
}

bool FindNamedModifierBlockField(const char* kind, const char* script,
                                 const ModifierSlotRow*& row, std::uint32_t& blockOffset) {
    if (kind == nullptr || script == nullptr) return false;
    for (std::size_t index = 0; index < kNamedModifierBlockKindRows; ++index) {
        const NamedModifierBlockRow& entry = kNamedModifierBlockKinds[index];
        if (std::strcmp(entry.kind, kind) != 0) continue;
        const std::size_t length = std::strlen(entry.prefix);
        if (std::strncmp(script, entry.prefix, length) != 0) continue;
        row = FindModifierSlot(script + length);
        if (row == nullptr) return false;
        blockOffset = entry.blockOffset;
        return true;
    }
    return false;
}

const ModifierBlockKindRow* FindModifierBlockKind(const char* kind) {
    if (kind == nullptr) return nullptr;
    for (std::size_t index = 0; index < kModifierBlockKindRows; ++index) {
        if (std::strcmp(kModifierBlockKinds[index].kind, kind) == 0)
            return &kModifierBlockKinds[index];
    }
    return nullptr;
}

const ck2net::Ck2NetKindDesc* ContentKindDesc(const char* kind) {
    if (kind == nullptr) return nullptr;
    for (std::uint32_t index = 0; index < ck2net::content::kKindCount; ++index) {
        if (std::strcmp(ck2net::content::kKinds[index]->kind, kind) == 0)
            return ck2net::content::kKinds[index];
    }
    return nullptr;
}

// The content manifest kinds: the canonical name GET /game/content reports, the singular alias
// the filter also accepts, and the content descriptor whose append state applies to the kind.
struct ContentKindDef {
    const char* canonical;
    const char* alias;
    const char* descriptor;
};

constexpr ContentKindDef kContentKindDefs[] = {
    {"events", "event", nullptr},
    {"event_blocks", "event_block", nullptr},
    {"decisions", "decision", nullptr},
    {"buildings", "building", "building"},
    {"event_modifiers", "event_modifier", "event_modifier"},
    {"opinion_modifiers", "opinion_modifier", "opinion_modifier"},
    {"minor_titles", "minor_title", "minor_title"},
    {"job_titles", "job_title", "job_title"},
    {"job_actions", "job_action", "job_action"},
    {"council_positions", "council_position", "council_position"},
    {"cb_types", "cb_type", "cb_type"},
    {"mercenaries", "mercenary", "mercenary"},
    {"culture_groups", "culture_group", "culture_group"},
    {"cultures", "culture", "culture"},
    {"religion_groups", "religion_group", "religion_group"},
    {"religions", "religion", "religion"},
    {"religion_modifiers", "religion_modifier", "religion_modifier"},
    {"religion_feature_groups", "religion_feature_group", "religion_feature_group"},
    {"religion_features", "religion_feature", "religion_feature"},
    {"law_groups", "law_group", "law_group"},
    {"laws", "law", "law"},
    {"governments", "government", "government"},
    {"retinue_subunits", "retinue_subunit", "retinue_subunit"},
    {"wonders", "wonder", "wonder"},
    {"wonder_upgrades", "wonder_upgrade", "wonder_upgrade"},
    {"trade_routes", "trade_route", "trade_route"},
    {"offmap_powers", "offmap_power", "offmap_power"},
    {"offmap_policies", "offmap_policy", "offmap_policy"},
    {"offmap_statuses", "offmap_status", "offmap_status"},
    {"artifacts", "artifact", "artifact"},
    {"bloodlines", "bloodline", "bloodline"},
    {"objectives", "objective", "objective"},
    {"execution_methods", "execution_method", "execution_method"},
    {"succession_voting", "succession_voting", "succession_voting"},
    {"council_voting", "council_voting", "council_voting"},
    {"game_rules", "game_rule", "game_rule"},
    {"nicknames", "nickname", "nickname"},
    {"defined_text", "defined_text", nullptr},
    {"traits", "trait", "trait"},
    {"on_actions", "on_action", nullptr},
    {"namespaces", "namespace", nullptr},
};
constexpr std::size_t kContentKindDefsCount =
    sizeof(kContentKindDefs) / sizeof(kContentKindDefs[0]);

bool SameTextNoCase(const char* left, const char* right) {
    if (left == nullptr || right == nullptr) return false;
    while (*left != '\0' && *right != '\0') {
        char a = *left++;
        char b = *right++;
        if (a >= 'A' && a <= 'Z') a = static_cast<char>(a - 'A' + 'a');
        if (b >= 'A' && b <= 'Z') b = static_cast<char>(b - 'A' + 'a');
        if (a != b) return false;
    }
    return *left == '\0' && *right == '\0';
}

int FindContentKindDef(const char* name) {
    if (name == nullptr || name[0] == '\0') return -1;
    for (std::size_t index = 0; index < kContentKindDefsCount; ++index) {
        if (SameTextNoCase(name, kContentKindDefs[index].canonical) ||
            SameTextNoCase(name, kContentKindDefs[index].alias))
            return static_cast<int>(index);
    }
    return -1;
}

const char* CanonicalKindForDescriptor(const char* descriptor) {
    if (descriptor == nullptr) return nullptr;
    for (std::size_t index = 0; index < kContentKindDefsCount; ++index) {
        if (kContentKindDefs[index].descriptor != nullptr &&
            std::strcmp(kContentKindDefs[index].descriptor, descriptor) == 0)
            return kContentKindDefs[index].canonical;
    }
    return nullptr;
}

const char* LedgerModOrAnonymous(const char* modId) {
    return modId != nullptr && modId[0] != '\0' ? modId : "?";
}

ContentLedgerItem* LatestLedgerItem(const char* modId, const char* kind, const char* name) {
    for (std::size_t index = g_contentLedger.size(); index > 0; --index) {
        ContentLedgerItem& item = g_contentLedger[index - 1];
        if (std::strcmp(item.modId, modId) == 0 && std::strcmp(item.kind, kind) == 0 &&
            std::strcmp(item.name, name) == 0)
            return &item;
    }
    return nullptr;
}

void AppendLedgerItem(const char* modId, const char* kind, const char* name, int stage, int id) {
    ContentLedgerItem item;
    std::snprintf(item.modId, sizeof(item.modId), "%s", LedgerModOrAnonymous(modId));
    std::snprintf(item.kind, sizeof(item.kind), "%s", kind);
    std::snprintf(item.name, sizeof(item.name), "%s", name);
    item.id = id;
    item.stage = stage;
    g_contentLedger.push_back(std::move(item));
}

ContentPendingMark ContentPendingMarkNow() {
    ContentPendingMark mark;
    mark.content = g_pendingContent.size();
    mark.buildings = g_pendingBuildings.size();
    mark.minorTitles = g_pendingMinorTitles.size();
    mark.jobTitles = g_pendingJobTitles.size();
    mark.definitionClauses = g_pendingDefinitionClauses.size();
    mark.lawClauses = g_pendingLawClauses.size();
    mark.successionBlocks = g_pendingSuccessionVotingBlocks.size();
    mark.successionStances = g_pendingSuccessionVotingStances.size();
    mark.weightedBlocks = g_pendingContentWeightedBlocks.size();
    mark.definedTexts = g_pendingDefinedTexts.size();
    mark.ledger = g_contentLedger.size();
    mark.sprites = SpritePendingMark();
    return mark;
}

std::size_t ContentPendingRollback(const ContentPendingMark& mark) {
    std::size_t dropped = 0;
    auto trim = [&dropped](auto& values, std::size_t keep) {
        if (values.size() <= keep) return;
        dropped += values.size() - keep;
        values.resize(keep);
    };
    trim(g_pendingContent, mark.content);
    trim(g_pendingBuildings, mark.buildings);
    trim(g_pendingMinorTitles, mark.minorTitles);
    trim(g_pendingJobTitles, mark.jobTitles);
    trim(g_pendingDefinitionClauses, mark.definitionClauses);
    trim(g_pendingLawClauses, mark.lawClauses);
    trim(g_pendingSuccessionVotingBlocks, mark.successionBlocks);
    trim(g_pendingSuccessionVotingStances, mark.successionStances);
    trim(g_pendingContentWeightedBlocks, mark.weightedBlocks);
    trim(g_pendingDefinedTexts, mark.definedTexts);
    // The manifest mirrors what a mod recorded; drop its declared/recorded rows with the queues.
    if (g_contentLedger.size() > mark.ledger) g_contentLedger.resize(mark.ledger);
    dropped += SpritePendingRollback(mark.sprites);
    return dropped;
}

void NoteContentDeclared(const char* modId, const char* kind, const char* name, int id) {
    if (kind == nullptr || kind[0] == '\0' || name == nullptr || name[0] == '\0') return;
    AppendLedgerItem(modId, kind, name, kContentStageDeclared, id);
}

void NoteContentRecorded(const char* modId, const char* kind, const char* name) {
    if (kind == nullptr || kind[0] == '\0' || name == nullptr || name[0] == '\0') return;
    const char* mod = LedgerModOrAnonymous(modId);
    if (ContentLedgerItem* item = LatestLedgerItem(mod, kind, name)) {
        if (item->stage < kContentStageRecorded) item->stage = kContentStageRecorded;
        return;
    }
    AppendLedgerItem(mod, kind, name, kContentStageRecorded, -1);
}

void NoteContentApplied(const char* modId, const char* kind, const char* name, int id) {
    if (kind == nullptr || kind[0] == '\0' || name == nullptr || name[0] == '\0') return;
    const char* mod = LedgerModOrAnonymous(modId);
    if (ContentLedgerItem* item = LatestLedgerItem(mod, kind, name)) {
        if (item->stage < kContentStageApplied) item->stage = kContentStageApplied;
        if (id >= 0) item->id = id;
        return;
    }
    AppendLedgerItem(mod, kind, name, kContentStageApplied, id);
}

// Precedence: a kind's own handler reads a field before the default arm reaches the block.
const ModifierSlotRow* FindKindBlockField(const char* kind, const char* script) {
    if (FindModifierBlockKind(kind) == nullptr) return nullptr;
    const ModifierSlotRow* row = FindModifierSlot(script);
    if (row == nullptr) return nullptr;
    const ck2net::Ck2NetKindDesc* desc = ContentKindDesc(kind);
    if (desc == nullptr) return row;
    for (std::uint32_t index = 0; index < desc->fieldCount; ++index) {
        if (std::strcmp(desc->fields[index].script, script) == 0) return nullptr;
    }
    return row;
}

bool ModifierKeyWithoutSlot(const char* kind, const char* script) {
    if (FindModifierBlockKind(kind) == nullptr) return false;
    if (FindModifierSlot(script) != nullptr) return false;
    const ck2net::Ck2NetKindDesc* desc = ContentKindDesc(kind);
    if (desc == nullptr) return true;
    for (std::uint32_t index = 0; index < desc->fieldCount; ++index) {
        if (std::strcmp(desc->fields[index].script, script) == 0) return false;
    }
    return true;
}

void ReportUnplacedModifierKey(const char* kind, const char* modId, const char* name,
                               const char* field) {
    static std::vector<std::string> said;
    std::string key;
    key.assign(kind);
    key.push_back('\n');
    key.append(field);
    for (const std::string& line : said) {
        if (line == key) return;
    }
    said.push_back(std::move(key));
    Log(0, "%s '%s' (mod '%s'): modifier key '%s' is recorded in the bag but the modifier "
           "block has no slot this build can place - not written to the engine object",
        kind, name, modId, field);
}

// The wire carries the member's float in the integer slot; the engine's store is x1000, rounded half away from zero.
bool ModifierStoreValue(std::uint32_t type, std::int64_t wire, std::int32_t* milli) {
    if (type != static_cast<std::uint32_t>(ck2net::Ck2NetValueType::Float)) return false;
    const std::int32_t bits = static_cast<std::int32_t>(wire);
    float value = 0.0f;
    std::memcpy(&value, &bits, sizeof(value));
    *milli = static_cast<std::int32_t>(std::lround(value * 1000.0f));
    return true;
}

void WriteModifierBlockValue(void* object, std::uint32_t blockOffset, const ModifierSlotRow& row,
                             std::int32_t milli) {
    auto* bytes = static_cast<unsigned char*>(object);
    std::memcpy(bytes + blockOffset + kModifierSlotArrayOffset + row.slot * sizeof(std::int32_t),
                &milli, sizeof(milli));
    bytes[blockOffset + kModifierHasValueOffset] = 0;
}

bool AppendBlockValue(PendingContentDeclaration& declaration, const char* kind, const char* modId,
                      const char* name, const ModifierSlotRow& row,
                      const ck2net::content::DeclaredField& wire, std::uint32_t blockOffset,
                      bool hasBlockOffset) {
    std::int32_t milli = 0;
    if (!ModifierStoreValue(wire.type, wire.integer, &milli)) {
        Log(2, "%s '%s' (mod '%s'): modifier key '%s' arrived with wire type %u, not the "
               "member's float - not written to the block",
            kind, name, modId, wire.field, wire.type);
        return false;
    }
    PendingBlockValue value;
    value.script = wire.field;
    value.slot = row.slot;
    value.milli = milli;
    value.blockOffset = blockOffset;
    value.hasBlockOffset = hasBlockOffset;
    declaration.block.push_back(std::move(value));
    return true;
}

void WriteDefinitionModifierBlock(const ck2net::Ck2NetKindDesc& kind, void* object,
                                  const char* name) {
    if (object == nullptr || name == nullptr || g_pendingContent.empty()) return;
    const ModifierBlockKindRow* blockKind = FindModifierBlockKind(kind.kind);
    const std::uint32_t kindOffset = blockKind != nullptr ? blockKind->blockOffset : 0u;
    for (const PendingContentDeclaration& declaration : g_pendingContent) {
        if (declaration.block.empty()) continue;
        if (declaration.kind != kind.kind || declaration.name != name) continue;
        for (const PendingBlockValue& value : declaration.block) {
            const std::uint32_t blockOffset =
                value.hasBlockOffset ? value.blockOffset : kindOffset;
            const ModifierSlotRow row{value.script.c_str(), value.slot, ""};
            WriteModifierBlockValue(object, blockOffset, row, value.milli);
            Log(0, "%s '%s' (mod '%s'): %s written into the embedded modifier block at +0x%x "
                   "(slot %u, i32 x1000 = %d; the parser's own store is 0x14086D420#L91)",
                kind.kind, name, declaration.modId.c_str(), value.script.c_str(),
                static_cast<unsigned>(blockOffset + kModifierSlotArrayOffset +
                                      value.slot * sizeof(std::int32_t)),
                value.slot, value.milli);
        }
    }
}

std::string ReadContentObjectString(const void* object, std::size_t offset) {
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

void FillContentString(unsigned char* text, const char* value, std::size_t length) {
    std::memset(text, 0, 0x20);
    *reinterpret_cast<std::size_t*>(text + 0x18) = 15;
    auto assign = reinterpret_cast<void(__cdecl*)(void*, const char*, std::size_t)>(
        ContentResolveId(kIdContentStringAssign));
    if (assign != nullptr) assign(text, value != nullptr ? value : "", length);
}

void* ResolveGraphicalCultureName(const std::string& name) {
    auto getManager = reinterpret_cast<void*(__cdecl*)()>(
        ContentResolveId(kIdGraphicalCultureManager));
    auto find = reinterpret_cast<void*(__cdecl*)(void*, void*)>(
        ContentResolveId(kIdGraphicalCultureLookup));
    if (getManager == nullptr || find == nullptr) return nullptr;
    void* manager = getManager();
    if (manager == nullptr) return nullptr;
    alignas(16) unsigned char text[0x20] = {};
    FillContentString(text, name.c_str(), name.size());
    return find(manager, text);
}

bool WriteGraphicalCultureField(const ck2net::Ck2NetKindDesc& kind, void* object,
                                const ck2net::Ck2NetFieldDesc& field,
                                const ck2net::content::DeclaredField& value, bool replace,
                                char* error, std::size_t capacity) {
    if (field.offset + 0x18 > kind.size) {
        std::snprintf(error, capacity, "the graphical culture list exceeds the object");
        return false;
    }
    auto push = reinterpret_cast<void(__cdecl*)(void*, void*)>(ContentResolveId(2900));
    if (push == nullptr) {
        std::snprintf(error, capacity, "the vector push helper did not resolve");
        return false;
    }
    struct VectorHeader {
        unsigned char* begin;
        unsigned char* end;
        unsigned char* cap;
    };
    auto* header = reinterpret_cast<VectorHeader*>(static_cast<unsigned char*>(object) +
                                                   field.offset);
    if (replace) header->end = header->begin;
    auto pushOne = [&](const std::string& name) -> bool {
        void* resolved = ResolveGraphicalCultureName(name);
        if (resolved == nullptr) {
            std::snprintf(error, capacity, "graphical culture '%s' did not resolve", name.c_str());
            return false;
        }
        void* element = resolved;
        push(header, &element);
        return true;
    };
    if (field.type == ck2net::Ck2NetValueType::GraphicalCultureRef) {
        if (value.text == nullptr) {
            std::snprintf(error, capacity, "the graphical culture name is missing");
            return false;
        }
        return pushOne(value.text);
    }
    for (std::uint32_t index = 0; index < value.itemCount; ++index) {
        if (!pushOne(value.items != nullptr && value.items[index] != nullptr
                         ? value.items[index]
                         : ""))
            return false;
    }
    return true;
}

bool WriteCultureNameList(const ck2net::Ck2NetKindDesc& kind, void* object,
                          const ck2net::Ck2NetFieldDesc& field,
                          const ck2net::content::DeclaredField& value, char* error,
                          std::size_t capacity) {
    std::size_t primaryOffset = 0, altOffset = 0, weightOffset = 0, totalOffset = 0;
    if (std::strcmp(field.script, "male_names") == 0) {
        primaryOffset = 0x1b8;
        altOffset = 0x1e8;
        weightOffset = 0x1d0;
        totalOffset = 0x200;
    } else if (std::strcmp(field.script, "female_names") == 0) {
        primaryOffset = 0x208;
        altOffset = 0x220;
        weightOffset = 0x238;
        totalOffset = 0x250;
    } else {
        std::snprintf(error, capacity, "unknown culture name list '%s'", field.script);
        return false;
    }
    if (totalOffset + sizeof(std::int32_t) > kind.size) {
        std::snprintf(error, capacity, "the name list exceeds the object");
        return false;
    }
    auto pushString = reinterpret_cast<void(__cdecl*)(void*, void*)>(
        ContentResolveId(kIdCultureStringVectorPush));
    auto pushInt = reinterpret_cast<void(__cdecl*)(void*, void*)>(
        ContentResolveId(kIdCultureIntVectorPush));
    if (pushString == nullptr || pushInt == nullptr) {
        std::snprintf(error, capacity, "the culture name-list vector helpers did not resolve");
        return false;
    }
    auto* bytes = static_cast<unsigned char*>(object);
    for (std::uint32_t index = 0; index < value.itemCount; ++index) {
        std::string entry = value.items != nullptr && value.items[index] != nullptr
                                ? value.items[index]
                                : "";
        std::size_t colon = entry.find(':');
        std::string namePart = colon == std::string::npos ? entry : entry.substr(0, colon);
        std::int32_t weight = 100;
        if (colon != std::string::npos) {
            std::size_t colonEnd = entry.find(':', colon + 1);
            std::string weightPart = entry.substr(
                colon + 1, colonEnd == std::string::npos ? std::string::npos
                                                         : colonEnd - colon - 1);
            weight = std::atoi(weightPart.c_str());
            if (weight < 0) weight = 0;
        }
        std::size_t under = namePart.find('_');
        std::string primary = under == std::string::npos ? namePart : namePart.substr(0, under);
        std::string alternate;
        if (under != std::string::npos) {
            std::size_t second = namePart.find('_', under + 1);
            alternate = namePart.substr(under + 1, second == std::string::npos
                                                        ? std::string::npos
                                                        : second - under - 1);
        }
        alignas(16) unsigned char primaryText[0x20] = {};
        alignas(16) unsigned char altText[0x20] = {};
        FillContentString(primaryText, primary.c_str(), primary.size());
        FillContentString(altText, alternate.c_str(), alternate.size());
        pushString(bytes + primaryOffset, primaryText);
        pushString(bytes + altOffset, altText);
        pushInt(bytes + weightOffset, &weight);
        std::int32_t total = 0;
        std::memcpy(&total, bytes + totalOffset, sizeof(total));
        total += weight;
        std::memcpy(bytes + totalOffset, &total, sizeof(total));
    }
    return true;
}

bool WriteCultureRef(const ck2net::Ck2NetKindDesc& kind, void* object,
                     const ck2net::Ck2NetFieldDesc& field,
                     const ck2net::content::DeclaredField& value, bool existing, char* error,
                     std::size_t capacity) {
    if (field.offset + sizeof(void*) > kind.size) {
        std::snprintf(error, capacity, "the culture reference exceeds the object");
        return false;
    }
    const ck2net::Ck2NetKindDesc* cultureKind = ContentKindDesc("culture");
    if (cultureKind == nullptr) {
        std::snprintf(error, capacity, "the culture kind is not in this build");
        return false;
    }
    void* registry = ContentResolveRegistry(*cultureKind);
    if (registry == nullptr) {
        std::snprintf(error, capacity, "the culture registry is not in this process");
        return false;
    }
    const char* name = value.text != nullptr ? value.text : "";
    if (name[0] == '\0') {
        std::snprintf(error, capacity, "the culture reference name is empty");
        return false;
    }
    void* target = ContentFindName(*cultureKind, registry, name);
    if (target == nullptr) {
        if (ContentDeclaredInThisWindow("culture", name)) {
            DeferContentField(kind, object, field, value, existing);
            return true;
        }
        std::snprintf(error, capacity, "culture '%s' does not resolve", name);
        return false;
    }
    std::memcpy(static_cast<unsigned char*>(object) + field.offset, &target, sizeof(target));
    return true;
}

int __cdecl TableDeclareContent(const char* kind, const char* modId, const char* name, int order,
                                int hasOrder, const ck2net::content::DeclaredField* fields,
                                int fieldCount) {
    const char* canonicalKind = CanonicalKindForDescriptor(kind);
    if (canonicalKind != nullptr && modId != nullptr && modId[0] != '\0' && name != nullptr &&
        name[0] != '\0')
        NoteContentDeclared(modId, canonicalKind, name);
    if (kind == nullptr || kind[0] == '\0' || modId == nullptr || modId[0] == '\0' ||
        name == nullptr || name[0] == '\0' || fieldCount < 0 ||
        (fieldCount > 0 && fields == nullptr)) {
        Log(2, "content declaration refused: kind, mod, name or field array is missing");
        return 0;
    }

    PendingContentDeclaration declaration;
    declaration.kind = kind;
    declaration.modId = modId;
    declaration.name = name;
    declaration.order = order;
    declaration.hasOrder = hasOrder != 0;

    for (int index = 0; index < fieldCount; ++index) {
        const ck2net::content::DeclaredField& wire = fields[index];
        if (wire.field == nullptr || wire.field[0] == '\0') {
            Log(2, "content declaration '%s' (mod '%s', kind '%s') refused: a field has no name",
                name, modId, kind);
            return 0;
        }
        if (std::strcmp(kind, "trait") == 0) {
            const char* traitReason = nullptr;
            if (std::strcmp(wire.field, "opinions") == 0)
                traitReason = "is the deprecated opinions list this build does not carry";
            else if (std::strcmp(wire.field, "country") == 0 ||
                     std::strcmp(wire.field, "province") == 0)
                traitReason = "is a nested modifier block this build does not carry";
            else if (std::strcmp(wire.field, "congenital") == 0)
                traitReason = "is accepted and discarded by the engine parser and is not carried here";
            else if (std::strncmp(wire.field, "tolerates_", 10) == 0)
                traitReason = "is a dynamic religion prefix this build does not carry";
            if (traitReason != nullptr) {
                Log(2, "ck2se: content: mod '%s' kind 'trait' declaration '%s' refused: field '%s' %s",
                    modId, name, wire.field, traitReason);
                return 0;
            }
        }
        if (std::strcmp(kind, "job_action") == 0 &&
            std::strcmp(wire.field, "display_on_map") == 0) {
            Log(2, "ck2se: content: mod '%s' kind 'job_action' declaration '%s' refused: field "
                   "'display_on_map' is a list of 0xb8-byte items whose key parser 0x140334360 is "
                   "absent from the corpus - refused rather than guessed",
                modId, name);
            return 0;
        }
        if (std::strcmp(kind, "council_position") == 0) {
            if (std::strcmp(wire.field, "icon") != 0 &&
                std::strcmp(wire.field, "may_request_law_change") != 0 &&
                std::strcmp(wire.field, "potential") != 0 &&
                std::strcmp(wire.field, "war_target") != 0 &&
                std::strcmp(wire.field, "selection") != 0 &&
                std::strcmp(wire.field, "default_selection") != 0 &&
                std::strcmp(wire.field, "voting_patterns") != 0) {
                Log(2, "ck2se: content: mod '%s' kind 'council_position' declaration '%s' refused: "
                       "field '%s' is not carried; the keyed voting-pattern override map at +0x1a0 "
                       "is not carried in this build",
                    modId, name, wire.field);
                return 0;
            }
        }
        if (std::strcmp(kind, "government") == 0) {
            if (std::strcmp(wire.field, "color") == 0) {
                Log(2, "ck2se: content: mod '%s' kind 'government' declaration '%s' refused: field "
                       "'color' is a 0x28 sub-object whose key handler is not decompiled - refused "
                       "rather than guessed",
                    modId, name);
                return 0;
            }
            if (std::strcmp(wire.field, "offmap_power") == 0) {
                Log(2, "ck2se: content: mod '%s' kind 'government' declaration '%s' refused: field "
                       "'offmap_power' is an interned token at +0x1968 whose name-to-token writer and "
                       "prefill read are not carried first cut - refused",
                    modId, name);
                return 0;
            }
            if (std::strcmp(wire.field, "group") == 0) {
                Log(2, "ck2se: content: mod '%s' kind 'government' declaration '%s' refused: field "
                       "'group' would link the government into a law_group through FUN_14046B770 - "
                       "refused",
                    modId, name);
                return 0;
            }
        }
        if (std::strcmp(kind, "retinue_subunit") == 0) {
            if ((std::strcmp(wire.field, "first_type") == 0 ||
                 std::strcmp(wire.field, "second_type") == 0) &&
                (wire.integer < 0 || wire.integer > 6)) {
                Log(2, "ck2se: content: mod '%s' kind 'retinue_subunit' declaration '%s' refused: "
                       "field '%s' value %lld is outside the unit-type enum 0..6",
                    modId, name, wire.field, static_cast<long long>(wire.integer));
                return 0;
            }
        }
        if (std::strcmp(kind, "wonder") == 0) {
            if (std::strcmp(wire.field, "stage") == 0) {
                Log(2, "ck2se: content: mod '%s' kind 'wonder' declaration '%s' refused: field "
                       "'stage' is a nested 0x7d0 sub-object collection whose key handler "
                       "0x140BF75A0 has no decompiled body - refused first cut",
                    modId, name);
                return 0;
            }
            if (std::strcmp(wire.field, "background_overrides") == 0) {
                Log(2, "ck2se: content: mod '%s' kind 'wonder' declaration '%s' refused: field "
                       "'background_overrides' is a custom 0x40 map at +0x220 - refused first cut",
                    modId, name);
                return 0;
            }
        }
        if (std::strcmp(kind, "offmap_power") == 0) {
            for (const char* refused : {"holder_succession", "buttons", "icon_triggers",
                                        "monthly_currency_gain", "temple_names", "coa_religion"}) {
                if (std::strcmp(wire.field, refused) != 0) continue;
                Log(2, "ck2se: content: mod '%s' kind 'offmap_power' declaration '%s' refused: "
                       "field '%s' is a nested sub-object/pointer not carried first cut",
                    modId, name, refused);
                return 0;
            }
        }
        if (std::strcmp(kind, "trade_route") == 0 && std::strcmp(wire.field, "path") == 0) {
            Log(2, "ck2se: content: mod '%s' kind 'trade_route' declaration '%s' refused: field "
                   "'path' is a vector of 0x30-byte int-vector blocks - not carried first cut",
                modId, name);
            return 0;
        }
        if (std::strcmp(kind, "law") == 0 &&
            (std::strcmp(wire.field, "default_selection") == 0 ||
             std::strcmp(wire.field, "ai_will_revoke") == 0 ||
             std::strcmp(wire.field, "ai_vassal_will_do") == 0 ||
             std::strcmp(wire.field, "command_modifier") == 0)) {
            Log(2, "law '%s' (mod '%s') refused: field '%s' is %s", name, modId, wire.field,
                std::strcmp(wire.field, "default_selection") == 0
                    ? "a weighted block; set the Law.DefaultSelection member or use SetLawClause, "
                      "not a scalar field"
                    : std::strcmp(wire.field, "command_modifier") == 0
                          ? "out of scope (no writer)"
                          : "accepted and discarded by the engine's parser");
            return 0;
        }
        if (const ModifierSlotRow* row = FindKindBlockField(kind, wire.field)) {
            AppendBlockValue(declaration, kind, modId, name, *row, wire);
            continue;
        }
        {
            const ModifierSlotRow* namedRow = nullptr;
            std::uint32_t namedOffset = 0;
            if (FindNamedModifierBlockField(kind, wire.field, namedRow, namedOffset)) {
                AppendBlockValue(declaration, kind, modId, name, *namedRow, wire, namedOffset,
                                 true);
                continue;
            }
        }
        if (ModifierKeyWithoutSlot(kind, wire.field)) {
            ReportUnplacedModifierKey(kind, modId, name, wire.field);
            continue;
        }
        PendingContentField field;
        field.field = wire.field;
        field.type = wire.type;
        field.integer = wire.integer;
        if (wire.text != nullptr)
            field.text = wire.text;
        for (std::uint32_t item = 0; item < wire.itemCount; ++item) {
            if (wire.items != nullptr && wire.items[item] != nullptr)
                field.items.emplace_back(wire.items[item]);
        }
        declaration.fields.push_back(std::move(field));
    }
    if (std::strcmp(kind, "offmap_power") == 0) {
        const ck2net::Ck2NetKindDesc* descriptor = ContentKindDesc("offmap_power");
        void* registry = descriptor != nullptr ? ContentResolveRegistry(*descriptor) : nullptr;
        void* existing = descriptor != nullptr && registry != nullptr
                             ? ContentFindName(*descriptor, registry, name)
                             : nullptr;
        if (existing == nullptr) {
            Log(2, "ck2se: content: mod '%s' kind 'offmap_power' declaration '%s' refused: a new "
                   "offmap power cannot be created - the engine has no post-startup registration "
                   "for a new power (no token object; its empty temple_names vector at +0x468 "
                   "crashes on load); only shipped offmap powers can be modified",
                modId, name);
            return 0;
        }
    }
    if (std::strcmp(kind, "retinue_subunit") == 0) {
        bool prestige = false;
        bool piety = false;
        for (const PendingContentField& field : declaration.fields) {
            if (field.integer == 0) continue;
            if (field.field == "costs_prestige") prestige = true;
            if (field.field == "costs_piety") piety = true;
        }
        if (prestige && piety) {
            Log(2, "ck2se: content: mod '%s' kind 'retinue_subunit' declaration '%s' refused: "
                   "fields 'costs_prestige' and 'costs_piety' share the +0x4d8 cost enum - write "
                   "one flag only",
                modId, name);
            return 0;
        }
    }

    g_pendingContent.push_back(std::move(declaration));
    if (canonicalKind != nullptr) NoteContentRecorded(modId, canonicalKind, name);
    return 1;
}

void* ContentResolveId(std::uint32_t id) {
    return g_addressLibrary != nullptr
               ? reinterpret_cast<void*>(g_addressLibrary->LookupByID(id))
               : nullptr;
}


// The descriptor's rva is an offset into the game image, and the host process is the game. In any
// other host the sum is a wild pointer, so the rva is bounded by the main module's own
// SizeOfImage first: a rva past it cannot name anything this process maps. The guard is the PE
// header every module carries, read behind SEH because a truncated or foreign module must refuse
// rather than fault.
void* ContentResolveRva(std::uint32_t rva) {
#if defined(CK2NET_TEST_SEAMS)
    // The harness cannot resolve an image rva (it is not the game), so one named rva can be
    // pointed at a stand-in before the registry override takes every other one.
    if (rva == g_contentRvaOverrideRva && g_contentRvaOverrideValue != nullptr)
        return g_contentRvaOverrideValue;
    if (g_contentRegistryOverride != nullptr) return g_contentRegistryOverride;
#endif
    HMODULE main = GetModuleHandleW(nullptr);
    if (main == nullptr) return nullptr;
    auto* base = reinterpret_cast<unsigned char*>(main);
    __try {
        auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
        if (dos->e_magic != IMAGE_DOS_SIGNATURE) return nullptr;
        auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
        if (nt->Signature != IMAGE_NT_SIGNATURE) return nullptr;
        if (rva >= nt->OptionalHeader.SizeOfImage) return nullptr;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
    return base + rva;
}

// A law clause queued by a Law declaration must not install when that declaration was refused.
// An explicit net.DefinitionClause install has no matching pending Law declaration and always
// passes; a declaration that never reached an applier pass is not treated as accepted.
bool ContentDeclarationAccepted(const char* kind, const char* modId, const char* name) {
    if (kind == nullptr || modId == nullptr || name == nullptr) return false;
    bool declared = false;
    for (const PendingContentDeclaration& pending : g_pendingContent) {
        if (pending.kind == kind && pending.modId == modId && pending.name == name) {
            declared = true;
            break;
        }
    }
    if (!declared) return true;
    for (const ContentAppendKindState& state : g_contentAppendStates) {
        if (std::strcmp(state.kind, kind) != 0) continue;
        return state.state == static_cast<int>(ck2net::content::KindState::Appended) ||
               state.state == static_cast<int>(ck2net::content::KindState::Partial);
    }
    return false;
}

bool ContentLawDeclarationAccepted(const char* modId, const char* name) {
    return ContentDeclarationAccepted("law", modId, name);
}

void* ContentResolveRegistry(const ck2net::Ck2NetKindDesc& kind) {
    void* root = ContentResolveRva(kind.registry.rva);
    if (root == nullptr) return nullptr;
    if (kind.registry.indirect != 0) {
        root = *static_cast<void**>(root);
        if (root == nullptr) return nullptr;
    }
    return static_cast<unsigned char*>(root) + kind.registry.add;
}

void* ContentAllocate(std::uint32_t size) {
    auto allocate = reinterpret_cast<void*(__cdecl*)(std::size_t)>(
        ContentResolveId(kIdContentOperatorNew));
    return allocate != nullptr ? allocate(size) : nullptr;
}

void ContentDeallocate(void*) {}

void ContentConstruct(const ck2net::Ck2NetKindDesc& kind, void* object, const char* name,
                      std::uint32_t ordinal, const std::int64_t* values,
                      std::uint32_t valueCount) {
    auto assign = reinterpret_cast<void(__cdecl*)(void*, const char*, std::size_t)>(
        ContentResolveId(kIdContentStringAssign));
    if (assign == nullptr)
        return;
    // council_voting has no ctor function: the loader builds the 0x60 object inline
    // (0x140409450#L252-L311): vtable 0x1410292D0, class 0x18E at +0x08, name string at +0x10,
    // icon 1 at +0x30, pattern_type 3 at +0x34, empty trigger vector +0x38..+0x48, null +0x50.
    if (std::strcmp(kind.kind, "council_voting") == 0) {
        std::memset(object, 0, kind.size);
        auto* bytes = static_cast<unsigned char*>(object);
        void* vtable = ContentResolveRva(0x10292d0u);
        if (vtable != nullptr) std::memcpy(bytes, &vtable, sizeof(vtable));
        const std::uint32_t classWord = 0x18eu;
        std::memcpy(bytes + 0x08, &classWord, sizeof(classWord));
        *reinterpret_cast<std::size_t*>(bytes + 0x10 + 0x18) = 15;
        assign(bytes + 0x10, name, std::strlen(name));
        const std::int32_t icon = 1;
        const std::int32_t patternType = 3;
        std::memcpy(bytes + 0x30, &icon, sizeof(icon));
        std::memcpy(bytes + 0x34, &patternType, sizeof(patternType));
        return;
    }
    alignas(16) unsigned char text[0x20] = {};
// A zeroed string says capacity 0, which makes assign reallocate; 15 keeps a short name inline.
    *reinterpret_cast<std::size_t*>(text + 0x18) = 15;
    assign(text, name, std::strlen(name));

    // religion_feature_group: the 0x48 group is built inline exactly as FUN_140992B70(DB, token)
    // builds it (vtable 0x1410880A0, class 0x18E at +0x08, interned block-name token at +0x10,
    // zero child and buttons vectors); the generic vector insert pushes it into DB+0x40.
    if (std::strcmp(kind.kind, "religion_feature_group") == 0) {
        std::memset(object, 0, kind.size);
        auto* bytes = static_cast<unsigned char*>(object);
        void* vtable = ContentResolveRva(0x10880a0u);
        if (vtable != nullptr) std::memcpy(bytes, &vtable, sizeof(vtable));
        const std::uint32_t classWord = 0x18eu;
        std::memcpy(bytes + 0x08, &classWord, sizeof(classWord));
        auto intern = reinterpret_cast<std::uint32_t(__cdecl*)(void*)>(
            ContentResolveId(kIdTokenId));
        if (intern != nullptr) {
            const std::uint32_t token = intern(text);
            std::memcpy(bytes + 0x10, &token, sizeof(token));
        }
        return;
    }
    void* ctor = ContentResolveId(kind.ctor);
    if (ctor == nullptr)
        return;

    // religion_feature (child): FUN_1409C4570(obj, token) builds the 0x1e8 child with the
    // picture string at +0x18, trigger +0x38, potential +0x98, effect +0xF8, the int-factor
    // weighted block at +0x158 (factor +0x1E0 default 1) and the flag +0x1E0 default 1.
    if (std::strcmp(kind.kind, "religion_feature") == 0) {
        auto intern = reinterpret_cast<std::uint32_t(__cdecl*)(void*)>(
            ContentResolveId(kIdTokenId));
        if (intern == nullptr) return;
        const std::uint32_t token = intern(text);
        auto childCtor = reinterpret_cast<void*(__cdecl*)(void*, std::uint32_t)>(ctor);
        childCtor(object, token);
        return;
    }

    // government: FUN_1407AE330(obj, name, feudal, republic, theocracy, tribal, nomadic) takes
    // the five section booleans the generic ctor call cannot pass (0x1407AE330#L13-L161). The
    // object is zeroed first so the ctor's +0x1971 partial-byte default is deterministic (Q2).
    if (std::strcmp(kind.kind, "government") == 0) {
        std::memset(object, 0, kind.size);
        bool feudal = false, republic = false, theocracy = false, tribal = false, nomadic = false;
        std::uint32_t valueIndex = 0;
        for (std::uint32_t index = 0; index < kind.fieldCount; ++index) {
            const ck2net::Ck2NetFieldDesc& field = kind.fields[index];
            if ((field.access & ck2net::kCtorArg) == 0) continue;
            const bool on = valueIndex < valueCount && values[valueIndex] != 0;
            ++valueIndex;
            if (std::strcmp(field.script, "feudal") == 0) feudal = on;
            else if (std::strcmp(field.script, "republic") == 0) republic = on;
            else if (std::strcmp(field.script, "theocracy") == 0) theocracy = on;
            else if (std::strcmp(field.script, "tribal") == 0) tribal = on;
            else if (std::strcmp(field.script, "nomadic") == 0) nomadic = on;
        }
        if (!feudal && !republic && !theocracy && !tribal && !nomadic) feudal = true;
        auto govCtor = reinterpret_cast<void(__cdecl*)(void*, void*, unsigned char, unsigned char,
                                                       unsigned char, unsigned char,
                                                       unsigned char)>(ctor);
        govCtor(object, text, feudal ? 1u : 0u, republic ? 1u : 0u, theocracy ? 1u : 0u,
                tribal ? 1u : 0u, nomadic ? 1u : 0u);
        // The loader links the default law group right after the ctor (0x14046BE80#L692).
        auto attach = reinterpret_cast<void(__cdecl*)(void*, void*)>(
            ContentResolveId(kIdLawAttachDefaultGroup));
        void* cell = ContentResolveRva(kLawDefaultGroupCellRva);
        void* group = cell != nullptr ? *static_cast<void**>(cell) : nullptr;
        if (attach != nullptr && group != nullptr) attach(object, group);
        WriteDefinitionModifierBlock(kind, object, name);
        return;
    }

    // The law ctor (FUN_140464340, 8838) takes the name plus 13 one-byte section flags
    // (0x140464340#L104-L116). The manifest's one ctor value is the section selector:
    // 0 laws -> +0x910=1, 1 succession_laws -> +0x911=1, 2 gender_laws -> +0x912=1,
    // 3 de_jure_laws -> +0x913=1 (0x14046BE80#L559-L581).
    if (std::strcmp(kind.kind, "law") == 0) {
        const std::uint32_t section = valueCount > 0 ? static_cast<std::uint32_t>(values[0]) : 0u;
        auto lawCtor = reinterpret_cast<void(__cdecl*)(
            void*, void*, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t,
            std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t,
            std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t)>(ctor);
        lawCtor(object, text, 1u, section == 1 ? 1u : 0u, section == 2 ? 1u : 0u,
                section == 3 ? 1u : 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u);
        WriteDefinitionModifierBlock(kind, object, name);
        return;
    }

    // culture ($group,$name): the ctor is (object, parent group, name string). The parent group
    // pointer is written by ContentLinkParentCulture after the construct; the ctor only stores it.
    if (std::strcmp(kind.kind, "culture") == 0) {
        reinterpret_cast<void(__cdecl*)(void*, void*, void*)>(ctor)(object, nullptr, text);
        auto nameBlock = reinterpret_cast<void(__cdecl*)(void*, const char*)>(
            ContentResolveId(kIdCultureBlockName));
        if (nameBlock != nullptr)
            nameBlock(static_cast<unsigned char*>(object) + 0x400, name);
        WriteDefinitionModifierBlock(kind, object, name);
        return;
    }

    // religion ($group,$name): the 0x1a50 source object. The group link and FUN_140991270 clone
    // run after the fields are written; the clone is what the DB and finders answer.
    if (std::strcmp(kind.kind, "religion") == 0) {
        reinterpret_cast<void(__cdecl*)(void*, void*, void*)>(ctor)(object, nullptr, text);
        WriteDefinitionModifierBlock(kind, object, name);
        return;
    }

    // wonder/wonder_upgrade: the ctor is (object, ordinal, std::string* name), reversed from
    // the generic (object, name, ordinal) contract (0x140BF7C20#L5-L18, 0x140C0AA60#L5-L18).
    if (kind.ctorArgs != nullptr && std::strcmp(kind.ctorArgs, "$ordinal,$name") == 0) {
        auto ordinalCtor = reinterpret_cast<void(__cdecl*)(void*, std::uint32_t, void*)>(ctor);
        ordinalCtor(object, ordinal, text);
        WriteDefinitionModifierBlock(kind, object, name);
        return;
    }

    // offmap_policy/offmap_status: the generic (name, ordinal) ctor call matches, but the loader
    // tail zeroes the flags vector at +0x420, sets frame +0x438 = 1 and patches the object vtable
    // to 0x14101FA98 (0x14038DE10#L213-L219, 0x14038E480#L213-L219).
    if (std::strcmp(kind.kind, "offmap_policy") == 0 ||
        std::strcmp(kind.kind, "offmap_status") == 0) {
        reinterpret_cast<void(__cdecl*)(void*, void*, std::uint32_t)>(ctor)(object, text, ordinal);
        auto* bytes = static_cast<unsigned char*>(object);
        std::memset(bytes + 0x420, 0, 0x18);
        const std::uint32_t frame = 1;
        std::memcpy(bytes + 0x438, &frame, sizeof(frame));
        if (void* vtable = ContentResolveRva(0x101fa98u))
            std::memcpy(bytes, &vtable, sizeof(vtable));
        WriteDefinitionModifierBlock(kind, object, name);
        return;
    }

    // artifact: the named block ctor FUN_1408700E0 builds the shared 0x420 block (name +0x368,
    // desc +0x398, is_visible clause +0x3b8, int -1 +0x418); the artifact defaults follow
    // (0x140177430#L5-L22): vtable 0x141004F60, active/allowed_gift pointers zero, quality 0,
    // flags vector zero, indestructible 0, stacking 1, history 1, picture empty, slot token none.
    if (std::strcmp(kind.kind, "artifact") == 0) {
        reinterpret_cast<void(__cdecl*)(void*, void*, std::uint32_t)>(ctor)(object, text, ordinal);
        auto* bytes = static_cast<unsigned char*>(object);
        if (void* vtable = ContentResolveRva(0x1004f60u))
            std::memcpy(bytes, &vtable, sizeof(vtable));
        std::memset(bytes + 0x420, 0, 0x10);
        const std::uint32_t quality = 0;
        std::memcpy(bytes + 0x430, &quality, sizeof(quality));
        std::memset(bytes + 0x438, 0, 0x18);
        bytes[0x450] = 0;
        bytes[0x451] = 1;
        bytes[0x452] = 1;
        std::memset(bytes + 0x458, 0, 0x10);
        const std::uint64_t length = 0, capacity = 15;
        std::memcpy(bytes + 0x468, &length, sizeof(length));
        std::memcpy(bytes + 0x470, &capacity, sizeof(capacity));
        const std::uint32_t slot = 0x18eu;
        std::memcpy(bytes + 0x478, &slot, sizeof(slot));
        WriteDefinitionModifierBlock(kind, object, name);
        return;
    }

    // bloodline: the named block ctor FUN_1408700E0 builds the shared 0x420 block; the bloodline
    // defaults follow (0x1401816D0#L5-L33): vtable 0x141005678, zero flags vector, the default
    // picture string, stacking 1, allow_bastards 0, matrilineal_override 1, inheritance 0
    // (all_descendants), and the active inline trigger clause at +0x460 (CClause ctor 18599,
    // vtable 0x140FF2D40).
    if (std::strcmp(kind.kind, "bloodline") == 0) {
        reinterpret_cast<void(__cdecl*)(void*, void*, std::uint32_t)>(ctor)(object, text, ordinal);
        auto* bytes = static_cast<unsigned char*>(object);
        if (void* vtable = ContentResolveRva(0x1005678u))
            std::memcpy(bytes, &vtable, sizeof(vtable));
        std::memset(bytes + 0x420, 0, 0x18);
        std::memset(bytes + 0x438, 0, 0x10);
        const std::uint64_t length = 0, capacity = 15;
        std::memcpy(bytes + 0x448, &length, sizeof(length));
        std::memcpy(bytes + 0x450, &capacity, sizeof(capacity));
        const char* defaultPicture = "GFX_bloodlines_placeholder_symbol";
        assign(bytes + 0x438, defaultPicture, std::strlen(defaultPicture));
        bytes[0x458] = 1;
        bytes[0x459] = 0;
        bytes[0x45a] = 1;
        const std::uint32_t inheritance = 0;
        std::memcpy(bytes + 0x45c, &inheritance, sizeof(inheritance));
        if (auto* clauseCtor = reinterpret_cast<void* (__cdecl*)(void*, int)>(ContentResolveId(18599))) {
            clauseCtor(bytes + 0x460, -1);
            if (void* clauseVtable = ContentResolveRva(0xff2d40u))
                std::memcpy(bytes + 0x460, &clauseVtable, sizeof(clauseVtable));
        }
        WriteDefinitionModifierBlock(kind, object, name);
        return;
    }

    // execution_method: the ctor FUN_140354810(obj) takes no name and no ordinal, and the kind
    // has no modifier block (no kModifierBlockKinds row) - the declaration name is only the
    // module-side key and is never written into the object.
    if (std::strcmp(kind.kind, "execution_method") == 0) {
        reinterpret_cast<void(__cdecl*)(void*)>(ctor)(object);
        // The object has no name field; remember the declaration key so the clause and
        // weighted-block entries that run after the append window can reach this entry.
        if (name != nullptr && name[0] != '\0')
            g_executionMethodByName[name] = object;
        return;
    }

    // `$id`: the ctor takes the object's identity and nothing else. The identity is the token id
    // of the name (0x140C37D50), which is the word the kind's registry searches on (game_rule:
    // the binary search over +0x10 at 0x140730270#L17-L40).
    if (kind.ctorArgs != nullptr && std::strcmp(kind.ctorArgs, "$id") == 0) {
        auto intern = reinterpret_cast<std::uint32_t(__cdecl*)(void*)>(
            ContentResolveId(kIdTokenId));
        if (intern == nullptr)
            return;
        const std::uint32_t id = intern(text);
        reinterpret_cast<void(__cdecl*)(void*, std::uint32_t)>(ctor)(object, id);
        WriteDefinitionModifierBlock(kind, object, name);
        return;
    }

    switch (valueCount) {
    case 0:
        reinterpret_cast<void(__cdecl*)(void*, void*, std::uint32_t)>(ctor)(object, text,
                                                                            ordinal);
        break;
    case 1:
        reinterpret_cast<void(__cdecl*)(void*, void*, std::uint32_t, std::uint32_t)>(ctor)(
            object, text, ordinal, static_cast<std::uint32_t>(values[0]));
        break;
    case 2:
        reinterpret_cast<void(__cdecl*)(void*, void*, std::uint32_t, std::uint32_t,
                                       std::uint32_t)>(ctor)(
            object, text, ordinal, static_cast<std::uint32_t>(values[0]),
            static_cast<std::uint32_t>(values[1]));
        break;
    case 3:
        reinterpret_cast<void(__cdecl*)(void*, void*, std::uint32_t, std::uint32_t,
                                       std::uint32_t, std::uint32_t)>(ctor)(
            object, text, ordinal, static_cast<std::uint32_t>(values[0]),
            static_cast<std::uint32_t>(values[1]), static_cast<std::uint32_t>(values[2]));
        break;
    default:
        break;
    }

    WriteDefinitionModifierBlock(kind, object, name);
}

void ContentPrepare(const ck2net::Ck2NetKindDesc& kind, void* object) {
    auto prepare = reinterpret_cast<void(__cdecl*)(void*)>(ContentResolveId(kind.prepare));
    if (prepare != nullptr)
        prepare(object);
}

void ContentInsertHash(const ck2net::Ck2NetKindDesc& kind, void* registry, void* object) {
    // objective: the generic hash header is pair 0 only; ContentAfterInsertObjective picks the
    // category pair from the name prefix and inserts into that pair's hash.
    if (std::strcmp(kind.kind, "objective") == 0) return;
    // religion_feature child: the parent link pushes it into group+0x18; there is no name hash.
    if (std::strcmp(kind.kind, "religion_feature") == 0) return;
    if (kind.insert.kind == ck2net::Ck2NetInsert::TokenHashVector) {
        // The loader's bespoke token-keyed insert (0x140A2DEC0#L243-L251): prepend a 0x10-byte
        // {object, next} node into buckets[id % bucketCount] and increment count, where the id
        // is the u32 token id at object + kind.idField. The vector push is ContentInsertVector.
        if (registry == nullptr || object == nullptr) return;
        auto* bytes = static_cast<unsigned char*>(registry);
        const std::size_t width = kind.idWidth != 0 ? kind.idWidth : sizeof(std::uint32_t);
        std::uint32_t id = 0;
        std::memcpy(&id, static_cast<const unsigned char*>(object) + kind.idField, width);
        // kinds.csv: count is the hash count, bucket the bucket-count word, buckets the pointer
        // to the bucket array. The generated desc stores the same offsets as the loader layout.
        std::uint32_t bucketWord = 0;
        std::memcpy(&bucketWord, bytes + kind.registry.bucket, sizeof(bucketWord));
        void** buckets = nullptr;
        std::memcpy(&buckets, bytes + kind.registry.buckets, sizeof(buckets));
        if (bucketWord == 0 || buckets == nullptr) {
            Log(2, "succession_voting insert: the registry bucket table is empty - object not inserted");
            return;
        }
        auto* node = static_cast<void**>(ContentAllocate(2 * sizeof(void*)));
        if (node == nullptr) {
            Log(2, "succession_voting insert: no memory for the 0x10-byte bucket node");
            return;
        }
        void** bucket = &buckets[id % bucketWord];
        node[0] = object;
        node[1] = *bucket;
        *bucket = node;
        std::uint32_t count = 0;
        std::memcpy(&count, bytes + kind.registry.count, sizeof(count));
        ++count;
        std::memcpy(bytes + kind.registry.count, &count, sizeof(count));
        return;
    }
    // religion: FUN_140991270 assigns the ordinal, allocates the 0x1aa0 clone, copies the source
    // into it and inserts the clone into the hash, the DB+0x28 vector and the DB+0x58 order list.
    if (std::strcmp(kind.kind, "religion") == 0) {
        auto registerReligion = reinterpret_cast<void(__cdecl*)(void*, void*)>(
            ContentResolveId(kind.insert.helper));
        if (registerReligion != nullptr && registry != nullptr && object != nullptr)
            registerReligion(registry, object);
        return;
    }
    auto insert = reinterpret_cast<void(__cdecl*)(void*, void*)>(
        ContentResolveId(kind.insert.helper));
    // The insert takes the hash header, which is registry.count bytes into the registry object: 0
    // for the managers whose hash starts the object (opinion_modifier), 0x28 for the nickname DB,
    // whose vector comes first (0x140876A10#L381-L388 inserts on DAT_141667350 + 0x28).
    if (insert != nullptr)
        insert(static_cast<unsigned char*>(registry) + kind.registry.count, object);
}

void ContentInsertVector(const ck2net::Ck2NetKindDesc& kind, void* registry, void* object) {
    // A culture is nested in its group list and the DB name hash; the DB +0x10 vector holds the
    // groups, so the generic vector push would file the culture as a group.
    if (std::strcmp(kind.kind, "culture") == 0) return;
    // A religion's clone already sits in DB+0x28 through FUN_140991270; the generic push would
    // file the 0x1a50 source beside it and the source is not what finders answer.
    if (std::strcmp(kind.kind, "religion") == 0) return;
    // objective: the generic push would file every objective into the Ambition pair; the hand
    // fan-out picks the pair from the name prefix.
    if (std::strcmp(kind.kind, "objective") == 0) return;
    // religion_feature child: ContentLinkParent pushes it into its group's +0x18 child vector.
    if (std::strcmp(kind.kind, "religion_feature") == 0) return;
    if (kind.insert.kind == ck2net::Ck2NetInsert::Value) {
        // Shape E: the vector holds the record itself, so the append copies `size` bytes into
        // `end` after growing, and the same identity id goes into the parallel u32 vector the
        // loader keeps beside it (0x14072FB30#L276-L328). The allocated record is then dead: the
        // vector owns its bytes and nothing destroys the source.
        struct VectorHeader {
            unsigned char* begin;
            unsigned char* end;
            unsigned char* cap;
        };
        auto grow = reinterpret_cast<void(__cdecl*)(void*)>(
            ContentResolveId(kind.insert.push));
        auto* header = reinterpret_cast<VectorHeader*>(
            static_cast<unsigned char*>(registry) + kind.registry.begin);
        if (header->end == header->cap) {
            if (grow == nullptr)
                return;
            grow(header);
            if (header->end == header->cap)
                return;
        }
        std::memcpy(header->end, object, kind.size);
        header->end += kind.size;

        if (kind.idVector != 0) {
            auto growIds = reinterpret_cast<void(__cdecl*)(void*, std::size_t)>(
                ContentResolveId(kIdContentIdentityGrow));
            auto* ids = reinterpret_cast<VectorHeader*>(
                static_cast<unsigned char*>(registry) + kind.idVector);
            if (ids->end == ids->cap) {
                if (growIds == nullptr)
                    return;
                // FUN_1400EB840 takes the new element count; one more is the loader's floor.
                const std::size_t used = static_cast<std::size_t>(ids->end - ids->begin) /
                                         sizeof(std::uint32_t);
                growIds(ids, used + 1);
                if (ids->end == ids->cap)
                    return;
            }
            std::uint32_t id = 0;
            std::memcpy(&id, static_cast<unsigned char*>(object) + kind.idField,
                        kind.idWidth != 0 ? kind.idWidth : sizeof(id));
            std::memcpy(ids->end, &id, sizeof(id));
            ids->end += sizeof(id);
        }
        return;
    }

    auto push = reinterpret_cast<void(__cdecl*)(void*, void*)>(
        ContentResolveId(kind.insert.push));
    if (push == nullptr)
        return;
    void* element = object;
    push(static_cast<unsigned char*>(registry) + kind.registry.begin, &element);
}

// religion: the source 0x1a50 object is built and written, FUN_140991270 clones it into the
// DB-visible 0x1aa0 object; the clone is what the finders and consumers read. Remember the pair
// so the kind's object finaliser (FUN_14099EB30) and the link pass (FUN_14099D5C0) run on the
// clone.
std::unordered_map<void*, void*> g_religionClones;

void ContentAfterInsertReligion(const ck2net::Ck2NetKindDesc& kind, void* registry, void* object,
                                bool existing) {
    if (registry == nullptr || object == nullptr || existing) return;
    const std::string name = ReadContentObjectString(object, kind.nameOffset);
    if (name.empty()) return;
    void* clone = ContentFindName(kind, registry, name.c_str());
    if (clone == nullptr || clone == object) return;
    g_religionClones[object] = clone;
}

bool ContentFinalise(const ck2net::Ck2NetKindDesc& kind, void* object) {
    if (std::strcmp(kind.kind, "religion") == 0) {
        void* clone = object;
        auto found = g_religionClones.find(object);
        if (found != g_religionClones.end() && found->second != nullptr) clone = found->second;
        auto linker = reinterpret_cast<void(__cdecl*)(void*)>(ContentResolveId(kIdReligionLinker));
        auto finalise = reinterpret_cast<void(__cdecl*)(void*)>(ContentResolveId(kind.finaliser));
        if (linker == nullptr || finalise == nullptr) return false;
        bool okay = true;
        __try {
            linker(clone);
            finalise(clone);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            okay = false;
        }
        g_religionClones.erase(object);
        return okay;
    }
    auto finalise = reinterpret_cast<void(__cdecl*)(void*)>(ContentResolveId(kind.finaliser));
    if (finalise == nullptr)
        return false;
    __try {
        finalise(object);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}

bool ContentFinaliseCollection(const ck2net::Ck2NetKindDesc& kind, void* registry) {
    auto finalise = reinterpret_cast<void(__cdecl*)(void*)>(ContentResolveId(kind.finaliser));
    if (finalise == nullptr)
        return false;
    __try {
        finalise(registry);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}

bool ContentWriteString(const ck2net::Ck2NetKindDesc& kind, void* object,
                        const ck2net::Ck2NetFieldDesc& field,
                        const ck2net::content::DeclaredField& value, char* error,
                        std::size_t capacity) {
    auto assign = reinterpret_cast<void(__cdecl*)(void*, const char*, std::size_t)>(
        ContentResolveId(kIdContentStringAssign));
    if (assign == nullptr) {
        std::snprintf(error, capacity, "std::string::assign unresolved");
        return false;
    }
    if (field.offset + 0x20 > kind.size) {
        std::snprintf(error, capacity, "string field exceeds the object");
        return false;
    }
    if (value.text == nullptr) {
        std::snprintf(error, capacity, "string field has no value");
        return false;
    }
    assign(static_cast<unsigned char*>(object) + field.offset, value.text,
           std::strlen(value.text));
    return true;
}

bool ContentWriteStringList(const ck2net::Ck2NetKindDesc& kind, void* object,
                            const ck2net::Ck2NetFieldDesc& field,
                            const ck2net::content::DeclaredField& value, bool existing,
                            char* error, std::size_t capacity) {
    auto assign = reinterpret_cast<void(__cdecl*)(void*, const char*, std::size_t)>(
        ContentResolveId(kIdContentStringAssign));
    auto grow = reinterpret_cast<void(__cdecl*)(void*, std::size_t)>(
        ContentResolveId(kIdContentGrowStringList));
    if (assign == nullptr || grow == nullptr) {
        std::snprintf(error, capacity, "the string-list adapter is not resolved");
        return false;
    }
    if (field.offset + 0x18 > kind.size) {
        std::snprintf(error, capacity, "string-list field exceeds the object");
        return false;
    }

    struct VectorHeader {
        unsigned char* begin;
        unsigned char* end;
        unsigned char* cap;
    };
    auto* header = reinterpret_cast<VectorHeader*>(
        static_cast<unsigned char*>(object) + field.offset);

    // On an existing object a declaration's list replaces the stored list: update the elements
    // that stay in place through the engine's own assign (never memset a live std::string), then
    // append the remainder or destroy the trailing elements the shorter list drops.
    std::uint32_t existingCount = 0;
    if (existing && header->begin != nullptr && header->end != nullptr &&
        header->end >= header->begin)
        existingCount = static_cast<std::uint32_t>((header->end - header->begin) / 0x20);

    // Resolve the destructor before touching the live vector: a shrink with no destructor must
    // refuse without partially rewriting the kept elements.
    void(__cdecl* destroy)(void*) = nullptr;
    if (value.itemCount < existingCount) {
        destroy = reinterpret_cast<void(__cdecl*)(void*)>(
            ContentResolveId(kIdContentStringDestroy));
        if (destroy == nullptr) {
            std::snprintf(error, capacity, "the engine string destructor is not resolved");
            return false;
        }
    }

    const std::uint32_t keep = existingCount < value.itemCount ? existingCount : value.itemCount;
    for (std::uint32_t index = 0; index < keep; ++index) {
        const char* item = value.items != nullptr ? value.items[index] : "";
        assign(header->begin + static_cast<std::size_t>(index) * 0x20, item,
               std::strlen(item));
    }
    if (value.itemCount < existingCount) {
        for (std::uint32_t index = value.itemCount; index < existingCount; ++index) {
            unsigned char* slot = header->begin + static_cast<std::size_t>(index) * 0x20;
            destroy(slot);
            std::memset(slot, 0, 0x20);
        }
        header->end = header->begin + static_cast<std::size_t>(value.itemCount) * 0x20;
    }
    for (std::uint32_t index = existingCount; index < value.itemCount; ++index) {
        if (header->end == header->cap)
            grow(header, 1);
        if (header->end == nullptr) {
            std::snprintf(error, capacity, "the string-list vector has no end");
            return false;
        }
        unsigned char* slot = header->end;
        std::memset(slot, 0, 0x20);
        *reinterpret_cast<std::size_t*>(slot + 0x18) = 15;
        const char* item = value.items != nullptr ? value.items[index] : "";
        assign(slot, item, std::strlen(item));
        header->end += 0x20;
    }
    return true;
}

// A game rule's options are 0x60-byte records inline in the rule's vector: the class word at +0,
// 0x18e at +0x08 (the rule key handler's template, 0x140730910#L97-L109), the option's own name
// id at +0x10, its text key at +0x18 and its desc key at +0x38 (0x140730D30#L33-L70), then
// achievements at +0x58 and alt_start_achievements at +0x59 (0x1407310F0#L21-L26).
constexpr std::size_t kContentOptionSize = 0x60;
constexpr std::size_t kContentOptionIdOffset = 0x10;
constexpr std::size_t kContentOptionTextOffset = 0x18;
constexpr std::size_t kContentOptionDescOffset = 0x38;
constexpr std::uint32_t kContentOptionStamp = 0x18e;

bool ContentWriteOptionList(const ck2net::Ck2NetKindDesc& kind, void* object,
                            const ck2net::Ck2NetFieldDesc& field,
                            const ck2net::content::DeclaredField& value, char* error,
                            std::size_t capacity) {
    if (value.items == nullptr || value.itemCount == 0) {
        std::snprintf(error, capacity, "a rule needs at least one option");
        return false;
    }
    if (value.itemCount % 3 != 0) {
        std::snprintf(error, capacity, "options arrive three strings at a time: name, text, desc");
        return false;
    }
    if (field.offset + 0x18 > kind.size) {
        std::snprintf(error, capacity, "the option list exceeds the object");
        return false;
    }
    auto assign = reinterpret_cast<void(__cdecl*)(void*, const char*, std::size_t)>(
        ContentResolveId(kIdContentStringAssign));
    auto intern = reinterpret_cast<std::uint32_t(__cdecl*)(void*)>(
        ContentResolveId(kIdTokenId));
    auto grow = reinterpret_cast<void(__cdecl*)(void*)>(
        ContentResolveId(kIdGameRuleOptionGrow));
    void* classWord = ContentResolveRva(static_cast<std::uint32_t>(kIdGameRuleOptionVtableRva));
    if (assign == nullptr || intern == nullptr || grow == nullptr || classWord == nullptr) {
        std::snprintf(error, capacity, "the option seam did not resolve");
        return false;
    }

    struct VectorHeader {
        unsigned char* begin;
        unsigned char* end;
        unsigned char* cap;
    };
    auto* header = reinterpret_cast<VectorHeader*>(static_cast<unsigned char*>(object) +
                                                   field.offset);
    for (std::uint32_t index = 0; index < value.itemCount; index += 3) {
        const char* name = value.items[index] != nullptr ? value.items[index] : "";
        const char* text = value.items[index + 1] != nullptr ? value.items[index + 1] : "";
        const char* desc = value.items[index + 2] != nullptr ? value.items[index + 2] : "";

        alignas(16) unsigned char key[0x20] = {};
        *reinterpret_cast<std::size_t*>(key + 0x18) = 15;
        assign(key, name, std::strlen(name));
        const std::uint32_t id = intern(key);
        // The option's identity is the token id of its name, so a repeat is the same word twice.
        for (unsigned char* cursor = header->begin; cursor != nullptr && cursor < header->end;
             cursor += kContentOptionSize) {
            std::uint32_t settled = 0;
            std::memcpy(&settled, cursor + kContentOptionIdOffset, sizeof(settled));
            if (settled == id) {
                std::snprintf(error, capacity, "option '%s' is declared twice", name);
                return false;
            }
        }

        if (header->end == header->cap) {
            grow(header);
            if (header->end == header->cap) {
                std::snprintf(error, capacity, "the option vector did not grow");
                return false;
            }
        }
        unsigned char* slot = header->end;
        std::memset(slot, 0, kContentOptionSize);
        std::memcpy(slot, &classWord, sizeof(classWord));
        std::memcpy(slot + 0x08, &kContentOptionStamp, sizeof(kContentOptionStamp));
        std::memcpy(slot + kContentOptionIdOffset, &id, sizeof(id));
        *reinterpret_cast<std::size_t*>(slot + kContentOptionTextOffset + 0x18) = 15;
        assign(slot + kContentOptionTextOffset, text, std::strlen(text));
        *reinterpret_cast<std::size_t*>(slot + kContentOptionDescOffset + 0x18) = 15;
        assign(slot + kContentOptionDescOffset, desc, std::strlen(desc));
        slot[0x58] = 1;
        slot[0x59] = 1;
        header->end = slot + kContentOptionSize;
    }
    return true;
}

// The job-title action list: the parser's 0x38-byte node linked list at +0x368/+0x370 with count
// at +0x378 (0x140A79470#L33-L88). Each node carries the name std::string at +0, prev +0x20,
// next +0x28 and a byte +0x30; the finaliser consumes and frees the list after the append.
bool ContentWriteActionList(const ck2net::Ck2NetKindDesc& kind, void* object,
                            const ck2net::Ck2NetFieldDesc& field,
                            const ck2net::content::DeclaredField& value, char* error,
                            std::size_t capacity) {
    auto assign = reinterpret_cast<void(__cdecl*)(void*, const char*, std::size_t)>(
        ContentResolveId(kIdContentStringAssign));
    if (assign == nullptr) {
        std::snprintf(error, capacity, "std::string::assign unresolved");
        return false;
    }
    if (field.offset + 0x14 > kind.size) {
        std::snprintf(error, capacity, "the action list head, tail and count exceed the object");
        return false;
    }
    auto* header = static_cast<unsigned char*>(object) + field.offset;
    void* tail = nullptr;
    std::memcpy(&tail, header + 8, sizeof(tail));
    std::int32_t count = 0;
    std::memcpy(&count, header + 0x10, sizeof(count));
    for (std::uint32_t index = 0; index < value.itemCount; ++index) {
        const char* name = value.items != nullptr && value.items[index] != nullptr
                               ? value.items[index]
                               : "";
        auto* node = static_cast<unsigned char*>(ContentAllocate(0x38));
        if (node == nullptr) {
            std::snprintf(error, capacity, "the action list node allocation failed");
            return false;
        }
        std::memset(node, 0, 0x38);
        const std::size_t nameSize = std::strlen(name);
        *reinterpret_cast<std::size_t*>(node + 0x18) = 15;
        assign(node, name, nameSize);
        if (tail != nullptr)
            std::memcpy(static_cast<unsigned char*>(tail) + 0x28, &node, sizeof(node));
        else
            std::memcpy(header, &node, sizeof(node));
        std::memcpy(node + 0x20, &tail, sizeof(tail));
        tail = node;
        std::memcpy(header + 8, &tail, sizeof(tail));
        count += 1;
        std::memcpy(header + 0x10, &count, sizeof(count));
    }
    return true;
}

bool ContentWriteField(const ck2net::Ck2NetKindDesc& kind, void* object,
                       const ck2net::Ck2NetFieldDesc& field,
                       const ck2net::content::DeclaredField& value, bool existing, char* error,
                       std::size_t capacity) {
    if (field.write == nullptr) {
        std::snprintf(error, capacity, "field has no writer");
        return false;
    }
    const std::string writer(field.write);
    if (writer == "raw") {        if (field.width == 0 || field.width > sizeof(value.integer) ||
            field.offset + field.width > kind.size) {
            std::snprintf(error, capacity, "raw field has an invalid offset or width");
            return false;
        }
        std::int64_t stored = value.integer;
        // wonder default_picture_stage stores script value + 1 (0x140BF80E0#L350-L353).
        if (std::strcmp(kind.kind, "wonder") == 0 &&
            std::strcmp(field.script, "default_picture_stage") == 0)
            stored += 1;
        std::memcpy(static_cast<unsigned char*>(object) + field.offset, &stored,
                    field.width);
        // The law parser mirrors is_high_prio (+0x91d) into +0x91e (0x140466370#L197-L204).
        if ((std::strcmp(kind.kind, "law") == 0 || std::strcmp(kind.kind, "government") == 0) &&
            std::strcmp(field.script, "is_high_prio") == 0 &&
            field.offset + 0x1 < kind.size) {
            const unsigned char highPriority = static_cast<unsigned char>(value.integer != 0);
            static_cast<unsigned char*>(object)[0x91e] = highPriority;
        }
        // The trait parser's ruler_designer_cost arm also sets +0xee4 = 1 so the finaliser skips
        // its computed cost (0x140AA4C00#L526-L530, 0x140AA7550#L384).
        if (std::strcmp(kind.kind, "trait") == 0 &&
            std::strcmp(field.script, "ruler_designer_cost") == 0 &&
            field.offset + 0x4 <= kind.size) {
            static_cast<unsigned char*>(object)[0xee4] = 1;
        }
        // Religion parser mirrors (0x14099BD90): the key writes two slots or ORs a pair.
        if (std::strcmp(kind.kind, "religion") == 0) {
            auto* bytes = static_cast<unsigned char*>(object);
            if (std::strcmp(field.script, "can_demand_religious_conversion") == 0 &&
                field.offset + 1 <= kind.size && 0xba5 < kind.size) {
                bytes[0xba5] = static_cast<unsigned char>(value.integer != 0);
            } else if (std::strcmp(field.script, "allow_viking_invasion") == 0 &&
                       field.offset + 1 <= kind.size && 0xb9e < kind.size) {
                bytes[0xb9e] = static_cast<unsigned char>(value.integer != 0);
            } else if (std::strcmp(field.script, "pentarchy") == 0 &&
                       field.offset + 1 <= kind.size && 0xb9b < kind.size) {
                bytes[0xb9b] = static_cast<unsigned char>(bytes[0xb9b] |
                                                          (value.integer != 0 ? 1 : 0));
            }
        }
        return true;
    }
    if (writer == "parent-name") {
        // religion_feature: the child stores no parent pointer; a supplied group name must match
        // the group the existing child already sits in (a new child is linked after its fields).
        if (std::strcmp(kind.kind, "religion_feature") == 0 && existing) {
            const char* groupName = value.text != nullptr ? value.text : "";
            if (groupName[0] == '\0') {
                std::snprintf(error, capacity, "the religion_feature group name is empty");
                return false;
            }
            const ck2net::Ck2NetKindDesc* groupKind = ContentKindDesc("religion_feature_group");
            void* groupRegistry = groupKind != nullptr ? ContentResolveRegistry(*groupKind)
                                                       : nullptr;
            void* group = groupKind != nullptr && groupRegistry != nullptr
                              ? ContentFindName(*groupKind, groupRegistry, groupName)
                              : nullptr;
            bool found = false;
            if (group != nullptr) {
                auto* bytes = static_cast<unsigned char*>(group) + 0x18;
                void** begin = nullptr;
                void** end = nullptr;
                std::memcpy(&begin, bytes, sizeof(begin));
                std::memcpy(&end, bytes + 8, sizeof(end));
                for (void** cursor = begin; begin != nullptr && cursor < end; ++cursor) {
                    if (*cursor == object) {
                        found = true;
                        break;
                    }
                }
            }
            if (!found) {
                std::snprintf(error, capacity,
                              "the existing religion_feature is not in group '%s'", groupName);
                return false;
            }
        }
        return true;
    }
    if (writer == "constant-int32") {
        if (field.offset + sizeof(std::int32_t) > kind.size) {
            std::snprintf(error, capacity, "constant field exceeds the object");
            return false;
        }
        const char* constantText = field.defaultValue != nullptr ? field.defaultValue : "";
        const std::int32_t constant = static_cast<std::int32_t>(
            std::strtol(constantText[0] != '\0' ? constantText : "0", nullptr, 0));
        std::memcpy(static_cast<unsigned char*>(object) + field.offset, &constant,
                    sizeof(constant));
        return true;
    }
    if (writer == "engine-string" || writer == "loc-key")
        return ContentWriteString(kind, object, field, value, error, capacity);
    if (writer == "engine-string-list")
        return ContentWriteStringList(kind, object, field, value, existing, error, capacity);
    if (writer == "engine-option-list")
        return ContentWriteOptionList(kind, object, field, value, error, capacity);
    if (writer == "job-title-action-list")
        return ContentWriteActionList(kind, object, field, value, error, capacity);
    if (writer == "trait-visibility") {
        // The two alias script keys share the visibility int at +0xe88 with `hidden`; the engine
        // parser stores a fixed code for each key (0x140AA4C00#L670-L684, #L728-L742).
        std::uint32_t code = 0;
        if (std::strcmp(field.script, "hidden_from_others") == 0) code = 2;
        else if (std::strcmp(field.script, "same_trait_visibility") == 0) code = 1;
        else {
            std::snprintf(error, capacity, "trait-visibility writer called for a non-visibility field");
            return false;
        }
        if (field.offset + sizeof(code) > kind.size) {
            std::snprintf(error, capacity, "trait visibility alias exceeds the object");
            return false;
        }
        std::memcpy(static_cast<unsigned char*>(object) + field.offset, &code, sizeof(code));
        return true;
    }
    if (writer == "trait-string-alias")
        return ContentWriteString(kind, object, field, value, error, capacity);
    if (writer == "int32-alias") {
        // A width-0 alias of an int32 slot another script key owns (religion_modifier authority
        // shares +0x54 with opinion, 0x1408B1130#L31-L33): store the integer at the shared offset.
        if (field.offset + sizeof(std::int32_t) > kind.size) {
            std::snprintf(error, capacity, "the int32 alias exceeds the object");
            return false;
        }
        const std::int32_t stored = static_cast<std::int32_t>(value.integer);
        std::memcpy(static_cast<unsigned char*>(object) + field.offset, &stored, sizeof(stored));
        return true;
    }
    if (writer == "years-alias") {
        // religion_modifier years (0x2883) parses as an integer then stores value * 12 into the
        // months slot at +0x58 (0x1408B1130#L24-L29).
        if (field.offset + sizeof(std::int32_t) > kind.size) {
            std::snprintf(error, capacity, "the years alias exceeds the object");
            return false;
        }
        const std::int32_t stored = static_cast<std::int32_t>(value.integer * 12);
        std::memcpy(static_cast<unsigned char*>(object) + field.offset, &stored, sizeof(stored));
        return true;
    }
    if (writer == "graphical-culture-list")
        return WriteGraphicalCultureField(kind, object, field, value, true, error, capacity);
    if (writer == "graphical-culture-single")
        return WriteGraphicalCultureField(kind, object, field, value, true, error, capacity);
    if (writer == "graphical-culture-append")
        return WriteGraphicalCultureField(kind, object, field, value, false, error, capacity);
    if (writer == "culture-name-list")
        return WriteCultureNameList(kind, object, field, value, error, capacity);
    if (writer == "culture-ref")
        return WriteCultureRef(kind, object, field, value, existing, error, capacity);
    if (writer == "pointer-trigger") {
        std::snprintf(error, capacity,
                      "is a pointer-stored trigger clause; install it through the clause seam, "
                      "not the scalar field bag");
        return false;
    }
    if (writer == "weighted-block") {
        std::snprintf(error, capacity,
                      "is a weighted block; set it through the weighted-block entry, not the "
                      "scalar field bag");
        return false;
    }
    if (writer == "council-voting-list") {
        // council_position voting_patterns (+0x188): pointer vector of council_voting objects;
        // names resolve through FUN_1401AC900 on the shared manager +0x28 (the carried
        // council_voting registry) and a miss stores the sentinel DAT_141665E40. Replace the
        // vector wholesale, as the parser does (FUN_140409b20 then fills every slot).
        if (field.offset + 0x18u > kind.size) {
            std::snprintf(error, capacity, "the council-voting-list vector header exceeds the object");
            return false;
        }
        const ck2net::Ck2NetKindDesc* votingKind = ContentKindDesc("council_voting");
        void* votingRegistry = votingKind != nullptr ? ContentResolveRegistry(*votingKind)
                                                     : nullptr;
        auto push = reinterpret_cast<void(__cdecl*)(void*, void*)>(ContentResolveId(2710));
        if (votingKind == nullptr || votingRegistry == nullptr || push == nullptr) {
            std::snprintf(error, capacity,
                          "the council_voting registry or list adapter is not in this host");
            return false;
        }
        for (std::uint32_t index = 0; index < value.itemCount; ++index) {
            const char* name = value.items != nullptr && value.items[index] != nullptr
                                   ? value.items[index]
                                   : "";
            if (name[0] == '\0') continue;
            if (ContentFindName(*votingKind, votingRegistry, name) == nullptr &&
                ContentDeclaredInThisWindow("council_voting", name)) {
                DeferContentField(kind, object, field, value, existing);
                return true;
            }
        }
        auto* base = static_cast<unsigned char*>(object) + field.offset;
        unsigned char* begin = nullptr;
        std::memcpy(&begin, base, sizeof(begin));
        std::memcpy(base + 0x08, &begin, sizeof(begin));
        for (std::uint32_t index = 0; index < value.itemCount; ++index) {
            const char* name = value.items != nullptr && value.items[index] != nullptr
                                   ? value.items[index]
                                   : "";
            if (name[0] == '\0') continue;
            void* found = ContentFindName(*votingKind, votingRegistry, name);
            if (found == nullptr) {
                Log(1, "council_position voting_patterns: name '%s' does not resolve in the "
                       "council_voting registry - sentinel stored", name);
                if (auto** cell = static_cast<void**>(ContentResolveRva(0x1665e40u)))
                    found = *cell;
            }
            void* element = found;
            push(base, &element);
        }
        return true;
    }
    if (writer == "trigger-map") {
        std::snprintf(error, capacity,
                      "is a keyed trigger map; set it through the trigger-map entry "
                      "(triggers.<key>), not the scalar field bag");
        return false;
    }
    if (writer == "feature-list") {
        std::snprintf(error, capacity,
                      "is a nested feature list; declare features through the ReligionFeature "
                      "builder, not the scalar field bag");
        return false;
    }
    if (writer == "bit-flag") {
        if (field.offset >= kind.size) {
            std::snprintf(error, capacity, "bit-flag field offset is past the object");
            return false;
        }
        auto* bytes = static_cast<unsigned char*>(object);
        // can_build_holdings is one script key that writes four bits together
        // (0x1407AEF70#L1071-L1095): 0x196e bits 6/7 and 0x196f bits 0/1.
        if (kind.kind != nullptr && std::strcmp(kind.kind, "government") == 0 &&
            std::strcmp(field.script, "can_build_holdings") == 0) {
            const bool on = value.integer != 0;
            const std::pair<std::uint32_t, unsigned> bits[] = {
                {0x196eu, 6u}, {0x196eu, 7u}, {0x196fu, 0u}, {0x196fu, 1u}};
            for (const auto& one : bits) {
                if (one.first >= kind.size) continue;
                if (on) bytes[one.first] |= static_cast<unsigned char>(1u << one.second);
                else bytes[one.first] &= static_cast<unsigned char>(~(1u << one.second));
            }
            return true;
        }
        if (field.bit >= 8u) {
            std::snprintf(error, capacity, "bit-flag bit index %u is not in 0..7", field.bit);
            return false;
        }
        if (value.integer != 0) bytes[field.offset] |= static_cast<unsigned char>(1u << field.bit);
        else bytes[field.offset] &= static_cast<unsigned char>(~(1u << field.bit));
        return true;
    }
    if (writer == "holding-index-list" || writer == "tier-list") {
        if (field.offset + 0x18u > kind.size) {
            std::snprintf(error, capacity, "the index list vector header exceeds the object");
            return false;
        }
        auto intern = reinterpret_cast<std::uint32_t(__cdecl*)(void*)>(
            ContentResolveId(kIdTokenId));
        const bool tier = writer == "tier-list";
        auto mapToken = reinterpret_cast<int(__cdecl*)(int)>(
            ContentResolveId(tier ? kIdTierMap : kIdHoldingIndexMap));
        auto push = reinterpret_cast<void(__cdecl*)(void*, void*)>(
            ContentResolveId(kIdCultureIntVectorPush));
        if (intern == nullptr || mapToken == nullptr || push == nullptr) {
            std::snprintf(error, capacity, "the index-list adapter is not resolved in this host");
            return false;
        }
        struct VectorHeader {
            unsigned char* begin;
            unsigned char* end;
            unsigned char* cap;
        };
        auto* header = reinterpret_cast<VectorHeader*>(
            static_cast<unsigned char*>(object) + field.offset);
        if (existing && header->begin != nullptr && header->end != nullptr &&
            header->end >= header->begin)
            header->end = header->begin;
        for (std::uint32_t index = 0; index < value.itemCount; ++index) {
            const char* name = value.items != nullptr && value.items[index] != nullptr
                                   ? value.items[index]
                                   : "";
            if (name[0] == '\0') {
                std::snprintf(error, capacity, "%s has an empty name",
                              tier ? "tier-list" : "holding-index-list");
                return false;
            }
            alignas(16) unsigned char text[0x20] = {};
            FillContentString(text, name, std::strlen(name));
            const int mapped = mapToken(static_cast<int>(intern(text)));
            std::int32_t stored = mapped;
            push(header, &stored);
        }
        return true;
    }
    if (writer == "token-list") {
        // wonder flags (+0x110) and wonder_upgrade flags (+0x200): a custom 0x18 collection
        // {vtable, data +8, cap +0x10, count +0x14}; each name interns to a token id, is
        // deduplicated, and append grows through FUN_140C09450 (id 21734).
        if (field.offset + 0x18u > kind.size) {
            std::snprintf(error, capacity, "the token-list collection header exceeds the object");
            return false;
        }
        auto intern = reinterpret_cast<std::uint32_t(__cdecl*)(void*)>(
            ContentResolveId(kIdTokenId));
        auto append = reinterpret_cast<void(__cdecl*)(void*, std::uint32_t, const void*)>(
            ContentResolveId(21734));
        if (intern == nullptr || append == nullptr) {
            std::snprintf(error, capacity, "the token-list adapter is not resolved in this host");
            return false;
        }
        auto* base = static_cast<unsigned char*>(object) + field.offset;
        for (std::uint32_t index = 0; index < value.itemCount; ++index) {
            const char* name = value.items != nullptr && value.items[index] != nullptr
                                   ? value.items[index]
                                   : "";
            if (name[0] == '\0') continue;
            alignas(16) unsigned char text[0x20] = {};
            FillContentString(text, name, std::strlen(name));
            std::uint32_t token = intern(text);
            unsigned char* data = nullptr;
            std::uint32_t count = 0;
            std::memcpy(&data, base + 0x8, sizeof(data));
            std::memcpy(&count, base + 0x14, sizeof(count));
            bool duplicate = false;
            for (std::uint32_t slot = 0; slot < count && data != nullptr; ++slot) {
                std::uint32_t existingToken = 0;
                std::memcpy(&existingToken, data + slot * sizeof(std::uint32_t), sizeof(existingToken));
                if (existingToken == token) {
                    duplicate = true;
                    break;
                }
            }
            if (duplicate) continue;
            const std::uint32_t next = count + 1;
            append(base, next, &token);
        }
        return true;
    }
    if (writer == "upgrade-ref-list") {
        // wonder available_upgrades (+0xB8): resolve each name against the wonder_upgrade
        // registry DAT_14185A708 by name and store the pointer (a miss stores the sentinel
        // DAT_14185A830) through FUN_14026F4F0 (id 5289), deduplicated.
        if (field.offset + 0x18u > kind.size) {
            std::snprintf(error, capacity, "the upgrade-ref collection header exceeds the object");
            return false;
        }
        const ck2net::Ck2NetKindDesc* upgradeKind = ContentKindDesc("wonder_upgrade");
        void* upgradeRegistry = upgradeKind != nullptr ? ContentResolveRegistry(*upgradeKind)
                                                       : nullptr;
        auto append = reinterpret_cast<void(__cdecl*)(void*, std::uint32_t, const void*)>(
            ContentResolveId(5289));
        if (upgradeKind == nullptr || upgradeRegistry == nullptr || append == nullptr) {
            std::snprintf(error, capacity,
                          "the wonder_upgrade registry or upgrade-ref adapter is not in this host");
            return false;
        }
        for (std::uint32_t index = 0; index < value.itemCount; ++index) {
            const char* name = value.items != nullptr && value.items[index] != nullptr
                                   ? value.items[index]
                                   : "";
            if (name[0] == '\0') continue;
            if (ContentFindName(*upgradeKind, upgradeRegistry, name) == nullptr &&
                ContentDeclaredInThisWindow("wonder_upgrade", name)) {
                DeferContentField(kind, object, field, value, existing);
                return true;
            }
        }
        void* sentinel = nullptr;
        if (auto** cell = static_cast<void**>(ContentResolveRva(0x185a830u)))
            sentinel = *cell;
        auto* base = static_cast<unsigned char*>(object) + field.offset;
        for (std::uint32_t index = 0; index < value.itemCount; ++index) {
            const char* name = value.items != nullptr && value.items[index] != nullptr
                                   ? value.items[index]
                                   : "";
            if (name[0] == '\0') continue;
            void* found = ContentFindName(*upgradeKind, upgradeRegistry, name);
            if (found == nullptr) found = sentinel;
            unsigned char* data = nullptr;
            std::uint32_t count = 0;
            std::memcpy(&data, base + 0x8, sizeof(data));
            std::memcpy(&count, base + 0x14, sizeof(count));
            bool duplicate = false;
            for (std::uint32_t slot = 0; slot < count && data != nullptr; ++slot) {
                void* existingEntry = nullptr;
                std::memcpy(&existingEntry, data + slot * sizeof(void*), sizeof(existingEntry));
                if (existingEntry == found) {
                    duplicate = true;
                    break;
                }
            }
            if (duplicate) continue;
            const std::uint32_t next = count + 1;
            append(base, next, &found);
        }
        return true;
    }
    if (writer == "stage-list") {
        std::snprintf(error, capacity,
                      "is a nested 0x7d0 stage sub-object list (key handler 0x140BF75A0 has no "
                      "decompiled body); not carried first cut");
        return false;
    }
    if (writer == "string-map") {
        std::snprintf(error, capacity,
                      "is a custom 0x40 string map; not carried first cut");
        return false;
    }
    if (writer == "int-token-list") {
        // offmap_power policies/statuses (+0x2b8/+0x2d0) and offmap_policy/status flags (+0x420):
        // plain std::vector<int> {begin, end, cap}; each name interns to a token id, is
        // deduplicated against the stored ids and appended; grow through FUN_1400EB7B0 (id 3100).
        if (field.offset + 0x18u > kind.size) {
            std::snprintf(error, capacity, "the int-token vector header exceeds the object");
            return false;
        }
        auto intern = reinterpret_cast<std::uint32_t(__cdecl*)(void*)>(
            ContentResolveId(kIdTokenId));
        auto grow = reinterpret_cast<void(__cdecl*)(void*, std::size_t)>(ContentResolveId(3100));
        if (intern == nullptr || grow == nullptr) {
            std::snprintf(error, capacity, "the int-token-list adapter is not resolved in this host");
            return false;
        }
        auto* base = static_cast<unsigned char*>(object) + field.offset;
        for (std::uint32_t index = 0; index < value.itemCount; ++index) {
            const char* name = value.items != nullptr && value.items[index] != nullptr
                                   ? value.items[index]
                                   : "";
            if (name[0] == '\0') continue;
            alignas(16) unsigned char text[0x20] = {};
            FillContentString(text, name, std::strlen(name));
            const std::uint32_t token = intern(text);
            unsigned char* begin = nullptr;
            unsigned char* end = nullptr;
            unsigned char* cap = nullptr;
            std::memcpy(&begin, base + 0x0, sizeof(begin));
            std::memcpy(&end, base + 0x8, sizeof(end));
            std::memcpy(&cap, base + 0x10, sizeof(cap));
            bool duplicate = false;
            for (unsigned char* cursor = begin; cursor != nullptr && cursor + 4 <= end; cursor += 4) {
                std::uint32_t existingToken = 0;
                std::memcpy(&existingToken, cursor, sizeof(existingToken));
                if (existingToken == token) {
                    duplicate = true;
                    break;
                }
            }
            if (duplicate) continue;
            if (end == cap) {
                grow(base, 1);
                std::memcpy(&end, base + 0x8, sizeof(end));
                std::memcpy(&cap, base + 0x10, sizeof(cap));
                if (end == cap) {
                    std::snprintf(error, capacity, "the int-token vector did not grow");
                    return false;
                }
            }
            std::memcpy(end, &token, sizeof(token));
            end += sizeof(token);
            std::memcpy(base + 0x8, &end, sizeof(end));
        }
        return true;
    }
    if (writer == "trait-list") {
        // objective potential_traits/good_traits/bad_traits (+0x408/+0x420/+0x438):
        // std::vector<int> of trait ids; each name resolves through the trait name finder
        // FUN_140AAB200 (trait kind find 18444) and reads the id at trait+0xe8c; grow through
        // FUN_1400EB7B0 (id 3100) exactly as the int-token list.
        if (field.offset + 0x18u > kind.size) {
            std::snprintf(error, capacity, "the trait-list vector header exceeds the object");
            return false;
        }
        const ck2net::Ck2NetKindDesc* traitKind = ContentKindDesc("trait");
        void* traitRegistry = traitKind != nullptr ? ContentResolveRegistry(*traitKind) : nullptr;
        auto grow = reinterpret_cast<void(__cdecl*)(void*, std::size_t)>(ContentResolveId(3100));
        if (traitKind == nullptr || traitRegistry == nullptr || grow == nullptr) {
            std::snprintf(error, capacity,
                          "the trait registry or trait-list adapter is not in this host");
            return false;
        }
        bool defer = false;
        for (std::uint32_t index = 0; index < value.itemCount; ++index) {
            const char* name = value.items != nullptr && value.items[index] != nullptr
                                   ? value.items[index]
                                   : "";
            if (name[0] == '\0') continue;
            if (ContentFindName(*traitKind, traitRegistry, name) != nullptr) continue;
            if (ContentDeclaredInThisWindow("trait", name)) {
                defer = true;
                continue;
            }
            std::snprintf(error, capacity, "trait '%s' does not resolve", name);
            return false;
        }
        if (defer) {
            DeferContentField(kind, object, field, value, existing);
            return true;
        }
        auto* base = static_cast<unsigned char*>(object) + field.offset;
        for (std::uint32_t index = 0; index < value.itemCount; ++index) {
            const char* name = value.items != nullptr && value.items[index] != nullptr
                                   ? value.items[index]
                                   : "";
            if (name[0] == '\0') continue;
            void* trait = ContentFindName(*traitKind, traitRegistry, name);
            if (trait == nullptr) {
                std::snprintf(error, capacity, "trait '%s' does not resolve", name);
                return false;
            }
            std::int32_t id = 0;
            std::memcpy(&id, static_cast<unsigned char*>(trait) + 0xe8cu, sizeof(id));
            unsigned char* end = nullptr;
            unsigned char* cap = nullptr;
            std::memcpy(&end, base + 0x8, sizeof(end));
            std::memcpy(&cap, base + 0x10, sizeof(cap));
            if (end == cap) {
                grow(base, 1);
                std::memcpy(&end, base + 0x8, sizeof(end));
                std::memcpy(&cap, base + 0x10, sizeof(cap));
                if (end == cap) {
                    std::snprintf(error, capacity, "the trait-list vector did not grow");
                    return false;
                }
            }
            std::memcpy(end, &id, sizeof(id));
            end += sizeof(id);
            std::memcpy(base + 0x8, &end, sizeof(end));
        }
        return true;
    }
    if (writer == "int-list") {
        // trade_route start (+0x798): std::vector<int> of province ids, create-only.
        if (field.offset + 0x18u > kind.size) {
            std::snprintf(error, capacity, "the int-list vector header exceeds the object");
            return false;
        }
        auto grow = reinterpret_cast<void(__cdecl*)(void*, std::size_t)>(ContentResolveId(3100));
        if (grow == nullptr) {
            std::snprintf(error, capacity, "the int-list adapter is not resolved in this host");
            return false;
        }
        auto* base = static_cast<unsigned char*>(object) + field.offset;
        for (std::uint32_t index = 0; index < value.itemCount; ++index) {
            const char* item = value.items != nullptr && value.items[index] != nullptr
                                   ? value.items[index]
                                   : "";
            if (item[0] == '\0') continue;
            const std::int32_t number = static_cast<std::int32_t>(std::strtoll(item, nullptr, 10));
            unsigned char* end = nullptr;
            unsigned char* cap = nullptr;
            std::memcpy(&end, base + 0x8, sizeof(end));
            std::memcpy(&cap, base + 0x10, sizeof(cap));
            if (end == cap) {
                grow(base, 1);
                std::memcpy(&end, base + 0x8, sizeof(end));
                std::memcpy(&cap, base + 0x10, sizeof(cap));
                if (end == cap) {
                    std::snprintf(error, capacity, "the int-list vector did not grow");
                    return false;
                }
            }
            std::memcpy(end, &number, sizeof(number));
            end += sizeof(number);
            std::memcpy(base + 0x8, &end, sizeof(end));
        }
        return true;
    }
    if (writer == "int-list-list") {
        std::snprintf(error, capacity,
                      "is a vector of 0x30-byte int-vector path blocks; not carried first cut");
        return false;
    }
    if (writer == "token-id-string") {
        if (field.width != 4 || field.offset + 4u > kind.size) {
            std::snprintf(error, capacity, "the token-id field has an invalid offset or width");
            return false;
        }
        auto intern = reinterpret_cast<std::uint32_t(__cdecl*)(void*)>(
            ContentResolveId(kIdTokenId));
        if (intern == nullptr || value.text == nullptr) {
            std::snprintf(error, capacity, "the token-id string adapter is not resolved");
            return false;
        }
        alignas(16) unsigned char text[0x20] = {};
        FillContentString(text, value.text, std::strlen(value.text));
        const std::uint32_t token = intern(text);
        std::memcpy(static_cast<unsigned char*>(object) + field.offset, &token, sizeof(token));
        return true;
    }
    if (writer == "date-string") {
        if (field.offset + 8u > kind.size) {
            std::snprintf(error, capacity, "the date field exceeds the object");
            return false;
        }
        auto parse = reinterpret_cast<void(__cdecl*)(void*, void*)>(ContentResolveId(11765));
        if (parse == nullptr || value.text == nullptr) {
            std::snprintf(error, capacity, "the date parser is not resolved in this host");
            return false;
        }
        alignas(16) unsigned char text[0x20] = {};
        FillContentString(text, value.text, std::strlen(value.text));
        parse(static_cast<unsigned char*>(object) + field.offset, text);
        return true;
    }
    if (writer == "object-list" || writer == "sub-object" || writer == "pointer-ref") {
        std::snprintf(error, capacity,
                      "is a nested sub-object/pointer list; not carried first cut");
        return false;
    }
    if (writer == "cost-flag") {
        // costs_prestige (0x32a6) and costs_piety (0x371a) share the int32 enum at +0x4d8
        // (0 gold, 1 prestige, 2 piety). The parser stores the enum only for yes and leaves the
        // slot unchanged for no (0x1409D1CC0#L111-L125); the enum stores one value per key.
        if (field.offset + sizeof(std::int32_t) > kind.size) {
            std::snprintf(error, capacity, "cost-flag field exceeds the object");
            return false;
        }
        if (value.integer == 0)
            return true;
        std::int32_t stored = 0;
        if (std::strcmp(field.script, "costs_prestige") == 0)
            stored = 1;
        else if (std::strcmp(field.script, "costs_piety") == 0)
            stored = 2;
        else {
            std::snprintf(error, capacity, "cost-flag writer called for '%s'", field.script);
            return false;
        }
        std::memcpy(static_cast<unsigned char*>(object) + field.offset, &stored, sizeof(stored));
        return true;
    }
    if (writer == "special-troop-name") {
        // The mercenary parser's default arm resolves a special-troop key against the W1
        // special_troops registry (DAT_1416674c0, hash at +0, finder FUN_1401ac900) and stores
        // the type pointer at +0x60 (0x14082FB20#L88-L92).
        if (field.offset + sizeof(void*) > kind.size) {
            std::snprintf(error, capacity, "special-troop-name field exceeds the object");
            return false;
        }
        const char* name = value.text != nullptr ? value.text : "";
        if (name[0] == '\0') {
            std::snprintf(error, capacity, "the special-troop name is empty");
            return false;
        }
        auto root = static_cast<void**>(ContentResolveRva(0x16674c0u));
        void* manager = root != nullptr ? *root : nullptr;
        if (manager == nullptr) {
            std::snprintf(error, capacity,
                          "the special_troops registry is not in this process");
            return false;
        }
        auto findByName = reinterpret_cast<void*(__cdecl*)(void*, void*)>(
            ContentResolveId(4374));
        if (findByName == nullptr) {
            std::snprintf(error, capacity,
                          "the special_troops name finder is not resolved in this host");
            return false;
        }
        alignas(16) unsigned char text[0x20] = {};
        FillContentString(text, name, std::strlen(name));
        void* resolved = findByName(manager, text);
        if (resolved == nullptr) {
            std::snprintf(error, capacity, "special troop '%s' does not resolve", name);
            return false;
        }
        std::memcpy(static_cast<unsigned char*>(object) + field.offset, &resolved,
                    sizeof(resolved));
        return true;
    }
    if (writer == "event-modifier-name") {
        if (field.offset + sizeof(void*) > kind.size) {
            std::snprintf(error, capacity, "event-modifier-name field exceeds the object");
            return false;
        }
        auto getManager = reinterpret_cast<void*(__cdecl*)()>(
            ContentResolveId(kIdModifierManager));
        auto findByName = reinterpret_cast<void*(__cdecl*)(void*, void*)>(
            ContentResolveId(kIdModifierFind));
        auto assign = reinterpret_cast<void(__cdecl*)(void*, const char*, std::size_t)>(
            ContentResolveId(kIdContentStringAssign));
        if (getManager == nullptr || findByName == nullptr || assign == nullptr) {
            std::snprintf(error, capacity,
                          "the event-modifier name resolver is not resolved in this host");
            return false;
        }
        void* manager = getManager();
        if (manager == nullptr) {
            std::snprintf(error, capacity, "the event_modifier manager is not in this process");
            return false;
        }
        alignas(16) unsigned char text[0x20] = {};
        *reinterpret_cast<std::size_t*>(text + 0x18) = 15;
        const char* name = value.text != nullptr ? value.text : "";
        assign(text, name, std::strlen(name));
        void* resolved = findByName(manager, text);
        if (resolved == nullptr && ContentDeclaredInThisWindow("event_modifier", name)) {
            DeferContentField(kind, object, field, value, existing);
            return true;
        }
        std::memcpy(static_cast<unsigned char*>(object) + field.offset, &resolved,
                    sizeof(resolved));
        return true;
    }
    std::snprintf(error, capacity, "writer '%s' is not implemented in this build", field.write);
    return false;
}

void ContentResolveDeferredFields() {
    if (g_deferredContentFieldWrites.empty()) return;
    std::vector<DeferredContentFieldWrite> pending;
    pending.swap(g_deferredContentFieldWrites);
    g_resolvingDeferredContentFields = true;
    for (const DeferredContentFieldWrite& write : pending) {
        if (write.kind == nullptr || write.field == nullptr) continue;
        bool appended = false;
        for (const ContentAppendKindState& state : g_contentAppendStates) {
            if (std::strcmp(state.kind, write.kind->kind) != 0) continue;
            appended = state.state == static_cast<int>(ck2net::content::KindState::Appended);
            break;
        }
        if (!appended) continue;
        std::vector<const char*> pointers;
        pointers.reserve(write.items.size());
        for (const std::string& item : write.items) pointers.push_back(item.c_str());
        ck2net::content::DeclaredField wire{};
        wire.field = write.field->script;
        wire.type = write.type;
        wire.integer = write.integer;
        wire.text = write.text.empty() ? nullptr : write.text.c_str();
        wire.items = pointers.empty() ? nullptr : pointers.data();
        wire.itemCount = static_cast<std::uint32_t>(pointers.size());
        char error[256] = {};
        if (!ContentWriteField(*write.kind, write.object, *write.field, wire, write.existing,
                               error, sizeof(error))) {
            Log(2, "ck2se: content: kind '%s' field '%s' could not resolve after the content "
                   "window: %s",
                write.kind->kind, write.field->script,
                error[0] != '\0' ? error : "unknown error");
        }
    }
    g_resolvingDeferredContentFields = false;
}

void* ContentFindName(const ck2net::Ck2NetKindDesc& kind, void* registry, const char* name) {
    if (registry == nullptr || name == nullptr) return nullptr;
    // religion_feature_group: token-keyed groups in the religion DB +0x40 vector; scan for the
    // interned block-name token at group+0x10 (no name string, no engine string finder).
    if (std::strcmp(kind.kind, "religion_feature_group") == 0) {
        auto assign = reinterpret_cast<void(__cdecl*)(void*, const char*, std::size_t)>(
            ContentResolveId(kIdContentStringAssign));
        auto intern = reinterpret_cast<std::uint32_t(__cdecl*)(void*)>(
            ContentResolveId(kIdTokenId));
        if (assign == nullptr || intern == nullptr) return nullptr;
        alignas(16) unsigned char text[0x20] = {};
        *reinterpret_cast<std::size_t*>(text + 0x18) = 15;
        assign(text, name, std::strlen(name));
        const std::uint32_t token = intern(text);
        auto* bytes = static_cast<unsigned char*>(registry) + kind.registry.begin;
        void** begin = nullptr;
        void** end = nullptr;
        std::memcpy(&begin, bytes, sizeof(begin));
        std::memcpy(&end, bytes + 8, sizeof(end));
        for (void** cursor = begin; begin != nullptr && cursor < end; ++cursor) {
            void* group = *cursor;
            if (group == nullptr) continue;
            std::uint32_t groupToken = 0;
            std::memcpy(&groupToken, static_cast<unsigned char*>(group) + 0x10,
                        sizeof(groupToken));
            if (groupToken == token) return group;
        }
        return nullptr;
    }
    // holding_type has no name hash or scan: the block name interns to a token and
    // FUN_1409FA640 maps the nine shipped tokens to slots 0..8 (9 = none, 0x1409FA640#L6-L32).
    // The registry is the fixed 9-pointer array behind DAT_1416674A0.
    if (std::strcmp(kind.kind, "holding_type") == 0) {
        auto intern = reinterpret_cast<std::uint32_t(__cdecl*)(void*)>(
            ContentResolveId(kIdTokenId));
        auto mapSlot = reinterpret_cast<int(__cdecl*)(int)>(
            ContentResolveId(kIdHoldingIndexMap));
        if (intern == nullptr || mapSlot == nullptr) return nullptr;
        alignas(16) unsigned char text[0x20] = {};
        FillContentString(text, name, std::strlen(name));
        const int slot = mapSlot(static_cast<int>(intern(text)));
        if (slot < 0 || slot > 8) return nullptr;
        void* object = nullptr;
        std::memcpy(&object,
                    static_cast<unsigned char*>(registry) +
                        static_cast<std::size_t>(slot) * sizeof(void*),
                    sizeof(object));
        return object;
    }
    if (kind.find == ck2net::Ck2NetFind::LinearScan) {
        // Shape A3: no engine finder function exists; walk the registry vector at
        // begin..end and compare the name std::string at kind.nameOffset.
        auto* base = static_cast<unsigned char*>(registry);
        void** begin = nullptr;
        void** finish = nullptr;
        std::memcpy(&begin, base + kind.registry.begin, sizeof(begin));
        std::memcpy(&finish, base + kind.registry.end, sizeof(finish));
        for (void** cursor = begin; cursor != nullptr && cursor < finish; ++cursor) {
            if (*cursor == nullptr) continue;
            if (ReadContentObjectString(*cursor, kind.nameOffset) == name)
                return *cursor;
        }
        return nullptr;
    }
    if (kind.find == ck2net::Ck2NetFind::None || kind.findId == 0) {
        // execution_method is addressed by its declaration key (append-only); there is no
        // engine name lookup or identity field.
        if (std::strcmp(kind.kind, "execution_method") == 0) {
            const auto found = g_executionMethodByName.find(name);
            if (found != g_executionMethodByName.end()) return found->second;
        }
        return nullptr;
    }
    if (std::strcmp(kind.kind, "objective") == 0) {
        // The four category pairs hold separate name hashes (0x00 Ambition, 0x28 Plot,
        // 0x50 Faction, 0x78 Focus); the block-name prefix before '_' picks the pair, the same
        // rule the loader fan-out applies (0x14036BE20#L570-L632).
        auto find = reinterpret_cast<void*(__cdecl*)(void*, void*)>(
            ContentResolveId(kind.findId));
        auto assign = reinterpret_cast<void(__cdecl*)(void*, const char*, std::size_t)>(
            ContentResolveId(kIdContentStringAssign));
        if (find == nullptr || assign == nullptr) return nullptr;
        alignas(16) unsigned char text[0x20] = {};
        *reinterpret_cast<std::size_t*>(text + 0x18) = 15;
        assign(text, name, std::strlen(name));
        const std::size_t prefix = std::strcspn(name, "_");
        std::size_t pairOffset = 0;
        if (prefix == 4 && std::strncmp(name, "plot", 4) == 0) pairOffset = 0x28;
        else if (prefix == 7 && std::strncmp(name, "faction", 7) == 0) pairOffset = 0x50;
        else if (prefix == 5 && std::strncmp(name, "focus", 5) == 0) pairOffset = 0x78;
        void* found = find(static_cast<unsigned char*>(registry) + pairOffset, text);
        if (found == nullptr && pairOffset != 0) {
            // A name whose prefix says one category but which an existing tool put in another
            // pair: fall back to the other three hashes so modify-existing never duplicates.
            static constexpr std::size_t kPairs[4] = {0x00, 0x28, 0x50, 0x78};
            for (std::size_t offset : kPairs) {
                if (offset == pairOffset) continue;
                found = find(static_cast<unsigned char*>(registry) + offset, text);
                if (found != nullptr) break;
            }
        }
        return found;
    }
    auto assign = reinterpret_cast<void(__cdecl*)(void*, const char*, std::size_t)>(
        ContentResolveId(kIdContentStringAssign));
    if (assign == nullptr) return nullptr;
    alignas(16) unsigned char text[0x20] = {};
    *reinterpret_cast<std::size_t*>(text + 0x18) = 15;
    assign(text, name, std::strlen(name));
    if (kind.find == ck2net::Ck2NetFind::NameHash ||
        kind.find == ck2net::Ck2NetFind::NameScan) {
        auto find = reinterpret_cast<void*(__cdecl*)(void*, void*)>(
            ContentResolveId(kind.findId));
        if (find == nullptr) return nullptr;
        void* found = find(static_cast<unsigned char*>(registry) + kind.registry.count, text);
        if (found == nullptr) return nullptr;
        if (kind.find == ck2net::Ck2NetFind::NameScan && kind.nameOffset != 0) {
            // The group scan returns the default sentinel on a miss; accept only a real match.
            if (ReadContentObjectString(found, kind.nameOffset) != name) return nullptr;
        }
        return found;
    }
    auto intern = reinterpret_cast<std::uint32_t(__cdecl*)(void*)>(
        ContentResolveId(kIdTokenId));
    if (intern == nullptr) return nullptr;
    const std::uint32_t id = intern(text);
    if (kind.find == ck2net::Ck2NetFind::TokenScan) {
        // offmap_power: FUN_1408A2500 (id 15563) is a 2-arg linear token scan (registry, id) that
        // answers the sentinel DAT_14185A6D8 on a miss (0x1408A2500#L19-L25); reject it like the
        // NameScan branch so a new name never takes the modify-existing path.
        auto byId = reinterpret_cast<void*(__cdecl*)(void*, std::uint32_t)>(
            ContentResolveId(kind.findId));
        if (byId == nullptr) return nullptr;
        void* found = byId(registry, id);
        if (found == nullptr) return nullptr;
        void* sentinel = nullptr;
        if (auto** cell = static_cast<void**>(ContentResolveRva(0x185a6d8u)))
            sentinel = *cell;
        return found == sentinel ? nullptr : found;
    }
    if (kind.find == ck2net::Ck2NetFind::TokenHash) {
        auto byId = reinterpret_cast<void*(__cdecl*)(void*, std::uint32_t)>(
            ContentResolveId(kind.findId));
        return byId != nullptr ? byId(registry, id) : nullptr;
    }
    auto byId = reinterpret_cast<void*(__cdecl*)(void*, std::uint32_t, char)>(
        ContentResolveId(kind.findId));
    return byId != nullptr ? byId(registry, id, 1) : nullptr;
}

bool ContentLinkParentCulture(const ck2net::Ck2NetKindDesc& kind, void* registry, void* object,
                              const char* parentName) {
    if (registry == nullptr || object == nullptr) return false;
    if (parentName == nullptr || parentName[0] == '\0') return false;
    const ck2net::Ck2NetKindDesc* parentKind = ContentKindDesc(kind.parent.kind);
    if (parentKind == nullptr) return false;
    void* parentRegistry = ContentResolveRegistry(*parentKind);
    if (parentRegistry == nullptr) return false;
    void* group = ContentFindName(*parentKind, parentRegistry, parentName);
    if (group == nullptr) return false;
    if (kind.parent.field != 0 && kind.parent.field + sizeof(group) <= kind.size)
        std::memcpy(static_cast<unsigned char*>(object) + kind.parent.field, &group,
                    sizeof(group));
    auto* groupBytes = static_cast<unsigned char*>(group);
    void* last = nullptr;
    std::memcpy(&last, groupBytes + 0x18, sizeof(last));
    void* node = ContentAllocate(0x20);
    if (node == nullptr) return false;
    std::memset(node, 0, 0x20);
    auto* nodeBytes = static_cast<unsigned char*>(node);
    std::memcpy(nodeBytes, &object, sizeof(object));
    std::memcpy(nodeBytes + 8, &last, sizeof(last));
    std::memcpy(groupBytes + 0x18, &node, sizeof(node));
    std::int32_t count = 0;
    std::memcpy(&count, groupBytes + 0x20, sizeof(count));
    ++count;
    std::memcpy(groupBytes + 0x20, &count, sizeof(count));
    if (count == 1) {
        std::memcpy(groupBytes + 0x10, &node, sizeof(node));
    } else if (last != nullptr) {
        std::memcpy(static_cast<unsigned char*>(last) + 0x10, &node, sizeof(node));
    }
    return true;
}

void ContentAfterInsertCulture(const ck2net::Ck2NetKindDesc& kind, void* registry, void* object) {
    if (registry == nullptr || object == nullptr) return;
    auto alias = reinterpret_cast<void(__cdecl*)(void*, void*, void*)>(
        ContentResolveId(kIdCultureAliasMap));
    if (alias == nullptr) return;
    auto* bytes = static_cast<unsigned char*>(object);
    auto fanOut = [&](std::size_t primaryOffset, std::size_t altOffset) {
        auto* primaryHeader = reinterpret_cast<unsigned char**>(bytes + primaryOffset);
        auto* altHeader = reinterpret_cast<unsigned char**>(bytes + altOffset);
        if (primaryHeader[0] == nullptr || primaryHeader[1] == nullptr ||
            altHeader[0] == nullptr || altHeader[1] == nullptr)
            return;
        if (primaryHeader[1] < primaryHeader[0] || altHeader[1] < altHeader[0]) return;
        std::size_t primaryCount =
            static_cast<std::size_t>(primaryHeader[1] - primaryHeader[0]) / 0x20;
        std::size_t altCount = static_cast<std::size_t>(altHeader[1] - altHeader[0]) / 0x20;
        std::size_t count = primaryCount < altCount ? primaryCount : altCount;
        for (std::size_t index = 0; index < count; ++index) {
            std::string primary = ReadContentObjectString(
                primaryHeader[0] + index * 0x20, 0);
            std::string alternate = ReadContentObjectString(
                altHeader[0] + index * 0x20, 0);
            if (primary.empty() || alternate.empty()) continue;
            alignas(16) unsigned char primaryText[0x20] = {};
            alignas(16) unsigned char altText[0x20] = {};
            FillContentString(primaryText, primary.c_str(), primary.size());
            FillContentString(altText, alternate.c_str(), alternate.size());
            alias(registry, primaryText, altText);
        }
    };
    fanOut(0x1b8, 0x1e8);
    fanOut(0x208, 0x220);
    (void)kind;
}

namespace {

struct ContentReadField {
    const char* name = "";
    int type = 0;
    std::int64_t integer = 0;
    bool hasText = false;
    std::string text;
    std::vector<std::string> items;
};

void Patch32(std::vector<unsigned char>& out, std::size_t at, std::int32_t value) {
    std::memcpy(out.data() + at, &value, sizeof(value));
}

void Patch64(std::vector<unsigned char>& out, std::size_t at, std::int64_t value) {
    std::memcpy(out.data() + at, &value, sizeof(value));
}

std::int32_t AppendText(std::vector<unsigned char>& out, const std::string& text) {
    const std::int32_t at = static_cast<std::int32_t>(out.size());
    out.insert(out.end(), text.begin(), text.end());
    out.push_back(0);
    return at;
}

}  // namespace

// ABI ReadContentFields: reads the live definition's readable descriptor fields into a flat
// buffer so the managed builder starts from the .txt-loaded values. See docs/ck2net.md
// "Overriding an existing definition".
unsigned char __cdecl TableReadContentFields(const char* kindUtf8, const char* nameUtf8,
                                             void* outBuffer, int outCapacity,
                                             int* outWrittenBytes) {
    if (outWrittenBytes != nullptr) *outWrittenBytes = 0;
    if (kindUtf8 == nullptr || kindUtf8[0] == '\0' || nameUtf8 == nullptr ||
        nameUtf8[0] == '\0')
        return 6;
    const ck2net::Ck2NetKindDesc* kind = ContentKindDesc(kindUtf8);
    if (kind == nullptr) return 6;
    if (kind->find == ck2net::Ck2NetFind::None) return 1;
    if (ContentResolveId(kIdContentStringAssign) == nullptr) return 5;
    void* registry = ContentResolveRegistry(*kind);
    if (registry == nullptr) return 1;
    void* object = ContentFindName(*kind, registry, nameUtf8);
    if (object == nullptr) return 1;

    std::vector<ContentReadField> fields;
    fields.reserve(kind->fieldCount);
    for (std::uint32_t index = 0; index < kind->fieldCount; ++index) {
        const ck2net::Ck2NetFieldDesc& desc = kind->fields[index];
        std::uint32_t width = 0;
        if (!ck2net::content::FieldReadable(*kind, desc, width)) continue;
        ContentReadField entry;
        entry.name = desc.script;
        entry.type = static_cast<int>(desc.type);
        switch (desc.type) {
        case ck2net::Ck2NetValueType::Int8:
        case ck2net::Ck2NetValueType::Int32:
        case ck2net::Ck2NetValueType::Int64:
        case ck2net::Ck2NetValueType::Bool:
        case ck2net::Ck2NetValueType::Float:
        case ck2net::Ck2NetValueType::Enum:
            if (!ck2net::content::selfcheck_detail::ReadScalarAt(object, kind->size,
                                                                  desc.offset, width, desc.type,
                                                                  entry.integer))
                continue;
            break;
        case ck2net::Ck2NetValueType::BitFlag:
            if (desc.width != 0 || desc.bit >= 8u || desc.offset >= kind->size) continue;
            entry.integer = (static_cast<const unsigned char*>(object)[desc.offset] >> desc.bit) &
                            1u;
            entry.type = static_cast<int>(ck2net::Ck2NetValueType::Bool);
            break;
        case ck2net::Ck2NetValueType::String:
        case ck2net::Ck2NetValueType::LocKey:
            if (!ck2net::content::selfcheck_detail::ReadStringAt(object, kind->size, desc.offset,
                                                                 entry.text))
                continue;
            entry.hasText = true;
            break;
        case ck2net::Ck2NetValueType::StringList:
        case ck2net::Ck2NetValueType::LocKeyList:
            if (!ck2net::content::selfcheck_detail::ReadStringListAt(object, kind->size,
                                                                      desc.offset, entry.items))
                continue;
            break;
        default:
            continue;
        }
        fields.push_back(std::move(entry));
    }

    std::vector<unsigned char> out(16 + fields.size() * 32, 0);
    Patch32(out, 0, 1);
    Patch32(out, 4, 16);
    Patch32(out, 8, static_cast<std::int32_t>(fields.size()));
    Patch32(out, 12, 0);
    for (std::size_t index = 0; index < fields.size(); ++index) {
        const ContentReadField& entry = fields[index];
        const std::size_t base = 16 + index * 32;
        Patch32(out, base + 0, AppendText(out, entry.name));
        Patch32(out, base + 4, entry.type);
        Patch64(out, base + 8, entry.integer);
        Patch32(out, base + 16, entry.hasText ? AppendText(out, entry.text) : -1);
        if (entry.items.empty()) {
            Patch32(out, base + 20, -1);
            Patch32(out, base + 24, 0);
        } else {
            std::vector<std::int32_t> offsets;
            offsets.reserve(entry.items.size());
            for (const std::string& item : entry.items)
                offsets.push_back(AppendText(out, item));
            const std::int32_t arrayAt = static_cast<std::int32_t>(out.size());
            const auto* raw = reinterpret_cast<const unsigned char*>(offsets.data());
            out.insert(out.end(), raw, raw + offsets.size() * sizeof(std::int32_t));
            Patch32(out, base + 20, arrayAt);
            Patch32(out, base + 24, static_cast<std::int32_t>(offsets.size()));
        }
        Patch32(out, base + 28, 0);
    }
    if (outWrittenBytes != nullptr) *outWrittenBytes = static_cast<int>(out.size());
    if (outBuffer == nullptr || outCapacity < 0 ||
        static_cast<std::size_t>(outCapacity) < out.size())
        return 4;
    std::memcpy(outBuffer, out.data(), out.size());
    return 0;
}

std::uint32_t ContentMaxOrdinal(const ck2net::Ck2NetKindDesc& kind, void* registry) {
    if (registry == nullptr)
        return 0;
    // The id is read at the width the ctor stores it: minor_title writes a short at +0x2bc, and the
    // two bytes beside it (+0x2be/+0x2bf) are is_voter/is_offmap_holder, not part of the ordinal.
    const std::size_t width = kind.idWidth != 0 ? kind.idWidth : sizeof(std::uint32_t);
    auto* begin = *reinterpret_cast<unsigned char**>(
        static_cast<unsigned char*>(registry) + kind.registry.begin);
    auto* end = *reinterpret_cast<unsigned char**>(
        static_cast<unsigned char*>(registry) + kind.registry.end);
    std::uint32_t maximum = 0;
    for (unsigned char* cursor = begin; cursor != nullptr && cursor < end; cursor += 8) {
        auto* object = *reinterpret_cast<void**>(cursor);
        if (object == nullptr)
            continue;
        std::uint32_t value = 0;
        std::memcpy(&value, static_cast<unsigned char*>(object) + kind.idField, width);
        if (value > maximum)
            maximum = value;
    }
    return maximum;
}

// The objective loader's after-insert fan-out (0x14036BE20#L556-L633): choose the category pair
// by the block-name prefix before '_' (plot/faction/focus, else Ambition), insert the hash
// (FUN_14017C680) and push the vector (FUN_1400B21E0) into that pair, set the category flag
// (+0x888 plot, +0x889 faction, +0x88a focus, +0x88b ambition) and write the per-category
// ordinal index at +0x398.
void ContentAfterInsertObjective(const ck2net::Ck2NetKindDesc& kind, void* registry,
                                 void* object) {
    if (registry == nullptr || object == nullptr) return;
    auto* manager = static_cast<unsigned char*>(registry);
    auto* objective = static_cast<unsigned char*>(object);
    const std::string name = ReadContentObjectString(object, kind.nameOffset);
    const std::size_t prefix = name.find('_');
    const std::string head = prefix == std::string::npos ? name : name.substr(0, prefix);
    std::size_t pairOffset = 0x00;
    std::size_t flagOffset = 0x88b;
    if (head == "plot") {
        pairOffset = 0x28;
        flagOffset = 0x888;
    } else if (head == "faction") {
        pairOffset = 0x50;
        flagOffset = 0x889;
    } else if (head == "focus") {
        pairOffset = 0x78;
        flagOffset = 0x88a;
    }
    auto insertHash = reinterpret_cast<void(__cdecl*)(void*, void*)>(
        ContentResolveId(kind.insert.helper));
    auto push = reinterpret_cast<void(__cdecl*)(void*, void*)>(
        ContentResolveId(kind.insert.push));
    if (insertHash != nullptr) insertHash(manager + pairOffset, object);
    if (push != nullptr) {
        void* value = object;
        push(manager + pairOffset + 0x10, &value);
    }
    objective[flagOffset] = 1;
    unsigned char* begin = nullptr;
    unsigned char* end = nullptr;
    std::memcpy(&begin, manager + pairOffset + 0x10, sizeof(begin));
    std::memcpy(&end, manager + pairOffset + 0x18, sizeof(end));
    std::int32_t ordinal = 0;
    if (begin != nullptr && end != nullptr && end >= begin)
        ordinal = static_cast<std::int32_t>((end - begin) / 8) - 1;
    std::memcpy(objective + kind.idField, &ordinal, sizeof(ordinal));
}

void ContentAfterInsertOffmapPower(const ck2net::Ck2NetKindDesc& kind, void* registry,
                                   void* object, bool existing) {
    (void)kind;
    (void)existing;
    if (object == nullptr) return;
    // The two after-load passes the engine ran before the append window: FUN_1408A18B0 resolves
    // holder_title/governor_title pointers at +0x10/+0x18 (id 15558, per object) and FUN_1408A2410
    // resolves the government pointer at +0x488 over the whole vector (id 15562). Re-run them
    // when the ids resolve; otherwise the pointers stay at the engine sentinels.
    if (auto* titlePass = reinterpret_cast<void(__cdecl*)(void*)>(ContentResolveId(15558))) {
        __try {
            titlePass(object);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }
    if (registry != nullptr) {
        if (auto* governmentPass =
                reinterpret_cast<void(__cdecl*)(void*)>(ContentResolveId(15562))) {
            __try {
                governmentPass(registry);
            } __except (EXCEPTION_EXECUTE_HANDLER) {
            }
        }
    }
}

void ContentLog(int level, const char* line) { Log(level, "%s", line); }

namespace {

// DAT_141665E68 holds the heap vector of providers (0x140808EE0#L31-L37); the vector object is
// what the loader appends to. A harness has no image, so it hands the vector itself.
void* DefinedTextRegistry() {
#if defined(CK2NET_TEST_SEAMS)
    if (g_definedTextRegistryOverride != nullptr) return g_definedTextRegistryOverride;
    // A harness that pointed ContentResolveRva at some other kind's stand-in registry has not
    // supplied the localisation vector: answer null rather than read that registry as the cell.
    if (g_contentRegistryOverride != nullptr) return nullptr;
#endif
    auto* cell = static_cast<void**>(ContentResolveRva(kDefinedTextRegistryRva));
    return cell != nullptr ? *cell : nullptr;
}

// A std::string the engine will own: the loader's inline provider init sets capacity 15 and size 0
// before it assigns (0x140463530#L222-L237), and the entry ctor does the same. Assigning through
// the engine's own std::string::assign keeps the allocation on the engine's CRT.
void DefinedTextInitText(void* assign, void* text, const char* value) {
    auto fn = reinterpret_cast<void(__cdecl*)(void*, const char*, std::size_t)>(assign);
    auto* bytes = static_cast<unsigned char*>(text);
    std::memset(bytes, 0, 0x20);
    const std::size_t capacity = 15;
    std::memcpy(bytes + 0x18, &capacity, sizeof(capacity));
    fn(bytes, value, std::strlen(value));
}

// The entry's trigger is a clause the port builds from its own trigger body - the same factory
// decisions and events use - and it joins the trigger block's children at entry+0x40.
void* MakeDefinedTextTrigger(const char* name, void* body, void* state) {
    unsigned char token[ck2net::kTokenRecordSize] = {};
    const std::int32_t unknownKind = ck2net::kUnknownWordKind;
    std::memcpy(token, &unknownKind, sizeof(unknownKind));
    std::snprintf(reinterpret_cast<char*>(token) + sizeof(unknownKind),
                  ck2net::kTokenRecordSize - sizeof(unknownKind), "%s", name);
    return MakeDecisionClause(name, CK2NET_CLAUSE_TRIGGER, body, state, token);
}

// One built callback entry. The engine entry carries marker as its localisation_key so the
// evaluator detour recognises the chosen entry from the string the trampoline returns.
struct DefinedTextCallbackRecord {
    std::string marker;
    std::string modId;
    std::string name;
    void* body = nullptr;
    void* state = nullptr;
    void* provider = nullptr;
    bool fallback = false;
};

std::vector<DefinedTextCallbackRecord> g_definedTextCallbacks;
std::size_t g_definedTextCallbackSerial = 0;

std::string NextDefinedTextMarker() {
    ++g_definedTextCallbackSerial;
    return "__ck2net_defined_text_cb_" + std::to_string(g_definedTextCallbackSerial) + "__";
}

const DefinedTextCallbackRecord* FindDefinedTextCallback(const std::string& marker) {
    if (marker.empty()) return nullptr;
    for (const DefinedTextCallbackRecord& record : g_definedTextCallbacks) {
        if (record.marker == marker) return &record;
    }
    return nullptr;
}

// Reads a 0x20-byte MSVC std::string the engine owns (size at +0x10, capacity at +0x18).
bool ReadDefinedTextString(const void* text, std::string& out) {
    out.clear();
    if (text == nullptr) return false;
    __try {
        const auto* bytes = static_cast<const unsigned char*>(text);
        std::size_t size = 0;
        std::size_t capacity = 0;
        std::memcpy(&size, bytes + 0x10, sizeof(size));
        std::memcpy(&capacity, bytes + 0x18, sizeof(capacity));
        if (size > 0x100000u || capacity > 0x100000u || size > capacity) return false;
        if (capacity < 16) {
            if (size > 15) return false;
            out.assign(reinterpret_cast<const char*>(bytes), size);
            return true;
        }
        const char* heap = nullptr;
        std::memcpy(&heap, bytes, sizeof(heap));
        if (heap != nullptr && size > 0) out.assign(heap, size);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out.clear();
        return false;
    }
}

void* ReadDefinedTextPointer(const void* base, std::size_t offset) {
    if (base == nullptr) return nullptr;
    void* value = nullptr;
    __try {
        value = *reinterpret_cast<void* const*>(static_cast<const unsigned char*>(base) + offset);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        value = nullptr;
    }
    return value;
}

bool AssignDefinedTextString(void* text, const std::string& value) {
    if (text == nullptr) return false;
    AssignFn assign = g_assign;
    if (assign == nullptr) {
        assign = reinterpret_cast<AssignFn>(ContentResolveId(kIdContentStringAssign));
    }
    if (assign == nullptr) return false;
    __try {
        assign(text, value.data(), value.size());
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}

// The scope character is the slot every clause's resolveScope reads; the null-character singleton
// DAT_141666C80 is an empty scope, passed to the callback as a null handle.
void* DefinedTextScopeCharacter(void* context) {
    if (context == nullptr) return nullptr;
    void* slot = ReadDefinedTextPointer(context, 0x48);
    if (slot == nullptr) return nullptr;
    void* nullCharacter = ReadDefinedTextPointer(g_definedTextNullCharacterCell, 0);
    return slot == nullCharacter ? nullptr : slot;
}

bool InvokeDefinedTextCallback(const DefinedTextCallbackRecord& record, void* character,
                               std::string& answer) {
    if (record.body == nullptr) return false;
    const char* text = nullptr;
    auto body = reinterpret_cast<DefinedTextTextFn>(record.body);
    __try {
        text = body(character, record.state);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        text = nullptr;
    }
    if (text == nullptr) return false;
    __try {
        answer.assign(text);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        answer.clear();
        return false;
    }
    return true;
}

// A failed callback behaves like a failed clause: the provider's fallback text answers, or an
// empty string when there is none (or the fallback callback itself fails). An assignment that
// does not land counts as a failure too, so the marker key never survives in out.
bool ApplyDefinedTextFallback(void* provider, const DefinedTextCallbackRecord& failed,
                              void* character, void* out) {
    if (provider != nullptr) {
        void* fallback = ReadDefinedTextPointer(provider, kDefinedTextFallbackOffset);
        if (fallback != nullptr) {
            const std::string fallbackKey =
                ReadContentObjectString(fallback, kDefinedTextKeyOffset);
            const DefinedTextCallbackRecord* fallbackRecord =
                FindDefinedTextCallback(fallbackKey);
            if (fallbackRecord != nullptr) {
                if (!failed.fallback && fallbackRecord->marker != failed.marker) {
                    std::string answer;
                    if (InvokeDefinedTextCallback(*fallbackRecord, character, answer) &&
                        AssignDefinedTextString(out, answer)) {
                        return true;
                    }
                }
                return AssignDefinedTextString(out, "");
            }
            if (!fallbackKey.empty() && AssignDefinedTextString(out, fallbackKey)) {
                return true;
            }
        }
    }
    return AssignDefinedTextString(out, "");
}

bool DefinedTextProviderExists(void* registry, const std::string& name) {
    if (registry == nullptr) return false;
    auto** begin = *reinterpret_cast<void***>(registry);
    auto** end = *reinterpret_cast<void***>(static_cast<unsigned char*>(registry) + 8);
    if (begin == nullptr || end == nullptr) return false;
    for (auto** cursor = begin; cursor < end; ++cursor) {
        if (*cursor == nullptr) continue;
        if (ReadContentObjectString(*cursor, kDefinedTextNameOffset) == name) return true;
    }
    return false;
}

unsigned char RecordDefinedText(PendingDefinedTextRegistration&& pending, int entryCount) {
    const std::string name = pending.name;
    const std::string modId = pending.modId;
    for (const PendingDefinedTextRegistration& existing : g_pendingDefinedTexts) {
        if (existing.name == pending.name) {
            Log(2, "defined_text '%s' (mod '%s') is already declared by this build - one line, "
                   "refused",
                name.c_str(), modId.c_str());
            return 0;
        }
    }
    Log(0, "defined_text '%s' (mod '%s'): %d entr%s recorded for the append window (fallback "
           "%s, random %s)",
        name.c_str(), modId.c_str(), entryCount, entryCount == 1 ? "y" : "ies",
        pending.fallback.empty() ? (pending.fallbackBody != nullptr ? "callback" : "none")
                                 : pending.fallback.c_str(),
        pending.random ? "yes" : "no");
    g_pendingDefinedTexts.push_back(std::move(pending));
    NoteContentRecorded(modId.c_str(), "defined_text", name.c_str());
    return 1;
}

struct LocalDefinedTextCallback {
    std::string marker;
    void* body = nullptr;
    void* state = nullptr;
    bool fallback = false;
};

}  // namespace

void* __cdecl DefinedTextEvaluateDetour(void* provider, void* out, void* context) {
    DefinedTextEvaluateFn original = g_definedTextEvaluateOriginal;
    if (original == nullptr) {
        if (!g_definedTextEvaluateMissingLogged) {
            g_definedTextEvaluateMissingLogged = true;
            Log(2, "defined_text: the evaluator detour has no trampoline - callback text is "
                   "refused and the call is not forwarded");
        }
        return out;
    }
    void* result = original(provider, out, context);
    std::string selected;
    if (!ReadDefinedTextString(out, selected)) return result;
    const DefinedTextCallbackRecord* record = FindDefinedTextCallback(selected);
    if (record == nullptr) return result;
    void* character = DefinedTextScopeCharacter(context);
    std::string answer;
    if (!InvokeDefinedTextCallback(*record, character, answer) ||
        !AssignDefinedTextString(out, answer)) {
        ApplyDefinedTextFallback(provider, *record, character, out);
    }
    return result;
}

bool BuildDefinedTextEngine() {
    g_definedTextEvaluateWired = false;
    g_definedTextEvaluateOriginal = nullptr;
    std::uintptr_t evaluate = 0;
    if (!ResolveId(kIdDefinedTextEvaluate, "the defined_text evaluator", evaluate)) {
        Log(1, "defined_text: the evaluator (id 8825, 0x140462f60) did not resolve - callback "
               "text is refused; literal and localisation-key text still work");
        return false;
    }
    std::uintptr_t nullCell = 0;
    if (ResolveId(kIdNullCharacterCell, "the null-character cell", nullCell)) {
        g_definedTextNullCharacterCell = reinterpret_cast<void*>(nullCell);
    }
    if (g_trampoline == nullptr ||
        !g_trampoline->InstallByID(g_handle, kIdDefinedTextEvaluate,
                                   reinterpret_cast<void*>(&DefinedTextEvaluateDetour),
                                   &g_definedTextEvaluateHook)) {
        Log(2, "defined_text: the evaluator detour at id %llu (0x140462f60) was refused - "
               "callback text is refused; literal and localisation-key text still work",
            static_cast<unsigned long long>(kIdDefinedTextEvaluate));
        return false;
    }
    g_definedTextEvaluateOriginal = reinterpret_cast<DefinedTextEvaluateFn>(
        g_definedTextEvaluateHook.trampoline);
    if (g_definedTextEvaluateOriginal == nullptr) {
        Log(2, "defined_text: the evaluator detour installed without a trampoline - callback "
               "text is refused and the hook is uninstalled");
        if (g_trampoline->Uninstall != nullptr) {
            g_trampoline->Uninstall(g_handle, &g_definedTextEvaluateHook);
        }
        g_definedTextEvaluateHook = ck2se::HookHandle{};
        return false;
    }
    g_definedTextEvaluateWired = true;
    Log(0, "detour installed: defined_text evaluator 0x%llx (id %llu), trampoline %p",
        static_cast<unsigned long long>(evaluate),
        static_cast<unsigned long long>(kIdDefinedTextEvaluate), g_definedTextEvaluateOriginal);
    return true;
}

void DefinedTextClearCallbacks() {
    g_definedTextCallbacks.clear();
    g_definedTextCallbackSerial = 0;
}

unsigned char __cdecl TableRegisterDefinedText(const char* kind, const char* modId,
                                               const char* name,
                                               const DefinedTextEntrySpec* entries,
                                               int entryCount, const char* fallbackKey,
                                               unsigned char random) {
    if (kind == nullptr || kind[0] == '\0' || std::strcmp(kind, "defined_text") != 0) {
        Log(2, "a defined_text registration named the kind '%s' - this entry registers "
               "defined_text only, refused",
            kind != nullptr ? kind : "?");
        return 0;
    }
    if (name == nullptr || name[0] == '\0') {
        Log(2, "a defined_text provider was registered without a name - refused");
        return 0;
    }
    if (modId == nullptr || modId[0] == '\0') {
        Log(2, "defined_text '%s' was registered outside a mod's Configure - refused", name);
        return 0;
    }
    NoteContentDeclared(modId, "defined_text", name);
    if (entryCount < 0 || (entryCount > 0 && entries == nullptr)) {
        Log(2, "defined_text '%s' (mod '%s') was registered with no entry array - refused", name,
            modId);
        return 0;
    }
    for (int index = 0; index < entryCount; ++index) {
        const DefinedTextEntrySpec& entry = entries[index];
        if (entry.localisationKey == nullptr || entry.localisationKey[0] == '\0') {
            Log(2, "defined_text '%s' (mod '%s') refused: entry %d has no localisation key", name,
                modId, index + 1);
            return 0;
        }
        if ((entry.triggerBody == nullptr) != (entry.triggerState == nullptr)) {
            Log(2, "defined_text '%s' (mod '%s') refused: entry %d needs a trigger body and its "
                   "state",
                name, modId, index + 1);
            return 0;
        }
        if (entry.reserved != 0) {
            Log(2, "defined_text '%s' (mod '%s') refused: entry %d carries a non-zero reserved "
                   "word",
                name, modId, index + 1);
            return 0;
        }
    }

    PendingDefinedTextRegistration pending;
    pending.modId = modId;
    pending.name = name;
    pending.random = random != 0;
    if (fallbackKey != nullptr) pending.fallback = fallbackKey;
    pending.entries.reserve(static_cast<std::size_t>(entryCount));
    for (int index = 0; index < entryCount; ++index) {
        PendingDefinedTextEntry entry;
        entry.key = entries[index].localisationKey;
        entry.triggerBody = entries[index].triggerBody;
        entry.triggerState = entries[index].triggerState;
        entry.weight = entries[index].weight;
        pending.entries.push_back(std::move(entry));
    }
    return RecordDefinedText(std::move(pending), entryCount);
}

unsigned char __cdecl TableRegisterDefinedTextV2(
    const char* kind, const char* modId, const char* name, const DefinedTextEntrySpecV2* entries,
    int entryCount, const char* fallbackText, void* fallbackBody, void* fallbackState,
    unsigned char random) {
    if (kind == nullptr || kind[0] == '\0' || std::strcmp(kind, "defined_text") != 0) {
        Log(2, "a defined_text registration named the kind '%s' - this entry registers "
               "defined_text only, refused",
            kind != nullptr ? kind : "?");
        return 0;
    }
    if (name == nullptr || name[0] == '\0') {
        Log(2, "a defined_text provider was registered without a name - refused");
        return 0;
    }
    if (modId == nullptr || modId[0] == '\0') {
        Log(2, "defined_text '%s' was registered outside a mod's Configure - refused", name);
        return 0;
    }
    NoteContentDeclared(modId, "defined_text", name);
    if (entryCount < 0 || (entryCount > 0 && entries == nullptr)) {
        Log(2, "defined_text '%s' (mod '%s') was registered with no entry array - refused", name,
            modId);
        return 0;
    }
    bool usesCallback = false;
    for (int index = 0; index < entryCount; ++index) {
        const DefinedTextEntrySpecV2& entry = entries[index];
        const bool hasText = entry.text != nullptr && entry.text[0] != '\0';
        const bool hasBody = entry.textBody != nullptr;
        const bool hasState = entry.textState != nullptr;
        if (hasBody != hasState) {
            Log(2, "defined_text '%s' (mod '%s') refused: entry %d needs a text callback body "
                   "and its state",
                name, modId, index + 1);
            return 0;
        }
        if (hasBody && hasText) {
            Log(2, "defined_text '%s' (mod '%s') refused: entry %d names both text and a text "
                   "callback",
                name, modId, index + 1);
            return 0;
        }
        if (!hasBody && !hasText) {
            if (entry.text != nullptr) {
                Log(2, "defined_text '%s' (mod '%s') refused: entry %d has an empty static text "
                       "string and no text callback",
                    name, modId, index + 1);
            } else {
                Log(2, "defined_text '%s' (mod '%s') refused: entry %d has neither text nor a text "
                       "callback",
                    name, modId, index + 1);
            }
            return 0;
        }
        if (hasBody) usesCallback = true;
        if ((entry.triggerBody == nullptr) != (entry.triggerState == nullptr)) {
            Log(2, "defined_text '%s' (mod '%s') refused: entry %d needs a trigger body and its "
                   "state",
                name, modId, index + 1);
            return 0;
        }
        if (entry.reserved != 0) {
            Log(2, "defined_text '%s' (mod '%s') refused: entry %d carries a non-zero reserved "
                   "word",
                name, modId, index + 1);
            return 0;
        }
    }
    if ((fallbackBody == nullptr) != (fallbackState == nullptr)) {
        Log(2, "defined_text '%s' (mod '%s') refused: the fallback needs a text callback body "
               "and its state",
            name, modId);
        return 0;
    }
    const bool fallbackHasText = fallbackText != nullptr && fallbackText[0] != '\0';
    if (fallbackBody != nullptr && fallbackHasText) {
        Log(2, "defined_text '%s' (mod '%s') refused: the fallback names both text and a text "
               "callback",
            name, modId);
        return 0;
    }
    if (fallbackBody != nullptr) usesCallback = true;
    if (usesCallback && !g_definedTextEvaluateWired) {
        Log(2, "defined_text '%s' (mod '%s') refused: a text callback needs the evaluator "
               "detour, which is not wired in this load",
            name, modId);
        return 0;
    }

    PendingDefinedTextRegistration pending;
    pending.modId = modId;
    pending.name = name;
    pending.random = random != 0;
    if (fallbackText != nullptr) pending.fallback = fallbackText;
    pending.fallbackBody = fallbackBody;
    pending.fallbackState = fallbackState;
    pending.entries.reserve(static_cast<std::size_t>(entryCount));
    for (int index = 0; index < entryCount; ++index) {
        PendingDefinedTextEntry entry;
        if (entries[index].textBody != nullptr) {
            entry.textBody = entries[index].textBody;
            entry.textState = entries[index].textState;
        } else {
            entry.key = entries[index].text;
        }
        entry.triggerBody = entries[index].triggerBody;
        entry.triggerState = entries[index].triggerState;
        entry.weight = entries[index].weight;
        pending.entries.push_back(std::move(entry));
    }
    return RecordDefinedText(std::move(pending), entryCount);
}

void BuildDefinedTexts() {
    if (g_pendingDefinedTexts.empty()) return;

    void* registry = DefinedTextRegistry();
    if (registry == nullptr) {
        Log(2, "defined_text: the provider vector is not in this process (a host that is not the "
               "game owns no localisation registry) - nothing of this kind is built");
        return;
    }
    void* assign = ContentResolveId(kIdContentStringAssign);
    auto entryCtor = reinterpret_cast<void*(__cdecl*)(void*)>(
        ContentResolveId(kIdDefinedTextEntryCtor));
#if defined(CK2NET_TEST_SEAMS)
    void* providerWord = g_definedTextProviderVtableOverride;
    void* entryWord = g_definedTextEntryVtableOverride;
#else
    void* providerWord = nullptr;
    void* entryWord = nullptr;
#endif
    if (providerWord == nullptr) providerWord = ContentResolveRva(kDefinedTextProviderVtableRva);
    if (entryWord == nullptr) entryWord = ContentResolveRva(kDefinedTextEntryVtableRva);
    if (assign == nullptr || entryCtor == nullptr || g_pushBack == nullptr ||
        g_clause == nullptr || providerWord == nullptr || entryWord == nullptr) {
        Log(2, "defined_text: a builder dependency did not resolve (string %d, entry ctor %d, "
               "push_back %d, clause class %d, provider class %d, entry class %d) - nothing of "
               "this kind is built",
            assign != nullptr ? 1 : 0, entryCtor != nullptr ? 1 : 0, g_pushBack != nullptr ? 1 : 0,
            g_clause != nullptr ? 1 : 0, providerWord != nullptr ? 1 : 0,
            entryWord != nullptr ? 1 : 0);
        return;
    }

    for (const PendingDefinedTextRegistration& pending : g_pendingDefinedTexts) {
        bool usesCallback = pending.fallbackBody != nullptr;
        for (const PendingDefinedTextEntry& entry : pending.entries) {
            if (entry.textBody != nullptr) usesCallback = true;
        }
        if (usesCallback && !g_definedTextEvaluateWired) {
            Log(2, "defined_text '%s' (mod '%s'): a text callback needs the evaluator detour, "
                   "which is not wired in this load - the provider is not appended",
                pending.name.c_str(), pending.modId.c_str());
            continue;
        }
        if (DefinedTextProviderExists(registry, pending.name)) {
            Log(2, "defined_text '%s' (mod '%s'): a provider with this name is already in the "
                   "localisation registry - refused",
                pending.name.c_str(), pending.modId.c_str());
            continue;
        }
        auto* provider = static_cast<unsigned char*>(ContentAllocate(kDefinedTextProviderSize));
        if (provider == nullptr) {
            Log(2, "defined_text '%s' (mod '%s'): no memory for the %zu byte object - nothing "
                   "built",
                pending.name.c_str(), pending.modId.c_str(), kDefinedTextProviderSize);
            continue;
        }
        // The loader's inline sequence (0x140463530#L208-L216): vtable, class word, the name
        // string, then the three members the block handler fills.
        std::memset(provider, 0, kDefinedTextProviderSize);
        std::memcpy(provider, &providerWord, sizeof(providerWord));
        const std::uint32_t stamp = kDefinedTextClassWord;
        std::memcpy(provider + 0x08, &stamp, sizeof(stamp));
        DefinedTextInitText(assign, provider + kDefinedTextNameOffset, pending.name.c_str());

        bool complete = true;
        std::vector<LocalDefinedTextCallback> localCallbacks;
        for (const PendingDefinedTextEntry& entry : pending.entries) {
            auto* object = static_cast<unsigned char*>(ContentAllocate(kDefinedTextEntrySize));
            if (object == nullptr) {
                complete = false;
                break;
            }
            entryCtor(object);
            if (*reinterpret_cast<void**>(object) != entryWord) {
                Log(2, "defined_text '%s' (mod '%s'): the entry constructor did not produce the "
                       "resolved class (got %p, expected %p) - the provider is not appended",
                    pending.name.c_str(), pending.modId.c_str(), *reinterpret_cast<void**>(object),
                    entryWord);
                complete = false;
                break;
            }
            std::string key = entry.key;
            if (entry.textBody != nullptr) {
                key = NextDefinedTextMarker();
                LocalDefinedTextCallback callback;
                callback.marker = key;
                callback.body = entry.textBody;
                callback.state = entry.textState;
                callback.fallback = false;
                localCallbacks.push_back(std::move(callback));
            }
            const std::string label = key;
            DefinedTextInitText(assign, object + kDefinedTextKeyOffset, key.c_str());
            std::memcpy(object + kDefinedTextWeightBaseOffset, &entry.weight, sizeof(entry.weight));
            if (entry.triggerBody != nullptr) {
                void* clause =
                    MakeDefinedTextTrigger(pending.name.c_str(), entry.triggerBody,
                                           entry.triggerState);
                if (clause == nullptr) {
                    Log(2, "defined_text '%s' (mod '%s'): entry '%s' trigger could not be built "
                           "as a clause - the provider is not appended",
                        pending.name.c_str(), pending.modId.c_str(), label.c_str());
                    complete = false;
                    break;
                }
                void* child = clause;
                g_pushBack(object + kDefinedTextTriggerOffset + kBlockChildrenOffset, &child);
                if (!VectorHas(object + kDefinedTextTriggerOffset + kBlockChildrenOffset, clause)) {
                    DestroyDecisionClause(clause);
                    Log(2, "defined_text '%s' (mod '%s'): entry '%s' trigger was not appended to "
                           "its block - the provider is not appended",
                        pending.name.c_str(), pending.modId.c_str(), label.c_str());
                    complete = false;
                    break;
                }
            }
            void* value = object;
            g_pushBack(provider + kDefinedTextEntryVectorOffset, &value);
            if (!VectorHas(provider + kDefinedTextEntryVectorOffset, object)) {
                Log(2, "defined_text '%s' (mod '%s'): entry '%s' was not appended to the provider "
                       "- the provider is not appended",
                    pending.name.c_str(), pending.modId.c_str(), label.c_str());
                complete = false;
                break;
            }
        }

        const bool hasFallback =
            !pending.fallback.empty() || pending.fallbackBody != nullptr;
        if (complete && hasFallback) {
            auto* fallback = static_cast<unsigned char*>(ContentAllocate(kDefinedTextEntrySize));
            if (fallback == nullptr) {
                complete = false;
            } else {
                entryCtor(fallback);
                std::string fallbackKey = pending.fallback;
                if (pending.fallbackBody != nullptr) {
                    fallbackKey = NextDefinedTextMarker();
                    LocalDefinedTextCallback callback;
                    callback.marker = fallbackKey;
                    callback.body = pending.fallbackBody;
                    callback.state = pending.fallbackState;
                    callback.fallback = true;
                    localCallbacks.push_back(std::move(callback));
                }
                DefinedTextInitText(assign, fallback + kDefinedTextKeyOffset,
                                    fallbackKey.c_str());
                std::memcpy(provider + kDefinedTextFallbackOffset, &fallback, sizeof(fallback));
            }
        }
        if (complete) {
            // use_first_valid is the inversion of Random: Random = true is the engine default
            // (+0x50 = 0), Random = false is the .txt's use_first_valid = yes (+0x50 = 1).
            provider[kDefinedTextUseFirstValidOffset] = pending.random ? 0 : 1;
            void* value = provider;
            g_pushBack(registry, &value);
            if (!VectorHas(registry, provider)) {
                Log(2, "defined_text '%s' (mod '%s'): the provider was not appended to the "
                       "registry - nothing of this kind is built",
                    pending.name.c_str(), pending.modId.c_str());
                complete = false;
            }
        }
        if (complete) {
            for (const LocalDefinedTextCallback& callback : localCallbacks) {
                DefinedTextCallbackRecord record;
                record.marker = callback.marker;
                record.modId = pending.modId;
                record.name = pending.name;
                record.body = callback.body;
                record.state = callback.state;
                record.provider = provider;
                record.fallback = callback.fallback;
                g_definedTextCallbacks.push_back(std::move(record));
            }
            NoteContentApplied(pending.modId.c_str(), "defined_text", pending.name.c_str());
            Log(0, "defined_text '%s' (mod '%s'): %zu entry(ies) built, fallback %s, "
                   "random %s",
                pending.name.c_str(), pending.modId.c_str(), pending.entries.size(),
                hasFallback ? "yes" : "none", pending.random ? "yes" : "no");
        } else {
            Log(2, "defined_text '%s' (mod '%s'): the provider is incomplete and was not "
                   "appended",
                pending.name.c_str(), pending.modId.c_str());
        }
    }
}

// Defined with the building registration below; ApplyContent calls it after the applier.
void AttachBuildingClauses();

static void ContentRecordApplied(const ck2net::Ck2NetKindDesc& kind, const char* modId,
                                 const char* name, std::int32_t id) {
    const char* canonical = CanonicalKindForDescriptor(kind.kind);
    NoteContentApplied(modId, canonical != nullptr ? canonical : kind.kind, name, id);
}

void ApplyContent() {
    const bool hasFields = !g_pendingContent.empty();
    const bool hasTexts = !g_pendingDefinedTexts.empty();
    const bool hasClauses =
        !g_pendingDefinitionClauses.empty() || !g_pendingLawClauses.empty() ||
        !g_pendingSuccessionVotingBlocks.empty() || !g_pendingSuccessionVotingStances.empty() ||
        !g_pendingContentWeightedBlocks.empty();
    const bool hasSprites = SpriteHasPending();
    if (!hasFields && !hasTexts && !hasClauses && !hasSprites)
        return;
    if (!hasFields && hasTexts && !hasClauses && !hasSprites &&
        DefinedTextRegistry() == nullptr) {
        // A host without the game's provider vector cannot build this kind. One refusal line, and
        // the window stays open so a host that later supplies the vector (a harness) can apply.
        BuildDefinedTexts();
        return;
    }
    if (g_contentApplied.exchange(true))
        return;

    ck2net::content::Host host{};
    host.kinds = ck2net::content::kKinds;
    host.kindCount = ck2net::content::kKindCount;
#if defined(CK2NET_TEST_SEAMS)
    if (g_contentKindsOverride != nullptr) {
        host.kinds = g_contentKindsOverride;
        host.kindCount = g_contentKindCountOverride;
    }
#endif
    host.engine.resolveId = &ContentResolveId;
    host.engine.resolveRva = &ContentResolveRva;
    host.engine.allocate = &ContentAllocate;
    host.engine.deallocate = &ContentDeallocate;
    host.engine.construct = &ContentConstruct;
    host.engine.prepare = &ContentPrepare;
    host.engine.insertHash = &ContentInsertHash;
    host.engine.insertVector = &ContentInsertVector;
    host.engine.finalise = &ContentFinalise;
    host.engine.finaliseCollection = &ContentFinaliseCollection;
    host.engine.afterInsert = &ContentAfterInsert;
    host.engine.linkParent = &ContentLinkParent;
    host.engine.writeField = &ContentWriteField;
    host.engine.findName = &ContentFindName;
    host.engine.maxOrdinal = &ContentMaxOrdinal;
// No reset: the engine discards the shipped objects too; a finaliser failure marks the kind partial.
    host.engine.reset = nullptr;
    host.engine.writeExistingBlock = &WriteDefinitionModifierBlock;
    host.engine.discardContent = &ContentDiscardContent;
    host.engine.applied = &ContentRecordApplied;
    host.log = &ContentLog;

    ck2net::content::Applier applier(host);
    for (const PendingContentDeclaration& stored : g_pendingContent) {
        std::vector<ck2net::content::DeclaredField> wire;
        wire.reserve(stored.fields.size());
        std::vector<std::vector<const char*>> itemPointers;
        itemPointers.reserve(stored.fields.size());
        for (const PendingContentField& field : stored.fields) {
            itemPointers.emplace_back();
            for (const std::string& item : field.items)
                itemPointers.back().push_back(item.c_str());
            ck2net::content::DeclaredField declared{};
            declared.field = field.field.c_str();
            declared.type = field.type;
            declared.integer = field.integer;
            declared.text = field.text.empty() ? nullptr : field.text.c_str();
            declared.items = itemPointers.back().empty() ? nullptr : itemPointers.back().data();
            declared.itemCount = static_cast<std::uint32_t>(itemPointers.back().size());
            wire.push_back(declared);
        }
        ck2net::content::Declaration declaration{};
        declaration.modId = stored.modId.c_str();
        declaration.name = stored.name.c_str();
        declaration.order = stored.order;
        declaration.hasOrder = stored.hasOrder ? 1 : 0;
        declaration.fields = wire.empty() ? nullptr : wire.data();
        declaration.fieldCount = static_cast<std::uint32_t>(wire.size());
        applier.Declare(stored.kind.c_str(), declaration);
    }

    const std::size_t appended = applier.ApplyAll();
    g_contentAppendRan.store(true, std::memory_order_release);
    g_contentAppendStates.clear();
    for (std::uint32_t index = 0; index < host.kindCount; ++index) {
        const ck2net::Ck2NetKindDesc* kind = host.kinds[index];
        if (kind == nullptr) continue;
        const ck2net::content::KindState state = applier.StateOf(kind->kind);
        ContentAppendKindState stored;
        std::snprintf(stored.kind, sizeof(stored.kind), "%s", kind->kind);
        stored.state = static_cast<int>(state);
        g_contentAppendStates.push_back(stored);
        if (state != ck2net::content::KindState::Appended &&
            state != ck2net::content::KindState::Partial)
            continue;
        const char* canonical = CanonicalKindForDescriptor(kind->kind);
        if (canonical == nullptr) continue;
        for (ContentLedgerItem& item : g_contentLedger) {
            if (item.stage < kContentStageRecorded) continue;
            if (std::strcmp(item.kind, canonical) == 0) item.stage = kContentStageApplied;
        }
    }
    // References to another definition in the same window resolve only after every kind has
    // appended; a deferred field on a refused kind is dropped with the kind.
    ContentResolveDeferredFields();
    Log(0, "content append: %zu kind(s) from %zu declaration(s)", appended,
        g_pendingContent.size());
    AttachBuildingClauses();
    AttachMinorTitleClauses();
    AttachJobTitleClauses();
    ApplyPendingLawClauses();
    ApplyPendingSuccessionVotingBlocks();
    ApplyPendingSuccessionVotingStances();
    ApplyPendingContentWeightedBlocks();
    ApplyPendingDefinitionClauses();
    BuildDefinedTexts();
    ApplyPendingSprites();
}


void __cdecl WorldCtorDetour() {
    ck2net::WorldEpochBump();
    WorldCtorFn original = g_worldCtorOriginal;
    if (original != nullptr) original();
}

bool InstallWorldEpoch() {
    if (g_worldCtorInstalled) return true;
    std::uintptr_t address = 0;
    if (!ResolveId(kIdWorldCtor, "the world constructor (the load epoch)", address))
        return false;
    if (g_trampoline == nullptr ||
        !g_trampoline->InstallByID(g_handle, kIdWorldCtor,
                                   reinterpret_cast<void*>(&WorldCtorDetour),
                                   &g_worldCtorHook)) {
        Log(2, "the world constructor (id %llu) could not be hooked - a load epoch is not "
               "available, so the world id set stays unwired rather than reusing a stale "
               "array across a save/load",
            static_cast<unsigned long long>(kIdWorldCtor));
        return false;
    }
    g_worldCtorOriginal = ck2se::hook_original<WorldCtorFn>(g_worldCtorHook);
    g_worldCtorInstalled = true;
    Log(0, "detour installed: world constructor 0x%llx (id %llu), the load epoch",
        static_cast<unsigned long long>(address),
        static_cast<unsigned long long>(kIdWorldCtor));
    return true;
}

void ContentAfterConfigure() {
    g_contentConfigured.store(true, std::memory_order_release);
    if (g_contentApplied.load(std::memory_order_acquire))
        return;
    if (g_contentWindowFired.load(std::memory_order_acquire)) {
        ApplyContent();
        return;
    }
    if (!g_contentWindowInstalled) {
        Log(1, "content append: the window detour is not installed; applying after "
               "Configure");
        ApplyContent();
    }
}

namespace {

// Manifest append-state codes (GET /game/content): 0 kind registered directly, 1 the content
// append has not run, 2 appended, 3 refused, 4 partial (objects appended, finaliser failed),
// 5 append ran with nothing of that kind declared.
int ContentAppendStateCode(const ContentKindDef& def) {
    if (def.descriptor == nullptr) return 0;
    if (!g_contentAppendRan.load(std::memory_order_acquire)) return 1;
    for (const ContentAppendKindState& state : g_contentAppendStates) {
        if (std::strcmp(state.kind, def.descriptor) != 0) continue;
        if (state.state == static_cast<int>(ck2net::content::KindState::Appended)) return 2;
        if (state.state == static_cast<int>(ck2net::content::KindState::Refused)) return 3;
        if (state.state == static_cast<int>(ck2net::content::KindState::Partial)) return 4;
        return 5;
    }
    return 5;
}

struct ManifestItem {
    std::string name;
    int id = -1;
    int stage = kContentStageDeclared;
};

struct ManifestKind {
    std::size_t kindIndex = 0;
    int declared = 0;
    int recorded = 0;
    int applied = 0;
    int appendState = 0;
    std::vector<ManifestItem> items;
};

struct ManifestRange {
    std::string name;
    int base = 0;
    int next = 0;
    int kind = 0;  // 1 namespace, 2 event block
};

struct ManifestMod {
    std::string modId;
    std::vector<ManifestKind> kinds;
    std::vector<ManifestRange> ranges;
};

constexpr int kManifestHeaderBytes = 32;
constexpr int kManifestModBytes = 24;
constexpr int kManifestKindBytes = 32;
constexpr int kManifestItemBytes = 16;
constexpr int kManifestRangeBytes = 16;

}  // namespace

unsigned char __cdecl ReadContent(const char* kindUtf8, void* outBuffer, int outCapacity,
                                  int* outWrittenBytes) {
    if (outWrittenBytes != nullptr) *outWrittenBytes = 0;
    const bool filtered = kindUtf8 != nullptr && kindUtf8[0] != '\0';
    const int filterKind = filtered ? FindContentKindDef(kindUtf8) : -1;
    if (filtered && filterKind < 0) return 6;

    try {
        std::vector<std::string> modIds;
        for (const ContentLedgerItem& entry : g_contentLedger) {
            bool seen = false;
            for (const std::string& mod : modIds) {
                if (mod == entry.modId) {
                    seen = true;
                    break;
                }
            }
            if (!seen) modIds.emplace_back(entry.modId);
        }
        std::sort(modIds.begin(), modIds.end());

        std::vector<ManifestMod> mods;
        for (const std::string& modId : modIds) {
            ManifestMod mod;
            mod.modId = modId;
            for (std::size_t index = 0; index < kContentKindDefsCount; ++index) {
                if (filtered && static_cast<int>(index) != filterKind) continue;
                const ContentKindDef& def = kContentKindDefs[index];
                ManifestKind kind;
                kind.kindIndex = index;
                for (const ContentLedgerItem& entry : g_contentLedger) {
                    if (std::strcmp(entry.modId, modId.c_str()) != 0) continue;
                    if (std::strcmp(entry.kind, def.canonical) != 0) continue;
                    ManifestItem item;
                    item.name = entry.name;
                    item.id = entry.id;
                    item.stage = entry.stage;
                    kind.items.push_back(std::move(item));
                    ++kind.declared;
                    if (entry.stage >= kContentStageRecorded) ++kind.recorded;
                    if (entry.stage >= kContentStageApplied) ++kind.applied;
                }
                kind.appendState = ContentAppendStateCode(def);
                mod.kinds.push_back(std::move(kind));
            }

            for (const IdNamespace& range : g_idNamespaces) {
                if (std::strcmp(range.owner, modId.c_str()) != 0) continue;
                ManifestRange out;
                out.name = range.name;
                out.kind = 1;
                out.base = range.base;
                out.next = range.base;
                for (const EventRecord& event : g_events) {
                    if (event.id >= range.base && event.id < range.base + kNamespaceBlock &&
                        event.id + 1 > out.next)
                        out.next = event.id + 1;
                }
                mod.ranges.push_back(std::move(out));
            }
            for (const EventBlock& block : g_eventBlocks) {
                if (std::strcmp(block.modId, modId.c_str()) != 0) continue;
                ManifestRange out;
                out.name = block.modId;
                out.kind = 2;
                out.base = block.base;
                out.next = block.next;
                mod.ranges.push_back(std::move(out));
            }
            mods.push_back(std::move(mod));
        }

        int totalKinds = 0;
        int totalItems = 0;
        int totalRanges = 0;
        for (const ManifestMod& mod : mods) {
            totalKinds += static_cast<int>(mod.kinds.size());
            totalRanges += static_cast<int>(mod.ranges.size());
            for (const ManifestKind& kind : mod.kinds)
                totalItems += static_cast<int>(kind.items.size());
        }
        const std::size_t modsOffset = kManifestHeaderBytes;
        const std::size_t kindsOffset =
            modsOffset + static_cast<std::size_t>(mods.size()) * kManifestModBytes;
        const std::size_t itemsOffset =
            kindsOffset + static_cast<std::size_t>(totalKinds) * kManifestKindBytes;
        const std::size_t rangesOffset =
            itemsOffset + static_cast<std::size_t>(totalItems) * kManifestItemBytes;
        const std::size_t stringsOffset =
            rangesOffset + static_cast<std::size_t>(totalRanges) * kManifestRangeBytes;

        std::vector<unsigned char> bytes(stringsOffset, 0);
        auto putInt = [&bytes](std::size_t at, int value) {
            std::memcpy(bytes.data() + at, &value, sizeof(value));
        };
        auto putString = [&bytes](const char* text) -> int {
            const int at = static_cast<int>(bytes.size());
            const std::size_t length = text != nullptr ? std::strlen(text) : 0;
            if (length > 0) bytes.insert(bytes.end(), text, text + length);
            bytes.push_back(0);
            return at;
        };

        std::size_t kindCursor = kindsOffset;
        std::size_t itemCursor = itemsOffset;
        std::size_t rangeCursor = rangesOffset;
        for (std::size_t index = 0; index < mods.size(); ++index) {
            const ManifestMod& mod = mods[index];
            const std::size_t record = modsOffset + index * kManifestModBytes;
            putInt(record + 0, putString(mod.modId.c_str()));
            putInt(record + 4, static_cast<int>(mod.kinds.size()));
            putInt(record + 8, static_cast<int>(kindCursor));
            putInt(record + 12, static_cast<int>(mod.ranges.size()));
            putInt(record + 16, static_cast<int>(rangeCursor));
            putInt(record + 20, 0);
            for (const ManifestKind& kind : mod.kinds) {
                const std::size_t at = kindCursor;
                kindCursor += kManifestKindBytes;
                putInt(at + 0, putString(kContentKindDefs[kind.kindIndex].canonical));
                putInt(at + 4, kind.declared);
                putInt(at + 8, kind.recorded);
                putInt(at + 12, kind.applied);
                putInt(at + 16, static_cast<int>(kind.items.size()));
                putInt(at + 20, static_cast<int>(itemCursor));
                putInt(at + 24, kind.appendState);
                putInt(at + 28, 0);
                for (const ManifestItem& item : kind.items) {
                    putInt(itemCursor + 0, putString(item.name.c_str()));
                    putInt(itemCursor + 4, item.id);
                    putInt(itemCursor + 8, item.stage);
                    putInt(itemCursor + 12, 0);
                    itemCursor += kManifestItemBytes;
                }
            }
            for (const ManifestRange& range : mod.ranges) {
                putInt(rangeCursor + 0, putString(range.name.c_str()));
                putInt(rangeCursor + 4, range.base);
                putInt(rangeCursor + 8, range.next);
                putInt(rangeCursor + 12, range.kind);
                rangeCursor += kManifestRangeBytes;
            }
        }

        putInt(0, 1);
        putInt(4, kManifestHeaderBytes);
        putInt(8, static_cast<int>(mods.size()));
        putInt(12, static_cast<int>(modsOffset));
        putInt(16, g_contentConfigured.load(std::memory_order_acquire) ? 1 : 0);
        putInt(20, g_contentAppendRan.load(std::memory_order_acquire) ? 1 : 0);
        putInt(24, g_eventIndexRebuildRan.load(std::memory_order_acquire) ? 1 : 0);
        putInt(28, g_eventIndexDirty ? 1 : 0);

        const int required = static_cast<int>(bytes.size());
        if (outWrittenBytes != nullptr) *outWrittenBytes = required;
        if (outBuffer == nullptr || outCapacity < required) return 4;
        std::memcpy(outBuffer, bytes.data(), static_cast<std::size_t>(required));
        return 0;
    } catch (...) {
        return 5;
    }
}

unsigned char __cdecl ContentLookup(const char* kindUtf8, const char* nameUtf8, int* outId) {
    if (outId != nullptr) *outId = -1;
    if (kindUtf8 == nullptr || kindUtf8[0] == '\0' || nameUtf8 == nullptr ||
        nameUtf8[0] == '\0' || outId == nullptr)
        return 6;
    const int kindIndex = FindContentKindDef(kindUtf8);
    if (kindIndex < 0) return 6;
    const ContentKindDef& def = kContentKindDefs[kindIndex];

    bool pendingRow = false;
    for (std::size_t index = g_contentLedger.size(); index > 0; --index) {
        const ContentLedgerItem& item = g_contentLedger[index - 1];
        if (std::strcmp(item.kind, def.canonical) != 0) continue;
        if (std::strcmp(item.name, nameUtf8) != 0) continue;
        if (item.stage >= kContentStageApplied) {
            *outId = item.id;
            return 1;
        }
        // A later refused declaration leaves a declared/recorded row under the same name; it
        // must not shadow an earlier applied row.
        pendingRow = true;
    }
    const bool applied = g_contentApplied.load(std::memory_order_acquire);
    if (pendingRow) return applied ? 2 : 0;
    if (!applied) return 0;
    if (def.descriptor == nullptr) return 2;
    const ck2net::Ck2NetKindDesc* descriptor = ContentKindDesc(def.descriptor);
    if (descriptor == nullptr) return 2;
    void* registry = ContentResolveRegistry(*descriptor);
    if (registry == nullptr) return 2;
    void* object = ContentFindName(*descriptor, registry, nameUtf8);
    if (object == nullptr) return 2;
    std::int32_t id = -1;
    const std::uint32_t width = descriptor->idWidth != 0 ? descriptor->idWidth : 4u;
    if (descriptor->idField != 0 &&
        descriptor->idField + width <= descriptor->size && (width == 2u || width == 4u)) {
        const auto* bytes =
            static_cast<const unsigned char*>(object) + descriptor->idField;
        if (width == 2u) {
            std::uint16_t value = 0;
            std::memcpy(&value, bytes, sizeof(value));
            id = static_cast<std::int32_t>(value);
        } else {
            std::memcpy(&id, bytes, sizeof(id));
        }
    }
    *outId = id;
    return 1;
}

// --- game rules (ABI 182) and DLC (ABI 183) reads ---------------------------------------------

namespace {

constexpr std::size_t kMaxEngineString = 4096;
constexpr std::size_t kMaxRuleCount = 4096;
constexpr std::size_t kMaxRuleOptionCount = 1024;
constexpr std::size_t kMaxDlcCount = 1024;
constexpr std::size_t kMaxReadName = 256;
constexpr std::size_t kRuleRecordOptionsEndOffset = 0x20;
constexpr std::size_t kRuleDlcOffset = 0x50;
constexpr std::size_t kRuleActiveOffset = 0x89;
constexpr std::size_t kRuleOptionSize = 0x60;
constexpr std::size_t kRuleOptionIdOffset = 0x10;
constexpr std::size_t kRuleOptionTextOffset = 0x18;
constexpr std::size_t kRuleOptionDescOffset = 0x38;
constexpr std::size_t kRuleOptionAchievementsOffset = 0x58;
constexpr std::size_t kRuleOptionAltAchievementsOffset = 0x59;

struct EngineStringRaw {
    char inlineText[16];
    const char* heap;
    std::size_t size;
};

bool ReadEngineStringRaw(const void* object, std::size_t offset,
                         EngineStringRaw& out) noexcept {
    if (object == nullptr) return false;
    out.heap = nullptr;
    out.size = 0;
    __try {
        const auto* bytes = static_cast<const unsigned char*>(object) + offset;
        std::size_t size = 0;
        std::size_t capacity = 0;
        std::memcpy(&size, bytes + 0x10, sizeof(size));
        std::memcpy(&capacity, bytes + 0x18, sizeof(capacity));
        if (size > kMaxEngineString) return false;
        if (capacity < 16) {
            if (size > 15) return false;
            std::memcpy(out.inlineText, bytes, 16);
        } else {
            const char* heap = nullptr;
            std::memcpy(&heap, bytes, sizeof(heap));
            if (heap == nullptr) return false;
            out.heap = heap;
        }
        out.size = size;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool CopyEngineStringRaw(const EngineStringRaw& raw, char* buffer,
                         std::size_t capacity) noexcept {
    if (raw.size > capacity) return false;
    if (raw.size == 0) return true;
    __try {
        const char* text = raw.heap != nullptr ? raw.heap : raw.inlineText;
        std::memcpy(buffer, text, raw.size);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}

// MSVC std::string at object+offset: inline buffer when capacity < 16, else a heap pointer.
bool ReadEngineString(const void* object, std::size_t offset, std::string& out) {
    out.clear();
    EngineStringRaw raw{};
    if (!ReadEngineStringRaw(object, offset, raw)) return false;
    if (raw.size == 0) return true;
    char buffer[kMaxEngineString];
    if (!CopyEngineStringRaw(raw, buffer, sizeof(buffer))) return false;
    out.assign(buffer, raw.size);
    return true;
}

// The id -> interned name array 0x141667590 holds 0x1fffe cells (0x141667590..0x141767580).
// 0x141667588 is the STATIC table's last id (0x140C37A40#L120-L123); interning a new name gives
// static_max + 1 + dynamic count (0x140C37D50#L64-L65), bounded only by the token space 0x1fffd.
constexpr std::uint32_t kTokenSpaceMaxId = 0x1fffd;

bool TokenNameText(std::uint32_t token, std::string& out) {
    out.clear();
    const auto& engine = ck2net::character_host::g_engine;
    if (engine.tokenNameArray == nullptr) return false;
    const void* cell = nullptr;
    __try {
        if (token <= kTokenSpaceMaxId) {
            const auto* cells = reinterpret_cast<const std::uintptr_t*>(engine.tokenNameArray);
            cell = reinterpret_cast<const void*>(cells[token]);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    if (cell == nullptr) return false;
    return ReadEngineString(cell, 0, out);
}

// 0x140730F40 over the world's +0x530 game-rule state: the rule's selected option id, -1 none.
bool CallRuleSelected(void* manager, int ruleId, int& chosen) noexcept {
    const auto& engine = ck2net::character_host::g_engine;
    if (engine.gameRuleSelected == nullptr) return false;
    __try {
        chosen = reinterpret_cast<int(__cdecl*)(void*, int)>(engine.gameRuleSelected)(manager,
                                                                                       ruleId);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}

// 0x1408E4A20: the engine's own HasDlc over the name.
bool CallDlcPresentForName(const std::string& name, bool& active) noexcept {
    const auto& engine = ck2net::character_host::g_engine;
    if (engine.dlcPresent == nullptr) return false;
    __try {
        active = reinterpret_cast<unsigned char(__cdecl*)(const std::string*)>(
                     engine.dlcPresent)(&name) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}

void* DlcListHeader() noexcept {
#if defined(CK2NET_TEST_SEAMS)
    if (g_dlcListUnavailable) return nullptr;
    if (g_dlcListOverride != nullptr) return g_dlcListOverride;
#endif
    return ContentResolveRva(kDlcListRva);
}

struct GameRuleOptionRead {
    std::uint32_t id = 0;
    std::string name;
    std::string text;
    std::string desc;
    bool achievements = false;
    bool altStartAchievements = false;
};

struct GameRuleRead {
    std::string name;
    std::uint32_t ruleId = 0;
    std::string title;
    std::string dlc;
    int valueId = -1;
    int valueIndex = -1;
    std::string valueName;
    std::string valueText;
    bool active = false;
    std::vector<GameRuleOptionRead> options;
};

unsigned char CollectGameRules(const std::string& requested, std::vector<GameRuleRead>& out) {
    out.clear();
    const auto& engine = ck2net::character_host::g_engine;
    if (engine.gameRuleSelected == nullptr || engine.tokenNameArray == nullptr) {
        Log(2, "game rules: the selection reader (0x140730F40) or the token name array "
               "(0x141667590) is not resolved - GET /game/gamerules answers 503");
        return 5;
    }
    void* db = ContentResolveRva(ck2net::content::game_rule::kRegistryRva);
    if (db == nullptr) {
        Log(2, "game rules: the rule DB at main+0x%x is not in this module - GET /game/gamerules "
               "answers 503",
            static_cast<unsigned>(ck2net::content::game_rule::kRegistryRva));
        return 5;
    }
    void* world = nullptr;
    if (engine.worldPointerCell == nullptr ||
        !ck2net::character_host::SafeRead(engine.worldPointerCell, 0, world) ||
        world == nullptr) {
        Log(2, "game rules: the world pointer cell (0x141666CA0) is unresolved or no world is "
               "constructed - GET /game/gamerules answers 503");
        return 5;
    }
    void* manager = static_cast<unsigned char*>(world) + ck2net::kWorldGameRulesOffset;

    const unsigned char* begin = nullptr;
    const unsigned char* end = nullptr;
    if (!ck2net::character_host::SafeRead(db, ck2net::content::game_rule::kKind.registry.begin,
                                          begin) ||
        !ck2net::character_host::SafeRead(db, ck2net::content::game_rule::kKind.registry.end,
                                          end)) {
        Log(2, "game rules: the rule DB record vector at +0x%x/+0x%x could not be read",
            static_cast<unsigned>(ck2net::content::game_rule::kKind.registry.begin),
            static_cast<unsigned>(ck2net::content::game_rule::kKind.registry.end));
        return 5;
    }
    if (begin == nullptr && end == nullptr) return 0;
    if (begin == nullptr || end == nullptr || end < begin) {
        Log(2, "game rules: the rule DB record vector is inconsistent (begin %p, end %p)",
            static_cast<const void*>(begin), static_cast<const void*>(end));
        return 5;
    }
    const std::size_t span = static_cast<std::size_t>(end - begin);
    if (span % ck2net::content::game_rule::kSize != 0) {
        Log(2, "game rules: the rule DB vector span %zu is not a multiple of the %u-byte record",
            span, static_cast<unsigned>(ck2net::content::game_rule::kSize));
        return 5;
    }
    const std::size_t ruleCount = span / ck2net::content::game_rule::kSize;
    if (ruleCount > kMaxRuleCount) {
        Log(2, "game rules: the rule DB holds %zu records, over the %zu cap", ruleCount,
            kMaxRuleCount);
        return 5;
    }

    for (std::size_t index = 0; index < ruleCount; ++index) {
        const unsigned char* record = begin + index * ck2net::content::game_rule::kSize;
        GameRuleRead rule;
        if (!ck2net::character_host::SafeRead(record, ck2net::content::game_rule::kIdField,
                                              rule.ruleId)) {
            Log(2, "game rules: rule record %zu at %p could not be read", index,
                static_cast<const void*>(record));
            return 5;
        }
        if (!TokenNameText(rule.ruleId, rule.name) || rule.name.empty()) {
            Log(2, "game rules: rule record %zu has token id %u with no interned name in the "
                   "token id -> name array",
                index, static_cast<unsigned>(rule.ruleId));
            return 5;
        }
        if (!requested.empty() && rule.name != requested) continue;
        (void)ReadEngineString(record, ck2net::content::game_rule::kOffsetTitle, rule.title);
        (void)ReadEngineString(record, kRuleDlcOffset, rule.dlc);
        std::uint8_t activeByte = 0;
        if (!ck2net::character_host::SafeRead(record, kRuleActiveOffset, activeByte)) {
            Log(2, "game rules: rule id %u active byte at +0x%zx could not be read",
                static_cast<unsigned>(rule.ruleId), kRuleActiveOffset);
            return 5;
        }
        rule.active = activeByte != 0;

        const unsigned char* optionsBegin = nullptr;
        const unsigned char* optionsEnd = nullptr;
        if (!ck2net::character_host::SafeRead(
                record, ck2net::content::game_rule::kOffsetOptions, optionsBegin) ||
            !ck2net::character_host::SafeRead(record, kRuleRecordOptionsEndOffset,
                                              optionsEnd)) {
            Log(2, "game rules: rule id %u option vector header at +0x%x could not be read",
                static_cast<unsigned>(rule.ruleId),
                static_cast<unsigned>(ck2net::content::game_rule::kOffsetOptions));
            return 5;
        }
        std::size_t optionCount = 0;
        if (optionsBegin != nullptr || optionsEnd != nullptr) {
            if (optionsBegin == nullptr || optionsEnd == nullptr || optionsEnd < optionsBegin) {
                Log(2, "game rules: rule id %u option vector is inconsistent (begin %p, end %p)",
                    static_cast<unsigned>(rule.ruleId), static_cast<const void*>(optionsBegin),
                    static_cast<const void*>(optionsEnd));
                return 5;
            }
            const std::size_t optionSpan = static_cast<std::size_t>(optionsEnd - optionsBegin);
            if (optionSpan % kRuleOptionSize != 0) {
                Log(2, "game rules: rule id %u option vector span %zu is not a multiple of %zu",
                    static_cast<unsigned>(rule.ruleId), optionSpan, kRuleOptionSize);
                return 5;
            }
            optionCount = optionSpan / kRuleOptionSize;
            if (optionCount > kMaxRuleOptionCount) {
                Log(2, "game rules: rule id %u holds %zu options, over the %zu cap",
                    static_cast<unsigned>(rule.ruleId), optionCount, kMaxRuleOptionCount);
                return 5;
            }
        }

        rule.options.reserve(optionCount);
        for (std::size_t optionIndex = 0; optionIndex < optionCount; ++optionIndex) {
            const unsigned char* option = optionsBegin + optionIndex * kRuleOptionSize;
            GameRuleOptionRead item;
            if (!ck2net::character_host::SafeRead(option, kRuleOptionIdOffset, item.id)) {
                Log(2, "game rules: rule id %u option %zu could not be read",
                    static_cast<unsigned>(rule.ruleId), optionIndex);
                return 5;
            }
            if (!TokenNameText(item.id, item.name)) item.name.clear();
            (void)ReadEngineString(option, kRuleOptionTextOffset, item.text);
            (void)ReadEngineString(option, kRuleOptionDescOffset, item.desc);
            std::uint8_t achievements = 0;
            std::uint8_t altAchievements = 0;
            if (!ck2net::character_host::SafeRead(option, kRuleOptionAchievementsOffset,
                                                  achievements) ||
                !ck2net::character_host::SafeRead(option, kRuleOptionAltAchievementsOffset,
                                                  altAchievements)) {
                Log(2, "game rules: rule id %u option %zu flags at +0x%zx could not be read",
                    static_cast<unsigned>(rule.ruleId), optionIndex,
                    kRuleOptionAchievementsOffset);
                return 5;
            }
            item.achievements = achievements != 0;
            item.altStartAchievements = altAchievements != 0;
            rule.options.push_back(std::move(item));
        }

        int chosen = -1;
        if (!CallRuleSelected(manager, static_cast<int>(rule.ruleId), chosen)) {
            Log(2, "game rules: the selected-option reader (0x140730F40) faulted for rule id %u",
                static_cast<unsigned>(rule.ruleId));
            return 5;
        }
        if (chosen >= 0) {
            rule.valueId = chosen;
            std::string chosenName;
            const bool chosenNamed =
                TokenNameText(static_cast<std::uint32_t>(chosen), chosenName);
            for (std::size_t optionIndex = 0; optionIndex < rule.options.size(); ++optionIndex) {
                if (static_cast<int>(rule.options[optionIndex].id) != chosen) continue;
                rule.valueIndex = static_cast<int>(optionIndex);
                if (!chosenNamed) chosenName = rule.options[optionIndex].name;
                rule.valueText = rule.options[optionIndex].text;
                break;
            }
            if (chosenNamed) rule.valueName = chosenName;
        }
        out.push_back(std::move(rule));
    }
    if (!requested.empty() && out.empty()) return 7;
    return 0;
}

const char* CanonicalDlcName(const char* requested) noexcept {
    struct Alias {
        const char* spelling;
        const char* canonical;
    };
    // The three spellings the has_dlc parse accepts besides the list's own names (0x140B3C6D0).
    static const Alias kAliases[] = {
        {"Reapers", "The Reaper's Due"},
        {"Mystics", "Monks And Mystics"},
        {"Monks and Mystics", "Monks And Mystics"},
    };
    for (const Alias& alias : kAliases) {
        if (std::strcmp(requested, alias.spelling) == 0) return alias.canonical;
    }
    return requested;
}

struct DlcRead {
    std::string name;
    bool active = false;
};

unsigned char CollectDlc(const std::string& requested, std::vector<DlcRead>& out) {
    out.clear();
    const auto& engine = ck2net::character_host::g_engine;
    if (engine.dlcPresent == nullptr) return 5;
    void* header = DlcListHeader();
    if (header == nullptr) return 5;
    const unsigned char* begin = nullptr;
    const unsigned char* end = nullptr;
    if (!ck2net::character_host::SafeRead(header, 0, begin) ||
        !ck2net::character_host::SafeRead(header, 8, end)) {
        return 5;
    }
    if (begin == nullptr && end == nullptr) return requested.empty() ? 0 : 7;
    if (begin == nullptr || end == nullptr || end < begin) return 5;
    const std::size_t span = static_cast<std::size_t>(end - begin);
    if (span % kDlcListRowSize != 0) return 5;
    const std::size_t count = span / kDlcListRowSize;
    if (count > kMaxDlcCount) return 5;

    const std::string wanted =
        requested.empty() ? std::string() : std::string(CanonicalDlcName(requested.c_str()));
    for (std::size_t index = 0; index < count; ++index) {
        const unsigned char* row = begin + index * kDlcListRowSize;
        DlcRead entry;
        if (!ReadEngineString(row, 0, entry.name) || entry.name.empty()) return 5;
        if (!wanted.empty() && entry.name != wanted) continue;
        if (!CallDlcPresentForName(entry.name, entry.active)) return 5;
        out.push_back(std::move(entry));
    }
    if (!wanted.empty() && out.empty()) return 7;
    return 0;
}

}  // namespace

unsigned char __cdecl ReadGameRules(const char* nameUtf8, void* outBuffer, int outCapacity,
                                    int* outWrittenBytes) {
    if (outWrittenBytes != nullptr) *outWrittenBytes = 0;
    try {
        if (outCapacity < 0) return 6;
        std::string requested;
        if (nameUtf8 != nullptr && nameUtf8[0] != '\0') {
            const std::size_t length = std::strlen(nameUtf8);
            if (length > kMaxReadName) return 6;
            requested.assign(nameUtf8, length);
        }
        std::vector<GameRuleRead> rules;
        const unsigned char collected = CollectGameRules(requested, rules);
        if (collected != 0) return collected;

        std::size_t totalOptions = 0;
        for (const GameRuleRead& rule : rules) totalOptions += rule.options.size();
        const std::size_t headerBytes = 24;
        const std::size_t ruleRecordBytes = 48;
        const std::size_t optionRecordBytes = 24;
        const std::size_t rulesOffset = headerBytes;
        const std::size_t optionsOffset = rulesOffset + rules.size() * ruleRecordBytes;
        const std::size_t stringsOffset = optionsOffset + totalOptions * optionRecordBytes;

        std::vector<unsigned char> bytes(stringsOffset, 0);
        auto putInt = [&bytes](std::size_t at, int value) {
            std::memcpy(bytes.data() + at, &value, sizeof(value));
        };
        auto putString = [&bytes](const std::string& text) -> int {
            if (text.empty()) return -1;
            const int at = static_cast<int>(bytes.size());
            bytes.insert(bytes.end(), text.begin(), text.end());
            bytes.push_back(0);
            return at;
        };

        putInt(0, 1);
        putInt(4, static_cast<int>(headerBytes));
        putInt(8, static_cast<int>(ruleRecordBytes));
        putInt(12, static_cast<int>(optionRecordBytes));
        putInt(16, static_cast<int>(rules.size()));
        putInt(20, static_cast<int>(rulesOffset));

        std::size_t optionCursor = optionsOffset;
        for (std::size_t index = 0; index < rules.size(); ++index) {
            const GameRuleRead& rule = rules[index];
            const std::size_t at = rulesOffset + index * ruleRecordBytes;
            putInt(at + 0, putString(rule.name));
            putInt(at + 4, static_cast<int>(rule.ruleId));
            putInt(at + 8, putString(rule.title));
            putInt(at + 12, putString(rule.dlc));
            putInt(at + 16, rule.valueId);
            putInt(at + 20, rule.valueIndex);
            putInt(at + 24, putString(rule.valueName));
            putInt(at + 28, putString(rule.valueText));
            putInt(at + 32, static_cast<int>(rule.options.size()));
            putInt(at + 36, rule.options.empty() ? -1 : static_cast<int>(optionCursor));
            putInt(at + 40, rule.active ? 1 : 0);
            putInt(at + 44, 0);
            for (const GameRuleOptionRead& option : rule.options) {
                putInt(optionCursor + 0, static_cast<int>(option.id));
                putInt(optionCursor + 4, putString(option.name));
                putInt(optionCursor + 8, putString(option.text));
                putInt(optionCursor + 12, putString(option.desc));
                bytes[optionCursor + 16] = option.achievements ? 1 : 0;
                bytes[optionCursor + 17] = option.altStartAchievements ? 1 : 0;
                putInt(optionCursor + 20, 0);
                optionCursor += optionRecordBytes;
            }
        }

        const int required = static_cast<int>(bytes.size());
        if (outWrittenBytes != nullptr) *outWrittenBytes = required;
        if (outBuffer == nullptr || outCapacity < required) return 4;
        std::memcpy(outBuffer, bytes.data(), static_cast<std::size_t>(required));
        return 0;
    } catch (...) {
        return 5;
    }
}

unsigned char __cdecl ReadDlc(const char* nameUtf8, void* outBuffer, int outCapacity,
                              int* outWrittenBytes) {
    if (outWrittenBytes != nullptr) *outWrittenBytes = 0;
    try {
        if (outCapacity < 0) return 6;
        std::string requested;
        if (nameUtf8 != nullptr && nameUtf8[0] != '\0') {
            const std::size_t length = std::strlen(nameUtf8);
            if (length > kMaxReadName) return 6;
            requested.assign(nameUtf8, length);
        }
        std::vector<DlcRead> entries;
        const unsigned char collected = CollectDlc(requested, entries);
        if (collected != 0) return collected;

        const std::size_t headerBytes = 20;
        const std::size_t recordBytes = 12;
        const std::size_t recordsOffset = headerBytes;
        const std::size_t stringsOffset = recordsOffset + entries.size() * recordBytes;
        std::vector<unsigned char> bytes(stringsOffset, 0);
        auto putInt = [&bytes](std::size_t at, int value) {
            std::memcpy(bytes.data() + at, &value, sizeof(value));
        };
        auto putString = [&bytes](const std::string& text) -> int {
            if (text.empty()) return -1;
            const int at = static_cast<int>(bytes.size());
            bytes.insert(bytes.end(), text.begin(), text.end());
            bytes.push_back(0);
            return at;
        };

        putInt(0, 1);
        putInt(4, static_cast<int>(headerBytes));
        putInt(8, static_cast<int>(recordBytes));
        putInt(12, static_cast<int>(entries.size()));
        putInt(16, static_cast<int>(recordsOffset));
        for (std::size_t index = 0; index < entries.size(); ++index) {
            const std::size_t at = recordsOffset + index * recordBytes;
            putInt(at + 0, putString(entries[index].name));
            putInt(at + 4, entries[index].active ? 1 : 0);
            putInt(at + 8, 0);
        }

        const int required = static_cast<int>(bytes.size());
        if (outWrittenBytes != nullptr) *outWrittenBytes = required;
        if (outBuffer == nullptr || outCapacity < required) return 4;
        std::memcpy(outBuffer, bytes.data(), static_cast<std::size_t>(required));
        return 0;
    } catch (...) {
        return 5;
    }
}

}  // namespace ck2net_internal
