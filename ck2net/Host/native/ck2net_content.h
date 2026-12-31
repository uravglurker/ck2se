// The content applier: what turns a mod's declaration into an engine object.
//
// Standard-layout, trivially copyable wire structs, no STL across the boundary. Every
// engine call is supplied by the host, so the harness proves the sequence with a stand-in
// registry.

#ifndef CK2NET_CONTENT_H
#define CK2NET_CONTENT_H

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "ck2net_content_table.g.h"

namespace ck2net
{
namespace content
{
    struct DeclaredField
    {
        const char* field;        // the .txt key / script name the descriptor matches
        std::uint32_t type;       // Ck2NetValueType, a hint: the descriptor owns the type
        std::uint32_t reserved;
        std::int64_t integer;     // an int, an enum value, a bool or a float's bits
        const char* text;         // a string value, or null
        const char* const* items; // a string list, or null
        std::uint32_t itemCount;
        std::uint32_t itemsReserved;
    };

    struct Declaration
    {
        const char* modId;        // the mod the declaration came from
        const char* name;         // the registry key
        std::int32_t order;       // the deterministic append index, when hasOrder
        std::uint32_t hasOrder;
        const DeclaredField* fields;
        std::uint32_t fieldCount;
        std::uint32_t reserved;
    };

    static_assert(std::is_standard_layout_v<DeclaredField>,
                  "DeclaredField is part of the ABI wire shape");
    static_assert(std::is_trivially_copyable_v<DeclaredField>,
                  "DeclaredField is part of the ABI wire shape");
    static_assert(sizeof(DeclaredField) == 48, "DeclaredField layout is the wire ABI");
    static_assert(std::is_standard_layout_v<Declaration>,
                  "Declaration is part of the ABI wire shape");
    static_assert(std::is_trivially_copyable_v<Declaration>,
                  "Declaration is part of the ABI wire shape");
    static_assert(sizeof(Declaration) == 40, "Declaration layout is the wire ABI");

    // The engine seam. Every function is supplied by the host.
    struct Engine
    {
    // CK2AL id -> address, or null. Bind proves the ctor, prepare, insert, push and finaliser.
        void* (*resolveId)(std::uint32_t id);
        void* (*resolveRva)(std::uint32_t rva);
        void* (*allocate)(std::uint32_t size);
        void (*deallocate)(void* object);

    // `name` is UTF-8; `values` are the kCtorArg fields in descriptor order.
        void (*construct)(const Ck2NetKindDesc& kind, void* object, const char* name,
                          std::uint32_t ordinal, const std::int64_t* values,
                          std::uint32_t valueCount);
        void (*prepare)(const Ck2NetKindDesc& kind, void* object);
        void (*insertHash)(const Ck2NetKindDesc& kind, void* registry, void* object);
        void (*insertVector)(const Ck2NetKindDesc& kind, void* registry, void* object);
        bool (*finalise)(const Ck2NetKindDesc& kind, void* object);
        bool (*finaliseCollection)(const Ck2NetKindDesc& kind, void* registry);

        // Runs after the fields are written: on a new object after the insert (before the
        // finaliser), and on a modify-existing object too. `existing` is true for the latter so
        // a non-idempotent fan-out can skip it.
        void (*afterInsert)(const Ck2NetKindDesc& kind, void* registry, void* object,
                            bool existing);

        // Shape D: links a child to its parent after the construct and field writes, before the
        // insert. parentName is the declaration's parent-kind name (null for a kind whose
        // default parent applies, such as a law with no group).
        bool (*linkParent)(const Ck2NetKindDesc& kind, void* registry, void* object,
                           const char* parentName);

        bool (*writeField)(const Ck2NetKindDesc& kind, void* object,
                           const Ck2NetFieldDesc& field, const DeclaredField& value,
                           bool existing, char* error, std::size_t capacity);

        void* (*findName)(const Ck2NetKindDesc& kind, void* registry, const char* name);
        std::uint32_t (*maxOrdinal)(const Ck2NetKindDesc& kind, void* registry);
        void (*reset)(const Ck2NetKindDesc& kind, void* registry);

        // Writes a declaration's embedded payload (the modifier block) onto the parsed object the
        // registry already answers. Called after the descriptor fields on the modify-existing path
        // only; a constructed object gets its block from construct.
        void (*writeExistingBlock)(const Ck2NetKindDesc& kind, void* object, const char* name);

        // Drops any plugin state keyed by this declaration (the execution_method declaration
        // key -> object map) after a constructed object is discarded on a failed build.
        void (*discardContent)(const Ck2NetKindDesc& kind, const char* name);

        // Called once per resolved declaration after the build pass: `id` is the engine id the
        // built or written object carries at the kind's id field (or the assigned ordinal, or -1
        // when the kind has no engine id).
        void (*applied)(const Ck2NetKindDesc& kind, const char* modId, const char* name,
                        std::int32_t id);
    };

    struct Host
    {
        const Ck2NetKindDesc* const* kinds;
        std::uint32_t kindCount;
        Engine engine;
        void (*log)(int level, const char* line);
    };

