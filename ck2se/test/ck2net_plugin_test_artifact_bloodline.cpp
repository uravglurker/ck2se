// The artifact and bloodline content kinds: descriptors, fields, the named block ctor plus
// defaults, the +0x18 name hash and vector insert/find, the int-token flag list, the token-id
// slot, the inheritance enum, create-only refusals and modify-existing.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

namespace {

const ck2net::Ck2NetFieldDesc* FieldNamed(const ck2net::Ck2NetKindDesc& kind, const char* script) {
    for (std::uint32_t index = 0; index < kind.fieldCount; ++index) {
        if (std::strcmp(kind.fields[index].script, script) == 0) return &kind.fields[index];
    }
    return nullptr;
}

std::string TString(void* object, std::size_t offset) {
    if (object == nullptr) return {};
    auto* at = static_cast<unsigned char*>(object) + offset;
    std::uint64_t size = 0;
    std::uint64_t capacity = 0;
    std::memcpy(&size, at + 0x10, sizeof(size));
    std::memcpy(&capacity, at + 0x18, sizeof(capacity));
    if (size == 0 || size > 4096) return {};
    if (capacity < 16)
        return std::string(reinterpret_cast<const char*>(at), static_cast<std::size_t>(size));
    const char* heap = nullptr;
    std::memcpy(&heap, at, sizeof(heap));
    return heap != nullptr ? std::string(heap, static_cast<std::size_t>(size)) : std::string();
}

std::int32_t TWord(void* object, std::size_t offset) {
    std::int32_t value = 0;
    std::memcpy(&value, static_cast<unsigned char*>(object) + offset, sizeof(value));
    return value;
}

unsigned char TByte(void* object, std::size_t offset) {
    return static_cast<unsigned char*>(object)[offset];
}

int TVectorCount(void* object, std::size_t offset) {
    if (object == nullptr) return -1;
    auto* base = static_cast<unsigned char*>(object) + offset;
    unsigned char* begin = nullptr;
    unsigned char* end = nullptr;
    unsigned char* cap = nullptr;
    std::memcpy(&begin, base + 0, sizeof(begin));
    std::memcpy(&end, base + 8, sizeof(end));
    std::memcpy(&cap, base + 16, sizeof(cap));
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>((end - begin) / 4);
}

std::int32_t TVectorAt(void* object, std::size_t offset, int index) {
    auto* base = static_cast<unsigned char*>(object) + offset;
    unsigned char* begin = nullptr;
    std::memcpy(&begin, base + 0, sizeof(begin));
    std::int32_t value = 0;
    if (begin == nullptr || index < 0) return 0;
    std::memcpy(&value, begin + static_cast<std::size_t>(index) * 4, 4);
    return value;
}

struct FieldList {
    ck2net::content::DeclaredField fields[32] = {};
    const char* items[8][4] = {};
    int count = 0;

    void Int(const char* name, long long value) {
        fields[count].field = name;
        fields[count].type = static_cast<std::uint32_t>(ck2net::Ck2NetValueType::Int32);
        fields[count].integer = value;
        ++count;
    }
    void Bool(const char* name, bool value) {
        fields[count].field = name;
        fields[count].type = static_cast<std::uint32_t>(ck2net::Ck2NetValueType::Bool);
        fields[count].integer = value ? 1 : 0;
        ++count;
    }
    void Text(const char* name, const char* value) {
        fields[count].field = name;
        fields[count].type = static_cast<std::uint32_t>(ck2net::Ck2NetValueType::String);
        fields[count].text = value;
        ++count;
    }
    void Float(const char* name, float value) {
        fields[count].field = name;
        fields[count].type = static_cast<std::uint32_t>(ck2net::Ck2NetValueType::Float);
        std::int32_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        fields[count].integer = bits;
        ++count;
    }
    void List(const char* name, const char* const* values, std::uint32_t itemCount) {
        fields[count].field = name;
        fields[count].type = static_cast<std::uint32_t>(ck2net::Ck2NetValueType::StringList);
        fields[count].items = values;
        fields[count].itemCount = itemCount;
        ++count;
    }
};

}  // namespace

