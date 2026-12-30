// The descriptor self-check: prove a field row against the engine's own view.
//
// AuditKind is the no-game half (bounds, name/ordinal overlap) and runs at bind; CheckProbe
// writes a probe through the loader's writer and asks the engine what it sees. A field the
// engine exposes no view for is UNVERIFIABLE with its reason, never skipped.

#ifndef CK2NET_CONTENT_SELFCHECK_H
#define CK2NET_CONTENT_SELFCHECK_H

#include "ck2net_content.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace ck2net
{
namespace content
{
    enum class CheckShape : std::uint8_t
    {
        Scalar = 0,
        String = 1,
        StringList = 2,
        Clause = 3,
        Unverifiable = 4,
    };

    struct ShapeInfo
    {
        CheckShape shape = CheckShape::Unverifiable;
        const char* reason = "";
    };

    inline ShapeInfo ClassifyField(const Ck2NetFieldDesc& field)
    {
        switch (field.type)
        {
        case Ck2NetValueType::String:
            return {CheckShape::String, ""};
        case Ck2NetValueType::StringList:
            return {CheckShape::StringList, ""};
        case Ck2NetValueType::ClauseTrigger:
        case Ck2NetValueType::ClauseEffect:
            return {CheckShape::Clause, ""};
        case Ck2NetValueType::LocKey:
            return {CheckShape::Unverifiable,
                    "a localisation key is read by the localisation lookup, not a trigger"};
        case Ck2NetValueType::EventModifierName:
            return {CheckShape::Unverifiable,
                    "an event-modifier name resolves to an engine pointer; there is no scalar view"};
        case Ck2NetValueType::LocKeyList:
            return {CheckShape::Unverifiable,
                    "a list of localisation keys is read by the localisation lookup, not a trigger"};
        case Ck2NetValueType::ParentName:
            return {CheckShape::Unverifiable,
                    "the parent adapter owns the layout; there is no scalar at a single offset"};
        case Ck2NetValueType::GraphicalCultureList:
            return {CheckShape::Unverifiable,
                    "the graphical culture list is an 8-byte pointer vector owned by the adapter"};
        case Ck2NetValueType::GraphicalCultureRef:
            return {CheckShape::Unverifiable,
                    "a graphical culture name resolves to an engine pointer; there is no scalar view"};
        case Ck2NetValueType::NameList:
            return {CheckShape::Unverifiable,
                    "the culture name list owns three vector headers and a count, not a scalar or string list"};
        case Ck2NetValueType::CultureRef:
            return {CheckShape::Unverifiable,
                    "a culture name resolves to an engine pointer; there is no scalar view"};
        case Ck2NetValueType::ClauseTriggerPointer:
            return {CheckShape::Unverifiable,
                    "a pointer-stored trigger clause is a lazily allocated block; there is no scalar view"};
        case Ck2NetValueType::WeightedBlock:
            return {CheckShape::Unverifiable,
                    "a weighted block owns vectors, a trigger and a factor; there is no scalar view"};
        case Ck2NetValueType::CouncilVotingList:
            return {CheckShape::Unverifiable,
                    "a council-voting name list resolves to pointer entries; there is no scalar view"};
        case Ck2NetValueType::TriggerMap:
            return {CheckShape::Unverifiable,
                    "a keyed trigger map owns 0x70 trigger wrappers and a default pointer; there is no scalar view"};
        case Ck2NetValueType::FeatureList:
            return {CheckShape::Unverifiable,
                    "a nested religion_feature list lives only in the C# builder; there is no engine slot"};
        case Ck2NetValueType::SpecialTroopName:
            return {CheckShape::Unverifiable,
                    "a special-troop name resolves to an engine pointer; there is no scalar view"};
        case Ck2NetValueType::BitFlag:
            return {CheckShape::Unverifiable,
                    "a bit-packed flag shares one byte with sibling bits; there is no plain scalar view"};
        case Ck2NetValueType::HoldingIndexList:
            return {CheckShape::Unverifiable,
                    "a holding-index list resolves names to type indices in an int vector; there is no string view"};
        case Ck2NetValueType::TierList:
            return {CheckShape::Unverifiable,
                    "a tier list resolves names to tier numbers in an int vector; there is no string view"};
        default:
            break;
        }
        if (field.width == 0)
            return {CheckShape::Unverifiable,
                    "the adapter owns the layout; there is no scalar at a single offset"};
        return {CheckShape::Scalar, ""};
    }

    struct KindAudit
    {
        std::uint32_t fieldCount = 0;
        std::uint32_t checked = 0;      // fields with a shape the engine view can answer
        std::uint32_t unverifiable = 0; // fields with no script view
        bool failed = false;            // a structural defect the descriptor carries
        std::string line;               // the defect, without the "ck2se: content" prefix
    };

    namespace selfcheck_detail
    {
        inline bool RangesOverlap(std::uint32_t a, std::uint32_t aw, std::uint32_t b,
                                  std::uint32_t bw)
        {
            return a < b + bw && b < a + aw;
        }

        inline bool FitsInside(std::uint32_t offset, std::uint32_t width, std::uint32_t size)
        {
            return offset <= size && size - offset >= width;
        }

        inline bool IsOrdinalRule(Ck2NetIdRule rule) { return rule == Ck2NetIdRule::NextOrdinal; }

        inline std::string Hex(std::uint32_t value)
        {
            char text[16] = {};
            std::snprintf(text, sizeof(text), "0x%x", value);
            return text;
        }
    }

    inline KindAudit AuditKind(const Ck2NetKindDesc& kind)
    {
        using namespace selfcheck_detail;
        KindAudit audit;
        audit.fieldCount = kind.fieldCount;
        if (kind.fields == nullptr)
            return audit;

        if (kind.idWidth != 0 && kind.idWidth != 1 && kind.idWidth != 2 && kind.idWidth != 4)
        {
            audit.failed = true;
            audit.line = std::string("the id width ") + std::to_string(kind.idWidth) +
                         " is not 1, 2 or 4 bytes";
            return audit;
        }
        if (IsOrdinalRule(kind.idRule) && kind.idField != 0 &&
            !FitsInside(kind.idField, kind.idWidth != 0 ? kind.idWidth : 4u, kind.size))
        {
            audit.failed = true;
            audit.line = "the ordinal at " + Hex(kind.idField) + " runs past size " +
                         Hex(kind.size);
            return audit;
        }

        for (std::uint32_t index = 0; index < kind.fieldCount; ++index)
        {
            const Ck2NetFieldDesc& field = kind.fields[index];
            const ShapeInfo info = ClassifyField(field);
            if (info.shape == CheckShape::Unverifiable)
                ++audit.unverifiable;
            else
                ++audit.checked;

            if (field.width == 0)
                continue; // the adapter owns the layout; there is no raw range to place
            if (!IsValidFieldWidth(field.width))
            {
                audit.failed = true;
                audit.line = std::string("field '") + field.script + "' width " +
                             std::to_string(field.width) + " is not in the closed set";
                return audit;
            }
            if (!FitsInside(field.offset, field.width, kind.size))
            {
                audit.failed = true;
                audit.line = std::string("field '") + field.script + "' offset " +
                             Hex(field.offset) + " plus width " + Hex(field.width) +
                             " exceeds size " + Hex(kind.size);
                return audit;
            }
            // offmap_power's nameOffset 0x20 is the 4-byte block-name token id (the display
            // string at +0x28 is a regular field); every other kind's identity is a 0x20 string.
            const std::uint32_t nameSpan =
                std::strcmp(kind.kind, "offmap_power") == 0 ? 4u : 0x20u;
            if (kind.nameOffset != 0 &&
                RangesOverlap(field.offset, field.width, kind.nameOffset, nameSpan))
            {
                audit.failed = true;
                audit.line = std::string("field '") + field.script + "' at " +
                             Hex(field.offset) + " overlaps the object name at " +
                             Hex(kind.nameOffset);
                return audit;
            }
            if (IsOrdinalRule(kind.idRule) && kind.idField != 0 &&
                RangesOverlap(field.offset, field.width, kind.idField,
                              kind.idWidth != 0 ? kind.idWidth : 4u))
            {
                audit.failed = true;
                audit.line = std::string("field '") + field.script + "' at " +
                             Hex(field.offset) + " overlaps the ordinal at " +
                             Hex(kind.idField);
                return audit;
            }

            for (std::uint32_t other = index + 1; other < kind.fieldCount; ++other)
            {
                const Ck2NetFieldDesc& neighbour = kind.fields[other];
                if (neighbour.width == 0)
                    continue;
                if (!RangesOverlap(field.offset, field.width, neighbour.offset, neighbour.width))
                    continue;
                audit.failed = true;
                audit.line = std::string("fields '") + field.script + "' (" + Hex(field.offset) +
                             "+" + Hex(field.width) + ") and '" + neighbour.script + "' (" +
                             Hex(neighbour.offset) + "+" + Hex(neighbour.width) + ") overlap";
                return audit;
            }
        }
        return audit;
    }

    struct ScriptReading
    {
        bool visible = false;           // false: the engine exposes no view for this field
        const char* reason = "";        // why it is not visible, when visible is false
        std::int64_t integer = 0;       // a scalar, enum, bool or a float's bits
        std::string text;               // a string
        std::vector<std::string> items; // a string list
    };

    // The engine's own view, as supplied by the host; the check resolves no address itself.
    struct ScriptView
    {
        bool (*read)(const Ck2NetKindDesc& kind, void* object, const Ck2NetFieldDesc& field,
                     ScriptReading& out);
        bool (*checkClause)(const Ck2NetKindDesc& kind, void* object,
                            const Ck2NetFieldDesc& field, const char* clause);
    };

    enum class FieldVerdict : std::uint8_t
    {
        Verified = 0,
        Mismatch = 1,
        Unverifiable = 2,
    };

    struct FieldCheckResult
    {
        const char* script = "";
        CheckShape shape = CheckShape::Unverifiable;
        FieldVerdict verdict = FieldVerdict::Unverifiable;
        std::string line;
    };

    struct KindCheckResult
    {
        std::uint32_t verified = 0;
        std::uint32_t mismatched = 0;
        std::uint32_t unverifiable = 0;
        std::vector<FieldCheckResult> fields;
    };

    namespace selfcheck_detail
    {
        // The engine's own std::string is 0x20 bytes: data at +0, size at +0x10, capacity at +0x18.
        inline bool ReadStringElement(const unsigned char* at, std::string& out)
        {
            std::uint64_t size = 0;
            std::uint64_t capacity = 0;
            std::memcpy(&size, at + 0x10, sizeof(size));
            std::memcpy(&capacity, at + 0x18, sizeof(capacity));
            if (size > 4096u || capacity < size)
                return false;
            if (size == 0)
            {
                out.clear();
                return true;
            }
            if (capacity <= 15u)
            {
                out.assign(reinterpret_cast<const char*>(at), static_cast<std::size_t>(size));
                return true;
            }
            std::uint64_t data = 0;
            std::memcpy(&data, at, sizeof(data));
            if (data == 0)
                return false;
            out.assign(reinterpret_cast<const char*>(data), static_cast<std::size_t>(size));
            return true;
        }

        inline bool ReadStringAt(const void* object, std::uint32_t size, std::uint32_t offset,
                                 std::string& out)
        {
            if (offset > size || size - offset < 0x20u)
                return false;
            return ReadStringElement(static_cast<const unsigned char*>(object) + offset, out);
        }

        inline bool ReadStringListAt(const void* object, std::uint32_t size, std::uint32_t offset,
                                     std::vector<std::string>& out)
        {
            if (offset > size || size - offset < 0x18u)
                return false;
            const auto* base = static_cast<const unsigned char*>(object) + offset;
            std::uint64_t begin = 0;
            std::uint64_t end = 0;
            std::memcpy(&begin, base, sizeof(begin));
            std::memcpy(&end, base + 8, sizeof(end));
            if (begin == 0 && end == 0)
            {
                out.clear();
                return true;
            }
            if (end < begin || (end - begin) % 0x20u != 0 || (end - begin) / 0x20u > 4096u)
                return false;
            out.clear();
            const std::uint64_t count = (end - begin) / 0x20u;
            for (std::uint64_t index = 0; index < count; ++index)
            {
                std::string item;
                if (!ReadStringElement(reinterpret_cast<const unsigned char*>(begin) + index * 0x20u,
                                       item))
                    return false;
                out.push_back(std::move(item));
            }
            return true;
        }

        inline bool IsSigned(Ck2NetValueType type)
        {
            return type == Ck2NetValueType::Int8 || type == Ck2NetValueType::Int32 ||
                   type == Ck2NetValueType::Int64;
        }

        inline bool ReadScalarAt(const void* object, std::uint32_t size, std::uint32_t offset,
                                 std::uint32_t width, Ck2NetValueType type, std::int64_t& out)
        {
            if (width == 0 || width > 8 || offset > size || size - offset < width)
                return false;
            const auto* bytes = static_cast<const unsigned char*>(object) + offset;
            std::uint64_t raw = 0;
            std::memcpy(&raw, bytes, width);
            if (!IsSigned(type))
            {
                out = static_cast<std::int64_t>(raw);
                return true;
            }
            switch (width)
            {
            case 1: out = static_cast<std::int8_t>(raw); break;
            case 2: out = static_cast<std::int16_t>(raw); break;
            case 4: out = static_cast<std::int32_t>(raw); break;
            default: out = static_cast<std::int64_t>(raw); break;
            }
            return true;
        }

        inline std::string Quote(const std::string& text) { return "\"" + text + "\""; }

        inline std::string DescribeList(const std::vector<std::string>& items)
        {
            std::string text = "[";
            for (std::size_t index = 0; index < items.size(); ++index)
            {
                if (index != 0)
                    text += ", ";
                text += Quote(items[index]);
            }
            text += "]";
            return text;
        }
    }

    inline FieldCheckResult CheckField(const Ck2NetKindDesc& kind, void* object,
                                       const Ck2NetFieldDesc& field, const Engine& engine,
                                       const ScriptView& view)
    {
        using namespace selfcheck_detail;
        FieldCheckResult result;
        result.script = field.script;
        const ShapeInfo info = ClassifyField(field);
        result.shape = info.shape;
        if (info.shape == CheckShape::Unverifiable)
        {
            result.verdict = FieldVerdict::Unverifiable;
            result.line = info.reason;
            return result;
        }
        if (object == nullptr || engine.writeField == nullptr)
        {
            result.verdict = FieldVerdict::Unverifiable;
            result.line = "no probe object or field writer";
            return result;
        }

        const std::int64_t probeScalar = 90;
        const std::string probeText = "ck2net_selfcheck";
        const std::string probeClause = "ck2net_selfcheck = 1";
        std::vector<std::string> probeItems;
        probeItems.push_back("ck2net_selfcheck_a");
        probeItems.push_back("ck2net_selfcheck_b");

        std::vector<const char*> itemPointers;
        for (const std::string& item : probeItems)
            itemPointers.push_back(item.c_str());

        DeclaredField wire{};
        wire.field = field.script;
        wire.type = static_cast<std::uint32_t>(field.type);
        if (info.shape == CheckShape::Scalar)
        {
            wire.integer = probeScalar;
        }
        else if (info.shape == CheckShape::String)
        {
            wire.text = probeText.c_str();
        }
        else if (info.shape == CheckShape::StringList)
        {
            wire.items = itemPointers.data();
            wire.itemCount = static_cast<std::uint32_t>(itemPointers.size());
        }
        else
        {
            wire.text = probeClause.c_str();
        }

        char error[256] = {};
        if (!engine.writeField(kind, object, field, wire, false, error, sizeof(error)))
        {
            result.verdict = FieldVerdict::Unverifiable;
            result.line = std::string("the field writer refused the probe value: ") +
                          (error[0] != '\0' ? error : "no reason");
            return result;
        }

        if (info.shape == CheckShape::Clause)
        {
            if (view.checkClause == nullptr)
            {
                result.verdict = FieldVerdict::Unverifiable;
                result.line = "the host has no clause evaluator";
                return result;
            }
            if (!view.checkClause(kind, object, field, probeClause.c_str()))
            {
                result.verdict = FieldVerdict::Mismatch;
                result.line = std::string("kind '") + kind.kind + "' field '" + field.script +
                              "': wrote " + Quote(probeClause) + ", engine does not see it";
                return result;
            }
            result.verdict = FieldVerdict::Verified;
            return result;
        }

        if (view.read == nullptr)
        {
            result.verdict = FieldVerdict::Unverifiable;
            result.line = "the host supplies no engine view";
            return result;
        }
        ScriptReading reading;
        if (!view.read(kind, object, field, reading) || !reading.visible)
        {
            result.verdict = FieldVerdict::Unverifiable;
            result.line = reading.reason != nullptr && reading.reason[0] != '\0'
                              ? reading.reason
                              : "the engine exposes no script view for this field";
            return result;
        }

        std::string ours;
        std::string theirs;
        bool agree = false;
        switch (info.shape)
        {
        case CheckShape::Scalar:
        {
            std::int64_t value = 0;
            if (!ReadScalarAt(object, kind.size, field.offset, field.width, field.type, value))
            {
                result.verdict = FieldVerdict::Mismatch;
                result.line = std::string("kind '") + kind.kind + "' field '" + field.script +
                              "': the descriptor offset " + Hex(field.offset) +
                              " is unreadable";
                return result;
            }
            agree = value == reading.integer;
            ours = std::to_string(value);
            theirs = std::to_string(reading.integer);
            break;
        }
        case CheckShape::String:
        {
            std::string value;
            if (!ReadStringAt(object, kind.size, field.offset, value))
            {
                result.verdict = FieldVerdict::Mismatch;
                result.line = std::string("kind '") + kind.kind + "' field '" + field.script +
                              "': the descriptor offset " + Hex(field.offset) +
                              " is not a string";
                return result;
            }
            agree = value == reading.text;
            ours = Quote(value);
            theirs = Quote(reading.text);
            break;
        }
        case CheckShape::StringList:
        {
            std::vector<std::string> value;
            if (!ReadStringListAt(object, kind.size, field.offset, value))
            {
                result.verdict = FieldVerdict::Mismatch;
                result.line = std::string("kind '") + kind.kind + "' field '" + field.script +
                              "': the descriptor offset " + Hex(field.offset) +
                              " is not a string list";
                return result;
            }
            agree = value == reading.items;
            ours = DescribeList(value);
            theirs = DescribeList(reading.items);
            break;
        }
        default:
            break;
        }

        if (!agree)
        {
            result.verdict = FieldVerdict::Mismatch;
            result.line = std::string("ck2se: content: self-check: kind '") + kind.kind +
                          "' field '" + field.script + "': descriptor " + ours + ", engine " +
                          theirs;
            return result;
        }
        result.verdict = FieldVerdict::Verified;
        return result;
    }

    inline KindCheckResult CheckProbe(const Ck2NetKindDesc& kind, void* object,
                                      const Engine& engine, const ScriptView& view)
    {
        KindCheckResult result;
        if (kind.fields == nullptr)
            return result;
        for (std::uint32_t index = 0; index < kind.fieldCount; ++index)
        {
            FieldCheckResult one = CheckField(kind, object, kind.fields[index], engine, view);
            switch (one.verdict)
            {
            case FieldVerdict::Verified: ++result.verified; break;
            case FieldVerdict::Mismatch: ++result.mismatched; break;
            default: ++result.unverifiable; break;
            }
            result.fields.push_back(std::move(one));
        }
        return result;
    }
}
}

#endif // CK2NET_CONTENT_SELFCHECK_H