    // A descriptor field whose current value the generic read entry can read back off a live
    // object: a scalar/enum/bool/float, a std::string, or a std::vector<std::string> stored at
    // the declared offset. Clause delegates, weighted blocks, option/action lists, parent links
    // and constant-int32 mode words have no plain stored value and are write-only. `readWidth`
    // is the byte width to read (4 for a width-0 trait-visibility alias, 0x20 for a string,
    // 0x18 for a string-list header, the field's own width for a scalar).
    inline bool FieldReadable(const Ck2NetKindDesc& kind, const Ck2NetFieldDesc& field,
                              std::uint32_t& readWidth)
    {
        readWidth = 0;
        if (field.offset > kind.size)
            return false;
        switch (field.type)
        {
        case Ck2NetValueType::Int8:
        case Ck2NetValueType::Int32:
        case Ck2NetValueType::Int64:
        case Ck2NetValueType::Bool:
        case Ck2NetValueType::Float:
        case Ck2NetValueType::Enum:
            if (field.width != 0)
            {
                if (field.width > 8u || field.offset + field.width > kind.size)
                    return false;
                readWidth = field.width;
                return true;
            }
            if (field.write != nullptr && std::strcmp(field.write, "trait-visibility") == 0 &&
                field.offset + sizeof(std::uint32_t) <= kind.size)
            {
                readWidth = sizeof(std::uint32_t);
                return true;
            }
            return false;
        case Ck2NetValueType::BitFlag:
            if (field.width == 0 && field.bit < 8u && field.offset < kind.size)
            {
                readWidth = 1u;
                return true;
            }
            return false;
        case Ck2NetValueType::String:
        case Ck2NetValueType::LocKey:
            if (field.width != 0 && field.width != 0x20u)
                return false;
            if (field.offset + 0x20u > kind.size)
                return false;
            readWidth = 0x20u;
            return true;
        case Ck2NetValueType::StringList:
        case Ck2NetValueType::LocKeyList:
            if (field.width != 0 && field.width != 0x18u)
                return false;
            if (field.offset + 0x18u > kind.size)
                return false;
            readWidth = 0x18u;
            return true;
        default:
            return false;
        }
    }

    // A kind is applied whole or not at all. Working is the cycle guard.
    enum class KindState : std::uint8_t { Unseen, Working, Appended, Refused, Partial };

    // Bind refuses a descriptor with more than this many ctor values.
    // A law passes one section selector; a government passes five section flags.
    inline constexpr std::uint32_t kMaxCtorArguments = 8;

    class Applier
    {
    public:
        explicit Applier(const Host& host);
        ~Applier();
        Applier(const Applier&) = delete;
        Applier& operator=(const Applier&) = delete;

        bool Declare(const char* kind, const Declaration& declaration);

        std::size_t ApplyAll();

        KindState StateOf(const char* kind) const;

        void Clear();

    private:
        struct StoredField
        {
            std::string field;
            std::uint32_t type = 0;
            std::int64_t integer = 0;
            std::string text;
            std::vector<std::string> items;
        };

        struct StoredDeclaration
        {
            std::string kind;
            std::string modId;
            std::string name;
            std::int32_t order = 0;
            bool hasOrder = false;
            std::uint64_t sequence = 0;
            std::vector<StoredField> fields;
        };

        struct ResolvedField
        {
            const Ck2NetFieldDesc* desc = nullptr;
            const StoredField* value = nullptr;
        };

        struct ResolvedDeclaration
        {
            const StoredDeclaration* stored = nullptr;
            std::uint32_t ordinal = 0;
            std::vector<ResolvedField> fields;
        };

        const Ck2NetKindDesc* FindKind(const char* kind) const;
        KindState ApplyKind(const Ck2NetKindDesc& kind);
        bool Bind(const Ck2NetKindDesc& kind, const char* modId, void*& registry,
                  std::uint32_t& maxOrdinal);
        bool Validate(const Ck2NetKindDesc& kind,
                      const std::vector<const StoredDeclaration*>& declarations, void* registry,
                      std::vector<ResolvedDeclaration>& resolved, std::uint32_t maxOrdinal) const;
        bool Build(const Ck2NetKindDesc& kind, const std::vector<ResolvedDeclaration>& resolved,
                   void* registry, std::vector<void*>& objects,
                   std::vector<void*>& appliedObjects);
        // Writes one declaration's fields onto an object that already exists. No construct, no
        // insert: the object is the one the registry answers by name.
        bool WriteFields(const Ck2NetKindDesc& kind, const ResolvedDeclaration& item, void* object,
                         bool existing);
        bool CheckReference(const Ck2NetKindDesc& kind, void* registry,
                            const std::unordered_set<std::string>& declaredNames,
                            const char* ownName, const char* field, const char* reference,
                            const char* modId) const;
        bool ResolveKindRegistry(const Ck2NetKindDesc& kind, void*& registry) const;
        bool CheckParentReference(const Ck2NetKindDesc& kind, const char* ownName, const char* field,
                                  const char* reference, const char* modId) const;
        void RefuseKind(const Ck2NetKindDesc& kind, const char* modId, const char* what);
        void LogLine(int level, const char* line) const;
        void Logf(int level, const char* format, ...) const;

        Host _host;
        std::vector<StoredDeclaration> _declarations;
        std::unordered_map<std::string, KindState> _state;
        std::uint64_t _sequence = 0;
    };
}
}

#endif // CK2NET_CONTENT_H
