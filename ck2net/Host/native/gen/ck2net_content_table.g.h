// GENERATED FILE - do not edit. Regenerate with: dotnet tools/Ck2se/Tools/bin/Release/net10.0/Ck2se.Tools.dll gen-content
// Source: ck2net/gen/kinds.csv 520a660b800d4eae4a7f566e74c558d6efaa4ea22a7d81b0b2a7074dcda45576, fields.csv 1a3133b5a07f32c576ddc4e09c30eac6c6bb4f8c7af2fced7bcef651e8d0c046, enums.csv 66fab6501eaebf11706a739ff8fb5ed3c769f8414657021616c71da8a487088a.
// manifest sha256 f996fedf1e1c87692247e6fe8c5ef7fa1746bd8a5941152f593620099c619192; kinds 8, fields 54, enums 2.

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
    enum class Ck2NetInsert : std::uint8_t { None = 0, HashVector = 1, Vector = 2, Slot = 3, Category = 4, Parent = 5, Value = 6 };
    enum class Ck2NetIdRule : std::uint8_t { None = 0, NextOrdinal = 1, SlotIndex = 2 };
    enum class Ck2NetIdScan : std::uint8_t { None = 0, Vector = 1, Family = 2 };
    enum class Ck2NetSave : std::uint8_t { None = 0, Name = 1, Ordinal = 2, NameAndOrdinal = 3 };
    enum class Ck2NetAfterInsert : std::uint8_t { None = 0, ParseVtable3 = 1 };
    enum class Ck2NetWrapper : std::uint8_t { W0 = 0, W1 = 1, W2 = 2, W3 = 3, W4 = 4, W5 = 5 };
    enum class Ck2NetStatus : std::uint8_t { Proved = 0, Inferred = 1 };

    struct Ck2NetFieldDesc
    {
        const char* script;
        const char* name;
        std::uint32_t offset;
        std::uint32_t width;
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

    struct Ck2NetKindDesc
    {
        const char* kind;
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
    };

    static_assert(std::is_standard_layout_v<Ck2NetFieldDesc>);
    static_assert(std::is_trivially_copyable_v<Ck2NetFieldDesc>);
    static_assert(std::is_standard_layout_v<Ck2NetRegistryDesc>);
    static_assert(std::is_trivially_copyable_v<Ck2NetRegistryDesc>);
    static_assert(std::is_standard_layout_v<Ck2NetInsertDesc>);
    static_assert(std::is_trivially_copyable_v<Ck2NetInsertDesc>);
    static_assert(std::is_standard_layout_v<Ck2NetKindDesc>);
    static_assert(std::is_trivially_copyable_v<Ck2NetKindDesc>);

    inline constexpr bool IsValidFieldWidth(std::uint32_t width)
    {
        return width == 0u || width == 1u || width == 2u || width == 4u || width == 8u || width == 0x18u || width == 0x20u;
    }

    namespace content
    {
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

        inline constexpr std::uint32_t kOffsetDesc = 0x440u;
        inline constexpr std::uint32_t kWidthDesc = 0x20u;
        inline constexpr std::uint32_t kOffsetGoldCost = 0x46cu;
        inline constexpr std::uint32_t kWidthGoldCost = 0x4u;
        inline constexpr std::uint32_t kOffsetBuildTime = 0x478u;
        inline constexpr std::uint32_t kWidthBuildTime = 0x4u;
        inline constexpr std::uint32_t kOffsetHolding = 0x480u;
        inline constexpr std::uint32_t kWidthHolding = 0x4u;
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
            { "desc", "Desc", 0x440u, 0x20u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x140189DF0#L79-L81 (key 10395 = 0x289b desc: FUN_140c34030 takes the token string at parser+0x43c and assigns it into the std::string at building+0x440 through FUN_1400b1240); read as a localisation key by the building UI at 0x140195CF0#L319 and #L351-L352 (and its _muslim variant) - not prose" },
            { "gold_cost", "GoldCost", 0x46cu, 0x4u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "0x470;0x474", "0", "0x140189DF0#L125-L129 (key 12423 = 0x3087: FUN_140c344c0 parses and stores value * 1000 - 0x140C352D0#L21-L22 - then zeroes +0x470); read as 'the building is free' at 0x1409FC8B0#L76 and as the cost at 0x14018AD90#L136 (x the tech modifier - floor 1 gold); ctor default 0 at 0x140188160#L79" },
            { "build_time", "BuildTime", 0x478u, 0x4u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x140189DF0#L68-L70 (key 10152 = 0x27a8: FUN_1401561c0 stores the integer as written); read as days at 0x14018B0B0#L202 (x the tech modifier) and formatted at 0x14018FD90#L222; ctor default 1 at 0x140188160#L81" },
            { "holding_type", "Holding", 0x480u, 0x4u, Ck2NetValueType::Enum, kCtorArg | kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140188160#L83; values 0x14018B820#L340-L375" },
            { "extra_tech_building_start", "ExtraTechBuildingStart", 0x670u, 0x4u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140189DF0#L180-L182 (key 12117 = 0x2f55: FUN_140c344c0 - x1000); read as the tech a holding needs at 0x1409FC8B0#L111 (added to the holding's level - vanilla writes 0.8 and 10.0 for this key); ctor default 0 at 0x140188160#L97" },
            { "prerequisites", "Prerequisites", 0x690u, 0x18u, Ck2NetValueType::StringList, kMod, Ck2NetStatus::Proved, "engine-string-list", "", "", "0x140189DF0#L28-L30 (key 0x279e: FUN_140170AF0 with param_1+0x690); the header is the 0x18 vector FUN_140170AF0 fills three words of and advances 0x20-byte elements through (0x140170AF0#L152-L207), so the row carries the 0x18 header width - the list adapter writes it and the audit places it; the resolved pointer vector sits at 0x6a8 (0x14018A4D0#L40-L152)" },
            { "not_if_x_exists", "NotIfXExists", 0x6c0u, 0x18u, Ck2NetValueType::StringList, kMod, Ck2NetStatus::Proved, "engine-string-list", "", "", "0x140189DF0#L63-L66 (key 0x279f: FUN_140170AF0 with param_1+0x6c0); the 0x18 vector header packs against upgrades_from at 0x6d8, so width 0x18 is the header while the 0x20 is the element stride" },
            { "upgrades_from", "UpgradesFrom", 0x6d8u, 0x20u, Ck2NetValueType::String, kMod, Ck2NetStatus::Proved, "engine-string", "", "", "0x140189DF0#L98-L110 (key 0x2d73 = 11251: FUN_1400b1240 assigns the parser's token into the std::string at +0x6d8); the finaliser resolves the name through 0x14017C760 and stores the object at +0x6F8 (0x14018A4D0#L276-L296), falling back to its own default building when the name misses" },
            { "add_number_to_name", "AddNumberToName", 0x775u, 0x1u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x140189DF0#L162-L166 (key 12100 = 0x2f44: one byte); read by the finaliser 0x14018A4D0#L297 (it builds the numbered name by walking the upgrades_from chain) and by 0x140188A50#L81; ctor default 1 at 0x140188160#L136 - which is why both originals write 'add_number_to_name = no'" },
            { "ai_creation_factor", "AiCreationFactor", 0x778u, 0x4u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140189DF0#L75-L77 (key 0x2bfc = 11260: FUN_1401561c0 stores the integer as written); read as the base of a candidate building's AI weight at 0x1401CEE80#L858 ((int)plVar32[0xef] on the longlong* is building+0x778), added to the feudal/republic modifier and a random term and the best score kept at 0x1401CEE80#L997-L1011; ctor default 0 at 0x140188160#L138" },
            { "liege_piety", "LiegePiety", 0x790u, 0x4u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140189DF0#L169-L175 (key 12104 = 0x2f48: parse a decimal then FUN_140c352d0 - x1000); accumulated per active building at 0x1409FD020#L285-L286 (holding +0xcf4) and shown at 0x140195CF0#L717-L718" },
            { "liege_prestige", "LiegePrestige", 0x794u, 0x4u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140189DF0#L177-L179 (key 12105 = 0x2f49: FUN_140c344c0 - x1000); accumulated per active building at 0x1409FD020#L287 (holding +0x19f) and shown at 0x140195CF0#L730-L731" },
            { "military_techpoints", "MilitaryTechpoints", 0x79cu, 0x4u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140189DF0#L146-L148 (key 12075 = 0x2f2b: FUN_140c344c0 - x1000); accumulated at 0x1409FD020#L290 (holding +0x1a5) and shown as POINTTYPE_MIL at 0x140195CF0#L740-L747" },
            { "economy_techpoints", "EconomyTechpoints", 0x7a0u, 0x4u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140189DF0#L149-L151 (key 12076 = 0x2f2c: FUN_140c344c0 - x1000); accumulated at 0x1409FD020#L291-L292 (holding +0xd2c) and shown as POINTTYPE_ECO at 0x140195CF0#L759-L766" },
            { "culture_techpoints", "CultureTechpoints", 0x7a4u, 0x4u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140189DF0#L152-L154 (key 12077 = 0x2f2d: FUN_140c344c0 - x1000); accumulated at 0x1409FD020#L293 (holding +0x1a6) and shown as POINTTYPE_CUL at 0x140195CF0#L779-L785" },
        };
        inline constexpr std::uint32_t kFieldCount = 15u;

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

        inline constexpr const Ck2NetFieldDesc* kFields = nullptr;
        inline constexpr std::uint32_t kFieldCount = 0u;

        static_assert(kFieldCount == 0u, "a kind with no field row must carry a null table");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");

        inline constexpr Ck2NetKindDesc kKind = {
            "defined_text",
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

        inline constexpr std::uint32_t kOffsetIcon = 0x340u;
        inline constexpr std::uint32_t kWidthIcon = 0x4u;
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "icon", "Icon", 0x340u, 0x4u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x14086D420#L28-L32 (token 0xb3 = 179 icon: FID_conflict_atoi then a store at param_1+0x340); ctor default -1 at 0x14086CD20#L59" },
        };
        inline constexpr std::uint32_t kFieldCount = 1u;

        static_assert(sizeof(kFields) / sizeof(kFields[0]) == kFieldCount, "field table length does not match kFieldCount");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");
        static_assert(IsValidFieldWidth(kWidthIcon), "icon has an invalid width");
        static_assert(kOffsetIcon + kWidthIcon <= kSize, "icon exceeds kSize");

        inline constexpr Ck2NetKindDesc kKind = {
            "event_modifier",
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

        inline constexpr std::uint32_t kOffsetOptions = 0x18u;
        inline constexpr std::uint32_t kWidthOptions = 0x18u;
        inline constexpr std::uint32_t kOffsetTitle = 0x30u;
        inline constexpr std::uint32_t kWidthTitle = 0x20u;
        inline constexpr std::uint32_t kOffsetGroup = 0x70u;
        inline constexpr std::uint32_t kWidthGroup = 0x18u;
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "option", "Options", 0x18u, 0x18u, Ck2NetValueType::OptionList, kMod | kRequired, Ck2NetStatus::Proved, "engine-option-list", "", "", "0x140730910#L94-L112 (key 0x287b = option: a 0x60-byte option template { vtable 0x141067290, 0x18e at +0x08, id -1 at +0x10 } is parsed by 0x140c35610 and pushed into the rule's vector at +0x18 by FUN_140732680, stride 0x60); each record's id is at +0x10 (0x140730D30#L33-L43), text at +0x18 (#L44-L57) and desc at +0x38 (#L58-L70)" },
            { "name", "Title", 0x30u, 0x20u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x140730910#L24-L33 (key 0x1b = name: the token text at parser+0x43c is assigned into the std::string at rule+0x30 through FUN_1400b1240); the string is the rule's title key (game:common/game_rules/00_game_rules.txt#L19 writes name = \"RULE_EPIDEMICS\") and the ctor leaves it empty (0x1407307E0#L26-L34)" },
            { "group", "Group", 0x70u, 0x18u, Ck2NetValueType::LocKeyList, kMod, Ck2NetStatus::Proved, "engine-string-list", "", "", "0x140730910#L35-L92 (key 0x3f = group: the token text is appended to the std::vector<std::string> at rule+0x70 - 0x20-byte elements, grown through FUN_14016a170, FUN_1400b1240#L44-L60); 0x1407303A0#L30-L36 seeds the manager's group list with RULE_GROUP_ALL and unions every rule's +0x70 names into it" },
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
            { "dignity", "Dignity", 0x50u, 0x4u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140A439F0#L66-L69" },
            { "title", "TitleKey", 0x58u, 0x20u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x140A439F0#L44-L47" },
            { "title_female", "TitleFemaleKey", 0x78u, 0x20u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x140A439F0#L60-L63" },
            { "foa", "Foa", 0x98u, 0x20u, Ck2NetValueType::LocKey, kMod, Ck2NetStatus::Proved, "loc-key", "", "", "0x140A439F0#L30-L43" },
            { "allow", "Allow", 0xb8u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140A439F0#L48-L51" },
            { "gain_effect", "GainEffect", 0x118u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140A439F0#L56-L59" },
            { "lose_effect", "LoseEffect", 0x178u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140A439F0#L52-L55" },
            { "retire_effect", "RetireEffect", 0x1d8u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140A439F0#L78-L81" },
            { "death_effect", "DeathEffect", 0x238u, 0x0u, Ck2NetValueType::ClauseEffect, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140A439F0#L90-L93" },
            { "is_voter", "IsVoter", 0x2beu, 0x1u, Ck2NetValueType::Bool, kMod | kCreateOnly, Ck2NetStatus::Proved, "raw", "", "0", "0x140A439F0#L70-L77" },
            { "is_offmap_holder", "IsOffmapHolder", 0x2bfu, 0x1u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140A439F0#L82-L89" },
            { "viceroy", "Viceroy", 0x2c0u, 0x1u, Ck2NetValueType::Bool, kMod | kCreateOnly, Ck2NetStatus::Proved, "raw", "", "0", "0x140A79470#L99-L101" },
            { "is_chancellor", "IsChancellor", 0x2c1u, 0x1u, Ck2NetValueType::Bool, kMod | kCreateOnly, Ck2NetStatus::Proved, "raw", "", "0", "0x140A79470#L25-L31" },
            { "is_marshal", "IsMarshal", 0x2c2u, 0x1u, Ck2NetValueType::Bool, kMod | kCreateOnly, Ck2NetStatus::Proved, "raw", "", "0", "0x140A79470#L113-L118" },
            { "is_treasurer", "IsTreasurer", 0x2c3u, 0x1u, Ck2NetValueType::Bool, kMod | kCreateOnly, Ck2NetStatus::Proved, "raw", "", "0", "0x140A79470#L119-L124" },
            { "is_spymaster", "IsSpymaster", 0x2c4u, 0x1u, Ck2NetValueType::Bool, kMod | kCreateOnly, Ck2NetStatus::Proved, "raw", "", "0", "0x140A79470#L125-L130" },
            { "is_spiritual", "IsSpiritual", 0x2c5u, 0x1u, Ck2NetValueType::Bool, kMod | kCreateOnly, Ck2NetStatus::Proved, "raw", "", "0", "0x140A79470#L131-L136" },
            { "lift_fow", "LiftFow", 0x2c6u, 0x1u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140A79470#L156-L158" },
            { "lift_neighbor_fow", "LiftNeighborFow", 0x2c7u, 0x1u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140A79470#L159-L167" },
            { "show_in_council_screen", "ShowInCouncilScreen", 0x2c8u, 0x1u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "1", "0x140A79470#L108-L110" },
            { "monthly_salary", "MonthlySalary", 0x2d0u, 0x8u, Ck2NetValueType::Int64, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140A79470#L142-L144" },
            { "monthly_prestige", "MonthlyPrestige", 0x2d8u, 0x4u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140A79470#L145-L152" },
            { "monthly_piety", "MonthlyPiety", 0x2dcu, 0x4u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140A79470#L153-L155" },
            { "opinion_effect", "OpinionEffect", 0x2e0u, 0x4u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140A79470#L139-L141" },
            { "dismiss_trigger", "DismissTrigger", 0x2e8u, 0x0u, Ck2NetValueType::ClauseTrigger, kMod, Ck2NetStatus::Proved, "clause-into-compound", "", "", "0x140A79470#L90-L92" },
            { "attribute", "Attribute", 0x360u, 0x4u, Ck2NetValueType::Enum, kMod, Ck2NetStatus::Proved, "raw", "", "5", "0x140A79470#L94-L97" },
            { "action", "Actions", 0x368u, 0x0u, Ck2NetValueType::ActionList, kMod | kCreateOnly, Ck2NetStatus::Proved, "job-title-action-list", "", "", "0x140A79470#L33-L88" },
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
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "grant_limit", "GrantLimit", 0x2d0u, 0x4u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140A7C820#L66-L68 (key 10933 = 0x2ab5: FID_conflict_atoi then a store at param_1+0x2d0)" },
            { "realm_in_name", "RealmInName", 0x2d5u, 0x1u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "0", "0x140A7C820#L31-L32 (key 11199 = 0x2bbf: the shared boolean store at +0x2d5); ctor default 0 - 0x140A7A340#L18 writes 0x10000 across +0x2d4..+0x2db, so only +0x2d6 (revoke_allowed) starts set" },
            { "show_as_title", "ShowAsTitle", 0x2d7u, 0x1u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140A7C820#L119-L121 (key 11508 = 0x2cf4: the shared boolean store at +0x2d7)" },
            { "message", "Message", 0x2d9u, 0x1u, Ck2NetValueType::Bool, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140A7C820#L89-L90 (key 226 = 0xe2: the arm sets param_1+0x2d9) and the shared boolean store at #L102" },
            { "opinion_effect", "OpinionEffect", 0x2e0u, 0x4u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140A7C820#L47-L49 (key 11452 = 0x2cbc: FID_conflict_atoi then a store at +0x2e0)" },
            { "monthly_salary", "MonthlySalary", 0x2e8u, 0x8u, Ck2NetValueType::Int64, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140A7C820#L52-L53 (key 11455 = 0x2cbf: FUN_140c34530); an integer is stored <<15 and a decimal as trunc(value x 32768 + signal 0.5), so the store is Q15 rounded away from zero - 0x140C354A0#L113, #L108, constants DAT_1410f5620 = 32768.0, DAT_1410f54d8 = +0.5, DAT_1410f57a8 = -0.5" },
            { "monthly_prestige", "MonthlyPrestige", 0x2f0u, 0x4u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x140A7C820#L104-L107 (key 11456 = 0x2cc0: FUN_1409097a0 checks the number then FUN_140c352d0 stores value x1000)" },
        };
        inline constexpr std::uint32_t kFieldCount = 7u;

        static_assert(sizeof(kFields) / sizeof(kFields[0]) == kFieldCount, "field table length does not match kFieldCount");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");
        static_assert(kIdField + kIdWidth <= kSize, "the ordinal runs past kSize");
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

        inline constexpr Ck2NetKindDesc kKind = {
            "minor_title",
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

        inline constexpr const Ck2NetFieldDesc* kFields = nullptr;
        inline constexpr std::uint32_t kFieldCount = 0u;

        static_assert(kFieldCount == 0u, "a kind with no field row must carry a null table");
        static_assert(kNameOffset + 0x20u <= kSize, "name_offset plus 0x20 exceeds kSize");
        static_assert(kRegistryRva != 0u, "registry root must be non-zero");

        inline constexpr Ck2NetKindDesc kKind = {
            "nickname",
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

        inline constexpr std::uint32_t kOffsetOpinion = 0x54u;
        inline constexpr std::uint32_t kWidthOpinion = 0x4u;
        inline constexpr Ck2NetFieldDesc kFields[] = {
            { "opinion", "Opinion", 0x54u, 0x4u, Ck2NetValueType::Int32, kMod, Ck2NetStatus::Proved, "raw", "", "", "0x1408B1130#L31-L33 (key 11102 = 0x2b5e opinion, and 0x2c17 authority shares the arm: FUN_1401561c0 parses the integer into param_1+0x54; ctor default 0 at 0x1408B0CB0#L54) and read as the definition's contribution at 0x1404124C0#L1246-L1247" },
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
        };
    }

        inline constexpr const Ck2NetKindDesc* kKinds[] = {
            &building::kKind,
            &defined_text::kKind,
            &event_modifier::kKind,
            &game_rule::kKind,
            &job_title::kKind,
            &minor_title::kKind,
            &nickname::kKind,
            &opinion_modifier::kKind,
        };
        inline constexpr std::uint32_t kKindCount = 8u;
    }
}

#endif // CK2NET_CONTENT_TABLE_G_H
