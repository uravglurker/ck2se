// The content-applier fixture: a stand-in registry and an engine seam that records every call.

#include "ck2net_content_fixture.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace ck2net
{
namespace content
{
namespace
{
    ContentFixture* g_fixture = nullptr;

    void* FixtureResolveId(std::uint32_t id)
    {
        if (g_fixture == nullptr)
            return nullptr;
        if (id == g_fixture->ctorId)
            return g_fixture->missingCtor ? nullptr : reinterpret_cast<void*>(1);
        if (id == g_fixture->prepareId)
            return g_fixture->missingPrepare ? nullptr : reinterpret_cast<void*>(2);
        if (id == g_fixture->insertId)
            return g_fixture->missingInsert ? nullptr : reinterpret_cast<void*>(3);
        if (id == g_fixture->pushId)
            return g_fixture->missingPush ? nullptr : reinterpret_cast<void*>(4);
        if (id == g_fixture->finaliserId)
            return g_fixture->missingFinaliser ? nullptr : reinterpret_cast<void*>(5);
        if (id == g_fixture->minorTitleCtorId)
            return g_fixture->missingCtor ? nullptr : reinterpret_cast<void*>(6);
        if (id == g_fixture->minorTitleInsertId)
            return g_fixture->missingInsert ? nullptr : reinterpret_cast<void*>(7);
        if (id == g_fixture->opinionModifierCtorId)
            return g_fixture->missingCtor ? nullptr : reinterpret_cast<void*>(8);
        if (id == g_fixture->opinionModifierInsertId)
            return g_fixture->missingInsert ? nullptr : reinterpret_cast<void*>(9);
        if (id == g_fixture->eventModifierCtorId)
            return g_fixture->missingCtor ? nullptr : reinterpret_cast<void*>(10);
        if (id == g_fixture->eventModifierInsertId)
            return g_fixture->missingInsert ? nullptr : reinterpret_cast<void*>(11);
        return nullptr;
    }

    void* FixtureResolveRva(std::uint32_t rva)
    {
        if (g_fixture == nullptr || g_fixture->missingRegistry)
            return nullptr;
        // Every kind here roots its registry in a pointer cell: the slot holds the same stand-in
        // registry, and RegistryOf() undoes the kind's add offset.
        if (rva == g_fixture->registryRva || rva == g_fixture->indirectRegistryRva ||
            rva == g_fixture->opinionRegistryRva || rva == g_fixture->eventModifierRegistryRva)
            return &g_fixture->indirectRegistry;
        return nullptr;
    }

    void* FixtureAllocate(std::uint32_t size) { return std::calloc(size, 1); }

    void FixtureDeallocate(void* object) { std::free(object); }

    // The applier adds kind.registry.add to an indirect root, so a callback that is handed
    // base + add for this fixture's own registry subtracts it back.
    ContentFixture::Registry* RegistryOf(const Ck2NetKindDesc& kind, void* registry)
    {
        if (g_fixture == nullptr)
            return nullptr;
        auto* base = reinterpret_cast<unsigned char*>(&g_fixture->registry);
        if (registry == base + kind.registry.add)
            return &g_fixture->registry;
        return static_cast<ContentFixture::Registry*>(registry);
    }

    void FixtureConstruct(const Ck2NetKindDesc& kind, void* object, const char* name,
                          std::uint32_t ordinal, const std::int64_t* values,
                          std::uint32_t valueCount)
    {
        if (g_fixture == nullptr)
            return;
        ++g_fixture->constructCalls;
        g_fixture->calls.push_back(std::string("construct:") + name);

        auto* bytes = static_cast<unsigned char*>(object);
        const std::size_t capacity = kind.size > kind.nameOffset ? kind.size - kind.nameOffset : 0;
        const std::size_t length = std::strlen(name);
        const std::size_t copy = length + 1 < capacity ? length + 1 : (capacity > 0 ? capacity : 0);
        if (copy > 0)
            std::memcpy(bytes + kind.nameOffset, name, copy);
        const std::size_t idWidth = kind.idWidth != 0 ? kind.idWidth : sizeof(ordinal);
        if (kind.idField + idWidth <= kind.size)
            std::memcpy(bytes + kind.idField, &ordinal, idWidth);
        (void)values;
        (void)valueCount;
    }

    void StoreString(std::uint8_t* at, const char* text)
    {
        const std::size_t size = text != nullptr ? std::strlen(text) : 0;
        std::memset(at, 0, 0x20);
        const std::uint64_t length = size;
        const std::uint64_t capacity = size <= 15 ? 15 : size;
        // The engine's std::string is 0x20 bytes: data at +0, size at +0x10, capacity at +0x18.
        std::memcpy(at + 0x10, &length, sizeof(length));
        std::memcpy(at + 0x18, &capacity, sizeof(capacity));
        if (size <= 15)
        {
            if (size > 0)
                std::memcpy(at, text, size);
            return;
        }
        char* data = static_cast<char*>(std::malloc(size));
        if (data != nullptr)
            std::memcpy(data, text, size);
        const std::uint64_t pointer = reinterpret_cast<std::uint64_t>(data);
        std::memcpy(at, &pointer, sizeof(pointer));
    }

    void StoreStringList(std::uint8_t* at, const char* const* items, std::uint32_t count)
    {
        std::memset(at, 0, 0x18);
        if (count == 0)
            return;
        auto* buffer = static_cast<std::uint8_t*>(std::calloc(count, 0x20));
        if (buffer == nullptr)
            return;
        for (std::uint32_t index = 0; index < count; ++index)
            StoreString(buffer + index * 0x20,
                        items != nullptr && items[index] != nullptr ? items[index] : "");
        const std::uint64_t begin = reinterpret_cast<std::uint64_t>(buffer);
        const std::uint64_t end = begin + static_cast<std::uint64_t>(count) * 0x20;
        std::memcpy(at, &begin, sizeof(begin));
        std::memcpy(at + 8, &end, sizeof(end));
        std::memcpy(at + 0x10, &end, sizeof(end));
    }

    void FixturePrepare(const Ck2NetKindDesc& kind, void* object)
    {
        (void)kind;
        (void)object;
        if (g_fixture == nullptr)
            return;
        ++g_fixture->prepareCalls;
        g_fixture->calls.push_back("prepare");
    }

    void FixtureInsertHash(const Ck2NetKindDesc& kind, void* registry, void* object)
    {
        if (g_fixture == nullptr)
            return;
        ++g_fixture->hashCalls;
        const char* name = static_cast<const char*>(object) + kind.nameOffset;
        RegistryOf(kind, registry)->byName[name] = object;
        RegistryOf(kind, registry)->names[object] = name;
        g_fixture->calls.push_back(std::string("hash:") + name);
    }

    void FixtureInsertVector(const Ck2NetKindDesc& kind, void* registry, void* object)
    {
        (void)kind;
        if (g_fixture == nullptr)
            return;
        ++g_fixture->pushCalls;
        RegistryOf(kind, registry)->listed.push_back(object);
        auto found = RegistryOf(kind, registry)->names.find(object);
        g_fixture->calls.push_back(std::string("push:") +
                                   (found == RegistryOf(kind, registry)->names.end() ? "?" : found->second));
    }

    bool FixtureFinalise(const Ck2NetKindDesc& kind, void* object)
    {
        (void)kind;
        if (g_fixture == nullptr)
            return false;
        ++g_fixture->finaliseCalls;
        const char* name = static_cast<const char*>(object) + kind.nameOffset;
        g_fixture->calls.push_back(std::string("finalise:") + name);
        return !g_fixture->finaliserFails;
    }

    bool FixtureFinaliseCollection(const Ck2NetKindDesc& kind, void* registry)
    {
        (void)kind;
        (void)registry;
        if (g_fixture == nullptr)
            return false;
        ++g_fixture->finaliseCalls;
        g_fixture->calls.push_back("finalise:collection");
        return !g_fixture->finaliserFails;
    }

    bool FixtureWriteField(const Ck2NetKindDesc& kind, void* object,
                           const Ck2NetFieldDesc& field, const DeclaredField& value,
                           bool existing, char* error, std::size_t capacity)
    {
        (void)existing;
        if (g_fixture == nullptr)
        {
            std::snprintf(error, capacity, "no fixture");
            return false;
        }
        ++g_fixture->writeCalls;
        g_fixture->calls.push_back(std::string("write:") + field.script);

        if (field.type == Ck2NetValueType::ClauseTrigger ||
            field.type == Ck2NetValueType::ClauseEffect)
        {
            if (field.offset + 0x20 <= kind.size)
                StoreString(static_cast<std::uint8_t*>(object) + field.offset,
                            value.text != nullptr ? value.text : "");
            return true;
        }
        if (field.width > 0 && field.offset + field.width <= kind.size)
        {
            auto* bytes = static_cast<std::uint8_t*>(object) + field.offset;
            switch (field.type)
            {
            case Ck2NetValueType::String:
            case Ck2NetValueType::LocKey:
                StoreString(bytes, value.text != nullptr ? value.text : "");
                break;
            case Ck2NetValueType::StringList:
                StoreStringList(bytes, value.items, value.itemCount);
                break;
            default:
                std::memcpy(bytes, &value.integer,
                            field.width < sizeof(value.integer) ? field.width
                                                                : sizeof(value.integer));
                break;
            }
        }
        return true;
    }

    void FixtureWriteExistingBlock(const Ck2NetKindDesc& kind, void* /*object*/,
                                   const char* name)
    {
        if (g_fixture == nullptr)
            return;
        ++g_fixture->writeExistingCalls;
        g_fixture->writeExistingKind = kind.kind != nullptr ? kind.kind : "";
        g_fixture->writeExistingName = name != nullptr ? name : "";
    }

    void* FixtureFindName(const Ck2NetKindDesc& kind, void* registry, const char* name)
    {
        (void)kind;
        auto found = RegistryOf(kind, registry)->byName.find(name);
        return found == RegistryOf(kind, registry)->byName.end() ? nullptr : found->second;
    }

    std::uint32_t FixtureMaxOrdinal(const Ck2NetKindDesc& kind, void* registry)
    {
        const std::size_t idWidth = kind.idWidth != 0 ? kind.idWidth : sizeof(std::uint32_t);
        std::uint32_t maximum = 0;
        for (void* object : RegistryOf(kind, registry)->listed)
        {
            if (kind.idField + idWidth > kind.size)
                break;
            std::uint32_t value = 0;
            std::memcpy(&value, static_cast<unsigned char*>(object) + kind.idField, idWidth);
            if (value > maximum)
                maximum = value;
        }
        return maximum;
    }

    void FixtureReset(const Ck2NetKindDesc& kind, void* registry)
    {
        (void)kind;
        if (g_fixture == nullptr)
            return;
        ++g_fixture->resetCalls;
        g_fixture->calls.push_back("reset");
        RegistryOf(kind, registry)->listed.clear();
        RegistryOf(kind, registry)->byName.clear();
        RegistryOf(kind, registry)->names.clear();
    }

    std::uint32_t EngineOffsetOf(const Ck2NetFieldDesc& field)
    {
        if (g_fixture == nullptr)
            return field.offset;
        const auto found = g_fixture->engineOffsets.find(field.script);
        return found == g_fixture->engineOffsets.end() ? field.offset : found->second;
    }

    bool FixtureScriptRead(const Ck2NetKindDesc& kind, void* object,
                           const Ck2NetFieldDesc& field, ScriptReading& out)
    {
        out = ScriptReading{};
        if (g_fixture == nullptr || object == nullptr)
            return false;
        const auto blocked = g_fixture->unreadable.find(field.script);
        if (blocked != g_fixture->unreadable.end())
        {
            out.visible = false;
            out.reason = blocked->second.c_str();
            return false;
        }

        const std::uint32_t offset = EngineOffsetOf(field);
        switch (field.type)
        {
        case Ck2NetValueType::String:
            if (!selfcheck_detail::ReadStringAt(object, kind.size, offset, out.text))
            {
                out.reason = "the stand-in engine view found no string";
                return false;
            }
            break;
        case Ck2NetValueType::StringList:
            if (!selfcheck_detail::ReadStringListAt(object, kind.size, offset, out.items))
            {
                out.reason = "the stand-in engine view found no string list";
                return false;
            }
            break;
        case Ck2NetValueType::ClauseTrigger:
        case Ck2NetValueType::ClauseEffect:
            out.reason = "a clause is read through Check, not as a value";
            return false;
        default:
            if (!selfcheck_detail::ReadScalarAt(object, kind.size, offset, field.width,
                                                field.type, out.integer))
            {
                out.reason = "the stand-in engine view found no scalar";
                return false;
            }
            break;
        }
        out.visible = true;
        return true;
    }

    bool FixtureCheckClause(const Ck2NetKindDesc& kind, void* object,
                            const Ck2NetFieldDesc& field, const char* clause)
    {
        if (g_fixture == nullptr || object == nullptr || clause == nullptr)
            return false;
        std::string stored;
        if (!selfcheck_detail::ReadStringAt(object, kind.size, EngineOffsetOf(field), stored))
            return false;
        return stored == clause;
    }

    void FixtureLog(int level, const char* line)
    {
        (void)level;
        if (g_fixture != nullptr)
            g_fixture->logs.push_back(line);
    }
}
}
}

