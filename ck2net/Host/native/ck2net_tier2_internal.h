// Ck2NetTier2's shared seam: the engine layout constants, the seen/refusal state and the helpers
// the check path and the effect path both call. ck2net_tier2.cpp keeps Initialize, Check and
// CheckOut; ck2net_tier2_effect.cpp keeps ParseEffect, DoEffect, Do and Effect;
// ck2net_tier2_internal.cpp owns the clause plumbing they both build on.
#pragma once

#include "ck2net_tier2.h"
#include "ck2net_key_precedence.h"

#include <windows.h>

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace ck2nettier2_detail
{
    constexpr std::size_t kOwnerSize = 0x80;
    constexpr std::size_t kContextSize = 0x108;
    constexpr std::size_t kOwnerIdOffset = 0x28;
    constexpr std::size_t kChildVectorOffset = 0x10;
    constexpr std::size_t kChildEndOffset = 0x18;
    constexpr std::size_t kTextOffset = 0x60;
    constexpr std::size_t kTextSizeOffset = 0x70;
    constexpr std::size_t kTextCapacityOffset = 0x78;
    constexpr std::uint32_t kRawTriggerId = 0x34c8;    // validation_trigger
    constexpr std::uint32_t kUnknownEffectId = 0x363f; // validation_effect, the factory's
                                                        // marker for an unresolved key

    constexpr std::size_t kTriggerSlotDestroy = 0;
    constexpr std::size_t kTriggerSlotEvaluate = 6;
    constexpr std::size_t kTriggerSlotParse = 7;
    constexpr std::size_t kEffectSlotDestroy = 0;
    constexpr std::size_t kEffectSlotParse = 6;
    constexpr std::size_t kEffectSlotExecute = 12;

    constexpr std::size_t kDefinitionSlotEvaluate = 6;
    constexpr std::size_t kDefinitionSlotExecute = 12;

    constexpr std::size_t kStringSize = 0x20;
    constexpr std::size_t kStringCapacityOffset = 0x18;
    constexpr std::size_t kSsoCapacity = 15;

    // The sentinel scan is bounded so a malformed tree cannot walk forever.
    constexpr int kMaxChildDepth = 32;

    // A clone inherits the caller's +0xd4 and +0xd5, so an evaluation seeds both.
    constexpr std::size_t kContextLinkResultOffset = 0xd4;
    constexpr std::size_t kContextAbortOffset = 0xd5;

    inline const Ck2NetTier2Engine* g_engine = nullptr;
    // Version 1 ends at `log`; every v2 field read is gated on the offered version.
    inline int g_engine_version = 0;

    enum Side
    {
        kSideCheck = 0,
        kSideDo = 1,
    };

    enum FailReason
    {
        kFailEmptyText = 1,
        kFailNoContext,
        kFailUnreadableText,
        kFailNoMemory,
        kFailCtorFault,
        kFailTextFault,
        kFailParseFault,
        kFailUnreadableClause,
        kFailNoTrigger,
        kFailNoEffect,
        kFailUnknownEffect,
        kFailCloneFault,
        kFailReadContextFault,
        kFailSeedFault,
        kFailSetCharacterFault,
        kFailEvaluateFault,
        kFailExecuteFault,
        kFailScriptedLookupFault,
        kFailScriptedEvaluateFault,
        kFailScriptedExecuteFault,
        kFailScriptedUnknownEffect,
    };

    constexpr int kSeenSlots = 1024;
    constexpr int kKeySlots = 8192;

    struct SeenLine
    {
        std::uint64_t modHash;
        std::uint64_t textHash;
        int side;
        int reason;
        std::uint32_t used;
    };

    struct SeenKey
    {
        std::uint64_t modHash;
        std::uint32_t keyId;
        std::uint32_t used;
    };

    inline SeenLine g_seen[kSeenSlots] = {};
    inline SeenKey g_keys[kKeySlots] = {};
    inline int g_refusals = 0;
    inline int g_keysNamed = 0;
    inline bool g_seenFullWarned = false;
    inline bool g_keysFullWarned = false;

    std::uint64_t HashText(const char* text);
    std::uint32_t SlotFor(std::uint64_t modHash, std::uint64_t value, int slots);
    int MarkSeen(int side, int reason, const char* modId, const char* text);
    int MarkKey(const char* modId, std::uint32_t keyId);
    void Log(int level, const char* text);
    void TextForLog(const char* text, char* out, std::size_t capacity);
    void LogOnce(int level, int side, int reason, const char* modId, const char* text,
                 const char* format, ...);
    bool TextLength(const char* text, std::size_t& length);
    bool AllocBlock(std::size_t size, void** out);
    void FreeBlock(void* block);
    void InitEmptyString(void* field);
    bool AssignText(void* field, const char* text, std::size_t length);
    enum BuildResult
    {
        kBuildOk = 0,
        kBuildCtorFault = 1,
        kBuildTextFault = 2,
    };

    struct Children
    {
        void** begin;
        void** end;
    };

    BuildResult BuildTriggerOwner(void* owner, const char* text, std::size_t length);
    BuildResult BuildEffectOwner(void* owner, const char* text, std::size_t length);
    void DestroyOwner(void* owner, void** vtable);
    bool ParseTrigger(void* owner);
    bool ParseEffect(void* block);
    bool EvaluateTrigger(void* owner, void* context, unsigned char& result);
    bool ExecuteEffect(void* block, void* context);
    bool ReadChildren(void* self, Children& children);
    bool ReadChildId(void* child, std::uint32_t& id);
    bool HasUnknownEffect(void* clause, int depth);
    bool KeyName(std::uint32_t id, char* out, std::size_t capacity);
    void ReportKey(const char* modId, std::uint32_t id);
    void CollectKeys(void* clause, int depth, const char* modId);
    bool CloneContext(void* destination, const void* source);
    bool SetContextCharacter(void* context, void* character);
    bool ReadContextCharacter(void* context, void*& character);
    void DestroyContext(void* context);
    bool SeedContextState(void* context);
    void* CreateContext(void* source, void* character, int side, const char* modId,
                        const char* text, const char* subject);
    bool PrepareOwner(std::size_t size, void** out);
    bool BuildNameString(void* field, const char* name, std::size_t length);
    void DestroyNameString(void* field);
    bool NativeArmName(const char* name, std::size_t length);
    bool TraitClaimsName(void* keyString);
    bool TechnologyClaimsName(const char* name);
    bool PrecedenceReachesScripted(const char* name, std::size_t length, void* keyString,
                                   int side);
    bool NamedPathReady(int side);
    bool IsBareName(const char* text, std::size_t length);
    void* ResolveScriptedTrigger(const char* name, std::size_t length, int& fault);
    void* ResolveScriptedEffect(const char* name, std::size_t length, int& fault);
    bool EvaluateScriptedTrigger(void* definition, void* context, unsigned char& result);
    bool ExecuteScriptedEffect(void* definition, void* context);
    bool SlotsAgree(const Ck2NetTier2Engine* engine, int version);
    const char* SideName(int side);

}  // namespace ck2nettier2_detail
