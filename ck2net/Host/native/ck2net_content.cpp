// The content applier: one kind is applied whole or not at all. A refusal before the first
// insert leaves zero objects of that kind.

#include "ck2net_content.h"
#include "ck2net_content_self_check.h"

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unordered_set>

namespace ck2net
{
namespace content
{
namespace
{
    constexpr int kLogInfo = 0;
    constexpr int kLogWarning = 1;
    constexpr int kLogError = 2;

    bool IsCtorScalar(Ck2NetValueType type)
    {
        switch (type)
        {
        case Ck2NetValueType::Int8:
        case Ck2NetValueType::Int32:
        case Ck2NetValueType::Int64:
        case Ck2NetValueType::Bool:
        case Ck2NetValueType::Float:
        case Ck2NetValueType::Enum:
            return true;
        default:
            return false;
        }
    }

    bool IsStringLike(Ck2NetValueType type)
    {
        return type == Ck2NetValueType::String || type == Ck2NetValueType::StringList;
    }

    bool IsCultureFreeText(const char* script)
    {
        if (script == nullptr) return false;
        for (const char* freeText : {"male_patronym", "female_patronym", "from_dynasty_prefix",
                                     "from_dynasty_suffix", "bastard_dynasty_prefix"})
        {
            if (std::strcmp(script, freeText) == 0) return true;
        }
        return false;
    }

    bool IsOrdinalSaved(Ck2NetSave save)
    {
        return save == Ck2NetSave::Ordinal || save == Ck2NetSave::NameAndOrdinal;
    }

    bool IsOrdinalRule(Ck2NetIdRule rule) { return rule == Ck2NetIdRule::NextOrdinal; }

    // The highest id the store can hold: 4 bytes (or an unset width) is the whole 32-bit space.
    // A trait id is stored and saved as u16 by the character trait vector and the save writer
    // (0x1401E8E50#L54, 0x1401E93B0#L27, 0x14022CC40#L237), so the trait ordinal space ends at
    // 0xFFFF even though its own id field is 4 bytes.
    std::uint32_t OrdinalLimit(const Ck2NetKindDesc& kind)
    {
        if (kind.kind != nullptr && std::strcmp(kind.kind, "trait") == 0)
            return 0xFFFFu;
        if (kind.idWidth == 0 || kind.idWidth >= 4)
            return 0xFFFFFFFFu;
        return (1u << (8u * kind.idWidth)) - 1u;
    }

    // The id a built or written object answers after the build pass: the descriptor's id field
    // when the kind carries one, else the assigned ordinal, else -1 (the engine does not number
    // the kind).
    std::int32_t AppliedObjectId(const Ck2NetKindDesc& kind, std::uint32_t ordinal, void* object)
    {
        if (object != nullptr && kind.idField != 0)
        {
            const std::uint32_t width = kind.idWidth != 0 ? kind.idWidth : 4u;
            if (width == 2u || width == 4u)
            {
                if (kind.idField + width <= kind.size)
                {
                    const auto* bytes =
                        static_cast<const unsigned char*>(object) + kind.idField;
                    if (width == 2u)
                    {
                        std::uint16_t value = 0;
                        std::memcpy(&value, bytes, sizeof(value));
                        return static_cast<std::int32_t>(value);
                    }
                    std::int32_t value = 0;
                    std::memcpy(&value, bytes, sizeof(value));
                    return value;
                }
            }
        }
        if (IsOrdinalRule(kind.idRule))
            return static_cast<std::int32_t>(ordinal);
        return -1;
    }

    const Ck2NetFieldDesc* FindField(const Ck2NetKindDesc& kind, const char* script)
    {
        if (script == nullptr)
            return nullptr;
        for (std::uint32_t index = 0; index < kind.fieldCount; ++index)
        {
            if (std::strcmp(kind.fields[index].script, script) == 0)
                return &kind.fields[index];
        }
        return nullptr;
    }

    std::int64_t IntegerOr(const char* text, std::int64_t fallback)
    {
        if (text == nullptr || text[0] == '\0')
            return fallback;
        return std::strtoll(text, nullptr, 0);
    }

    std::string Trim(const std::string& text)
    {
        std::size_t begin = 0;
        std::size_t end = text.size();
        while (begin < end && (text[begin] == ' ' || text[begin] == '\t'))
            ++begin;
        while (end > begin && (text[end - 1] == ' ' || text[end - 1] == '\t'))
            --end;
        return text.substr(begin, end - begin);
    }
}
}
}