namespace ck2net
{
namespace content
{

Host ContentFixture::MakeHost()
{
    g_fixture = this;
    indirectRegistry = &registry;
    Host host{};
    host.engine.resolveId = &FixtureResolveId;
    host.engine.resolveRva = &FixtureResolveRva;
    host.engine.allocate = &FixtureAllocate;
    host.engine.deallocate = &FixtureDeallocate;
    host.engine.construct = &FixtureConstruct;
    host.engine.prepare = &FixturePrepare;
    host.engine.insertHash = &FixtureInsertHash;
    host.engine.insertVector = &FixtureInsertVector;
    host.engine.finalise = &FixtureFinalise;
    host.engine.finaliseCollection = &FixtureFinaliseCollection;
    host.engine.writeField = &FixtureWriteField;
    host.engine.writeExistingBlock = &FixtureWriteExistingBlock;
    host.engine.findName = &FixtureFindName;
    host.engine.maxOrdinal = &FixtureMaxOrdinal;
    host.engine.reset = &FixtureReset;
    host.log = &FixtureLog;
    return host;
}

ScriptView ContentFixture::MakeView() const
{
    ScriptView view{};
    view.read = &FixtureScriptRead;
    view.checkClause = &FixtureCheckClause;
    return view;
}

void ContentFixture::SetEngineOffset(const char* script, std::uint32_t offset)
{
    if (script != nullptr)
        engineOffsets[script] = offset;
}

void ContentFixture::SetUnreadable(const char* script, const char* reason)
{
    if (script != nullptr)
        unreadable[script] = reason != nullptr ? reason : "no view";
}

void ContentFixture::Reset()
{
    if (g_fixture == this)
        g_fixture = nullptr;
    registry.listed.clear();
    registry.byName.clear();
    registry.names.clear();
    calls.clear();
    logs.clear();
    engineOffsets.clear();
    unreadable.clear();
    constructCalls = 0;
    prepareCalls = 0;
    hashCalls = 0;
    pushCalls = 0;
    finaliseCalls = 0;
    writeCalls = 0;
    resetCalls = 0;
    writeExistingCalls = 0;
    writeExistingKind.clear();
    writeExistingName.clear();
}

std::uint32_t ContentFixture::MaxOrdinal(const Ck2NetKindDesc& kind) const
{
    const std::size_t idWidth = kind.idWidth != 0 ? kind.idWidth : sizeof(std::uint32_t);
    std::uint32_t maximum = 0;
    for (void* object : registry.listed)
    {
        std::uint32_t value = 0;
        std::memcpy(&value, static_cast<unsigned char*>(object) + kind.idField, idWidth);
        if (value > maximum)
            maximum = value;
    }
    return maximum;
}

void ContentFixture::Seed(const Ck2NetKindDesc& kind, const char* name, std::uint32_t ordinal)
{
    void* object = std::calloc(kind.size, 1);
    if (object == nullptr)
        return;
    auto* bytes = static_cast<unsigned char*>(object);
    const std::size_t length = std::strlen(name);
    const std::size_t capacity = kind.size > kind.nameOffset ? kind.size - kind.nameOffset : 0;
    const std::size_t copy = length + 1 < capacity ? length + 1 : capacity;
    if (copy > 0)
        std::memcpy(bytes + kind.nameOffset, name, copy);
    const std::size_t idWidth = kind.idWidth != 0 ? kind.idWidth : sizeof(ordinal);
    std::memcpy(bytes + kind.idField, &ordinal, idWidth);
    registry.listed.push_back(object);
    registry.byName[name] = object;
    registry.names[object] = name;
}

const std::string& ContentFixture::LastLog() const
{
    static const std::string empty;
    return logs.empty() ? empty : logs.back();
}

bool ContentFixture::HasLog(const char* fragment) const
{
    for (const std::string& line : logs)
    {
        if (line.find(fragment) != std::string::npos)
            return true;
    }
    return false;
}

void* ContentFixture::Find(const char* name) const
{
    const auto found = registry.byName.find(name);
    return found == registry.byName.end() ? nullptr : found->second;
}
}
}