void RunArtifactBloodlineTests(HMODULE module) {
    std::printf("\n[artifact / bloodline]\n");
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
    auto artifactObject = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_ArtifactObject"));
    auto bloodlineObject = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_BloodlineObject"));
    Check(declareContent != nullptr && applyContent != nullptr && resetApplied != nullptr &&
              clearPending != nullptr && setContentRegistry != nullptr &&
              artifactObject != nullptr && bloodlineObject != nullptr,
          "the artifact and bloodline content seams are exported");
    if (declareContent == nullptr || applyContent == nullptr || resetApplied == nullptr ||
        clearPending == nullptr || setContentRegistry == nullptr || artifactObject == nullptr ||
        bloodlineObject == nullptr)
        return;

    // Descriptors and fields.
    {
        const Ck2NetKindDesc& artifact = ck2net::content::artifact::kKind;
        Check(artifact.size == 0x480u && artifact.ctor == 15264u && artifact.loader == 4109u &&
                  artifact.shape == Ck2NetShape::A1 && artifact.find == Ck2NetFind::NameHash &&
                  artifact.findId == 4122u && artifact.insert.kind == Ck2NetInsert::HashVector &&
                  artifact.insert.helper == 4121u && artifact.insert.push == 2710u &&
                  artifact.registry.count == 0x18u && artifact.registry.begin == 0x0u &&
                  artifact.dirIndex == 0x3cu && artifact.nameOffset == 0x368u &&
                  artifact.save == Ck2NetSave::Name && artifact.fieldCount == 11u,
              "descriptor: artifact is A1 hash+vector behind DAT_141665D78 with hash at +0x18, "
              "name at +0x368, ctor 15264, loader 4109, insert 4121/2710, find 4122, save name, "
              "11 field rows");
        const Ck2NetKindDesc& bloodline = ck2net::content::bloodline::kKind;
        Check(bloodline.size == 0x4c0u && bloodline.ctor == 15264u &&
                  bloodline.loader == 4203u && bloodline.shape == Ck2NetShape::A1 &&
                  bloodline.find == Ck2NetFind::NameHash && bloodline.findId == 4122u &&
                  bloodline.insert.helper == 4121u && bloodline.registry.count == 0x18u &&
                  bloodline.dirIndex == 0x46u && bloodline.nameOffset == 0x368u &&
                  bloodline.save == Ck2NetSave::Name && bloodline.fieldCount == 7u,
              "descriptor: bloodline is A1 hash+vector behind DAT_141665D80 with hash at +0x18, "
              "name at +0x368, ctor 15264, loader 4203, insert 4121/2710, find 4122, save name, "
              "7 field rows");
        Check(FieldNamed(artifact, "flags") != nullptr &&
                  FieldNamed(artifact, "flags")->type == Ck2NetValueType::TokenList &&
                  (FieldNamed(artifact, "flags")->access & kCreateOnly) != 0 &&
                  FieldNamed(artifact, "slot")->type == Ck2NetValueType::TokenId &&
                  FieldNamed(artifact, "active")->type == Ck2NetValueType::ClauseTriggerPointer &&
                  FieldNamed(artifact, "allowed_gift")->type == Ck2NetValueType::ClauseTriggerPointer &&
                  FieldNamed(artifact, "is_visible")->type == Ck2NetValueType::ClauseTrigger &&
                  FieldNamed(artifact, "history") != nullptr &&
                  FieldNamed(bloodline, "inheritance")->type == Ck2NetValueType::Enum &&
                  FieldNamed(bloodline, "active")->type == Ck2NetValueType::ClauseTrigger &&
                  FieldNamed(bloodline, "flags")->type == Ck2NetValueType::TokenList &&
                  (FieldNamed(bloodline, "flags")->access & kCreateOnly) != 0 &&
                  FieldNamed(bloodline, "matrilineal_override") != nullptr,
              "fields: artifact token-id slot, flag token list, two pointer clauses and is_visible; "
              "bloodline inheritance enum, active clause and flag token list");
    }

    // Artifact create: named ctor defaults, fields, the int-token flag list, slot token, modifier slot.
    {
        ResetArtifactBloodlineStandIn();
        setContentRegistry(ArtifactStandInSlot());
        clearPending();
        resetApplied();
        void* shipped = SeedArtifactStandIn("shipped_artifact");
        const char* flagItems[3] = {"unique", "religious", "unique"};
        FieldList fields;
        fields.Int("quality", 3);
        fields.Int("static_modifier_cap", 0);
        fields.Text("picture", "GFX_probe_artifact");
        fields.Text("slot", "weapon");
        fields.Bool("stacking", false);
        fields.Bool("history", false);
        fields.Bool("indestructible", true);
        fields.List("flags", flagItems, 3);
        fields.Float("martial", 2.0f);
        Check(shipped != nullptr &&
                  declareContent("artifact", "testmod", "probe_artifact", 0, 0, fields.fields,
                                 fields.count) == 1,
              "create artifact: the declaration records");
        applyContent();
        void* object = artifactObject("probe_artifact");
        Check(object != nullptr && ArtifactStandInVectorCount() == 2 &&
                  ArtifactStandInVectorAt(1) == object,
              "create artifact: the artifact is appended after the shipped one via the +0x18 hash "
              "and vector insert and answers the name finder");
        if (object != nullptr) {
            Check(TString(object, 0x368) == "probe_artifact" && TWord(object, 0x430) == 3 &&
                      TWord(object, 0x418) == 0 && TString(object, 0x458) == "GFX_probe_artifact" &&
                      TWord(object, 0x478) != 0x18e && TByte(object, 0x450) == 1 &&
                      TByte(object, 0x451) == 0 && TByte(object, 0x452) == 0 &&
                      TVectorCount(object, 0x438) == 2 &&
                      TVectorAt(object, 0x438, 0) != TVectorAt(object, 0x438, 1) &&
                      TWord(object, 0x28 + 85 * 4) == 2000 && TByte(object, 0x391) == 0,
                  "create artifact: name, quality, cap, picture, slot token, the three bools, the "
                  "deduplicated flag vector and the +0x420-block martial slot land at their offsets");
        }
        clearPending();
        resetApplied();

        // Modify existing: safe scalars write in place, flags are create-only, nothing inserted.
        ResetArtifactBloodlineStandIn();
        setContentRegistry(ArtifactStandInSlot());
        void* existing = SeedArtifactStandIn("shipped_artifact");
        FieldList modify;
        modify.Int("quality", 5);
        modify.Text("picture", "GFX_changed");
        modify.Bool("stacking", true);
        Check(declareContent("artifact", "testmod", "shipped_artifact", 0, 0, modify.fields,
                             modify.count) == 1,
              "modify artifact: the existing artifact scalars record");
        applyContent();
        Check(artifactObject("shipped_artifact") == existing &&
                  ArtifactStandInVectorCount() == 1 && TWord(existing, 0x430) == 5 &&
                  TString(existing, 0x458) == "GFX_changed" &&
                  TByte(existing, 0x451) == 1 && TString(existing, 0x368) == "shipped_artifact" &&
                  PluginLogged("written into the object the registry already answers"),
              "modify artifact: quality, picture and stacking are written onto the existing "
              "artifact, the name is unchanged and nothing is inserted");
        clearPending();
        resetApplied();

        ResetArtifactBloodlineStandIn();
        setContentRegistry(ArtifactStandInSlot());
        void* seeded = SeedArtifactStandIn("shipped_artifact");
        FieldList createOnly;
        createOnly.List("flags", flagItems, 2);
        Check(declareContent("artifact", "testmod", "shipped_artifact", 0, 0,
                             createOnly.fields, createOnly.count) == 1,
              "create-only artifact: the flags declaration records");
        applyContent();
        Check(seeded != nullptr &&
                  PluginLogged("field 'flags' cannot change on an existing definition "
                               "(create-only)"),
              "create-only artifact: flags on an existing artifact is refused one line");
        clearPending();
        resetApplied();
    }

    // Bloodline create: named ctor defaults (default picture, stacking/allow_bastards/
    // matrilineal_override, inheritance 0, active clause), fields, flags and modifier block.
    {
        ResetArtifactBloodlineStandIn();
        setContentRegistry(BloodlineStandInSlot());
        clearPending();
        resetApplied();
        void* shipped = SeedBloodlineStandIn("shipped_bloodline");
        const char* flagItems[2] = {"historical_bloodline", "unique"};
        FieldList defaultFields;
        defaultFields.Int("static_modifier_cap", -1);
        Check(shipped != nullptr &&
                  declareContent("bloodline", "testmod", "default_bloodline", 0, 0,
                                 defaultFields.fields, defaultFields.count) == 1,
              "create bloodline (defaults): the declaration records");
        applyContent();
        void* defaults = bloodlineObject("default_bloodline");
        Check(defaults != nullptr && BloodlineStandInVectorCount() == 2 &&
                  BloodlineStandInVectorAt(1) == defaults &&
                  TString(defaults, 0x438) == "GFX_bloodlines_placeholder_symbol" &&
                  TByte(defaults, 0x458) == 1 && TByte(defaults, 0x459) == 0 &&
                  TByte(defaults, 0x45a) == 1 && TWord(defaults, 0x45c) == 0 &&
                  TVectorCount(defaults, 0x420) == 0 &&
                  TWord(defaults, 0x460 + 0x08) == 0x18e,
              "create bloodline defaults: the ctor sequence applies the vtable, default picture, "
              "stacking/allow_bastards/matrilineal_override, inheritance 0, an empty flags vector "
              "and a built active clause (class word 0x18e)");
        clearPending();
        resetApplied();

        ResetArtifactBloodlineStandIn();
        setContentRegistry(BloodlineStandInSlot());
        void* shipped2 = SeedBloodlineStandIn("shipped_bloodline");
        FieldList fields;
        fields.Text("picture", "GFX_probe_bloodline");
        fields.Bool("stacking", false);
        fields.Bool("allow_bastards", true);
        fields.Bool("matrilineal_override", false);
        fields.Int("inheritance", 2);
        fields.List("flags", flagItems, 2);
        fields.Float("martial", 1.5f);
        Check(shipped2 != nullptr &&
                  declareContent("bloodline", "testmod", "probe_bloodline", 0, 0, fields.fields,
                                 fields.count) == 1,
              "create bloodline: the declaration records");
        applyContent();
        void* object = bloodlineObject("probe_bloodline");
        Check(object != nullptr && BloodlineStandInVectorCount() == 2 &&
                  BloodlineStandInVectorAt(1) == object,
              "create bloodline: the bloodline is appended via the +0x18 hash and vector insert "
              "and answers the name finder");
        if (object != nullptr) {
            Check(TString(object, 0x368) == "probe_bloodline" &&
                      TString(object, 0x438) == "GFX_probe_bloodline" &&
                      TByte(object, 0x458) == 0 && TByte(object, 0x459) == 1 &&
                      TByte(object, 0x45a) == 0 && TWord(object, 0x45c) == 2 &&
                      TVectorCount(object, 0x420) == 2 &&
                      TWord(object, 0x28 + 85 * 4) == 1500 && TByte(object, 0x391) == 0,
                  "create bloodline: name, picture, stacking/allow_bastards/"
                  "matrilineal_override, inheritance 2, the deduplicated flag vector and the "
                  "+0x420-block martial slot land at their offsets");
        }
        clearPending();
        resetApplied();

        // Modify existing: safe scalars write in place, flags are create-only, nothing inserted.
        ResetArtifactBloodlineStandIn();
        setContentRegistry(BloodlineStandInSlot());
        void* existing = SeedBloodlineStandIn("shipped_bloodline");
        FieldList modify;
        modify.Bool("allow_bastards", true);
        modify.Int("inheritance", 1);
        modify.Text("picture", "GFX_changed_bloodline");
        Check(declareContent("bloodline", "testmod", "shipped_bloodline", 0, 0, modify.fields,
                             modify.count) == 1,
              "modify bloodline: the existing bloodline fields record");
        applyContent();
        Check(bloodlineObject("shipped_bloodline") == existing &&
                  BloodlineStandInVectorCount() == 1 && TByte(existing, 0x459) == 1 &&
                  TWord(existing, 0x45c) == 1 &&
                  TString(existing, 0x438) == "GFX_changed_bloodline" &&
                  TString(existing, 0x368) == "shipped_bloodline" &&
                  PluginLogged("written into the object the registry already answers"),
              "modify bloodline: allow_bastards, inheritance and picture are written onto the "
              "existing bloodline, the name is unchanged and nothing is inserted");
        clearPending();
        resetApplied();

        ResetArtifactBloodlineStandIn();
        setContentRegistry(BloodlineStandInSlot());
        void* seeded = SeedBloodlineStandIn("shipped_bloodline");
        FieldList createOnly;
        createOnly.List("flags", flagItems, 1);
        Check(declareContent("bloodline", "testmod", "shipped_bloodline", 0, 0,
                             createOnly.fields, createOnly.count) == 1,
              "create-only bloodline: the flags declaration records");
        applyContent();
        Check(seeded != nullptr &&
                  PluginLogged("field 'flags' cannot change on an existing definition "
                               "(create-only)"),
              "create-only bloodline: flags on an existing bloodline is refused one line");
        clearPending();
        resetApplied();
    }

    setContentRegistry(nullptr);
    ResetArtifactBloodlineStandIn();
}

}  // namespace ck2net_test
