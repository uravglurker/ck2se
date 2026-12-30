// The content-applier fixture: a stand-in registry and an engine seam that records every call.

#ifndef CK2NET_CONTENT_FIXTURE_H
#define CK2NET_CONTENT_FIXTURE_H

#include "ck2net_content.h"
#include "ck2net_content_self_check.h"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace ck2net
{
namespace content
{
    struct ContentFixture
    {
        struct Registry
        {
            std::vector<void*> listed;
            std::unordered_map<std::string, void*> byName;
            std::unordered_map<void*, std::string> names;
        };

        Registry registry;
        std::vector<std::string> calls;
        std::vector<std::string> logs;

        int constructCalls = 0;
        int prepareCalls = 0;
        int hashCalls = 0;
        int pushCalls = 0;
        int finaliseCalls = 0;
        int writeCalls = 0;
        int resetCalls = 0;
        int writeExistingCalls = 0;
        std::string writeExistingKind;
        std::string writeExistingName;

        bool missingCtor = false;
        bool missingPrepare = false;
        bool missingInsert = false;
        bool missingPush = false;
        bool missingFinaliser = false;
        bool missingRegistry = false;
        bool finaliserFails = false;

        // The CK2AL ids the generated building descriptor names; resolveId answers these only.
        std::uint32_t ctorId = 4253;       // FUN_140188160
        std::uint32_t prepareId = 4257;    // FUN_140188D80
        std::uint32_t insertId = 4121;     // FUN_14017C680
        std::uint32_t pushId = 2710;       // FUN_1400B21E0
        std::uint32_t finaliserId = 4266;  // FUN_14018A4D0
        // The minor-title destination classes (kinds.csv minor_title): the fixture answers these
        // with stand-ins too, so the real descriptor can be driven through the applier.
        std::uint32_t minorTitleCtorId = 18060;   // FUN_140A7A340
        std::uint32_t minorTitleInsertId = 18145; // FUN_140A874E0
        // opinion_modifier (kinds.csv): the ctor and the name-hash insert.
        std::uint32_t opinionModifierCtorId = 15649;   // FUN_1408B0CB0
        std::uint32_t opinionModifierInsertId = 4373;  // FUN_1401AC860
        // event_modifier (kinds.csv): the in-place 0x420 definition ctor and the name-hash insert.
        std::uint32_t eventModifierCtorId = 15264;     // FUN_1408700E0
        std::uint32_t eventModifierInsertId = 15289;   // FUN_140874C60
        std::uint32_t eventModifierRegistryRva = 0x17726d8; // DAT_1417726D8
        // The registry root is a pointer cell for every kind here: building's is DAT_14176B730
        // (0x176b730), minor_title's DAT_141667508 (0x1667508), and so on. The slot holds the
        // same stand-in registry.
        std::uint32_t registryRva = 0x176b730; // DAT_14176B730
        std::uint32_t indirectRegistryRva = 0x1667508; // DAT_141667508
        // opinion_modifier is indirect too (DAT_141667390, the opinion manager, +0x240); the
        // same slot stands in for it.
        std::uint32_t opinionRegistryRva = 0x1667390; // DAT_141667390
        void* indirectRegistry = nullptr;

        std::unordered_map<std::string, std::uint32_t> engineOffsets;
        std::unordered_map<std::string, std::string> unreadable;

        Host MakeHost();
        ScriptView MakeView() const;
        void SetEngineOffset(const char* script, std::uint32_t offset);
        void SetUnreadable(const char* script, const char* reason);
        void Reset();
        std::uint32_t MaxOrdinal(const Ck2NetKindDesc& kind) const;
        // Puts one object at an ordinal, so the next declared one takes max + 1.
        void Seed(const Ck2NetKindDesc& kind, const char* name, std::uint32_t ordinal);
        const std::string& LastLog() const;
        bool HasLog(const char* fragment) const;
        void* Find(const char* name) const;
    };
}
}

#endif // CK2NET_CONTENT_FIXTURE_H
