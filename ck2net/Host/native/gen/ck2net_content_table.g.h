// GENERATED FILE - do not edit. Regenerate with: dotnet tools/Ck2se/Tools/bin/Release/net10.0/Ck2se.Tools.dll gen-content
// Source: ck2net/gen/kinds.csv 630bfa4815dfd58d7859b77751d64f7e65e9ee10b06c38a17310a4b6a98862f7, fields.csv a677b6b90cbe6a14ecb71ca1a4e53fb3e1338ed59cf722fa79fa84c8a00c1287, enums.csv 945f989747db352290e1fd83ecbf19215258d90c714e387f99e2c95cd47080e2.
// manifest sha256 abcc58116a7b16be5401a82451b92bbfcf6a9448bca4053b34b2438b6be48675; kinds 37, fields 704, enums 12.

#ifndef CK2NET_CONTENT_TABLE_G_H
#define CK2NET_CONTENT_TABLE_G_H

#include <cstdint>
#include <type_traits>

namespace ck2net
{
    using Ck2NetId = std::uint32_t;

    enum class Ck2NetValueType : std::uint8_t
    {
        Int8 = 0,
        Int32 = 1,
        Int64 = 2,
        Bool = 3,
        Float = 4,
        String = 5,
        StringList = 6,
        Enum = 7,
        ClauseTrigger = 8,
        ClauseEffect = 9,
        LocKey = 10,
        OptionList = 11,
        LocKeyList = 12,
        ActionList = 13,
        ParentName = 14,
        EventModifierName = 15,
        GraphicalCultureList = 16,
        GraphicalCultureRef = 17,
        NameList = 18,
        CultureRef = 19,
        ClauseTriggerPointer = 20,
        WeightedBlock = 21,
        CouncilVotingList = 22,
        SpecialTroopName = 23,
        BitFlag = 24,
        HoldingIndexList = 25,
        TierList = 26,
        TokenList = 27,
        UpgradeRefList = 28,
        StageList = 29,
        StringMap = 30,
        IntList = 31,
        IntListList = 32,
        TokenId = 33,
        Date = 34,
        ObjectList = 35,
        SubObject = 36,
        PointerRef = 37,
        TraitList = 38,
        TriggerMap = 39,
        FeatureList = 40,
    };

    inline constexpr std::uint8_t kCtorArg = 1u << 0;
    inline constexpr std::uint8_t kMod = 1u << 1;
    inline constexpr std::uint8_t kLoader = 1u << 2;
    inline constexpr std::uint8_t kDerived = 1u << 3;
    inline constexpr std::uint8_t kRequired = 1u << 4;
    inline constexpr std::uint8_t kCreateOnly = 1u << 5;

    enum class Ck2NetShape : std::uint8_t { A1 = 0, A2 = 1, A3 = 2, B = 3, C = 4, D = 5, E = 6 };
    enum class Ck2NetNest : std::uint8_t { None = 0, Field = 1, Object = 2 };
    enum class Ck2NetScope : std::uint8_t { None = 0, Object = 1, Collection = 2 };
    enum class Ck2NetInsert : std::uint8_t { None = 0, HashVector = 1, Vector = 2, Slot = 3, Category = 4, Parent = 5, Value = 6, TokenHashVector = 7 };
    enum class Ck2NetIdRule : std::uint8_t { None = 0, NextOrdinal = 1, SlotIndex = 2 };
    enum class Ck2NetIdScan : std::uint8_t { None = 0, Vector = 1, Family = 2 };
    enum class Ck2NetSave : std::uint8_t { None = 0, Name = 1, Ordinal = 2, NameAndOrdinal = 3 };
    enum class Ck2NetAfterInsert : std::uint8_t { None = 0, ParseVtable3 = 1, CultureAliasMaps = 2 };
    enum class Ck2NetFind : std::uint8_t { None = 0, NameHash = 1, TokenHash = 2, TokenSearch = 3, NameScan = 4, LinearScan = 5, TokenScan = 6 };
    enum class Ck2NetWrapper : std::uint8_t { W0 = 0, W1 = 1, W2 = 2, W3 = 3, W4 = 4, W5 = 5 };
    enum class Ck2NetStatus : std::uint8_t { Proved = 0, Inferred = 1 };

    struct Ck2NetFieldDesc
    {
        const char* script;
        const char* name;
        std::uint32_t offset;
        std::uint32_t width;
        std::uint8_t bit;      // a bit-flag field's bit index in the byte at offset
        Ck2NetValueType type;
        std::uint8_t access;
        Ck2NetStatus status;
        const char* write;
        const char* clears;
        const char* defaultValue;
        const char* locator;
    };

    struct Ck2NetRegistryDesc
    {
        std::uint32_t rva;
        std::uint32_t indirect; // 1: the rva holds a pointer to the registry object; 0: the rva is the object
        std::uint32_t add;      // added to the resolved root, so a registry inside a larger object can be named
        std::uint32_t count;
        std::uint32_t bucket;
        std::uint32_t buckets;
        std::uint32_t begin;
        std::uint32_t end;
        std::uint32_t cap;
    };

    struct Ck2NetInsertDesc
    {
        Ck2NetInsert kind;
        Ck2NetId helper;
        Ck2NetId push;
    };

    struct Ck2NetParentDesc
    {
        const char* kind;       // the parent kind name, empty when none
        Ck2NetId createId;      // the loader's find-or-create+attach helper
        const char* container;  // the parent registry, as manifest text
        std::uint32_t field;    // the child object's parent pointer field
    };

    struct Ck2NetKindDesc
    {
        const char* kind;
        const char* family;
        Ck2NetId loader;
        Ck2NetWrapper wrapper;
        std::uint32_t dirIndex;
        Ck2NetShape shape;
        Ck2NetNest nest;
        std::uint32_t size;
        Ck2NetId ctor;
        Ck2NetId prepare;
        Ck2NetId finaliser;
        Ck2NetScope finaliserScope;
        Ck2NetRegistryDesc registry;
        Ck2NetInsertDesc insert;
        Ck2NetIdRule idRule;
        std::uint32_t idField;
        std::uint32_t idWidth; // the store's width for idField: 1, 2 or 4 bytes
        std::uint32_t idVector; // shape E: the u32 identity vector beside the values, 0 = none
        Ck2NetIdScan idScan;
        std::uint32_t nameOffset;
        Ck2NetSave save;
        Ck2NetAfterInsert afterInsert;
        const Ck2NetFieldDesc* fields;
        std::uint32_t fieldCount;
        const char* requiresKinds; // a semicolon list; named so it is not the requires keyword
        Ck2NetStatus status;
        const char* ctorArgs;      // the ctor's argument list: $name, $ordinal, $id, then fields
        Ck2NetParentDesc parent;   // shape D: the parent kind and the link helper
        Ck2NetFind find;           // registry lookup shape: name hash, token hash or token search
        Ck2NetId findId;           // CK2AL id of the engine finder the shape calls
    };

    static_assert(std::is_standard_layout_v<Ck2NetFieldDesc>);
    static_assert(std::is_trivially_copyable_v<Ck2NetFieldDesc>);
    static_assert(std::is_standard_layout_v<Ck2NetRegistryDesc>);
    static_assert(std::is_trivially_copyable_v<Ck2NetRegistryDesc>);
    static_assert(std::is_standard_layout_v<Ck2NetInsertDesc>);
    static_assert(std::is_trivially_copyable_v<Ck2NetInsertDesc>);
    static_assert(std::is_standard_layout_v<Ck2NetParentDesc>);
    static_assert(std::is_trivially_copyable_v<Ck2NetParentDesc>);
    static_assert(std::is_standard_layout_v<Ck2NetKindDesc>);
    static_assert(std::is_trivially_copyable_v<Ck2NetKindDesc>);

    inline constexpr bool IsValidFieldWidth(std::uint32_t width)
    {
        return width == 0u || width == 1u || width == 2u || width == 4u || width == 8u || width == 0x18u || width == 0x20u;
    }

    namespace content
    {
    namespace artifact
    {
        inline constexpr Ck2NetId kLoaderId = 0x100du;
        inline constexpr Ck2NetWrapper kWrapper = Ck2NetWrapper::W3;
        inline constexpr std::uint32_t kDirIndex = 0x3cu;
        inline constexpr Ck2NetId kCtorId = 0x3ba0u;
        inline constexpr Ck2NetId kPrepareId = 0u;
        inline constexpr Ck2NetId kInsertId = 0x1019u;
        inline constexpr Ck2NetId kPushId = 0xa96u;
        inline constexpr Ck2NetId kFinaliseId = 0u;
        inline constexpr std::uint32_t kSize = 0x480u;
        inline constexpr std::uint32_t kRegistryRva = 0x1665d78u;
        inline constexpr std::uint32_t kNameOffset = 0x368u;
        inline constexpr std::uint32_t kIdField = 0x0u;
        inline constexpr std::uint32_t kIdWidth = 0x4u;
        inline constexpr std::uint32_t kIdVector = 0x0u;
        inline constexpr Ck2NetId kParentCreateId = 0u;
        inline constexpr std::uint32_t kParentField = 0x0u;
        inline constexpr Ck2NetId kFindId = 0x101au;

        inline constexpr std::uint32_t kOffsetIsVisible = 0x3b8u;
        inline constexpr std::uint32_t kWidthIsVisible = 0x0u;
        inline constexpr std::uint32_t kOffsetStaticModifierCap = 0x418u;
        inline constexpr std::uint32_t kWidthStaticModifierCap = 0x4u;
        inline constexpr std::uint32_t kOffsetActive = 0x420u;
        inline constexpr std::uint32_t kWidthActive = 0x8u;
        inline constexpr std::uint32_t kOffsetAllowedGift = 0x428u;
        inline constexpr std::uint32_t kWidthAllowedGift = 0x8u;
        inline constexpr std::uint32_t kOffsetQuality = 0x430u;
        inline constexpr std::uint32_t kWidthQuality = 0x4u;
        inline constexpr std::uint32_t kOffsetFlags = 0x438u;
        inline constexpr std::uint32_t kWidthFlags = 0x18u;
        inline constexpr std::uint32_t kOffsetIndestructible = 0x450u;
        inline constexpr std::uint32_t kWidthIndestructible = 0x1u;
        inline constexpr std::uint32_t kOffsetStacking = 0x451u;
        inline constexpr std::uint32_t kWidthStacking = 0x1u;
        inline constexpr std::uint32_t kOffsetHistory = 0x452u;
        inline constexpr std::uint32_t kWidthHistory = 0x1u;
        inline constexpr std::uint32_t kOffsetPicture = 0x458u;
        inline constexpr std::uint32_t kWidthPicture = 0x20u;
        inline constexpr std::uint32_t kOffsetSlot = 0x478u;
        inline constexpr std::uint32_t kWidthSlot = 0x4u;
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "is_visible", "IsVisible", 0x3b8u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140177E70#L239-L242; 0x1408700E0#L31-L33" },
            { "static_modifier_cap", "StaticModifierCap", 0x418u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "-1", "0x140177E70#L243-L247; 0x14086FFD0#L33" },
            { "active", "Active", 0x420u, 0x8u, 0x0u, Ck2NetValueType::ClauseTriggerPointer, kMod, Ck2NetStatus::Proved, "pointer-trigger", "", "0", "0x140177E70#L220-L233" },
            { "allowed_gift", "AllowedGift", 0x428u, 0x8u, 0x0u, Ck2NetValueType::ClauseTriggerPointer, kMod, Ck2NetStatus::Proved, "pointer-trigger", "", "0", "0x140177E70#L265-L278" },
            { "quality", "Quality", 0x430u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140177E70#L255-L258" },
            { "flags", "Flags", 0x438u, 0x18u, 0x0u, Ck2NetValueType::TokenList, kMod | kCreateOnly, Ck2NetStatus::Proved, "int-token-list", "", "", "0x140177E70#L63-L249" },
            { "indestructible", "Indestructible", 0x450u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140177E70#L280-L283" },
            { "stacking", "Stacking", 0x451u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x140177E70#L43-L46" },
            { "history", "History", 0x452u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x140177E70#L251-L253" },
            { "picture", "Picture", 0x458u, 0x20u, 0x0u, Ck2NetValueType::String, kMod, Ck2NetStatus::Proved, "engine-string", "", "", "0x140177E70#L48-L61" },
            { "slot", "Slot", 0x478u, 0x4u, 0x0u, Ck2NetValueType::TokenId, kMod, Ck2NetStatus::Proved, "token-id-string", "", "0x18E", "0x140177E70#L261-L264" },
        };
        inline constexpr std::uint32_t kFieldCount = 11u;

        static_assert(sizeof(kFields) / sizeof(kFields[0]) == kFieldCount, "field table length does not match kFieldCount");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");
        static_assert(IsValidFieldWidth(kWidthIsVisible), "is_visible has an invalid width");
        static_assert(IsValidFieldWidth(kWidthStaticModifierCap), "static_modifier_cap has an invalid width");
        static_assert(kOffsetStaticModifierCap + kWidthStaticModifierCap <= kSize, "static_modifier_cap exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthActive), "active has an invalid width");
        static_assert(kOffsetActive + kWidthActive <= kSize, "active exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAllowedGift), "allowed_gift has an invalid width");
        static_assert(kOffsetAllowedGift + kWidthAllowedGift <= kSize, "allowed_gift exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthQuality), "quality has an invalid width");
        static_assert(kOffsetQuality + kWidthQuality <= kSize, "quality exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthFlags), "flags has an invalid width");
        static_assert(kOffsetFlags + kWidthFlags <= kSize, "flags exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthIndestructible), "indestructible has an invalid width");
        static_assert(kOffsetIndestructible + kWidthIndestructible <= kSize, "indestructible exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthStacking), "stacking has an invalid width");
        static_assert(kOffsetStacking + kWidthStacking <= kSize, "stacking exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthHistory), "history has an invalid width");
        static_assert(kOffsetHistory + kWidthHistory <= kSize, "history exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthPicture), "picture has an invalid width");
        static_assert(kOffsetPicture + kWidthPicture <= kSize, "picture exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthSlot), "slot has an invalid width");
        static_assert(kOffsetSlot + kWidthSlot <= kSize, "slot exceeds kSize");

        inline constexpr Ck2NetKindDesc kKind = {
            "artifact",
            "artifacts",
            kLoaderId,
            kWrapper,
            kDirIndex,
            Ck2NetShape::A1,
            Ck2NetNest::None,
            kSize,
            kCtorId,
            kPrepareId,
            kFinaliseId,
            Ck2NetScope::None,
            { kRegistryRva, 0x1u, 0x0u, 0x18u, 0x1cu, 0x20u, 0x0u, 0x8u, 0x10u },
            { Ck2NetInsert::HashVector, kInsertId, kPushId },
            Ck2NetIdRule::None,
            kIdField,
            kIdWidth,
            kIdVector,
            Ck2NetIdScan::None,
            kNameOffset,
            Ck2NetSave::Name,
            Ck2NetAfterInsert::ParseVtable3,
            kFields,
            kFieldCount,
            "",
            Ck2NetStatus::Proved,
            "$name",
            { "", kParentCreateId, "", kParentField },
            Ck2NetFind::NameHash,
            kFindId,
        };
    }

    namespace bloodline
    {
        inline constexpr Ck2NetId kLoaderId = 0x106bu;
        inline constexpr Ck2NetWrapper kWrapper = Ck2NetWrapper::W3;
        inline constexpr std::uint32_t kDirIndex = 0x46u;
        inline constexpr Ck2NetId kCtorId = 0x3ba0u;
        inline constexpr Ck2NetId kPrepareId = 0u;
        inline constexpr Ck2NetId kInsertId = 0x1019u;
        inline constexpr Ck2NetId kPushId = 0xa96u;
        inline constexpr Ck2NetId kFinaliseId = 0u;
        inline constexpr std::uint32_t kSize = 0x4c0u;
        inline constexpr std::uint32_t kRegistryRva = 0x1665d80u;
        inline constexpr std::uint32_t kNameOffset = 0x368u;
        inline constexpr std::uint32_t kIdField = 0x0u;
        inline constexpr std::uint32_t kIdWidth = 0x4u;
        inline constexpr std::uint32_t kIdVector = 0x0u;
        inline constexpr Ck2NetId kParentCreateId = 0u;
        inline constexpr std::uint32_t kParentField = 0x0u;
        inline constexpr Ck2NetId kFindId = 0x101au;

        inline constexpr std::uint32_t kOffsetFlags = 0x420u;
        inline constexpr std::uint32_t kWidthFlags = 0x18u;
        inline constexpr std::uint32_t kOffsetPicture = 0x438u;
        inline constexpr std::uint32_t kWidthPicture = 0x20u;
        inline constexpr std::uint32_t kOffsetStacking = 0x458u;
        inline constexpr std::uint32_t kWidthStacking = 0x1u;
        inline constexpr std::uint32_t kOffsetAllowBastards = 0x459u;
        inline constexpr std::uint32_t kWidthAllowBastards = 0x1u;
        inline constexpr std::uint32_t kOffsetMatrilinealOverride = 0x45au;
        inline constexpr std::uint32_t kWidthMatrilinealOverride = 0x1u;
        inline constexpr std::uint32_t kOffsetInheritance = 0x45cu;
        inline constexpr std::uint32_t kWidthInheritance = 0x4u;
        inline constexpr std::uint32_t kOffsetActive = 0x460u;
        inline constexpr std::uint32_t kWidthActive = 0x0u;
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "flags", "Flags", 0x420u, 0x18u, 0x0u, Ck2NetValueType::TokenList, kMod | kCreateOnly, Ck2NetStatus::Proved, "int-token-list", "", "", "0x140181B40#L91-L247" },
            { "picture", "Picture", 0x438u, 0x20u, 0x0u, Ck2NetValueType::String, kMod, Ck2NetStatus::Proved, "engine-string", "", "GFX_bloodlines_placeholder_symbol", "0x140181B40#L77-L90; 0x1401816D0#L14-L24" },
            { "stacking", "Stacking", 0x458u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x140181B40#L256-L258" },
            { "allow_bastards", "AllowBastards", 0x459u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140181B40#L259-L261" },
            { "matrilineal_override", "MatrilinealOverride", 0x45au, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x140181B40#L263-L265" },
            { "inheritance", "Inheritance", 0x45cu, 0x4u, 0x0u, Ck2NetValueType::Enum, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140181B40#L47-L76" },
            { "active", "Active", 0x460u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140181B40#L248-L251; 0x1401816D0#L28-L30" },
        };
        inline constexpr std::uint32_t kFieldCount = 7u;

        static_assert(sizeof(kFields) / sizeof(kFields[0]) == kFieldCount, "field table length does not match kFieldCount");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");
        static_assert(IsValidFieldWidth(kWidthFlags), "flags has an invalid width");
        static_assert(kOffsetFlags + kWidthFlags <= kSize, "flags exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthPicture), "picture has an invalid width");
        static_assert(kOffsetPicture + kWidthPicture <= kSize, "picture exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthStacking), "stacking has an invalid width");
        static_assert(kOffsetStacking + kWidthStacking <= kSize, "stacking exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAllowBastards), "allow_bastards has an invalid width");
        static_assert(kOffsetAllowBastards + kWidthAllowBastards <= kSize, "allow_bastards exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthMatrilinealOverride), "matrilineal_override has an invalid width");
        static_assert(kOffsetMatrilinealOverride + kWidthMatrilinealOverride <= kSize, "matrilineal_override exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthInheritance), "inheritance has an invalid width");
        static_assert(kOffsetInheritance + kWidthInheritance <= kSize, "inheritance exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthActive), "active has an invalid width");

        inline constexpr Ck2NetKindDesc kKind = {
            "bloodline",
            "bloodlines",
            kLoaderId,
            kWrapper,
            kDirIndex,
            Ck2NetShape::A1,
            Ck2NetNest::None,
            kSize,
            kCtorId,
            kPrepareId,
            kFinaliseId,
            Ck2NetScope::None,
            { kRegistryRva, 0x1u, 0x0u, 0x18u, 0x1cu, 0x20u, 0x0u, 0x8u, 0x10u },
            { Ck2NetInsert::HashVector, kInsertId, kPushId },
            Ck2NetIdRule::None,
            kIdField,
            kIdWidth,
            kIdVector,
            Ck2NetIdScan::None,
            kNameOffset,
            Ck2NetSave::Name,
            Ck2NetAfterInsert::ParseVtable3,
            kFields,
            kFieldCount,
            "",
            Ck2NetStatus::Proved,
            "$name",
            { "", kParentCreateId, "", kParentField },
            Ck2NetFind::NameHash,
            kFindId,
        };
    }

    namespace building
    {
        inline constexpr Ck2NetId kLoaderId = 0x10b2u;
        inline constexpr Ck2NetWrapper kWrapper = Ck2NetWrapper::W4;
        inline constexpr std::uint32_t kDirIndex = 0x1cu;
        inline constexpr Ck2NetId kCtorId = 0x109du;
        inline constexpr Ck2NetId kPrepareId = 0x10a1u;
        inline constexpr Ck2NetId kInsertId = 0x1019u;
        inline constexpr Ck2NetId kPushId = 0xa96u;
        inline constexpr Ck2NetId kFinaliseId = 0x10aau;
        inline constexpr std::uint32_t kSize = 0x7a8u;
        inline constexpr std::uint32_t kRegistryRva = 0x176b730u;
        inline constexpr std::uint32_t kNameOffset = 0x368u;
        inline constexpr std::uint32_t kIdField = 0x460u;
        inline constexpr std::uint32_t kIdWidth = 0x4u;
        inline constexpr std::uint32_t kIdVector = 0x0u;
        inline constexpr Ck2NetId kParentCreateId = 0u;
        inline constexpr std::uint32_t kParentField = 0x0u;
        inline constexpr Ck2NetId kFindId = 0x101au;

        inline constexpr std::uint32_t kOffsetDesc = 0x440u;
        inline constexpr std::uint32_t kWidthDesc = 0x20u;
        inline constexpr std::uint32_t kOffsetGoldCost = 0x46cu;
        inline constexpr std::uint32_t kWidthGoldCost = 0x4u;
        inline constexpr std::uint32_t kOffsetBuildTime = 0x478u;
        inline constexpr std::uint32_t kWidthBuildTime = 0x4u;
        inline constexpr std::uint32_t kOffsetHolding = 0x480u;
        inline constexpr std::uint32_t kWidthHolding = 0x4u;
        inline constexpr std::uint32_t kOffsetTrigger = 0x490u;
        inline constexpr std::uint32_t kWidthTrigger = 0x0u;
        inline constexpr std::uint32_t kOffsetPotential = 0x4f0u;
        inline constexpr std::uint32_t kWidthPotential = 0x0u;
        inline constexpr std::uint32_t kOffsetExtraTechBuildingStart = 0x670u;
        inline constexpr std::uint32_t kWidthExtraTechBuildingStart = 0x4u;
        inline constexpr std::uint32_t kOffsetPrerequisites = 0x690u;
        inline constexpr std::uint32_t kWidthPrerequisites = 0x18u;
        inline constexpr std::uint32_t kOffsetNotIfXExists = 0x6c0u;
        inline constexpr std::uint32_t kWidthNotIfXExists = 0x18u;
        inline constexpr std::uint32_t kOffsetUpgradesFrom = 0x6d8u;
        inline constexpr std::uint32_t kWidthUpgradesFrom = 0x20u;
        inline constexpr std::uint32_t kOffsetAddNumberToName = 0x775u;
        inline constexpr std::uint32_t kWidthAddNumberToName = 0x1u;
        inline constexpr std::uint32_t kOffsetAiCreationFactor = 0x778u;
        inline constexpr std::uint32_t kWidthAiCreationFactor = 0x4u;
        inline constexpr std::uint32_t kOffsetLiegePiety = 0x790u;
        inline constexpr std::uint32_t kWidthLiegePiety = 0x4u;
        inline constexpr std::uint32_t kOffsetLiegePrestige = 0x794u;
        inline constexpr std::uint32_t kWidthLiegePrestige = 0x4u;
        inline constexpr std::uint32_t kOffsetMilitaryTechpoints = 0x79cu;
        inline constexpr std::uint32_t kWidthMilitaryTechpoints = 0x4u;
        inline constexpr std::uint32_t kOffsetEconomyTechpoints = 0x7a0u;
        inline constexpr std::uint32_t kWidthEconomyTechpoints = 0x4u;
        inline constexpr std::uint32_t kOffsetCultureTechpoints = 0x7a4u;
        inline constexpr std::uint32_t kWidthCultureTechpoints = 0x4u;
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "desc", "Desc", 0x440u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x140189DF0#L79-L81 (key 10395 = 0x289b desc: FUN_140c34030 takes the token string at parser+0x43c and assigns it into the std::string at building+0x440 through FUN_1400b1240); read as a localisation key by the building UI at 0x140195CF0#L319 and #L351-L352 (and its _muslim variant) - not prose" },
            { "gold_cost", "GoldCost", 0x46cu, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "0x470;0x474", "0", "0x140189DF0#L125-L129 (key 12423 = 0x3087: FUN_140c344c0 parses and stores value * 1000 - 0x140C352D0#L21-L22 - then zeroes +0x470); read as 'the building is free' at 0x1409FC8B0#L76 and as the cost at 0x14018AD90#L136 (x the tech modifier - floor 1 gold); ctor default 0 at 0x140188160#L79" },
            { "build_time", "BuildTime", 0x478u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x140189DF0#L68-L70 (key 10152 = 0x27a8: FUN_1401561c0 stores the integer as written); read as days at 0x14018B0B0#L202 (x the tech modifier) and formatted at 0x14018FD90#L222; ctor default 1 at 0x140188160#L81" },
            { "holding_type", "Holding", 0x480u, 0x4u, 0x0u, Ck2NetValueType::Enum, kCtorArg | kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140188160#L83; values 0x14018B820#L340-L375" },
            { "trigger", "Trigger", 0x490u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140189DF0#L21-L25; 0x140188160#L87-L88" },
            { "potential", "Potential", 0x4f0u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140189DF0#L90-L94; 0x140188160#L89-L90" },
            { "extra_tech_building_start", "ExtraTechBuildingStart", 0x670u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140189DF0#L180-L182 (key 12117 = 0x2f55: FUN_140c344c0 - x1000); read as the tech a holding needs at 0x1409FC8B0#L111 (added to the holding's level - vanilla writes 0.8 and 10.0 for this key); ctor default 0 at 0x140188160#L97" },
            { "prerequisites", "Prerequisites", 0x690u, 0x18u, 0x0u, Ck2NetValueType::StringList, kMod, Ck2NetStatus::Proved, "engine-string-list", "", "", "0x140189DF0#L28-L30 (key 0x279e: FUN_140170AF0 with param_1+0x690); the header is the 0x18 vector FUN_140170AF0 fills three words of and advances 0x20-byte elements through (0x140170AF0#L152-L207), so the row carries the 0x18 header width - the list adapter writes it and the audit places it; the resolved pointer vector sits at 0x6a8 (0x14018A4D0#L40-L152)" },
            { "not_if_x_exists", "NotIfXExists", 0x6c0u, 0x18u, 0x0u, Ck2NetValueType::StringList, kMod, Ck2NetStatus::Proved, "engine-string-list", "", "", "0x140189DF0#L63-L66 (key 0x279f: FUN_140170AF0 with param_1+0x6c0); the 0x18 vector header packs against upgrades_from at 0x6d8, so width 0x18 is the header while the 0x20 is the element stride" },
            { "upgrades_from", "UpgradesFrom", 0x6d8u, 0x20u, 0x0u, Ck2NetValueType::String, kMod, Ck2NetStatus::Proved, "engine-string", "", "", "0x140189DF0#L98-L110 (key 0x2d73 = 11251: FUN_1400b1240 assigns the parser's token into the std::string at +0x6d8); the finaliser resolves the name through 0x14017C760 and stores the object at +0x6F8 (0x14018A4D0#L276-L296), falling back to its own default building when the name misses" },
            { "add_number_to_name", "AddNumberToName", 0x775u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x140189DF0#L162-L166 (key 12100 = 0x2f44: one byte); read by the finaliser 0x14018A4D0#L297 (it builds the numbered name by walking the upgrades_from chain) and by 0x140188A50#L81; ctor default 1 at 0x140188160#L136 - which is why both originals write 'add_number_to_name = no'" },
            { "ai_creation_factor", "AiCreationFactor", 0x778u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140189DF0#L75-L77 (key 0x2bfc = 11260: FUN_1401561c0 stores the integer as written); read as the base of a candidate building's AI weight at 0x1401CEE80#L858 ((int)plVar32[0xef] on the longlong* is building+0x778), added to the feudal/republic modifier and a random term and the best score kept at 0x1401CEE80#L997-L1011; ctor default 0 at 0x140188160#L138" },
            { "liege_piety", "LiegePiety", 0x790u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140189DF0#L169-L175 (key 12104 = 0x2f48: parse a decimal then FUN_140c352d0 - x1000); accumulated per active building at 0x1409FD020#L285-L286 (holding +0xcf4) and shown at 0x140195CF0#L717-L718" },
            { "liege_prestige", "LiegePrestige", 0x794u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140189DF0#L177-L179 (key 12105 = 0x2f49: FUN_140c344c0 - x1000); accumulated per active building at 0x1409FD020#L287 (holding +0x19f) and shown at 0x140195CF0#L730-L731" },
            { "military_techpoints", "MilitaryTechpoints", 0x79cu, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140189DF0#L146-L148 (key 12075 = 0x2f2b: FUN_140c344c0 - x1000); accumulated at 0x1409FD020#L290 (holding +0x1a5) and shown as POINTTYPE_MIL at 0x140195CF0#L740-L747" },
            { "economy_techpoints", "EconomyTechpoints", 0x7a0u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140189DF0#L149-L151 (key 12076 = 0x2f2c: FUN_140c344c0 - x1000); accumulated at 0x1409FD020#L291-L292 (holding +0xd2c) and shown as POINTTYPE_ECO at 0x140195CF0#L759-L766" },
            { "culture_techpoints", "CultureTechpoints", 0x7a4u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140189DF0#L152-L154 (key 12077 = 0x2f2d: FUN_140c344c0 - x1000); accumulated at 0x1409FD020#L293 (holding +0x1a6) and shown as POINTTYPE_CUL at 0x140195CF0#L779-L785" },
        };
        inline constexpr std::uint32_t kFieldCount = 17u;

        static_assert(sizeof(kFields) / sizeof(kFields[0]) == kFieldCount, "field table length does not match kFieldCount");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");
        static_assert(kIdField + kIdWidth <= kSize, "the ordinal runs past kSize");
        static_assert(IsValidFieldWidth(kWidthDesc), "desc has an invalid width");
        static_assert(kOffsetDesc + kWidthDesc <= kSize, "desc exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthGoldCost), "gold_cost has an invalid width");
        static_assert(kOffsetGoldCost + kWidthGoldCost <= kSize, "gold_cost exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthBuildTime), "build_time has an invalid width");
        static_assert(kOffsetBuildTime + kWidthBuildTime <= kSize, "build_time exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthHolding), "holding_type has an invalid width");
        static_assert(kOffsetHolding + kWidthHolding <= kSize, "holding_type exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthTrigger), "trigger has an invalid width");
        static_assert(IsValidFieldWidth(kWidthPotential), "potential has an invalid width");
        static_assert(IsValidFieldWidth(kWidthExtraTechBuildingStart), "extra_tech_building_start has an invalid width");
        static_assert(kOffsetExtraTechBuildingStart + kWidthExtraTechBuildingStart <= kSize, "extra_tech_building_start exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthPrerequisites), "prerequisites has an invalid width");
        static_assert(kOffsetPrerequisites + kWidthPrerequisites <= kSize, "prerequisites exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthNotIfXExists), "not_if_x_exists has an invalid width");
        static_assert(kOffsetNotIfXExists + kWidthNotIfXExists <= kSize, "not_if_x_exists exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthUpgradesFrom), "upgrades_from has an invalid width");
        static_assert(kOffsetUpgradesFrom + kWidthUpgradesFrom <= kSize, "upgrades_from exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAddNumberToName), "add_number_to_name has an invalid width");
        static_assert(kOffsetAddNumberToName + kWidthAddNumberToName <= kSize, "add_number_to_name exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAiCreationFactor), "ai_creation_factor has an invalid width");
        static_assert(kOffsetAiCreationFactor + kWidthAiCreationFactor <= kSize, "ai_creation_factor exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthLiegePiety), "liege_piety has an invalid width");
        static_assert(kOffsetLiegePiety + kWidthLiegePiety <= kSize, "liege_piety exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthLiegePrestige), "liege_prestige has an invalid width");
        static_assert(kOffsetLiegePrestige + kWidthLiegePrestige <= kSize, "liege_prestige exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthMilitaryTechpoints), "military_techpoints has an invalid width");
        static_assert(kOffsetMilitaryTechpoints + kWidthMilitaryTechpoints <= kSize, "military_techpoints exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthEconomyTechpoints), "economy_techpoints has an invalid width");
        static_assert(kOffsetEconomyTechpoints + kWidthEconomyTechpoints <= kSize, "economy_techpoints exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCultureTechpoints), "culture_techpoints has an invalid width");
        static_assert(kOffsetCultureTechpoints + kWidthCultureTechpoints <= kSize, "culture_techpoints exceeds kSize");

        inline constexpr Ck2NetKindDesc kKind = {
            "building",
            "buildings",
            kLoaderId,
            kWrapper,
            kDirIndex,
            Ck2NetShape::A1,
            Ck2NetNest::Field,
            kSize,
            kCtorId,
            kPrepareId,
            kFinaliseId,
            Ck2NetScope::Object,
            { kRegistryRva, 0x1u, 0x0u, 0x0u, 0x4u, 0x8u, 0x10u, 0x18u, 0x20u },
            { Ck2NetInsert::HashVector, kInsertId, kPushId },
            Ck2NetIdRule::NextOrdinal,
            kIdField,
            kIdWidth,
            kIdVector,
            Ck2NetIdScan::Vector,
            kNameOffset,
            Ck2NetSave::NameAndOrdinal,
            Ck2NetAfterInsert::ParseVtable3,
            kFields,
            kFieldCount,
            "",
            Ck2NetStatus::Proved,
            "$name,$ordinal,holding_type",
            { "", kParentCreateId, "", kParentField },
            Ck2NetFind::NameHash,
            kFindId,
        };
    }

    namespace cb_type
    {
        inline constexpr Ck2NetId kLoaderId = 0x1112u;
        inline constexpr Ck2NetWrapper kWrapper = Ck2NetWrapper::W4;
        inline constexpr std::uint32_t kDirIndex = 0x20u;
        inline constexpr Ck2NetId kCtorId = 0x1109u;
        inline constexpr Ck2NetId kPrepareId = 0u;
        inline constexpr Ck2NetId kInsertId = 0x1115u;
        inline constexpr Ck2NetId kPushId = 0xa96u;
        inline constexpr Ck2NetId kFinaliseId = 0u;
        inline constexpr std::uint32_t kSize = 0xcd8u;
        inline constexpr std::uint32_t kRegistryRva = 0x1665d90u;
        inline constexpr std::uint32_t kNameOffset = 0x10u;
        inline constexpr std::uint32_t kIdField = 0x0u;
        inline constexpr std::uint32_t kIdWidth = 0x4u;
        inline constexpr std::uint32_t kIdVector = 0x0u;
        inline constexpr Ck2NetId kParentCreateId = 0u;
        inline constexpr std::uint32_t kParentField = 0x0u;
        inline constexpr Ck2NetId kFindId = 0x1116u;

        inline constexpr std::uint32_t kOffsetSprite = 0x38u;
        inline constexpr std::uint32_t kWidthSprite = 0x4u;
        inline constexpr std::uint32_t kOffsetTruceDays = 0x3cu;
        inline constexpr std::uint32_t kWidthTruceDays = 0x4u;
        inline constexpr std::uint32_t kOffsetWarName = 0x40u;
        inline constexpr std::uint32_t kWidthWarName = 0x20u;
        inline constexpr std::uint32_t kOffsetTitleKey = 0x60u;
        inline constexpr std::uint32_t kWidthTitleKey = 0x20u;
        inline constexpr std::uint32_t kOffsetIsValid = 0x80u;
        inline constexpr std::uint32_t kWidthIsValid = 0x0u;
        inline constexpr std::uint32_t kOffsetIsValidTitle = 0xe0u;
        inline constexpr std::uint32_t kWidthIsValidTitle = 0x0u;
        inline constexpr std::uint32_t kOffsetCanUse = 0x140u;
        inline constexpr std::uint32_t kWidthCanUse = 0x0u;
        inline constexpr std::uint32_t kOffsetCanUseGui = 0x1a0u;
        inline constexpr std::uint32_t kWidthCanUseGui = 0x0u;
        inline constexpr std::uint32_t kOffsetCanUseTitle = 0x200u;
        inline constexpr std::uint32_t kWidthCanUseTitle = 0x0u;
        inline constexpr std::uint32_t kOffsetOnAdd = 0x260u;
        inline constexpr std::uint32_t kWidthOnAdd = 0x0u;
        inline constexpr std::uint32_t kOffsetOnAddTitle = 0x2c0u;
        inline constexpr std::uint32_t kWidthOnAddTitle = 0x0u;
        inline constexpr std::uint32_t kOffsetOnAddPosttitle = 0x320u;
        inline constexpr std::uint32_t kWidthOnAddPosttitle = 0x0u;
        inline constexpr std::uint32_t kOffsetOnSuccess = 0x380u;
        inline constexpr std::uint32_t kWidthOnSuccess = 0x0u;
        inline constexpr std::uint32_t kOffsetOnSuccessTitle = 0x3e0u;
        inline constexpr std::uint32_t kWidthOnSuccessTitle = 0x0u;
        inline constexpr std::uint32_t kOffsetOnSuccessPosttitle = 0x440u;
        inline constexpr std::uint32_t kWidthOnSuccessPosttitle = 0x0u;
        inline constexpr std::uint32_t kOffsetOnFail = 0x4a0u;
        inline constexpr std::uint32_t kWidthOnFail = 0x0u;
        inline constexpr std::uint32_t kOffsetOnFailTitle = 0x500u;
        inline constexpr std::uint32_t kWidthOnFailTitle = 0x0u;
        inline constexpr std::uint32_t kOffsetOnFailPosttitle = 0x560u;
        inline constexpr std::uint32_t kWidthOnFailPosttitle = 0x0u;
        inline constexpr std::uint32_t kOffsetOnReverseDemand = 0x5c0u;
        inline constexpr std::uint32_t kWidthOnReverseDemand = 0x0u;
        inline constexpr std::uint32_t kOffsetOnReverseDemandTitle = 0x620u;
        inline constexpr std::uint32_t kWidthOnReverseDemandTitle = 0x0u;
        inline constexpr std::uint32_t kOffsetOnReverseDemandPosttitle = 0x680u;
        inline constexpr std::uint32_t kWidthOnReverseDemandPosttitle = 0x0u;
        inline constexpr std::uint32_t kOffsetOnAttackerLeaderDeath = 0x6e0u;
        inline constexpr std::uint32_t kWidthOnAttackerLeaderDeath = 0x0u;
        inline constexpr std::uint32_t kOffsetOnDefenderLeaderDeath = 0x740u;
        inline constexpr std::uint32_t kWidthOnDefenderLeaderDeath = 0x0u;
        inline constexpr std::uint32_t kOffsetOnThirdpartyDeath = 0x7a0u;
        inline constexpr std::uint32_t kWidthOnThirdpartyDeath = 0x0u;
        inline constexpr std::uint32_t kOffsetOnInvalidation = 0x800u;
        inline constexpr std::uint32_t kWidthOnInvalidation = 0x0u;
        inline constexpr std::uint32_t kOffsetOnInvalidationTitle = 0x860u;
        inline constexpr std::uint32_t kWidthOnInvalidationTitle = 0x0u;
        inline constexpr std::uint32_t kOffsetOnInvalidationPosttitle = 0x8c0u;
        inline constexpr std::uint32_t kWidthOnInvalidationPosttitle = 0x0u;
        inline constexpr std::uint32_t kOffsetAttackerAiVictoryWorth = 0x920u;
        inline constexpr std::uint32_t kWidthAttackerAiVictoryWorth = 0x0u;
        inline constexpr std::uint32_t kOffsetAttackerAiDefeatWorth = 0x9b0u;
        inline constexpr std::uint32_t kWidthAttackerAiDefeatWorth = 0x0u;
        inline constexpr std::uint32_t kOffsetDefenderAiVictoryWorth = 0xa40u;
        inline constexpr std::uint32_t kWidthDefenderAiVictoryWorth = 0x0u;
        inline constexpr std::uint32_t kOffsetDefenderAiDefeatWorth = 0xad0u;
        inline constexpr std::uint32_t kWidthDefenderAiDefeatWorth = 0x0u;
        inline constexpr std::uint32_t kOffsetIsPermanent = 0xbb0u;
        inline constexpr std::uint32_t kWidthIsPermanent = 0x1u;
        inline constexpr std::uint32_t kOffsetOtherDeJureClaim = 0xbb1u;
        inline constexpr std::uint32_t kWidthOtherDeJureClaim = 0x1u;
        inline constexpr std::uint32_t kOffsetIsRevoltCb = 0xbb4u;
        inline constexpr std::uint32_t kWidthIsRevoltCb = 0x1u;
        inline constexpr std::uint32_t kOffsetIsTyrannyCb = 0xbb5u;
        inline constexpr std::uint32_t kWidthIsTyrannyCb = 0x1u;
        inline constexpr std::uint32_t kOffsetAllowWhitepeace = 0xbb8u;
        inline constexpr std::uint32_t kWidthAllowWhitepeace = 0x1u;
        inline constexpr std::uint32_t kOffsetHostileAgainstOthers = 0xbb9u;
        inline constexpr std::uint32_t kWidthHostileAgainstOthers = 0x1u;
        inline constexpr std::uint32_t kOffsetFullHostility = 0xbbau;
        inline constexpr std::uint32_t kWidthFullHostility = 0x1u;
        inline constexpr std::uint32_t kOffsetPressClaim = 0xbbbu;
        inline constexpr std::uint32_t kWidthPressClaim = 0x1u;
        inline constexpr std::uint32_t kOffsetCheckAllTitles = 0xbc0u;
        inline constexpr std::uint32_t kWidthCheckAllTitles = 0x1u;
        inline constexpr std::uint32_t kOffsetCheckAllTradePosts = 0xbc1u;
        inline constexpr std::uint32_t kWidthCheckAllTradePosts = 0x1u;
        inline constexpr std::uint32_t kOffsetCheckActorDirectVassals = 0xbc2u;
        inline constexpr std::uint32_t kWidthCheckActorDirectVassals = 0x1u;
        inline constexpr std::uint32_t kOffsetCheckDeJureTier = 0xbc4u;
        inline constexpr std::uint32_t kWidthCheckDeJureTier = 0x4u;
        inline constexpr std::uint32_t kOffsetCanCallVassals = 0xbc8u;
        inline constexpr std::uint32_t kWidthCanCallVassals = 0x1u;
        inline constexpr std::uint32_t kOffsetCanAskToJoinWar = 0xbc9u;
        inline constexpr std::uint32_t kWidthCanAskToJoinWar = 0x1u;
        inline constexpr std::uint32_t kOffsetReflectTitleholderChange = 0xbcau;
        inline constexpr std::uint32_t kWidthReflectTitleholderChange = 0x1u;
        inline constexpr std::uint32_t kOffsetCanCallAllies = 0xbcbu;
        inline constexpr std::uint32_t kWidthCanCallAllies = 0x1u;
        inline constexpr std::uint32_t kOffsetDefenderCanCallAllies = 0xbccu;
        inline constexpr std::uint32_t kWidthDefenderCanCallAllies = 0x1u;
        inline constexpr std::uint32_t kOffsetCanAttackVassals = 0xbcdu;
        inline constexpr std::uint32_t kWidthCanAttackVassals = 0x1u;
        inline constexpr std::uint32_t kOffsetIsCrusade = 0xbd1u;
        inline constexpr std::uint32_t kWidthIsCrusade = 0x1u;
        inline constexpr std::uint32_t kOffsetIsClaimAll = 0xbd4u;
        inline constexpr std::uint32_t kWidthIsClaimAll = 0x1u;
        inline constexpr std::uint32_t kOffsetMajorRevolt = 0xbdcu;
        inline constexpr std::uint32_t kWidthMajorRevolt = 0x1u;
        inline constexpr std::uint32_t kOffsetIsHolyWar = 0xbddu;
        inline constexpr std::uint32_t kWidthIsHolyWar = 0x1u;
        inline constexpr std::uint32_t kOffsetIsIndependence = 0xbdeu;
        inline constexpr std::uint32_t kWidthIsIndependence = 0x1u;
        inline constexpr std::uint32_t kOffsetAllowDistant = 0xbe0u;
        inline constexpr std::uint32_t kWidthAllowDistant = 0x1u;
        inline constexpr std::uint32_t kOffsetApplyShortOccMod = 0xbe1u;
        inline constexpr std::uint32_t kWidthApplyShortOccMod = 0x1u;
        inline constexpr std::uint32_t kOffsetApplyLongOccMod = 0xbe2u;
        inline constexpr std::uint32_t kWidthApplyLongOccMod = 0x1u;
        inline constexpr std::uint32_t kOffsetAttackerRelHeadIsAlly = 0xbe3u;
        inline constexpr std::uint32_t kWidthAttackerRelHeadIsAlly = 0x1u;
        inline constexpr std::uint32_t kOffsetDefenderRelHeadIsAlly = 0xbe4u;
        inline constexpr std::uint32_t kWidthDefenderRelHeadIsAlly = 0x1u;
        inline constexpr std::uint32_t kOffsetDisplayOnMap = 0xbe5u;
        inline constexpr std::uint32_t kWidthDisplayOnMap = 0x1u;
        inline constexpr std::uint32_t kOffsetAllowedToTargetTributaries = 0xbe6u;
        inline constexpr std::uint32_t kWidthAllowedToTargetTributaries = 0x1u;
        inline constexpr std::uint32_t kOffsetHostagesBlockCb = 0xbe7u;
        inline constexpr std::uint32_t kWidthHostagesBlockCb = 0x1u;
        inline constexpr std::uint32_t kOffsetCapturingAttackerIsCompleteVictory = 0xbe8u;
        inline constexpr std::uint32_t kWidthCapturingAttackerIsCompleteVictory = 0x1u;
        inline constexpr std::uint32_t kOffsetCapturingDefenderIsCompleteVictory = 0xbe9u;
        inline constexpr std::uint32_t kWidthCapturingDefenderIsCompleteVictory = 0x1u;
        inline constexpr std::uint32_t kOffsetPietyCost = 0xbecu;
        inline constexpr std::uint32_t kWidthPietyCost = 0x4u;
        inline constexpr std::uint32_t kOffsetPrestigeCost = 0xbf0u;
        inline constexpr std::uint32_t kWidthPrestigeCost = 0x4u;
        inline constexpr std::uint32_t kOffsetBattleWarscoreMult = 0xbf4u;
        inline constexpr std::uint32_t kWidthBattleWarscoreMult = 0x4u;
        inline constexpr std::uint32_t kOffsetAttTickingWarScoreMultiplier = 0xbf8u;
        inline constexpr std::uint32_t kWidthAttTickingWarScoreMultiplier = 0x4u;
        inline constexpr std::uint32_t kOffsetDefTickingWarScoreMultiplier = 0xbfcu;
        inline constexpr std::uint32_t kWidthDefTickingWarScoreMultiplier = 0x4u;
        inline constexpr std::uint32_t kOffsetMaxDefenderOccupationScore = 0xc00u;
        inline constexpr std::uint32_t kWidthMaxDefenderOccupationScore = 0x4u;
        inline constexpr std::uint32_t kOffsetMaxAttackerOccupationScore = 0xc04u;
        inline constexpr std::uint32_t kWidthMaxAttackerOccupationScore = 0x4u;
        inline constexpr std::uint32_t kOffsetMaxDefenderBattleScore = 0xc08u;
        inline constexpr std::uint32_t kWidthMaxDefenderBattleScore = 0x4u;
        inline constexpr std::uint32_t kOffsetMaxAttackerBattleScore = 0xc0cu;
        inline constexpr std::uint32_t kWidthMaxAttackerBattleScore = 0x4u;
        inline constexpr std::uint32_t kOffsetSortPriority = 0xc10u;
        inline constexpr std::uint32_t kWidthSortPriority = 0x4u;
        inline constexpr std::uint32_t kOffsetDiploViewRegion = 0xc18u;
        inline constexpr std::uint32_t kWidthDiploViewRegion = 0x20u;
        inline constexpr std::uint32_t kOffsetInfamyModifier = 0xc38u;
        inline constexpr std::uint32_t kWidthInfamyModifier = 0x4u;
        inline constexpr std::uint32_t kOffsetAiWillDo = 0xc40u;
        inline constexpr std::uint32_t kWidthAiWillDo = 0x0u;
        inline constexpr std::uint32_t kOffsetDefenderUnoccupiedWarscore = 0xcd0u;
        inline constexpr std::uint32_t kWidthDefenderUnoccupiedWarscore = 0x4u;
        inline constexpr std::uint32_t kOffsetAttackerUnoccupiedWarscore = 0xcd4u;
        inline constexpr std::uint32_t kWidthAttackerUnoccupiedWarscore = 0x4u;
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "sprite", "Sprite", 0x38u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1401AAB80#L42-L46" },
            { "truce_days", "TruceDays", 0x3cu, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1401AAB80#L184-L186" },
            { "war_name", "WarName", 0x40u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x1401AAB80#L122-L133" },
            { "name", "TitleKey", 0x60u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x1401AAB80#L29-L41" },
            { "is_valid", "IsValid", 0x80u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "0", "0x1401AAB80#L113-L117" },
            { "is_valid_title", "IsValidTitle", 0xe0u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "0", "0x1401AAB80#L108-L112" },
            { "can_use", "CanUse", 0x140u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "0", "0x1401AAB80#L193-L197" },
            { "can_use_gui", "CanUseGui", 0x1a0u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "0", "0x1401AAB80#L198-L202" },
            { "can_use_title", "CanUseTitle", 0x200u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "0", "0x1401AAB80#L203-L207" },
            { "on_add", "OnAdd", 0x260u, 0x0u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "0", "0x1401AAB80#L21-L26" },
            { "on_add_title", "OnAddTitle", 0x2c0u, 0x0u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "0", "0x1401AAB80#L88-L92" },
            { "on_add_posttitle", "OnAddPosttitle", 0x320u, 0x0u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "0", "0x1401AAB80#L230-L234" },
            { "on_success", "OnSuccess", 0x380u, 0x0u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "0", "0x1401AAB80#L73-L77" },
            { "on_success_title", "OnSuccessTitle", 0x3e0u, 0x0u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "0", "0x1401AAB80#L93-L97" },
            { "on_success_posttitle", "OnSuccessPosttitle", 0x440u, 0x0u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "0", "0x1401AAB80#L235-L239" },
            { "on_fail", "OnFail", 0x4a0u, 0x0u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "0", "0x1401AAB80#L78-L82" },
            { "on_fail_title", "OnFailTitle", 0x500u, 0x0u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "0", "0x1401AAB80#L98-L102" },
            { "on_fail_posttitle", "OnFailPosttitle", 0x560u, 0x0u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "0", "0x1401AAB80#L240-L244" },
            { "on_reverse_demand", "OnReverseDemand", 0x5c0u, 0x0u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "0", "0x1401AAB80#L83-L87" },
            { "on_reverse_demand_title", "OnReverseDemandTitle", 0x620u, 0x0u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "0", "0x1401AAB80#L103-L107" },
            { "on_reverse_demand_posttitle", "OnReverseDemandPosttitle", 0x680u, 0x0u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "0", "0x1401AAB80#L245-L249" },
            { "on_attacker_leader_death", "OnAttackerLeaderDeath", 0x6e0u, 0x0u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "0", "0x1401AAB80#L143-L147" },
            { "on_defender_leader_death", "OnDefenderLeaderDeath", 0x740u, 0x0u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "0", "0x1401AAB80#L148-L152" },
            { "on_thirdparty_death", "OnThirdpartyDeath", 0x7a0u, 0x0u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "0", "0x1401AAB80#L153-L157" },
            { "on_invalidation", "OnInvalidation", 0x800u, 0x0u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "0", "0x1401AAB80#L322-L327" },
            { "on_invalidation_title", "OnInvalidationTitle", 0x860u, 0x0u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "0", "0x1401AAB80#L356-L361" },
            { "on_invalidation_posttitle", "OnInvalidationPosttitle", 0x8c0u, 0x0u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "0", "0x1401AAB80#L362-L365" },
            { "attacker_ai_victory_worth", "AttackerAiVictoryWorth", 0x920u, 0x0u, 0x0u, Ck2NetValueType::WeightedBlock, kMod, Ck2NetStatus::Proved, "weighted-block", "", "1", "0x1401AAB80#L66-L71" },
            { "attacker_ai_defeat_worth", "AttackerAiDefeatWorth", 0x9b0u, 0x0u, 0x0u, Ck2NetValueType::WeightedBlock, kMod, Ck2NetStatus::Proved, "weighted-block", "", "1", "0x1401AAB80#L167-L171" },
            { "defender_ai_victory_worth", "DefenderAiVictoryWorth", 0xa40u, 0x0u, 0x0u, Ck2NetValueType::WeightedBlock, kMod, Ck2NetStatus::Proved, "weighted-block", "", "1", "0x1401AAB80#L172-L176" },
            { "defender_ai_defeat_worth", "DefenderAiDefeatWorth", 0xad0u, 0x0u, 0x0u, Ck2NetValueType::WeightedBlock, kMod, Ck2NetStatus::Proved, "weighted-block", "", "1", "0x1401AAB80#L177-L181" },
            { "is_permanent", "IsPermanent", 0xbb0u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod | kCreateOnly, Ck2NetStatus::Proved, "raw", "", "0", "0x1401AAB80#L134-L136" },
            { "other_de_jure_claim", "OtherDeJureClaim", 0xbb1u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1401AAB80#L137-L139" },
            { "is_revolt_cb", "IsRevoltCb", 0xbb4u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod | kCreateOnly, Ck2NetStatus::Proved, "raw", "", "0", "0x1401AAB80#L161-L163" },
            { "is_tyranny_cb", "IsTyrannyCb", 0xbb5u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1401AAB80#L332-L340" },
            { "allow_whitepeace", "AllowWhitepeace", 0xbb8u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x1401AAB80#L140-L142" },
            { "hostile_against_others", "HostileAgainstOthers", 0xbb9u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1401AAB80#L187-L189" },
            { "full_hostility", "FullHostility", 0xbbau, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1401AAB80#L368-L369" },
            { "press_claim", "PressClaim", 0xbbbu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1401AAB80#L190-L192" },
            { "check_all_titles", "CheckAllTitles", 0xbc0u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1401AAB80#L208-L210" },
            { "check_all_trade_posts", "CheckAllTradePosts", 0xbc1u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1401AAB80#L211-L213" },
            { "check_actor_direct_vassals", "CheckActorDirectVassals", 0xbc2u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1401AAB80#L255-L257" },
            { "check_de_jure_tier", "CheckDeJureTier", 0xbc4u, 0x4u, 0x0u, Ck2NetValueType::Enum, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1401AAB80#L214-L217" },
            { "can_call_vassals", "CanCallVassals", 0xbc8u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod | kCreateOnly, Ck2NetStatus::Proved, "raw", "", "0", "0x1401AAB80#L218-L220" },
            { "can_ask_to_join_war", "CanAskToJoinWar", 0xbc9u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x1401AAB80#L262-L264" },
            { "reflect_titleholder_change", "ReflectTitleholderChange", 0xbcau, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x1401AAB80#L250-L252" },
            { "can_call_allies", "CanCallAllies", 0xbcbu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x1401AAB80#L258-L261" },
            { "defender_can_call_allies", "DefenderCanCallAllies", 0xbccu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x1401AAB80#L317" },
            { "can_attack_vassals", "CanAttackVassals", 0xbcdu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1401AAB80#L265-L267" },
            { "is_crusade", "IsCrusade", 0xbd1u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1401AAB80#L17-L19" },
            { "is_claim_all", "IsClaimAll", 0xbd4u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1401AAB80#L61-L62" },
            { "major_revolt", "MajorRevolt", 0xbdcu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1401AAB80#L271-L273" },
            { "is_holy_war", "IsHolyWar", 0xbddu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1401AAB80#L225-L228" },
            { "is_independence", "IsIndependence", 0xbdeu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1401AAB80#L158-L160" },
            { "allow_distant", "AllowDistant", 0xbe0u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1401AAB80#L268-L270" },
            { "apply_short_occ_mod", "ApplyShortOccMod", 0xbe1u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x1401AAB80#L57-L59" },
            { "apply_long_occ_mod", "ApplyLongOccMod", 0xbe2u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x1401AAB80#L55" },
            { "attacker_rel_head_is_ally", "AttackerRelHeadIsAlly", 0xbe3u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1401AAB80#L308-L310" },
            { "defender_rel_head_is_ally", "DefenderRelHeadIsAlly", 0xbe4u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1401AAB80#L311-L313" },
            { "display_on_map", "DisplayOnMap", 0xbe5u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x1401AAB80#L300-L302" },
            { "allowed_to_target_tributaries", "AllowedToTargetTributaries", 0xbe6u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x1401AAB80#L328-L330" },
            { "hostages_block_cb", "HostagesBlockCb", 0xbe7u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x1401AAB80#L378-L380" },
            { "capturing_attacker_is_complete_victory", "CapturingAttackerIsCompleteVictory", 0xbe8u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x1401AAB80#L428-L430" },
            { "capturing_defender_is_complete_victory", "CapturingDefenderIsCompleteVictory", 0xbe9u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x1401AAB80#L431-L433" },
            { "piety_cost", "PietyCost", 0xbecu, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1401AAB80#L274-L283" },
            { "prestige_cost", "PrestigeCost", 0xbf0u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1401AAB80#L284-L286" },
            { "battle_warscore_mult", "BattleWarscoreMult", 0xbf4u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "1000", "0x1401AAB80#L304-L307" },
            { "att_ticking_war_score_multiplier", "AttTickingWarScoreMultiplier", 0xbf8u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "1000", "0x1401AAB80#L381-L388" },
            { "def_ticking_war_score_multiplier", "DefTickingWarScoreMultiplier", 0xbfcu, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "1000", "0x1401AAB80#L389-L391" },
            { "max_defender_occupation_score", "MaxDefenderOccupationScore", 0xc00u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "100", "0x1401AAB80#L295-L298" },
            { "max_attacker_occupation_score", "MaxAttackerOccupationScore", 0xc04u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "100", "0x1401AAB80#L373-L375" },
            { "max_defender_battle_score", "MaxDefenderBattleScore", 0xc08u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "-1", "0x1401AAB80#L422-L427" },
            { "max_attacker_battle_score", "MaxAttackerBattleScore", 0xc0cu, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "-1", "0x1401AAB80#L422-L427" },
            { "sort_priority", "SortPriority", 0xc10u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1401AAB80#L436" },
            { "diplo_view_region", "DiploViewRegion", 0xc18u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x1401AAB80#L362-L365" },
            { "infamy_modifier", "InfamyModifier", 0xc38u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "1000", "0x1401AAB80#L333-L336" },
            { "ai_will_do", "AiWillDo", 0xc40u, 0x0u, 0x0u, Ck2NetValueType::WeightedBlock, kMod, Ck2NetStatus::Proved, "weighted-block", "", "1", "0x1401AAB80#L47-L51" },
            { "defender_unoccupied_warscore", "DefenderUnoccupiedWarscore", 0xcd0u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "2", "0x1401AAB80#L408-L421" },
            { "attacker_unoccupied_warscore", "AttackerUnoccupiedWarscore", 0xcd4u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "2", "0x1401AAB80#L394-L407" },
        };
        inline constexpr std::uint32_t kFieldCount = 79u;

        static_assert(sizeof(kFields) / sizeof(kFields[0]) == kFieldCount, "field table length does not match kFieldCount");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");
        static_assert(IsValidFieldWidth(kWidthSprite), "sprite has an invalid width");
        static_assert(kOffsetSprite + kWidthSprite <= kSize, "sprite exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthTruceDays), "truce_days has an invalid width");
        static_assert(kOffsetTruceDays + kWidthTruceDays <= kSize, "truce_days exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthWarName), "war_name has an invalid width");
        static_assert(kOffsetWarName + kWidthWarName <= kSize, "war_name exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthTitleKey), "name has an invalid width");
        static_assert(kOffsetTitleKey + kWidthTitleKey <= kSize, "name exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthIsValid), "is_valid has an invalid width");
        static_assert(IsValidFieldWidth(kWidthIsValidTitle), "is_valid_title has an invalid width");
        static_assert(IsValidFieldWidth(kWidthCanUse), "can_use has an invalid width");
        static_assert(IsValidFieldWidth(kWidthCanUseGui), "can_use_gui has an invalid width");
        static_assert(IsValidFieldWidth(kWidthCanUseTitle), "can_use_title has an invalid width");
        static_assert(IsValidFieldWidth(kWidthOnAdd), "on_add has an invalid width");
        static_assert(IsValidFieldWidth(kWidthOnAddTitle), "on_add_title has an invalid width");
        static_assert(IsValidFieldWidth(kWidthOnAddPosttitle), "on_add_posttitle has an invalid width");
        static_assert(IsValidFieldWidth(kWidthOnSuccess), "on_success has an invalid width");
        static_assert(IsValidFieldWidth(kWidthOnSuccessTitle), "on_success_title has an invalid width");
        static_assert(IsValidFieldWidth(kWidthOnSuccessPosttitle), "on_success_posttitle has an invalid width");
        static_assert(IsValidFieldWidth(kWidthOnFail), "on_fail has an invalid width");
        static_assert(IsValidFieldWidth(kWidthOnFailTitle), "on_fail_title has an invalid width");
        static_assert(IsValidFieldWidth(kWidthOnFailPosttitle), "on_fail_posttitle has an invalid width");
        static_assert(IsValidFieldWidth(kWidthOnReverseDemand), "on_reverse_demand has an invalid width");
        static_assert(IsValidFieldWidth(kWidthOnReverseDemandTitle), "on_reverse_demand_title has an invalid width");
        static_assert(IsValidFieldWidth(kWidthOnReverseDemandPosttitle), "on_reverse_demand_posttitle has an invalid width");
        static_assert(IsValidFieldWidth(kWidthOnAttackerLeaderDeath), "on_attacker_leader_death has an invalid width");
        static_assert(IsValidFieldWidth(kWidthOnDefenderLeaderDeath), "on_defender_leader_death has an invalid width");
        static_assert(IsValidFieldWidth(kWidthOnThirdpartyDeath), "on_thirdparty_death has an invalid width");
        static_assert(IsValidFieldWidth(kWidthOnInvalidation), "on_invalidation has an invalid width");
        static_assert(IsValidFieldWidth(kWidthOnInvalidationTitle), "on_invalidation_title has an invalid width");
        static_assert(IsValidFieldWidth(kWidthOnInvalidationPosttitle), "on_invalidation_posttitle has an invalid width");
        static_assert(IsValidFieldWidth(kWidthAttackerAiVictoryWorth), "attacker_ai_victory_worth has an invalid width");
        static_assert(IsValidFieldWidth(kWidthAttackerAiDefeatWorth), "attacker_ai_defeat_worth has an invalid width");
        static_assert(IsValidFieldWidth(kWidthDefenderAiVictoryWorth), "defender_ai_victory_worth has an invalid width");
        static_assert(IsValidFieldWidth(kWidthDefenderAiDefeatWorth), "defender_ai_defeat_worth has an invalid width");
        static_assert(IsValidFieldWidth(kWidthIsPermanent), "is_permanent has an invalid width");
        static_assert(kOffsetIsPermanent + kWidthIsPermanent <= kSize, "is_permanent exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthOtherDeJureClaim), "other_de_jure_claim has an invalid width");
        static_assert(kOffsetOtherDeJureClaim + kWidthOtherDeJureClaim <= kSize, "other_de_jure_claim exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthIsRevoltCb), "is_revolt_cb has an invalid width");
        static_assert(kOffsetIsRevoltCb + kWidthIsRevoltCb <= kSize, "is_revolt_cb exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthIsTyrannyCb), "is_tyranny_cb has an invalid width");
        static_assert(kOffsetIsTyrannyCb + kWidthIsTyrannyCb <= kSize, "is_tyranny_cb exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAllowWhitepeace), "allow_whitepeace has an invalid width");
        static_assert(kOffsetAllowWhitepeace + kWidthAllowWhitepeace <= kSize, "allow_whitepeace exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthHostileAgainstOthers), "hostile_against_others has an invalid width");
        static_assert(kOffsetHostileAgainstOthers + kWidthHostileAgainstOthers <= kSize, "hostile_against_others exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthFullHostility), "full_hostility has an invalid width");
        static_assert(kOffsetFullHostility + kWidthFullHostility <= kSize, "full_hostility exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthPressClaim), "press_claim has an invalid width");
        static_assert(kOffsetPressClaim + kWidthPressClaim <= kSize, "press_claim exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCheckAllTitles), "check_all_titles has an invalid width");
        static_assert(kOffsetCheckAllTitles + kWidthCheckAllTitles <= kSize, "check_all_titles exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCheckAllTradePosts), "check_all_trade_posts has an invalid width");
        static_assert(kOffsetCheckAllTradePosts + kWidthCheckAllTradePosts <= kSize, "check_all_trade_posts exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCheckActorDirectVassals), "check_actor_direct_vassals has an invalid width");
        static_assert(kOffsetCheckActorDirectVassals + kWidthCheckActorDirectVassals <= kSize, "check_actor_direct_vassals exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCheckDeJureTier), "check_de_jure_tier has an invalid width");
        static_assert(kOffsetCheckDeJureTier + kWidthCheckDeJureTier <= kSize, "check_de_jure_tier exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCanCallVassals), "can_call_vassals has an invalid width");
        static_assert(kOffsetCanCallVassals + kWidthCanCallVassals <= kSize, "can_call_vassals exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCanAskToJoinWar), "can_ask_to_join_war has an invalid width");
        static_assert(kOffsetCanAskToJoinWar + kWidthCanAskToJoinWar <= kSize, "can_ask_to_join_war exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthReflectTitleholderChange), "reflect_titleholder_change has an invalid width");
        static_assert(kOffsetReflectTitleholderChange + kWidthReflectTitleholderChange <= kSize, "reflect_titleholder_change exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCanCallAllies), "can_call_allies has an invalid width");
        static_assert(kOffsetCanCallAllies + kWidthCanCallAllies <= kSize, "can_call_allies exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthDefenderCanCallAllies), "defender_can_call_allies has an invalid width");
        static_assert(kOffsetDefenderCanCallAllies + kWidthDefenderCanCallAllies <= kSize, "defender_can_call_allies exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCanAttackVassals), "can_attack_vassals has an invalid width");
        static_assert(kOffsetCanAttackVassals + kWidthCanAttackVassals <= kSize, "can_attack_vassals exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthIsCrusade), "is_crusade has an invalid width");
        static_assert(kOffsetIsCrusade + kWidthIsCrusade <= kSize, "is_crusade exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthIsClaimAll), "is_claim_all has an invalid width");
        static_assert(kOffsetIsClaimAll + kWidthIsClaimAll <= kSize, "is_claim_all exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthMajorRevolt), "major_revolt has an invalid width");
        static_assert(kOffsetMajorRevolt + kWidthMajorRevolt <= kSize, "major_revolt exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthIsHolyWar), "is_holy_war has an invalid width");
        static_assert(kOffsetIsHolyWar + kWidthIsHolyWar <= kSize, "is_holy_war exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthIsIndependence), "is_independence has an invalid width");
        static_assert(kOffsetIsIndependence + kWidthIsIndependence <= kSize, "is_independence exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAllowDistant), "allow_distant has an invalid width");
        static_assert(kOffsetAllowDistant + kWidthAllowDistant <= kSize, "allow_distant exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthApplyShortOccMod), "apply_short_occ_mod has an invalid width");
        static_assert(kOffsetApplyShortOccMod + kWidthApplyShortOccMod <= kSize, "apply_short_occ_mod exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthApplyLongOccMod), "apply_long_occ_mod has an invalid width");
        static_assert(kOffsetApplyLongOccMod + kWidthApplyLongOccMod <= kSize, "apply_long_occ_mod exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAttackerRelHeadIsAlly), "attacker_rel_head_is_ally has an invalid width");
        static_assert(kOffsetAttackerRelHeadIsAlly + kWidthAttackerRelHeadIsAlly <= kSize, "attacker_rel_head_is_ally exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthDefenderRelHeadIsAlly), "defender_rel_head_is_ally has an invalid width");
        static_assert(kOffsetDefenderRelHeadIsAlly + kWidthDefenderRelHeadIsAlly <= kSize, "defender_rel_head_is_ally exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthDisplayOnMap), "display_on_map has an invalid width");
        static_assert(kOffsetDisplayOnMap + kWidthDisplayOnMap <= kSize, "display_on_map exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAllowedToTargetTributaries), "allowed_to_target_tributaries has an invalid width");
        static_assert(kOffsetAllowedToTargetTributaries + kWidthAllowedToTargetTributaries <= kSize, "allowed_to_target_tributaries exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthHostagesBlockCb), "hostages_block_cb has an invalid width");
        static_assert(kOffsetHostagesBlockCb + kWidthHostagesBlockCb <= kSize, "hostages_block_cb exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCapturingAttackerIsCompleteVictory), "capturing_attacker_is_complete_victory has an invalid width");
        static_assert(kOffsetCapturingAttackerIsCompleteVictory + kWidthCapturingAttackerIsCompleteVictory <= kSize, "capturing_attacker_is_complete_victory exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCapturingDefenderIsCompleteVictory), "capturing_defender_is_complete_victory has an invalid width");
        static_assert(kOffsetCapturingDefenderIsCompleteVictory + kWidthCapturingDefenderIsCompleteVictory <= kSize, "capturing_defender_is_complete_victory exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthPietyCost), "piety_cost has an invalid width");
        static_assert(kOffsetPietyCost + kWidthPietyCost <= kSize, "piety_cost exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthPrestigeCost), "prestige_cost has an invalid width");
        static_assert(kOffsetPrestigeCost + kWidthPrestigeCost <= kSize, "prestige_cost exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthBattleWarscoreMult), "battle_warscore_mult has an invalid width");
        static_assert(kOffsetBattleWarscoreMult + kWidthBattleWarscoreMult <= kSize, "battle_warscore_mult exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAttTickingWarScoreMultiplier), "att_ticking_war_score_multiplier has an invalid width");
        static_assert(kOffsetAttTickingWarScoreMultiplier + kWidthAttTickingWarScoreMultiplier <= kSize, "att_ticking_war_score_multiplier exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthDefTickingWarScoreMultiplier), "def_ticking_war_score_multiplier has an invalid width");
        static_assert(kOffsetDefTickingWarScoreMultiplier + kWidthDefTickingWarScoreMultiplier <= kSize, "def_ticking_war_score_multiplier exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthMaxDefenderOccupationScore), "max_defender_occupation_score has an invalid width");
        static_assert(kOffsetMaxDefenderOccupationScore + kWidthMaxDefenderOccupationScore <= kSize, "max_defender_occupation_score exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthMaxAttackerOccupationScore), "max_attacker_occupation_score has an invalid width");
        static_assert(kOffsetMaxAttackerOccupationScore + kWidthMaxAttackerOccupationScore <= kSize, "max_attacker_occupation_score exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthMaxDefenderBattleScore), "max_defender_battle_score has an invalid width");
        static_assert(kOffsetMaxDefenderBattleScore + kWidthMaxDefenderBattleScore <= kSize, "max_defender_battle_score exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthMaxAttackerBattleScore), "max_attacker_battle_score has an invalid width");
        static_assert(kOffsetMaxAttackerBattleScore + kWidthMaxAttackerBattleScore <= kSize, "max_attacker_battle_score exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthSortPriority), "sort_priority has an invalid width");
        static_assert(kOffsetSortPriority + kWidthSortPriority <= kSize, "sort_priority exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthDiploViewRegion), "diplo_view_region has an invalid width");
        static_assert(kOffsetDiploViewRegion + kWidthDiploViewRegion <= kSize, "diplo_view_region exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthInfamyModifier), "infamy_modifier has an invalid width");
        static_assert(kOffsetInfamyModifier + kWidthInfamyModifier <= kSize, "infamy_modifier exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAiWillDo), "ai_will_do has an invalid width");
        static_assert(IsValidFieldWidth(kWidthDefenderUnoccupiedWarscore), "defender_unoccupied_warscore has an invalid width");
        static_assert(kOffsetDefenderUnoccupiedWarscore + kWidthDefenderUnoccupiedWarscore <= kSize, "defender_unoccupied_warscore exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAttackerUnoccupiedWarscore), "attacker_unoccupied_warscore has an invalid width");
        static_assert(kOffsetAttackerUnoccupiedWarscore + kWidthAttackerUnoccupiedWarscore <= kSize, "attacker_unoccupied_warscore exceeds kSize");

        inline constexpr Ck2NetKindDesc kKind = {
            "cb_type",
            "cb_types",
            kLoaderId,
            kWrapper,
            kDirIndex,
            Ck2NetShape::A1,
            Ck2NetNest::None,
            kSize,
            kCtorId,
            kPrepareId,
            kFinaliseId,
            Ck2NetScope::None,
            { kRegistryRva, 0x1u, 0x0u, 0x0u, 0x4u, 0x8u, 0x10u, 0x18u, 0x20u },
            { Ck2NetInsert::HashVector, kInsertId, kPushId },
            Ck2NetIdRule::None,
            kIdField,
            kIdWidth,
            kIdVector,
            Ck2NetIdScan::None,
            kNameOffset,
            Ck2NetSave::None,
            Ck2NetAfterInsert::ParseVtable3,
            kFields,
            kFieldCount,
            "",
            Ck2NetStatus::Proved,
            "$name",
            { "", kParentCreateId, "", kParentField },
            Ck2NetFind::NameHash,
            kFindId,
        };
    }

    namespace council_position
    {
        inline constexpr Ck2NetId kLoaderId = 0x2036u;
        inline constexpr Ck2NetWrapper kWrapper = Ck2NetWrapper::W3;
        inline constexpr std::uint32_t kDirIndex = 0x32u;
        inline constexpr Ck2NetId kCtorId = 0x2028u;
        inline constexpr Ck2NetId kPrepareId = 0u;
        inline constexpr Ck2NetId kInsertId = 0x1115u;
        inline constexpr Ck2NetId kPushId = 0xa96u;
        inline constexpr Ck2NetId kFinaliseId = 0u;
        inline constexpr std::uint32_t kSize = 0x1b8u;
        inline constexpr std::uint32_t kRegistryRva = 0x1665e38u;
        inline constexpr std::uint32_t kNameOffset = 0x10u;
        inline constexpr std::uint32_t kIdField = 0x0u;
        inline constexpr std::uint32_t kIdWidth = 0x4u;
        inline constexpr std::uint32_t kIdVector = 0x0u;
        inline constexpr Ck2NetId kParentCreateId = 0u;
        inline constexpr std::uint32_t kParentField = 0x0u;
        inline constexpr Ck2NetId kFindId = 0x1116u;

        inline constexpr std::uint32_t kOffsetIcon = 0x50u;
        inline constexpr std::uint32_t kWidthIcon = 0x4u;
        inline constexpr std::uint32_t kOffsetMayRequestLawChange = 0x54u;
        inline constexpr std::uint32_t kWidthMayRequestLawChange = 0x1u;
        inline constexpr std::uint32_t kOffsetPotential = 0x58u;
        inline constexpr std::uint32_t kWidthPotential = 0x8u;
        inline constexpr std::uint32_t kOffsetSelection = 0x60u;
        inline constexpr std::uint32_t kWidthSelection = 0x0u;
        inline constexpr std::uint32_t kOffsetDefaultSelection = 0xf0u;
        inline constexpr std::uint32_t kWidthDefaultSelection = 0x0u;
        inline constexpr std::uint32_t kOffsetWarTarget = 0x180u;
        inline constexpr std::uint32_t kWidthWarTarget = 0x8u;
        inline constexpr std::uint32_t kOffsetVotingPatterns = 0x188u;
        inline constexpr std::uint32_t kWidthVotingPatterns = 0x18u;
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "icon", "Icon", 0x50u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x140408250#L39-L46" },
            { "may_request_law_change", "MayRequestLawChange", 0x54u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x140408250#L118-L125" },
            { "potential", "Potential", 0x58u, 0x8u, 0x0u, Ck2NetValueType::ClauseTriggerPointer, kMod, Ck2NetStatus::Proved, "pointer-trigger", "", "0", "0x140408250#L47-L63" },
            { "selection", "Selection", 0x60u, 0x0u, 0x0u, Ck2NetValueType::WeightedBlock, kMod, Ck2NetStatus::Proved, "weighted-block", "", "1", "0x140408250#L64-L67" },
            { "default_selection", "DefaultSelection", 0xf0u, 0x0u, 0x0u, Ck2NetValueType::WeightedBlock, kMod, Ck2NetStatus::Proved, "weighted-block", "", "1", "0x140408250#L35-L38" },
            { "war_target", "WarTarget", 0x180u, 0x8u, 0x0u, Ck2NetValueType::ClauseTriggerPointer, kMod, Ck2NetStatus::Proved, "pointer-trigger", "", "0", "0x140408250#L70-L85" },
            { "voting_patterns", "VotingPatterns", 0x188u, 0x18u, 0x0u, Ck2NetValueType::CouncilVotingList, kMod, Ck2NetStatus::Proved, "council-voting-list", "", "", "0x140408250#L86-L116" },
        };
        inline constexpr std::uint32_t kFieldCount = 7u;

        static_assert(sizeof(kFields) / sizeof(kFields[0]) == kFieldCount, "field table length does not match kFieldCount");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");
        static_assert(IsValidFieldWidth(kWidthIcon), "icon has an invalid width");
        static_assert(kOffsetIcon + kWidthIcon <= kSize, "icon exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthMayRequestLawChange), "may_request_law_change has an invalid width");
        static_assert(kOffsetMayRequestLawChange + kWidthMayRequestLawChange <= kSize, "may_request_law_change exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthPotential), "potential has an invalid width");
        static_assert(kOffsetPotential + kWidthPotential <= kSize, "potential exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthSelection), "selection has an invalid width");
        static_assert(IsValidFieldWidth(kWidthDefaultSelection), "default_selection has an invalid width");
        static_assert(IsValidFieldWidth(kWidthWarTarget), "war_target has an invalid width");
        static_assert(kOffsetWarTarget + kWidthWarTarget <= kSize, "war_target exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthVotingPatterns), "voting_patterns has an invalid width");
        static_assert(kOffsetVotingPatterns + kWidthVotingPatterns <= kSize, "voting_patterns exceeds kSize");

        inline constexpr Ck2NetKindDesc kKind = {
            "council_position",
            "council_positions",
            kLoaderId,
            kWrapper,
            kDirIndex,
            Ck2NetShape::A1,
            Ck2NetNest::None,
            kSize,
            kCtorId,
            kPrepareId,
            kFinaliseId,
            Ck2NetScope::None,
            { kRegistryRva, 0x1u, 0x0u, 0x0u, 0x4u, 0x8u, 0x10u, 0x18u, 0x20u },
            { Ck2NetInsert::HashVector, kInsertId, kPushId },
            Ck2NetIdRule::None,
            kIdField,
            kIdWidth,
            kIdVector,
            Ck2NetIdScan::None,
            kNameOffset,
            Ck2NetSave::None,
            Ck2NetAfterInsert::None,
            kFields,
            kFieldCount,
            "council_voting",
            Ck2NetStatus::Proved,
            "$name",
            { "", kParentCreateId, "", kParentField },
            Ck2NetFind::NameHash,
            kFindId,
        };
    }

    namespace council_voting
    {
        inline constexpr Ck2NetId kLoaderId = 0x2037u;
        inline constexpr Ck2NetWrapper kWrapper = Ck2NetWrapper::W3;
        inline constexpr std::uint32_t kDirIndex = 0x33u;
        inline constexpr Ck2NetId kCtorId = 0x0u;
        inline constexpr Ck2NetId kPrepareId = 0u;
        inline constexpr Ck2NetId kInsertId = 0x1115u;
        inline constexpr Ck2NetId kPushId = 0xa96u;
        inline constexpr Ck2NetId kFinaliseId = 0u;
        inline constexpr std::uint32_t kSize = 0x60u;
        inline constexpr std::uint32_t kRegistryRva = 0x1665e38u;
        inline constexpr std::uint32_t kNameOffset = 0x10u;
        inline constexpr std::uint32_t kIdField = 0x0u;
        inline constexpr std::uint32_t kIdWidth = 0x4u;
        inline constexpr std::uint32_t kIdVector = 0x0u;
        inline constexpr Ck2NetId kParentCreateId = 0u;
        inline constexpr std::uint32_t kParentField = 0x0u;
        inline constexpr Ck2NetId kFindId = 0x1116u;

        inline constexpr std::uint32_t kOffsetIcon = 0x30u;
        inline constexpr std::uint32_t kWidthIcon = 0x4u;
        inline constexpr std::uint32_t kOffsetPatternType = 0x34u;
        inline constexpr std::uint32_t kWidthPatternType = 0x4u;
        inline constexpr std::uint32_t kOffsetTriggers = 0x38u;
        inline constexpr std::uint32_t kWidthTriggers = 0x18u;
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "icon", "Icon", 0x30u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x1404078E0#L33-L37; 0x140409450#L283" },
            { "pattern_type", "PatternType", 0x34u, 0x4u, 0x0u, Ck2NetValueType::Enum, kMod, Ck2NetStatus::Proved, "raw", "", "3", "0x1404078E0#L39-L64; 0x140409450#L284" },
            { "triggers", "Triggers", 0x38u, 0x18u, 0x0u, Ck2NetValueType::TriggerMap, kMod, Ck2NetStatus::Proved, "trigger-map", "", "", "0x1404078E0#L65-L119" },
        };
        inline constexpr std::uint32_t kFieldCount = 3u;

        static_assert(sizeof(kFields) / sizeof(kFields[0]) == kFieldCount, "field table length does not match kFieldCount");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");
        static_assert(IsValidFieldWidth(kWidthIcon), "icon has an invalid width");
        static_assert(kOffsetIcon + kWidthIcon <= kSize, "icon exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthPatternType), "pattern_type has an invalid width");
        static_assert(kOffsetPatternType + kWidthPatternType <= kSize, "pattern_type exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthTriggers), "triggers has an invalid width");
        static_assert(kOffsetTriggers + kWidthTriggers <= kSize, "triggers exceeds kSize");

        inline constexpr Ck2NetKindDesc kKind = {
            "council_voting",
            "council_voting",
            kLoaderId,
            kWrapper,
            kDirIndex,
            Ck2NetShape::A1,
            Ck2NetNest::None,
            kSize,
            kCtorId,
            kPrepareId,
            kFinaliseId,
            Ck2NetScope::None,
            { kRegistryRva, 0x1u, 0x28u, 0x0u, 0x4u, 0x8u, 0x10u, 0x18u, 0x20u },
            { Ck2NetInsert::HashVector, kInsertId, kPushId },
            Ck2NetIdRule::None,
            kIdField,
            kIdWidth,
            kIdVector,
            Ck2NetIdScan::None,
            kNameOffset,
            Ck2NetSave::None,
            Ck2NetAfterInsert::None,
            kFields,
            kFieldCount,
            "",
            Ck2NetStatus::Proved,
            "$name",
            { "", kParentCreateId, "", kParentField },
            Ck2NetFind::NameHash,
            kFindId,
        };
    }

    namespace culture
    {
        inline constexpr Ck2NetId kLoaderId = 0x2241u;
        inline constexpr Ck2NetWrapper kWrapper = Ck2NetWrapper::W4;
        inline constexpr std::uint32_t kDirIndex = 0x1au;
        inline constexpr Ck2NetId kCtorId = 0x224bu;
        inline constexpr Ck2NetId kPrepareId = 0u;
        inline constexpr Ck2NetId kInsertId = 0x2268u;
        inline constexpr Ck2NetId kPushId = 0xb54u;
        inline constexpr Ck2NetId kFinaliseId = 0u;
        inline constexpr std::uint32_t kSize = 0x830u;
        inline constexpr std::uint32_t kRegistryRva = 0x176d9d0u;
        inline constexpr std::uint32_t kNameOffset = 0xc0u;
        inline constexpr std::uint32_t kIdField = 0x0u;
        inline constexpr std::uint32_t kIdWidth = 0x4u;
        inline constexpr std::uint32_t kIdVector = 0x0u;
        inline constexpr Ck2NetId kParentCreateId = 0x2244u;
        inline constexpr std::uint32_t kParentField = 0x128u;
        inline constexpr Ck2NetId kFindId = 0x2269u;

        inline constexpr std::uint32_t kOffsetGroup = 0x0u;
        inline constexpr std::uint32_t kWidthGroup = 0x0u;
        inline constexpr std::uint32_t kOffsetGraphicalCulture = 0x158u;
        inline constexpr std::uint32_t kWidthGraphicalCulture = 0x0u;
        inline constexpr std::uint32_t kOffsetGraphicalCultures = 0x158u;
        inline constexpr std::uint32_t kWidthGraphicalCultures = 0x18u;
        inline constexpr std::uint32_t kOffsetSecondGraphicalCulture = 0x158u;
        inline constexpr std::uint32_t kWidthSecondGraphicalCulture = 0x0u;
        inline constexpr std::uint32_t kOffsetUnitGraphicalCulture = 0x170u;
        inline constexpr std::uint32_t kWidthUnitGraphicalCulture = 0x0u;
        inline constexpr std::uint32_t kOffsetUnitGraphicalCultures = 0x170u;
        inline constexpr std::uint32_t kWidthUnitGraphicalCultures = 0x18u;
        inline constexpr std::uint32_t kOffsetModifier = 0x188u;
        inline constexpr std::uint32_t kWidthModifier = 0x8u;
        inline constexpr std::uint32_t kOffsetSecondaryEventPictures = 0x198u;
        inline constexpr std::uint32_t kWidthSecondaryEventPictures = 0x20u;
        inline constexpr std::uint32_t kOffsetMaleNames = 0x1b8u;
        inline constexpr std::uint32_t kWidthMaleNames = 0x18u;
        inline constexpr std::uint32_t kOffsetFemaleNames = 0x208u;
        inline constexpr std::uint32_t kWidthFemaleNames = 0x18u;
        inline constexpr std::uint32_t kOffsetAlternateStart = 0x258u;
        inline constexpr std::uint32_t kWidthAlternateStart = 0x0u;
        inline constexpr std::uint32_t kOffsetPrefix = 0x2b8u;
        inline constexpr std::uint32_t kWidthPrefix = 0x1u;
        inline constexpr std::uint32_t kOffsetHorde = 0x2b9u;
        inline constexpr std::uint32_t kWidthHorde = 0x1u;
        inline constexpr std::uint32_t kOffsetDynastyTitleNames = 0x2bau;
        inline constexpr std::uint32_t kWidthDynastyTitleNames = 0x1u;
        inline constexpr std::uint32_t kOffsetFounderNamedDynasties = 0x2bbu;
        inline constexpr std::uint32_t kWidthFounderNamedDynasties = 0x1u;
        inline constexpr std::uint32_t kOffsetDisinheritFromBlinding = 0x2bcu;
        inline constexpr std::uint32_t kWidthDisinheritFromBlinding = 0x1u;
        inline constexpr std::uint32_t kOffsetUsedForRandom = 0x2bdu;
        inline constexpr std::uint32_t kWidthUsedForRandom = 0x1u;
        inline constexpr std::uint32_t kOffsetDukesCalledKings = 0x2beu;
        inline constexpr std::uint32_t kWidthDukesCalledKings = 0x1u;
        inline constexpr std::uint32_t kOffsetCountTitlesHidden = 0x2bfu;
        inline constexpr std::uint32_t kWidthCountTitlesHidden = 0x1u;
        inline constexpr std::uint32_t kOffsetBaronTitlesHidden = 0x2c0u;
        inline constexpr std::uint32_t kWidthBaronTitlesHidden = 0x1u;
        inline constexpr std::uint32_t kOffsetSeafarer = 0x2c1u;
        inline constexpr std::uint32_t kWidthSeafarer = 0x1u;
        inline constexpr std::uint32_t kOffsetAllowLooting = 0x2c2u;
        inline constexpr std::uint32_t kWidthAllowLooting = 0x1u;
        inline constexpr std::uint32_t kOffsetAllowInRulerDesigner = 0x2c3u;
        inline constexpr std::uint32_t kWidthAllowInRulerDesigner = 0x1u;
        inline constexpr std::uint32_t kOffsetCastes = 0x2c4u;
        inline constexpr std::uint32_t kWidthCastes = 0x1u;
        inline constexpr std::uint32_t kOffsetNomadicInAltStart = 0x2c5u;
        inline constexpr std::uint32_t kWidthNomadicInAltStart = 0x1u;
        inline constexpr std::uint32_t kOffsetFeminist = 0x2c6u;
        inline constexpr std::uint32_t kWidthFeminist = 0x1u;
        inline constexpr std::uint32_t kOffsetDynastyNameFirst = 0x2c7u;
        inline constexpr std::uint32_t kWidthDynastyNameFirst = 0x1u;
        inline constexpr std::uint32_t kOffsetGrammarTransform = 0x2c8u;
        inline constexpr std::uint32_t kWidthGrammarTransform = 0x4u;
        inline constexpr std::uint32_t kOffsetMalePatronym = 0x2d0u;
        inline constexpr std::uint32_t kWidthMalePatronym = 0x20u;
        inline constexpr std::uint32_t kOffsetFemalePatronym = 0x2f0u;
        inline constexpr std::uint32_t kWidthFemalePatronym = 0x20u;
        inline constexpr std::uint32_t kOffsetFromDynastyPrefix = 0x310u;
        inline constexpr std::uint32_t kWidthFromDynastyPrefix = 0x20u;
        inline constexpr std::uint32_t kOffsetFromDynastySuffix = 0x330u;
        inline constexpr std::uint32_t kWidthFromDynastySuffix = 0x20u;
        inline constexpr std::uint32_t kOffsetBastardDynastyPrefix = 0x350u;
        inline constexpr std::uint32_t kWidthBastardDynastyPrefix = 0x20u;
        inline constexpr std::uint32_t kOffsetTribalName = 0x370u;
        inline constexpr std::uint32_t kWidthTribalName = 0x20u;
        inline constexpr std::uint32_t kOffsetPatGrfNameChance = 0x390u;
        inline constexpr std::uint32_t kWidthPatGrfNameChance = 0x4u;
        inline constexpr std::uint32_t kOffsetMatGrfNameChance = 0x394u;
        inline constexpr std::uint32_t kWidthMatGrfNameChance = 0x4u;
        inline constexpr std::uint32_t kOffsetFatherNameChance = 0x398u;
        inline constexpr std::uint32_t kWidthFatherNameChance = 0x4u;
        inline constexpr std::uint32_t kOffsetPatGrmNameChance = 0x39cu;
        inline constexpr std::uint32_t kWidthPatGrmNameChance = 0x4u;
        inline constexpr std::uint32_t kOffsetMatGrmNameChance = 0x3a0u;
        inline constexpr std::uint32_t kWidthMatGrmNameChance = 0x4u;
        inline constexpr std::uint32_t kOffsetMotherNameChance = 0x3a4u;
        inline constexpr std::uint32_t kWidthMotherNameChance = 0x4u;
        inline constexpr std::uint32_t kOffsetParent = 0x3f8u;
        inline constexpr std::uint32_t kWidthParent = 0x8u;
        inline constexpr std::uint32_t kOffsetIsNameRandomized = 0x82au;
        inline constexpr std::uint32_t kWidthIsNameRandomized = 0x1u;
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "group", "Group", 0x0u, 0x0u, 0x0u, Ck2NetValueType::ParentName, kMod | kCreateOnly, Ck2NetStatus::Proved, "parent-name", "", "", "0x14045D030#L410-L444; 0x14045DD90#L109" },
            { "graphical_culture", "GraphicalCulture", 0x158u, 0x0u, 0x0u, Ck2NetValueType::GraphicalCultureRef, kMod, Ck2NetStatus::Proved, "graphical-culture-single", "", "", "0x14045EAC0#L168-L208" },
            { "graphical_cultures", "GraphicalCultures", 0x158u, 0x18u, 0x0u, Ck2NetValueType::GraphicalCultureList, kMod, Ck2NetStatus::Proved, "graphical-culture-list", "", "", "0x14045EAC0#L467-L571" },
            { "second_graphical_culture", "SecondGraphicalCulture", 0x158u, 0x0u, 0x0u, Ck2NetValueType::GraphicalCultureRef, kMod, Ck2NetStatus::Proved, "graphical-culture-append", "", "", "0x14045EAC0#L50-L110" },
            { "unit_graphical_culture", "UnitGraphicalCulture", 0x170u, 0x0u, 0x0u, Ck2NetValueType::GraphicalCultureRef, kMod, Ck2NetStatus::Proved, "graphical-culture-single", "", "", "0x14045EAC0#L596-L635" },
            { "unit_graphical_cultures", "UnitGraphicalCultures", 0x170u, 0x18u, 0x0u, Ck2NetValueType::GraphicalCultureList, kMod, Ck2NetStatus::Proved, "graphical-culture-list", "", "", "0x14045EAC0#L636-L712" },
            { "modifier", "Modifier", 0x188u, 0x8u, 0x0u, Ck2NetValueType::EventModifierName, kMod, Ck2NetStatus::Proved, "event-modifier-name", "", "0", "0x14045EAC0#L209-L214" },
            { "secondary_event_pictures", "SecondaryEventPictures", 0x198u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x14045EAC0#L433-L449" },
            { "male_names", "MaleNames", 0x1b8u, 0x18u, 0x0u, Ck2NetValueType::NameList, kMod | kCreateOnly, Ck2NetStatus::Proved, "culture-name-list", "", "", "0x14045EAC0#L224-L274" },
            { "female_names", "FemaleNames", 0x208u, 0x18u, 0x0u, Ck2NetValueType::NameList, kMod | kCreateOnly, Ck2NetStatus::Proved, "culture-name-list", "", "", "0x14045EAC0#L275-L325" },
            { "alternate_start", "AlternateStart", 0x258u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x14045EAC0#L582-L587; 0x14045DD90#L152-L156" },
            { "prefix", "Prefix", 0x2b8u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14045EAC0#L327-L329" },
            { "horde", "Horde", 0x2b9u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14045EAC0#L395-L397" },
            { "dynasty_title_names", "DynastyTitleNames", 0x2bau, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14045EAC0#L398-L400" },
            { "founder_named_dynasties", "FounderNamedDynasties", 0x2bbu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14045EAC0#L349-L351" },
            { "disinherit_from_blinding", "DisinheritFromBlinding", 0x2bcu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14045EAC0#L401-L403" },
            { "used_for_random", "UsedForRandom", 0x2bdu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x14045EAC0#L404-L406; 0x14045DD90#L157" },
            { "dukes_called_kings", "DukesCalledKings", 0x2beu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14045EAC0#L407-L409" },
            { "count_titles_hidden", "CountTitlesHidden", 0x2bfu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14045EAC0#L390-L393" },
            { "baron_titles_hidden", "BaronTitlesHidden", 0x2c0u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14045EAC0#L410-L412" },
            { "seafarer", "Seafarer", 0x2c1u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14045EAC0#L463-L466" },
            { "allow_looting", "AllowLooting", 0x2c2u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14045EAC0#L416-L419" },
            { "allow_in_ruler_designer", "AllowInRulerDesigner", 0x2c3u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x14045EAC0#L450-L453; 0x14045DD90#L158" },
            { "castes", "Castes", 0x2c4u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14045EAC0#L573-L576" },
            { "nomadic_in_alt_start", "NomadicInAltStart", 0x2c5u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14045EAC0#L588-L591" },
            { "feminist", "Feminist", 0x2c6u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14045EAC0#L429-L432" },
            { "dynasty_name_first", "DynastyNameFirst", 0x2c7u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14045EAC0#L458-L461" },
            { "grammar_transform", "GrammarTransform", 0x2c8u, 0x4u, 0x0u, Ck2NetValueType::Enum, kMod, Ck2NetStatus::Proved, "raw", "", "4", "0x14045EAC0#L353-L384" },
            { "male_patronym", "MalePatronym", 0x2d0u, 0x20u, 0x0u, Ck2NetValueType::String, kMod, Ck2NetStatus::Proved, "engine-string", "", "", "0x14045EAC0#L331-L336" },
            { "female_patronym", "FemalePatronym", 0x2f0u, 0x20u, 0x0u, Ck2NetValueType::String, kMod, Ck2NetStatus::Proved, "engine-string", "", "", "0x14045EAC0#L220-L223" },
            { "from_dynasty_prefix", "FromDynastyPrefix", 0x310u, 0x20u, 0x0u, Ck2NetValueType::String, kMod, Ck2NetStatus::Proved, "engine-string", "", "", "0x14045EAC0#L337-L340" },
            { "from_dynasty_suffix", "FromDynastySuffix", 0x330u, 0x20u, 0x0u, Ck2NetValueType::String, kMod, Ck2NetStatus::Proved, "engine-string", "", "", "0x14045EAC0#L341-L344" },
            { "bastard_dynasty_prefix", "BastardDynastyPrefix", 0x350u, 0x20u, 0x0u, Ck2NetValueType::String, kMod, Ck2NetStatus::Proved, "engine-string", "", "", "0x14045EAC0#L345-L348" },
            { "tribal_name", "TribalName", 0x370u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "TRIBAL_NAME_PROV", "0x14045EAC0#L385-L389; 0x14045DD90#L210-L212" },
            { "pat_grf_name_chance", "PatGrfNameChance", 0x390u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "30", "0x14045EAC0#L118-L121" },
            { "mat_grf_name_chance", "MatGrfNameChance", 0x394u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "10", "0x14045EAC0#L150-L153" },
            { "father_name_chance", "FatherNameChance", 0x398u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "5", "0x14045EAC0#L154-L157" },
            { "pat_grm_name_chance", "PatGrmNameChance", 0x39cu, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "10", "0x14045EAC0#L158-L163" },
            { "mat_grm_name_chance", "MatGrmNameChance", 0x3a0u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "30", "0x14045EAC0#L146-L149" },
            { "mother_name_chance", "MotherNameChance", 0x3a4u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "5", "0x14045EAC0#L164-L167" },
            { "parent", "Parent", 0x3f8u, 0x8u, 0x0u, Ck2NetValueType::CultureRef, kMod | kCreateOnly, Ck2NetStatus::Proved, "culture-ref", "", "", "0x14045EAC0#L132-L143" },
            { "is_name_randomized", "IsNameRandomized", 0x82au, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14045EAC0#L592-L595" },
        };
        inline constexpr std::uint32_t kFieldCount = 42u;

        static_assert(sizeof(kFields) / sizeof(kFields[0]) == kFieldCount, "field table length does not match kFieldCount");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");
        static_assert(IsValidFieldWidth(kWidthGroup), "group has an invalid width");
        static_assert(IsValidFieldWidth(kWidthGraphicalCulture), "graphical_culture has an invalid width");
        static_assert(IsValidFieldWidth(kWidthGraphicalCultures), "graphical_cultures has an invalid width");
        static_assert(kOffsetGraphicalCultures + kWidthGraphicalCultures <= kSize, "graphical_cultures exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthSecondGraphicalCulture), "second_graphical_culture has an invalid width");
        static_assert(IsValidFieldWidth(kWidthUnitGraphicalCulture), "unit_graphical_culture has an invalid width");
        static_assert(IsValidFieldWidth(kWidthUnitGraphicalCultures), "unit_graphical_cultures has an invalid width");
        static_assert(kOffsetUnitGraphicalCultures + kWidthUnitGraphicalCultures <= kSize, "unit_graphical_cultures exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthModifier), "modifier has an invalid width");
        static_assert(kOffsetModifier + kWidthModifier <= kSize, "modifier exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthSecondaryEventPictures), "secondary_event_pictures has an invalid width");
        static_assert(kOffsetSecondaryEventPictures + kWidthSecondaryEventPictures <= kSize, "secondary_event_pictures exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthMaleNames), "male_names has an invalid width");
        static_assert(kOffsetMaleNames + kWidthMaleNames <= kSize, "male_names exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthFemaleNames), "female_names has an invalid width");
        static_assert(kOffsetFemaleNames + kWidthFemaleNames <= kSize, "female_names exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAlternateStart), "alternate_start has an invalid width");
        static_assert(IsValidFieldWidth(kWidthPrefix), "prefix has an invalid width");
        static_assert(kOffsetPrefix + kWidthPrefix <= kSize, "prefix exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthHorde), "horde has an invalid width");
        static_assert(kOffsetHorde + kWidthHorde <= kSize, "horde exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthDynastyTitleNames), "dynasty_title_names has an invalid width");
        static_assert(kOffsetDynastyTitleNames + kWidthDynastyTitleNames <= kSize, "dynasty_title_names exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthFounderNamedDynasties), "founder_named_dynasties has an invalid width");
        static_assert(kOffsetFounderNamedDynasties + kWidthFounderNamedDynasties <= kSize, "founder_named_dynasties exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthDisinheritFromBlinding), "disinherit_from_blinding has an invalid width");
        static_assert(kOffsetDisinheritFromBlinding + kWidthDisinheritFromBlinding <= kSize, "disinherit_from_blinding exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthUsedForRandom), "used_for_random has an invalid width");
        static_assert(kOffsetUsedForRandom + kWidthUsedForRandom <= kSize, "used_for_random exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthDukesCalledKings), "dukes_called_kings has an invalid width");
        static_assert(kOffsetDukesCalledKings + kWidthDukesCalledKings <= kSize, "dukes_called_kings exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCountTitlesHidden), "count_titles_hidden has an invalid width");
        static_assert(kOffsetCountTitlesHidden + kWidthCountTitlesHidden <= kSize, "count_titles_hidden exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthBaronTitlesHidden), "baron_titles_hidden has an invalid width");
        static_assert(kOffsetBaronTitlesHidden + kWidthBaronTitlesHidden <= kSize, "baron_titles_hidden exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthSeafarer), "seafarer has an invalid width");
        static_assert(kOffsetSeafarer + kWidthSeafarer <= kSize, "seafarer exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAllowLooting), "allow_looting has an invalid width");
        static_assert(kOffsetAllowLooting + kWidthAllowLooting <= kSize, "allow_looting exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAllowInRulerDesigner), "allow_in_ruler_designer has an invalid width");
        static_assert(kOffsetAllowInRulerDesigner + kWidthAllowInRulerDesigner <= kSize, "allow_in_ruler_designer exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCastes), "castes has an invalid width");
        static_assert(kOffsetCastes + kWidthCastes <= kSize, "castes exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthNomadicInAltStart), "nomadic_in_alt_start has an invalid width");
        static_assert(kOffsetNomadicInAltStart + kWidthNomadicInAltStart <= kSize, "nomadic_in_alt_start exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthFeminist), "feminist has an invalid width");
        static_assert(kOffsetFeminist + kWidthFeminist <= kSize, "feminist exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthDynastyNameFirst), "dynasty_name_first has an invalid width");
        static_assert(kOffsetDynastyNameFirst + kWidthDynastyNameFirst <= kSize, "dynasty_name_first exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthGrammarTransform), "grammar_transform has an invalid width");
        static_assert(kOffsetGrammarTransform + kWidthGrammarTransform <= kSize, "grammar_transform exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthMalePatronym), "male_patronym has an invalid width");
        static_assert(kOffsetMalePatronym + kWidthMalePatronym <= kSize, "male_patronym exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthFemalePatronym), "female_patronym has an invalid width");
        static_assert(kOffsetFemalePatronym + kWidthFemalePatronym <= kSize, "female_patronym exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthFromDynastyPrefix), "from_dynasty_prefix has an invalid width");
        static_assert(kOffsetFromDynastyPrefix + kWidthFromDynastyPrefix <= kSize, "from_dynasty_prefix exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthFromDynastySuffix), "from_dynasty_suffix has an invalid width");
        static_assert(kOffsetFromDynastySuffix + kWidthFromDynastySuffix <= kSize, "from_dynasty_suffix exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthBastardDynastyPrefix), "bastard_dynasty_prefix has an invalid width");
        static_assert(kOffsetBastardDynastyPrefix + kWidthBastardDynastyPrefix <= kSize, "bastard_dynasty_prefix exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthTribalName), "tribal_name has an invalid width");
        static_assert(kOffsetTribalName + kWidthTribalName <= kSize, "tribal_name exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthPatGrfNameChance), "pat_grf_name_chance has an invalid width");
        static_assert(kOffsetPatGrfNameChance + kWidthPatGrfNameChance <= kSize, "pat_grf_name_chance exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthMatGrfNameChance), "mat_grf_name_chance has an invalid width");
        static_assert(kOffsetMatGrfNameChance + kWidthMatGrfNameChance <= kSize, "mat_grf_name_chance exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthFatherNameChance), "father_name_chance has an invalid width");
        static_assert(kOffsetFatherNameChance + kWidthFatherNameChance <= kSize, "father_name_chance exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthPatGrmNameChance), "pat_grm_name_chance has an invalid width");
        static_assert(kOffsetPatGrmNameChance + kWidthPatGrmNameChance <= kSize, "pat_grm_name_chance exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthMatGrmNameChance), "mat_grm_name_chance has an invalid width");
        static_assert(kOffsetMatGrmNameChance + kWidthMatGrmNameChance <= kSize, "mat_grm_name_chance exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthMotherNameChance), "mother_name_chance has an invalid width");
        static_assert(kOffsetMotherNameChance + kWidthMotherNameChance <= kSize, "mother_name_chance exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthParent), "parent has an invalid width");
        static_assert(kOffsetParent + kWidthParent <= kSize, "parent exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthIsNameRandomized), "is_name_randomized has an invalid width");
        static_assert(kOffsetIsNameRandomized + kWidthIsNameRandomized <= kSize, "is_name_randomized exceeds kSize");

        inline constexpr Ck2NetKindDesc kKind = {
            "culture",
            "cultures",
            kLoaderId,
            kWrapper,
            kDirIndex,
            Ck2NetShape::D,
            Ck2NetNest::Object,
            kSize,
            kCtorId,
            kPrepareId,
            kFinaliseId,
            Ck2NetScope::None,
            { kRegistryRva, 0x1u, 0x0u, 0x0u, 0x4u, 0x8u, 0x10u, 0x18u, 0x20u },
            { Ck2NetInsert::Parent, kInsertId, kPushId },
            Ck2NetIdRule::None,
            kIdField,
            kIdWidth,
            kIdVector,
            Ck2NetIdScan::None,
            kNameOffset,
            Ck2NetSave::Name,
            Ck2NetAfterInsert::CultureAliasMaps,
            kFields,
            kFieldCount,
            "culture_group",
            Ck2NetStatus::Proved,
            "$group,$name",
            { "culture_group", kParentCreateId, "group+0x10 list (+0x18 last, +0x20 count) + DB +0x00 name hash", kParentField },
            Ck2NetFind::NameHash,
            kFindId,
        };
    }

    namespace culture_group
    {
        inline constexpr Ck2NetId kLoaderId = 0x2241u;
        inline constexpr Ck2NetWrapper kWrapper = Ck2NetWrapper::W4;
        inline constexpr std::uint32_t kDirIndex = 0x1au;
        inline constexpr Ck2NetId kCtorId = 0x2244u;
        inline constexpr Ck2NetId kPrepareId = 0u;
        inline constexpr Ck2NetId kInsertId = 0x0u;
        inline constexpr Ck2NetId kPushId = 0xb54u;
        inline constexpr Ck2NetId kFinaliseId = 0u;
        inline constexpr std::uint32_t kSize = 0x168u;
        inline constexpr std::uint32_t kRegistryRva = 0x176d9d0u;
        inline constexpr std::uint32_t kNameOffset = 0x58u;
        inline constexpr std::uint32_t kIdField = 0x0u;
        inline constexpr std::uint32_t kIdWidth = 0x4u;
        inline constexpr std::uint32_t kIdVector = 0x0u;
        inline constexpr Ck2NetId kParentCreateId = 0u;
        inline constexpr std::uint32_t kParentField = 0x0u;
        inline constexpr Ck2NetId kFindId = 0x2242u;

        inline constexpr std::uint32_t kOffsetGraphicalCulture = 0x28u;
        inline constexpr std::uint32_t kWidthGraphicalCulture = 0x0u;
        inline constexpr std::uint32_t kOffsetGraphicalCultures = 0x28u;
        inline constexpr std::uint32_t kWidthGraphicalCultures = 0x18u;
        inline constexpr std::uint32_t kOffsetSecondGraphicalCulture = 0x28u;
        inline constexpr std::uint32_t kWidthSecondGraphicalCulture = 0x0u;
        inline constexpr std::uint32_t kOffsetUnitGraphicalCulture = 0x40u;
        inline constexpr std::uint32_t kWidthUnitGraphicalCulture = 0x0u;
        inline constexpr std::uint32_t kOffsetUnitGraphicalCultures = 0x40u;
        inline constexpr std::uint32_t kWidthUnitGraphicalCultures = 0x18u;
        inline constexpr std::uint32_t kOffsetAlternateStart = 0x108u;
        inline constexpr std::uint32_t kWidthAlternateStart = 0x0u;
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "graphical_culture", "GraphicalCulture", 0x28u, 0x0u, 0x0u, Ck2NetValueType::GraphicalCultureRef, kMod, Ck2NetStatus::Proved, "graphical-culture-single", "", "", "0x14045D030#L183-L221" },
            { "graphical_cultures", "GraphicalCultures", 0x28u, 0x18u, 0x0u, Ck2NetValueType::GraphicalCultureList, kMod, Ck2NetStatus::Proved, "graphical-culture-list", "", "", "0x14045D030#L45-L165" },
            { "second_graphical_culture", "SecondGraphicalCulture", 0x28u, 0x0u, 0x0u, Ck2NetValueType::GraphicalCultureRef, kMod, Ck2NetStatus::Proved, "graphical-culture-append", "", "", "0x14045D030#L223-L282" },
            { "unit_graphical_culture", "UnitGraphicalCulture", 0x40u, 0x0u, 0x0u, Ck2NetValueType::GraphicalCultureRef, kMod, Ck2NetStatus::Proved, "graphical-culture-single", "", "", "0x14045D030#L290-L328" },
            { "unit_graphical_cultures", "UnitGraphicalCultures", 0x40u, 0x18u, 0x0u, Ck2NetValueType::GraphicalCultureList, kMod, Ck2NetStatus::Proved, "graphical-culture-list", "", "", "0x14045D030#L329-L404" },
            { "alternate_start", "AlternateStart", 0x108u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x14045D030#L286-L289; 0x14045C850#L94-L99" },
        };
        inline constexpr std::uint32_t kFieldCount = 6u;

        static_assert(sizeof(kFields) / sizeof(kFields[0]) == kFieldCount, "field table length does not match kFieldCount");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");
        static_assert(IsValidFieldWidth(kWidthGraphicalCulture), "graphical_culture has an invalid width");
        static_assert(IsValidFieldWidth(kWidthGraphicalCultures), "graphical_cultures has an invalid width");
        static_assert(kOffsetGraphicalCultures + kWidthGraphicalCultures <= kSize, "graphical_cultures exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthSecondGraphicalCulture), "second_graphical_culture has an invalid width");
        static_assert(IsValidFieldWidth(kWidthUnitGraphicalCulture), "unit_graphical_culture has an invalid width");
        static_assert(IsValidFieldWidth(kWidthUnitGraphicalCultures), "unit_graphical_cultures has an invalid width");
        static_assert(kOffsetUnitGraphicalCultures + kWidthUnitGraphicalCultures <= kSize, "unit_graphical_cultures exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAlternateStart), "alternate_start has an invalid width");

        inline constexpr Ck2NetKindDesc kKind = {
            "culture_group",
            "cultures",
            kLoaderId,
            kWrapper,
            kDirIndex,
            Ck2NetShape::D,
            Ck2NetNest::None,
            kSize,
            kCtorId,
            kPrepareId,
            kFinaliseId,
            Ck2NetScope::None,
            { kRegistryRva, 0x1u, 0x0u, 0x0u, 0x4u, 0x8u, 0x10u, 0x18u, 0x20u },
            { Ck2NetInsert::Vector, kInsertId, kPushId },
            Ck2NetIdRule::None,
            kIdField,
            kIdWidth,
            kIdVector,
            Ck2NetIdScan::None,
            kNameOffset,
            Ck2NetSave::Name,
            Ck2NetAfterInsert::None,
            kFields,
            kFieldCount,
            "",
            Ck2NetStatus::Proved,
            "$name",
            { "", kParentCreateId, "", kParentField },
            Ck2NetFind::NameScan,
            kFindId,
        };
    }

    namespace defined_text
    {
        inline constexpr Ck2NetId kLoaderId = 0x227bu;
        inline constexpr Ck2NetWrapper kWrapper = Ck2NetWrapper::W4;
        inline constexpr std::uint32_t kDirIndex = 0x3au;
        inline constexpr Ck2NetId kCtorId = 0x0u;
        inline constexpr Ck2NetId kPrepareId = 0u;
        inline constexpr Ck2NetId kInsertId = 0u;
        inline constexpr Ck2NetId kPushId = 0xa96u;
        inline constexpr Ck2NetId kFinaliseId = 0u;
        inline constexpr std::uint32_t kSize = 0x58u;
        inline constexpr std::uint32_t kRegistryRva = 0x1665e68u;
        inline constexpr std::uint32_t kNameOffset = 0x10u;
        inline constexpr std::uint32_t kIdField = 0x0u;
        inline constexpr std::uint32_t kIdWidth = 0x4u;
        inline constexpr std::uint32_t kIdVector = 0x0u;
        inline constexpr Ck2NetId kParentCreateId = 0u;
        inline constexpr std::uint32_t kParentField = 0x0u;
        inline constexpr Ck2NetId kFindId = 0u;

        inline constexpr const Ck2NetFieldDesc* kFields = nullptr;
        inline constexpr std::uint32_t kFieldCount = 0u;

        static_assert(kFieldCount == 0u, "a kind with no field row must carry a null table");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");

        inline constexpr Ck2NetKindDesc kKind = {
            "defined_text",
            "customizable_localisation",
            kLoaderId,
            kWrapper,
            kDirIndex,
            Ck2NetShape::A3,
            Ck2NetNest::None,
            kSize,
            kCtorId,
            kPrepareId,
            kFinaliseId,
            Ck2NetScope::None,
            { kRegistryRva, 0x1u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x8u, 0x10u },
            { Ck2NetInsert::Vector, kInsertId, kPushId },
            Ck2NetIdRule::None,
            kIdField,
            kIdWidth,
            kIdVector,
            Ck2NetIdScan::None,
            kNameOffset,
            Ck2NetSave::None,
            Ck2NetAfterInsert::None,
            kFields,
            kFieldCount,
            "",
            Ck2NetStatus::Proved,
            "$name",
            { "", kParentCreateId, "", kParentField },
            Ck2NetFind::None,
            kFindId,
        };
    }

    namespace event_modifier
    {
        inline constexpr Ck2NetId kLoaderId = 0x3babu;
        inline constexpr Ck2NetWrapper kWrapper = Ck2NetWrapper::W3;
        inline constexpr std::uint32_t kDirIndex = 0x17u;
        inline constexpr Ck2NetId kCtorId = 0x3ba0u;
        inline constexpr Ck2NetId kPrepareId = 0u;
        inline constexpr Ck2NetId kInsertId = 0x3bb9u;
        inline constexpr Ck2NetId kPushId = 0xa96u;
        inline constexpr Ck2NetId kFinaliseId = 0u;
        inline constexpr std::uint32_t kSize = 0x420u;
        inline constexpr std::uint32_t kRegistryRva = 0x17726d8u;
        inline constexpr std::uint32_t kNameOffset = 0x368u;
        inline constexpr std::uint32_t kIdField = 0x0u;
        inline constexpr std::uint32_t kIdWidth = 0x4u;
        inline constexpr std::uint32_t kIdVector = 0x0u;
        inline constexpr Ck2NetId kParentCreateId = 0u;
        inline constexpr std::uint32_t kParentField = 0x0u;
        inline constexpr Ck2NetId kFindId = 0x101au;

        inline constexpr std::uint32_t kOffsetIcon = 0x340u;
        inline constexpr std::uint32_t kWidthIcon = 0x4u;
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "icon", "Icon", 0x340u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x14086D420#L28-L32 (token 0xb3 = 179 icon: FID_conflict_atoi then a store at param_1+0x340); ctor default -1 at 0x14086CD20#L59" },
        };
        inline constexpr std::uint32_t kFieldCount = 1u;

        static_assert(sizeof(kFields) / sizeof(kFields[0]) == kFieldCount, "field table length does not match kFieldCount");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");
        static_assert(IsValidFieldWidth(kWidthIcon), "icon has an invalid width");
        static_assert(kOffsetIcon + kWidthIcon <= kSize, "icon exceeds kSize");

        inline constexpr Ck2NetKindDesc kKind = {
            "event_modifier",
            "event_modifiers",
            kLoaderId,
            kWrapper,
            kDirIndex,
            Ck2NetShape::A1,
            Ck2NetNest::None,
            kSize,
            kCtorId,
            kPrepareId,
            kFinaliseId,
            Ck2NetScope::None,
            { kRegistryRva, 0x1u, 0x0u, 0x0u, 0x4u, 0x8u, 0x10u, 0x18u, 0x20u },
            { Ck2NetInsert::HashVector, kInsertId, kPushId },
            Ck2NetIdRule::None,
            kIdField,
            kIdWidth,
            kIdVector,
            Ck2NetIdScan::None,
            kNameOffset,
            Ck2NetSave::Name,
            Ck2NetAfterInsert::None,
            kFields,
            kFieldCount,
            "",
            Ck2NetStatus::Proved,
            "$name",
            { "", kParentCreateId, "", kParentField },
            Ck2NetFind::NameHash,
            kFindId,
        };
    }

    namespace execution_method
    {
        inline constexpr Ck2NetId kLoaderId = 0x1b15u;
        inline constexpr Ck2NetWrapper kWrapper = Ck2NetWrapper::W4;
        inline constexpr std::uint32_t kDirIndex = 0x37u;
        inline constexpr Ck2NetId kCtorId = 0x1b0bu;
        inline constexpr Ck2NetId kPrepareId = 0u;
        inline constexpr Ck2NetId kInsertId = 0x0u;
        inline constexpr Ck2NetId kPushId = 0xa96u;
        inline constexpr Ck2NetId kFinaliseId = 0u;
        inline constexpr std::uint32_t kSize = 0x168u;
        inline constexpr std::uint32_t kRegistryRva = 0x13d6bf8u;
        inline constexpr std::uint32_t kNameOffset = 0x0u;
        inline constexpr std::uint32_t kIdField = 0x0u;
        inline constexpr std::uint32_t kIdWidth = 0x4u;
        inline constexpr std::uint32_t kIdVector = 0x0u;
        inline constexpr Ck2NetId kParentCreateId = 0u;
        inline constexpr std::uint32_t kParentField = 0x0u;
        inline constexpr Ck2NetId kFindId = 0u;

        inline constexpr std::uint32_t kOffsetDeath = 0x10u;
        inline constexpr std::uint32_t kWidthDeath = 0x4u;
        inline constexpr std::uint32_t kOffsetTrigger = 0x18u;
        inline constexpr std::uint32_t kWidthTrigger = 0x0u;
        inline constexpr std::uint32_t kOffsetWeightMultiplier = 0x78u;
        inline constexpr std::uint32_t kWidthWeightMultiplier = 0x0u;
        inline constexpr std::uint32_t kOffsetExtraEffect = 0x108u;
        inline constexpr std::uint32_t kWidthExtraEffect = 0x0u;
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "death", "Death", 0x10u, 0x4u, 0x0u, Ck2NetValueType::TokenId, kMod, Ck2NetStatus::Proved, "token-id-string", "", "0x2E5A", "0x1403564A0#L16-L30; 0x140354810#L11" },
            { "trigger", "Trigger", 0x18u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x1403564A0#L31-L33; 0x140354810#L12-L13" },
            { "weight_multiplier", "WeightMultiplier", 0x78u, 0x0u, 0x0u, Ck2NetValueType::WeightedBlock, kMod, Ck2NetStatus::Proved, "weighted-block", "", "1", "0x1403564A0#L34-L36; 0x140354810#L14-L15" },
            { "extra_effect", "ExtraEffect", 0x108u, 0x0u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x1403564A0#L37-L39; 0x140354810#L16" },
        };
        inline constexpr std::uint32_t kFieldCount = 4u;

        static_assert(sizeof(kFields) / sizeof(kFields[0]) == kFieldCount, "field table length does not match kFieldCount");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");
        static_assert(IsValidFieldWidth(kWidthDeath), "death has an invalid width");
        static_assert(kOffsetDeath + kWidthDeath <= kSize, "death exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthTrigger), "trigger has an invalid width");
        static_assert(IsValidFieldWidth(kWidthWeightMultiplier), "weight_multiplier has an invalid width");
        static_assert(IsValidFieldWidth(kWidthExtraEffect), "extra_effect has an invalid width");

        inline constexpr Ck2NetKindDesc kKind = {
            "execution_method",
            "execution_methods",
            kLoaderId,
            kWrapper,
            kDirIndex,
            Ck2NetShape::A2,
            Ck2NetNest::None,
            kSize,
            kCtorId,
            kPrepareId,
            kFinaliseId,
            Ck2NetScope::None,
            { kRegistryRva, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x10u, 0x18u, 0x20u },
            { Ck2NetInsert::Vector, kInsertId, kPushId },
            Ck2NetIdRule::None,
            kIdField,
            kIdWidth,
            kIdVector,
            Ck2NetIdScan::None,
            kNameOffset,
            Ck2NetSave::None,
            Ck2NetAfterInsert::ParseVtable3,
            kFields,
            kFieldCount,
            "",
            Ck2NetStatus::Proved,
            "",
            { "", kParentCreateId, "", kParentField },
            Ck2NetFind::None,
            kFindId,
        };
    }

    namespace game_rule
    {
        inline constexpr Ck2NetId kLoaderId = 0x341eu;
        inline constexpr Ck2NetWrapper kWrapper = Ck2NetWrapper::W2;
        inline constexpr std::uint32_t kDirIndex = 0x38u;
        inline constexpr Ck2NetId kCtorId = 0x3424u;
        inline constexpr Ck2NetId kPrepareId = 0u;
        inline constexpr Ck2NetId kInsertId = 0u;
        inline constexpr Ck2NetId kPushId = 0x343bu;
        inline constexpr Ck2NetId kFinaliseId = 0x3423u;
        inline constexpr std::uint32_t kSize = 0x90u;
        inline constexpr std::uint32_t kRegistryRva = 0x13d6c70u;
        inline constexpr std::uint32_t kNameOffset = 0x0u;
        inline constexpr std::uint32_t kIdField = 0x10u;
        inline constexpr std::uint32_t kIdWidth = 0x4u;
        inline constexpr std::uint32_t kIdVector = 0x28u;
        inline constexpr Ck2NetId kParentCreateId = 0u;
        inline constexpr std::uint32_t kParentField = 0x0u;
        inline constexpr Ck2NetId kFindId = 0x3421u;

        inline constexpr std::uint32_t kOffsetOptions = 0x18u;
        inline constexpr std::uint32_t kWidthOptions = 0x18u;
        inline constexpr std::uint32_t kOffsetTitle = 0x30u;
        inline constexpr std::uint32_t kWidthTitle = 0x20u;
        inline constexpr std::uint32_t kOffsetGroup = 0x70u;
        inline constexpr std::uint32_t kWidthGroup = 0x18u;
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "option", "Options", 0x18u, 0x18u, 0x0u, Ck2NetValueType::OptionList, kMod | kRequired, Ck2NetStatus::Proved, "engine-option-list", "", "", "0x140730910#L94-L112 (key 0x287b = option: a 0x60-byte option template { vtable 0x141067290, 0x18e at +0x08, id -1 at +0x10 } is parsed by 0x140c35610 and pushed into the rule's vector at +0x18 by FUN_140732680, stride 0x60); each record's id is at +0x10 (0x140730D30#L33-L43), text at +0x18 (#L44-L57) and desc at +0x38 (#L58-L70)" },
            { "name", "Title", 0x30u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x140730910#L24-L33 (key 0x1b = name: the token text at parser+0x43c is assigned into the std::string at rule+0x30 through FUN_1400b1240); the string is the rule's title key (game:common/game_rules/00_game_rules.txt#L19 writes name = \"RULE_EPIDEMICS\") and the ctor leaves it empty (0x1407307E0#L26-L34)" },
            { "group", "Group", 0x70u, 0x18u, 0x0u, Ck2NetValueType::LocKeyList, kMod, Ck2NetStatus::Proved, "engine-string-list", "", "", "0x140730910#L35-L92 (key 0x3f = group: the token text is appended to the std::vector<std::string> at rule+0x70 - 0x20-byte elements, grown through FUN_14016a170, FUN_1400b1240#L44-L60); 0x1407303A0#L30-L36 seeds the manager's group list with RULE_GROUP_ALL and unions every rule's +0x70 names into it" },
        };
        inline constexpr std::uint32_t kFieldCount = 3u;

        static_assert(sizeof(kFields) / sizeof(kFields[0]) == kFieldCount, "field table length does not match kFieldCount");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");
        static_assert(kIdField + kIdWidth <= kSize, "the ordinal runs past kSize");
        static_assert(IsValidFieldWidth(kWidthOptions), "option has an invalid width");
        static_assert(kOffsetOptions + kWidthOptions <= kSize, "option exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthTitle), "name has an invalid width");
        static_assert(kOffsetTitle + kWidthTitle <= kSize, "name exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthGroup), "group has an invalid width");
        static_assert(kOffsetGroup + kWidthGroup <= kSize, "group exceeds kSize");

        inline constexpr Ck2NetKindDesc kKind = {
            "game_rule",
            "game_rules",
            kLoaderId,
            kWrapper,
            kDirIndex,
            Ck2NetShape::E,
            Ck2NetNest::Field,
            kSize,
            kCtorId,
            kPrepareId,
            kFinaliseId,
            Ck2NetScope::Collection,
            { kRegistryRva, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x10u, 0x18u, 0x20u },
            { Ck2NetInsert::Value, kInsertId, kPushId },
            Ck2NetIdRule::None,
            kIdField,
            kIdWidth,
            kIdVector,
            Ck2NetIdScan::None,
            kNameOffset,
            Ck2NetSave::None,
            Ck2NetAfterInsert::None,
            kFields,
            kFieldCount,
            "",
            Ck2NetStatus::Proved,
            "$id",
            { "", kParentCreateId, "", kParentField },
            Ck2NetFind::TokenSearch,
            kFindId,
        };
    }

    namespace government
    {
        inline constexpr Ck2NetId kLoaderId = 0x22b6u;
        inline constexpr Ck2NetWrapper kWrapper = Ck2NetWrapper::W3;
        inline constexpr std::uint32_t kDirIndex = 0x24u;
        inline constexpr Ck2NetId kCtorId = 0x36f6u;
        inline constexpr Ck2NetId kPrepareId = 0u;
        inline constexpr Ck2NetId kInsertId = 0x1019u;
        inline constexpr Ck2NetId kPushId = 0xa96u;
        inline constexpr Ck2NetId kFinaliseId = 0u;
        inline constexpr std::uint32_t kSize = 0x1978u;
        inline constexpr std::uint32_t kRegistryRva = 0x176dad8u;
        inline constexpr std::uint32_t kNameOffset = 0x368u;
        inline constexpr std::uint32_t kIdField = 0x0u;
        inline constexpr std::uint32_t kIdWidth = 0x4u;
        inline constexpr std::uint32_t kIdVector = 0x0u;
        inline constexpr Ck2NetId kParentCreateId = 0u;
        inline constexpr std::uint32_t kParentField = 0x0u;
        inline constexpr Ck2NetId kFindId = 0x101au;

        inline constexpr std::uint32_t kOffsetFromPotential = 0x3a8u;
        inline constexpr std::uint32_t kWidthFromPotential = 0x8u;
        inline constexpr std::uint32_t kOffsetThirdPartyPotential = 0x3b0u;
        inline constexpr std::uint32_t kWidthThirdPartyPotential = 0x8u;
        inline constexpr std::uint32_t kOffsetPotential = 0x3b8u;
        inline constexpr std::uint32_t kWidthPotential = 0x8u;
        inline constexpr std::uint32_t kOffsetThirdPartyAllow = 0x3c8u;
        inline constexpr std::uint32_t kWidthThirdPartyAllow = 0x0u;
        inline constexpr std::uint32_t kOffsetAllow = 0x428u;
        inline constexpr std::uint32_t kWidthAllow = 0x0u;
        inline constexpr std::uint32_t kOffsetRevokeAllowed = 0x488u;
        inline constexpr std::uint32_t kWidthRevokeAllowed = 0x0u;
        inline constexpr std::uint32_t kOffsetEffect = 0x4e8u;
        inline constexpr std::uint32_t kWidthEffect = 0x0u;
        inline constexpr std::uint32_t kOffsetPassEffect = 0x548u;
        inline constexpr std::uint32_t kWidthPassEffect = 0x0u;
        inline constexpr std::uint32_t kOffsetRevokeEffect = 0x5a8u;
        inline constexpr std::uint32_t kWidthRevokeEffect = 0x0u;
        inline constexpr std::uint32_t kOffsetDemesneSize = 0x908u;
        inline constexpr std::uint32_t kWidthDemesneSize = 0x4u;
        inline constexpr std::uint32_t kOffsetVassalLimit = 0x90cu;
        inline constexpr std::uint32_t kWidthVassalLimit = 0x4u;
        inline constexpr std::uint32_t kOffsetPreferredHoldings = 0x940u;
        inline constexpr std::uint32_t kWidthPreferredHoldings = 0x18u;
        inline constexpr std::uint32_t kOffsetAllowedHoldings = 0x958u;
        inline constexpr std::uint32_t kWidthAllowedHoldings = 0x18u;
        inline constexpr std::uint32_t kOffsetAllowedHoldingsCulture = 0x970u;
        inline constexpr std::uint32_t kWidthAllowedHoldingsCulture = 0x18u;
        inline constexpr std::uint32_t kOffsetAllowedHoldingsReligion = 0x988u;
        inline constexpr std::uint32_t kWidthAllowedHoldingsReligion = 0x18u;
        inline constexpr std::uint32_t kOffsetAllowedHoldingsCultureAndReligion = 0x9a0u;
        inline constexpr std::uint32_t kWidthAllowedHoldingsCultureAndReligion = 0x18u;
        inline constexpr std::uint32_t kOffsetBuildsWithPrestige = 0x9b8u;
        inline constexpr std::uint32_t kWidthBuildsWithPrestige = 0x18u;
        inline constexpr std::uint32_t kOffsetBuildsWithPiety = 0x9d0u;
        inline constexpr std::uint32_t kWidthBuildsWithPiety = 0x18u;
        inline constexpr std::uint32_t kOffsetAcceptsLiegeGovernments = 0xb08u;
        inline constexpr std::uint32_t kWidthAcceptsLiegeGovernments = 0x18u;
        inline constexpr std::uint32_t kOffsetAcceptsLiegeGovernmentsCulture = 0xb20u;
        inline constexpr std::uint32_t kWidthAcceptsLiegeGovernmentsCulture = 0x18u;
        inline constexpr std::uint32_t kOffsetAcceptsLiegeGovernmentsReligion = 0xb38u;
        inline constexpr std::uint32_t kWidthAcceptsLiegeGovernmentsReligion = 0x18u;
        inline constexpr std::uint32_t kOffsetAcceptsLiegeGovernmentsCultureAndReligion = 0xb50u;
        inline constexpr std::uint32_t kWidthAcceptsLiegeGovernmentsCultureAndReligion = 0x18u;
        inline constexpr std::uint32_t kOffsetFreeRevokeOnGovernments = 0xb68u;
        inline constexpr std::uint32_t kWidthFreeRevokeOnGovernments = 0x18u;
        inline constexpr std::uint32_t kOffsetFreeRevokeOnGovernmentsCulture = 0xb80u;
        inline constexpr std::uint32_t kWidthFreeRevokeOnGovernmentsCulture = 0x18u;
        inline constexpr std::uint32_t kOffsetFreeRevokeOnGovernmentsReligion = 0xb98u;
        inline constexpr std::uint32_t kWidthFreeRevokeOnGovernmentsReligion = 0x18u;
        inline constexpr std::uint32_t kOffsetFreeRevokeOnGovernmentsCultureAndReligion = 0xbb0u;
        inline constexpr std::uint32_t kWidthFreeRevokeOnGovernmentsCultureAndReligion = 0x18u;
        inline constexpr std::uint32_t kOffsetIgnoreInVassalLimitCalculation = 0xbc8u;
        inline constexpr std::uint32_t kWidthIgnoreInVassalLimitCalculation = 0x18u;
        inline constexpr std::uint32_t kOffsetVassalCallToArms = 0xbe0u;
        inline constexpr std::uint32_t kWidthVassalCallToArms = 0x18u;
        inline constexpr std::uint32_t kOffsetNoVassalTax = 0xbf8u;
        inline constexpr std::uint32_t kWidthNoVassalTax = 0x18u;
        inline constexpr std::uint32_t kOffsetForcedContract = 0xc10u;
        inline constexpr std::uint32_t kWidthForcedContract = 0x18u;
        inline constexpr std::uint32_t kOffsetFreeRevokeOnTiers = 0xc28u;
        inline constexpr std::uint32_t kWidthFreeRevokeOnTiers = 0x18u;
        inline constexpr std::uint32_t kOffsetFreeRevokeOnTiersCulture = 0xc40u;
        inline constexpr std::uint32_t kWidthFreeRevokeOnTiersCulture = 0x18u;
        inline constexpr std::uint32_t kOffsetFreeRevokeOnTiersReligion = 0xc58u;
        inline constexpr std::uint32_t kWidthFreeRevokeOnTiersReligion = 0x18u;
        inline constexpr std::uint32_t kOffsetFreeRevokeOnTiersCultureAndReligion = 0xc70u;
        inline constexpr std::uint32_t kWidthFreeRevokeOnTiersCultureAndReligion = 0x18u;
        inline constexpr std::uint32_t kOffsetFrameSuffix = 0x18e8u;
        inline constexpr std::uint32_t kWidthFrameSuffix = 0x20u;
        inline constexpr std::uint32_t kOffsetTitlePrefix = 0x1908u;
        inline constexpr std::uint32_t kWidthTitlePrefix = 0x20u;
        inline constexpr std::uint32_t kOffsetMaxConsorts = 0x1928u;
        inline constexpr std::uint32_t kWidthMaxConsorts = 0x4u;
        inline constexpr std::uint32_t kOffsetCommanderLimit = 0x192cu;
        inline constexpr std::uint32_t kWidthCommanderLimit = 0x4u;
        inline constexpr std::uint32_t kOffsetCapitalMoveDelay = 0x1930u;
        inline constexpr std::uint32_t kWidthCapitalMoveDelay = 0x4u;
        inline constexpr std::uint32_t kOffsetMaxLiegeLevy = 0x1934u;
        inline constexpr std::uint32_t kWidthMaxLiegeLevy = 0x4u;
        inline constexpr std::uint32_t kOffsetMaxLiegeTax = 0x1938u;
        inline constexpr std::uint32_t kWidthMaxLiegeTax = 0x4u;
        inline constexpr std::uint32_t kOffsetAggression = 0x193cu;
        inline constexpr std::uint32_t kWidthAggression = 0x4u;
        inline constexpr std::uint32_t kOffsetFeudal = 0x196cu;
        inline constexpr std::uint32_t kWidthFeudal = 0x0u;
        inline constexpr std::uint32_t kOffsetMerchantRepublic = 0x196cu;
        inline constexpr std::uint32_t kWidthMerchantRepublic = 0x0u;
        inline constexpr std::uint32_t kOffsetNomadic = 0x196cu;
        inline constexpr std::uint32_t kWidthNomadic = 0x0u;
        inline constexpr std::uint32_t kOffsetRepublic = 0x196cu;
        inline constexpr std::uint32_t kWidthRepublic = 0x0u;
        inline constexpr std::uint32_t kOffsetTheocracy = 0x196cu;
        inline constexpr std::uint32_t kWidthTheocracy = 0x0u;
        inline constexpr std::uint32_t kOffsetTribal = 0x196cu;
        inline constexpr std::uint32_t kWidthTribal = 0x0u;
        inline constexpr std::uint32_t kOffsetUsesDecadence = 0x196cu;
        inline constexpr std::uint32_t kWidthUsesDecadence = 0x0u;
        inline constexpr std::uint32_t kOffsetUsesJizyaTax = 0x196cu;
        inline constexpr std::uint32_t kWidthUsesJizyaTax = 0x0u;
        inline constexpr std::uint32_t kOffsetAllowLooting = 0x196du;
        inline constexpr std::uint32_t kWidthAllowLooting = 0x0u;
        inline constexpr std::uint32_t kOffsetAllowTitleRevokation = 0x196du;
        inline constexpr std::uint32_t kWidthAllowTitleRevokation = 0x0u;
        inline constexpr std::uint32_t kOffsetAllowsMatrilinealMarriage = 0x196du;
        inline constexpr std::uint32_t kWidthAllowsMatrilinealMarriage = 0x0u;
        inline constexpr std::uint32_t kOffsetCanImprisonWithoutReason = 0x196du;
        inline constexpr std::uint32_t kWidthCanImprisonWithoutReason = 0x0u;
        inline constexpr std::uint32_t kOffsetCanRevokeWithoutReason = 0x196du;
        inline constexpr std::uint32_t kWidthCanRevokeWithoutReason = 0x0u;
        inline constexpr std::uint32_t kOffsetIgnoresDeJureLaws = 0x196du;
        inline constexpr std::uint32_t kWidthIgnoresDeJureLaws = 0x0u;
        inline constexpr std::uint32_t kOffsetUsesPietyForLawChange = 0x196du;
        inline constexpr std::uint32_t kWidthUsesPietyForLawChange = 0x0u;
        inline constexpr std::uint32_t kOffsetUsesPrestigeForLawChange = 0x196du;
        inline constexpr std::uint32_t kWidthUsesPrestigeForLawChange = 0x0u;
        inline constexpr std::uint32_t kOffsetBaronsNeedDynasty = 0x196eu;
        inline constexpr std::uint32_t kWidthBaronsNeedDynasty = 0x0u;
        inline constexpr std::uint32_t kOffsetCanBuildCastle = 0x196eu;
        inline constexpr std::uint32_t kWidthCanBuildCastle = 0x0u;
        inline constexpr std::uint32_t kOffsetCanBuildCity = 0x196eu;
        inline constexpr std::uint32_t kWidthCanBuildCity = 0x0u;
        inline constexpr std::uint32_t kOffsetCanBuildHoldings = 0x196eu;
        inline constexpr std::uint32_t kWidthCanBuildHoldings = 0x0u;
        inline constexpr std::uint32_t kOffsetCanCreateEmpires = 0x196eu;
        inline constexpr std::uint32_t kWidthCanCreateEmpires = 0x0u;
        inline constexpr std::uint32_t kOffsetCanCreateKingdoms = 0x196eu;
        inline constexpr std::uint32_t kWidthCanCreateKingdoms = 0x0u;
        inline constexpr std::uint32_t kOffsetCanUsurpKingdomsAndEmpires = 0x196eu;
        inline constexpr std::uint32_t kWidthCanUsurpKingdomsAndEmpires = 0x0u;
        inline constexpr std::uint32_t kOffsetDukesCalledKings = 0x196eu;
        inline constexpr std::uint32_t kWidthDukesCalledKings = 0x0u;
        inline constexpr std::uint32_t kOffsetHaveGenderLaws = 0x196eu;
        inline constexpr std::uint32_t kWidthHaveGenderLaws = 0x0u;
        inline constexpr std::uint32_t kOffsetCanBeGrantedKingdomsAndEmpiresByOtherGovernment = 0x196fu;
        inline constexpr std::uint32_t kWidthCanBeGrantedKingdomsAndEmpiresByOtherGovernment = 0x0u;
        inline constexpr std::uint32_t kOffsetCanBeGrantedKingdomsAndEmpiresByOtherGovernmentGroup = 0x196fu;
        inline constexpr std::uint32_t kWidthCanBeGrantedKingdomsAndEmpiresByOtherGovernmentGroup = 0x0u;
        inline constexpr std::uint32_t kOffsetCanBuildForts = 0x196fu;
        inline constexpr std::uint32_t kWidthCanBuildForts = 0x0u;
        inline constexpr std::uint32_t kOffsetCanBuildHospitals = 0x196fu;
        inline constexpr std::uint32_t kWidthCanBuildHospitals = 0x0u;
        inline constexpr std::uint32_t kOffsetCanBuildTemple = 0x196fu;
        inline constexpr std::uint32_t kWidthCanBuildTemple = 0x0u;
        inline constexpr std::uint32_t kOffsetCanBuildTribal = 0x196fu;
        inline constexpr std::uint32_t kWidthCanBuildTribal = 0x0u;
        inline constexpr std::uint32_t kOffsetCanGrantKingdomsAndEmpiresToOtherGovernment = 0x196fu;
        inline constexpr std::uint32_t kWidthCanGrantKingdomsAndEmpiresToOtherGovernment = 0x0u;
        inline constexpr std::uint32_t kOffsetCanGrantKingdomsAndEmpiresToOtherGovernmentGroup = 0x196fu;
        inline constexpr std::uint32_t kWidthCanGrantKingdomsAndEmpiresToOtherGovernmentGroup = 0x0u;
        inline constexpr std::uint32_t kOffsetCanChangeToNomadOnStart = 0x1970u;
        inline constexpr std::uint32_t kWidthCanChangeToNomadOnStart = 0x0u;
        inline constexpr std::uint32_t kOffsetCanDemandReligiousConversion = 0x1970u;
        inline constexpr std::uint32_t kWidthCanDemandReligiousConversion = 0x0u;
        inline constexpr std::uint32_t kOffsetFreeLeviesInOffensiveWar = 0x1970u;
        inline constexpr std::uint32_t kWidthFreeLeviesInOffensiveWar = 0x0u;
        inline constexpr std::uint32_t kOffsetFreeRetractVassalage = 0x1970u;
        inline constexpr std::uint32_t kWidthFreeRetractVassalage = 0x0u;
        inline constexpr std::uint32_t kOffsetGetsReligionOpinionPenalties = 0x1970u;
        inline constexpr std::uint32_t kWidthGetsReligionOpinionPenalties = 0x0u;
        inline constexpr std::uint32_t kOffsetGivesReligionOpinionPenalties = 0x1970u;
        inline constexpr std::uint32_t kWidthGivesReligionOpinionPenalties = 0x0u;
        inline constexpr std::uint32_t kOffsetLandedInheritance = 0x1970u;
        inline constexpr std::uint32_t kWidthLandedInheritance = 0x0u;
        inline constexpr std::uint32_t kOffsetVassalGovernmentOpinionPenalties = 0x1970u;
        inline constexpr std::uint32_t kWidthVassalGovernmentOpinionPenalties = 0x0u;
        inline constexpr std::uint32_t kOffsetCanInherit = 0x1971u;
        inline constexpr std::uint32_t kWidthCanInherit = 0x0u;
        inline constexpr std::uint32_t kOffsetMarriageIgnoreReligion = 0x1971u;
        inline constexpr std::uint32_t kWidthMarriageIgnoreReligion = 0x0u;
        inline constexpr std::uint32_t kOffsetMenCanTakeConsorts = 0x1971u;
        inline constexpr std::uint32_t kWidthMenCanTakeConsorts = 0x0u;
        inline constexpr std::uint32_t kOffsetUsesBridePrice = 0x1971u;
        inline constexpr std::uint32_t kWidthUsesBridePrice = 0x0u;
        inline constexpr std::uint32_t kOffsetWomenCanTakeConsorts = 0x1971u;
        inline constexpr std::uint32_t kWidthWomenCanTakeConsorts = 0x0u;
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "from_potential", "FromPotential", 0x3a8u, 0x8u, 0x0u, Ck2NetValueType::ClauseTriggerPointer, kMod, Ck2NetStatus::Proved, "pointer-trigger", "", "0", "0x140466370#L88-L102" },
            { "third_party_potential", "ThirdPartyPotential", 0x3b0u, 0x8u, 0x0u, Ck2NetValueType::ClauseTriggerPointer, kMod, Ck2NetStatus::Proved, "pointer-trigger", "", "0", "0x140466370#L88-L102" },
            { "potential", "Potential", 0x3b8u, 0x8u, 0x0u, Ck2NetValueType::ClauseTriggerPointer, kMod, Ck2NetStatus::Proved, "pointer-trigger", "", "0", "0x140466370#L88-L102" },
            { "third_party_allow", "ThirdPartyAllow", 0x3c8u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140466370#L340-L342" },
            { "allow", "Allow", 0x428u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140466370#L82-L84" },
            { "revoke_allowed", "RevokeAllowed", 0x488u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140466370#L109-L111" },
            { "effect", "Effect", 0x4e8u, 0x0u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140466370#L70-L72" },
            { "pass_effect", "PassEffect", 0x548u, 0x0u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140466370#L44-L46" },
            { "revoke_effect", "RevokeEffect", 0x5a8u, 0x0u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140466370#L104-L106" },
            { "demesne_size", "DemesneSize", 0x908u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140466370#L140-L142" },
            { "vassal_limit", "VassalLimit", 0x90cu, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140466370#L243-L245" },
            { "preferred_holdings", "PreferredHoldings", 0x940u, 0x18u, 0x0u, Ck2NetValueType::HoldingIndexList, kMod, Ck2NetStatus::Proved, "holding-index-list", "", "", "0x1407AEF70#L1536-L1617" },
            { "allowed_holdings", "AllowedHoldings", 0x958u, 0x18u, 0x0u, Ck2NetValueType::HoldingIndexList, kMod, Ck2NetStatus::Proved, "holding-index-list", "", "", "0x1407AEF70#L592-L671" },
            { "allowed_holdings_culture", "AllowedHoldingsCulture", 0x970u, 0x18u, 0x0u, Ck2NetValueType::HoldingIndexList, kMod, Ck2NetStatus::Proved, "holding-index-list", "", "", "0x1407AEF70#L672-L751" },
            { "allowed_holdings_religion", "AllowedHoldingsReligion", 0x988u, 0x18u, 0x0u, Ck2NetValueType::HoldingIndexList, kMod, Ck2NetStatus::Proved, "holding-index-list", "", "", "0x1407AEF70#L752-L831" },
            { "allowed_holdings_culture_and_religion", "AllowedHoldingsCultureAndReligion", 0x9a0u, 0x18u, 0x0u, Ck2NetValueType::HoldingIndexList, kMod, Ck2NetStatus::Proved, "holding-index-list", "", "", "0x1407AEF70#L832-L891" },
            { "builds_with_prestige", "BuildsWithPrestige", 0x9b8u, 0x18u, 0x0u, Ck2NetValueType::HoldingIndexList, kMod, Ck2NetStatus::Proved, "holding-index-list", "", "", "0x1407AEF70#L464-L524" },
            { "builds_with_piety", "BuildsWithPiety", 0x9d0u, 0x18u, 0x0u, Ck2NetValueType::HoldingIndexList, kMod, Ck2NetStatus::Proved, "holding-index-list", "", "", "0x1407AEF70#L525-L586" },
            { "accepts_liege_governments", "AcceptsLiegeGovernments", 0xb08u, 0x18u, 0x0u, Ck2NetValueType::StringList, kMod, Ck2NetStatus::Proved, "engine-string-list", "", "", "0x1407AEF70#L892-L894" },
            { "accepts_liege_governments_culture", "AcceptsLiegeGovernmentsCulture", 0xb20u, 0x18u, 0x0u, Ck2NetValueType::StringList, kMod, Ck2NetStatus::Proved, "engine-string-list", "", "", "0x1407AEF70#L895-L897" },
            { "accepts_liege_governments_religion", "AcceptsLiegeGovernmentsReligion", 0xb38u, 0x18u, 0x0u, Ck2NetValueType::StringList, kMod, Ck2NetStatus::Proved, "engine-string-list", "", "", "0x1407AEF70#L898-L900" },
            { "accepts_liege_governments_culture_and_religion", "AcceptsLiegeGovernmentsCultureAndReligion", 0xb50u, 0x18u, 0x0u, Ck2NetValueType::StringList, kMod, Ck2NetStatus::Proved, "engine-string-list", "", "", "0x1407AEF70#L901-L904" },
            { "free_revoke_on_governments", "FreeRevokeOnGovernments", 0xb68u, 0x18u, 0x0u, Ck2NetValueType::StringList, kMod, Ck2NetStatus::Proved, "engine-string-list", "", "", "0x1407AEF70#L1018-L1020" },
            { "free_revoke_on_governments_culture", "FreeRevokeOnGovernmentsCulture", 0xb80u, 0x18u, 0x0u, Ck2NetValueType::StringList, kMod, Ck2NetStatus::Proved, "engine-string-list", "", "", "0x1407AEF70#L1021-L1023" },
            { "free_revoke_on_governments_religion", "FreeRevokeOnGovernmentsReligion", 0xb98u, 0x18u, 0x0u, Ck2NetValueType::StringList, kMod, Ck2NetStatus::Proved, "engine-string-list", "", "", "0x1407AEF70#L1024-L1026" },
            { "free_revoke_on_governments_culture_and_religion", "FreeRevokeOnGovernmentsCultureAndReligion", 0xbb0u, 0x18u, 0x0u, Ck2NetValueType::StringList, kMod, Ck2NetStatus::Proved, "engine-string-list", "", "", "0x1407AEF70#L1027-L1029" },
            { "ignore_in_vassal_limit_calculation", "IgnoreInVassalLimitCalculation", 0xbc8u, 0x18u, 0x0u, Ck2NetValueType::StringList, kMod, Ck2NetStatus::Proved, "engine-string-list", "", "", "0x1407AEF70#L1036-L1038" },
            { "vassal_call_to_arms", "VassalCallToArms", 0xbe0u, 0x18u, 0x0u, Ck2NetValueType::StringList, kMod, Ck2NetStatus::Proved, "engine-string-list", "", "", "0x1407AEF70#L1354-L1356" },
            { "no_vassal_tax", "NoVassalTax", 0xbf8u, 0x18u, 0x0u, Ck2NetValueType::StringList, kMod, Ck2NetStatus::Proved, "engine-string-list", "", "", "0x1407AEF70#L1357-L1359" },
            { "forced_contract", "ForcedContract", 0xc10u, 0x18u, 0x0u, Ck2NetValueType::StringList, kMod, Ck2NetStatus::Proved, "engine-string-list", "", "", "0x1407AEF70#L1618-L1622" },
            { "free_revoke_on_tiers", "FreeRevokeOnTiers", 0xc28u, 0x18u, 0x0u, Ck2NetValueType::TierList, kMod, Ck2NetStatus::Proved, "tier-list", "", "", "0x1407AEF70#L1114-L1173" },
            { "free_revoke_on_tiers_culture", "FreeRevokeOnTiersCulture", 0xc40u, 0x18u, 0x0u, Ck2NetValueType::TierList, kMod, Ck2NetStatus::Proved, "tier-list", "", "", "0x1407AEF70#L1174-L1233" },
            { "free_revoke_on_tiers_religion", "FreeRevokeOnTiersReligion", 0xc58u, 0x18u, 0x0u, Ck2NetValueType::TierList, kMod, Ck2NetStatus::Proved, "tier-list", "", "", "0x1407AEF70#L1234-L1293" },
            { "free_revoke_on_tiers_culture_and_religion", "FreeRevokeOnTiersCultureAndReligion", 0xc70u, 0x18u, 0x0u, Ck2NetValueType::TierList, kMod, Ck2NetStatus::Proved, "tier-list", "", "", "0x1407AEF70#L1294-L1353" },
            { "frame_suffix", "FrameSuffix", 0x18e8u, 0x20u, 0x0u, Ck2NetValueType::String, kMod, Ck2NetStatus::Proved, "engine-string", "", "", "0x1407AEF70#L38-L51" },
            { "title_prefix", "TitlePrefix", 0x1908u, 0x20u, 0x0u, Ck2NetValueType::String, kMod, Ck2NetStatus::Proved, "engine-string", "", "", "0x1407AEF70#L86-L89" },
            { "max_consorts", "MaxConsorts", 0x1928u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1407AEF70#L109-L112" },
            { "commander_limit", "CommanderLimit", 0x192cu, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1407AEF70#L587-L590" },
            { "capital_move_delay", "CapitalMoveDelay", 0x1930u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1407AEF70#L425-L428" },
            { "max_liege_levy", "MaxLiegeLevy", 0x1934u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1407AEF70#L1030-L1032" },
            { "max_liege_tax", "MaxLiegeTax", 0x1938u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1407AEF70#L1033-L1035" },
            { "aggression", "Aggression", 0x193cu, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "1000", "0x1407AEF70#L74-L85" },
            { "feudal", "Feudal", 0x196cu, 0x0u, 0x0u, Ck2NetValueType::Bool, kCtorArg, Ck2NetStatus::Proved, "raw", "", "0", "0x1407AE330#L157-L159" },
            { "merchant_republic", "MerchantRepublic", 0x196cu, 0x0u, 0x5u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "0", "0x1407AEF70#L1096-L1113" },
            { "nomadic", "Nomadic", 0x196cu, 0x0u, 0x0u, Ck2NetValueType::Bool, kCtorArg, Ck2NetStatus::Proved, "raw", "", "0", "0x1407AE330#L157-L159" },
            { "republic", "Republic", 0x196cu, 0x0u, 0x0u, Ck2NetValueType::Bool, kCtorArg, Ck2NetStatus::Proved, "raw", "", "0", "0x1407AE330#L157-L159" },
            { "theocracy", "Theocracy", 0x196cu, 0x0u, 0x0u, Ck2NetValueType::Bool, kCtorArg, Ck2NetStatus::Proved, "raw", "", "0", "0x1407AE330#L157-L159" },
            { "tribal", "Tribal", 0x196cu, 0x0u, 0x0u, Ck2NetValueType::Bool, kCtorArg, Ck2NetStatus::Proved, "raw", "", "0", "0x1407AE330#L157-L159" },
            { "uses_decadence", "UsesDecadence", 0x196cu, 0x0u, 0x6u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "0", "0x1407AEF70#L1360-L1375" },
            { "uses_jizya_tax", "UsesJizyaTax", 0x196cu, 0x0u, 0x7u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "0", "0x1407AEF70#L1376-L1391" },
            { "allow_looting", "AllowLooting", 0x196du, 0x0u, 0x4u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "0", "0x1407AEF70#L53-L69" },
            { "allow_title_revokation", "AllowTitleRevokation", 0x196du, 0x0u, 0x3u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "0", "0x1407AEF70#L1440-L1455" },
            { "allows_matrilineal_marriage", "AllowsMatrilinealMarriage", 0x196du, 0x0u, 0x2u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "1", "0x1407AEF70#L1408-L1423" },
            { "can_imprison_without_reason", "CanImprisonWithoutReason", 0x196du, 0x0u, 0x5u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "1", "0x1407AEF70#L906-L921" },
            { "can_revoke_without_reason", "CanRevokeWithoutReason", 0x196du, 0x0u, 0x6u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "1", "0x1407AEF70#L922-L937" },
            { "ignores_de_jure_laws", "IgnoresDeJureLaws", 0x196du, 0x0u, 0x7u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "0", "0x1407AEF70#L938-L953" },
            { "uses_piety_for_law_change", "UsesPietyForLawChange", 0x196du, 0x0u, 0x0u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "0", "0x1407AEF70#L1392-L1407" },
            { "uses_prestige_for_law_change", "UsesPrestigeForLawChange", 0x196du, 0x0u, 0x1u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "0", "0x1407AEF70#L446-L463" },
            { "barons_need_dynasty", "BaronsNeedDynasty", 0x196eu, 0x0u, 0x1u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "0", "0x1407AEF70#L954-L969" },
            { "can_build_castle", "CanBuildCastle", 0x196eu, 0x0u, 0x6u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "1", "0x1407AEF70#L1456-L1471" },
            { "can_build_city", "CanBuildCity", 0x196eu, 0x0u, 0x7u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "1", "0x1407AEF70#L1472-L1487" },
            { "can_build_holdings", "CanBuildHoldings", 0x196eu, 0x0u, 0x8u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "", "0x1407AEF70#L1071-L1095" },
            { "can_create_empires", "CanCreateEmpires", 0x196eu, 0x0u, 0x3u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "1", "0x1407AEF70#L183-L200" },
            { "can_create_kingdoms", "CanCreateKingdoms", 0x196eu, 0x0u, 0x2u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "1", "0x1407AEF70#L970-L985" },
            { "can_usurp_kingdoms_and_empires", "CanUsurpKingdomsAndEmpires", 0x196eu, 0x0u, 0x4u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "1", "0x1407AEF70#L986-L1001" },
            { "dukes_called_kings", "DukesCalledKings", 0x196eu, 0x0u, 0x0u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "0", "0x1407AEF70#L90-L108" },
            { "have_gender_laws", "HaveGenderLaws", 0x196eu, 0x0u, 0x5u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "1", "0x1407AEF70#L1002-L1017" },
            { "can_be_granted_kingdoms_and_empires_by_other_government", "CanBeGrantedKingdomsAndEmpiresByOtherGovernment", 0x196fu, 0x0u, 0x5u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "1", "0x1407AEF70#L1055-L1070" },
            { "can_be_granted_kingdoms_and_empires_by_other_government_group", "CanBeGrantedKingdomsAndEmpiresByOtherGovernmentGroup", 0x196fu, 0x0u, 0x7u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "1", "0x1407AEF70#L148-L165" },
            { "can_build_forts", "CanBuildForts", 0x196fu, 0x0u, 0x2u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "1", "0x1407AEF70#L1520-L1535" },
            { "can_build_hospitals", "CanBuildHospitals", 0x196fu, 0x0u, 0x3u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "1", "0x1407AEF70#L339-L355" },
            { "can_build_temple", "CanBuildTemple", 0x196fu, 0x0u, 0x0u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "1", "0x1407AEF70#L1488-L1503" },
            { "can_build_tribal", "CanBuildTribal", 0x196fu, 0x0u, 0x1u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "1", "0x1407AEF70#L1504-L1519" },
            { "can_grant_kingdoms_and_empires_to_other_government", "CanGrantKingdomsAndEmpiresToOtherGovernment", 0x196fu, 0x0u, 0x4u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "1", "0x1407AEF70#L1039-L1054" },
            { "can_grant_kingdoms_and_empires_to_other_government_group", "CanGrantKingdomsAndEmpiresToOtherGovernmentGroup", 0x196fu, 0x0u, 0x6u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "0", "0x1407AEF70#L219-L252" },
            { "can_change_to_nomad_on_start", "CanChangeToNomadOnStart", 0x1970u, 0x0u, 0x1u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "0", "0x1407AEF70#L429-L445" },
            { "can_demand_religious_conversion", "CanDemandReligiousConversion", 0x1970u, 0x0u, 0x7u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "1", "0x1407AEF70#L201-L218" },
            { "free_levies_in_offensive_war", "FreeLeviesInOffensiveWar", 0x1970u, 0x0u, 0x2u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "0", "0x1407AEF70#L408-L424" },
            { "free_retract_vassalage", "FreeRetractVassalage", 0x1970u, 0x0u, 0x0u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "0", "0x1407AEF70#L1424-L1439" },
            { "gets_religion_opinion_penalties", "GetsReligionOpinionPenalties", 0x1970u, 0x0u, 0x4u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "1", "0x1407AEF70#L389-L407" },
            { "gives_religion_opinion_penalties", "GivesReligionOpinionPenalties", 0x1970u, 0x0u, 0x5u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "1", "0x1407AEF70#L321-L338" },
            { "landed_inheritance", "LandedInheritance", 0x1970u, 0x0u, 0x3u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "1", "0x1407AEF70#L356-L372" },
            { "vassal_government_opinion_penalties", "VassalGovernmentOpinionPenalties", 0x1970u, 0x0u, 0x6u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "1", "0x1407AEF70#L166-L182" },
            { "can_inherit", "CanInherit", 0x1971u, 0x0u, 0x0u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "1", "0x1407AEF70#L218-L252" },
            { "marriage_ignore_religion", "MarriageIgnoreReligion", 0x1971u, 0x0u, 0x4u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "0", "0x1407AEF70#L302-L320" },
            { "men_can_take_consorts", "MenCanTakeConsorts", 0x1971u, 0x0u, 0x3u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "1", "0x1407AEF70#L285-L301" },
            { "uses_bride_price", "UsesBridePrice", 0x1971u, 0x0u, 0x1u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "0", "0x1407AEF70#L253-L268" },
            { "women_can_take_consorts", "WomenCanTakeConsorts", 0x1971u, 0x0u, 0x2u, Ck2NetValueType::BitFlag, kMod, Ck2NetStatus::Proved, "bit-flag", "", "0", "0x1407AEF70#L269-L284" },
        };
        inline constexpr std::uint32_t kFieldCount = 88u;

        static_assert(sizeof(kFields) / sizeof(kFields[0]) == kFieldCount, "field table length does not match kFieldCount");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");
        static_assert(IsValidFieldWidth(kWidthFromPotential), "from_potential has an invalid width");
        static_assert(kOffsetFromPotential + kWidthFromPotential <= kSize, "from_potential exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthThirdPartyPotential), "third_party_potential has an invalid width");
        static_assert(kOffsetThirdPartyPotential + kWidthThirdPartyPotential <= kSize, "third_party_potential exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthPotential), "potential has an invalid width");
        static_assert(kOffsetPotential + kWidthPotential <= kSize, "potential exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthThirdPartyAllow), "third_party_allow has an invalid width");
        static_assert(IsValidFieldWidth(kWidthAllow), "allow has an invalid width");
        static_assert(IsValidFieldWidth(kWidthRevokeAllowed), "revoke_allowed has an invalid width");
        static_assert(IsValidFieldWidth(kWidthEffect), "effect has an invalid width");
        static_assert(IsValidFieldWidth(kWidthPassEffect), "pass_effect has an invalid width");
        static_assert(IsValidFieldWidth(kWidthRevokeEffect), "revoke_effect has an invalid width");
        static_assert(IsValidFieldWidth(kWidthDemesneSize), "demesne_size has an invalid width");
        static_assert(kOffsetDemesneSize + kWidthDemesneSize <= kSize, "demesne_size exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthVassalLimit), "vassal_limit has an invalid width");
        static_assert(kOffsetVassalLimit + kWidthVassalLimit <= kSize, "vassal_limit exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthPreferredHoldings), "preferred_holdings has an invalid width");
        static_assert(kOffsetPreferredHoldings + kWidthPreferredHoldings <= kSize, "preferred_holdings exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAllowedHoldings), "allowed_holdings has an invalid width");
        static_assert(kOffsetAllowedHoldings + kWidthAllowedHoldings <= kSize, "allowed_holdings exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAllowedHoldingsCulture), "allowed_holdings_culture has an invalid width");
        static_assert(kOffsetAllowedHoldingsCulture + kWidthAllowedHoldingsCulture <= kSize, "allowed_holdings_culture exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAllowedHoldingsReligion), "allowed_holdings_religion has an invalid width");
        static_assert(kOffsetAllowedHoldingsReligion + kWidthAllowedHoldingsReligion <= kSize, "allowed_holdings_religion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAllowedHoldingsCultureAndReligion), "allowed_holdings_culture_and_religion has an invalid width");
        static_assert(kOffsetAllowedHoldingsCultureAndReligion + kWidthAllowedHoldingsCultureAndReligion <= kSize, "allowed_holdings_culture_and_religion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthBuildsWithPrestige), "builds_with_prestige has an invalid width");
        static_assert(kOffsetBuildsWithPrestige + kWidthBuildsWithPrestige <= kSize, "builds_with_prestige exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthBuildsWithPiety), "builds_with_piety has an invalid width");
        static_assert(kOffsetBuildsWithPiety + kWidthBuildsWithPiety <= kSize, "builds_with_piety exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAcceptsLiegeGovernments), "accepts_liege_governments has an invalid width");
        static_assert(kOffsetAcceptsLiegeGovernments + kWidthAcceptsLiegeGovernments <= kSize, "accepts_liege_governments exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAcceptsLiegeGovernmentsCulture), "accepts_liege_governments_culture has an invalid width");
        static_assert(kOffsetAcceptsLiegeGovernmentsCulture + kWidthAcceptsLiegeGovernmentsCulture <= kSize, "accepts_liege_governments_culture exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAcceptsLiegeGovernmentsReligion), "accepts_liege_governments_religion has an invalid width");
        static_assert(kOffsetAcceptsLiegeGovernmentsReligion + kWidthAcceptsLiegeGovernmentsReligion <= kSize, "accepts_liege_governments_religion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAcceptsLiegeGovernmentsCultureAndReligion), "accepts_liege_governments_culture_and_religion has an invalid width");
        static_assert(kOffsetAcceptsLiegeGovernmentsCultureAndReligion + kWidthAcceptsLiegeGovernmentsCultureAndReligion <= kSize, "accepts_liege_governments_culture_and_religion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthFreeRevokeOnGovernments), "free_revoke_on_governments has an invalid width");
        static_assert(kOffsetFreeRevokeOnGovernments + kWidthFreeRevokeOnGovernments <= kSize, "free_revoke_on_governments exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthFreeRevokeOnGovernmentsCulture), "free_revoke_on_governments_culture has an invalid width");
        static_assert(kOffsetFreeRevokeOnGovernmentsCulture + kWidthFreeRevokeOnGovernmentsCulture <= kSize, "free_revoke_on_governments_culture exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthFreeRevokeOnGovernmentsReligion), "free_revoke_on_governments_religion has an invalid width");
        static_assert(kOffsetFreeRevokeOnGovernmentsReligion + kWidthFreeRevokeOnGovernmentsReligion <= kSize, "free_revoke_on_governments_religion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthFreeRevokeOnGovernmentsCultureAndReligion), "free_revoke_on_governments_culture_and_religion has an invalid width");
        static_assert(kOffsetFreeRevokeOnGovernmentsCultureAndReligion + kWidthFreeRevokeOnGovernmentsCultureAndReligion <= kSize, "free_revoke_on_governments_culture_and_religion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthIgnoreInVassalLimitCalculation), "ignore_in_vassal_limit_calculation has an invalid width");
        static_assert(kOffsetIgnoreInVassalLimitCalculation + kWidthIgnoreInVassalLimitCalculation <= kSize, "ignore_in_vassal_limit_calculation exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthVassalCallToArms), "vassal_call_to_arms has an invalid width");
        static_assert(kOffsetVassalCallToArms + kWidthVassalCallToArms <= kSize, "vassal_call_to_arms exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthNoVassalTax), "no_vassal_tax has an invalid width");
        static_assert(kOffsetNoVassalTax + kWidthNoVassalTax <= kSize, "no_vassal_tax exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthForcedContract), "forced_contract has an invalid width");
        static_assert(kOffsetForcedContract + kWidthForcedContract <= kSize, "forced_contract exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthFreeRevokeOnTiers), "free_revoke_on_tiers has an invalid width");
        static_assert(kOffsetFreeRevokeOnTiers + kWidthFreeRevokeOnTiers <= kSize, "free_revoke_on_tiers exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthFreeRevokeOnTiersCulture), "free_revoke_on_tiers_culture has an invalid width");
        static_assert(kOffsetFreeRevokeOnTiersCulture + kWidthFreeRevokeOnTiersCulture <= kSize, "free_revoke_on_tiers_culture exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthFreeRevokeOnTiersReligion), "free_revoke_on_tiers_religion has an invalid width");
        static_assert(kOffsetFreeRevokeOnTiersReligion + kWidthFreeRevokeOnTiersReligion <= kSize, "free_revoke_on_tiers_religion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthFreeRevokeOnTiersCultureAndReligion), "free_revoke_on_tiers_culture_and_religion has an invalid width");
        static_assert(kOffsetFreeRevokeOnTiersCultureAndReligion + kWidthFreeRevokeOnTiersCultureAndReligion <= kSize, "free_revoke_on_tiers_culture_and_religion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthFrameSuffix), "frame_suffix has an invalid width");
        static_assert(kOffsetFrameSuffix + kWidthFrameSuffix <= kSize, "frame_suffix exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthTitlePrefix), "title_prefix has an invalid width");
        static_assert(kOffsetTitlePrefix + kWidthTitlePrefix <= kSize, "title_prefix exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthMaxConsorts), "max_consorts has an invalid width");
        static_assert(kOffsetMaxConsorts + kWidthMaxConsorts <= kSize, "max_consorts exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCommanderLimit), "commander_limit has an invalid width");
        static_assert(kOffsetCommanderLimit + kWidthCommanderLimit <= kSize, "commander_limit exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCapitalMoveDelay), "capital_move_delay has an invalid width");
        static_assert(kOffsetCapitalMoveDelay + kWidthCapitalMoveDelay <= kSize, "capital_move_delay exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthMaxLiegeLevy), "max_liege_levy has an invalid width");
        static_assert(kOffsetMaxLiegeLevy + kWidthMaxLiegeLevy <= kSize, "max_liege_levy exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthMaxLiegeTax), "max_liege_tax has an invalid width");
        static_assert(kOffsetMaxLiegeTax + kWidthMaxLiegeTax <= kSize, "max_liege_tax exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAggression), "aggression has an invalid width");
        static_assert(kOffsetAggression + kWidthAggression <= kSize, "aggression exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthFeudal), "feudal has an invalid width");
        static_assert(IsValidFieldWidth(kWidthMerchantRepublic), "merchant_republic has an invalid width");
        static_assert(IsValidFieldWidth(kWidthNomadic), "nomadic has an invalid width");
        static_assert(IsValidFieldWidth(kWidthRepublic), "republic has an invalid width");
        static_assert(IsValidFieldWidth(kWidthTheocracy), "theocracy has an invalid width");
        static_assert(IsValidFieldWidth(kWidthTribal), "tribal has an invalid width");
        static_assert(IsValidFieldWidth(kWidthUsesDecadence), "uses_decadence has an invalid width");
        static_assert(IsValidFieldWidth(kWidthUsesJizyaTax), "uses_jizya_tax has an invalid width");
        static_assert(IsValidFieldWidth(kWidthAllowLooting), "allow_looting has an invalid width");
        static_assert(IsValidFieldWidth(kWidthAllowTitleRevokation), "allow_title_revokation has an invalid width");
        static_assert(IsValidFieldWidth(kWidthAllowsMatrilinealMarriage), "allows_matrilineal_marriage has an invalid width");
        static_assert(IsValidFieldWidth(kWidthCanImprisonWithoutReason), "can_imprison_without_reason has an invalid width");
        static_assert(IsValidFieldWidth(kWidthCanRevokeWithoutReason), "can_revoke_without_reason has an invalid width");
        static_assert(IsValidFieldWidth(kWidthIgnoresDeJureLaws), "ignores_de_jure_laws has an invalid width");
        static_assert(IsValidFieldWidth(kWidthUsesPietyForLawChange), "uses_piety_for_law_change has an invalid width");
        static_assert(IsValidFieldWidth(kWidthUsesPrestigeForLawChange), "uses_prestige_for_law_change has an invalid width");
        static_assert(IsValidFieldWidth(kWidthBaronsNeedDynasty), "barons_need_dynasty has an invalid width");
        static_assert(IsValidFieldWidth(kWidthCanBuildCastle), "can_build_castle has an invalid width");
        static_assert(IsValidFieldWidth(kWidthCanBuildCity), "can_build_city has an invalid width");
        static_assert(IsValidFieldWidth(kWidthCanBuildHoldings), "can_build_holdings has an invalid width");
        static_assert(IsValidFieldWidth(kWidthCanCreateEmpires), "can_create_empires has an invalid width");
        static_assert(IsValidFieldWidth(kWidthCanCreateKingdoms), "can_create_kingdoms has an invalid width");
        static_assert(IsValidFieldWidth(kWidthCanUsurpKingdomsAndEmpires), "can_usurp_kingdoms_and_empires has an invalid width");
        static_assert(IsValidFieldWidth(kWidthDukesCalledKings), "dukes_called_kings has an invalid width");
        static_assert(IsValidFieldWidth(kWidthHaveGenderLaws), "have_gender_laws has an invalid width");
        static_assert(IsValidFieldWidth(kWidthCanBeGrantedKingdomsAndEmpiresByOtherGovernment), "can_be_granted_kingdoms_and_empires_by_other_government has an invalid width");
        static_assert(IsValidFieldWidth(kWidthCanBeGrantedKingdomsAndEmpiresByOtherGovernmentGroup), "can_be_granted_kingdoms_and_empires_by_other_government_group has an invalid width");
        static_assert(IsValidFieldWidth(kWidthCanBuildForts), "can_build_forts has an invalid width");
        static_assert(IsValidFieldWidth(kWidthCanBuildHospitals), "can_build_hospitals has an invalid width");
        static_assert(IsValidFieldWidth(kWidthCanBuildTemple), "can_build_temple has an invalid width");
        static_assert(IsValidFieldWidth(kWidthCanBuildTribal), "can_build_tribal has an invalid width");
        static_assert(IsValidFieldWidth(kWidthCanGrantKingdomsAndEmpiresToOtherGovernment), "can_grant_kingdoms_and_empires_to_other_government has an invalid width");
        static_assert(IsValidFieldWidth(kWidthCanGrantKingdomsAndEmpiresToOtherGovernmentGroup), "can_grant_kingdoms_and_empires_to_other_government_group has an invalid width");
        static_assert(IsValidFieldWidth(kWidthCanChangeToNomadOnStart), "can_change_to_nomad_on_start has an invalid width");
        static_assert(IsValidFieldWidth(kWidthCanDemandReligiousConversion), "can_demand_religious_conversion has an invalid width");
        static_assert(IsValidFieldWidth(kWidthFreeLeviesInOffensiveWar), "free_levies_in_offensive_war has an invalid width");
        static_assert(IsValidFieldWidth(kWidthFreeRetractVassalage), "free_retract_vassalage has an invalid width");
        static_assert(IsValidFieldWidth(kWidthGetsReligionOpinionPenalties), "gets_religion_opinion_penalties has an invalid width");
        static_assert(IsValidFieldWidth(kWidthGivesReligionOpinionPenalties), "gives_religion_opinion_penalties has an invalid width");
        static_assert(IsValidFieldWidth(kWidthLandedInheritance), "landed_inheritance has an invalid width");
        static_assert(IsValidFieldWidth(kWidthVassalGovernmentOpinionPenalties), "vassal_government_opinion_penalties has an invalid width");
        static_assert(IsValidFieldWidth(kWidthCanInherit), "can_inherit has an invalid width");
        static_assert(IsValidFieldWidth(kWidthMarriageIgnoreReligion), "marriage_ignore_religion has an invalid width");
        static_assert(IsValidFieldWidth(kWidthMenCanTakeConsorts), "men_can_take_consorts has an invalid width");
        static_assert(IsValidFieldWidth(kWidthUsesBridePrice), "uses_bride_price has an invalid width");
        static_assert(IsValidFieldWidth(kWidthWomenCanTakeConsorts), "women_can_take_consorts has an invalid width");

        inline constexpr Ck2NetKindDesc kKind = {
            "government",
            "governments",
            kLoaderId,
            kWrapper,
            kDirIndex,
            Ck2NetShape::A1,
            Ck2NetNest::None,
            kSize,
            kCtorId,
            kPrepareId,
            kFinaliseId,
            Ck2NetScope::None,
            { kRegistryRva, 0x1u, 0x240u, 0x0u, 0x4u, 0x8u, 0x10u, 0x18u, 0x20u },
            { Ck2NetInsert::HashVector, kInsertId, kPushId },
            Ck2NetIdRule::None,
            kIdField,
            kIdWidth,
            kIdVector,
            Ck2NetIdScan::None,
            kNameOffset,
            Ck2NetSave::Name,
            Ck2NetAfterInsert::ParseVtable3,
            kFields,
            kFieldCount,
            "",
            Ck2NetStatus::Proved,
            "$name,feudal,republic,theocracy,tribal,nomadic",
            { "", kParentCreateId, "", kParentField },
            Ck2NetFind::NameHash,
            kFindId,
        };
    }

    namespace holding_type
    {
        inline constexpr Ck2NetId kLoaderId = 0x43e5u;
        inline constexpr Ck2NetWrapper kWrapper = Ck2NetWrapper::W3;
        inline constexpr std::uint32_t kDirIndex = 0x43u;
        inline constexpr Ck2NetId kCtorId = 0x0u;
        inline constexpr Ck2NetId kPrepareId = 0u;
        inline constexpr Ck2NetId kInsertId = 0x0u;
        inline constexpr Ck2NetId kPushId = 0x0u;
        inline constexpr Ck2NetId kFinaliseId = 0x0u;
        inline constexpr std::uint32_t kSize = 0x78u;
        inline constexpr std::uint32_t kRegistryRva = 0x16674a0u;
        inline constexpr std::uint32_t kNameOffset = 0x0u;
        inline constexpr std::uint32_t kIdField = 0x70u;
        inline constexpr std::uint32_t kIdWidth = 0x4u;
        inline constexpr std::uint32_t kIdVector = 0x0u;
        inline constexpr Ck2NetId kParentCreateId = 0u;
        inline constexpr std::uint32_t kParentField = 0x0u;
        inline constexpr Ck2NetId kFindId = 0u;

        inline constexpr std::uint32_t kOffsetTrigger = 0x10u;
        inline constexpr std::uint32_t kWidthTrigger = 0x0u;
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "trigger", "Trigger", 0x10u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x1409FFDC0#L68-L71" },
        };
        inline constexpr std::uint32_t kFieldCount = 1u;

        static_assert(sizeof(kFields) / sizeof(kFields[0]) == kFieldCount, "field table length does not match kFieldCount");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");
        static_assert(kIdField + kIdWidth <= kSize, "the ordinal runs past kSize");
        static_assert(IsValidFieldWidth(kWidthTrigger), "trigger has an invalid width");

        inline constexpr Ck2NetKindDesc kKind = {
            "holding_type",
            "holding_types",
            kLoaderId,
            kWrapper,
            kDirIndex,
            Ck2NetShape::B,
            Ck2NetNest::None,
            kSize,
            kCtorId,
            kPrepareId,
            kFinaliseId,
            Ck2NetScope::None,
            { kRegistryRva, 0x1u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x8u, 0x48u },
            { Ck2NetInsert::Slot, kInsertId, kPushId },
            Ck2NetIdRule::SlotIndex,
            kIdField,
            kIdWidth,
            kIdVector,
            Ck2NetIdScan::None,
            kNameOffset,
            Ck2NetSave::Name,
            Ck2NetAfterInsert::None,
            kFields,
            kFieldCount,
            "",
            Ck2NetStatus::Proved,
            "$name",
            { "", kParentCreateId, "", kParentField },
            Ck2NetFind::None,
            kFindId,
        };
    }

    namespace job_action
    {
        inline constexpr Ck2NetId kLoaderId = 0x1998u;
        inline constexpr Ck2NetWrapper kWrapper = Ck2NetWrapper::W3;
        inline constexpr std::uint32_t kDirIndex = 0x29u;
        inline constexpr Ck2NetId kCtorId = 0x1988u;
        inline constexpr Ck2NetId kPrepareId = 0u;
        inline constexpr Ck2NetId kInsertId = 0x1115u;
        inline constexpr Ck2NetId kPushId = 0xa96u;
        inline constexpr Ck2NetId kFinaliseId = 0x198fu;
        inline constexpr std::uint32_t kSize = 0x5c0u;
        inline constexpr std::uint32_t kRegistryRva = 0x1665dd8u;
        inline constexpr std::uint32_t kNameOffset = 0x10u;
        inline constexpr std::uint32_t kIdField = 0x0u;
        inline constexpr std::uint32_t kIdWidth = 0x4u;
        inline constexpr std::uint32_t kIdVector = 0x0u;
        inline constexpr Ck2NetId kParentCreateId = 0u;
        inline constexpr std::uint32_t kParentField = 0x0u;
        inline constexpr Ck2NetId kFindId = 0x1116u;

        inline constexpr std::uint32_t kOffsetEvents = 0x78u;
        inline constexpr std::uint32_t kWidthEvents = 0x18u;
        inline constexpr std::uint32_t kOffsetTrigger = 0xb0u;
        inline constexpr std::uint32_t kWidthTrigger = 0x0u;
        inline constexpr std::uint32_t kOffsetPotential = 0x110u;
        inline constexpr std::uint32_t kWidthPotential = 0x0u;
        inline constexpr std::uint32_t kOffsetAttribute = 0x170u;
        inline constexpr std::uint32_t kWidthAttribute = 0x4u;
        inline constexpr std::uint32_t kOffsetAttributeCap = 0x174u;
        inline constexpr std::uint32_t kWidthAttributeCap = 0x4u;
        inline constexpr std::uint32_t kOffsetLiegeModifier = 0x178u;
        inline constexpr std::uint32_t kWidthLiegeModifier = 0x8u;
        inline constexpr std::uint32_t kOffsetOffmap = 0x180u;
        inline constexpr std::uint32_t kWidthOffmap = 0x1u;
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "events", "Events", 0x78u, 0x18u, 0x0u, Ck2NetValueType::StringList, kMod | kCreateOnly, Ck2NetStatus::Proved, "engine-string-list", "", "", "0x140332710#L43-L45" },
            { "trigger", "Trigger", 0xb0u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140332710#L35-L37" },
            { "potential", "Potential", 0x110u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140332710#L39-L41" },
            { "attribute", "Attribute", 0x170u, 0x4u, 0x0u, Ck2NetValueType::Enum, kMod, Ck2NetStatus::Proved, "raw", "", "2", "0x140332710#L47-L51" },
            { "attribute_cap", "AttributeCap", 0x174u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "2147483647", "0x140332710#L82-L86" },
            { "liege_modifier", "LiegeModifier", 0x178u, 0x8u, 0x0u, Ck2NetValueType::EventModifierName, kMod | kCreateOnly, Ck2NetStatus::Proved, "event-modifier-name", "", "0", "0x140332710#L62-L81" },
            { "offmap", "Offmap", 0x180u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140332710#L54-L61" },
        };
        inline constexpr std::uint32_t kFieldCount = 7u;

        static_assert(sizeof(kFields) / sizeof(kFields[0]) == kFieldCount, "field table length does not match kFieldCount");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");
        static_assert(IsValidFieldWidth(kWidthEvents), "events has an invalid width");
        static_assert(kOffsetEvents + kWidthEvents <= kSize, "events exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthTrigger), "trigger has an invalid width");
        static_assert(IsValidFieldWidth(kWidthPotential), "potential has an invalid width");
        static_assert(IsValidFieldWidth(kWidthAttribute), "attribute has an invalid width");
        static_assert(kOffsetAttribute + kWidthAttribute <= kSize, "attribute exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAttributeCap), "attribute_cap has an invalid width");
        static_assert(kOffsetAttributeCap + kWidthAttributeCap <= kSize, "attribute_cap exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthLiegeModifier), "liege_modifier has an invalid width");
        static_assert(kOffsetLiegeModifier + kWidthLiegeModifier <= kSize, "liege_modifier exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthOffmap), "offmap has an invalid width");
        static_assert(kOffsetOffmap + kWidthOffmap <= kSize, "offmap exceeds kSize");

        inline constexpr Ck2NetKindDesc kKind = {
            "job_action",
            "job_actions",
            kLoaderId,
            kWrapper,
            kDirIndex,
            Ck2NetShape::A1,
            Ck2NetNest::None,
            kSize,
            kCtorId,
            kPrepareId,
            kFinaliseId,
            Ck2NetScope::Object,
            { kRegistryRva, 0x1u, 0x0u, 0x0u, 0x4u, 0x8u, 0x10u, 0x18u, 0x20u },
            { Ck2NetInsert::HashVector, kInsertId, kPushId },
            Ck2NetIdRule::None,
            kIdField,
            kIdWidth,
            kIdVector,
            Ck2NetIdScan::None,
            kNameOffset,
            Ck2NetSave::Name,
            Ck2NetAfterInsert::ParseVtable3,
            kFields,
            kFieldCount,
            "",
            Ck2NetStatus::Proved,
            "$name",
            { "", kParentCreateId, "", kParentField },
            Ck2NetFind::NameHash,
            kFindId,
        };
    }

    namespace job_title
    {
        inline constexpr Ck2NetId kLoaderId = 0x46b9u;
        inline constexpr Ck2NetWrapper kWrapper = Ck2NetWrapper::W3;
        inline constexpr std::uint32_t kDirIndex = 0x2au;
        inline constexpr Ck2NetId kCtorId = 0x4680u;
        inline constexpr Ck2NetId kPrepareId = 0u;
        inline constexpr Ck2NetId kInsertId = 0x46e1u;
        inline constexpr Ck2NetId kPushId = 0xa96u;
        inline constexpr Ck2NetId kFinaliseId = 0x4689u;
        inline constexpr std::uint32_t kSize = 0x380u;
        inline constexpr std::uint32_t kRegistryRva = 0x1667508u;
        inline constexpr std::uint32_t kNameOffset = 0x298u;
        inline constexpr std::uint32_t kIdField = 0x2bcu;
        inline constexpr std::uint32_t kIdWidth = 0x2u;
        inline constexpr std::uint32_t kIdVector = 0x0u;
        inline constexpr Ck2NetId kParentCreateId = 0u;
        inline constexpr std::uint32_t kParentField = 0x0u;
        inline constexpr Ck2NetId kFindId = 0x46e3u;

        inline constexpr std::uint32_t kOffsetDignity = 0x50u;
        inline constexpr std::uint32_t kWidthDignity = 0x4u;
        inline constexpr std::uint32_t kOffsetTitleKey = 0x58u;
        inline constexpr std::uint32_t kWidthTitleKey = 0x20u;
        inline constexpr std::uint32_t kOffsetTitleFemaleKey = 0x78u;
        inline constexpr std::uint32_t kWidthTitleFemaleKey = 0x20u;
        inline constexpr std::uint32_t kOffsetFoa = 0x98u;
        inline constexpr std::uint32_t kWidthFoa = 0x20u;
        inline constexpr std::uint32_t kOffsetAllow = 0xb8u;
        inline constexpr std::uint32_t kWidthAllow = 0x0u;
        inline constexpr std::uint32_t kOffsetGainEffect = 0x118u;
        inline constexpr std::uint32_t kWidthGainEffect = 0x0u;
        inline constexpr std::uint32_t kOffsetLoseEffect = 0x178u;
        inline constexpr std::uint32_t kWidthLoseEffect = 0x0u;
        inline constexpr std::uint32_t kOffsetRetireEffect = 0x1d8u;
        inline constexpr std::uint32_t kWidthRetireEffect = 0x0u;
        inline constexpr std::uint32_t kOffsetDeathEffect = 0x238u;
        inline constexpr std::uint32_t kWidthDeathEffect = 0x0u;
        inline constexpr std::uint32_t kOffsetIsVoter = 0x2beu;
        inline constexpr std::uint32_t kWidthIsVoter = 0x1u;
        inline constexpr std::uint32_t kOffsetIsOffmapHolder = 0x2bfu;
        inline constexpr std::uint32_t kWidthIsOffmapHolder = 0x1u;
        inline constexpr std::uint32_t kOffsetViceroy = 0x2c0u;
        inline constexpr std::uint32_t kWidthViceroy = 0x1u;
        inline constexpr std::uint32_t kOffsetIsChancellor = 0x2c1u;
        inline constexpr std::uint32_t kWidthIsChancellor = 0x1u;
        inline constexpr std::uint32_t kOffsetIsMarshal = 0x2c2u;
        inline constexpr std::uint32_t kWidthIsMarshal = 0x1u;
        inline constexpr std::uint32_t kOffsetIsTreasurer = 0x2c3u;
        inline constexpr std::uint32_t kWidthIsTreasurer = 0x1u;
        inline constexpr std::uint32_t kOffsetIsSpymaster = 0x2c4u;
        inline constexpr std::uint32_t kWidthIsSpymaster = 0x1u;
        inline constexpr std::uint32_t kOffsetIsSpiritual = 0x2c5u;
        inline constexpr std::uint32_t kWidthIsSpiritual = 0x1u;
        inline constexpr std::uint32_t kOffsetLiftFow = 0x2c6u;
        inline constexpr std::uint32_t kWidthLiftFow = 0x1u;
        inline constexpr std::uint32_t kOffsetLiftNeighborFow = 0x2c7u;
        inline constexpr std::uint32_t kWidthLiftNeighborFow = 0x1u;
        inline constexpr std::uint32_t kOffsetShowInCouncilScreen = 0x2c8u;
        inline constexpr std::uint32_t kWidthShowInCouncilScreen = 0x1u;
        inline constexpr std::uint32_t kOffsetMonthlySalary = 0x2d0u;
        inline constexpr std::uint32_t kWidthMonthlySalary = 0x8u;
        inline constexpr std::uint32_t kOffsetMonthlyPrestige = 0x2d8u;
        inline constexpr std::uint32_t kWidthMonthlyPrestige = 0x4u;
        inline constexpr std::uint32_t kOffsetMonthlyPiety = 0x2dcu;
        inline constexpr std::uint32_t kWidthMonthlyPiety = 0x4u;
        inline constexpr std::uint32_t kOffsetOpinionEffect = 0x2e0u;
        inline constexpr std::uint32_t kWidthOpinionEffect = 0x4u;
        inline constexpr std::uint32_t kOffsetDismissTrigger = 0x2e8u;
        inline constexpr std::uint32_t kWidthDismissTrigger = 0x0u;
        inline constexpr std::uint32_t kOffsetAttribute = 0x360u;
        inline constexpr std::uint32_t kWidthAttribute = 0x4u;
        inline constexpr std::uint32_t kOffsetActions = 0x368u;
        inline constexpr std::uint32_t kWidthActions = 0x0u;
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "dignity", "Dignity", 0x50u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140A439F0#L66-L69" },
            { "title", "TitleKey", 0x58u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x140A439F0#L44-L47" },
            { "title_female", "TitleFemaleKey", 0x78u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x140A439F0#L60-L63" },
            { "foa", "Foa", 0x98u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x140A439F0#L30-L43" },
            { "allow", "Allow", 0xb8u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140A439F0#L48-L51" },
            { "gain_effect", "GainEffect", 0x118u, 0x0u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140A439F0#L56-L59" },
            { "lose_effect", "LoseEffect", 0x178u, 0x0u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140A439F0#L52-L55" },
            { "retire_effect", "RetireEffect", 0x1d8u, 0x0u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140A439F0#L78-L81" },
            { "death_effect", "DeathEffect", 0x238u, 0x0u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140A439F0#L90-L93" },
            { "is_voter", "IsVoter", 0x2beu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod | kCreateOnly, Ck2NetStatus::Proved, "raw", "", "0", "0x140A439F0#L70-L77" },
            { "is_offmap_holder", "IsOffmapHolder", 0x2bfu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140A439F0#L82-L89" },
            { "viceroy", "Viceroy", 0x2c0u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod | kCreateOnly, Ck2NetStatus::Proved, "raw", "", "0", "0x140A79470#L99-L101" },
            { "is_chancellor", "IsChancellor", 0x2c1u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod | kCreateOnly, Ck2NetStatus::Proved, "raw", "", "0", "0x140A79470#L25-L31" },
            { "is_marshal", "IsMarshal", 0x2c2u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod | kCreateOnly, Ck2NetStatus::Proved, "raw", "", "0", "0x140A79470#L113-L118" },
            { "is_treasurer", "IsTreasurer", 0x2c3u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod | kCreateOnly, Ck2NetStatus::Proved, "raw", "", "0", "0x140A79470#L119-L124" },
            { "is_spymaster", "IsSpymaster", 0x2c4u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod | kCreateOnly, Ck2NetStatus::Proved, "raw", "", "0", "0x140A79470#L125-L130" },
            { "is_spiritual", "IsSpiritual", 0x2c5u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod | kCreateOnly, Ck2NetStatus::Proved, "raw", "", "0", "0x140A79470#L131-L136" },
            { "lift_fow", "LiftFow", 0x2c6u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140A79470#L156-L158" },
            { "lift_neighbor_fow", "LiftNeighborFow", 0x2c7u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140A79470#L159-L167" },
            { "show_in_council_screen", "ShowInCouncilScreen", 0x2c8u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x140A79470#L108-L110" },
            { "monthly_salary", "MonthlySalary", 0x2d0u, 0x8u, 0x0u, Ck2NetValueType::Int64, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140A79470#L142-L144" },
            { "monthly_prestige", "MonthlyPrestige", 0x2d8u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140A79470#L145-L152" },
            { "monthly_piety", "MonthlyPiety", 0x2dcu, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140A79470#L153-L155" },
            { "opinion_effect", "OpinionEffect", 0x2e0u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140A79470#L139-L141" },
            { "dismiss_trigger", "DismissTrigger", 0x2e8u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140A79470#L90-L92" },
            { "attribute", "Attribute", 0x360u, 0x4u, 0x0u, Ck2NetValueType::Enum, kMod, Ck2NetStatus::Proved, "raw", "", "5", "0x140A79470#L94-L97" },
            { "action", "Actions", 0x368u, 0x0u, 0x0u, Ck2NetValueType::ActionList, kMod | kCreateOnly, Ck2NetStatus::Proved, "job-title-action-list", "", "", "0x140A79470#L33-L88" },
        };
        inline constexpr std::uint32_t kFieldCount = 27u;

        static_assert(sizeof(kFields) / sizeof(kFields[0]) == kFieldCount, "field table length does not match kFieldCount");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");
        static_assert(kIdField + kIdWidth <= kSize, "the ordinal runs past kSize");
        static_assert(IsValidFieldWidth(kWidthDignity), "dignity has an invalid width");
        static_assert(kOffsetDignity + kWidthDignity <= kSize, "dignity exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthTitleKey), "title has an invalid width");
        static_assert(kOffsetTitleKey + kWidthTitleKey <= kSize, "title exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthTitleFemaleKey), "title_female has an invalid width");
        static_assert(kOffsetTitleFemaleKey + kWidthTitleFemaleKey <= kSize, "title_female exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthFoa), "foa has an invalid width");
        static_assert(kOffsetFoa + kWidthFoa <= kSize, "foa exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAllow), "allow has an invalid width");
        static_assert(IsValidFieldWidth(kWidthGainEffect), "gain_effect has an invalid width");
        static_assert(IsValidFieldWidth(kWidthLoseEffect), "lose_effect has an invalid width");
        static_assert(IsValidFieldWidth(kWidthRetireEffect), "retire_effect has an invalid width");
        static_assert(IsValidFieldWidth(kWidthDeathEffect), "death_effect has an invalid width");
        static_assert(IsValidFieldWidth(kWidthIsVoter), "is_voter has an invalid width");
        static_assert(kOffsetIsVoter + kWidthIsVoter <= kSize, "is_voter exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthIsOffmapHolder), "is_offmap_holder has an invalid width");
        static_assert(kOffsetIsOffmapHolder + kWidthIsOffmapHolder <= kSize, "is_offmap_holder exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthViceroy), "viceroy has an invalid width");
        static_assert(kOffsetViceroy + kWidthViceroy <= kSize, "viceroy exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthIsChancellor), "is_chancellor has an invalid width");
        static_assert(kOffsetIsChancellor + kWidthIsChancellor <= kSize, "is_chancellor exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthIsMarshal), "is_marshal has an invalid width");
        static_assert(kOffsetIsMarshal + kWidthIsMarshal <= kSize, "is_marshal exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthIsTreasurer), "is_treasurer has an invalid width");
        static_assert(kOffsetIsTreasurer + kWidthIsTreasurer <= kSize, "is_treasurer exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthIsSpymaster), "is_spymaster has an invalid width");
        static_assert(kOffsetIsSpymaster + kWidthIsSpymaster <= kSize, "is_spymaster exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthIsSpiritual), "is_spiritual has an invalid width");
        static_assert(kOffsetIsSpiritual + kWidthIsSpiritual <= kSize, "is_spiritual exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthLiftFow), "lift_fow has an invalid width");
        static_assert(kOffsetLiftFow + kWidthLiftFow <= kSize, "lift_fow exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthLiftNeighborFow), "lift_neighbor_fow has an invalid width");
        static_assert(kOffsetLiftNeighborFow + kWidthLiftNeighborFow <= kSize, "lift_neighbor_fow exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthShowInCouncilScreen), "show_in_council_screen has an invalid width");
        static_assert(kOffsetShowInCouncilScreen + kWidthShowInCouncilScreen <= kSize, "show_in_council_screen exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthMonthlySalary), "monthly_salary has an invalid width");
        static_assert(kOffsetMonthlySalary + kWidthMonthlySalary <= kSize, "monthly_salary exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthMonthlyPrestige), "monthly_prestige has an invalid width");
        static_assert(kOffsetMonthlyPrestige + kWidthMonthlyPrestige <= kSize, "monthly_prestige exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthMonthlyPiety), "monthly_piety has an invalid width");
        static_assert(kOffsetMonthlyPiety + kWidthMonthlyPiety <= kSize, "monthly_piety exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthOpinionEffect), "opinion_effect has an invalid width");
        static_assert(kOffsetOpinionEffect + kWidthOpinionEffect <= kSize, "opinion_effect exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthDismissTrigger), "dismiss_trigger has an invalid width");
        static_assert(IsValidFieldWidth(kWidthAttribute), "attribute has an invalid width");
        static_assert(kOffsetAttribute + kWidthAttribute <= kSize, "attribute exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthActions), "action has an invalid width");

        inline constexpr Ck2NetKindDesc kKind = {
            "job_title",
            "job_titles",
            kLoaderId,
            kWrapper,
            kDirIndex,
            Ck2NetShape::A1,
            Ck2NetNest::None,
            kSize,
            kCtorId,
            kPrepareId,
            kFinaliseId,
            Ck2NetScope::Object,
            { kRegistryRva, 0x1u, 0x88u, 0x0u, 0x4u, 0x8u, 0x10u, 0x18u, 0x20u },
            { Ck2NetInsert::HashVector, kInsertId, kPushId },
            Ck2NetIdRule::NextOrdinal,
            kIdField,
            kIdWidth,
            kIdVector,
            Ck2NetIdScan::Vector,
            kNameOffset,
            Ck2NetSave::Name,
            Ck2NetAfterInsert::ParseVtable3,
            kFields,
            kFieldCount,
            "job_actions",
            Ck2NetStatus::Proved,
            "$name,$ordinal",
            { "", kParentCreateId, "", kParentField },
            Ck2NetFind::NameHash,
            kFindId,
        };
    }

    namespace law
    {
        inline constexpr Ck2NetId kLoaderId = 0x22b5u;
        inline constexpr Ck2NetWrapper kWrapper = Ck2NetWrapper::W3;
        inline constexpr std::uint32_t kDirIndex = 0x31u;
        inline constexpr Ck2NetId kCtorId = 0x2286u;
        inline constexpr Ck2NetId kPrepareId = 0u;
        inline constexpr Ck2NetId kInsertId = 0x1019u;
        inline constexpr Ck2NetId kPushId = 0xb54u;
        inline constexpr Ck2NetId kFinaliseId = 0u;
        inline constexpr std::uint32_t kSize = 0x940u;
        inline constexpr std::uint32_t kRegistryRva = 0x176dad8u;
        inline constexpr std::uint32_t kNameOffset = 0x368u;
        inline constexpr std::uint32_t kIdField = 0x0u;
        inline constexpr std::uint32_t kIdWidth = 0x4u;
        inline constexpr std::uint32_t kIdVector = 0x0u;
        inline constexpr Ck2NetId kParentCreateId = 0x22b4u;
        inline constexpr std::uint32_t kParentField = 0x398u;
        inline constexpr Ck2NetId kFindId = 0x101au;

        inline constexpr std::uint32_t kOffsetIcon = 0x340u;
        inline constexpr std::uint32_t kWidthIcon = 0x4u;
        inline constexpr std::uint32_t kOffsetShowAsTitle = 0x392u;
        inline constexpr std::uint32_t kWidthShowAsTitle = 0x1u;
        inline constexpr std::uint32_t kOffsetMajor = 0x393u;
        inline constexpr std::uint32_t kWidthMajor = 0x1u;
        inline constexpr std::uint32_t kOffsetGroup = 0x398u;
        inline constexpr std::uint32_t kWidthGroup = 0x8u;
        inline constexpr std::uint32_t kOffsetIconReligion = 0x3a0u;
        inline constexpr std::uint32_t kWidthIconReligion = 0x8u;
        inline constexpr std::uint32_t kOffsetThirdPartyAllow = 0x3c8u;
        inline constexpr std::uint32_t kWidthThirdPartyAllow = 0x0u;
        inline constexpr std::uint32_t kOffsetAllow = 0x428u;
        inline constexpr std::uint32_t kWidthAllow = 0x0u;
        inline constexpr std::uint32_t kOffsetRevokeAllowed = 0x488u;
        inline constexpr std::uint32_t kWidthRevokeAllowed = 0x0u;
        inline constexpr std::uint32_t kOffsetEffect = 0x4e8u;
        inline constexpr std::uint32_t kWidthEffect = 0x0u;
        inline constexpr std::uint32_t kOffsetPassEffect = 0x548u;
        inline constexpr std::uint32_t kWidthPassEffect = 0x0u;
        inline constexpr std::uint32_t kOffsetRevokeEffect = 0x5a8u;
        inline constexpr std::uint32_t kWidthRevokeEffect = 0x0u;
        inline constexpr std::uint32_t kOffsetDiplomacyIcon = 0x890u;
        inline constexpr std::uint32_t kWidthDiplomacyIcon = 0x20u;
        inline constexpr std::uint32_t kOffsetOnlyIndependent = 0x8b0u;
        inline constexpr std::uint32_t kWidthOnlyIndependent = 0x0u;
        inline constexpr std::uint32_t kOffsetOnlyPlayable = 0x8b0u;
        inline constexpr std::uint32_t kWidthOnlyPlayable = 0x0u;
        inline constexpr std::uint32_t kOffsetOnlyRulers = 0x8b0u;
        inline constexpr std::uint32_t kWidthOnlyRulers = 0x0u;
        inline constexpr std::uint32_t kOffsetFilter = 0x8b4u;
        inline constexpr std::uint32_t kWidthFilter = 0x4u;
        inline constexpr std::uint32_t kOffsetAiTargetFilter = 0x8b8u;
        inline constexpr std::uint32_t kWidthAiTargetFilter = 0x4u;
        inline constexpr std::uint32_t kOffsetThirdPartyFilter = 0x8bcu;
        inline constexpr std::uint32_t kWidthThirdPartyFilter = 0x4u;
        inline constexpr std::uint32_t kOffsetAiThirdPartyFilter = 0x8c0u;
        inline constexpr std::uint32_t kWidthAiThirdPartyFilter = 0x4u;
        inline constexpr std::uint32_t kOffsetAiCheckInterval = 0x8c4u;
        inline constexpr std::uint32_t kWidthAiCheckInterval = 0x4u;
        inline constexpr std::uint32_t kOffsetOldestChildOpinion = 0x8ccu;
        inline constexpr std::uint32_t kWidthOldestChildOpinion = 0x4u;
        inline constexpr std::uint32_t kOffsetYoungestChildOpinion = 0x8d0u;
        inline constexpr std::uint32_t kWidthYoungestChildOpinion = 0x4u;
        inline constexpr std::uint32_t kOffsetChildOpinion = 0x8d4u;
        inline constexpr std::uint32_t kWidthChildOpinion = 0x4u;
        inline constexpr std::uint32_t kOffsetDynastyOpinion = 0x8d8u;
        inline constexpr std::uint32_t kWidthDynastyOpinion = 0x4u;
        inline constexpr std::uint32_t kOffsetVassalOpinion = 0x8dcu;
        inline constexpr std::uint32_t kWidthVassalOpinion = 0x4u;
        inline constexpr std::uint32_t kOffsetFeudalOpinion = 0x8e0u;
        inline constexpr std::uint32_t kWidthFeudalOpinion = 0x4u;
        inline constexpr std::uint32_t kOffsetFreeInvestVassalOpinion = 0x8e4u;
        inline constexpr std::uint32_t kWidthFreeInvestVassalOpinion = 0x4u;
        inline constexpr std::uint32_t kOffsetCityOpinion = 0x8e8u;
        inline constexpr std::uint32_t kWidthCityOpinion = 0x4u;
        inline constexpr std::uint32_t kOffsetTempleOpinion = 0x8ecu;
        inline constexpr std::uint32_t kWidthTempleOpinion = 0x4u;
        inline constexpr std::uint32_t kOffsetRelHeadOpinion = 0x8f0u;
        inline constexpr std::uint32_t kWidthRelHeadOpinion = 0x4u;
        inline constexpr std::uint32_t kOffsetMaleDynastyOpinion = 0x8f4u;
        inline constexpr std::uint32_t kWidthMaleDynastyOpinion = 0x4u;
        inline constexpr std::uint32_t kOffsetFemaleDynastyOpinion = 0x8f8u;
        inline constexpr std::uint32_t kWidthFemaleDynastyOpinion = 0x4u;
        inline constexpr std::uint32_t kOffsetTempleAllOpinion = 0x8fcu;
        inline constexpr std::uint32_t kWidthTempleAllOpinion = 0x4u;
        inline constexpr std::uint32_t kOffsetTribalOpinion = 0x900u;
        inline constexpr std::uint32_t kWidthTribalOpinion = 0x4u;
        inline constexpr std::uint32_t kOffsetUnreformedTribalOpinion = 0x904u;
        inline constexpr std::uint32_t kWidthUnreformedTribalOpinion = 0x4u;
        inline constexpr std::uint32_t kOffsetDemesneSize = 0x908u;
        inline constexpr std::uint32_t kWidthDemesneSize = 0x4u;
        inline constexpr std::uint32_t kOffsetVassalLimit = 0x90cu;
        inline constexpr std::uint32_t kWidthVassalLimit = 0x4u;
        inline constexpr std::uint32_t kOffsetSection = 0x910u;
        inline constexpr std::uint32_t kWidthSection = 0x1u;
        inline constexpr std::uint32_t kOffsetIsHighPrio = 0x91du;
        inline constexpr std::uint32_t kWidthIsHighPrio = 0x1u;
        inline constexpr std::uint32_t kOffsetIsInSociety = 0x920u;
        inline constexpr std::uint32_t kWidthIsInSociety = 0x1u;
        inline constexpr std::uint32_t kOffsetDefault = 0x921u;
        inline constexpr std::uint32_t kWidthDefault = 0x1u;
        inline constexpr std::uint32_t kOffsetHideInDecisionsList = 0x92bu;
        inline constexpr std::uint32_t kWidthHideInDecisionsList = 0x1u;
        inline constexpr std::uint32_t kOffsetIsMercenary = 0x92cu;
        inline constexpr std::uint32_t kWidthIsMercenary = 0x1u;
        inline constexpr std::uint32_t kOffsetButtonName = 0x930u;
        inline constexpr std::uint32_t kWidthButtonName = 0x4u;
        inline constexpr std::uint32_t kOffsetThirdParty = 0x934u;
        inline constexpr std::uint32_t kWidthThirdParty = 0x4u;
        inline constexpr std::uint32_t kOffsetShowThirdPartyScore = 0x938u;
        inline constexpr std::uint32_t kWidthShowThirdPartyScore = 0x1u;
        inline constexpr std::uint32_t kOffsetShowThirdPartyPotential = 0x939u;
        inline constexpr std::uint32_t kWidthShowThirdPartyPotential = 0x1u;
        inline constexpr std::uint32_t kOffsetAi = 0x93au;
        inline constexpr std::uint32_t kWidthAi = 0x1u;
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "icon", "Icon", 0x340u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "-1", "0x14086D420#L28-L32" },
            { "show_as_title", "ShowAsTitle", 0x392u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14086D420#L33-L39" },
            { "major", "Major", 0x393u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14086D420#L41-L48" },
            { "group", "Group", 0x398u, 0x8u, 0x0u, Ck2NetValueType::ParentName, kMod, Ck2NetStatus::Proved, "parent-name", "", "", "0x140466370#L48-L68; 0x14046B770#L20-L76" },
            { "icon_religion", "IconReligion", 0x3a0u, 0x8u, 0x0u, Ck2NetValueType::Int64, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140466370#L274-L293" },
            { "third_party_allow", "ThirdPartyAllow", 0x3c8u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140466370#L340-L342" },
            { "allow", "Allow", 0x428u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140466370#L82-L84" },
            { "revoke_allowed", "RevokeAllowed", 0x488u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140466370#L109-L111" },
            { "effect", "Effect", 0x4e8u, 0x0u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140466370#L70-L72" },
            { "pass_effect", "PassEffect", 0x548u, 0x0u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140466370#L44-L46" },
            { "revoke_effect", "RevokeEffect", 0x5a8u, 0x0u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140466370#L104-L106" },
            { "diplomacy_icon", "DiplomacyIcon", 0x890u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x140466370#L324-L326" },
            { "only_independent", "OnlyIndependent", 0x8b0u, 0x0u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "constant-int32", "", "3", "0x140466370#L146-L148" },
            { "only_playable", "OnlyPlayable", 0x8b0u, 0x0u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "constant-int32", "", "2", "0x140466370#L149-L151" },
            { "only_rulers", "OnlyRulers", 0x8b0u, 0x0u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "constant-int32", "", "1", "0x140466370#L143-L145" },
            { "filter", "Filter", 0x8b4u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140466370#L267-L270" },
            { "ai_target_filter", "AiTargetFilter", 0x8b8u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140466370#L262-L265" },
            { "third_party_filter", "ThirdPartyFilter", 0x8bcu, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140466370#L343-L345" },
            { "ai_third_party_filter", "AiThirdPartyFilter", 0x8c0u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140466370#L347-L349" },
            { "ai_check_interval", "AiCheckInterval", 0x8c4u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140466370#L374-L376" },
            { "oldest_child_opinion", "OldestChildOpinion", 0x8ccu, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140466370#L155-L157" },
            { "youngest_child_opinion", "YoungestChildOpinion", 0x8d0u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140466370#L158-L160" },
            { "child_opinion", "ChildOpinion", 0x8d4u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140466370#L152-L154" },
            { "dynasty_opinion", "DynastyOpinion", 0x8d8u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140466370#L134-L136" },
            { "vassal_opinion", "VassalOpinion", 0x8dcu, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140466370#L137-L139" },
            { "feudal_opinion", "FeudalOpinion", 0x8e0u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140466370#L39-L42" },
            { "free_invest_vassal_opinion", "FreeInvestVassalOpinion", 0x8e4u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140466370#L30-L36" },
            { "city_opinion", "CityOpinion", 0x8e8u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140466370#L125-L127" },
            { "temple_opinion", "TempleOpinion", 0x8ecu, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140466370#L128-L130" },
            { "rel_head_opinion", "RelHeadOpinion", 0x8f0u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140466370#L131-L133" },
            { "male_dynasty_opinion", "MaleDynastyOpinion", 0x8f4u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140466370#L205-L207" },
            { "female_dynasty_opinion", "FemaleDynastyOpinion", 0x8f8u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140466370#L208-L210" },
            { "temple_all_opinion", "TempleAllOpinion", 0x8fcu, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140466370#L213-L215" },
            { "tribal_opinion", "TribalOpinion", 0x900u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140466370#L192-L194" },
            { "unreformed_tribal_opinion", "UnreformedTribalOpinion", 0x904u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140466370#L250-L252" },
            { "demesne_size", "DemesneSize", 0x908u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140466370#L140-L142" },
            { "vassal_limit", "VassalLimit", 0x90cu, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140466370#L243-L245" },
            { "section", "Section", 0x910u, 0x1u, 0x0u, Ck2NetValueType::Int32, kCtorArg, Ck2NetStatus::Proved, "raw", "", "0", "0x14046BE80#L559-L581; 0x140464340#L104-L116" },
            { "is_high_prio", "IsHighPrio", 0x91du, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140466370#L197-L204" },
            { "is_in_society", "IsInSociety", 0x920u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140466370#L314-L320" },
            { "default", "Default", 0x921u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140466370#L116-L122" },
            { "hide_in_decisions_list", "HideInDecisionsList", 0x92bu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140466370#L235-L241" },
            { "is_mercenary", "IsMercenary", 0x92cu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140466370#L254-L260" },
            { "button_name", "ButtonName", 0x930u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140466370#L357-L373" },
            { "third_party", "ThirdParty", 0x934u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x140466370#L303-L312" },
            { "show_third_party_score", "ShowThirdPartyScore", 0x938u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140466370#L351-L353" },
            { "show_third_party_potential", "ShowThirdPartyPotential", 0x939u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140466370#L377-L379" },
            { "ai", "Ai", 0x93au, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140466370#L78-L80" },
        };
        inline constexpr std::uint32_t kFieldCount = 48u;

        static_assert(sizeof(kFields) / sizeof(kFields[0]) == kFieldCount, "field table length does not match kFieldCount");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");
        static_assert(IsValidFieldWidth(kWidthIcon), "icon has an invalid width");
        static_assert(kOffsetIcon + kWidthIcon <= kSize, "icon exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthShowAsTitle), "show_as_title has an invalid width");
        static_assert(kOffsetShowAsTitle + kWidthShowAsTitle <= kSize, "show_as_title exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthMajor), "major has an invalid width");
        static_assert(kOffsetMajor + kWidthMajor <= kSize, "major exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthGroup), "group has an invalid width");
        static_assert(kOffsetGroup + kWidthGroup <= kSize, "group exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthIconReligion), "icon_religion has an invalid width");
        static_assert(kOffsetIconReligion + kWidthIconReligion <= kSize, "icon_religion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthThirdPartyAllow), "third_party_allow has an invalid width");
        static_assert(IsValidFieldWidth(kWidthAllow), "allow has an invalid width");
        static_assert(IsValidFieldWidth(kWidthRevokeAllowed), "revoke_allowed has an invalid width");
        static_assert(IsValidFieldWidth(kWidthEffect), "effect has an invalid width");
        static_assert(IsValidFieldWidth(kWidthPassEffect), "pass_effect has an invalid width");
        static_assert(IsValidFieldWidth(kWidthRevokeEffect), "revoke_effect has an invalid width");
        static_assert(IsValidFieldWidth(kWidthDiplomacyIcon), "diplomacy_icon has an invalid width");
        static_assert(kOffsetDiplomacyIcon + kWidthDiplomacyIcon <= kSize, "diplomacy_icon exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthOnlyIndependent), "only_independent has an invalid width");
        static_assert(IsValidFieldWidth(kWidthOnlyPlayable), "only_playable has an invalid width");
        static_assert(IsValidFieldWidth(kWidthOnlyRulers), "only_rulers has an invalid width");
        static_assert(IsValidFieldWidth(kWidthFilter), "filter has an invalid width");
        static_assert(kOffsetFilter + kWidthFilter <= kSize, "filter exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAiTargetFilter), "ai_target_filter has an invalid width");
        static_assert(kOffsetAiTargetFilter + kWidthAiTargetFilter <= kSize, "ai_target_filter exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthThirdPartyFilter), "third_party_filter has an invalid width");
        static_assert(kOffsetThirdPartyFilter + kWidthThirdPartyFilter <= kSize, "third_party_filter exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAiThirdPartyFilter), "ai_third_party_filter has an invalid width");
        static_assert(kOffsetAiThirdPartyFilter + kWidthAiThirdPartyFilter <= kSize, "ai_third_party_filter exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAiCheckInterval), "ai_check_interval has an invalid width");
        static_assert(kOffsetAiCheckInterval + kWidthAiCheckInterval <= kSize, "ai_check_interval exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthOldestChildOpinion), "oldest_child_opinion has an invalid width");
        static_assert(kOffsetOldestChildOpinion + kWidthOldestChildOpinion <= kSize, "oldest_child_opinion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthYoungestChildOpinion), "youngest_child_opinion has an invalid width");
        static_assert(kOffsetYoungestChildOpinion + kWidthYoungestChildOpinion <= kSize, "youngest_child_opinion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthChildOpinion), "child_opinion has an invalid width");
        static_assert(kOffsetChildOpinion + kWidthChildOpinion <= kSize, "child_opinion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthDynastyOpinion), "dynasty_opinion has an invalid width");
        static_assert(kOffsetDynastyOpinion + kWidthDynastyOpinion <= kSize, "dynasty_opinion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthVassalOpinion), "vassal_opinion has an invalid width");
        static_assert(kOffsetVassalOpinion + kWidthVassalOpinion <= kSize, "vassal_opinion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthFeudalOpinion), "feudal_opinion has an invalid width");
        static_assert(kOffsetFeudalOpinion + kWidthFeudalOpinion <= kSize, "feudal_opinion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthFreeInvestVassalOpinion), "free_invest_vassal_opinion has an invalid width");
        static_assert(kOffsetFreeInvestVassalOpinion + kWidthFreeInvestVassalOpinion <= kSize, "free_invest_vassal_opinion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCityOpinion), "city_opinion has an invalid width");
        static_assert(kOffsetCityOpinion + kWidthCityOpinion <= kSize, "city_opinion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthTempleOpinion), "temple_opinion has an invalid width");
        static_assert(kOffsetTempleOpinion + kWidthTempleOpinion <= kSize, "temple_opinion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthRelHeadOpinion), "rel_head_opinion has an invalid width");
        static_assert(kOffsetRelHeadOpinion + kWidthRelHeadOpinion <= kSize, "rel_head_opinion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthMaleDynastyOpinion), "male_dynasty_opinion has an invalid width");
        static_assert(kOffsetMaleDynastyOpinion + kWidthMaleDynastyOpinion <= kSize, "male_dynasty_opinion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthFemaleDynastyOpinion), "female_dynasty_opinion has an invalid width");
        static_assert(kOffsetFemaleDynastyOpinion + kWidthFemaleDynastyOpinion <= kSize, "female_dynasty_opinion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthTempleAllOpinion), "temple_all_opinion has an invalid width");
        static_assert(kOffsetTempleAllOpinion + kWidthTempleAllOpinion <= kSize, "temple_all_opinion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthTribalOpinion), "tribal_opinion has an invalid width");
        static_assert(kOffsetTribalOpinion + kWidthTribalOpinion <= kSize, "tribal_opinion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthUnreformedTribalOpinion), "unreformed_tribal_opinion has an invalid width");
        static_assert(kOffsetUnreformedTribalOpinion + kWidthUnreformedTribalOpinion <= kSize, "unreformed_tribal_opinion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthDemesneSize), "demesne_size has an invalid width");
        static_assert(kOffsetDemesneSize + kWidthDemesneSize <= kSize, "demesne_size exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthVassalLimit), "vassal_limit has an invalid width");
        static_assert(kOffsetVassalLimit + kWidthVassalLimit <= kSize, "vassal_limit exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthSection), "section has an invalid width");
        static_assert(kOffsetSection + kWidthSection <= kSize, "section exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthIsHighPrio), "is_high_prio has an invalid width");
        static_assert(kOffsetIsHighPrio + kWidthIsHighPrio <= kSize, "is_high_prio exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthIsInSociety), "is_in_society has an invalid width");
        static_assert(kOffsetIsInSociety + kWidthIsInSociety <= kSize, "is_in_society exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthDefault), "default has an invalid width");
        static_assert(kOffsetDefault + kWidthDefault <= kSize, "default exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthHideInDecisionsList), "hide_in_decisions_list has an invalid width");
        static_assert(kOffsetHideInDecisionsList + kWidthHideInDecisionsList <= kSize, "hide_in_decisions_list exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthIsMercenary), "is_mercenary has an invalid width");
        static_assert(kOffsetIsMercenary + kWidthIsMercenary <= kSize, "is_mercenary exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthButtonName), "button_name has an invalid width");
        static_assert(kOffsetButtonName + kWidthButtonName <= kSize, "button_name exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthThirdParty), "third_party has an invalid width");
        static_assert(kOffsetThirdParty + kWidthThirdParty <= kSize, "third_party exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthShowThirdPartyScore), "show_third_party_score has an invalid width");
        static_assert(kOffsetShowThirdPartyScore + kWidthShowThirdPartyScore <= kSize, "show_third_party_score exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthShowThirdPartyPotential), "show_third_party_potential has an invalid width");
        static_assert(kOffsetShowThirdPartyPotential + kWidthShowThirdPartyPotential <= kSize, "show_third_party_potential exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAi), "ai has an invalid width");
        static_assert(kOffsetAi + kWidthAi <= kSize, "ai exceeds kSize");

        inline constexpr Ck2NetKindDesc kKind = {
            "law",
            "laws",
            kLoaderId,
            kWrapper,
            kDirIndex,
            Ck2NetShape::D,
            Ck2NetNest::Object,
            kSize,
            kCtorId,
            kPrepareId,
            kFinaliseId,
            Ck2NetScope::None,
            { kRegistryRva, 0x1u, 0x218u, 0x0u, 0x4u, 0x8u, 0x10u, 0x18u, 0x20u },
            { Ck2NetInsert::Parent, kInsertId, kPushId },
            Ck2NetIdRule::None,
            kIdField,
            kIdWidth,
            kIdVector,
            Ck2NetIdScan::None,
            kNameOffset,
            Ck2NetSave::Name,
            Ck2NetAfterInsert::None,
            kFields,
            kFieldCount,
            "law_group",
            Ck2NetStatus::Proved,
            "$name,section",
            { "law_group", kParentCreateId, "manager+0x268 hash / manager+0x278 vector", kParentField },
            Ck2NetFind::NameHash,
            kFindId,
        };
    }

    namespace law_group
    {
        inline constexpr Ck2NetId kLoaderId = 0x22b5u;
        inline constexpr Ck2NetWrapper kWrapper = Ck2NetWrapper::W3;
        inline constexpr std::uint32_t kDirIndex = 0x31u;
        inline constexpr Ck2NetId kCtorId = 0x227du;
        inline constexpr Ck2NetId kPrepareId = 0u;
        inline constexpr Ck2NetId kInsertId = 0x22c0u;
        inline constexpr Ck2NetId kPushId = 0xb54u;
        inline constexpr Ck2NetId kFinaliseId = 0u;
        inline constexpr std::uint32_t kSize = 0xd8u;
        inline constexpr std::uint32_t kRegistryRva = 0x176dad8u;
        inline constexpr std::uint32_t kNameOffset = 0x28u;
        inline constexpr std::uint32_t kIdField = 0x0u;
        inline constexpr std::uint32_t kIdWidth = 0x4u;
        inline constexpr std::uint32_t kIdVector = 0x0u;
        inline constexpr Ck2NetId kParentCreateId = 0u;
        inline constexpr std::uint32_t kParentField = 0x0u;
        inline constexpr Ck2NetId kFindId = 0x22c1u;

        inline constexpr std::uint32_t kOffsetLawType = 0x68u;
        inline constexpr std::uint32_t kWidthLawType = 0x4u;
        inline constexpr std::uint32_t kOffsetLeftValue = 0x70u;
        inline constexpr std::uint32_t kWidthLeftValue = 0x20u;
        inline constexpr std::uint32_t kOffsetRightValue = 0x90u;
        inline constexpr std::uint32_t kWidthRightValue = 0x20u;
        inline constexpr std::uint32_t kOffsetSliderSprite = 0xb0u;
        inline constexpr std::uint32_t kWidthSliderSprite = 0x20u;
        inline constexpr std::uint32_t kOffsetAllowedForCouncillors = 0xd0u;
        inline constexpr std::uint32_t kWidthAllowedForCouncillors = 0x1u;
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "law_type", "LawType", 0x68u, 0x4u, 0x0u, Ck2NetValueType::Enum, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1404640A0#L12-L14; tokens 0x14007E3F0#L1753,L3693-L3694" },
            { "left_value", "LeftValue", 0x70u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x1404640A0#L16-L28" },
            { "right_value", "RightValue", 0x90u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x1404640A0#L29-L41" },
            { "slider_sprite", "SliderSprite", 0xb0u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x1404640A0#L42-L54" },
            { "allowed_for_councillors", "AllowedForCouncillors", 0xd0u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1404640A0#L55-L63" },
        };
        inline constexpr std::uint32_t kFieldCount = 5u;

        static_assert(sizeof(kFields) / sizeof(kFields[0]) == kFieldCount, "field table length does not match kFieldCount");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");
        static_assert(IsValidFieldWidth(kWidthLawType), "law_type has an invalid width");
        static_assert(kOffsetLawType + kWidthLawType <= kSize, "law_type exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthLeftValue), "left_value has an invalid width");
        static_assert(kOffsetLeftValue + kWidthLeftValue <= kSize, "left_value exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthRightValue), "right_value has an invalid width");
        static_assert(kOffsetRightValue + kWidthRightValue <= kSize, "right_value exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthSliderSprite), "slider_sprite has an invalid width");
        static_assert(kOffsetSliderSprite + kWidthSliderSprite <= kSize, "slider_sprite exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAllowedForCouncillors), "allowed_for_councillors has an invalid width");
        static_assert(kOffsetAllowedForCouncillors + kWidthAllowedForCouncillors <= kSize, "allowed_for_councillors exceeds kSize");

        inline constexpr Ck2NetKindDesc kKind = {
            "law_group",
            "law_groups",
            kLoaderId,
            kWrapper,
            kDirIndex,
            Ck2NetShape::D,
            Ck2NetNest::None,
            kSize,
            kCtorId,
            kPrepareId,
            kFinaliseId,
            Ck2NetScope::None,
            { kRegistryRva, 0x1u, 0x268u, 0x0u, 0x4u, 0x8u, 0x10u, 0x18u, 0x20u },
            { Ck2NetInsert::HashVector, kInsertId, kPushId },
            Ck2NetIdRule::None,
            kIdField,
            kIdWidth,
            kIdVector,
            Ck2NetIdScan::None,
            kNameOffset,
            Ck2NetSave::None,
            Ck2NetAfterInsert::None,
            kFields,
            kFieldCount,
            "",
            Ck2NetStatus::Proved,
            "$name",
            { "", kParentCreateId, "", kParentField },
            Ck2NetFind::NameHash,
            kFindId,
        };
    }

    namespace mercenary
    {
        inline constexpr Ck2NetId kLoaderId = 0x3a3bu;
        inline constexpr Ck2NetWrapper kWrapper = Ck2NetWrapper::W3;
        inline constexpr std::uint32_t kDirIndex = 0x22u;
        inline constexpr Ck2NetId kCtorId = 0x3a33u;
        inline constexpr Ck2NetId kPrepareId = 0u;
        inline constexpr Ck2NetId kInsertId = 0x3a40u;
        inline constexpr Ck2NetId kPushId = 0xa96u;
        inline constexpr Ck2NetId kFinaliseId = 0u;
        inline constexpr std::uint32_t kSize = 0x80u;
        inline constexpr std::uint32_t kRegistryRva = 0x1666d38u;
        inline constexpr std::uint32_t kNameOffset = 0x10u;
        inline constexpr std::uint32_t kIdField = 0x0u;
        inline constexpr std::uint32_t kIdWidth = 0x4u;
        inline constexpr std::uint32_t kIdVector = 0x0u;
        inline constexpr Ck2NetId kParentCreateId = 0u;
        inline constexpr std::uint32_t kParentField = 0x0u;
        inline constexpr Ck2NetId kFindId = 0x20feu;

        inline constexpr std::uint32_t kOffsetLevySize = 0x38u;
        inline constexpr std::uint32_t kWidthLevySize = 0x4u;
        inline constexpr std::uint32_t kOffsetLightInfantry = 0x3cu;
        inline constexpr std::uint32_t kWidthLightInfantry = 0x4u;
        inline constexpr std::uint32_t kOffsetHeavyInfantry = 0x40u;
        inline constexpr std::uint32_t kWidthHeavyInfantry = 0x4u;
        inline constexpr std::uint32_t kOffsetPikemen = 0x44u;
        inline constexpr std::uint32_t kWidthPikemen = 0x4u;
        inline constexpr std::uint32_t kOffsetLightCavalry = 0x48u;
        inline constexpr std::uint32_t kWidthLightCavalry = 0x4u;
        inline constexpr std::uint32_t kOffsetKnights = 0x4cu;
        inline constexpr std::uint32_t kWidthKnights = 0x4u;
        inline constexpr std::uint32_t kOffsetArchers = 0x50u;
        inline constexpr std::uint32_t kWidthArchers = 0x4u;
        inline constexpr std::uint32_t kOffsetSpecialTroopCount = 0x54u;
        inline constexpr std::uint32_t kWidthSpecialTroopCount = 0x4u;
        inline constexpr std::uint32_t kOffsetGalleys = 0x58u;
        inline constexpr std::uint32_t kWidthGalleys = 0x4u;
        inline constexpr std::uint32_t kOffsetNumSubunits = 0x5cu;
        inline constexpr std::uint32_t kWidthNumSubunits = 0x4u;
        inline constexpr std::uint32_t kOffsetSpecialTroop = 0x60u;
        inline constexpr std::uint32_t kWidthSpecialTroop = 0x8u;
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "levy_size", "LevySize", 0x38u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14082FB20#L96-L99" },
            { "light_infantry", "LightInfantry", 0x3cu, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14082FB20#L101-L102" },
            { "heavy_infantry", "HeavyInfantry", 0x40u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14082FB20#L62-L64" },
            { "pikemen", "Pikemen", 0x44u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14082FB20#L107-L109" },
            { "light_cavalry", "LightCavalry", 0x48u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14082FB20#L27-L28" },
            { "knights", "Knights", 0x4cu, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14082FB20#L104-L106" },
            { "archers", "Archers", 0x50u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14082FB20#L65-L67" },
            { "special_troop_count", "SpecialTroopCount", 0x54u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod | kCreateOnly, Ck2NetStatus::Proved, "raw", "", "0", "0x14082FB20#L88-L92" },
            { "galleys", "Galleys", 0x58u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14082FB20#L111-L118" },
            { "num_subunits", "NumSubunits", 0x5cu, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "3", "0x14082FB20#L112-L114" },
            { "special_troop", "SpecialTroop", 0x60u, 0x8u, 0x0u, Ck2NetValueType::SpecialTroopName, kMod | kCreateOnly, Ck2NetStatus::Proved, "special-troop-name", "", "", "0x14082FB20#L88-L92" },
        };
        inline constexpr std::uint32_t kFieldCount = 11u;

        static_assert(sizeof(kFields) / sizeof(kFields[0]) == kFieldCount, "field table length does not match kFieldCount");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");
        static_assert(IsValidFieldWidth(kWidthLevySize), "levy_size has an invalid width");
        static_assert(kOffsetLevySize + kWidthLevySize <= kSize, "levy_size exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthLightInfantry), "light_infantry has an invalid width");
        static_assert(kOffsetLightInfantry + kWidthLightInfantry <= kSize, "light_infantry exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthHeavyInfantry), "heavy_infantry has an invalid width");
        static_assert(kOffsetHeavyInfantry + kWidthHeavyInfantry <= kSize, "heavy_infantry exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthPikemen), "pikemen has an invalid width");
        static_assert(kOffsetPikemen + kWidthPikemen <= kSize, "pikemen exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthLightCavalry), "light_cavalry has an invalid width");
        static_assert(kOffsetLightCavalry + kWidthLightCavalry <= kSize, "light_cavalry exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthKnights), "knights has an invalid width");
        static_assert(kOffsetKnights + kWidthKnights <= kSize, "knights exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthArchers), "archers has an invalid width");
        static_assert(kOffsetArchers + kWidthArchers <= kSize, "archers exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthSpecialTroopCount), "special_troop_count has an invalid width");
        static_assert(kOffsetSpecialTroopCount + kWidthSpecialTroopCount <= kSize, "special_troop_count exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthGalleys), "galleys has an invalid width");
        static_assert(kOffsetGalleys + kWidthGalleys <= kSize, "galleys exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthNumSubunits), "num_subunits has an invalid width");
        static_assert(kOffsetNumSubunits + kWidthNumSubunits <= kSize, "num_subunits exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthSpecialTroop), "special_troop has an invalid width");
        static_assert(kOffsetSpecialTroop + kWidthSpecialTroop <= kSize, "special_troop exceeds kSize");

        inline constexpr Ck2NetKindDesc kKind = {
            "mercenary",
            "mercenaries",
            kLoaderId,
            kWrapper,
            kDirIndex,
            Ck2NetShape::A1,
            Ck2NetNest::None,
            kSize,
            kCtorId,
            kPrepareId,
            kFinaliseId,
            Ck2NetScope::None,
            { kRegistryRva, 0x1u, 0x0u, 0x0u, 0x4u, 0x8u, 0x10u, 0x18u, 0x20u },
            { Ck2NetInsert::HashVector, kInsertId, kPushId },
            Ck2NetIdRule::None,
            kIdField,
            kIdWidth,
            kIdVector,
            Ck2NetIdScan::None,
            kNameOffset,
            Ck2NetSave::None,
            Ck2NetAfterInsert::ParseVtable3,
            kFields,
            kFieldCount,
            "",
            Ck2NetStatus::Proved,
            "$name",
            { "", kParentCreateId, "", kParentField },
            Ck2NetFind::NameHash,
            kFindId,
        };
    }

    namespace minor_title
    {
        inline constexpr Ck2NetId kLoaderId = 0x46bbu;
        inline constexpr Ck2NetWrapper kWrapper = Ck2NetWrapper::W0;
        inline constexpr std::uint32_t kDirIndex = 0x15u;
        inline constexpr Ck2NetId kCtorId = 0x468cu;
        inline constexpr Ck2NetId kPrepareId = 0u;
        inline constexpr Ck2NetId kInsertId = 0x46e1u;
        inline constexpr Ck2NetId kPushId = 0xa96u;
        inline constexpr Ck2NetId kFinaliseId = 0u;
        inline constexpr std::uint32_t kSize = 0x4b8u;
        inline constexpr std::uint32_t kRegistryRva = 0x1667508u;
        inline constexpr std::uint32_t kNameOffset = 0x298u;
        inline constexpr std::uint32_t kIdField = 0x2bcu;
        inline constexpr std::uint32_t kIdWidth = 0x2u;
        inline constexpr std::uint32_t kIdVector = 0x0u;
        inline constexpr Ck2NetId kParentCreateId = 0u;
        inline constexpr std::uint32_t kParentField = 0x0u;
        inline constexpr Ck2NetId kFindId = 0x46e3u;

        inline constexpr std::uint32_t kOffsetGainEffect = 0x118u;
        inline constexpr std::uint32_t kWidthGainEffect = 0x0u;
        inline constexpr std::uint32_t kOffsetLoseEffect = 0x178u;
        inline constexpr std::uint32_t kWidthLoseEffect = 0x0u;
        inline constexpr std::uint32_t kOffsetGrantLimit = 0x2d0u;
        inline constexpr std::uint32_t kWidthGrantLimit = 0x4u;
        inline constexpr std::uint32_t kOffsetRealmInName = 0x2d5u;
        inline constexpr std::uint32_t kWidthRealmInName = 0x1u;
        inline constexpr std::uint32_t kOffsetShowAsTitle = 0x2d7u;
        inline constexpr std::uint32_t kWidthShowAsTitle = 0x1u;
        inline constexpr std::uint32_t kOffsetMessage = 0x2d9u;
        inline constexpr std::uint32_t kWidthMessage = 0x1u;
        inline constexpr std::uint32_t kOffsetOpinionEffect = 0x2e0u;
        inline constexpr std::uint32_t kWidthOpinionEffect = 0x4u;
        inline constexpr std::uint32_t kOffsetMonthlySalary = 0x2e8u;
        inline constexpr std::uint32_t kWidthMonthlySalary = 0x8u;
        inline constexpr std::uint32_t kOffsetMonthlyPrestige = 0x2f0u;
        inline constexpr std::uint32_t kWidthMonthlyPrestige = 0x4u;
        inline constexpr std::uint32_t kOffsetAllowedToHold = 0x2f8u;
        inline constexpr std::uint32_t kWidthAllowedToHold = 0x0u;
        inline constexpr std::uint32_t kOffsetAllowedToGrant = 0x358u;
        inline constexpr std::uint32_t kWidthAllowedToGrant = 0x0u;
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "gain_effect", "GainEffect", 0x118u, 0x0u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140A439F0#L56-L59; 0x140A435B0#L60" },
            { "lose_effect", "LoseEffect", 0x178u, 0x0u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140A439F0#L52-L55; 0x140A435B0#L61" },
            { "grant_limit", "GrantLimit", 0x2d0u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140A7C820#L66-L68 (key 10933 = 0x2ab5: FID_conflict_atoi then a store at param_1+0x2d0)" },
            { "realm_in_name", "RealmInName", 0x2d5u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140A7C820#L31-L32 (key 11199 = 0x2bbf: the shared boolean store at +0x2d5); ctor default 0 - 0x140A7A340#L18 writes 0x10000 across +0x2d4..+0x2db, so only +0x2d6 (revoke_allowed) starts set" },
            { "show_as_title", "ShowAsTitle", 0x2d7u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140A7C820#L119-L121 (key 11508 = 0x2cf4: the shared boolean store at +0x2d7)" },
            { "message", "Message", 0x2d9u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140A7C820#L89-L90 (key 226 = 0xe2: the arm sets param_1+0x2d9) and the shared boolean store at #L102" },
            { "opinion_effect", "OpinionEffect", 0x2e0u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140A7C820#L47-L49 (key 11452 = 0x2cbc: FID_conflict_atoi then a store at +0x2e0)" },
            { "monthly_salary", "MonthlySalary", 0x2e8u, 0x8u, 0x0u, Ck2NetValueType::Int64, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140A7C820#L52-L53 (key 11455 = 0x2cbf: FUN_140c34530); an integer is stored <<15 and a decimal as trunc(value x 32768 + signal 0.5), so the store is Q15 rounded away from zero - 0x140C354A0#L113, #L108, constants DAT_1410f5620 = 32768.0, DAT_1410f54d8 = +0.5, DAT_1410f57a8 = -0.5" },
            { "monthly_prestige", "MonthlyPrestige", 0x2f0u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140A7C820#L104-L107 (key 11456 = 0x2cc0: FUN_1409097a0 checks the number then FUN_140c352d0 stores value x1000)" },
            { "allowed_to_hold", "AllowedToHold", 0x2f8u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140A7C820#L150-L155; 0x140A7A340#L25-L29" },
            { "allowed_to_grant", "AllowedToGrant", 0x358u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140A7C820#L156-L159; 0x140A7A340#L27-L31" },
        };
        inline constexpr std::uint32_t kFieldCount = 11u;

        static_assert(sizeof(kFields) / sizeof(kFields[0]) == kFieldCount, "field table length does not match kFieldCount");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");
        static_assert(kIdField + kIdWidth <= kSize, "the ordinal runs past kSize");
        static_assert(IsValidFieldWidth(kWidthGainEffect), "gain_effect has an invalid width");
        static_assert(IsValidFieldWidth(kWidthLoseEffect), "lose_effect has an invalid width");
        static_assert(IsValidFieldWidth(kWidthGrantLimit), "grant_limit has an invalid width");
        static_assert(kOffsetGrantLimit + kWidthGrantLimit <= kSize, "grant_limit exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthRealmInName), "realm_in_name has an invalid width");
        static_assert(kOffsetRealmInName + kWidthRealmInName <= kSize, "realm_in_name exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthShowAsTitle), "show_as_title has an invalid width");
        static_assert(kOffsetShowAsTitle + kWidthShowAsTitle <= kSize, "show_as_title exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthMessage), "message has an invalid width");
        static_assert(kOffsetMessage + kWidthMessage <= kSize, "message exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthOpinionEffect), "opinion_effect has an invalid width");
        static_assert(kOffsetOpinionEffect + kWidthOpinionEffect <= kSize, "opinion_effect exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthMonthlySalary), "monthly_salary has an invalid width");
        static_assert(kOffsetMonthlySalary + kWidthMonthlySalary <= kSize, "monthly_salary exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthMonthlyPrestige), "monthly_prestige has an invalid width");
        static_assert(kOffsetMonthlyPrestige + kWidthMonthlyPrestige <= kSize, "monthly_prestige exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAllowedToHold), "allowed_to_hold has an invalid width");
        static_assert(IsValidFieldWidth(kWidthAllowedToGrant), "allowed_to_grant has an invalid width");

        inline constexpr Ck2NetKindDesc kKind = {
            "minor_title",
            "minor_titles",
            kLoaderId,
            kWrapper,
            kDirIndex,
            Ck2NetShape::A1,
            Ck2NetNest::None,
            kSize,
            kCtorId,
            kPrepareId,
            kFinaliseId,
            Ck2NetScope::None,
            { kRegistryRva, 0x1u, 0x160u, 0x0u, 0x4u, 0x8u, 0x10u, 0x18u, 0x20u },
            { Ck2NetInsert::HashVector, kInsertId, kPushId },
            Ck2NetIdRule::NextOrdinal,
            kIdField,
            kIdWidth,
            kIdVector,
            Ck2NetIdScan::Vector,
            kNameOffset,
            Ck2NetSave::Name,
            Ck2NetAfterInsert::None,
            kFields,
            kFieldCount,
            "",
            Ck2NetStatus::Proved,
            "$name,$ordinal",
            { "", kParentCreateId, "", kParentField },
            Ck2NetFind::NameHash,
            kFindId,
        };
    }

    namespace nickname
    {
        inline constexpr Ck2NetId kLoaderId = 0x3bdeu;
        inline constexpr Ck2NetWrapper kWrapper = Ck2NetWrapper::W4;
        inline constexpr std::uint32_t kDirIndex = 0x14u;
        inline constexpr Ck2NetId kCtorId = 0x3bccu;
        inline constexpr Ck2NetId kPrepareId = 0u;
        inline constexpr Ck2NetId kInsertId = 0x1115u;
        inline constexpr Ck2NetId kPushId = 0xa96u;
        inline constexpr Ck2NetId kFinaliseId = 0u;
        inline constexpr std::uint32_t kSize = 0x148u;
        inline constexpr std::uint32_t kRegistryRva = 0x1667350u;
        inline constexpr std::uint32_t kNameOffset = 0x10u;
        inline constexpr std::uint32_t kIdField = 0x0u;
        inline constexpr std::uint32_t kIdWidth = 0x4u;
        inline constexpr std::uint32_t kIdVector = 0x0u;
        inline constexpr Ck2NetId kParentCreateId = 0u;
        inline constexpr std::uint32_t kParentField = 0x0u;
        inline constexpr Ck2NetId kFindId = 0x1116u;

        inline constexpr const Ck2NetFieldDesc* kFields = nullptr;
        inline constexpr std::uint32_t kFieldCount = 0u;

        static_assert(kFieldCount == 0u, "a kind with no field row must carry a null table");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");

        inline constexpr Ck2NetKindDesc kKind = {
            "nickname",
            "nicknames",
            kLoaderId,
            kWrapper,
            kDirIndex,
            Ck2NetShape::A1,
            Ck2NetNest::None,
            kSize,
            kCtorId,
            kPrepareId,
            kFinaliseId,
            Ck2NetScope::None,
            { kRegistryRva, 0x1u, 0x0u, 0x28u, 0x2cu, 0x30u, 0x10u, 0x18u, 0x20u },
            { Ck2NetInsert::HashVector, kInsertId, kPushId },
            Ck2NetIdRule::None,
            kIdField,
            kIdWidth,
            kIdVector,
            Ck2NetIdScan::None,
            kNameOffset,
            Ck2NetSave::Name,
            Ck2NetAfterInsert::None,
            kFields,
            kFieldCount,
            "",
            Ck2NetStatus::Proved,
            "$name",
            { "", kParentCreateId, "", kParentField },
            Ck2NetFind::NameHash,
            kFindId,
        };
    }

    namespace objective
    {
        inline constexpr Ck2NetId kLoaderId = 0x1ba3u;
        inline constexpr Ck2NetWrapper kWrapper = Ck2NetWrapper::W3;
        inline constexpr std::uint32_t kDirIndex = 0x1du;
        inline constexpr Ck2NetId kCtorId = 0x1b8au;
        inline constexpr Ck2NetId kPrepareId = 0u;
        inline constexpr Ck2NetId kInsertId = 0x1019u;
        inline constexpr Ck2NetId kPushId = 0xa96u;
        inline constexpr Ck2NetId kFinaliseId = 0u;
        inline constexpr std::uint32_t kSize = 0x8a8u;
        inline constexpr std::uint32_t kRegistryRva = 0x176c2b0u;
        inline constexpr std::uint32_t kNameOffset = 0x368u;
        inline constexpr std::uint32_t kIdField = 0x398u;
        inline constexpr std::uint32_t kIdWidth = 0x4u;
        inline constexpr std::uint32_t kIdVector = 0x0u;
        inline constexpr Ck2NetId kParentCreateId = 0u;
        inline constexpr std::uint32_t kParentField = 0x0u;
        inline constexpr Ck2NetId kFindId = 0x101au;

        inline constexpr std::uint32_t kOffsetModifierName = 0x3a0u;
        inline constexpr std::uint32_t kWidthModifierName = 0x20u;
        inline constexpr std::uint32_t kOffsetDiplomacyIcon = 0x3e0u;
        inline constexpr std::uint32_t kWidthDiplomacyIcon = 0x20u;
        inline constexpr std::uint32_t kOffsetType = 0x400u;
        inline constexpr std::uint32_t kWidthType = 0x4u;
        inline constexpr std::uint32_t kOffsetPotentialTraits = 0x408u;
        inline constexpr std::uint32_t kWidthPotentialTraits = 0x18u;
        inline constexpr std::uint32_t kOffsetGoodTraits = 0x420u;
        inline constexpr std::uint32_t kWidthGoodTraits = 0x18u;
        inline constexpr std::uint32_t kOffsetBadTraits = 0x438u;
        inline constexpr std::uint32_t kWidthBadTraits = 0x18u;
        inline constexpr std::uint32_t kOffsetChance = 0x450u;
        inline constexpr std::uint32_t kWidthChance = 0x0u;
        inline constexpr std::uint32_t kOffsetMembership = 0x4e0u;
        inline constexpr std::uint32_t kWidthMembership = 0x0u;
        inline constexpr std::uint32_t kOffsetAbort = 0x570u;
        inline constexpr std::uint32_t kWidthAbort = 0x8u;
        inline constexpr std::uint32_t kOffsetPotential = 0x578u;
        inline constexpr std::uint32_t kWidthPotential = 0x8u;
        inline constexpr std::uint32_t kOffsetTargetPotential = 0x580u;
        inline constexpr std::uint32_t kWidthTargetPotential = 0x8u;
        inline constexpr std::uint32_t kOffsetAllow = 0x588u;
        inline constexpr std::uint32_t kWidthAllow = 0x0u;
        inline constexpr std::uint32_t kOffsetAllowJoin = 0x5e8u;
        inline constexpr std::uint32_t kWidthAllowJoin = 0x0u;
        inline constexpr std::uint32_t kOffsetPlayerAllow = 0x648u;
        inline constexpr std::uint32_t kWidthPlayerAllow = 0x0u;
        inline constexpr std::uint32_t kOffsetSuccess = 0x6a8u;
        inline constexpr std::uint32_t kWidthSuccess = 0x0u;
        inline constexpr std::uint32_t kOffsetSocietyPlot = 0x708u;
        inline constexpr std::uint32_t kWidthSocietyPlot = 0x0u;
        inline constexpr std::uint32_t kOffsetEffect = 0x768u;
        inline constexpr std::uint32_t kWidthEffect = 0x0u;
        inline constexpr std::uint32_t kOffsetAbortEffect = 0x7c8u;
        inline constexpr std::uint32_t kWidthAbortEffect = 0x0u;
        inline constexpr std::uint32_t kOffsetCreationEffect = 0x828u;
        inline constexpr std::uint32_t kWidthCreationEffect = 0x0u;
        inline constexpr std::uint32_t kOffsetIntriguePlot = 0x88cu;
        inline constexpr std::uint32_t kWidthIntriguePlot = 0x1u;
        inline constexpr std::uint32_t kOffsetVassalIntriguePlot = 0x88du;
        inline constexpr std::uint32_t kWidthVassalIntriguePlot = 0x1u;
        inline constexpr std::uint32_t kOffsetMilitaryPlot = 0x88eu;
        inline constexpr std::uint32_t kWidthMilitaryPlot = 0x1u;
        inline constexpr std::uint32_t kOffsetVassalRankPlot = 0x88fu;
        inline constexpr std::uint32_t kWidthVassalRankPlot = 0x1u;
        inline constexpr std::uint32_t kOffsetExpectationOfLiege = 0x890u;
        inline constexpr std::uint32_t kWidthExpectationOfLiege = 0x1u;
        inline constexpr std::uint32_t kOffsetMurderPlot = 0x891u;
        inline constexpr std::uint32_t kWidthMurderPlot = 0x1u;
        inline constexpr std::uint32_t kOffsetExclusive = 0x892u;
        inline constexpr std::uint32_t kWidthExclusive = 0x1u;
        inline constexpr std::uint32_t kOffsetCanCancel = 0x89cu;
        inline constexpr std::uint32_t kWidthCanCancel = 0x1u;
        inline constexpr std::uint32_t kOffsetAiCapitalKingdomFocus = 0x89du;
        inline constexpr std::uint32_t kWidthAiCapitalKingdomFocus = 0x1u;
        inline constexpr std::uint32_t kOffsetRelHeadLoyalist = 0x89eu;
        inline constexpr std::uint32_t kWidthRelHeadLoyalist = 0x1u;
        inline constexpr std::uint32_t kOffsetCancelOnLeaderDeath = 0x89fu;
        inline constexpr std::uint32_t kWidthCancelOnLeaderDeath = 0x1u;
        inline constexpr std::uint32_t kOffsetIsJobAmbition = 0x8a0u;
        inline constexpr std::uint32_t kWidthIsJobAmbition = 0x1u;
        inline constexpr std::uint32_t kOffsetWarningLevel = 0x8a4u;
        inline constexpr std::uint32_t kWidthWarningLevel = 0x4u;
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "modifier_name", "ModifierName", 0x3a0u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x1403690E0#L153-L161; 0x140367250#L131-L134" },
            { "diplomacy_icon", "DiplomacyIcon", 0x3e0u, 0x20u, 0x0u, Ck2NetValueType::String, kMod, Ck2NetStatus::Proved, "engine-string", "", "", "0x1403690E0#L220-L233" },
            { "type", "Type", 0x400u, 0x4u, 0x0u, Ck2NetValueType::Enum, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1403690E0#L112-L116; 0x140369010#L4-L44" },
            { "potential_traits", "PotentialTraits", 0x408u, 0x18u, 0x0u, Ck2NetValueType::TraitList, kMod | kCreateOnly, Ck2NetStatus::Proved, "trait-list", "", "", "0x1403690E0#L302-L330" },
            { "good_traits", "GoodTraits", 0x420u, 0x18u, 0x0u, Ck2NetValueType::TraitList, kMod | kCreateOnly, Ck2NetStatus::Proved, "trait-list", "", "", "0x1403690E0#L271-L299" },
            { "bad_traits", "BadTraits", 0x438u, 0x18u, 0x0u, Ck2NetValueType::TraitList, kMod | kCreateOnly, Ck2NetStatus::Proved, "trait-list", "", "", "0x1403690E0#L236-L262" },
            { "chance", "Chance", 0x450u, 0x0u, 0x0u, Ck2NetValueType::WeightedBlock, kMod, Ck2NetStatus::Proved, "weighted-block", "", "1", "0x1403690E0#L121-L124; 0x140367250#L48-L50" },
            { "membership", "Membership", 0x4e0u, 0x0u, 0x0u, Ck2NetValueType::WeightedBlock, kMod, Ck2NetStatus::Proved, "weighted-block", "", "1", "0x1403690E0#L171-L174; 0x140367250#L51-L53" },
            { "abort", "Abort", 0x570u, 0x8u, 0x0u, Ck2NetValueType::ClauseTriggerPointer, kMod, Ck2NetStatus::Proved, "pointer-trigger", "", "0", "0x1403690E0#L131-L139; L344-L351" },
            { "potential", "Potential", 0x578u, 0x8u, 0x0u, Ck2NetValueType::ClauseTriggerPointer, kMod, Ck2NetStatus::Proved, "pointer-trigger", "", "0", "0x1403690E0#L141-L149; L344-L351" },
            { "target_potential", "TargetPotential", 0x580u, 0x8u, 0x0u, Ck2NetValueType::ClauseTriggerPointer, kMod, Ck2NetStatus::Proved, "pointer-trigger", "", "0", "0x1403690E0#L301-L343; L344-L351" },
            { "allow", "Allow", 0x588u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x1403690E0#L127-L130; 0x140367250#L57-L58" },
            { "allow_join", "AllowJoin", 0x5e8u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x1403690E0#L197-L200; 0x140367250#L59-L60" },
            { "player_allow", "PlayerAllow", 0x648u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x1403690E0#L104-L107; 0x140367250#L61-L62" },
            { "success", "Success", 0x6a8u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x1403690E0#L117-L120; 0x140367250#L63-L64" },
            { "society_plot", "SocietyPlot", 0x708u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x1403690E0#L216-L219; 0x140367250#L65-L66" },
            { "effect", "Effect", 0x768u, 0x0u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x1403690E0#L108-L111; 0x140367250#L67" },
            { "abort_effect", "AbortEffect", 0x7c8u, 0x0u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x1403690E0#L52-L55; 0x140367250#L68" },
            { "creation_effect", "CreationEffect", 0x828u, 0x0u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x1403690E0#L48-L51; 0x140367250#L69" },
            { "intrigue_plot", "IntriguePlot", 0x88cu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1403690E0#L40-L47" },
            { "vassal_intrigue_plot", "VassalIntriguePlot", 0x88du, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1403690E0#L30-L37" },
            { "military_plot", "MilitaryPlot", 0x88eu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1403690E0#L56-L63" },
            { "vassal_rank_plot", "VassalRankPlot", 0x88fu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1403690E0#L82-L89" },
            { "expectation_of_liege", "ExpectationOfLiege", 0x890u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1403690E0#L74-L81" },
            { "murder_plot", "MurderPlot", 0x891u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1403690E0#L66-L73" },
            { "exclusive", "Exclusive", 0x892u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1403690E0#L183-L187" },
            { "can_cancel", "CanCancel", 0x89cu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x1403690E0#L175-L182; 0x140367250#L119" },
            { "ai_capital_kingdom_focus", "AiCapitalKingdomFocus", 0x89du, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1403690E0#L95-L102" },
            { "rel_head_loyalist", "RelHeadLoyalist", 0x89eu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1403690E0#L163-L170" },
            { "cancel_on_leader_death", "CancelOnLeaderDeath", 0x89fu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1403690E0#L189-L196" },
            { "is_job_ambition", "IsJobAmbition", 0x8a0u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1403690E0#L332-L334" },
            { "warning_level", "WarningLevel", 0x8a4u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1403690E0#L201-L212" },
        };
        inline constexpr std::uint32_t kFieldCount = 32u;

        static_assert(sizeof(kFields) / sizeof(kFields[0]) == kFieldCount, "field table length does not match kFieldCount");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");
        static_assert(kIdField + kIdWidth <= kSize, "the ordinal runs past kSize");
        static_assert(IsValidFieldWidth(kWidthModifierName), "modifier_name has an invalid width");
        static_assert(kOffsetModifierName + kWidthModifierName <= kSize, "modifier_name exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthDiplomacyIcon), "diplomacy_icon has an invalid width");
        static_assert(kOffsetDiplomacyIcon + kWidthDiplomacyIcon <= kSize, "diplomacy_icon exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthType), "type has an invalid width");
        static_assert(kOffsetType + kWidthType <= kSize, "type exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthPotentialTraits), "potential_traits has an invalid width");
        static_assert(kOffsetPotentialTraits + kWidthPotentialTraits <= kSize, "potential_traits exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthGoodTraits), "good_traits has an invalid width");
        static_assert(kOffsetGoodTraits + kWidthGoodTraits <= kSize, "good_traits exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthBadTraits), "bad_traits has an invalid width");
        static_assert(kOffsetBadTraits + kWidthBadTraits <= kSize, "bad_traits exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthChance), "chance has an invalid width");
        static_assert(IsValidFieldWidth(kWidthMembership), "membership has an invalid width");
        static_assert(IsValidFieldWidth(kWidthAbort), "abort has an invalid width");
        static_assert(kOffsetAbort + kWidthAbort <= kSize, "abort exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthPotential), "potential has an invalid width");
        static_assert(kOffsetPotential + kWidthPotential <= kSize, "potential exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthTargetPotential), "target_potential has an invalid width");
        static_assert(kOffsetTargetPotential + kWidthTargetPotential <= kSize, "target_potential exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAllow), "allow has an invalid width");
        static_assert(IsValidFieldWidth(kWidthAllowJoin), "allow_join has an invalid width");
        static_assert(IsValidFieldWidth(kWidthPlayerAllow), "player_allow has an invalid width");
        static_assert(IsValidFieldWidth(kWidthSuccess), "success has an invalid width");
        static_assert(IsValidFieldWidth(kWidthSocietyPlot), "society_plot has an invalid width");
        static_assert(IsValidFieldWidth(kWidthEffect), "effect has an invalid width");
        static_assert(IsValidFieldWidth(kWidthAbortEffect), "abort_effect has an invalid width");
        static_assert(IsValidFieldWidth(kWidthCreationEffect), "creation_effect has an invalid width");
        static_assert(IsValidFieldWidth(kWidthIntriguePlot), "intrigue_plot has an invalid width");
        static_assert(kOffsetIntriguePlot + kWidthIntriguePlot <= kSize, "intrigue_plot exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthVassalIntriguePlot), "vassal_intrigue_plot has an invalid width");
        static_assert(kOffsetVassalIntriguePlot + kWidthVassalIntriguePlot <= kSize, "vassal_intrigue_plot exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthMilitaryPlot), "military_plot has an invalid width");
        static_assert(kOffsetMilitaryPlot + kWidthMilitaryPlot <= kSize, "military_plot exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthVassalRankPlot), "vassal_rank_plot has an invalid width");
        static_assert(kOffsetVassalRankPlot + kWidthVassalRankPlot <= kSize, "vassal_rank_plot exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthExpectationOfLiege), "expectation_of_liege has an invalid width");
        static_assert(kOffsetExpectationOfLiege + kWidthExpectationOfLiege <= kSize, "expectation_of_liege exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthMurderPlot), "murder_plot has an invalid width");
        static_assert(kOffsetMurderPlot + kWidthMurderPlot <= kSize, "murder_plot exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthExclusive), "exclusive has an invalid width");
        static_assert(kOffsetExclusive + kWidthExclusive <= kSize, "exclusive exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCanCancel), "can_cancel has an invalid width");
        static_assert(kOffsetCanCancel + kWidthCanCancel <= kSize, "can_cancel exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAiCapitalKingdomFocus), "ai_capital_kingdom_focus has an invalid width");
        static_assert(kOffsetAiCapitalKingdomFocus + kWidthAiCapitalKingdomFocus <= kSize, "ai_capital_kingdom_focus exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthRelHeadLoyalist), "rel_head_loyalist has an invalid width");
        static_assert(kOffsetRelHeadLoyalist + kWidthRelHeadLoyalist <= kSize, "rel_head_loyalist exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCancelOnLeaderDeath), "cancel_on_leader_death has an invalid width");
        static_assert(kOffsetCancelOnLeaderDeath + kWidthCancelOnLeaderDeath <= kSize, "cancel_on_leader_death exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthIsJobAmbition), "is_job_ambition has an invalid width");
        static_assert(kOffsetIsJobAmbition + kWidthIsJobAmbition <= kSize, "is_job_ambition exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthWarningLevel), "warning_level has an invalid width");
        static_assert(kOffsetWarningLevel + kWidthWarningLevel <= kSize, "warning_level exceeds kSize");

        inline constexpr Ck2NetKindDesc kKind = {
            "objective",
            "objectives",
            kLoaderId,
            kWrapper,
            kDirIndex,
            Ck2NetShape::C,
            Ck2NetNest::None,
            kSize,
            kCtorId,
            kPrepareId,
            kFinaliseId,
            Ck2NetScope::None,
            { kRegistryRva, 0x1u, 0x0u, 0x0u, 0x4u, 0x8u, 0x10u, 0x18u, 0x20u },
            { Ck2NetInsert::HashVector, kInsertId, kPushId },
            Ck2NetIdRule::NextOrdinal,
            kIdField,
            kIdWidth,
            kIdVector,
            Ck2NetIdScan::Vector,
            kNameOffset,
            Ck2NetSave::Ordinal,
            Ck2NetAfterInsert::ParseVtable3,
            kFields,
            kFieldCount,
            "",
            Ck2NetStatus::Proved,
            "$name",
            { "", kParentCreateId, "", kParentField },
            Ck2NetFind::NameHash,
            kFindId,
        };
    }

    namespace offmap_policy
    {
        inline constexpr Ck2NetId kLoaderId = 0x1cfcu;
        inline constexpr Ck2NetWrapper kWrapper = Ck2NetWrapper::W3;
        inline constexpr std::uint32_t kDirIndex = 0x41u;
        inline constexpr Ck2NetId kCtorId = 0x3ba0u;
        inline constexpr Ck2NetId kPrepareId = 0u;
        inline constexpr Ck2NetId kInsertId = 0x1019u;
        inline constexpr Ck2NetId kPushId = 0xa96u;
        inline constexpr Ck2NetId kFinaliseId = 0u;
        inline constexpr std::uint32_t kSize = 0x440u;
        inline constexpr std::uint32_t kRegistryRva = 0x185a8c0u;
        inline constexpr std::uint32_t kNameOffset = 0x368u;
        inline constexpr std::uint32_t kIdField = 0x0u;
        inline constexpr std::uint32_t kIdWidth = 0x4u;
        inline constexpr std::uint32_t kIdVector = 0x0u;
        inline constexpr Ck2NetId kParentCreateId = 0u;
        inline constexpr std::uint32_t kParentField = 0x0u;
        inline constexpr Ck2NetId kFindId = 0x101au;

        inline constexpr std::uint32_t kOffsetIsVisible = 0x3b8u;
        inline constexpr std::uint32_t kWidthIsVisible = 0x0u;
        inline constexpr std::uint32_t kOffsetStaticModifierCap = 0x418u;
        inline constexpr std::uint32_t kWidthStaticModifierCap = 0x4u;
        inline constexpr std::uint32_t kOffsetFlags = 0x420u;
        inline constexpr std::uint32_t kWidthFlags = 0x18u;
        inline constexpr std::uint32_t kOffsetFrame = 0x438u;
        inline constexpr std::uint32_t kWidthFrame = 0x4u;
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "is_visible", "IsVisible", 0x3b8u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x1408700E0#L31-L32; 0x140870C40#L14-L18" },
            { "static_modifier_cap", "StaticModifierCap", 0x418u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "-1", "0x1408700E0#L33; 0x140870C40#L20-L23" },
            { "flags", "Flags", 0x420u, 0x18u, 0x0u, Ck2NetValueType::TokenList, kMod, Ck2NetStatus::Proved, "int-token-list", "", "", "0x140897EC0#L49-L252; 0x14038DE10#L213-L215" },
            { "frame", "Frame", 0x438u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x140897EC0#L42-L46; 0x14038DE10#L216" },
        };
        inline constexpr std::uint32_t kFieldCount = 4u;

        static_assert(sizeof(kFields) / sizeof(kFields[0]) == kFieldCount, "field table length does not match kFieldCount");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");
        static_assert(IsValidFieldWidth(kWidthIsVisible), "is_visible has an invalid width");
        static_assert(IsValidFieldWidth(kWidthStaticModifierCap), "static_modifier_cap has an invalid width");
        static_assert(kOffsetStaticModifierCap + kWidthStaticModifierCap <= kSize, "static_modifier_cap exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthFlags), "flags has an invalid width");
        static_assert(kOffsetFlags + kWidthFlags <= kSize, "flags exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthFrame), "frame has an invalid width");
        static_assert(kOffsetFrame + kWidthFrame <= kSize, "frame exceeds kSize");

        inline constexpr Ck2NetKindDesc kKind = {
            "offmap_policy",
            "offmap_policies",
            kLoaderId,
            kWrapper,
            kDirIndex,
            Ck2NetShape::A1,
            Ck2NetNest::None,
            kSize,
            kCtorId,
            kPrepareId,
            kFinaliseId,
            Ck2NetScope::None,
            { kRegistryRva, 0x1u, 0x0u, 0x18u, 0x1cu, 0x20u, 0x0u, 0x8u, 0x10u },
            { Ck2NetInsert::HashVector, kInsertId, kPushId },
            Ck2NetIdRule::None,
            kIdField,
            kIdWidth,
            kIdVector,
            Ck2NetIdScan::None,
            kNameOffset,
            Ck2NetSave::Name,
            Ck2NetAfterInsert::ParseVtable3,
            kFields,
            kFieldCount,
            "",
            Ck2NetStatus::Proved,
            "$name",
            { "", kParentCreateId, "", kParentField },
            Ck2NetFind::NameHash,
            kFindId,
        };
    }

    namespace offmap_power
    {
        inline constexpr Ck2NetId kLoaderId = 0x3cc9u;
        inline constexpr Ck2NetWrapper kWrapper = Ck2NetWrapper::W3;
        inline constexpr std::uint32_t kDirIndex = 0x40u;
        inline constexpr Ck2NetId kCtorId = 0x3cc2u;
        inline constexpr Ck2NetId kPrepareId = 0u;
        inline constexpr Ck2NetId kInsertId = 0x0u;
        inline constexpr Ck2NetId kPushId = 0xa96u;
        inline constexpr Ck2NetId kFinaliseId = 0u;
        inline constexpr std::uint32_t kSize = 0x508u;
        inline constexpr std::uint32_t kRegistryRva = 0x1667380u;
        inline constexpr std::uint32_t kNameOffset = 0x20u;
        inline constexpr std::uint32_t kIdField = 0x0u;
        inline constexpr std::uint32_t kIdWidth = 0x4u;
        inline constexpr std::uint32_t kIdVector = 0x0u;
        inline constexpr Ck2NetId kParentCreateId = 0u;
        inline constexpr std::uint32_t kParentField = 0x0u;
        inline constexpr Ck2NetId kFindId = 0x3ccbu;

        inline constexpr std::uint32_t kOffsetDisplayName = 0x28u;
        inline constexpr std::uint32_t kWidthDisplayName = 0x20u;
        inline constexpr std::uint32_t kOffsetCurrencyName = 0x48u;
        inline constexpr std::uint32_t kWidthCurrencyName = 0x20u;
        inline constexpr std::uint32_t kOffsetHolderTitle = 0x68u;
        inline constexpr std::uint32_t kWidthHolderTitle = 0x20u;
        inline constexpr std::uint32_t kOffsetGovernorTitle = 0x88u;
        inline constexpr std::uint32_t kWidthGovernorTitle = 0x20u;
        inline constexpr std::uint32_t kOffsetWindowName = 0xa8u;
        inline constexpr std::uint32_t kWidthWindowName = 0x20u;
        inline constexpr std::uint32_t kOffsetButtonName = 0xc8u;
        inline constexpr std::uint32_t kWidthButtonName = 0x20u;
        inline constexpr std::uint32_t kOffsetGovernment = 0xe8u;
        inline constexpr std::uint32_t kWidthGovernment = 0x20u;
        inline constexpr std::uint32_t kOffsetSound = 0x108u;
        inline constexpr std::uint32_t kWidthSound = 0x20u;
        inline constexpr std::uint32_t kOffsetHolderSuccession = 0x128u;
        inline constexpr std::uint32_t kWidthHolderSuccession = 0x0u;
        inline constexpr std::uint32_t kOffsetPolicies = 0x2b8u;
        inline constexpr std::uint32_t kWidthPolicies = 0x18u;
        inline constexpr std::uint32_t kOffsetStatuses = 0x2d0u;
        inline constexpr std::uint32_t kWidthStatuses = 0x18u;
        inline constexpr std::uint32_t kOffsetDiplomaticRange = 0x2e8u;
        inline constexpr std::uint32_t kWidthDiplomaticRange = 0x0u;
        inline constexpr std::uint32_t kOffsetTributeDecisionsTrigger = 0x348u;
        inline constexpr std::uint32_t kWidthTributeDecisionsTrigger = 0x0u;
        inline constexpr std::uint32_t kOffsetBoonDecisionsTrigger = 0x3a8u;
        inline constexpr std::uint32_t kWidthBoonDecisionsTrigger = 0x0u;
        inline constexpr std::uint32_t kOffsetDisplayTrigger = 0x408u;
        inline constexpr std::uint32_t kWidthDisplayTrigger = 0x0u;
        inline constexpr std::uint32_t kOffsetTempleNames = 0x468u;
        inline constexpr std::uint32_t kWidthTempleNames = 0x0u;
        inline constexpr std::uint32_t kOffsetCoaReligion = 0x480u;
        inline constexpr std::uint32_t kWidthCoaReligion = 0x8u;
        inline constexpr std::uint32_t kOffsetIconTriggers = 0x490u;
        inline constexpr std::uint32_t kWidthIconTriggers = 0x0u;
        inline constexpr std::uint32_t kOffsetBeginningOfHistory = 0x4a8u;
        inline constexpr std::uint32_t kWidthBeginningOfHistory = 0x8u;
        inline constexpr std::uint32_t kOffsetButtons = 0x4b0u;
        inline constexpr std::uint32_t kWidthButtons = 0x0u;
        inline constexpr std::uint32_t kOffsetMonthlyCurrencyGain = 0x4e0u;
        inline constexpr std::uint32_t kWidthMonthlyCurrencyGain = 0x0u;
        inline constexpr std::uint32_t kOffsetCurrencyGain = 0x4f8u;
        inline constexpr std::uint32_t kWidthCurrencyGain = 0x4u;
        inline constexpr std::uint32_t kOffsetNonAggressionModifier = 0x4fcu;
        inline constexpr std::uint32_t kWidthNonAggressionModifier = 0x4u;
        inline constexpr std::uint32_t kOffsetTier = 0x500u;
        inline constexpr std::uint32_t kWidthTier = 0x4u;
        inline constexpr std::uint32_t kOffsetCurrencyBelowZero = 0x504u;
        inline constexpr std::uint32_t kWidthCurrencyBelowZero = 0x1u;
        inline constexpr std::uint32_t kOffsetCurrencyResetOnDynastyChange = 0x505u;
        inline constexpr std::uint32_t kWidthCurrencyResetOnDynastyChange = 0x1u;
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "name", "DisplayName", 0x28u, 0x20u, 0x0u, Ck2NetValueType::String, kMod, Ck2NetStatus::Proved, "engine-string", "", "", "0x1408A0D20#L48-L60; 0x1408A06C0#L18-L24" },
            { "currency_name", "CurrencyName", 0x48u, 0x20u, 0x0u, Ck2NetValueType::String, kMod, Ck2NetStatus::Proved, "engine-string", "", "", "0x1408A0D20#L34-L46; 0x1408A06C0#L25-L31" },
            { "holder_title", "HolderTitle", 0x68u, 0x20u, 0x0u, Ck2NetValueType::String, kMod, Ck2NetStatus::Proved, "engine-string", "", "", "0x1408A0D20#L161-L172; 0x1408A06C0#L32-L38" },
            { "governor_title", "GovernorTitle", 0x88u, 0x20u, 0x0u, Ck2NetValueType::String, kMod, Ck2NetStatus::Proved, "engine-string", "", "", "0x1408A0D20#L174-L185; 0x1408A06C0#L39-L45" },
            { "window_name", "WindowName", 0xa8u, 0x20u, 0x0u, Ck2NetValueType::String, kMod, Ck2NetStatus::Proved, "engine-string", "", "", "0x1408A0D20#L344-L355; 0x1408A06C0#L46-L52" },
            { "button_name", "ButtonName", 0xc8u, 0x20u, 0x0u, Ck2NetValueType::String, kMod, Ck2NetStatus::Proved, "engine-string", "", "", "0x1408A0D20#L360-L372; 0x1408A06C0#L53-L59" },
            { "government", "Government", 0xe8u, 0x20u, 0x0u, Ck2NetValueType::String, kMod, Ck2NetStatus::Proved, "engine-string", "", "", "0x1408A0D20#L62-L74; 0x1408A06C0#L60-L66" },
            { "sound", "Sound", 0x108u, 0x20u, 0x0u, Ck2NetValueType::String, kMod, Ck2NetStatus::Proved, "engine-string", "", "", "0x1408A0D20#L76-L88; 0x1408A06C0#L67-L73" },
            { "holder_succession", "HolderSuccession", 0x128u, 0x0u, 0x0u, Ck2NetValueType::SubObject, kMod | kCreateOnly, Ck2NetStatus::Proved, "sub-object", "", "", "0x1408A0D20#L187-L189; 0x1408A06C0#L74" },
            { "policies", "Policies", 0x2b8u, 0x18u, 0x0u, Ck2NetValueType::TokenList, kMod | kCreateOnly, Ck2NetStatus::Proved, "int-token-list", "", "", "0x1408A0D20#L194-L240; 0x1408A06C0#L75-L79" },
            { "statuses", "Statuses", 0x2d0u, 0x18u, 0x0u, Ck2NetValueType::TokenList, kMod | kCreateOnly, Ck2NetStatus::Proved, "int-token-list", "", "", "0x1408A0D20#L241-L292; 0x1408A06C0#L75-L79" },
            { "diplomatic_range", "DiplomaticRange", 0x2e8u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x1408A0D20#L293-L295; 0x1408A06C0#L81-L82" },
            { "tribute_decisions_trigger", "TributeDecisionsTrigger", 0x348u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x1408A0D20#L318-L320; 0x1408A06C0#L83-L84" },
            { "boon_decisions_trigger", "BoonDecisionsTrigger", 0x3a8u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x1408A0D20#L321-L323; 0x1408A06C0#L85-L86" },
            { "display_trigger", "DisplayTrigger", 0x408u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x1408A0D20#L373-L375; 0x1408A06C0#L87-L88" },
            { "temple_names", "TempleNames", 0x468u, 0x0u, 0x0u, Ck2NetValueType::ObjectList, kMod | kCreateOnly, Ck2NetStatus::Proved, "object-list", "", "", "0x1408A0D20#L296-L298; 0x1408A2900#L135-L142" },
            { "coa_religion", "CoaReligion", 0x480u, 0x8u, 0x0u, Ck2NetValueType::PointerRef, kMod | kCreateOnly, Ck2NetStatus::Proved, "pointer-ref", "", "", "0x1408A0D20#L376-L396; 0x1408A06C0#L92" },
            { "icon_triggers", "IconTriggers", 0x490u, 0x0u, 0x0u, Ck2NetValueType::ObjectList, kMod | kCreateOnly, Ck2NetStatus::Proved, "object-list", "", "", "0x1408A0D20#L397-L471; 0x14089E500#L12-L45" },
            { "beginning_of_history", "BeginningOfHistory", 0x4a8u, 0x8u, 0x0u, Ck2NetValueType::Date, kMod, Ck2NetStatus::Proved, "date-string", "", "0x29C77F8", "0x1408A0D20#L472-L476; 0x1408A06C0#L97" },
            { "buttons", "Buttons", 0x4b0u, 0x0u, 0x0u, Ck2NetValueType::ObjectList, kMod | kCreateOnly, Ck2NetStatus::Proved, "object-list", "", "", "0x1408A0D20#L477-L541; 0x14089E430#L9-L16" },
            { "monthly_currency_gain", "MonthlyCurrencyGain", 0x4e0u, 0x0u, 0x0u, Ck2NetValueType::ObjectList, kMod | kCreateOnly, Ck2NetStatus::Proved, "object-list", "", "", "0x1408A0D20#L95-L157; 0x1408A25D0#L5-L14" },
            { "currency_gain", "CurrencyGain", 0x4f8u, 0x4u, 0x0u, Ck2NetValueType::TokenId, kMod, Ck2NetStatus::Proved, "token-id-string", "", "0x18E", "0x1408A0D20#L299-L317; 0x1408A06C0#L107" },
            { "non_aggression_modifier", "NonAggressionModifier", 0x4fcu, 0x4u, 0x0u, Ck2NetValueType::TokenId, kMod, Ck2NetStatus::Proved, "token-id-string", "", "0x18E", "0x1408A0D20#L327-L343; 0x1408A06C0#L108" },
            { "tier", "Tier", 0x500u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "5", "0x1408A0D20#L90-L93; 0x1408A06C0#L109" },
            { "currency_below_zero", "CurrencyBelowZero", 0x504u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1408A0D20#L324-L325; 0x1408A06C0#L110" },
            { "currency_reset_on_dynasty_change", "CurrencyResetOnDynastyChange", 0x505u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1408A0D20#L357-L358; 0x1408A06C0#L110" },
        };
        inline constexpr std::uint32_t kFieldCount = 26u;

        static_assert(sizeof(kFields) / sizeof(kFields[0]) == kFieldCount, "field table length does not match kFieldCount");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");
        static_assert(IsValidFieldWidth(kWidthDisplayName), "name has an invalid width");
        static_assert(kOffsetDisplayName + kWidthDisplayName <= kSize, "name exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCurrencyName), "currency_name has an invalid width");
        static_assert(kOffsetCurrencyName + kWidthCurrencyName <= kSize, "currency_name exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthHolderTitle), "holder_title has an invalid width");
        static_assert(kOffsetHolderTitle + kWidthHolderTitle <= kSize, "holder_title exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthGovernorTitle), "governor_title has an invalid width");
        static_assert(kOffsetGovernorTitle + kWidthGovernorTitle <= kSize, "governor_title exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthWindowName), "window_name has an invalid width");
        static_assert(kOffsetWindowName + kWidthWindowName <= kSize, "window_name exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthButtonName), "button_name has an invalid width");
        static_assert(kOffsetButtonName + kWidthButtonName <= kSize, "button_name exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthGovernment), "government has an invalid width");
        static_assert(kOffsetGovernment + kWidthGovernment <= kSize, "government exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthSound), "sound has an invalid width");
        static_assert(kOffsetSound + kWidthSound <= kSize, "sound exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthHolderSuccession), "holder_succession has an invalid width");
        static_assert(IsValidFieldWidth(kWidthPolicies), "policies has an invalid width");
        static_assert(kOffsetPolicies + kWidthPolicies <= kSize, "policies exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthStatuses), "statuses has an invalid width");
        static_assert(kOffsetStatuses + kWidthStatuses <= kSize, "statuses exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthDiplomaticRange), "diplomatic_range has an invalid width");
        static_assert(IsValidFieldWidth(kWidthTributeDecisionsTrigger), "tribute_decisions_trigger has an invalid width");
        static_assert(IsValidFieldWidth(kWidthBoonDecisionsTrigger), "boon_decisions_trigger has an invalid width");
        static_assert(IsValidFieldWidth(kWidthDisplayTrigger), "display_trigger has an invalid width");
        static_assert(IsValidFieldWidth(kWidthTempleNames), "temple_names has an invalid width");
        static_assert(IsValidFieldWidth(kWidthCoaReligion), "coa_religion has an invalid width");
        static_assert(kOffsetCoaReligion + kWidthCoaReligion <= kSize, "coa_religion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthIconTriggers), "icon_triggers has an invalid width");
        static_assert(IsValidFieldWidth(kWidthBeginningOfHistory), "beginning_of_history has an invalid width");
        static_assert(kOffsetBeginningOfHistory + kWidthBeginningOfHistory <= kSize, "beginning_of_history exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthButtons), "buttons has an invalid width");
        static_assert(IsValidFieldWidth(kWidthMonthlyCurrencyGain), "monthly_currency_gain has an invalid width");
        static_assert(IsValidFieldWidth(kWidthCurrencyGain), "currency_gain has an invalid width");
        static_assert(kOffsetCurrencyGain + kWidthCurrencyGain <= kSize, "currency_gain exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthNonAggressionModifier), "non_aggression_modifier has an invalid width");
        static_assert(kOffsetNonAggressionModifier + kWidthNonAggressionModifier <= kSize, "non_aggression_modifier exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthTier), "tier has an invalid width");
        static_assert(kOffsetTier + kWidthTier <= kSize, "tier exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCurrencyBelowZero), "currency_below_zero has an invalid width");
        static_assert(kOffsetCurrencyBelowZero + kWidthCurrencyBelowZero <= kSize, "currency_below_zero exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCurrencyResetOnDynastyChange), "currency_reset_on_dynasty_change has an invalid width");
        static_assert(kOffsetCurrencyResetOnDynastyChange + kWidthCurrencyResetOnDynastyChange <= kSize, "currency_reset_on_dynasty_change exceeds kSize");

        inline constexpr Ck2NetKindDesc kKind = {
            "offmap_power",
            "offmap_powers",
            kLoaderId,
            kWrapper,
            kDirIndex,
            Ck2NetShape::A2,
            Ck2NetNest::None,
            kSize,
            kCtorId,
            kPrepareId,
            kFinaliseId,
            Ck2NetScope::None,
            { kRegistryRva, 0x1u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x8u, 0x10u },
            { Ck2NetInsert::Vector, kInsertId, kPushId },
            Ck2NetIdRule::None,
            kIdField,
            kIdWidth,
            kIdVector,
            Ck2NetIdScan::None,
            kNameOffset,
            Ck2NetSave::Name,
            Ck2NetAfterInsert::ParseVtable3,
            kFields,
            kFieldCount,
            "",
            Ck2NetStatus::Proved,
            "$id",
            { "", kParentCreateId, "", kParentField },
            Ck2NetFind::TokenScan,
            kFindId,
        };
    }

    namespace offmap_status
    {
        inline constexpr Ck2NetId kLoaderId = 0x1cffu;
        inline constexpr Ck2NetWrapper kWrapper = Ck2NetWrapper::W3;
        inline constexpr std::uint32_t kDirIndex = 0x42u;
        inline constexpr Ck2NetId kCtorId = 0x3ba0u;
        inline constexpr Ck2NetId kPrepareId = 0u;
        inline constexpr Ck2NetId kInsertId = 0x1019u;
        inline constexpr Ck2NetId kPushId = 0xa96u;
        inline constexpr Ck2NetId kFinaliseId = 0u;
        inline constexpr std::uint32_t kSize = 0x440u;
        inline constexpr std::uint32_t kRegistryRva = 0x185a8c8u;
        inline constexpr std::uint32_t kNameOffset = 0x368u;
        inline constexpr std::uint32_t kIdField = 0x0u;
        inline constexpr std::uint32_t kIdWidth = 0x4u;
        inline constexpr std::uint32_t kIdVector = 0x0u;
        inline constexpr Ck2NetId kParentCreateId = 0u;
        inline constexpr std::uint32_t kParentField = 0x0u;
        inline constexpr Ck2NetId kFindId = 0x101au;

        inline constexpr std::uint32_t kOffsetIsVisible = 0x3b8u;
        inline constexpr std::uint32_t kWidthIsVisible = 0x0u;
        inline constexpr std::uint32_t kOffsetStaticModifierCap = 0x418u;
        inline constexpr std::uint32_t kWidthStaticModifierCap = 0x4u;
        inline constexpr std::uint32_t kOffsetFlags = 0x420u;
        inline constexpr std::uint32_t kWidthFlags = 0x18u;
        inline constexpr std::uint32_t kOffsetFrame = 0x438u;
        inline constexpr std::uint32_t kWidthFrame = 0x4u;
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "is_visible", "IsVisible", 0x3b8u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x1408700E0#L31-L32; 0x140870C40#L14-L18" },
            { "static_modifier_cap", "StaticModifierCap", 0x418u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "-1", "0x1408700E0#L33; 0x140870C40#L20-L23" },
            { "flags", "Flags", 0x420u, 0x18u, 0x0u, Ck2NetValueType::TokenList, kMod, Ck2NetStatus::Proved, "int-token-list", "", "", "0x140897EC0#L49-L252; 0x14038DE10#L213-L215" },
            { "frame", "Frame", 0x438u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x140897EC0#L42-L46; 0x14038DE10#L216" },
        };
        inline constexpr std::uint32_t kFieldCount = 4u;

        static_assert(sizeof(kFields) / sizeof(kFields[0]) == kFieldCount, "field table length does not match kFieldCount");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");
        static_assert(IsValidFieldWidth(kWidthIsVisible), "is_visible has an invalid width");
        static_assert(IsValidFieldWidth(kWidthStaticModifierCap), "static_modifier_cap has an invalid width");
        static_assert(kOffsetStaticModifierCap + kWidthStaticModifierCap <= kSize, "static_modifier_cap exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthFlags), "flags has an invalid width");
        static_assert(kOffsetFlags + kWidthFlags <= kSize, "flags exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthFrame), "frame has an invalid width");
        static_assert(kOffsetFrame + kWidthFrame <= kSize, "frame exceeds kSize");

        inline constexpr Ck2NetKindDesc kKind = {
            "offmap_status",
            "offmap_statuses",
            kLoaderId,
            kWrapper,
            kDirIndex,
            Ck2NetShape::A1,
            Ck2NetNest::None,
            kSize,
            kCtorId,
            kPrepareId,
            kFinaliseId,
            Ck2NetScope::None,
            { kRegistryRva, 0x1u, 0x0u, 0x18u, 0x1cu, 0x20u, 0x0u, 0x8u, 0x10u },
            { Ck2NetInsert::HashVector, kInsertId, kPushId },
            Ck2NetIdRule::None,
            kIdField,
            kIdWidth,
            kIdVector,
            Ck2NetIdScan::None,
            kNameOffset,
            Ck2NetSave::Name,
            Ck2NetAfterInsert::ParseVtable3,
            kFields,
            kFieldCount,
            "",
            Ck2NetStatus::Proved,
            "$name",
            { "", kParentCreateId, "", kParentField },
            Ck2NetFind::NameHash,
            kFindId,
        };
    }

    namespace opinion_modifier
    {
        inline constexpr Ck2NetId kLoaderId = 0x3d30u;
        inline constexpr Ck2NetWrapper kWrapper = Ck2NetWrapper::W4;
        inline constexpr std::uint32_t kDirIndex = 0x12u;
        inline constexpr Ck2NetId kCtorId = 0x3d21u;
        inline constexpr Ck2NetId kPrepareId = 0u;
        inline constexpr Ck2NetId kInsertId = 0x1115u;
        inline constexpr Ck2NetId kPushId = 0xa96u;
        inline constexpr Ck2NetId kFinaliseId = 0u;
        inline constexpr std::uint32_t kSize = 0x70u;
        inline constexpr std::uint32_t kRegistryRva = 0x1667390u;
        inline constexpr std::uint32_t kNameOffset = 0x10u;
        inline constexpr std::uint32_t kIdField = 0x50u;
        inline constexpr std::uint32_t kIdWidth = 0x4u;
        inline constexpr std::uint32_t kIdVector = 0x0u;
        inline constexpr Ck2NetId kParentCreateId = 0u;
        inline constexpr std::uint32_t kParentField = 0x0u;
        inline constexpr Ck2NetId kFindId = 0x1116u;

        inline constexpr std::uint32_t kOffsetOpinion = 0x54u;
        inline constexpr std::uint32_t kWidthOpinion = 0x4u;
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "opinion", "Opinion", 0x54u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x1408B1130#L31-L33 (key 11102 = 0x2b5e opinion, and 0x2c17 authority shares the arm: FUN_1401561c0 parses the integer into param_1+0x54; ctor default 0 at 0x1408B0CB0#L54) and read as the definition's contribution at 0x1404124C0#L1246-L1247" },
        };
        inline constexpr std::uint32_t kFieldCount = 1u;

        static_assert(sizeof(kFields) / sizeof(kFields[0]) == kFieldCount, "field table length does not match kFieldCount");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");
        static_assert(kIdField + kIdWidth <= kSize, "the ordinal runs past kSize");
        static_assert(IsValidFieldWidth(kWidthOpinion), "opinion has an invalid width");
        static_assert(kOffsetOpinion + kWidthOpinion <= kSize, "opinion exceeds kSize");

        inline constexpr Ck2NetKindDesc kKind = {
            "opinion_modifier",
            "opinion_modifiers",
            kLoaderId,
            kWrapper,
            kDirIndex,
            Ck2NetShape::A1,
            Ck2NetNest::None,
            kSize,
            kCtorId,
            kPrepareId,
            kFinaliseId,
            Ck2NetScope::None,
            { kRegistryRva, 0x1u, 0x240u, 0x0u, 0x4u, 0x8u, 0x10u, 0x18u, 0x20u },
            { Ck2NetInsert::HashVector, kInsertId, kPushId },
            Ck2NetIdRule::NextOrdinal,
            kIdField,
            kIdWidth,
            kIdVector,
            Ck2NetIdScan::Vector,
            kNameOffset,
            Ck2NetSave::Name,
            Ck2NetAfterInsert::None,
            kFields,
            kFieldCount,
            "",
            Ck2NetStatus::Proved,
            "$name,$ordinal",
            { "", kParentCreateId, "", kParentField },
            Ck2NetFind::NameHash,
            kFindId,
        };
    }

    namespace religion
    {
        inline constexpr Ck2NetId kLoaderId = 0x417cu;
        inline constexpr Ck2NetWrapper kWrapper = Ck2NetWrapper::W3;
        inline constexpr std::uint32_t kDirIndex = 0x1bu;
        inline constexpr Ck2NetId kCtorId = 0x418eu;
        inline constexpr Ck2NetId kPrepareId = 0u;
        inline constexpr Ck2NetId kInsertId = 0x4178u;
        inline constexpr Ck2NetId kPushId = 0xb54u;
        inline constexpr Ck2NetId kFinaliseId = 0x41b3u;
        inline constexpr std::uint32_t kSize = 0x1a50u;
        inline constexpr std::uint32_t kRegistryRva = 0x17742a8u;
        inline constexpr std::uint32_t kNameOffset = 0x1e8u;
        inline constexpr std::uint32_t kIdField = 0x100u;
        inline constexpr std::uint32_t kIdWidth = 0x4u;
        inline constexpr std::uint32_t kIdVector = 0x0u;
        inline constexpr Ck2NetId kParentCreateId = 0x4184u;
        inline constexpr std::uint32_t kParentField = 0x2f8u;
        inline constexpr Ck2NetId kFindId = 0x41e2u;

        inline constexpr std::uint32_t kOffsetGroup = 0x0u;
        inline constexpr std::uint32_t kWidthGroup = 0x0u;
        inline constexpr std::uint32_t kOffsetIntermarry = 0xb8u;
        inline constexpr std::uint32_t kWidthIntermarry = 0x18u;
        inline constexpr std::uint32_t kOffsetIcon = 0x104u;
        inline constexpr std::uint32_t kWidthIcon = 0x4u;
        inline constexpr std::uint32_t kOffsetHeresyIcon = 0x108u;
        inline constexpr std::uint32_t kWidthHeresyIcon = 0x4u;
        inline constexpr std::uint32_t kOffsetParent = 0x140u;
        inline constexpr std::uint32_t kWidthParent = 0x20u;
        inline constexpr std::uint32_t kOffsetOriginalParent = 0x160u;
        inline constexpr std::uint32_t kWidthOriginalParent = 0x20u;
        inline constexpr std::uint32_t kOffsetReformed = 0x180u;
        inline constexpr std::uint32_t kWidthReformed = 0x20u;
        inline constexpr std::uint32_t kOffsetOriginalReformed = 0x1a0u;
        inline constexpr std::uint32_t kWidthOriginalReformed = 0x20u;
        inline constexpr std::uint32_t kOffsetSecondaryEventPictures = 0x1c0u;
        inline constexpr std::uint32_t kWidthSecondaryEventPictures = 0x20u;
        inline constexpr std::uint32_t kOffsetReligiousBranch = 0x208u;
        inline constexpr std::uint32_t kWidthReligiousBranch = 0x20u;
        inline constexpr std::uint32_t kOffsetFullName = 0x268u;
        inline constexpr std::uint32_t kWidthFullName = 0x20u;
        inline constexpr std::uint32_t kOffsetDesc = 0x2a8u;
        inline constexpr std::uint32_t kWidthDesc = 0x20u;
        inline constexpr std::uint32_t kOffsetPietyName = 0x2c8u;
        inline constexpr std::uint32_t kWidthPietyName = 0x20u;
        inline constexpr std::uint32_t kOffsetSecretCult = 0x2ecu;
        inline constexpr std::uint32_t kWidthSecretCult = 0x4u;
        inline constexpr std::uint32_t kOffsetDynamicCultTemplate = 0x2f0u;
        inline constexpr std::uint32_t kWidthDynamicCultTemplate = 0x4u;
        inline constexpr std::uint32_t kOffsetDate = 0x328u;
        inline constexpr std::uint32_t kWidthDate = 0x4u;
        inline constexpr std::uint32_t kOffsetLastCrusade = 0x32cu;
        inline constexpr std::uint32_t kWidthLastCrusade = 0x4u;
        inline constexpr std::uint32_t kOffsetEnable = 0x330u;
        inline constexpr std::uint32_t kWidthEnable = 0x1u;
        inline constexpr std::uint32_t kOffsetAggression = 0xb78u;
        inline constexpr std::uint32_t kWidthAggression = 0x4u;
        inline constexpr std::uint32_t kOffsetInvestiture = 0xb90u;
        inline constexpr std::uint32_t kWidthInvestiture = 0x1u;
        inline constexpr std::uint32_t kOffsetCanExcommunicate = 0xb91u;
        inline constexpr std::uint32_t kWidthCanExcommunicate = 0x1u;
        inline constexpr std::uint32_t kOffsetCanGrantDivorce = 0xb92u;
        inline constexpr std::uint32_t kWidthCanGrantDivorce = 0x1u;
        inline constexpr std::uint32_t kOffsetCanGrantClaim = 0xb93u;
        inline constexpr std::uint32_t kWidthCanGrantClaim = 0x1u;
        inline constexpr std::uint32_t kOffsetCanCallCrusade = 0xb94u;
        inline constexpr std::uint32_t kWidthCanCallCrusade = 0x1u;
        inline constexpr std::uint32_t kOffsetCanRetireToMonastery = 0xb95u;
        inline constexpr std::uint32_t kWidthCanRetireToMonastery = 0x1u;
        inline constexpr std::uint32_t kOffsetCanDemandReligiousConversion = 0xb96u;
        inline constexpr std::uint32_t kWidthCanDemandReligiousConversion = 0x1u;
        inline constexpr std::uint32_t kOffsetPriestsCanMarry = 0xb97u;
        inline constexpr std::uint32_t kWidthPriestsCanMarry = 0x1u;
        inline constexpr std::uint32_t kOffsetPriestsCanInherit = 0xb98u;
        inline constexpr std::uint32_t kWidthPriestsCanInherit = 0x1u;
        inline constexpr std::uint32_t kOffsetFemaleTempleHolders = 0xb99u;
        inline constexpr std::uint32_t kWidthFemaleTempleHolders = 0x1u;
        inline constexpr std::uint32_t kOffsetMaleTempleHolders = 0xb9au;
        inline constexpr std::uint32_t kWidthMaleTempleHolders = 0x1u;
        inline constexpr std::uint32_t kOffsetAutocephaly = 0xb9bu;
        inline constexpr std::uint32_t kWidthAutocephaly = 0x1u;
        inline constexpr std::uint32_t kOffsetPentarchy = 0xb9cu;
        inline constexpr std::uint32_t kWidthPentarchy = 0x1u;
        inline constexpr std::uint32_t kOffsetAllowVikingInvasion = 0xb9du;
        inline constexpr std::uint32_t kWidthAllowVikingInvasion = 0x1u;
        inline constexpr std::uint32_t kOffsetAllowVikingInvasionOverride = 0xb9eu;
        inline constexpr std::uint32_t kWidthAllowVikingInvasionOverride = 0x1u;
        inline constexpr std::uint32_t kOffsetAllowLooting = 0xb9fu;
        inline constexpr std::uint32_t kWidthAllowLooting = 0x1u;
        inline constexpr std::uint32_t kOffsetAllowRivermovement = 0xba0u;
        inline constexpr std::uint32_t kWidthAllowRivermovement = 0x1u;
        inline constexpr std::uint32_t kOffsetReformerHeadOfReligion = 0xba1u;
        inline constexpr std::uint32_t kWidthReformerHeadOfReligion = 0x1u;
        inline constexpr std::uint32_t kOffsetNoHeadOfReligion = 0xba2u;
        inline constexpr std::uint32_t kWidthNoHeadOfReligion = 0x1u;
        inline constexpr std::uint32_t kOffsetPeacePrestigeLoss = 0xba3u;
        inline constexpr std::uint32_t kWidthPeacePrestigeLoss = 0x1u;
        inline constexpr std::uint32_t kOffsetRaisedVassalOpinionLoss = 0xba4u;
        inline constexpr std::uint32_t kWidthRaisedVassalOpinionLoss = 0x1u;
        inline constexpr std::uint32_t kOffsetPscMarriage = 0xba5u;
        inline constexpr std::uint32_t kWidthPscMarriage = 0x1u;
        inline constexpr std::uint32_t kOffsetPcMarriage = 0xba6u;
        inline constexpr std::uint32_t kWidthPcMarriage = 0x1u;
        inline constexpr std::uint32_t kOffsetBsMarriage = 0xba7u;
        inline constexpr std::uint32_t kWidthBsMarriage = 0x1u;
        inline constexpr std::uint32_t kOffsetCousinMarriage = 0xba8u;
        inline constexpr std::uint32_t kWidthCousinMarriage = 0x1u;
        inline constexpr std::uint32_t kOffsetDivineBlood = 0xba9u;
        inline constexpr std::uint32_t kWidthDivineBlood = 0x1u;
        inline constexpr std::uint32_t kOffsetMatrilinealMarriages = 0xbaau;
        inline constexpr std::uint32_t kWidthMatrilinealMarriages = 0x1u;
        inline constexpr std::uint32_t kOffsetCasteOpinions = 0xbabu;
        inline constexpr std::uint32_t kWidthCasteOpinions = 0x1u;
        inline constexpr std::uint32_t kOffsetCanHaveAntipopes = 0xbacu;
        inline constexpr std::uint32_t kWidthCanHaveAntipopes = 0x1u;
        inline constexpr std::uint32_t kOffsetDefensiveAttrition = 0xbadu;
        inline constexpr std::uint32_t kWidthDefensiveAttrition = 0x1u;
        inline constexpr std::uint32_t kOffsetIgnoresDefensiveAttrition = 0xbaeu;
        inline constexpr std::uint32_t kWidthIgnoresDefensiveAttrition = 0x1u;
        inline constexpr std::uint32_t kOffsetPreReformed = 0xbb3u;
        inline constexpr std::uint32_t kWidthPreReformed = 0x1u;
        inline constexpr std::uint32_t kOffsetAllowInRulerDesigner = 0xbb4u;
        inline constexpr std::uint32_t kWidthAllowInRulerDesigner = 0x1u;
        inline constexpr std::uint32_t kOffsetUsesJizyaTax = 0xbb5u;
        inline constexpr std::uint32_t kWidthUsesJizyaTax = 0x1u;
        inline constexpr std::uint32_t kOffsetHardToConvert = 0xbb6u;
        inline constexpr std::uint32_t kWidthHardToConvert = 0x1u;
        inline constexpr std::uint32_t kOffsetHasHeirDesignation = 0x1818u;
        inline constexpr std::uint32_t kWidthHasHeirDesignation = 0x4u;
        inline constexpr std::uint32_t kOffsetMaxWives = 0x181cu;
        inline constexpr std::uint32_t kWidthMaxWives = 0x4u;
        inline constexpr std::uint32_t kOffsetMaxConsorts = 0x1820u;
        inline constexpr std::uint32_t kWidthMaxConsorts = 0x4u;
        inline constexpr std::uint32_t kOffsetIndependenceWarScoreBonus = 0x1824u;
        inline constexpr std::uint32_t kWidthIndependenceWarScoreBonus = 0x4u;
        inline constexpr std::uint32_t kOffsetShortReignOpinionYearMult = 0x1828u;
        inline constexpr std::uint32_t kWidthShortReignOpinionYearMult = 0x4u;
        inline constexpr std::uint32_t kOffsetCanGrantInvasionCb = 0x1830u;
        inline constexpr std::uint32_t kWidthCanGrantInvasionCb = 0x20u;
        inline constexpr std::uint32_t kOffsetCrusadeName = 0x1850u;
        inline constexpr std::uint32_t kWidthCrusadeName = 0x20u;
        inline constexpr std::uint32_t kOffsetScriptureName = 0x1870u;
        inline constexpr std::uint32_t kWidthScriptureName = 0x20u;
        inline constexpr std::uint32_t kOffsetPriestTitle = 0x1890u;
        inline constexpr std::uint32_t kWidthPriestTitle = 0x20u;
        inline constexpr std::uint32_t kOffsetHighGodName = 0x18b0u;
        inline constexpr std::uint32_t kWidthHighGodName = 0x20u;
        inline constexpr std::uint32_t kOffsetCrusadeCb = 0x18d0u;
        inline constexpr std::uint32_t kWidthCrusadeCb = 0x20u;
        inline constexpr std::uint32_t kOffsetGodNames = 0x18f0u;
        inline constexpr std::uint32_t kWidthGodNames = 0x18u;
        inline constexpr std::uint32_t kOffsetEvilGodNames = 0x1908u;
        inline constexpr std::uint32_t kWidthEvilGodNames = 0x18u;
        inline constexpr std::uint32_t kOffsetGraphicalCulture = 0x1950u;
        inline constexpr std::uint32_t kWidthGraphicalCulture = 0x0u;
        inline constexpr std::uint32_t kOffsetMaleNames = 0x19c8u;
        inline constexpr std::uint32_t kWidthMaleNames = 0x18u;
        inline constexpr std::uint32_t kOffsetFemaleNames = 0x19e0u;
        inline constexpr std::uint32_t kWidthFemaleNames = 0x18u;
        inline constexpr std::uint32_t kOffsetExpelModifier = 0x19f8u;
        inline constexpr std::uint32_t kWidthExpelModifier = 0x8u;
        inline constexpr std::uint32_t kOffsetReligiousClothingHead = 0x1a00u;
        inline constexpr std::uint32_t kWidthReligiousClothingHead = 0x4u;
        inline constexpr std::uint32_t kOffsetReligiousClothingPriest = 0x1a04u;
        inline constexpr std::uint32_t kWidthReligiousClothingPriest = 0x4u;
        inline constexpr std::uint32_t kOffsetWasHeresy = 0x1a08u;
        inline constexpr std::uint32_t kWidthWasHeresy = 0x1u;
        inline constexpr std::uint32_t kOffsetFeminist = 0x1a09u;
        inline constexpr std::uint32_t kWidthFeminist = 0x1u;
        inline constexpr std::uint32_t kOffsetPeacePietyGain = 0x1a0cu;
        inline constexpr std::uint32_t kWidthPeacePietyGain = 0x4u;
        inline constexpr std::uint32_t kOffsetPacifist = 0x1a10u;
        inline constexpr std::uint32_t kWidthPacifist = 0x1u;
        inline constexpr std::uint32_t kOffsetDislikeTribalOrganization = 0x1a11u;
        inline constexpr std::uint32_t kWidthDislikeTribalOrganization = 0x1u;
        inline constexpr std::uint32_t kOffsetLandedKinPrestigeBonus = 0x1a12u;
        inline constexpr std::uint32_t kWidthLandedKinPrestigeBonus = 0x1u;
        inline constexpr std::uint32_t kOffsetUsesPietyForLawChange = 0x1a13u;
        inline constexpr std::uint32_t kWidthUsesPietyForLawChange = 0x1u;
        inline constexpr std::uint32_t kOffsetUsesDecadence = 0x1a14u;
        inline constexpr std::uint32_t kWidthUsesDecadence = 0x1u;
        inline constexpr std::uint32_t kOffsetSeafarer = 0x1a15u;
        inline constexpr std::uint32_t kWidthSeafarer = 0x1u;
        inline constexpr std::uint32_t kOffsetIsNameRandomized = 0x1a16u;
        inline constexpr std::uint32_t kWidthIsNameRandomized = 0x1u;
        inline constexpr std::uint32_t kOffsetHasRandomizedFeatures = 0x1a17u;
        inline constexpr std::uint32_t kWidthHasRandomizedFeatures = 0x1u;
        inline constexpr std::uint32_t kOffsetWomenCanTakeConsorts = 0x1a18u;
        inline constexpr std::uint32_t kWidthWomenCanTakeConsorts = 0x1u;
        inline constexpr std::uint32_t kOffsetMenCanTakeConsorts = 0x1a19u;
        inline constexpr std::uint32_t kWidthMenCanTakeConsorts = 0x1u;
        inline constexpr std::uint32_t kOffsetUseNewCrusade = 0x1a1au;
        inline constexpr std::uint32_t kWidthUseNewCrusade = 0x1u;
        inline constexpr std::uint32_t kOffsetRelHeadDefense = 0x1a1bu;
        inline constexpr std::uint32_t kWidthRelHeadDefense = 0x1u;
        inline constexpr std::uint32_t kOffsetDynamicCult = 0x1a1cu;
        inline constexpr std::uint32_t kWidthDynamicCult = 0x1u;
        inline constexpr std::uint32_t kOffsetSecretReligion = 0x1a1du;
        inline constexpr std::uint32_t kWidthSecretReligion = 0x1u;
        inline constexpr std::uint32_t kOffsetCastes = 0x1a1eu;
        inline constexpr std::uint32_t kWidthCastes = 0x1u;
        inline constexpr std::uint32_t kOffsetJoinCrusadeIfBorderingHostile = 0x1a1fu;
        inline constexpr std::uint32_t kWidthJoinCrusadeIfBorderingHostile = 0x1u;
        inline constexpr std::uint32_t kOffsetAiConvertSameGroup = 0x1a24u;
        inline constexpr std::uint32_t kWidthAiConvertSameGroup = 0x4u;
        inline constexpr std::uint32_t kOffsetAiConvertOtherGroup = 0x1a28u;
        inline constexpr std::uint32_t kWidthAiConvertOtherGroup = 0x4u;
        inline constexpr std::uint32_t kOffsetHasCoaOnBaronyOnly = 0x1a2cu;
        inline constexpr std::uint32_t kWidthHasCoaOnBaronyOnly = 0x4u;
        inline constexpr std::uint32_t kOffsetInterfaceSkin = 0x1a30u;
        inline constexpr std::uint32_t kWidthInterfaceSkin = 0x18u;
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "group", "Group", 0x0u, 0x0u, 0x0u, Ck2NetValueType::ParentName, kMod | kCreateOnly, Ck2NetStatus::Proved, "parent-name", "", "", "0x140993A20#L242-L245; 0x1409940E0#L11" },
            { "intermarry", "Intermarry", 0xb8u, 0x18u, 0x0u, Ck2NetValueType::StringList, kMod | kCreateOnly, Ck2NetStatus::Proved, "engine-string-list", "", "", "0x14099BD90#L178-L181; 0x14099EB30#L14-L118" },
            { "icon", "Icon", 0x104u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x14099BD90#L106-L109; 0x1409940E0#L65-L66" },
            { "heresy_icon", "HeresyIcon", 0x108u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L358-L361" },
            { "parent", "Parent", 0x140u, 0x20u, 0x0u, Ck2NetValueType::String, kMod | kCreateOnly, Ck2NetStatus::Proved, "engine-string", "", "", "0x14099BD90#L65-L105" },
            { "original_parent", "OriginalParent", 0x160u, 0x20u, 0x0u, Ck2NetValueType::String, kMod | kCreateOnly, Ck2NetStatus::Proved, "engine-string", "", "", "0x14099BD90#L362-L383" },
            { "reformed", "Reformed", 0x180u, 0x20u, 0x0u, Ck2NetValueType::String, kMod | kCreateOnly, Ck2NetStatus::Proved, "engine-string", "", "", "0x14099BD90#L724-L728" },
            { "original_reformed", "OriginalReformed", 0x1a0u, 0x20u, 0x0u, Ck2NetValueType::String, kMod | kCreateOnly, Ck2NetStatus::Proved, "engine-string", "", "", "0x14099BD90#L731-L734" },
            { "secondary_event_pictures", "SecondaryEventPictures", 0x1c0u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x14099BD90#L441-L444" },
            { "religious_branch", "ReligiousBranch", 0x208u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x14099BD90#L438-L440" },
            { "full_name", "FullName", 0x268u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x14099BD90#L561-L564; 0x1409940E0#L167-L175" },
            { "desc", "Desc", 0x2a8u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x14099BD90#L153-L156" },
            { "piety_name", "PietyName", 0x2c8u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x14099BD90#L411-L413" },
            { "secret_cult", "SecretCult", 0x2ecu, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L623-L628" },
            { "dynamic_cult_template", "DynamicCultTemplate", 0x2f0u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L629-L633; 0x1409940E0#L195-L200" },
            { "date", "Date", 0x328u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L116-L137" },
            { "last_crusade", "LastCrusade", 0x32cu, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L241-L261" },
            { "enable", "Enable", 0x330u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L138-L141" },
            { "aggression", "Aggression", 0xb78u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L185-L200" },
            { "investiture", "Investiture", 0xb90u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L233-L235" },
            { "can_excommunicate", "CanExcommunicate", 0xb91u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L262-L264" },
            { "can_grant_divorce", "CanGrantDivorce", 0xb92u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L265-L267" },
            { "can_grant_claim", "CanGrantClaim", 0xb93u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L271-L273" },
            { "can_call_crusade", "CanCallCrusade", 0xb94u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L274-L276" },
            { "can_retire_to_monastery", "CanRetireToMonastery", 0xb95u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L216-L218" },
            { "can_demand_religious_conversion", "CanDemandReligiousConversion", 0xb96u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L605-L607" },
            { "priests_can_marry", "PriestsCanMarry", 0xb97u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L228-L231" },
            { "priests_can_inherit", "PriestsCanInherit", 0xb98u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L354-L357" },
            { "female_temple_holders", "FemaleTempleHolders", 0xb99u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L201-L203" },
            { "male_temple_holders", "MaleTempleHolders", 0xb9au, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L581-L584" },
            { "autocephaly", "Autocephaly", 0xb9bu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L213-L215" },
            { "pentarchy", "Pentarchy", 0xb9cu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L38-L41" },
            { "allow_viking_invasion", "AllowVikingInvasion", 0xb9du, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L711-L717" },
            { "allow_viking_invasion_override", "AllowVikingInvasionOverride", 0xb9eu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L653-L655" },
            { "allow_looting", "AllowLooting", 0xb9fu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L718-L720" },
            { "allow_rivermovement", "AllowRivermovement", 0xba0u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L739-L741" },
            { "reformer_head_of_religion", "ReformerHeadOfReligion", 0xba1u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L728-L730" },
            { "no_head_of_religion", "NoHeadOfReligion", 0xba2u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L558-L560" },
            { "peace_prestige_loss", "PeacePrestigeLoss", 0xba3u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L204-L206" },
            { "raised_vassal_opinion_loss", "RaisedVassalOpinionLoss", 0xba4u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L207-L209" },
            { "psc_marriage", "PscMarriage", 0xba5u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L694-L695" },
            { "pc_marriage", "PcMarriage", 0xba6u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L699-L701" },
            { "bs_marriage", "BsMarriage", 0xba7u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L702-L704" },
            { "cousin_marriage", "CousinMarriage", 0xba8u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L696-L698" },
            { "divine_blood", "DivineBlood", 0xba9u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L705-L707" },
            { "matrilineal_marriages", "MatrilinealMarriages", 0xbaau, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L390-L393" },
            { "caste_opinions", "CasteOpinions", 0xbabu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L642-L646" },
            { "can_have_antipopes", "CanHaveAntipopes", 0xbacu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L394-L396" },
            { "defensive_attrition", "DefensiveAttrition", 0xbadu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L708-L710" },
            { "ignores_defensive_attrition", "IgnoresDefensiveAttrition", 0xbaeu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L648-L650" },
            { "pre_reformed", "PreReformed", 0xbb3u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L175-L177" },
            { "allow_in_ruler_designer", "AllowInRulerDesigner", 0xbb4u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L445-L447" },
            { "uses_jizya_tax", "UsesJizyaTax", 0xbb5u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L668-L670" },
            { "hard_to_convert", "HardToConvert", 0xbb6u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L613-L616" },
            { "has_heir_designation", "HasHeirDesignation", 0x1818u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L414-L417" },
            { "max_wives", "MaxWives", 0x181cu, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x14099BD90#L689-L692" },
            { "max_consorts", "MaxConsorts", 0x1820u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x14099BD90#L721-L723" },
            { "independence_war_score_bonus", "IndependenceWarScoreBonus", 0x1824u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L210-L212" },
            { "short_reign_opinion_year_mult", "ShortReignOpinionYearMult", 0x1828u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L337-L340" },
            { "can_grant_invasion_cb", "CanGrantInvasionCb", 0x1830u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x14099BD90#L268-L270" },
            { "crusade_name", "CrusadeName", 0x1850u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x14099BD90#L238-L240" },
            { "scripture_name", "ScriptureName", 0x1870u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x14099BD90#L329-L332" },
            { "priest_title", "PriestTitle", 0x1890u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x14099BD90#L333-L336" },
            { "high_god_name", "HighGodName", 0x18b0u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x14099BD90#L656-L658" },
            { "crusade_cb", "CrusadeCb", 0x18d0u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x14099BD90#L341-L344" },
            { "god_names", "GodNames", 0x18f0u, 0x18u, 0x0u, Ck2NetValueType::LocKeyList, kMod, Ck2NetStatus::Proved, "engine-string-list", "", "", "0x14099BD90#L363-L367" },
            { "evil_god_names", "EvilGodNames", 0x1908u, 0x18u, 0x0u, Ck2NetValueType::LocKeyList, kMod, Ck2NetStatus::Proved, "engine-string-list", "", "", "0x14099BD90#L349-L353" },
            { "graphical_culture", "GraphicalCulture", 0x1950u, 0x0u, 0x0u, Ck2NetValueType::GraphicalCultureRef, kMod, Ck2NetStatus::Proved, "graphical-culture-single", "", "", "0x14099BD90#L142-L152" },
            { "male_names", "MaleNames", 0x19c8u, 0x18u, 0x0u, Ck2NetValueType::LocKeyList, kMod, Ck2NetStatus::Proved, "engine-string-list", "", "", "0x14099BD90#L47-L51" },
            { "female_names", "FemaleNames", 0x19e0u, 0x18u, 0x0u, Ck2NetValueType::LocKeyList, kMod, Ck2NetStatus::Proved, "engine-string-list", "", "", "0x14099BD90#L168-L171" },
            { "expel_modifier", "ExpelModifier", 0x19f8u, 0x8u, 0x0u, Ck2NetValueType::EventModifierName, kMod, Ck2NetStatus::Proved, "event-modifier-name", "", "0", "0x14099BD90#L166-L174,L224" },
            { "religious_clothing_head", "ReligiousClothingHead", 0x1a00u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L753-L754" },
            { "religious_clothing_priest", "ReligiousClothingPriest", 0x1a04u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L750-L751" },
            { "was_heresy", "WasHeresy", 0x1a08u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L684-L687" },
            { "feminist", "Feminist", 0x1a09u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L408-L410" },
            { "peace_piety_gain", "PeacePietyGain", 0x1a0cu, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L421-L423" },
            { "pacifist", "Pacifist", 0x1a10u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L182-L184" },
            { "dislike_tribal_organization", "DislikeTribalOrganization", 0x1a11u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L448-L450" },
            { "landed_kin_prestige_bonus", "LandedKinPrestigeBonus", 0x1a12u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L451-L454" },
            { "uses_piety_for_law_change", "UsesPietyForLawChange", 0x1a13u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L662-L664" },
            { "uses_decadence", "UsesDecadence", 0x1a14u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L665-L667" },
            { "seafarer", "Seafarer", 0x1a15u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L659-L661" },
            { "is_name_randomized", "IsNameRandomized", 0x1a16u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L537-L539" },
            { "has_randomized_features", "HasRandomizedFeatures", 0x1a17u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L585-L588" },
            { "women_can_take_consorts", "WomenCanTakeConsorts", 0x1a18u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x14099BD90#L575-L577" },
            { "men_can_take_consorts", "MenCanTakeConsorts", 0x1a19u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x14099BD90#L459-L462" },
            { "use_new_crusade", "UseNewCrusade", 0x1a1au, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L589-L592" },
            { "rel_head_defense", "RelHeadDefense", 0x1a1bu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L598-L601" },
            { "dynamic_cult", "DynamicCult", 0x1a1cu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L608-L611" },
            { "secret_religion", "SecretReligion", 0x1a1du, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L617-L620" },
            { "castes", "Castes", 0x1a1eu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L630-L634" },
            { "join_crusade_if_bordering_hostile", "JoinCrusadeIfBorderingHostile", 0x1a1fu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x14099BD90#L465-L467" },
            { "ai_convert_same_group", "AiConvertSameGroup", 0x1a24u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "3", "0x14099BD90#L424-L430; 0x1409940E0#L179-L180" },
            { "ai_convert_other_group", "AiConvertOtherGroup", 0x1a28u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "2", "0x14099BD90#L431-L437; 0x1409940E0#L181-L182" },
            { "has_coa_on_barony_only", "HasCoaOnBaronyOnly", 0x1a2cu, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "2", "0x14099BD90#L277-L283" },
            { "interface_skin", "InterfaceSkin", 0x1a30u, 0x18u, 0x0u, Ck2NetValueType::LocKeyList, kMod, Ck2NetStatus::Proved, "engine-string-list", "", "", "0x14099BD90#L565-L567" },
        };
        inline constexpr std::uint32_t kFieldCount = 96u;

        static_assert(sizeof(kFields) / sizeof(kFields[0]) == kFieldCount, "field table length does not match kFieldCount");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");
        static_assert(kIdField + kIdWidth <= kSize, "the ordinal runs past kSize");
        static_assert(IsValidFieldWidth(kWidthGroup), "group has an invalid width");
        static_assert(IsValidFieldWidth(kWidthIntermarry), "intermarry has an invalid width");
        static_assert(kOffsetIntermarry + kWidthIntermarry <= kSize, "intermarry exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthIcon), "icon has an invalid width");
        static_assert(kOffsetIcon + kWidthIcon <= kSize, "icon exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthHeresyIcon), "heresy_icon has an invalid width");
        static_assert(kOffsetHeresyIcon + kWidthHeresyIcon <= kSize, "heresy_icon exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthParent), "parent has an invalid width");
        static_assert(kOffsetParent + kWidthParent <= kSize, "parent exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthOriginalParent), "original_parent has an invalid width");
        static_assert(kOffsetOriginalParent + kWidthOriginalParent <= kSize, "original_parent exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthReformed), "reformed has an invalid width");
        static_assert(kOffsetReformed + kWidthReformed <= kSize, "reformed exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthOriginalReformed), "original_reformed has an invalid width");
        static_assert(kOffsetOriginalReformed + kWidthOriginalReformed <= kSize, "original_reformed exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthSecondaryEventPictures), "secondary_event_pictures has an invalid width");
        static_assert(kOffsetSecondaryEventPictures + kWidthSecondaryEventPictures <= kSize, "secondary_event_pictures exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthReligiousBranch), "religious_branch has an invalid width");
        static_assert(kOffsetReligiousBranch + kWidthReligiousBranch <= kSize, "religious_branch exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthFullName), "full_name has an invalid width");
        static_assert(kOffsetFullName + kWidthFullName <= kSize, "full_name exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthDesc), "desc has an invalid width");
        static_assert(kOffsetDesc + kWidthDesc <= kSize, "desc exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthPietyName), "piety_name has an invalid width");
        static_assert(kOffsetPietyName + kWidthPietyName <= kSize, "piety_name exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthSecretCult), "secret_cult has an invalid width");
        static_assert(kOffsetSecretCult + kWidthSecretCult <= kSize, "secret_cult exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthDynamicCultTemplate), "dynamic_cult_template has an invalid width");
        static_assert(kOffsetDynamicCultTemplate + kWidthDynamicCultTemplate <= kSize, "dynamic_cult_template exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthDate), "date has an invalid width");
        static_assert(kOffsetDate + kWidthDate <= kSize, "date exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthLastCrusade), "last_crusade has an invalid width");
        static_assert(kOffsetLastCrusade + kWidthLastCrusade <= kSize, "last_crusade exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthEnable), "enable has an invalid width");
        static_assert(kOffsetEnable + kWidthEnable <= kSize, "enable exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAggression), "aggression has an invalid width");
        static_assert(kOffsetAggression + kWidthAggression <= kSize, "aggression exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthInvestiture), "investiture has an invalid width");
        static_assert(kOffsetInvestiture + kWidthInvestiture <= kSize, "investiture exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCanExcommunicate), "can_excommunicate has an invalid width");
        static_assert(kOffsetCanExcommunicate + kWidthCanExcommunicate <= kSize, "can_excommunicate exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCanGrantDivorce), "can_grant_divorce has an invalid width");
        static_assert(kOffsetCanGrantDivorce + kWidthCanGrantDivorce <= kSize, "can_grant_divorce exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCanGrantClaim), "can_grant_claim has an invalid width");
        static_assert(kOffsetCanGrantClaim + kWidthCanGrantClaim <= kSize, "can_grant_claim exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCanCallCrusade), "can_call_crusade has an invalid width");
        static_assert(kOffsetCanCallCrusade + kWidthCanCallCrusade <= kSize, "can_call_crusade exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCanRetireToMonastery), "can_retire_to_monastery has an invalid width");
        static_assert(kOffsetCanRetireToMonastery + kWidthCanRetireToMonastery <= kSize, "can_retire_to_monastery exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCanDemandReligiousConversion), "can_demand_religious_conversion has an invalid width");
        static_assert(kOffsetCanDemandReligiousConversion + kWidthCanDemandReligiousConversion <= kSize, "can_demand_religious_conversion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthPriestsCanMarry), "priests_can_marry has an invalid width");
        static_assert(kOffsetPriestsCanMarry + kWidthPriestsCanMarry <= kSize, "priests_can_marry exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthPriestsCanInherit), "priests_can_inherit has an invalid width");
        static_assert(kOffsetPriestsCanInherit + kWidthPriestsCanInherit <= kSize, "priests_can_inherit exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthFemaleTempleHolders), "female_temple_holders has an invalid width");
        static_assert(kOffsetFemaleTempleHolders + kWidthFemaleTempleHolders <= kSize, "female_temple_holders exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthMaleTempleHolders), "male_temple_holders has an invalid width");
        static_assert(kOffsetMaleTempleHolders + kWidthMaleTempleHolders <= kSize, "male_temple_holders exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAutocephaly), "autocephaly has an invalid width");
        static_assert(kOffsetAutocephaly + kWidthAutocephaly <= kSize, "autocephaly exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthPentarchy), "pentarchy has an invalid width");
        static_assert(kOffsetPentarchy + kWidthPentarchy <= kSize, "pentarchy exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAllowVikingInvasion), "allow_viking_invasion has an invalid width");
        static_assert(kOffsetAllowVikingInvasion + kWidthAllowVikingInvasion <= kSize, "allow_viking_invasion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAllowVikingInvasionOverride), "allow_viking_invasion_override has an invalid width");
        static_assert(kOffsetAllowVikingInvasionOverride + kWidthAllowVikingInvasionOverride <= kSize, "allow_viking_invasion_override exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAllowLooting), "allow_looting has an invalid width");
        static_assert(kOffsetAllowLooting + kWidthAllowLooting <= kSize, "allow_looting exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAllowRivermovement), "allow_rivermovement has an invalid width");
        static_assert(kOffsetAllowRivermovement + kWidthAllowRivermovement <= kSize, "allow_rivermovement exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthReformerHeadOfReligion), "reformer_head_of_religion has an invalid width");
        static_assert(kOffsetReformerHeadOfReligion + kWidthReformerHeadOfReligion <= kSize, "reformer_head_of_religion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthNoHeadOfReligion), "no_head_of_religion has an invalid width");
        static_assert(kOffsetNoHeadOfReligion + kWidthNoHeadOfReligion <= kSize, "no_head_of_religion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthPeacePrestigeLoss), "peace_prestige_loss has an invalid width");
        static_assert(kOffsetPeacePrestigeLoss + kWidthPeacePrestigeLoss <= kSize, "peace_prestige_loss exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthRaisedVassalOpinionLoss), "raised_vassal_opinion_loss has an invalid width");
        static_assert(kOffsetRaisedVassalOpinionLoss + kWidthRaisedVassalOpinionLoss <= kSize, "raised_vassal_opinion_loss exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthPscMarriage), "psc_marriage has an invalid width");
        static_assert(kOffsetPscMarriage + kWidthPscMarriage <= kSize, "psc_marriage exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthPcMarriage), "pc_marriage has an invalid width");
        static_assert(kOffsetPcMarriage + kWidthPcMarriage <= kSize, "pc_marriage exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthBsMarriage), "bs_marriage has an invalid width");
        static_assert(kOffsetBsMarriage + kWidthBsMarriage <= kSize, "bs_marriage exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCousinMarriage), "cousin_marriage has an invalid width");
        static_assert(kOffsetCousinMarriage + kWidthCousinMarriage <= kSize, "cousin_marriage exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthDivineBlood), "divine_blood has an invalid width");
        static_assert(kOffsetDivineBlood + kWidthDivineBlood <= kSize, "divine_blood exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthMatrilinealMarriages), "matrilineal_marriages has an invalid width");
        static_assert(kOffsetMatrilinealMarriages + kWidthMatrilinealMarriages <= kSize, "matrilineal_marriages exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCasteOpinions), "caste_opinions has an invalid width");
        static_assert(kOffsetCasteOpinions + kWidthCasteOpinions <= kSize, "caste_opinions exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCanHaveAntipopes), "can_have_antipopes has an invalid width");
        static_assert(kOffsetCanHaveAntipopes + kWidthCanHaveAntipopes <= kSize, "can_have_antipopes exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthDefensiveAttrition), "defensive_attrition has an invalid width");
        static_assert(kOffsetDefensiveAttrition + kWidthDefensiveAttrition <= kSize, "defensive_attrition exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthIgnoresDefensiveAttrition), "ignores_defensive_attrition has an invalid width");
        static_assert(kOffsetIgnoresDefensiveAttrition + kWidthIgnoresDefensiveAttrition <= kSize, "ignores_defensive_attrition exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthPreReformed), "pre_reformed has an invalid width");
        static_assert(kOffsetPreReformed + kWidthPreReformed <= kSize, "pre_reformed exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAllowInRulerDesigner), "allow_in_ruler_designer has an invalid width");
        static_assert(kOffsetAllowInRulerDesigner + kWidthAllowInRulerDesigner <= kSize, "allow_in_ruler_designer exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthUsesJizyaTax), "uses_jizya_tax has an invalid width");
        static_assert(kOffsetUsesJizyaTax + kWidthUsesJizyaTax <= kSize, "uses_jizya_tax exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthHardToConvert), "hard_to_convert has an invalid width");
        static_assert(kOffsetHardToConvert + kWidthHardToConvert <= kSize, "hard_to_convert exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthHasHeirDesignation), "has_heir_designation has an invalid width");
        static_assert(kOffsetHasHeirDesignation + kWidthHasHeirDesignation <= kSize, "has_heir_designation exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthMaxWives), "max_wives has an invalid width");
        static_assert(kOffsetMaxWives + kWidthMaxWives <= kSize, "max_wives exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthMaxConsorts), "max_consorts has an invalid width");
        static_assert(kOffsetMaxConsorts + kWidthMaxConsorts <= kSize, "max_consorts exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthIndependenceWarScoreBonus), "independence_war_score_bonus has an invalid width");
        static_assert(kOffsetIndependenceWarScoreBonus + kWidthIndependenceWarScoreBonus <= kSize, "independence_war_score_bonus exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthShortReignOpinionYearMult), "short_reign_opinion_year_mult has an invalid width");
        static_assert(kOffsetShortReignOpinionYearMult + kWidthShortReignOpinionYearMult <= kSize, "short_reign_opinion_year_mult exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCanGrantInvasionCb), "can_grant_invasion_cb has an invalid width");
        static_assert(kOffsetCanGrantInvasionCb + kWidthCanGrantInvasionCb <= kSize, "can_grant_invasion_cb exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCrusadeName), "crusade_name has an invalid width");
        static_assert(kOffsetCrusadeName + kWidthCrusadeName <= kSize, "crusade_name exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthScriptureName), "scripture_name has an invalid width");
        static_assert(kOffsetScriptureName + kWidthScriptureName <= kSize, "scripture_name exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthPriestTitle), "priest_title has an invalid width");
        static_assert(kOffsetPriestTitle + kWidthPriestTitle <= kSize, "priest_title exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthHighGodName), "high_god_name has an invalid width");
        static_assert(kOffsetHighGodName + kWidthHighGodName <= kSize, "high_god_name exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCrusadeCb), "crusade_cb has an invalid width");
        static_assert(kOffsetCrusadeCb + kWidthCrusadeCb <= kSize, "crusade_cb exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthGodNames), "god_names has an invalid width");
        static_assert(kOffsetGodNames + kWidthGodNames <= kSize, "god_names exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthEvilGodNames), "evil_god_names has an invalid width");
        static_assert(kOffsetEvilGodNames + kWidthEvilGodNames <= kSize, "evil_god_names exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthGraphicalCulture), "graphical_culture has an invalid width");
        static_assert(IsValidFieldWidth(kWidthMaleNames), "male_names has an invalid width");
        static_assert(kOffsetMaleNames + kWidthMaleNames <= kSize, "male_names exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthFemaleNames), "female_names has an invalid width");
        static_assert(kOffsetFemaleNames + kWidthFemaleNames <= kSize, "female_names exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthExpelModifier), "expel_modifier has an invalid width");
        static_assert(kOffsetExpelModifier + kWidthExpelModifier <= kSize, "expel_modifier exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthReligiousClothingHead), "religious_clothing_head has an invalid width");
        static_assert(kOffsetReligiousClothingHead + kWidthReligiousClothingHead <= kSize, "religious_clothing_head exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthReligiousClothingPriest), "religious_clothing_priest has an invalid width");
        static_assert(kOffsetReligiousClothingPriest + kWidthReligiousClothingPriest <= kSize, "religious_clothing_priest exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthWasHeresy), "was_heresy has an invalid width");
        static_assert(kOffsetWasHeresy + kWidthWasHeresy <= kSize, "was_heresy exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthFeminist), "feminist has an invalid width");
        static_assert(kOffsetFeminist + kWidthFeminist <= kSize, "feminist exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthPeacePietyGain), "peace_piety_gain has an invalid width");
        static_assert(kOffsetPeacePietyGain + kWidthPeacePietyGain <= kSize, "peace_piety_gain exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthPacifist), "pacifist has an invalid width");
        static_assert(kOffsetPacifist + kWidthPacifist <= kSize, "pacifist exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthDislikeTribalOrganization), "dislike_tribal_organization has an invalid width");
        static_assert(kOffsetDislikeTribalOrganization + kWidthDislikeTribalOrganization <= kSize, "dislike_tribal_organization exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthLandedKinPrestigeBonus), "landed_kin_prestige_bonus has an invalid width");
        static_assert(kOffsetLandedKinPrestigeBonus + kWidthLandedKinPrestigeBonus <= kSize, "landed_kin_prestige_bonus exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthUsesPietyForLawChange), "uses_piety_for_law_change has an invalid width");
        static_assert(kOffsetUsesPietyForLawChange + kWidthUsesPietyForLawChange <= kSize, "uses_piety_for_law_change exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthUsesDecadence), "uses_decadence has an invalid width");
        static_assert(kOffsetUsesDecadence + kWidthUsesDecadence <= kSize, "uses_decadence exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthSeafarer), "seafarer has an invalid width");
        static_assert(kOffsetSeafarer + kWidthSeafarer <= kSize, "seafarer exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthIsNameRandomized), "is_name_randomized has an invalid width");
        static_assert(kOffsetIsNameRandomized + kWidthIsNameRandomized <= kSize, "is_name_randomized exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthHasRandomizedFeatures), "has_randomized_features has an invalid width");
        static_assert(kOffsetHasRandomizedFeatures + kWidthHasRandomizedFeatures <= kSize, "has_randomized_features exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthWomenCanTakeConsorts), "women_can_take_consorts has an invalid width");
        static_assert(kOffsetWomenCanTakeConsorts + kWidthWomenCanTakeConsorts <= kSize, "women_can_take_consorts exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthMenCanTakeConsorts), "men_can_take_consorts has an invalid width");
        static_assert(kOffsetMenCanTakeConsorts + kWidthMenCanTakeConsorts <= kSize, "men_can_take_consorts exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthUseNewCrusade), "use_new_crusade has an invalid width");
        static_assert(kOffsetUseNewCrusade + kWidthUseNewCrusade <= kSize, "use_new_crusade exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthRelHeadDefense), "rel_head_defense has an invalid width");
        static_assert(kOffsetRelHeadDefense + kWidthRelHeadDefense <= kSize, "rel_head_defense exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthDynamicCult), "dynamic_cult has an invalid width");
        static_assert(kOffsetDynamicCult + kWidthDynamicCult <= kSize, "dynamic_cult exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthSecretReligion), "secret_religion has an invalid width");
        static_assert(kOffsetSecretReligion + kWidthSecretReligion <= kSize, "secret_religion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCastes), "castes has an invalid width");
        static_assert(kOffsetCastes + kWidthCastes <= kSize, "castes exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthJoinCrusadeIfBorderingHostile), "join_crusade_if_bordering_hostile has an invalid width");
        static_assert(kOffsetJoinCrusadeIfBorderingHostile + kWidthJoinCrusadeIfBorderingHostile <= kSize, "join_crusade_if_bordering_hostile exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAiConvertSameGroup), "ai_convert_same_group has an invalid width");
        static_assert(kOffsetAiConvertSameGroup + kWidthAiConvertSameGroup <= kSize, "ai_convert_same_group exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAiConvertOtherGroup), "ai_convert_other_group has an invalid width");
        static_assert(kOffsetAiConvertOtherGroup + kWidthAiConvertOtherGroup <= kSize, "ai_convert_other_group exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthHasCoaOnBaronyOnly), "has_coa_on_barony_only has an invalid width");
        static_assert(kOffsetHasCoaOnBaronyOnly + kWidthHasCoaOnBaronyOnly <= kSize, "has_coa_on_barony_only exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthInterfaceSkin), "interface_skin has an invalid width");
        static_assert(kOffsetInterfaceSkin + kWidthInterfaceSkin <= kSize, "interface_skin exceeds kSize");

        inline constexpr Ck2NetKindDesc kKind = {
            "religion",
            "religions",
            kLoaderId,
            kWrapper,
            kDirIndex,
            Ck2NetShape::D,
            Ck2NetNest::Object,
            kSize,
            kCtorId,
            kPrepareId,
            kFinaliseId,
            Ck2NetScope::Object,
            { kRegistryRva, 0x1u, 0x0u, 0x0u, 0x4u, 0x8u, 0x28u, 0x30u, 0x38u },
            { Ck2NetInsert::Parent, kInsertId, kPushId },
            Ck2NetIdRule::NextOrdinal,
            kIdField,
            kIdWidth,
            kIdVector,
            Ck2NetIdScan::Vector,
            kNameOffset,
            Ck2NetSave::Name,
            Ck2NetAfterInsert::None,
            kFields,
            kFieldCount,
            "religion_group",
            Ck2NetStatus::Proved,
            "$group,$name",
            { "religion_group", kParentCreateId, "group+0x10 list (source 0x1a50); DB +0x28 vector, DB +0x00 hash, DB +0x58 order list (clone 0x1aa0)", kParentField },
            Ck2NetFind::NameHash,
            kFindId,
        };
    }

    namespace religion_feature
    {
        inline constexpr Ck2NetId kLoaderId = 0x417du;
        inline constexpr Ck2NetWrapper kWrapper = Ck2NetWrapper::W3;
        inline constexpr std::uint32_t kDirIndex = 0x4au;
        inline constexpr Ck2NetId kCtorId = 0x4276u;
        inline constexpr Ck2NetId kPrepareId = 0u;
        inline constexpr Ck2NetId kInsertId = 0x1115u;
        inline constexpr Ck2NetId kPushId = 0xb54u;
        inline constexpr Ck2NetId kFinaliseId = 0u;
        inline constexpr std::uint32_t kSize = 0x1e8u;
        inline constexpr std::uint32_t kRegistryRva = 0x17742a8u;
        inline constexpr std::uint32_t kNameOffset = 0x0u;
        inline constexpr std::uint32_t kIdField = 0x10u;
        inline constexpr std::uint32_t kIdWidth = 0x4u;
        inline constexpr std::uint32_t kIdVector = 0x0u;
        inline constexpr Ck2NetId kParentCreateId = 0x4183u;
        inline constexpr std::uint32_t kParentField = 0x0u;
        inline constexpr Ck2NetId kFindId = 0x4180u;

        inline constexpr std::uint32_t kOffsetGroup = 0x0u;
        inline constexpr std::uint32_t kWidthGroup = 0x0u;
        inline constexpr std::uint32_t kOffsetPicture = 0x18u;
        inline constexpr std::uint32_t kWidthPicture = 0x20u;
        inline constexpr std::uint32_t kOffsetTrigger = 0x38u;
        inline constexpr std::uint32_t kWidthTrigger = 0x0u;
        inline constexpr std::uint32_t kOffsetPotential = 0x98u;
        inline constexpr std::uint32_t kWidthPotential = 0x0u;
        inline constexpr std::uint32_t kOffsetEffect = 0xf8u;
        inline constexpr std::uint32_t kWidthEffect = 0x0u;
        inline constexpr std::uint32_t kOffsetAiWillDo = 0x158u;
        inline constexpr std::uint32_t kWidthAiWillDo = 0x0u;
        inline constexpr std::uint32_t kOffsetFlag = 0x1e0u;
        inline constexpr std::uint32_t kWidthFlag = 0x4u;
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "group", "Group", 0x0u, 0x0u, 0x0u, Ck2NetValueType::ParentName, kMod, Ck2NetStatus::Proved, "parent-name", "", "", "0x1409C5560#L40-L45" },
            { "picture", "Picture", 0x18u, 0x20u, 0x0u, Ck2NetValueType::String, kMod, Ck2NetStatus::Proved, "engine-string", "", "", "0x1409C4570#L12-L14" },
            { "trigger", "Trigger", 0x38u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x1409C4570#L15-L17" },
            { "potential", "Potential", 0x98u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x1409C4570#L18-L19" },
            { "effect", "Effect", 0xf8u, 0x0u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x1409C4570#L20" },
            { "ai_will_do", "AiWillDo", 0x158u, 0x0u, 0x0u, Ck2NetValueType::WeightedBlock, kMod, Ck2NetStatus::Proved, "weighted-block", "", "1", "0x1409C4570#L21-L23; 0x1409C56B0#L267" },
            { "flag", "Flag", 0x1e0u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x1409C4570#L24; 0x1409C56B0#L267" },
        };
        inline constexpr std::uint32_t kFieldCount = 7u;

        static_assert(sizeof(kFields) / sizeof(kFields[0]) == kFieldCount, "field table length does not match kFieldCount");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");
        static_assert(kIdField + kIdWidth <= kSize, "the ordinal runs past kSize");
        static_assert(IsValidFieldWidth(kWidthGroup), "group has an invalid width");
        static_assert(IsValidFieldWidth(kWidthPicture), "picture has an invalid width");
        static_assert(kOffsetPicture + kWidthPicture <= kSize, "picture exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthTrigger), "trigger has an invalid width");
        static_assert(IsValidFieldWidth(kWidthPotential), "potential has an invalid width");
        static_assert(IsValidFieldWidth(kWidthEffect), "effect has an invalid width");
        static_assert(IsValidFieldWidth(kWidthAiWillDo), "ai_will_do has an invalid width");
        static_assert(IsValidFieldWidth(kWidthFlag), "flag has an invalid width");
        static_assert(kOffsetFlag + kWidthFlag <= kSize, "flag exceeds kSize");

        inline constexpr Ck2NetKindDesc kKind = {
            "religion_feature",
            "religion_features",
            kLoaderId,
            kWrapper,
            kDirIndex,
            Ck2NetShape::D,
            Ck2NetNest::None,
            kSize,
            kCtorId,
            kPrepareId,
            kFinaliseId,
            Ck2NetScope::None,
            { kRegistryRva, 0x1u, 0x0u, 0x0u, 0x0u, 0x0u, 0x40u, 0x48u, 0x50u },
            { Ck2NetInsert::Parent, kInsertId, kPushId },
            Ck2NetIdRule::None,
            kIdField,
            kIdWidth,
            kIdVector,
            Ck2NetIdScan::Vector,
            kNameOffset,
            Ck2NetSave::None,
            Ck2NetAfterInsert::None,
            kFields,
            kFieldCount,
            "religion_feature_group",
            Ck2NetStatus::Proved,
            "$name",
            { "religion_feature_group", kParentCreateId, "group+0x18 child vector", kParentField },
            Ck2NetFind::TokenHash,
            kFindId,
        };
    }

    namespace religion_feature_group
    {
        inline constexpr Ck2NetId kLoaderId = 0x417du;
        inline constexpr Ck2NetWrapper kWrapper = Ck2NetWrapper::W3;
        inline constexpr std::uint32_t kDirIndex = 0x4au;
        inline constexpr Ck2NetId kCtorId = 0x4183u;
        inline constexpr Ck2NetId kPrepareId = 0u;
        inline constexpr Ck2NetId kInsertId = 0x0u;
        inline constexpr Ck2NetId kPushId = 0xb54u;
        inline constexpr Ck2NetId kFinaliseId = 0u;
        inline constexpr std::uint32_t kSize = 0x48u;
        inline constexpr std::uint32_t kRegistryRva = 0x17742a8u;
        inline constexpr std::uint32_t kNameOffset = 0x0u;
        inline constexpr std::uint32_t kIdField = 0x10u;
        inline constexpr std::uint32_t kIdWidth = 0x4u;
        inline constexpr std::uint32_t kIdVector = 0x0u;
        inline constexpr Ck2NetId kParentCreateId = 0u;
        inline constexpr std::uint32_t kParentField = 0x0u;
        inline constexpr Ck2NetId kFindId = 0u;

        inline constexpr std::uint32_t kOffsetFeatures = 0x0u;
        inline constexpr std::uint32_t kWidthFeatures = 0x0u;
        inline constexpr std::uint32_t kOffsetButtons = 0x30u;
        inline constexpr std::uint32_t kWidthButtons = 0x18u;
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "features", "Features", 0x0u, 0x0u, 0x0u, Ck2NetValueType::FeatureList, kMod, Ck2NetStatus::Proved, "feature-list", "", "", "0x1409C5560#L36-L58" },
            { "buttons", "Buttons", 0x30u, 0x18u, 0x0u, Ck2NetValueType::StringList, kMod, Ck2NetStatus::Proved, "engine-string-list", "", "", "0x1409C5560#L18-L20" },
        };
        inline constexpr std::uint32_t kFieldCount = 2u;

        static_assert(sizeof(kFields) / sizeof(kFields[0]) == kFieldCount, "field table length does not match kFieldCount");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");
        static_assert(kIdField + kIdWidth <= kSize, "the ordinal runs past kSize");
        static_assert(IsValidFieldWidth(kWidthFeatures), "features has an invalid width");
        static_assert(IsValidFieldWidth(kWidthButtons), "buttons has an invalid width");
        static_assert(kOffsetButtons + kWidthButtons <= kSize, "buttons exceeds kSize");

        inline constexpr Ck2NetKindDesc kKind = {
            "religion_feature_group",
            "religion_features",
            kLoaderId,
            kWrapper,
            kDirIndex,
            Ck2NetShape::A3,
            Ck2NetNest::None,
            kSize,
            kCtorId,
            kPrepareId,
            kFinaliseId,
            Ck2NetScope::None,
            { kRegistryRva, 0x1u, 0x0u, 0x0u, 0x0u, 0x0u, 0x40u, 0x48u, 0x50u },
            { Ck2NetInsert::Vector, kInsertId, kPushId },
            Ck2NetIdRule::None,
            kIdField,
            kIdWidth,
            kIdVector,
            Ck2NetIdScan::Vector,
            kNameOffset,
            Ck2NetSave::None,
            Ck2NetAfterInsert::None,
            kFields,
            kFieldCount,
            "",
            Ck2NetStatus::Proved,
            "$name",
            { "", kParentCreateId, "", kParentField },
            Ck2NetFind::LinearScan,
            kFindId,
        };
    }

    namespace religion_group
    {
        inline constexpr Ck2NetId kLoaderId = 0x417cu;
        inline constexpr Ck2NetWrapper kWrapper = Ck2NetWrapper::W3;
        inline constexpr std::uint32_t kDirIndex = 0x1bu;
        inline constexpr Ck2NetId kCtorId = 0x4184u;
        inline constexpr Ck2NetId kPrepareId = 0u;
        inline constexpr Ck2NetId kInsertId = 0x0u;
        inline constexpr Ck2NetId kPushId = 0xb54u;
        inline constexpr Ck2NetId kFinaliseId = 0u;
        inline constexpr std::uint32_t kSize = 0x1d0u;
        inline constexpr std::uint32_t kRegistryRva = 0x17742a8u;
        inline constexpr std::uint32_t kNameOffset = 0x28u;
        inline constexpr std::uint32_t kIdField = 0x0u;
        inline constexpr std::uint32_t kIdWidth = 0x4u;
        inline constexpr std::uint32_t kIdVector = 0x0u;
        inline constexpr Ck2NetId kParentCreateId = 0u;
        inline constexpr std::uint32_t kParentField = 0x0u;
        inline constexpr Ck2NetId kFindId = 0x417fu;

        inline constexpr std::uint32_t kOffsetCrusadeCb = 0x88u;
        inline constexpr std::uint32_t kWidthCrusadeCb = 0x20u;
        inline constexpr std::uint32_t kOffsetPietyName = 0xa8u;
        inline constexpr std::uint32_t kWidthPietyName = 0x20u;
        inline constexpr std::uint32_t kOffsetAlternateStart = 0xc8u;
        inline constexpr std::uint32_t kWidthAlternateStart = 0x0u;
        inline constexpr std::uint32_t kOffsetPlayable = 0x12eu;
        inline constexpr std::uint32_t kWidthPlayable = 0x1u;
        inline constexpr std::uint32_t kOffsetAiPeaceful = 0x12fu;
        inline constexpr std::uint32_t kWidthAiPeaceful = 0x1u;
        inline constexpr std::uint32_t kOffsetHasCoaOnBaronyOnly = 0x134u;
        inline constexpr std::uint32_t kWidthHasCoaOnBaronyOnly = 0x1u;
        inline constexpr std::uint32_t kOffsetHasHeirDesignation = 0x135u;
        inline constexpr std::uint32_t kWidthHasHeirDesignation = 0x1u;
        inline constexpr std::uint32_t kOffsetHostileWithinGroup = 0x136u;
        inline constexpr std::uint32_t kWidthHostileWithinGroup = 0x1u;
        inline constexpr std::uint32_t kOffsetAiFabricateClaims = 0x137u;
        inline constexpr std::uint32_t kWidthAiFabricateClaims = 0x1u;
        inline constexpr std::uint32_t kOffsetGraphicalCulture = 0x138u;
        inline constexpr std::uint32_t kWidthGraphicalCulture = 0x0u;
        inline constexpr std::uint32_t kOffsetMaleNames = 0x140u;
        inline constexpr std::uint32_t kWidthMaleNames = 0x18u;
        inline constexpr std::uint32_t kOffsetFemaleNames = 0x158u;
        inline constexpr std::uint32_t kWidthFemaleNames = 0x18u;
        inline constexpr std::uint32_t kOffsetReligiousClothingHead = 0x170u;
        inline constexpr std::uint32_t kWidthReligiousClothingHead = 0x4u;
        inline constexpr std::uint32_t kOffsetReligiousClothingPriest = 0x174u;
        inline constexpr std::uint32_t kWidthReligiousClothingPriest = 0x4u;
        inline constexpr std::uint32_t kOffsetAiConvertSameGroup = 0x1a0u;
        inline constexpr std::uint32_t kWidthAiConvertSameGroup = 0x4u;
        inline constexpr std::uint32_t kOffsetAiConvertOtherGroup = 0x1a4u;
        inline constexpr std::uint32_t kWidthAiConvertOtherGroup = 0x4u;
        inline constexpr std::uint32_t kOffsetInterfaceSkin = 0x1b0u;
        inline constexpr std::uint32_t kWidthInterfaceSkin = 0x18u;
        inline constexpr std::uint32_t kOffsetMergeRepublicInterface = 0x1c8u;
        inline constexpr std::uint32_t kWidthMergeRepublicInterface = 0x1u;
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "crusade_cb", "CrusadeCb", 0x88u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x140993A20#L202-L205" },
            { "piety_name", "PietyName", 0xa8u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "PIETY", "0x140993A20#L85-L97; 0x140992C90#L60-L64" },
            { "alternate_start", "AlternateStart", 0xc8u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140993A20#L66-L69; 0x140992C90#L98-L100" },
            { "playable", "Playable", 0x12eu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140993A20#L198-L201" },
            { "ai_peaceful", "AiPeaceful", 0x12fu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140993A20#L58-L61" },
            { "has_coa_on_barony_only", "HasCoaOnBaronyOnly", 0x134u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140993A20#L100-L103" },
            { "has_heir_designation", "HasHeirDesignation", 0x135u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140993A20#L38-L41" },
            { "hostile_within_group", "HostileWithinGroup", 0x136u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140993A20#L35-L37" },
            { "ai_fabricate_claims", "AiFabricateClaims", 0x137u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140993A20#L62-L65" },
            { "graphical_culture", "GraphicalCulture", 0x138u, 0x0u, 0x0u, Ck2NetValueType::GraphicalCultureRef, kMod, Ck2NetStatus::Proved, "graphical-culture-single", "", "", "0x140993A20#L128-L150" },
            { "male_names", "MaleNames", 0x140u, 0x18u, 0x0u, Ck2NetValueType::LocKeyList, kMod, Ck2NetStatus::Proved, "engine-string-list", "", "", "0x140993A20#L152-L173" },
            { "female_names", "FemaleNames", 0x158u, 0x18u, 0x0u, Ck2NetValueType::LocKeyList, kMod, Ck2NetStatus::Proved, "engine-string-list", "", "", "0x140993A20#L174-L197" },
            { "religious_clothing_head", "ReligiousClothingHead", 0x170u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140993A20#L210-L213" },
            { "religious_clothing_priest", "ReligiousClothingPriest", 0x174u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140993A20#L206-L209" },
            { "ai_convert_same_group", "AiConvertSameGroup", 0x1a0u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "3", "0x140993A20#L42-L49; 0x140992C90#L106-L108" },
            { "ai_convert_other_group", "AiConvertOtherGroup", 0x1a4u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "3", "0x140993A20#L50-L58; 0x140992C90#L107-L108" },
            { "interface_skin", "InterfaceSkin", 0x1b0u, 0x18u, 0x0u, Ck2NetValueType::LocKeyList, kMod, Ck2NetStatus::Proved, "engine-string-list", "", "", "0x140993A20#L70-L73" },
            { "merge_republic_interface", "MergeRepublicInterface", 0x1c8u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140993A20#L74-L76" },
        };
        inline constexpr std::uint32_t kFieldCount = 18u;

        static_assert(sizeof(kFields) / sizeof(kFields[0]) == kFieldCount, "field table length does not match kFieldCount");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");
        static_assert(IsValidFieldWidth(kWidthCrusadeCb), "crusade_cb has an invalid width");
        static_assert(kOffsetCrusadeCb + kWidthCrusadeCb <= kSize, "crusade_cb exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthPietyName), "piety_name has an invalid width");
        static_assert(kOffsetPietyName + kWidthPietyName <= kSize, "piety_name exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAlternateStart), "alternate_start has an invalid width");
        static_assert(IsValidFieldWidth(kWidthPlayable), "playable has an invalid width");
        static_assert(kOffsetPlayable + kWidthPlayable <= kSize, "playable exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAiPeaceful), "ai_peaceful has an invalid width");
        static_assert(kOffsetAiPeaceful + kWidthAiPeaceful <= kSize, "ai_peaceful exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthHasCoaOnBaronyOnly), "has_coa_on_barony_only has an invalid width");
        static_assert(kOffsetHasCoaOnBaronyOnly + kWidthHasCoaOnBaronyOnly <= kSize, "has_coa_on_barony_only exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthHasHeirDesignation), "has_heir_designation has an invalid width");
        static_assert(kOffsetHasHeirDesignation + kWidthHasHeirDesignation <= kSize, "has_heir_designation exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthHostileWithinGroup), "hostile_within_group has an invalid width");
        static_assert(kOffsetHostileWithinGroup + kWidthHostileWithinGroup <= kSize, "hostile_within_group exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAiFabricateClaims), "ai_fabricate_claims has an invalid width");
        static_assert(kOffsetAiFabricateClaims + kWidthAiFabricateClaims <= kSize, "ai_fabricate_claims exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthGraphicalCulture), "graphical_culture has an invalid width");
        static_assert(IsValidFieldWidth(kWidthMaleNames), "male_names has an invalid width");
        static_assert(kOffsetMaleNames + kWidthMaleNames <= kSize, "male_names exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthFemaleNames), "female_names has an invalid width");
        static_assert(kOffsetFemaleNames + kWidthFemaleNames <= kSize, "female_names exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthReligiousClothingHead), "religious_clothing_head has an invalid width");
        static_assert(kOffsetReligiousClothingHead + kWidthReligiousClothingHead <= kSize, "religious_clothing_head exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthReligiousClothingPriest), "religious_clothing_priest has an invalid width");
        static_assert(kOffsetReligiousClothingPriest + kWidthReligiousClothingPriest <= kSize, "religious_clothing_priest exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAiConvertSameGroup), "ai_convert_same_group has an invalid width");
        static_assert(kOffsetAiConvertSameGroup + kWidthAiConvertSameGroup <= kSize, "ai_convert_same_group exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAiConvertOtherGroup), "ai_convert_other_group has an invalid width");
        static_assert(kOffsetAiConvertOtherGroup + kWidthAiConvertOtherGroup <= kSize, "ai_convert_other_group exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthInterfaceSkin), "interface_skin has an invalid width");
        static_assert(kOffsetInterfaceSkin + kWidthInterfaceSkin <= kSize, "interface_skin exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthMergeRepublicInterface), "merge_republic_interface has an invalid width");
        static_assert(kOffsetMergeRepublicInterface + kWidthMergeRepublicInterface <= kSize, "merge_republic_interface exceeds kSize");

        inline constexpr Ck2NetKindDesc kKind = {
            "religion_group",
            "religions",
            kLoaderId,
            kWrapper,
            kDirIndex,
            Ck2NetShape::D,
            Ck2NetNest::None,
            kSize,
            kCtorId,
            kPrepareId,
            kFinaliseId,
            Ck2NetScope::None,
            { kRegistryRva, 0x1u, 0x0u, 0x0u, 0x4u, 0x8u, 0x10u, 0x18u, 0x20u },
            { Ck2NetInsert::Vector, kInsertId, kPushId },
            Ck2NetIdRule::None,
            kIdField,
            kIdWidth,
            kIdVector,
            Ck2NetIdScan::None,
            kNameOffset,
            Ck2NetSave::Name,
            Ck2NetAfterInsert::None,
            kFields,
            kFieldCount,
            "",
            Ck2NetStatus::Proved,
            "$name",
            { "", kParentCreateId, "", kParentField },
            Ck2NetFind::NameScan,
            kFindId,
        };
    }

    namespace religion_modifier
    {
        inline constexpr Ck2NetId kLoaderId = 0x3d31u;
        inline constexpr Ck2NetWrapper kWrapper = Ck2NetWrapper::W4;
        inline constexpr std::uint32_t kDirIndex = 0x21u;
        inline constexpr Ck2NetId kCtorId = 0x3d21u;
        inline constexpr Ck2NetId kPrepareId = 0u;
        inline constexpr Ck2NetId kInsertId = 0x1115u;
        inline constexpr Ck2NetId kPushId = 0xa96u;
        inline constexpr Ck2NetId kFinaliseId = 0u;
        inline constexpr std::uint32_t kSize = 0x70u;
        inline constexpr std::uint32_t kRegistryRva = 0x1667390u;
        inline constexpr std::uint32_t kNameOffset = 0x10u;
        inline constexpr std::uint32_t kIdField = 0x50u;
        inline constexpr std::uint32_t kIdWidth = 0x4u;
        inline constexpr std::uint32_t kIdVector = 0x0u;
        inline constexpr Ck2NetId kParentCreateId = 0u;
        inline constexpr std::uint32_t kParentField = 0x0u;
        inline constexpr Ck2NetId kFindId = 0x1116u;

        inline constexpr std::uint32_t kOffsetAuthority = 0x54u;
        inline constexpr std::uint32_t kWidthAuthority = 0x0u;
        inline constexpr std::uint32_t kOffsetOpinion = 0x54u;
        inline constexpr std::uint32_t kWidthOpinion = 0x4u;
        inline constexpr std::uint32_t kOffsetMonths = 0x58u;
        inline constexpr std::uint32_t kWidthMonths = 0x4u;
        inline constexpr std::uint32_t kOffsetYears = 0x58u;
        inline constexpr std::uint32_t kWidthYears = 0x0u;
        inline constexpr std::uint32_t kOffsetPrisonReason = 0x5cu;
        inline constexpr std::uint32_t kWidthPrisonReason = 0x1u;
        inline constexpr std::uint32_t kOffsetRevokeReason = 0x5du;
        inline constexpr std::uint32_t kWidthRevokeReason = 0x1u;
        inline constexpr std::uint32_t kOffsetExecuteReason = 0x5eu;
        inline constexpr std::uint32_t kWidthExecuteReason = 0x1u;
        inline constexpr std::uint32_t kOffsetBanishReason = 0x5fu;
        inline constexpr std::uint32_t kWidthBanishReason = 0x1u;
        inline constexpr std::uint32_t kOffsetDivorceReason = 0x60u;
        inline constexpr std::uint32_t kWidthDivorceReason = 0x1u;
        inline constexpr std::uint32_t kOffsetInherit = 0x61u;
        inline constexpr std::uint32_t kWidthInherit = 0x1u;
        inline constexpr std::uint32_t kOffsetPreparingInvasion = 0x65u;
        inline constexpr std::uint32_t kWidthPreparingInvasion = 0x1u;
        inline constexpr std::uint32_t kOffsetPreparingToInvadeMe = 0x66u;
        inline constexpr std::uint32_t kWidthPreparingToInvadeMe = 0x1u;
        inline constexpr std::uint32_t kOffsetPreparingAdventureAgainstMe = 0x67u;
        inline constexpr std::uint32_t kWidthPreparingAdventureAgainstMe = 0x1u;
        inline constexpr std::uint32_t kOffsetEnemy = 0x68u;
        inline constexpr std::uint32_t kWidthEnemy = 0x1u;
        inline constexpr std::uint32_t kOffsetCrime = 0x69u;
        inline constexpr std::uint32_t kWidthCrime = 0x1u;
        inline constexpr std::uint32_t kOffsetDisableNonAggressionPacts = 0x6au;
        inline constexpr std::uint32_t kWidthDisableNonAggressionPacts = 0x1u;
        inline constexpr std::uint32_t kOffsetNonAggressionPact = 0x6bu;
        inline constexpr std::uint32_t kWidthNonAggressionPact = 0x1u;
        inline constexpr std::uint32_t kOffsetDecay = 0x6cu;
        inline constexpr std::uint32_t kWidthDecay = 0x1u;
        inline constexpr std::uint32_t kOffsetStacking = 0x6du;
        inline constexpr std::uint32_t kWidthStacking = 0x1u;
        inline constexpr std::uint32_t kOffsetObedient = 0x6eu;
        inline constexpr std::uint32_t kWidthObedient = 0x1u;
        inline constexpr std::uint32_t kOffsetNonInterference = 0x6fu;
        inline constexpr std::uint32_t kWidthNonInterference = 0x1u;
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "authority", "Authority", 0x54u, 0x0u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "int32-alias", "", "", "0x1408B1130#L31-L33" },
            { "opinion", "Opinion", 0x54u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x1408B1130#L31-L33" },
            { "months", "Months", 0x58u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "-1", "0x1408B1130#L20-L23" },
            { "years", "Years", 0x58u, 0x0u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "years-alias", "", "", "0x1408B1130#L24-L29" },
            { "prison_reason", "PrisonReason", 0x5cu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1408B1130#L42-L44" },
            { "revoke_reason", "RevokeReason", 0x5du, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1408B1130#L45-L47" },
            { "execute_reason", "ExecuteReason", 0x5eu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1408B1130#L52-L54" },
            { "banish_reason", "BanishReason", 0x5fu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1408B1130#L48-L50" },
            { "divorce_reason", "DivorceReason", 0x60u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1408B1130#L66-L68" },
            { "inherit", "Inherit", 0x61u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1408B1130#L30-L39" },
            { "preparing_invasion", "PreparingInvasion", 0x65u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1408B1130#L12-L14" },
            { "preparing_to_invade_me", "PreparingToInvadeMe", 0x66u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1408B1130#L60-L62" },
            { "preparing_adventure_against_me", "PreparingAdventureAgainstMe", 0x67u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1408B1130#L63-L65" },
            { "enemy", "Enemy", 0x68u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1408B1130#L15-L17" },
            { "crime", "Crime", 0x69u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1408B1130#L69-L71" },
            { "disable_non_aggression_pacts", "DisableNonAggressionPacts", 0x6au, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1408B1130#L57-L59" },
            { "non_aggression_pact", "NonAggressionPact", 0x6bu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1408B1130#L77-L79" },
            { "decay", "Decay", 0x6cu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1408B1130#L80-L82" },
            { "stacking", "Stacking", 0x6du, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x1408B1130#L73-L75" },
            { "obedient", "Obedient", 0x6eu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1408B1130#L83-L85" },
            { "non_interference", "NonInterference", 0x6fu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1408B1130#L87-L89" },
        };
        inline constexpr std::uint32_t kFieldCount = 21u;

        static_assert(sizeof(kFields) / sizeof(kFields[0]) == kFieldCount, "field table length does not match kFieldCount");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");
        static_assert(kIdField + kIdWidth <= kSize, "the ordinal runs past kSize");
        static_assert(IsValidFieldWidth(kWidthAuthority), "authority has an invalid width");
        static_assert(IsValidFieldWidth(kWidthOpinion), "opinion has an invalid width");
        static_assert(kOffsetOpinion + kWidthOpinion <= kSize, "opinion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthMonths), "months has an invalid width");
        static_assert(kOffsetMonths + kWidthMonths <= kSize, "months exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthYears), "years has an invalid width");
        static_assert(IsValidFieldWidth(kWidthPrisonReason), "prison_reason has an invalid width");
        static_assert(kOffsetPrisonReason + kWidthPrisonReason <= kSize, "prison_reason exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthRevokeReason), "revoke_reason has an invalid width");
        static_assert(kOffsetRevokeReason + kWidthRevokeReason <= kSize, "revoke_reason exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthExecuteReason), "execute_reason has an invalid width");
        static_assert(kOffsetExecuteReason + kWidthExecuteReason <= kSize, "execute_reason exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthBanishReason), "banish_reason has an invalid width");
        static_assert(kOffsetBanishReason + kWidthBanishReason <= kSize, "banish_reason exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthDivorceReason), "divorce_reason has an invalid width");
        static_assert(kOffsetDivorceReason + kWidthDivorceReason <= kSize, "divorce_reason exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthInherit), "inherit has an invalid width");
        static_assert(kOffsetInherit + kWidthInherit <= kSize, "inherit exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthPreparingInvasion), "preparing_invasion has an invalid width");
        static_assert(kOffsetPreparingInvasion + kWidthPreparingInvasion <= kSize, "preparing_invasion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthPreparingToInvadeMe), "preparing_to_invade_me has an invalid width");
        static_assert(kOffsetPreparingToInvadeMe + kWidthPreparingToInvadeMe <= kSize, "preparing_to_invade_me exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthPreparingAdventureAgainstMe), "preparing_adventure_against_me has an invalid width");
        static_assert(kOffsetPreparingAdventureAgainstMe + kWidthPreparingAdventureAgainstMe <= kSize, "preparing_adventure_against_me exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthEnemy), "enemy has an invalid width");
        static_assert(kOffsetEnemy + kWidthEnemy <= kSize, "enemy exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCrime), "crime has an invalid width");
        static_assert(kOffsetCrime + kWidthCrime <= kSize, "crime exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthDisableNonAggressionPacts), "disable_non_aggression_pacts has an invalid width");
        static_assert(kOffsetDisableNonAggressionPacts + kWidthDisableNonAggressionPacts <= kSize, "disable_non_aggression_pacts exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthNonAggressionPact), "non_aggression_pact has an invalid width");
        static_assert(kOffsetNonAggressionPact + kWidthNonAggressionPact <= kSize, "non_aggression_pact exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthDecay), "decay has an invalid width");
        static_assert(kOffsetDecay + kWidthDecay <= kSize, "decay exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthStacking), "stacking has an invalid width");
        static_assert(kOffsetStacking + kWidthStacking <= kSize, "stacking exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthObedient), "obedient has an invalid width");
        static_assert(kOffsetObedient + kWidthObedient <= kSize, "obedient exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthNonInterference), "non_interference has an invalid width");
        static_assert(kOffsetNonInterference + kWidthNonInterference <= kSize, "non_interference exceeds kSize");

        inline constexpr Ck2NetKindDesc kKind = {
            "religion_modifier",
            "religion_modifiers",
            kLoaderId,
            kWrapper,
            kDirIndex,
            Ck2NetShape::A1,
            Ck2NetNest::None,
            kSize,
            kCtorId,
            kPrepareId,
            kFinaliseId,
            Ck2NetScope::None,
            { kRegistryRva, 0x1u, 0x268u, 0x0u, 0x4u, 0x8u, 0x10u, 0x18u, 0x20u },
            { Ck2NetInsert::HashVector, kInsertId, kPushId },
            Ck2NetIdRule::NextOrdinal,
            kIdField,
            kIdWidth,
            kIdVector,
            Ck2NetIdScan::Vector,
            kNameOffset,
            Ck2NetSave::None,
            Ck2NetAfterInsert::None,
            kFields,
            kFieldCount,
            "",
            Ck2NetStatus::Proved,
            "$name,$ordinal",
            { "", kParentCreateId, "", kParentField },
            Ck2NetFind::NameHash,
            kFindId,
        };
    }

    namespace retinue_subunit
    {
        inline constexpr Ck2NetId kLoaderId = 0x42d3u;
        inline constexpr Ck2NetWrapper kWrapper = Ck2NetWrapper::W4;
        inline constexpr std::uint32_t kDirIndex = 0x1eu;
        inline constexpr Ck2NetId kCtorId = 0x42c7u;
        inline constexpr Ck2NetId kPrepareId = 0u;
        inline constexpr Ck2NetId kInsertId = 0x0u;
        inline constexpr Ck2NetId kPushId = 0xa96u;
        inline constexpr Ck2NetId kFinaliseId = 0u;
        inline constexpr std::uint32_t kSize = 0x4e0u;
        inline constexpr std::uint32_t kRegistryRva = 0x1667448u;
        inline constexpr std::uint32_t kNameOffset = 0x10u;
        inline constexpr std::uint32_t kIdField = 0x0u;
        inline constexpr std::uint32_t kIdWidth = 0x4u;
        inline constexpr std::uint32_t kIdVector = 0x0u;
        inline constexpr Ck2NetId kParentCreateId = 0u;
        inline constexpr std::uint32_t kParentField = 0x0u;
        inline constexpr Ck2NetId kFindId = 0x42d4u;

        inline constexpr std::uint32_t kOffsetFirstType = 0x30u;
        inline constexpr std::uint32_t kWidthFirstType = 0x4u;
        inline constexpr std::uint32_t kOffsetSecondType = 0x34u;
        inline constexpr std::uint32_t kWidthSecondType = 0x4u;
        inline constexpr std::uint32_t kOffsetFirstAmount = 0x38u;
        inline constexpr std::uint32_t kWidthFirstAmount = 0x4u;
        inline constexpr std::uint32_t kOffsetSecondAmount = 0x3cu;
        inline constexpr std::uint32_t kWidthSecondAmount = 0x4u;
        inline constexpr std::uint32_t kOffsetSpecialTroops = 0x40u;
        inline constexpr std::uint32_t kWidthSpecialTroops = 0x8u;
        inline constexpr std::uint32_t kOffsetPotential = 0x468u;
        inline constexpr std::uint32_t kWidthPotential = 0x0u;
        inline constexpr std::uint32_t kOffsetHireCost = 0x4c8u;
        inline constexpr std::uint32_t kWidthHireCost = 0x8u;
        inline constexpr std::uint32_t kOffsetMaintenanceMultiplier = 0x4d0u;
        inline constexpr std::uint32_t kWidthMaintenanceMultiplier = 0x8u;
        inline constexpr std::uint32_t kOffsetCostsPiety = 0x4d8u;
        inline constexpr std::uint32_t kWidthCostsPiety = 0x0u;
        inline constexpr std::uint32_t kOffsetCostsPrestige = 0x4d8u;
        inline constexpr std::uint32_t kWidthCostsPrestige = 0x0u;
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "first_type", "FirstType", 0x30u, 0x4u, 0x0u, Ck2NetValueType::Enum, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1409D1CC0#L38-L45" },
            { "second_type", "SecondType", 0x34u, 0x4u, 0x0u, Ck2NetValueType::Enum, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1409D1CC0#L46-L53" },
            { "first_amount", "FirstAmount", 0x38u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1409D1CC0#L54-L57" },
            { "second_amount", "SecondAmount", 0x3cu, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x1409D1CC0#L22-L29" },
            { "special_troops", "SpecialTroops", 0x40u, 0x8u, 0x0u, Ck2NetValueType::SpecialTroopName, kMod | kCreateOnly, Ck2NetStatus::Proved, "special-troop-name", "", "", "0x1409D1CC0#L60-L101" },
            { "potential", "Potential", 0x468u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x1409D1CC0#L34-L37; 0x1409D1AE0#L43-L44" },
            { "hire_cost", "HireCost", 0x4c8u, 0x8u, 0x0u, Ck2NetValueType::Int64, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x1409D1CC0#L107-L109" },
            { "maintenance_multiplier", "MaintenanceMultiplier", 0x4d0u, 0x8u, 0x0u, Ck2NetValueType::Int64, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x1409D1CC0#L103-L105" },
            { "costs_piety", "CostsPiety", 0x4d8u, 0x0u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "cost-flag", "", "0", "0x1409D1CC0#L111-L125" },
            { "costs_prestige", "CostsPrestige", 0x4d8u, 0x0u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "cost-flag", "", "0", "0x1409D1CC0#L111-L125" },
        };
        inline constexpr std::uint32_t kFieldCount = 10u;

        static_assert(sizeof(kFields) / sizeof(kFields[0]) == kFieldCount, "field table length does not match kFieldCount");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");
        static_assert(IsValidFieldWidth(kWidthFirstType), "first_type has an invalid width");
        static_assert(kOffsetFirstType + kWidthFirstType <= kSize, "first_type exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthSecondType), "second_type has an invalid width");
        static_assert(kOffsetSecondType + kWidthSecondType <= kSize, "second_type exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthFirstAmount), "first_amount has an invalid width");
        static_assert(kOffsetFirstAmount + kWidthFirstAmount <= kSize, "first_amount exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthSecondAmount), "second_amount has an invalid width");
        static_assert(kOffsetSecondAmount + kWidthSecondAmount <= kSize, "second_amount exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthSpecialTroops), "special_troops has an invalid width");
        static_assert(kOffsetSpecialTroops + kWidthSpecialTroops <= kSize, "special_troops exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthPotential), "potential has an invalid width");
        static_assert(IsValidFieldWidth(kWidthHireCost), "hire_cost has an invalid width");
        static_assert(kOffsetHireCost + kWidthHireCost <= kSize, "hire_cost exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthMaintenanceMultiplier), "maintenance_multiplier has an invalid width");
        static_assert(kOffsetMaintenanceMultiplier + kWidthMaintenanceMultiplier <= kSize, "maintenance_multiplier exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCostsPiety), "costs_piety has an invalid width");
        static_assert(IsValidFieldWidth(kWidthCostsPrestige), "costs_prestige has an invalid width");

        inline constexpr Ck2NetKindDesc kKind = {
            "retinue_subunit",
            "retinue_subunits",
            kLoaderId,
            kWrapper,
            kDirIndex,
            Ck2NetShape::A2,
            Ck2NetNest::None,
            kSize,
            kCtorId,
            kPrepareId,
            kFinaliseId,
            Ck2NetScope::None,
            { kRegistryRva, 0x1u, 0x0u, 0x0u, 0x0u, 0x0u, 0x0u, 0x8u, 0x10u },
            { Ck2NetInsert::Vector, kInsertId, kPushId },
            Ck2NetIdRule::None,
            kIdField,
            kIdWidth,
            kIdVector,
            Ck2NetIdScan::None,
            kNameOffset,
            Ck2NetSave::Name,
            Ck2NetAfterInsert::ParseVtable3,
            kFields,
            kFieldCount,
            "",
            Ck2NetStatus::Proved,
            "$name",
            { "", kParentCreateId, "", kParentField },
            Ck2NetFind::NameScan,
            kFindId,
        };
    }

    namespace succession_voting
    {
        inline constexpr Ck2NetId kLoaderId = 0x452cu;
        inline constexpr Ck2NetWrapper kWrapper = Ck2NetWrapper::W3;
        inline constexpr std::uint32_t kDirIndex = 0x49u;
        inline constexpr Ck2NetId kCtorId = 0x4527u;
        inline constexpr Ck2NetId kPrepareId = 0u;
        inline constexpr Ck2NetId kInsertId = 0u;
        inline constexpr Ck2NetId kPushId = 0xa96u;
        inline constexpr Ck2NetId kFinaliseId = 0u;
        inline constexpr std::uint32_t kSize = 0x248u;
        inline constexpr std::uint32_t kRegistryRva = 0x16674f0u;
        inline constexpr std::uint32_t kNameOffset = 0x0u;
        inline constexpr std::uint32_t kIdField = 0x10u;
        inline constexpr std::uint32_t kIdWidth = 0x4u;
        inline constexpr std::uint32_t kIdVector = 0x0u;
        inline constexpr Ck2NetId kParentCreateId = 0u;
        inline constexpr std::uint32_t kParentField = 0x0u;
        inline constexpr Ck2NetId kFindId = 0x452du;

        inline constexpr std::uint32_t kOffsetMaxAmount = 0x138u;
        inline constexpr std::uint32_t kWidthMaxAmount = 0x4u;
        inline constexpr std::uint32_t kOffsetCandidateTrigger = 0x1e8u;
        inline constexpr std::uint32_t kWidthCandidateTrigger = 0x0u;
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "max_amount", "MaxAmount", 0x138u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0x7fffffff", "0x140A2E8B0#L10-L13; 0x140A2DBE0#L21" },
            { "candidate_trigger", "CandidateTrigger", 0x1e8u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140A2E3E0#L141-L147; 0x140A2DBE0#L28-L29" },
        };
        inline constexpr std::uint32_t kFieldCount = 2u;

        static_assert(sizeof(kFields) / sizeof(kFields[0]) == kFieldCount, "field table length does not match kFieldCount");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");
        static_assert(kIdField + kIdWidth <= kSize, "the ordinal runs past kSize");
        static_assert(IsValidFieldWidth(kWidthMaxAmount), "max_amount has an invalid width");
        static_assert(kOffsetMaxAmount + kWidthMaxAmount <= kSize, "max_amount exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCandidateTrigger), "candidate_trigger has an invalid width");

        inline constexpr Ck2NetKindDesc kKind = {
            "succession_voting",
            "succession_voting",
            kLoaderId,
            kWrapper,
            kDirIndex,
            Ck2NetShape::A1,
            Ck2NetNest::None,
            kSize,
            kCtorId,
            kPrepareId,
            kFinaliseId,
            Ck2NetScope::None,
            { kRegistryRva, 0x1u, 0x0u, 0x18u, 0x1cu, 0x20u, 0x0u, 0x8u, 0x10u },
            { Ck2NetInsert::TokenHashVector, kInsertId, kPushId },
            Ck2NetIdRule::None,
            kIdField,
            kIdWidth,
            kIdVector,
            Ck2NetIdScan::None,
            kNameOffset,
            Ck2NetSave::None,
            Ck2NetAfterInsert::None,
            kFields,
            kFieldCount,
            "",
            Ck2NetStatus::Proved,
            "$id",
            { "", kParentCreateId, "", kParentField },
            Ck2NetFind::TokenHash,
            kFindId,
        };
    }

    namespace trade_route
    {
        inline constexpr Ck2NetId kLoaderId = 0x47c5u;
        inline constexpr Ck2NetWrapper kWrapper = Ck2NetWrapper::W1;
        inline constexpr std::uint32_t kDirIndex = 0x25u;
        inline constexpr Ck2NetId kCtorId = 0x47afu;
        inline constexpr Ck2NetId kPrepareId = 0u;
        inline constexpr Ck2NetId kInsertId = 0x47cdu;
        inline constexpr Ck2NetId kPushId = 0xa96u;
        inline constexpr Ck2NetId kFinaliseId = 0u;
        inline constexpr std::uint32_t kSize = 0x880u;
        inline constexpr std::uint32_t kRegistryRva = 0x1667538u;
        inline constexpr std::uint32_t kNameOffset = 0x18u;
        inline constexpr std::uint32_t kIdField = 0x0u;
        inline constexpr std::uint32_t kIdWidth = 0x4u;
        inline constexpr std::uint32_t kIdVector = 0x0u;
        inline constexpr Ck2NetId kParentCreateId = 0u;
        inline constexpr std::uint32_t kParentField = 0x0u;
        inline constexpr Ck2NetId kFindId = 0x47ceu;

        inline constexpr std::uint32_t kOffsetWealth = 0x40u;
        inline constexpr std::uint32_t kWidthWealth = 0x4u;
        inline constexpr std::uint32_t kOffsetWealthChange = 0x44u;
        inline constexpr std::uint32_t kWidthWealthChange = 0x4u;
        inline constexpr std::uint32_t kOffsetMultiplier = 0x4cu;
        inline constexpr std::uint32_t kWidthMultiplier = 0x4u;
        inline constexpr std::uint32_t kOffsetPath = 0x780u;
        inline constexpr std::uint32_t kWidthPath = 0x18u;
        inline constexpr std::uint32_t kOffsetStart = 0x798u;
        inline constexpr std::uint32_t kWidthStart = 0x18u;
        inline constexpr std::uint32_t kOffsetTradePostDisplayTrigger = 0x818u;
        inline constexpr std::uint32_t kWidthTradePostDisplayTrigger = 0x0u;
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "wealth", "Wealth", 0x40u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140A9F130#L17-L19; 0x140A9ECE0#L43" },
            { "wealth_change", "WealthChange", 0x44u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140A9F130#L47-L49; 0x140A9ECE0#L74" },
            { "multiplier", "Multiplier", 0x4cu, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "1000", "0x140A9F130#L59-L61; 0x140A9ECE0#L73" },
            { "path", "Path", 0x780u, 0x18u, 0x0u, Ck2NetValueType::IntListList, kMod | kCreateOnly, Ck2NetStatus::Proved, "int-list-list", "", "", "0x140A9F130#L25-L45; 0x140156C30#L5-L49" },
            { "start", "Start", 0x798u, 0x18u, 0x0u, Ck2NetValueType::IntList, kMod | kCreateOnly, Ck2NetStatus::Proved, "int-list", "", "", "0x140A9F130#L21-L23; 0x1401708D0#L1" },
            { "trade_post_display_trigger", "TradePostDisplayTrigger", 0x818u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140A9F130#L63-L66; 0x140A9ECE0#L66-L67" },
        };
        inline constexpr std::uint32_t kFieldCount = 6u;

        static_assert(sizeof(kFields) / sizeof(kFields[0]) == kFieldCount, "field table length does not match kFieldCount");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");
        static_assert(IsValidFieldWidth(kWidthWealth), "wealth has an invalid width");
        static_assert(kOffsetWealth + kWidthWealth <= kSize, "wealth exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthWealthChange), "wealth_change has an invalid width");
        static_assert(kOffsetWealthChange + kWidthWealthChange <= kSize, "wealth_change exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthMultiplier), "multiplier has an invalid width");
        static_assert(kOffsetMultiplier + kWidthMultiplier <= kSize, "multiplier exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthPath), "path has an invalid width");
        static_assert(kOffsetPath + kWidthPath <= kSize, "path exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthStart), "start has an invalid width");
        static_assert(kOffsetStart + kWidthStart <= kSize, "start exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthTradePostDisplayTrigger), "trade_post_display_trigger has an invalid width");

        inline constexpr Ck2NetKindDesc kKind = {
            "trade_route",
            "trade_routes",
            kLoaderId,
            kWrapper,
            kDirIndex,
            Ck2NetShape::A1,
            Ck2NetNest::None,
            kSize,
            kCtorId,
            kPrepareId,
            kFinaliseId,
            Ck2NetScope::None,
            { kRegistryRva, 0x1u, 0x0u, 0x10u, 0x14u, 0x18u, 0x20u, 0x28u, 0x30u },
            { Ck2NetInsert::HashVector, kInsertId, kPushId },
            Ck2NetIdRule::None,
            kIdField,
            kIdWidth,
            kIdVector,
            Ck2NetIdScan::None,
            kNameOffset,
            Ck2NetSave::None,
            Ck2NetAfterInsert::ParseVtable3,
            kFields,
            kFieldCount,
            "",
            Ck2NetStatus::Proved,
            "$name",
            { "", kParentCreateId, "", kParentField },
            Ck2NetFind::NameHash,
            kFindId,
        };
    }

    namespace trait
    {
        inline constexpr Ck2NetId kLoaderId = 0x4805u;
        inline constexpr Ck2NetWrapper kWrapper = Ck2NetWrapper::W4;
        inline constexpr std::uint32_t kDirIndex = 0x11u;
        inline constexpr Ck2NetId kCtorId = 0x47dfu;
        inline constexpr Ck2NetId kPrepareId = 0u;
        inline constexpr Ck2NetId kInsertId = 0x480bu;
        inline constexpr Ck2NetId kPushId = 0xb54u;
        inline constexpr Ck2NetId kFinaliseId = 0x47f8u;
        inline constexpr std::uint32_t kSize = 0xfb0u;
        inline constexpr std::uint32_t kRegistryRva = 0x1667540u;
        inline constexpr std::uint32_t kNameOffset = 0x368u;
        inline constexpr std::uint32_t kIdField = 0xe8cu;
        inline constexpr std::uint32_t kIdWidth = 0x4u;
        inline constexpr std::uint32_t kIdVector = 0x0u;
        inline constexpr Ck2NetId kParentCreateId = 0u;
        inline constexpr std::uint32_t kParentField = 0x0u;
        inline constexpr Ck2NetId kFindId = 0x480cu;

        inline constexpr std::uint32_t kOffsetMaleInsult = 0x440u;
        inline constexpr std::uint32_t kWidthMaleInsult = 0x20u;
        inline constexpr std::uint32_t kOffsetMaleCompliment = 0x460u;
        inline constexpr std::uint32_t kWidthMaleCompliment = 0x20u;
        inline constexpr std::uint32_t kOffsetFemaleInsult = 0x480u;
        inline constexpr std::uint32_t kWidthFemaleInsult = 0x20u;
        inline constexpr std::uint32_t kOffsetFemaleCompliment = 0x4a0u;
        inline constexpr std::uint32_t kWidthFemaleCompliment = 0x20u;
        inline constexpr std::uint32_t kOffsetMaleInsultAdj = 0x4c0u;
        inline constexpr std::uint32_t kWidthMaleInsultAdj = 0x20u;
        inline constexpr std::uint32_t kOffsetMaleComplimentAdj = 0x4e0u;
        inline constexpr std::uint32_t kWidthMaleComplimentAdj = 0x20u;
        inline constexpr std::uint32_t kOffsetFemaleInsultAdj = 0x500u;
        inline constexpr std::uint32_t kWidthFemaleInsultAdj = 0x20u;
        inline constexpr std::uint32_t kOffsetChildComplimentAdj = 0x520u;
        inline constexpr std::uint32_t kWidthChildComplimentAdj = 0x0u;
        inline constexpr std::uint32_t kOffsetFemaleComplimentAdj = 0x520u;
        inline constexpr std::uint32_t kWidthFemaleComplimentAdj = 0x20u;
        inline constexpr std::uint32_t kOffsetChildInsult = 0x540u;
        inline constexpr std::uint32_t kWidthChildInsult = 0x20u;
        inline constexpr std::uint32_t kOffsetChildCompliment = 0x560u;
        inline constexpr std::uint32_t kWidthChildCompliment = 0x20u;
        inline constexpr std::uint32_t kOffsetChildInsultAdj = 0x580u;
        inline constexpr std::uint32_t kWidthChildInsultAdj = 0x20u;
        inline constexpr std::uint32_t kOffsetCombat = 0xe00u;
        inline constexpr std::uint32_t kWidthCombat = 0x4u;
        inline constexpr std::uint32_t kOffsetOpposites = 0xe08u;
        inline constexpr std::uint32_t kWidthOpposites = 0x0u;
        inline constexpr std::uint32_t kOffsetReligiousBranch = 0xe68u;
        inline constexpr std::uint32_t kWidthReligiousBranch = 0x20u;
        inline constexpr std::uint32_t kOffsetHidden = 0xe88u;
        inline constexpr std::uint32_t kWidthHidden = 0x4u;
        inline constexpr std::uint32_t kOffsetHiddenFromOthers = 0xe88u;
        inline constexpr std::uint32_t kWidthHiddenFromOthers = 0x0u;
        inline constexpr std::uint32_t kOffsetSameTraitVisibility = 0xe88u;
        inline constexpr std::uint32_t kWidthSameTraitVisibility = 0x0u;
        inline constexpr std::uint32_t kOffsetAiHonor = 0xe90u;
        inline constexpr std::uint32_t kWidthAiHonor = 0x4u;
        inline constexpr std::uint32_t kOffsetAiRationality = 0xe94u;
        inline constexpr std::uint32_t kWidthAiRationality = 0x4u;
        inline constexpr std::uint32_t kOffsetAiAmbition = 0xe98u;
        inline constexpr std::uint32_t kWidthAiAmbition = 0x4u;
        inline constexpr std::uint32_t kOffsetAiGreed = 0xe9cu;
        inline constexpr std::uint32_t kWidthAiGreed = 0x4u;
        inline constexpr std::uint32_t kOffsetAiZeal = 0xea0u;
        inline constexpr std::uint32_t kWidthAiZeal = 0x4u;
        inline constexpr std::uint32_t kOffsetChurchOpinion = 0xea4u;
        inline constexpr std::uint32_t kWidthChurchOpinion = 0x4u;
        inline constexpr std::uint32_t kOffsetSpouseOpinion = 0xea8u;
        inline constexpr std::uint32_t kWidthSpouseOpinion = 0x4u;
        inline constexpr std::uint32_t kOffsetSexAppealOpinion = 0xeacu;
        inline constexpr std::uint32_t kWidthSexAppealOpinion = 0x4u;
        inline constexpr std::uint32_t kOffsetVassalOpinion = 0xeb0u;
        inline constexpr std::uint32_t kWidthVassalOpinion = 0x4u;
        inline constexpr std::uint32_t kOffsetLiegeOpinion = 0xeb4u;
        inline constexpr std::uint32_t kWidthLiegeOpinion = 0x4u;
        inline constexpr std::uint32_t kOffsetInfidelOpinion = 0xeb8u;
        inline constexpr std::uint32_t kWidthInfidelOpinion = 0x4u;
        inline constexpr std::uint32_t kOffsetOppositeOpinion = 0xebcu;
        inline constexpr std::uint32_t kWidthOppositeOpinion = 0x4u;
        inline constexpr std::uint32_t kOffsetSameOpinion = 0xec0u;
        inline constexpr std::uint32_t kWidthSameOpinion = 0x4u;
        inline constexpr std::uint32_t kOffsetSameOpinionIfSameReligion = 0xec4u;
        inline constexpr std::uint32_t kWidthSameOpinionIfSameReligion = 0x4u;
        inline constexpr std::uint32_t kOffsetSameReligionOpinion = 0xec8u;
        inline constexpr std::uint32_t kWidthSameReligionOpinion = 0x4u;
        inline constexpr std::uint32_t kOffsetTwinOpinion = 0xeccu;
        inline constexpr std::uint32_t kWidthTwinOpinion = 0x4u;
        inline constexpr std::uint32_t kOffsetAmbitionOpinion = 0xed0u;
        inline constexpr std::uint32_t kWidthAmbitionOpinion = 0x4u;
        inline constexpr std::uint32_t kOffsetTribalOpinion = 0xed4u;
        inline constexpr std::uint32_t kWidthTribalOpinion = 0x4u;
        inline constexpr std::uint32_t kOffsetUnreformedTribalOpinion = 0xed8u;
        inline constexpr std::uint32_t kWidthUnreformedTribalOpinion = 0x4u;
        inline constexpr std::uint32_t kOffsetInheritChance = 0xedcu;
        inline constexpr std::uint32_t kWidthInheritChance = 0x4u;
        inline constexpr std::uint32_t kOffsetBothParentHasTraitInheritChance = 0xee0u;
        inline constexpr std::uint32_t kWidthBothParentHasTraitInheritChance = 0x4u;
        inline constexpr std::uint32_t kOffsetRulerDesignerCost = 0xee8u;
        inline constexpr std::uint32_t kWidthRulerDesignerCost = 0x4u;
        inline constexpr std::uint32_t kOffsetCustomizer = 0xeecu;
        inline constexpr std::uint32_t kWidthCustomizer = 0x1u;
        inline constexpr std::uint32_t kOffsetLeadershipTraits = 0xef0u;
        inline constexpr std::uint32_t kWidthLeadershipTraits = 0x4u;
        inline constexpr std::uint32_t kOffsetBirth = 0xef4u;
        inline constexpr std::uint32_t kWidthBirth = 0x4u;
        inline constexpr std::uint32_t kOffsetCasteTier = 0xef8u;
        inline constexpr std::uint32_t kWidthCasteTier = 0x4u;
        inline constexpr std::uint32_t kOffsetLifestyle = 0xf04u;
        inline constexpr std::uint32_t kWidthLifestyle = 0x1u;
        inline constexpr std::uint32_t kOffsetIsHealth = 0xf05u;
        inline constexpr std::uint32_t kWidthIsHealth = 0x1u;
        inline constexpr std::uint32_t kOffsetIsEpidemic = 0xf06u;
        inline constexpr std::uint32_t kWidthIsEpidemic = 0x1u;
        inline constexpr std::uint32_t kOffsetIsIllness = 0xf07u;
        inline constexpr std::uint32_t kWidthIsIllness = 0x1u;
        inline constexpr std::uint32_t kOffsetAgnatic = 0xf08u;
        inline constexpr std::uint32_t kWidthAgnatic = 0x1u;
        inline constexpr std::uint32_t kOffsetEnatic = 0xf09u;
        inline constexpr std::uint32_t kWidthEnatic = 0x1u;
        inline constexpr std::uint32_t kOffsetIncapacitating = 0xf0au;
        inline constexpr std::uint32_t kWidthIncapacitating = 0x1u;
        inline constexpr std::uint32_t kOffsetPilgrimage = 0xf0bu;
        inline constexpr std::uint32_t kWidthPilgrimage = 0x1u;
        inline constexpr std::uint32_t kOffsetInHiding = 0xf0cu;
        inline constexpr std::uint32_t kWidthInHiding = 0x1u;
        inline constexpr std::uint32_t kOffsetInbred = 0xf0du;
        inline constexpr std::uint32_t kWidthInbred = 0x1u;
        inline constexpr std::uint32_t kOffsetAttribute = 0xf10u;
        inline constexpr std::uint32_t kWidthAttribute = 0x4u;
        inline constexpr std::uint32_t kOffsetEducation = 0xf14u;
        inline constexpr std::uint32_t kWidthEducation = 0x1u;
        inline constexpr std::uint32_t kOffsetPersonality = 0xf15u;
        inline constexpr std::uint32_t kWidthPersonality = 0x1u;
        inline constexpr std::uint32_t kOffsetLeader = 0xf16u;
        inline constexpr std::uint32_t kWidthLeader = 0x1u;
        inline constexpr std::uint32_t kOffsetRandom = 0xf17u;
        inline constexpr std::uint32_t kWidthRandom = 0x1u;
        inline constexpr std::uint32_t kOffsetImmortal = 0xf18u;
        inline constexpr std::uint32_t kWidthImmortal = 0x1u;
        inline constexpr std::uint32_t kOffsetCached = 0xf22u;
        inline constexpr std::uint32_t kWidthCached = 0x1u;
        inline constexpr std::uint32_t kOffsetCannotMarry = 0xf26u;
        inline constexpr std::uint32_t kWidthCannotMarry = 0x1u;
        inline constexpr std::uint32_t kOffsetBlinding = 0xf27u;
        inline constexpr std::uint32_t kWidthBlinding = 0x1u;
        inline constexpr std::uint32_t kOffsetCannotInherit = 0xf28u;
        inline constexpr std::uint32_t kWidthCannotInherit = 0x1u;
        inline constexpr std::uint32_t kOffsetRebelInherited = 0xf29u;
        inline constexpr std::uint32_t kWidthRebelInherited = 0x1u;
        inline constexpr std::uint32_t kOffsetReligious = 0xf2au;
        inline constexpr std::uint32_t kWidthReligious = 0x1u;
        inline constexpr std::uint32_t kOffsetPreventDecadence = 0xf2bu;
        inline constexpr std::uint32_t kWidthPreventDecadence = 0x1u;
        inline constexpr std::uint32_t kOffsetChildhood = 0xf2du;
        inline constexpr std::uint32_t kWidthChildhood = 0x1u;
        inline constexpr std::uint32_t kOffsetCanHoldTitles = 0xf2eu;
        inline constexpr std::uint32_t kWidthCanHoldTitles = 0x1u;
        inline constexpr std::uint32_t kOffsetIsSymptom = 0xf30u;
        inline constexpr std::uint32_t kWidthIsSymptom = 0x1u;
        inline constexpr std::uint32_t kOffsetVice = 0xf31u;
        inline constexpr std::uint32_t kWidthVice = 0x1u;
        inline constexpr std::uint32_t kOffsetVirtue = 0xf32u;
        inline constexpr std::uint32_t kWidthVirtue = 0x1u;
        inline constexpr std::uint32_t kOffsetSuccessionGfx = 0xf33u;
        inline constexpr std::uint32_t kWidthSuccessionGfx = 0x1u;
        inline constexpr std::uint32_t kOffsetPotential = 0xf38u;
        inline constexpr std::uint32_t kWidthPotential = 0x0u;
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "male_insult", "MaleInsult", 0x440u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x140AA4C00#L629-L632" },
            { "male_compliment", "MaleCompliment", 0x460u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x140AA4C00#L633-L636" },
            { "female_insult", "FemaleInsult", 0x480u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x140AA4C00#L637-L640" },
            { "female_compliment", "FemaleCompliment", 0x4a0u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x140AA4C00#L641-L644" },
            { "male_insult_adj", "MaleInsultAdj", 0x4c0u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x140AA4C00#L645-L648" },
            { "male_compliment_adj", "MaleComplimentAdj", 0x4e0u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x140AA4C00#L649-L652" },
            { "female_insult_adj", "FemaleInsultAdj", 0x500u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x140AA4C00#L653-L656" },
            { "child_compliment_adj", "ChildComplimentAdj", 0x520u, 0x0u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "trait-string-alias", "", "", "0x140AA4C00#L694-L695" },
            { "female_compliment_adj", "FemaleComplimentAdj", 0x520u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x140AA4C00#L657-L661" },
            { "child_insult", "ChildInsult", 0x540u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x140AA4C00#L611-L614" },
            { "child_compliment", "ChildCompliment", 0x560u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x140AA4C00#L686-L689" },
            { "child_insult_adj", "ChildInsultAdj", 0x580u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x140AA4C00#L690-L692" },
            { "combat", "Combat", 0xe00u, 0x4u, 0x0u, Ck2NetValueType::Enum, kMod, Ck2NetStatus::Proved, "raw", "", "5", "0x140AA4C00#L347-L369" },
            { "opposites", "Opposites", 0xe08u, 0x0u, 0x0u, Ck2NetValueType::ActionList, kMod | kCreateOnly, Ck2NetStatus::Proved, "job-title-action-list", "", "", "0x140AA4C00#L75-L180" },
            { "religious_branch", "ReligiousBranch", 0xe68u, 0x20u, 0x0u, Ck2NetValueType::LocKey, kMod | kCreateOnly, Ck2NetStatus::Proved, "loc-key", "", "", "0x140AA4C00#L603-L606" },
            { "hidden", "Hidden", 0xe88u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140AA4C00#L541-L554" },
            { "hidden_from_others", "HiddenFromOthers", 0xe88u, 0x0u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "trait-visibility", "", "", "0x140AA4C00#L670-L684" },
            { "same_trait_visibility", "SameTraitVisibility", 0xe88u, 0x0u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "trait-visibility", "", "", "0x140AA4C00#L728-L742" },
            { "ai_honor", "AiHonor", 0xe90u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L462" },
            { "ai_rationality", "AiRationality", 0xe94u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L465" },
            { "ai_ambition", "AiAmbition", 0xe98u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L459" },
            { "ai_greed", "AiGreed", 0xe9cu, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L468" },
            { "ai_zeal", "AiZeal", 0xea0u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L456" },
            { "church_opinion", "ChurchOpinion", 0xea4u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L482" },
            { "spouse_opinion", "SpouseOpinion", 0xea8u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L497" },
            { "sex_appeal_opinion", "SexAppealOpinion", 0xeacu, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L512" },
            { "vassal_opinion", "VassalOpinion", 0xeb0u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L488" },
            { "liege_opinion", "LiegeOpinion", 0xeb4u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L485" },
            { "infidel_opinion", "InfidelOpinion", 0xeb8u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L491" },
            { "opposite_opinion", "OppositeOpinion", 0xebcu, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L494" },
            { "same_opinion", "SameOpinion", 0xec0u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L500" },
            { "same_opinion_if_same_religion", "SameOpinionIfSameReligion", 0xec4u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L503" },
            { "same_religion_opinion", "SameReligionOpinion", 0xec8u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L509" },
            { "twin_opinion", "TwinOpinion", 0xeccu, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L506" },
            { "ambition_opinion", "AmbitionOpinion", 0xed0u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L557" },
            { "tribal_opinion", "TribalOpinion", 0xed4u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L627" },
            { "unreformed_tribal_opinion", "UnreformedTribalOpinion", 0xed8u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L663" },
            { "inherit_chance", "InheritChance", 0xedcu, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod | kCreateOnly, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L590" },
            { "both_parent_has_trait_inherit_chance", "BothParentHasTraitInheritChance", 0xee0u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L706" },
            { "ruler_designer_cost", "RulerDesignerCost", 0xee8u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L526-L530" },
            { "customizer", "Customizer", 0xeecu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x140AA4C00#L560" },
            { "leadership_traits", "LeadershipTraits", 0xef0u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L538" },
            { "birth", "Birth", 0xef4u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L322-L327" },
            { "caste_tier", "CasteTier", 0xef8u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod | kCreateOnly, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L600" },
            { "lifestyle", "Lifestyle", 0xf04u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod | kCreateOnly, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L442" },
            { "is_health", "IsHealth", 0xf05u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod | kCreateOnly, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L449" },
            { "is_epidemic", "IsEpidemic", 0xf06u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod | kCreateOnly, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L515" },
            { "is_illness", "IsIllness", 0xf07u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L44-L51" },
            { "agnatic", "Agnatic", 0xf08u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L401" },
            { "enatic", "Enatic", 0xf09u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L475" },
            { "incapacitating", "Incapacitating", 0xf0au, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod | kCreateOnly, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L421" },
            { "pilgrimage", "Pilgrimage", 0xf0bu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod | kCreateOnly, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L428" },
            { "in_hiding", "InHiding", 0xf0cu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod | kCreateOnly, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L618" },
            { "inbred", "Inbred", 0xf0du, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod | kCreateOnly, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L329" },
            { "attribute", "Attribute", 0xf10u, 0x4u, 0x0u, Ck2NetValueType::Enum, kMod | kCreateOnly, Ck2NetStatus::Proved, "raw", "", "0", "0x140AA4C00#L409-L412" },
            { "education", "Education", 0xf14u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod | kCreateOnly, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L413" },
            { "personality", "Personality", 0xf15u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod | kCreateOnly, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L435" },
            { "leader", "Leader", 0xf16u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod | kCreateOnly, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L67" },
            { "random", "Random", 0xf17u, 0x1u, 0x0u, Ck2NetValueType::Int8, kMod | kCreateOnly, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L370-L385" },
            { "immortal", "Immortal", 0xf18u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod | kCreateOnly, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L566" },
            { "cached", "Cached", 0xf22u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod | kCreateOnly, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L387" },
            { "cannot_marry", "CannotMarry", 0xf26u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L574" },
            { "blinding", "Blinding", 0xf27u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L532" },
            { "cannot_inherit", "CannotInherit", 0xf28u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod | kCreateOnly, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L585" },
            { "rebel_inherited", "RebelInherited", 0xf29u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L593" },
            { "religious", "Religious", 0xf2au, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L391" },
            { "prevent_decadence", "PreventDecadence", 0xf2bu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L581" },
            { "childhood", "Childhood", 0xf2du, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod | kCreateOnly, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L698" },
            { "can_hold_titles", "CanHoldTitles", 0xf2eu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x140AA4C00#L708" },
            { "is_symptom", "IsSymptom", 0xf30u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod | kCreateOnly, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L711" },
            { "vice", "Vice", 0xf31u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L714" },
            { "virtue", "Virtue", 0xf32u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L717" },
            { "succession_gfx", "SuccessionGfx", 0xf33u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140AA4C00#L720" },
            { "potential", "Potential", 0xf38u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140AA4C00#L395-L397" },
        };
        inline constexpr std::uint32_t kFieldCount = 74u;

        static_assert(sizeof(kFields) / sizeof(kFields[0]) == kFieldCount, "field table length does not match kFieldCount");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");
        static_assert(kIdField + kIdWidth <= kSize, "the ordinal runs past kSize");
        static_assert(IsValidFieldWidth(kWidthMaleInsult), "male_insult has an invalid width");
        static_assert(kOffsetMaleInsult + kWidthMaleInsult <= kSize, "male_insult exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthMaleCompliment), "male_compliment has an invalid width");
        static_assert(kOffsetMaleCompliment + kWidthMaleCompliment <= kSize, "male_compliment exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthFemaleInsult), "female_insult has an invalid width");
        static_assert(kOffsetFemaleInsult + kWidthFemaleInsult <= kSize, "female_insult exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthFemaleCompliment), "female_compliment has an invalid width");
        static_assert(kOffsetFemaleCompliment + kWidthFemaleCompliment <= kSize, "female_compliment exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthMaleInsultAdj), "male_insult_adj has an invalid width");
        static_assert(kOffsetMaleInsultAdj + kWidthMaleInsultAdj <= kSize, "male_insult_adj exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthMaleComplimentAdj), "male_compliment_adj has an invalid width");
        static_assert(kOffsetMaleComplimentAdj + kWidthMaleComplimentAdj <= kSize, "male_compliment_adj exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthFemaleInsultAdj), "female_insult_adj has an invalid width");
        static_assert(kOffsetFemaleInsultAdj + kWidthFemaleInsultAdj <= kSize, "female_insult_adj exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthChildComplimentAdj), "child_compliment_adj has an invalid width");
        static_assert(IsValidFieldWidth(kWidthFemaleComplimentAdj), "female_compliment_adj has an invalid width");
        static_assert(kOffsetFemaleComplimentAdj + kWidthFemaleComplimentAdj <= kSize, "female_compliment_adj exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthChildInsult), "child_insult has an invalid width");
        static_assert(kOffsetChildInsult + kWidthChildInsult <= kSize, "child_insult exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthChildCompliment), "child_compliment has an invalid width");
        static_assert(kOffsetChildCompliment + kWidthChildCompliment <= kSize, "child_compliment exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthChildInsultAdj), "child_insult_adj has an invalid width");
        static_assert(kOffsetChildInsultAdj + kWidthChildInsultAdj <= kSize, "child_insult_adj exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCombat), "combat has an invalid width");
        static_assert(kOffsetCombat + kWidthCombat <= kSize, "combat exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthOpposites), "opposites has an invalid width");
        static_assert(IsValidFieldWidth(kWidthReligiousBranch), "religious_branch has an invalid width");
        static_assert(kOffsetReligiousBranch + kWidthReligiousBranch <= kSize, "religious_branch exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthHidden), "hidden has an invalid width");
        static_assert(kOffsetHidden + kWidthHidden <= kSize, "hidden exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthHiddenFromOthers), "hidden_from_others has an invalid width");
        static_assert(IsValidFieldWidth(kWidthSameTraitVisibility), "same_trait_visibility has an invalid width");
        static_assert(IsValidFieldWidth(kWidthAiHonor), "ai_honor has an invalid width");
        static_assert(kOffsetAiHonor + kWidthAiHonor <= kSize, "ai_honor exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAiRationality), "ai_rationality has an invalid width");
        static_assert(kOffsetAiRationality + kWidthAiRationality <= kSize, "ai_rationality exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAiAmbition), "ai_ambition has an invalid width");
        static_assert(kOffsetAiAmbition + kWidthAiAmbition <= kSize, "ai_ambition exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAiGreed), "ai_greed has an invalid width");
        static_assert(kOffsetAiGreed + kWidthAiGreed <= kSize, "ai_greed exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAiZeal), "ai_zeal has an invalid width");
        static_assert(kOffsetAiZeal + kWidthAiZeal <= kSize, "ai_zeal exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthChurchOpinion), "church_opinion has an invalid width");
        static_assert(kOffsetChurchOpinion + kWidthChurchOpinion <= kSize, "church_opinion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthSpouseOpinion), "spouse_opinion has an invalid width");
        static_assert(kOffsetSpouseOpinion + kWidthSpouseOpinion <= kSize, "spouse_opinion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthSexAppealOpinion), "sex_appeal_opinion has an invalid width");
        static_assert(kOffsetSexAppealOpinion + kWidthSexAppealOpinion <= kSize, "sex_appeal_opinion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthVassalOpinion), "vassal_opinion has an invalid width");
        static_assert(kOffsetVassalOpinion + kWidthVassalOpinion <= kSize, "vassal_opinion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthLiegeOpinion), "liege_opinion has an invalid width");
        static_assert(kOffsetLiegeOpinion + kWidthLiegeOpinion <= kSize, "liege_opinion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthInfidelOpinion), "infidel_opinion has an invalid width");
        static_assert(kOffsetInfidelOpinion + kWidthInfidelOpinion <= kSize, "infidel_opinion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthOppositeOpinion), "opposite_opinion has an invalid width");
        static_assert(kOffsetOppositeOpinion + kWidthOppositeOpinion <= kSize, "opposite_opinion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthSameOpinion), "same_opinion has an invalid width");
        static_assert(kOffsetSameOpinion + kWidthSameOpinion <= kSize, "same_opinion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthSameOpinionIfSameReligion), "same_opinion_if_same_religion has an invalid width");
        static_assert(kOffsetSameOpinionIfSameReligion + kWidthSameOpinionIfSameReligion <= kSize, "same_opinion_if_same_religion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthSameReligionOpinion), "same_religion_opinion has an invalid width");
        static_assert(kOffsetSameReligionOpinion + kWidthSameReligionOpinion <= kSize, "same_religion_opinion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthTwinOpinion), "twin_opinion has an invalid width");
        static_assert(kOffsetTwinOpinion + kWidthTwinOpinion <= kSize, "twin_opinion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAmbitionOpinion), "ambition_opinion has an invalid width");
        static_assert(kOffsetAmbitionOpinion + kWidthAmbitionOpinion <= kSize, "ambition_opinion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthTribalOpinion), "tribal_opinion has an invalid width");
        static_assert(kOffsetTribalOpinion + kWidthTribalOpinion <= kSize, "tribal_opinion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthUnreformedTribalOpinion), "unreformed_tribal_opinion has an invalid width");
        static_assert(kOffsetUnreformedTribalOpinion + kWidthUnreformedTribalOpinion <= kSize, "unreformed_tribal_opinion exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthInheritChance), "inherit_chance has an invalid width");
        static_assert(kOffsetInheritChance + kWidthInheritChance <= kSize, "inherit_chance exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthBothParentHasTraitInheritChance), "both_parent_has_trait_inherit_chance has an invalid width");
        static_assert(kOffsetBothParentHasTraitInheritChance + kWidthBothParentHasTraitInheritChance <= kSize, "both_parent_has_trait_inherit_chance exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthRulerDesignerCost), "ruler_designer_cost has an invalid width");
        static_assert(kOffsetRulerDesignerCost + kWidthRulerDesignerCost <= kSize, "ruler_designer_cost exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCustomizer), "customizer has an invalid width");
        static_assert(kOffsetCustomizer + kWidthCustomizer <= kSize, "customizer exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthLeadershipTraits), "leadership_traits has an invalid width");
        static_assert(kOffsetLeadershipTraits + kWidthLeadershipTraits <= kSize, "leadership_traits exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthBirth), "birth has an invalid width");
        static_assert(kOffsetBirth + kWidthBirth <= kSize, "birth exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCasteTier), "caste_tier has an invalid width");
        static_assert(kOffsetCasteTier + kWidthCasteTier <= kSize, "caste_tier exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthLifestyle), "lifestyle has an invalid width");
        static_assert(kOffsetLifestyle + kWidthLifestyle <= kSize, "lifestyle exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthIsHealth), "is_health has an invalid width");
        static_assert(kOffsetIsHealth + kWidthIsHealth <= kSize, "is_health exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthIsEpidemic), "is_epidemic has an invalid width");
        static_assert(kOffsetIsEpidemic + kWidthIsEpidemic <= kSize, "is_epidemic exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthIsIllness), "is_illness has an invalid width");
        static_assert(kOffsetIsIllness + kWidthIsIllness <= kSize, "is_illness exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAgnatic), "agnatic has an invalid width");
        static_assert(kOffsetAgnatic + kWidthAgnatic <= kSize, "agnatic exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthEnatic), "enatic has an invalid width");
        static_assert(kOffsetEnatic + kWidthEnatic <= kSize, "enatic exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthIncapacitating), "incapacitating has an invalid width");
        static_assert(kOffsetIncapacitating + kWidthIncapacitating <= kSize, "incapacitating exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthPilgrimage), "pilgrimage has an invalid width");
        static_assert(kOffsetPilgrimage + kWidthPilgrimage <= kSize, "pilgrimage exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthInHiding), "in_hiding has an invalid width");
        static_assert(kOffsetInHiding + kWidthInHiding <= kSize, "in_hiding exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthInbred), "inbred has an invalid width");
        static_assert(kOffsetInbred + kWidthInbred <= kSize, "inbred exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAttribute), "attribute has an invalid width");
        static_assert(kOffsetAttribute + kWidthAttribute <= kSize, "attribute exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthEducation), "education has an invalid width");
        static_assert(kOffsetEducation + kWidthEducation <= kSize, "education exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthPersonality), "personality has an invalid width");
        static_assert(kOffsetPersonality + kWidthPersonality <= kSize, "personality exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthLeader), "leader has an invalid width");
        static_assert(kOffsetLeader + kWidthLeader <= kSize, "leader exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthRandom), "random has an invalid width");
        static_assert(kOffsetRandom + kWidthRandom <= kSize, "random exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthImmortal), "immortal has an invalid width");
        static_assert(kOffsetImmortal + kWidthImmortal <= kSize, "immortal exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCached), "cached has an invalid width");
        static_assert(kOffsetCached + kWidthCached <= kSize, "cached exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCannotMarry), "cannot_marry has an invalid width");
        static_assert(kOffsetCannotMarry + kWidthCannotMarry <= kSize, "cannot_marry exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthBlinding), "blinding has an invalid width");
        static_assert(kOffsetBlinding + kWidthBlinding <= kSize, "blinding exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCannotInherit), "cannot_inherit has an invalid width");
        static_assert(kOffsetCannotInherit + kWidthCannotInherit <= kSize, "cannot_inherit exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthRebelInherited), "rebel_inherited has an invalid width");
        static_assert(kOffsetRebelInherited + kWidthRebelInherited <= kSize, "rebel_inherited exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthReligious), "religious has an invalid width");
        static_assert(kOffsetReligious + kWidthReligious <= kSize, "religious exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthPreventDecadence), "prevent_decadence has an invalid width");
        static_assert(kOffsetPreventDecadence + kWidthPreventDecadence <= kSize, "prevent_decadence exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthChildhood), "childhood has an invalid width");
        static_assert(kOffsetChildhood + kWidthChildhood <= kSize, "childhood exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthCanHoldTitles), "can_hold_titles has an invalid width");
        static_assert(kOffsetCanHoldTitles + kWidthCanHoldTitles <= kSize, "can_hold_titles exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthIsSymptom), "is_symptom has an invalid width");
        static_assert(kOffsetIsSymptom + kWidthIsSymptom <= kSize, "is_symptom exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthVice), "vice has an invalid width");
        static_assert(kOffsetVice + kWidthVice <= kSize, "vice exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthVirtue), "virtue has an invalid width");
        static_assert(kOffsetVirtue + kWidthVirtue <= kSize, "virtue exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthSuccessionGfx), "succession_gfx has an invalid width");
        static_assert(kOffsetSuccessionGfx + kWidthSuccessionGfx <= kSize, "succession_gfx exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthPotential), "potential has an invalid width");

        inline constexpr Ck2NetKindDesc kKind = {
            "trait",
            "traits",
            kLoaderId,
            kWrapper,
            kDirIndex,
            Ck2NetShape::C,
            Ck2NetNest::None,
            kSize,
            kCtorId,
            kPrepareId,
            kFinaliseId,
            Ck2NetScope::Object,
            { kRegistryRva, 0x1u, 0x0u, 0x0u, 0x4u, 0x8u, 0x10u, 0x18u, 0x20u },
            { Ck2NetInsert::HashVector, kInsertId, kPushId },
            Ck2NetIdRule::NextOrdinal,
            kIdField,
            kIdWidth,
            kIdVector,
            Ck2NetIdScan::Vector,
            kNameOffset,
            Ck2NetSave::Ordinal,
            Ck2NetAfterInsert::ParseVtable3,
            kFields,
            kFieldCount,
            "",
            Ck2NetStatus::Proved,
            "$name,$ordinal",
            { "", kParentCreateId, "", kParentField },
            Ck2NetFind::NameHash,
            kFindId,
        };
    }

    namespace wonder
    {
        inline constexpr Ck2NetId kLoaderId = 0x54f0u;
        inline constexpr Ck2NetWrapper kWrapper = Ck2NetWrapper::W3;
        inline constexpr std::uint32_t kDirIndex = 0x50u;
        inline constexpr Ck2NetId kCtorId = 0x547du;
        inline constexpr Ck2NetId kPrepareId = 0u;
        inline constexpr Ck2NetId kInsertId = 0x0u;
        inline constexpr Ck2NetId kPushId = 0xa96u;
        inline constexpr Ck2NetId kFinaliseId = 0u;
        inline constexpr std::uint32_t kSize = 0x280u;
        inline constexpr std::uint32_t kRegistryRva = 0x185a680u;
        inline constexpr std::uint32_t kNameOffset = 0x10u;
        inline constexpr std::uint32_t kIdField = 0x8u;
        inline constexpr std::uint32_t kIdWidth = 0x4u;
        inline constexpr std::uint32_t kIdVector = 0x0u;
        inline constexpr Ck2NetId kParentCreateId = 0u;
        inline constexpr std::uint32_t kParentField = 0x0u;
        inline constexpr Ck2NetId kFindId = 0u;

        inline constexpr std::uint32_t kOffsetStages = 0x40u;
        inline constexpr std::uint32_t kWidthStages = 0x0u;
        inline constexpr std::uint32_t kOffsetPotential = 0x58u;
        inline constexpr std::uint32_t kWidthPotential = 0x0u;
        inline constexpr std::uint32_t kOffsetAvailableUpgrades = 0xb8u;
        inline constexpr std::uint32_t kWidthAvailableUpgrades = 0x0u;
        inline constexpr std::uint32_t kOffsetPicture = 0xd0u;
        inline constexpr std::uint32_t kWidthPicture = 0x20u;
        inline constexpr std::uint32_t kOffsetModel = 0xf0u;
        inline constexpr std::uint32_t kWidthModel = 0x20u;
        inline constexpr std::uint32_t kOffsetFlags = 0x110u;
        inline constexpr std::uint32_t kWidthFlags = 0x0u;
        inline constexpr std::uint32_t kOffsetActive = 0x128u;
        inline constexpr std::uint32_t kWidthActive = 0x0u;
        inline constexpr std::uint32_t kOffsetAllowCoastal = 0x218u;
        inline constexpr std::uint32_t kWidthAllowCoastal = 0x1u;
        inline constexpr std::uint32_t kOffsetIsInWater = 0x219u;
        inline constexpr std::uint32_t kWidthIsInWater = 0x1u;
        inline constexpr std::uint32_t kOffsetAllowConstruction = 0x21au;
        inline constexpr std::uint32_t kWidthAllowConstruction = 0x1u;
        inline constexpr std::uint32_t kOffsetShowModel = 0x21bu;
        inline constexpr std::uint32_t kWidthShowModel = 0x1u;
        inline constexpr std::uint32_t kOffsetDefaultPictureStage = 0x21cu;
        inline constexpr std::uint32_t kWidthDefaultPictureStage = 0x4u;
        inline constexpr std::uint32_t kOffsetBackgroundOverrides = 0x220u;
        inline constexpr std::uint32_t kWidthBackgroundOverrides = 0x0u;
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "stage", "Stages", 0x40u, 0x0u, 0x0u, Ck2NetValueType::StageList, kMod | kCreateOnly, Ck2NetStatus::Proved, "stage-list", "", "", "0x140BF80E0#L173-L184; 0x140BF7C20#L45-L47" },
            { "potential", "Potential", 0x58u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140BF80E0#L74-L76; 0x140BF7C20#L48-L49" },
            { "available_upgrades", "AvailableUpgrades", 0xb8u, 0x0u, 0x0u, Ck2NetValueType::UpgradeRefList, kMod | kCreateOnly, Ck2NetStatus::Proved, "upgrade-ref-list", "", "", "0x140BF80E0#L186-L343; 0x140BF7C20#L50-L52" },
            { "picture", "Picture", 0xd0u, 0x20u, 0x0u, Ck2NetValueType::String, kMod, Ck2NetStatus::Proved, "engine-string", "", "", "0x140BF80E0#L78-L81; 0x140BF7C20#L53-L59" },
            { "model", "Model", 0xf0u, 0x20u, 0x0u, Ck2NetValueType::String, kMod, Ck2NetStatus::Proved, "engine-string", "", "wonder_generic", "0x140BF80E0#L491-L492; 0x140BF7C20#L60-L70" },
            { "flags", "Flags", 0x110u, 0x0u, 0x0u, Ck2NetValueType::TokenList, kMod | kCreateOnly, Ck2NetStatus::Proved, "token-list", "", "", "0x140BF80E0#L82-L165; 0x140BF7C20#L71-L77" },
            { "active", "Active", 0x128u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140BF80E0#L167-L169; 0x140BF7C20#L74-L75" },
            { "allow_coastal", "AllowCoastal", 0x218u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140BF80E0#L356-L358; 0x140BF7C20#L79" },
            { "is_in_water", "IsInWater", 0x219u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140BF80E0#L65-L71; 0x140BF7C20#L79" },
            { "allow_construction", "AllowConstruction", 0x21au, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x140BF80E0#L359-L364; 0x140BF7C20#L79" },
            { "show_model", "ShowModel", 0x21bu, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x140BF80E0#L365-L370; 0x140BF7C20#L79" },
            { "default_picture_stage", "DefaultPictureStage", 0x21cu, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "4", "0x140BF80E0#L350-L353; 0x140BF7C20#L80" },
            { "background_overrides", "BackgroundOverrides", 0x220u, 0x0u, 0x0u, Ck2NetValueType::StringMap, kMod | kCreateOnly, Ck2NetStatus::Proved, "string-map", "", "", "0x140BF80E0#L371-L490; 0x140C09260#L11-L21" },
        };
        inline constexpr std::uint32_t kFieldCount = 13u;

        static_assert(sizeof(kFields) / sizeof(kFields[0]) == kFieldCount, "field table length does not match kFieldCount");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");
        static_assert(kIdField + kIdWidth <= kSize, "the ordinal runs past kSize");
        static_assert(IsValidFieldWidth(kWidthStages), "stage has an invalid width");
        static_assert(IsValidFieldWidth(kWidthPotential), "potential has an invalid width");
        static_assert(IsValidFieldWidth(kWidthAvailableUpgrades), "available_upgrades has an invalid width");
        static_assert(IsValidFieldWidth(kWidthPicture), "picture has an invalid width");
        static_assert(kOffsetPicture + kWidthPicture <= kSize, "picture exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthModel), "model has an invalid width");
        static_assert(kOffsetModel + kWidthModel <= kSize, "model exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthFlags), "flags has an invalid width");
        static_assert(IsValidFieldWidth(kWidthActive), "active has an invalid width");
        static_assert(IsValidFieldWidth(kWidthAllowCoastal), "allow_coastal has an invalid width");
        static_assert(kOffsetAllowCoastal + kWidthAllowCoastal <= kSize, "allow_coastal exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthIsInWater), "is_in_water has an invalid width");
        static_assert(kOffsetIsInWater + kWidthIsInWater <= kSize, "is_in_water exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAllowConstruction), "allow_construction has an invalid width");
        static_assert(kOffsetAllowConstruction + kWidthAllowConstruction <= kSize, "allow_construction exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthShowModel), "show_model has an invalid width");
        static_assert(kOffsetShowModel + kWidthShowModel <= kSize, "show_model exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthDefaultPictureStage), "default_picture_stage has an invalid width");
        static_assert(kOffsetDefaultPictureStage + kWidthDefaultPictureStage <= kSize, "default_picture_stage exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthBackgroundOverrides), "background_overrides has an invalid width");

        inline constexpr Ck2NetKindDesc kKind = {
            "wonder",
            "wonders",
            kLoaderId,
            kWrapper,
            kDirIndex,
            Ck2NetShape::A3,
            Ck2NetNest::None,
            kSize,
            kCtorId,
            kPrepareId,
            kFinaliseId,
            Ck2NetScope::None,
            { kRegistryRva, 0x1u, 0x0u, 0x0u, 0x0u, 0x0u, 0x30u, 0x38u, 0x40u },
            { Ck2NetInsert::Vector, kInsertId, kPushId },
            Ck2NetIdRule::NextOrdinal,
            kIdField,
            kIdWidth,
            kIdVector,
            Ck2NetIdScan::Vector,
            kNameOffset,
            Ck2NetSave::Name,
            Ck2NetAfterInsert::ParseVtable3,
            kFields,
            kFieldCount,
            "wonder_upgrades",
            Ck2NetStatus::Proved,
            "$ordinal,$name",
            { "", kParentCreateId, "", kParentField },
            Ck2NetFind::LinearScan,
            kFindId,
        };
    }

    namespace wonder_upgrade
    {
        inline constexpr Ck2NetId kLoaderId = 0x551fu;
        inline constexpr Ck2NetWrapper kWrapper = Ck2NetWrapper::W3;
        inline constexpr std::uint32_t kDirIndex = 0x51u;
        inline constexpr Ck2NetId kCtorId = 0x54f8u;
        inline constexpr Ck2NetId kPrepareId = 0u;
        inline constexpr Ck2NetId kInsertId = 0x0u;
        inline constexpr Ck2NetId kPushId = 0xa96u;
        inline constexpr Ck2NetId kFinaliseId = 0u;
        inline constexpr std::uint32_t kSize = 0x970u;
        inline constexpr std::uint32_t kRegistryRva = 0x185a708u;
        inline constexpr std::uint32_t kNameOffset = 0x10u;
        inline constexpr std::uint32_t kIdField = 0x8u;
        inline constexpr std::uint32_t kIdWidth = 0x4u;
        inline constexpr std::uint32_t kIdVector = 0x0u;
        inline constexpr Ck2NetId kParentCreateId = 0u;
        inline constexpr std::uint32_t kParentField = 0x0u;
        inline constexpr Ck2NetId kFindId = 0u;

        inline constexpr std::uint32_t kOffsetBuildTime = 0x40u;
        inline constexpr std::uint32_t kWidthBuildTime = 0x4u;
        inline constexpr std::uint32_t kOffsetGoldCostFlat = 0x44u;
        inline constexpr std::uint32_t kWidthGoldCostFlat = 0x4u;
        inline constexpr std::uint32_t kOffsetGoldCostTicking = 0x48u;
        inline constexpr std::uint32_t kWidthGoldCostTicking = 0x4u;
        inline constexpr std::uint32_t kOffsetAllow = 0x50u;
        inline constexpr std::uint32_t kWidthAllow = 0x0u;
        inline constexpr std::uint32_t kOffsetPotential = 0xb0u;
        inline constexpr std::uint32_t kWidthPotential = 0x0u;
        inline constexpr std::uint32_t kOffsetActive = 0x110u;
        inline constexpr std::uint32_t kWidthActive = 0x0u;
        inline constexpr std::uint32_t kOffsetAiWillDo = 0x170u;
        inline constexpr std::uint32_t kWidthAiWillDo = 0x0u;
        inline constexpr std::uint32_t kOffsetFlags = 0x200u;
        inline constexpr std::uint32_t kWidthFlags = 0x0u;
        inline constexpr std::uint32_t kOffsetPicture = 0x948u;
        inline constexpr std::uint32_t kWidthPicture = 0x20u;
        inline constexpr std::uint32_t kOffsetShowInHistory = 0x968u;
        inline constexpr std::uint32_t kWidthShowInHistory = 0x1u;
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "build_time", "BuildTime", 0x40u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140C0ADE0#L41-L44; 0x140C0AA60#L48" },
            { "gold_cost_flat", "GoldCostFlat", 0x44u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140C0ADE0#L179-L182" },
            { "gold_cost_ticking", "GoldCostTicking", 0x48u, 0x4u, 0x0u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140C0ADE0#L183-L186" },
            { "allow", "Allow", 0x50u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140C0ADE0#L170-L172; 0x140C0AA60#L50-L51" },
            { "potential", "Potential", 0xb0u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140C0ADE0#L32-L34; 0x140C0AA60#L52-L53" },
            { "active", "Active", 0x110u, 0x0u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140C0ADE0#L166-L168; 0x140C0AA60#L54-L55" },
            { "ai_will_do", "AiWillDo", 0x170u, 0x0u, 0x0u, Ck2NetValueType::WeightedBlock, kMod, Ck2NetStatus::Proved, "weighted-block", "", "1", "0x140C0ADE0#L35-L36; 0x140C0AA60#L56-L58; 0x14082ED00#L11-L50" },
            { "flags", "Flags", 0x200u, 0x0u, 0x0u, Ck2NetValueType::TokenList, kMod | kCreateOnly, Ck2NetStatus::Proved, "token-list", "", "", "0x140C0ADE0#L45-L158; 0x140C0AA60#L59-L61" },
            { "picture", "Picture", 0x948u, 0x20u, 0x0u, Ck2NetValueType::String, kMod, Ck2NetStatus::Proved, "engine-string", "", "", "0x140C0ADE0#L37-L40; 0x140C0AA60#L71-L77" },
            { "show_in_history", "ShowInHistory", 0x968u, 0x1u, 0x0u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x140C0ADE0#L187-L194; 0x140C0AA60#L78" },
        };
        inline constexpr std::uint32_t kFieldCount = 10u;

        static_assert(sizeof(kFields) / sizeof(kFields[0]) == kFieldCount, "field table length does not match kFieldCount");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");
        static_assert(kIdField + kIdWidth <= kSize, "the ordinal runs past kSize");
        static_assert(IsValidFieldWidth(kWidthBuildTime), "build_time has an invalid width");
        static_assert(kOffsetBuildTime + kWidthBuildTime <= kSize, "build_time exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthGoldCostFlat), "gold_cost_flat has an invalid width");
        static_assert(kOffsetGoldCostFlat + kWidthGoldCostFlat <= kSize, "gold_cost_flat exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthGoldCostTicking), "gold_cost_ticking has an invalid width");
        static_assert(kOffsetGoldCostTicking + kWidthGoldCostTicking <= kSize, "gold_cost_ticking exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthAllow), "allow has an invalid width");
        static_assert(IsValidFieldWidth(kWidthPotential), "potential has an invalid width");
        static_assert(IsValidFieldWidth(kWidthActive), "active has an invalid width");
        static_assert(IsValidFieldWidth(kWidthAiWillDo), "ai_will_do has an invalid width");
        static_assert(IsValidFieldWidth(kWidthFlags), "flags has an invalid width");
        static_assert(IsValidFieldWidth(kWidthPicture), "picture has an invalid width");
        static_assert(kOffsetPicture + kWidthPicture <= kSize, "picture exceeds kSize");
        static_assert(IsValidFieldWidth(kWidthShowInHistory), "show_in_history has an invalid width");
        static_assert(kOffsetShowInHistory + kWidthShowInHistory <= kSize, "show_in_history exceeds kSize");

        inline constexpr Ck2NetKindDesc kKind = {
            "wonder_upgrade",
            "wonder_upgrades",
            kLoaderId,
            kWrapper,
            kDirIndex,
            Ck2NetShape::A3,
            Ck2NetNest::None,
            kSize,
            kCtorId,
            kPrepareId,
            kFinaliseId,
            Ck2NetScope::None,
            { kRegistryRva, 0x1u, 0x0u, 0x0u, 0x0u, 0x0u, 0x30u, 0x38u, 0x40u },
            { Ck2NetInsert::Vector, kInsertId, kPushId },
            Ck2NetIdRule::NextOrdinal,
            kIdField,
            kIdWidth,
            kIdVector,
            Ck2NetIdScan::Vector,
            kNameOffset,
            Ck2NetSave::Name,
            Ck2NetAfterInsert::ParseVtable3,
            kFields,
            kFieldCount,
            "",
            Ck2NetStatus::Proved,
            "$ordinal,$name",
            { "", kParentCreateId, "", kParentField },
            Ck2NetFind::LinearScan,
            kFindId,
        };
    }

        inline constexpr const Ck2NetKindDesc* kKinds[] = {
            &artifact::kKind,
            &bloodline::kKind,
            &building::kKind,
            &cb_type::kKind,
            &council_position::kKind,
            &council_voting::kKind,
            &culture::kKind,
            &culture_group::kKind,
            &defined_text::kKind,
            &event_modifier::kKind,
            &execution_method::kKind,
            &game_rule::kKind,
            &government::kKind,
            &holding_type::kKind,
            &job_action::kKind,
            &job_title::kKind,
            &law::kKind,
            &law_group::kKind,
            &mercenary::kKind,
            &minor_title::kKind,
            &nickname::kKind,
            &objective::kKind,
            &offmap_policy::kKind,
            &offmap_power::kKind,
            &offmap_status::kKind,
            &opinion_modifier::kKind,
            &religion::kKind,
            &religion_feature::kKind,
            &religion_feature_group::kKind,
            &religion_group::kKind,
            &religion_modifier::kKind,
            &retinue_subunit::kKind,
            &succession_voting::kKind,
            &trade_route::kKind,
            &trait::kKind,
            &wonder::kKind,
            &wonder_upgrade::kKind,
        };
        inline constexpr std::uint32_t kKindCount = 37u;
    }
}

#endif // CK2NET_CONTENT_TABLE_G_H