namespace ck2net
{
namespace content
{

Applier::Applier(const Host& host) : _host(host)
{
}

Applier::~Applier() = default;

void Applier::Clear()
{
    _declarations.clear();
    _state.clear();
    _sequence = 0;
}

const Ck2NetKindDesc* Applier::FindKind(const char* kind) const
{
    if (kind == nullptr || _host.kinds == nullptr)
        return nullptr;
    for (std::uint32_t index = 0; index < _host.kindCount; ++index)
    {
        const Ck2NetKindDesc* candidate = _host.kinds[index];
        if (candidate == nullptr)
            continue;
        if (std::strcmp(candidate->kind, kind) == 0)
            return candidate;
        // A requires entry may name the content family (job_actions) rather than the singular
        // descriptor kind (job_action); the family is the manifest family column.
        if (candidate->family != nullptr && std::strcmp(candidate->family, kind) == 0)
            return candidate;
    }
    return nullptr;
}

KindState Applier::StateOf(const char* kind) const
{
    if (kind == nullptr)
        return KindState::Unseen;
    const auto found = _state.find(kind);
    return found == _state.end() ? KindState::Unseen : found->second;
}

void Applier::LogLine(int level, const char* line) const
{
    if (_host.log != nullptr)
        _host.log(level, line);
}

void Applier::Logf(int level, const char* format, ...) const
{
    char line[1024] = {};
    va_list arguments;
    va_start(arguments, format);
    std::vsnprintf(line, sizeof(line), format, arguments);
    va_end(arguments);
    LogLine(level, line);
}

void Applier::RefuseKind(const Ck2NetKindDesc& kind, const char* modId, const char* what)
{
    Logf(kLogError, "ck2se: content: mod '%s' kind '%s' skipped: %s",
         modId != nullptr && modId[0] != '\0' ? modId : "?", kind.kind, what);
}

bool Applier::Declare(const char* kind, const Declaration& declaration)
{
    if (kind == nullptr || kind[0] == '\0' || declaration.modId == nullptr ||
        declaration.modId[0] == '\0' || declaration.name == nullptr ||
        declaration.name[0] == '\0')
    {
        Logf(kLogError, "ck2se: content: a declaration is missing its kind, mod or name - refused");
        return false;
    }
    if (declaration.fieldCount > 0 && declaration.fields == nullptr)
    {
        Logf(kLogError, "ck2se: content: mod '%s' kind '%s' declaration '%s' has no field array - refused",
             declaration.modId, kind, declaration.name);
        _state[kind] = KindState::Refused;
        return false;
    }

    StoredDeclaration stored;
    stored.kind = kind;
    stored.modId = declaration.modId;
    stored.name = declaration.name;
    stored.order = declaration.order;
    stored.hasOrder = declaration.hasOrder != 0;
    stored.sequence = _sequence++;

    for (std::uint32_t index = 0; index < declaration.fieldCount; ++index)
    {
        const DeclaredField& wire = declaration.fields[index];
        if (wire.field == nullptr || wire.field[0] == '\0')
        {
            Logf(kLogError,
                 "ck2se: content: mod '%s' kind '%s' declaration '%s' has a field without a name - refused",
                 declaration.modId, kind, declaration.name);
            _state[kind] = KindState::Refused;
            return false;
        }
        StoredField field;
        field.field = wire.field;
        field.type = wire.type;
        field.integer = wire.integer;
        if (wire.text != nullptr)
            field.text = wire.text;
        for (std::uint32_t item = 0; item < wire.itemCount; ++item)
        {
            if (wire.items != nullptr && wire.items[item] != nullptr)
                field.items.emplace_back(wire.items[item]);
        }
        stored.fields.push_back(std::move(field));
    }

    _declarations.push_back(std::move(stored));
    return true;
}

std::size_t Applier::ApplyAll()
{
    std::size_t appended = 0;
    for (std::uint32_t index = 0; index < _host.kindCount; ++index)
    {
        const Ck2NetKindDesc* kind = _host.kinds[index];
        if (kind == nullptr)
            continue;
        const KindState state = ApplyKind(*kind);
        if (state == KindState::Appended || state == KindState::Partial)
            ++appended;
    }

    std::unordered_set<std::string> reported;
    for (const StoredDeclaration& declaration : _declarations)
    {
        if (FindKind(declaration.kind.c_str()) != nullptr)
            continue;
        const std::string key = declaration.kind + "\n" + declaration.modId;
        if (!reported.insert(key).second)
            continue;
        Logf(kLogError, "ck2se: content: mod '%s' kind '%s' skipped: kind is not in this build",
             declaration.modId.c_str(), declaration.kind.c_str());
    }
    return appended;
}

KindState Applier::ApplyKind(const Ck2NetKindDesc& kind)
{
    const auto known = _state.find(kind.kind);
    if (known != _state.end() && known->second != KindState::Unseen)
        return known->second;

    std::vector<const StoredDeclaration*> declarations;
    for (const StoredDeclaration& declaration : _declarations)
    {
        if (declaration.kind == kind.kind)
            declarations.push_back(&declaration);
    }
    if (declarations.empty())
        return KindState::Unseen; // the base game already loaded it; nothing of ours to append

    const char* modId = declarations.front()->modId.c_str();
    _state[kind.kind] = KindState::Working;

    if (kind.requiresKinds != nullptr && kind.requiresKinds[0] != '\0')
    {
        // A required kind may be named by its manifest family (job_actions -> job_action).
        const std::string requiredList(kind.requiresKinds);
        std::size_t start = 0;
        while (start <= requiredList.size())
        {
            std::size_t end = requiredList.find(';', start);
            if (end == std::string::npos)
                end = requiredList.size();
            const std::string required = Trim(requiredList.substr(start, end - start));
            if (!required.empty())
            {
                const Ck2NetKindDesc* requiredKind = FindKind(required.c_str());
                if (requiredKind == nullptr)
                {
                    Logf(kLogError,
                         "ck2se: content: mod '%s' kind '%s' skipped: requires '%s', which is not in this build",
                         modId, kind.kind, required.c_str());
                    _state[kind.kind] = KindState::Refused;
                    return KindState::Refused;
                }
                const KindState requiredState = ApplyKind(*requiredKind);
                if (requiredState == KindState::Working ||
                    requiredState == KindState::Refused)
                {
                    Logf(kLogError,
                         "ck2se: content: mod '%s' kind '%s' skipped: requires '%s', which was not appended",
                         modId, kind.kind, required.c_str());
                    _state[kind.kind] = KindState::Refused;
                    return KindState::Refused;
                }
            }
            if (end == requiredList.size())
                break;
            start = end + 1;
        }
    }

    void* registry = nullptr;
    std::uint32_t maxOrdinal = 0;
    if (!Bind(kind, modId, registry, maxOrdinal))
    {
        _state[kind.kind] = KindState::Refused;
        return KindState::Refused;
    }

    std::vector<ResolvedDeclaration> resolved;
    if (!Validate(kind, declarations, registry, resolved, maxOrdinal))
    {
        _state[kind.kind] = KindState::Refused;
        return KindState::Refused;
    }

    std::vector<void*> objects;
    std::vector<void*> appliedObjects;
    if (!Build(kind, resolved, registry, objects, appliedObjects))
    {
        _state[kind.kind] = KindState::Refused;
        return KindState::Refused;
    }

    // All NextOrdinal kinds carry their id field from construct ($name,$ordinal), the after-insert
    // fan-out rewrites objective's ordinal, and no kind assigns its id in the finaliser, so the
    // id is read here before the finaliser runs.
    if (_host.engine.applied != nullptr)
    {
        const std::size_t count =
            resolved.size() < appliedObjects.size() ? resolved.size() : appliedObjects.size();
        for (std::size_t index = 0; index < count; ++index)
        {
            const ResolvedDeclaration& item = resolved[index];
            const std::int32_t id = AppliedObjectId(kind, item.ordinal, appliedObjects[index]);
            _host.engine.applied(kind, item.stored->modId.c_str(), item.stored->name.c_str(), id);
        }
    }

    bool finalised = true;
    if (kind.finaliserScope == Ck2NetScope::Collection)
    {
        finalised = _host.engine.finaliseCollection == nullptr ||
                    _host.engine.finaliseCollection(kind, registry);
    }
    else if (kind.finaliserScope == Ck2NetScope::Object)
    {
        for (void* object : objects)
        {
            if (_host.engine.finalise == nullptr ||
                !_host.engine.finalise(kind, object))
            {
                finalised = false;
                break;
            }
        }
    }

    if (!finalised)
    {
        Logf(kLogError,
             "ck2se: content: kind '%s' appended %zu object(s), finaliser failed: the pass reported failure",
             kind.kind, objects.size());
        if (_host.engine.reset != nullptr)
            _host.engine.reset(kind, registry);
        _state[kind.kind] = KindState::Partial;
        return KindState::Partial;
    }

    _state[kind.kind] = KindState::Appended;
    return KindState::Appended;
}

bool Applier::Bind(const Ck2NetKindDesc& kind, const char* modId, void*& registry,
                   std::uint32_t& maxOrdinal)
{
    const Engine& engine = _host.engine;
    registry = nullptr;
    maxOrdinal = 0;

    if (kind.status != Ck2NetStatus::Proved)
    {
        RefuseKind(kind, modId, "status is inferred; no declaration is applied");
        return false;
    }
    if (kind.insert.kind == Ck2NetInsert::Slot)
    {
        // A fixed-slot registry (holding_type: 9 slots allocated before parsing) can never take
        // an appended object; this is the first refusal so it does not read as a missing ctor.
        RefuseKind(kind, modId, "slot insert is not implemented in this build");
        return false;
    }
    if (engine.resolveId == nullptr || engine.allocate == nullptr ||
        engine.deallocate == nullptr || engine.construct == nullptr ||
        engine.writeField == nullptr)
    {
        RefuseKind(kind, modId, "the host does not supply the build seam");
        return false;
    }
    if (kind.ctor == 0)
    {
        // council_voting has no ctor function: the plugin's ContentConstruct replicates the
        // loader's inline creation (0x140409450#L252-L311). Any other kind built inline in its
        // loader (defined_text is the case: 0x140463530#L208-L216) has no bespoke builder here.
        if (std::strcmp(kind.kind, "council_voting") != 0)
        {
            Logf(kLogError,
                 "ck2se: content: mod '%s' kind '%s' skipped: the descriptor names no in-place "
                 "constructor (the loader builds the object inline) and this build has no bespoke "
                 "builder for it - nothing of this kind is built",
                 modId, kind.kind);
            return false;
        }
    }
    else if (engine.resolveId(kind.ctor) == nullptr)
    {
        Logf(kLogError,
             "ck2se: content: mod '%s' kind '%s' skipped: ctor id %u unresolved in this build",
             modId, kind.kind, kind.ctor);
        return false;
    }
    if (kind.prepare != 0 &&
        (engine.resolveId(kind.prepare) == nullptr || engine.prepare == nullptr))
    {
        Logf(kLogError,
             "ck2se: content: mod '%s' kind '%s' skipped: prepare id %u unresolved in this build",
             modId, kind.kind, kind.prepare);
        return false;
    }

    switch (kind.insert.kind)
    {
    case Ck2NetInsert::HashVector:
        if (kind.insert.helper == 0 || engine.resolveId(kind.insert.helper) == nullptr)
        {
            Logf(kLogError,
                 "ck2se: content: mod '%s' kind '%s' skipped: insert id %u unresolved in this build",
                 modId, kind.kind, kind.insert.helper);
            return false;
        }
        if (kind.insert.push == 0 || engine.resolveId(kind.insert.push) == nullptr)
        {
            Logf(kLogError,
                 "ck2se: content: mod '%s' kind '%s' skipped: push id %u unresolved in this build",
                 modId, kind.kind, kind.insert.push);
            return false;
        }
        if (engine.insertHash == nullptr || engine.insertVector == nullptr)
        {
            RefuseKind(kind, modId, "the host does not supply the A1 insert");
            return false;
        }
        break;
    case Ck2NetInsert::Vector:
        if (kind.insert.push == 0 || engine.resolveId(kind.insert.push) == nullptr)
        {
            Logf(kLogError,
                 "ck2se: content: mod '%s' kind '%s' skipped: push id %u unresolved in this build",
                 modId, kind.kind, kind.insert.push);
            return false;
        }
        if (engine.insertVector == nullptr)
        {
            RefuseKind(kind, modId, "the host does not supply the vector insert");
            return false;
        }
        break;
    case Ck2NetInsert::TokenHashVector:
        if (kind.insert.push == 0 || engine.resolveId(kind.insert.push) == nullptr)
        {
            Logf(kLogError,
                 "ck2se: content: mod '%s' kind '%s' skipped: push id %u unresolved in this build",
                 modId, kind.kind, kind.insert.push);
            return false;
        }
        if (engine.insertHash == nullptr || engine.insertVector == nullptr)
        {
            RefuseKind(kind, modId, "the host does not supply the token-keyed insert");
            return false;
        }
        break;
    case Ck2NetInsert::Parent:
        if (kind.parent.kind == nullptr || kind.parent.kind[0] == '\0' ||
            kind.parent.createId == 0 || engine.resolveId(kind.parent.createId) == nullptr)
        {
            Logf(kLogError,
                 "ck2se: content: mod '%s' kind '%s' skipped: the parent kind or its link helper "
                 "is unresolved in this build",
                 modId, kind.kind);
            return false;
        }
        if (kind.insert.helper == 0 || engine.resolveId(kind.insert.helper) == nullptr ||
            kind.insert.push == 0 || engine.resolveId(kind.insert.push) == nullptr)
        {
            Logf(kLogError,
                 "ck2se: content: mod '%s' kind '%s' skipped: the child hash insert or push id is "
                 "unresolved in this build",
                 modId, kind.kind);
            return false;
        }
        if (engine.linkParent == nullptr || engine.insertHash == nullptr ||
            engine.insertVector == nullptr)
        {
            RefuseKind(kind, modId, "the host does not supply the parent insert");
            return false;
        }
        break;
    case Ck2NetInsert::Value:
        // Shape E: the vector owns the record inline, so the append's growth helper is the
        // vector's own reallocation and there is no element to point at.
        if (kind.insert.push == 0 || engine.resolveId(kind.insert.push) == nullptr)
        {
            Logf(kLogError,
                 "ck2se: content: mod '%s' kind '%s' skipped: grow id %u unresolved in this build",
                 modId, kind.kind, kind.insert.push);
            return false;
        }
        if (engine.insertVector == nullptr)
        {
            RefuseKind(kind, modId, "the host does not supply the value insert");
            return false;
        }
        break;
    case Ck2NetInsert::Slot:
        RefuseKind(kind, modId, "slot insert is not implemented in this build");
        return false;
    default:
        RefuseKind(kind, modId, "shape is not implemented in this build");
        return false;
    }

    if (kind.finaliserScope != Ck2NetScope::None)
    {
        if (kind.finaliser == 0)
        {
            RefuseKind(kind, modId, "finaliser id is unknown (scope is not none)");
            return false;
        }
        if (engine.resolveId(kind.finaliser) == nullptr)
        {
            Logf(kLogError,
                 "ck2se: content: mod '%s' kind '%s' skipped: finaliser id %u unresolved in this build",
                 modId, kind.kind, kind.finaliser);
            return false;
        }
        if (kind.finaliserScope == Ck2NetScope::Object && engine.finalise == nullptr)
        {
            RefuseKind(kind, modId, "the host does not supply the object finaliser");
            return false;
        }
        if (kind.finaliserScope == Ck2NetScope::Collection &&
            engine.finaliseCollection == nullptr)
        {
            RefuseKind(kind, modId, "the host does not supply the collection finaliser");
            return false;
        }
    }

    if (kind.registry.rva == 0 || engine.resolveRva == nullptr ||
        (registry = engine.resolveRva(kind.registry.rva)) == nullptr)
    {
        // The rva is an offset into the game image. A host that is not the game resolves
        // nothing, and the one line says so instead of building into a wild pointer.
        char line[200] = {};
        std::snprintf(line, sizeof(line),
                      "registry rva 0x%x is outside the host module's image (the game's registry "
                      "is not in this process); nothing of this kind is built",
                      kind.registry.rva);
        RefuseKind(kind, modId, line);
        return false;
    }
    if (kind.registry.indirect != 0)
    {
        void* object = *static_cast<void**>(registry);
        if (object == nullptr)
        {
            RefuseKind(kind, modId, "the registry pointer resolved to nothing");
            return false;
        }
        registry = object;
    }
    registry = static_cast<unsigned char*>(registry) + kind.registry.add;

    const KindAudit audit = AuditKind(kind);
    if (audit.failed)
    {
        RefuseKind(kind, modId, audit.line.c_str());
        return false;
    }

    for (std::uint32_t index = 0; index < kind.fieldCount; ++index)
    {
        const Ck2NetFieldDesc& field = kind.fields[index];
        if (!IsValidFieldWidth(field.width))
        {
            Logf(kLogError,
                 "ck2se: content: mod '%s' kind '%s' field '%s' skipped: width %u is not in the closed set",
                 modId, kind.kind, field.script, field.width);
            return false;
        }
        if (field.width > 0 && field.offset + field.width > kind.size)
        {
            Logf(kLogError,
                 "ck2se: content: mod '%s' kind '%s' field '%s' skipped: offset 0x%x plus width %u exceeds size 0x%x",
                 modId, kind.kind, field.script, field.offset, field.width, kind.size);
            return false;
        }
        if (field.write == nullptr || field.write[0] == '\0')
        {
            Logf(kLogError,
                 "ck2se: content: mod '%s' kind '%s' field '%s' skipped: no write adapter",
                 modId, kind.kind, field.script);
            return false;
        }
        if ((field.access & kCtorArg) != 0 && !IsCtorScalar(field.type))
        {
            Logf(kLogError,
                 "ck2se: content: mod '%s' kind '%s' field '%s' skipped: ctor argument type has no thunk",
                 modId, kind.kind, field.script);
            return false;
        }
    }

    std::uint32_t ctorArguments = 0;
    for (std::uint32_t index = 0; index < kind.fieldCount; ++index)
    {
        if ((kind.fields[index].access & kCtorArg) != 0)
            ++ctorArguments;
    }
    if (ctorArguments > kMaxCtorArguments)
    {
        Logf(kLogError,
             "ck2se: content: mod '%s' kind '%s' skipped: ctor needs %u argument fields, this build supports %u",
             modId, kind.kind, ctorArguments, kMaxCtorArguments);
        return false;
    }

    if (IsOrdinalRule(kind.idRule))
    {
        const std::uint32_t idWidth = kind.idWidth != 0 ? kind.idWidth : 4u;
        if (kind.idField + idWidth > kind.size)
        {
            RefuseKind(kind, modId, "the ordinal field lies outside the object");
            return false;
        }
        if (engine.maxOrdinal == nullptr)
        {
            RefuseKind(kind, modId, "the ordinal scan is unavailable");
            return false;
        }
        maxOrdinal = engine.maxOrdinal(kind, registry);
        if (OrdinalLimit(kind) != 0xFFFFFFFFu && maxOrdinal >= OrdinalLimit(kind))
        {
            Logf(kLogError,
                 "ck2se: content: mod '%s' kind '%s' skipped: the ordinal space at +%#x is %u "
                 "bytes wide and holds no room past %u",
                 modId, kind.kind, kind.idField, idWidth, maxOrdinal);
            return false;
        }
    }
    return true;
}

bool Applier::Validate(const Ck2NetKindDesc& kind,
                       const std::vector<const StoredDeclaration*>& declarations, void* registry,
                       std::vector<ResolvedDeclaration>& resolved, std::uint32_t maxOrdinal) const
{
    const Engine& engine = _host.engine;

    std::unordered_set<std::string> declaredNames;
    for (const StoredDeclaration* declaration : declarations)
        declaredNames.insert(declaration->name);

    std::unordered_map<std::string, const StoredDeclaration*> claimed;
    for (const StoredDeclaration* declaration : declarations)
    {
        const auto found = claimed.find(declaration->name);
        if (found != claimed.end())
        {
            Logf(kLogError,
                 "ck2se: content: mod '%s' kind '%s' declaration '%s' refused: name already declared by '%s'",
                 declaration->modId.c_str(), kind.kind, declaration->name.c_str(),
                 found->second->modId.c_str());
            return false;
        }
        claimed.emplace(declaration->name, declaration);
    }

    // A kind that carries no field has nothing to write into a definition the registry already
    // answers, so Build's write-into-the-parsed-object path would accept the declaration and give
    // the mod an object of the engine's, not its own. Nicknames are the case: the name is the whole
    // definition. Refused before the first insert, so the kind builds nothing.
    if (kind.fieldCount == 0 && engine.findName != nullptr)
    {
        for (const StoredDeclaration* declaration : declarations)
        {
            if (engine.findName(kind, registry, declaration->name.c_str()) == nullptr)
                continue;
            Logf(kLogError,
                 "ck2se: content: mod '%s' kind '%s' declaration '%s' refused: the registry already "
                 "holds a definition with that name and a no-field kind cannot replace it",
                 declaration->modId.c_str(), kind.kind, declaration->name.c_str());
            return false;
        }
    }

    std::vector<const StoredDeclaration*> sorted = declarations;
    std::stable_sort(sorted.begin(), sorted.end(),
                     [](const StoredDeclaration* left, const StoredDeclaration* right) {
                         const int byMod = left->modId.compare(right->modId);
                         if (byMod != 0)
                             return byMod < 0;
                         if (left->order != right->order)
                             return left->order < right->order;
                         return left->sequence < right->sequence;
                     });

    std::unordered_map<std::string, std::unordered_map<std::int32_t, std::string>> ordersByMod;
    std::uint32_t nextOrdinal = maxOrdinal == 0xFFFFFFFFu ? maxOrdinal : maxOrdinal + 1;

    for (const StoredDeclaration* declaration : sorted)
    {
        ResolvedDeclaration item;
        item.stored = declaration;

        std::unordered_map<std::string, const StoredField*> byName;
        for (const StoredField& field : declaration->fields)
            byName[field.field] = &field; // a later record for the same key wins

        if (std::strcmp(kind.kind, "law") == 0)
        {
            const bool exists = engine.findName != nullptr &&
                engine.findName(kind, registry, declaration->name.c_str()) != nullptr;
            const auto sectionFound = byName.find("section");
            const auto groupFound = byName.find("group");
            if (exists)
            {
                if (sectionFound != byName.end())
                {
                    Logf(kLogError,
                         "ck2se: content: mod '%s' kind 'law' declaration '%s' refused: field "
                         "'section' cannot change on an existing law",
                         declaration->modId.c_str(), declaration->name.c_str());
                    return false;
                }
                if (groupFound != byName.end())
                {
                    Logf(kLogError,
                         "ck2se: content: mod '%s' kind 'law' declaration '%s' refused: field "
                         "'group' cannot change on an existing law",
                         declaration->modId.c_str(), declaration->name.c_str());
                    return false;
                }
            }
            else
            {
                const std::int64_t section =
                    sectionFound != byName.end() ? sectionFound->second->integer : 0;
                if (section < 0 || section > 3)
                {
                    Logf(kLogError,
                         "ck2se: content: mod '%s' kind 'law' declaration '%s' refused: field "
                         "'section' value %lld is outside 0..3",
                         declaration->modId.c_str(), declaration->name.c_str(),
                         static_cast<long long>(section));
                    return false;
                }
                if ((section == 0 || section == 3) &&
                    (groupFound == byName.end() || groupFound->second->text.empty()))
                {
                    Logf(kLogError,
                         "ck2se: content: mod '%s' kind 'law' declaration '%s' refused: a new %s "
                         "law requires a group",
                         declaration->modId.c_str(), declaration->name.c_str(),
                         section == 0 ? "laws" : "de_jure_laws");
                    return false;
                }
            }
        }

        if (std::strcmp(kind.kind, "government") == 0)
        {
            const bool exists = engine.findName != nullptr &&
                engine.findName(kind, registry, declaration->name.c_str()) != nullptr;
            static const char* const sectionFlags[] = {"feudal", "republic", "theocracy",
                                                       "tribal", "nomadic"};
            if (exists)
            {
                for (const char* flag : sectionFlags)
                {
                    if (byName.find(flag) == byName.end())
                        continue;
                    Logf(kLogError,
                         "ck2se: content: mod '%s' kind 'government' declaration '%s' refused: "
                         "field '%s' cannot change on an existing government (the section ctor "
                         "bits are create-only)",
                         declaration->modId.c_str(), declaration->name.c_str(), flag);
                    return false;
                }
            }
            else
            {
                int selected = 0;
                for (const char* flag : sectionFlags)
                {
                    const auto found = byName.find(flag);
                    if (found != byName.end() && found->second->integer != 0)
                        ++selected;
                }
                if (selected > 1)
                {
                    Logf(kLogError,
                         "ck2se: content: mod '%s' kind 'government' declaration '%s' refused: "
                         "%d section flags are set; a government belongs to exactly one section",
                         declaration->modId.c_str(), declaration->name.c_str(), selected);
                    return false;
                }
            }
        }

        if (std::strcmp(kind.kind, "building") == 0)
        {
            const bool exists = engine.findName != nullptr &&
                engine.findName(kind, registry, declaration->name.c_str()) != nullptr;
            if (exists)
            {
                for (const char* refused : {"prerequisites", "not_if_x_exists"})
                {
                    if (byName.find(refused) == byName.end())
                        continue;
                    Logf(kLogError,
                         "ck2se: content: mod '%s' kind 'building' declaration '%s' refused: field "
                         "'%s' cannot change on an existing building (the resolved prerequisite "
                         "pointers are not refreshed)",
                         declaration->modId.c_str(), declaration->name.c_str(), refused);
                    return false;
                }
            }
        }

        if (std::strcmp(kind.kind, "wonder") == 0)
        {
            for (const char* refused : {"stage", "background_overrides"})
            {
                if (byName.find(refused) == byName.end())
                    continue;
                Logf(kLogError,
                     "ck2se: content: mod '%s' kind 'wonder' declaration '%s' refused: field '%s' "
                     "is refused first cut",
                     declaration->modId.c_str(), declaration->name.c_str(), refused);
                return false;
            }
        }

        if (std::strcmp(kind.kind, "offmap_power") == 0)
        {
            for (const char* refused : {"holder_succession", "buttons", "icon_triggers",
                                        "monthly_currency_gain", "temple_names", "coa_religion"})
            {
                if (byName.find(refused) == byName.end())
                    continue;
                Logf(kLogError,
                     "ck2se: content: mod '%s' kind 'offmap_power' declaration '%s' refused: field "
                     "'%s' is a nested sub-object/pointer not carried first cut",
                     declaration->modId.c_str(), declaration->name.c_str(), refused);
                return false;
            }
        }

        if (std::strcmp(kind.kind, "trade_route") == 0 &&
            byName.find("path") != byName.end())
        {
            Logf(kLogError,
                 "ck2se: content: mod '%s' kind 'trade_route' declaration '%s' refused: field "
                 "'path' is a vector of 0x30-byte int-vector blocks - not carried first cut",
                 declaration->modId.c_str(), declaration->name.c_str());
            return false;
        }

        for (const auto& entry : byName)
        {
            const Ck2NetFieldDesc* desc = FindField(kind, entry.first.c_str());
            if (desc == nullptr)
            {
                Logf(kLogError,
                     "ck2se: content: mod '%s' kind '%s' declaration '%s' refused: field '%s' is not in the descriptor",
                     declaration->modId.c_str(), kind.kind, declaration->name.c_str(),
                     entry.first.c_str());
                return false;
            }
            if (desc->status == Ck2NetStatus::Inferred)
            {
                Logf(kLogError,
                     "ck2se: content: mod '%s' kind '%s' field '%s' refused: status inferred, no proving body",
                     declaration->modId.c_str(), kind.kind, desc->script);
                return false;
            }
            if ((desc->access & (kLoader | kDerived)) != 0 && (desc->access & kMod) == 0)
            {
                Logf(kLogError,
                     "ck2se: content: mod '%s' kind '%s' field '%s' refused: the loader owns it",
                     declaration->modId.c_str(), kind.kind, desc->script);
                return false;
            }

            const StoredField& value = *entry.second;
            if (desc->type == Ck2NetValueType::ParentName)
            {
                if (!CheckParentReference(kind, declaration->name.c_str(), desc->script,
                                          value.text.c_str(), declaration->modId.c_str()))
                    return false;
            }
            else if (IsStringLike(desc->type) &&
                     !(std::strcmp(kind.kind, "job_action") == 0 &&
                       std::strcmp(desc->script, "events") == 0) &&
                     !(std::strcmp(kind.kind, "culture") == 0 &&
                       IsCultureFreeText(desc->script)) &&
                     !(std::strcmp(kind.kind, "religion") == 0 &&
                       std::strcmp(desc->script, "intermarry") == 0) &&
                     !(std::strcmp(kind.kind, "government") == 0 && IsStringLike(desc->type)) &&
                     !(std::strcmp(kind.kind, "wonder") == 0) &&
                     !(std::strcmp(kind.kind, "wonder_upgrade") == 0) &&
                     !(std::strcmp(kind.kind, "offmap_power") == 0) &&
                     !(std::strcmp(kind.kind, "artifact") == 0) &&
                     !(std::strcmp(kind.kind, "bloodline") == 0) &&
                     !(std::strcmp(kind.kind, "objective") == 0) &&
                     !(std::strcmp(kind.kind, "execution_method") == 0) &&
                     !(std::strcmp(kind.kind, "religion_feature_group") == 0) &&
                     !(std::strcmp(kind.kind, "religion_feature") == 0))
            {
                // The job_action events list names events resolved by the object finaliser against
                // the event manager, not definitions in the kind's own registry.
                if (desc->type == Ck2NetValueType::String)
                {
                    if (!CheckReference(kind, registry, declaredNames,
                                        declaration->name.c_str(), desc->script,
                                        value.text.c_str(), declaration->modId.c_str()))
                        return false;
                }
                else
                {
                    for (const std::string& reference : value.items)
                    {
                        if (!CheckReference(kind, registry, declaredNames,
                                            declaration->name.c_str(), desc->script,
                                            reference.c_str(), declaration->modId.c_str()))
                            return false;
                    }
                }
            }
            item.fields.push_back(ResolvedField{desc, &value});
        }

        for (std::uint32_t index = 0; index < kind.fieldCount; ++index)
        {
            const Ck2NetFieldDesc& field = kind.fields[index];
            if ((field.access & kCtorArg) == 0)
                continue;
            const auto declared = byName.find(field.script);
            if (declared == byName.end() &&
                (field.defaultValue == nullptr || field.defaultValue[0] == '\0'))
            {
                Logf(kLogError,
                     "ck2se: content: mod '%s' kind '%s' declaration '%s' refused: required field '%s' is missing",
                     declaration->modId.c_str(), kind.kind, declaration->name.c_str(),
                     field.script);
                return false;
            }
            if (declared != byName.end() && !IsCtorScalar(field.type))
            {
                Logf(kLogError,
                     "ck2se: content: mod '%s' kind '%s' declaration '%s' refused: ctor argument field '%s' has no thunk",
                     declaration->modId.c_str(), kind.kind, declaration->name.c_str(),
                     field.script);
                return false;
            }
        }

        for (std::uint32_t index = 0; index < kind.fieldCount; ++index)
        {
            const Ck2NetFieldDesc& field = kind.fields[index];
            if ((field.access & kRequired) == 0)
                continue;
            if (byName.find(field.script) != byName.end())
                continue;
            Logf(kLogError,
                 "ck2se: content: mod '%s' kind '%s' declaration '%s' refused: required field '%s' is missing",
                 declaration->modId.c_str(), kind.kind, declaration->name.c_str(),
                 field.script);
            return false;
        }

        if (IsOrdinalSaved(kind.save))
        {
            if (!declaration->hasOrder)
            {
                Logf(kLogError,
                     "ck2se: content: mod '%s' kind '%s' declaration '%s' refused: order is required for a kind saved by ordinal",
                     declaration->modId.c_str(), kind.kind, declaration->name.c_str());
                return false;
            }
            auto& orders = ordersByMod[declaration->modId];
            const auto previous = orders.find(declaration->order);
            if (previous != orders.end())
            {
                Logf(kLogError,
                     "ck2se: content: mod '%s' kind '%s' declaration '%s' refused: order %d already used by '%s'",
                     declaration->modId.c_str(), kind.kind, declaration->name.c_str(),
                     declaration->order, previous->second.c_str());
                return false;
            }
            orders.emplace(declaration->order, declaration->name);
        }

        if (IsOrdinalRule(kind.idRule))
        {
            // A declaration naming a definition the registry already answers is written into that
            // object and never constructed: it must not consume an ordinal, or the next appended
            // object's id would no longer equal its index in the registry vector.
            const bool existing = engine.findName != nullptr &&
                engine.findName(kind, registry, declaration->name.c_str()) != nullptr;
            if (!existing)
            {
                if (nextOrdinal > OrdinalLimit(kind))
                {
                    Logf(kLogError,
                         "ck2se: content: mod '%s' kind '%s' declaration '%s' refused: the ordinal "
                         "space at +%#x is full at %u",
                         declaration->modId.c_str(), kind.kind, declaration->name.c_str(),
                         kind.idField, nextOrdinal);
                    return false;
                }
                item.ordinal = nextOrdinal;
                if (nextOrdinal != 0xFFFFFFFFu)
                    ++nextOrdinal;
            }
        }
        resolved.push_back(std::move(item));
    }
    return true;
}

bool Applier::CheckReference(const Ck2NetKindDesc& kind, void* registry,
                             const std::unordered_set<std::string>& declaredNames,
                             const char* ownName, const char* field, const char* reference,
                             const char* modId) const
{
    if (reference == nullptr || reference[0] == '\0')
    {
        Logf(kLogError,
             "ck2se: content: mod '%s' kind '%s' declaration '%s' refused: field '%s' has an empty reference",
             modId, kind.kind, ownName, field);
        return false;
    }
    if (std::strcmp(reference, ownName) == 0)
    {
        Logf(kLogError,
             "ck2se: content: mod '%s' kind '%s' declaration '%s' refused: prerequisite names itself",
             modId, kind.kind, ownName);
        return false;
    }
    if (declaredNames.find(reference) != declaredNames.end())
        return true;
    if (_host.engine.findName != nullptr &&
        _host.engine.findName(kind, registry, reference) != nullptr)
        return true;
    Logf(kLogError,
         "ck2se: content: mod '%s' kind '%s' declaration '%s' refused: prerequisite '%s' does not resolve",
         modId, kind.kind, ownName, reference);
    return false;
}

bool Applier::ResolveKindRegistry(const Ck2NetKindDesc& kind, void*& registry) const
{
    registry = nullptr;
    if (kind.registry.rva == 0 || _host.engine.resolveRva == nullptr)
        return false;
    void* root = _host.engine.resolveRva(kind.registry.rva);
    if (root == nullptr)
        return false;
    if (kind.registry.indirect != 0)
    {
        root = *static_cast<void**>(root);
        if (root == nullptr)
            return false;
    }
    registry = static_cast<unsigned char*>(root) + kind.registry.add;
    return true;
}

bool Applier::CheckParentReference(const Ck2NetKindDesc& kind, const char* ownName,
                                   const char* field, const char* reference,
                                   const char* modId) const
{
    const Ck2NetKindDesc* parent = FindKind(kind.parent.kind);
    if (parent == nullptr)
    {
        Logf(kLogError,
             "ck2se: content: mod '%s' kind '%s' declaration '%s' refused: field '%s' names parent "
             "kind '%s', which is not in this build",
             modId, kind.kind, ownName, field,
             kind.parent.kind != nullptr ? kind.parent.kind : "");
        return false;
    }
    if (reference == nullptr || reference[0] == '\0')
    {
        Logf(kLogError,
             "ck2se: content: mod '%s' kind '%s' declaration '%s' refused: field '%s' has an empty "
             "parent name",
             modId, kind.kind, ownName, field);
        return false;
    }
    void* parentRegistry = nullptr;
    if (!ResolveKindRegistry(*parent, parentRegistry))
    {
        Logf(kLogError,
             "ck2se: content: mod '%s' kind '%s' declaration '%s' refused: the parent registry "
             "cannot be resolved in this process",
             modId, kind.kind, ownName);
        return false;
    }
    if (_host.engine.findName != nullptr &&
        _host.engine.findName(*parent, parentRegistry, reference) != nullptr)
        return true;
    for (const StoredDeclaration& declaration : _declarations)
    {
        if (declaration.kind == parent->kind && declaration.name == reference)
            return true;
    }
    Logf(kLogError,
         "ck2se: content: mod '%s' kind '%s' declaration '%s' refused: field '%s' names unknown "
         "%s '%s'",
         modId, kind.kind, ownName, field, parent->kind, reference);
    return false;
}

bool Applier::Build(const Ck2NetKindDesc& kind,
                    const std::vector<ResolvedDeclaration>& resolved, void* registry,
                    std::vector<void*>& objects, std::vector<void*>& appliedObjects)
{
    Engine& engine = _host.engine;
    std::vector<void*> written;
    std::vector<std::string> objectNames;
    std::vector<std::string> parentNames;
    appliedObjects.clear();
    appliedObjects.reserve(resolved.size());
    auto discardBuilt = [&]() {
        if (engine.discardContent != nullptr) {
            for (std::size_t index = 0; index < objects.size(); ++index)
                engine.discardContent(kind, objectNames[index].c_str());
        }
        for (void* built : objects)
            engine.deallocate(built);
        objects.clear();
        objectNames.clear();
    };

    for (const ResolvedDeclaration& item : resolved)
    {
        // A name the registry already answers is the parsed definition's own object: write into it.
        // The loader's prepend would leave two objects under one name and make a later attach-by-name
        // ambiguous, so there is nothing to construct and nothing to insert.
        if (engine.findName != nullptr)
        {
            if (void* existing = engine.findName(kind, registry, item.stored->name.c_str()))
            {
                // A create-only field (an action list, or a flag the loader mirrors into caches)
                // cannot be written onto a shipped object: the cached side would go stale.
                for (const ResolvedField& candidate : item.fields)
                {
                    if ((candidate.desc->access & kCreateOnly) == 0)
                        continue;
                    Logf(kLogError,
                         "ck2se: content: mod '%s' kind '%s' declaration '%s' refused: field '%s' cannot change on an existing definition (create-only)",
                         item.stored->modId.c_str(), kind.kind, item.stored->name.c_str(),
                         candidate.desc->script);
                    for (void* built : objects)
                        engine.deallocate(built);
                    objects.clear();
                    return false;
                }
                if (!WriteFields(kind, item, existing, true))
                {
                    for (void* built : objects)
                        engine.deallocate(built);
                    objects.clear();
                    return false;
                }
                if (engine.writeExistingBlock != nullptr)
                    engine.writeExistingBlock(kind, existing, item.stored->name.c_str());
                // The host decides which post-insert fan-out is idempotent enough to re-run on
                // an existing object; the applier calls it for every existing write.
                if (engine.afterInsert != nullptr)
                    engine.afterInsert(kind, registry, existing, true);
                written.push_back(existing);
                appliedObjects.push_back(existing);
                continue;
            }
        }

        void* object = engine.allocate(kind.size);
        if (object == nullptr)
        {
            Logf(kLogError,
                 "ck2se: content: mod '%s' kind '%s' declaration '%s' refused: allocation of %u bytes failed",
                 item.stored->modId.c_str(), kind.kind, item.stored->name.c_str(), kind.size);
            discardBuilt();
            return false;
        }

        std::int64_t ctorValues[kMaxCtorArguments] = {};
        std::uint32_t ctorCount = 0;
        bool okay = true;
        for (std::uint32_t index = 0; index < kind.fieldCount && okay; ++index)
        {
            const Ck2NetFieldDesc& field = kind.fields[index];
            if ((field.access & kCtorArg) == 0)
                continue;
            const StoredField* value = nullptr;
            for (const ResolvedField& candidate : item.fields)
            {
                if (std::strcmp(candidate.desc->script, field.script) == 0)
                {
                    value = candidate.value;
                    break;
                }
            }
            if (ctorCount >= kMaxCtorArguments)
            {
                Logf(kLogError,
                     "ck2se: content: mod '%s' kind '%s' declaration '%s' refused: more than %u ctor arguments",
                     item.stored->modId.c_str(), kind.kind, item.stored->name.c_str(),
                     kMaxCtorArguments);
                okay = false;
                break;
            }
            if (value != nullptr)
                ctorValues[ctorCount++] = value->integer;
            else
                ctorValues[ctorCount++] = IntegerOr(field.defaultValue, 0);
        }
        if (!okay)
        {
            engine.deallocate(object);
            discardBuilt();
            return false;
        }

        std::string parentName;
        for (const ResolvedField& candidate : item.fields)
        {
            if (candidate.desc->type == Ck2NetValueType::ParentName)
                parentName = candidate.value->text;
        }

        engine.construct(kind, object, item.stored->name.c_str(), item.ordinal, ctorValues,
                         ctorCount);
        if (kind.prepare != 0 && engine.prepare != nullptr)
            engine.prepare(kind, object);

        if (!WriteFields(kind, item, object, false))
        {
            if (engine.discardContent != nullptr)
                engine.discardContent(kind, item.stored->name.c_str());
            engine.deallocate(object);
            discardBuilt();
            return false;
        }

        parentNames.push_back(parentName);
        objects.push_back(object);
        appliedObjects.push_back(object);
        objectNames.push_back(item.stored->name);
    }

    if (kind.insert.kind == Ck2NetInsert::Parent)
    {
        if (engine.linkParent == nullptr)
        {
            Logf(kLogError,
                 "ck2se: content: kind '%s' skipped: the host does not supply the parent link",
                 kind.kind);
            discardBuilt();
            return false;
        }
        for (std::size_t index = 0; index < objects.size(); ++index)
        {
            const char* parentName =
                parentNames[index].empty() ? nullptr : parentNames[index].c_str();
            if (!engine.linkParent(kind, registry, objects[index], parentName))
            {
                if (parentName != nullptr)
                    Logf(kLogError,
                         "ck2se: content: kind '%s' declaration refused: could not link to parent "
                         "kind '%s' named '%s'",
                         kind.kind, kind.parent.kind, parentName);
                else
                    Logf(kLogError,
                         "ck2se: content: kind '%s' declaration refused: could not attach the "
                         "default parent of kind '%s'",
                         kind.kind, kind.parent.kind);
                discardBuilt();
                return false;
            }
        }
    }

    for (void* object : objects)
    {
        if ((kind.insert.kind == Ck2NetInsert::HashVector ||
             kind.insert.kind == Ck2NetInsert::Parent ||
             kind.insert.kind == Ck2NetInsert::TokenHashVector) &&
            engine.insertHash != nullptr)
            engine.insertHash(kind, registry, object);
        if (engine.insertVector != nullptr)
            engine.insertVector(kind, registry, object);
        if (engine.afterInsert != nullptr)
            engine.afterInsert(kind, registry, object, false);
    }
    if (!written.empty())
        Logf(kLogInfo,
             "ck2se: content: kind '%s': %zu declaration(s) written into the object the registry already answers - nothing constructed, nothing inserted",
             kind.kind, written.size());
    return true;
}

bool Applier::WriteFields(const Ck2NetKindDesc& kind, const ResolvedDeclaration& item,
                          void* object, bool existing)
{
    Engine& engine = _host.engine;
    for (std::uint32_t index = 0; index < kind.fieldCount; ++index)
    {
        const Ck2NetFieldDesc& field = kind.fields[index];
        if ((field.access & kCtorArg) != 0 && (field.access & kMod) == 0)
            continue;
        const StoredField* value = nullptr;
        for (const ResolvedField& candidate : item.fields)
        {
            if (std::strcmp(candidate.desc->script, field.script) == 0)
            {
                value = candidate.value;
                break;
            }
        }
        if (value == nullptr)
            continue;

        DeclaredField wire{};
        wire.field = value->field.c_str();
        wire.type = value->type;
        wire.integer = value->integer;
        wire.text = value->text.empty() ? nullptr : value->text.c_str();
        std::vector<const char*> items;
        items.reserve(value->items.size());
        for (const std::string& entry : value->items)
            items.push_back(entry.c_str());
        wire.items = items.empty() ? nullptr : items.data();
        wire.itemCount = static_cast<std::uint32_t>(items.size());

        char error[256] = {};
        if (!engine.writeField(kind, object, field, wire, existing, error, sizeof(error)))
        {
            Logf(kLogError,
                 "ck2se: content: mod '%s' kind '%s' declaration '%s' refused: field '%s' could not be written%s%s",
                 item.stored->modId.c_str(), kind.kind, item.stored->name.c_str(), field.script,
                 error[0] != '\0' ? ": " : "", error);
            return false;
        }
    }
    return true;
}

}
}
