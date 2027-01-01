// Shared by the ck2net plugin translation units: the engine layout, the state the groups
// share, the ABI table and the seam declarations. Anything static in a .cpp stays there.
#pragma once

#include "ck2se_plugin_api.h"

#include "ck2net_character.h"
#include "ck2net_timed_flags.h"
#include "ck2net_world.h"
#include "ck2net_rules.h"
#include "ck2net_screenshot.h"
#include "ck2net_active_events.h"
#include "ck2net_sprite.h"

#include "ck2net_base.h"
#include "ck2net_base_table.g.h"
#include "ck2net_content.h"
#include "ck2net_content_table.g.h"
#include "ck2net_modifier.h"
#include "ck2net_modifier_provider.h"
#include "ck2net_modifier_source.h"
#include "ck2net_modifier_invalidate.h"
#if defined(CK2NET_TEST_SEAMS)
#include "ck2net_base_fixture.h"
#endif
#include "ck2net_clause.h"
#include "ck2net_tier2.h"
#include "ck2net_action.h"

#include "ck2net_scope_link_table.h"

#include "registry_gate.h"

#include <windows.h>

#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <new>
#include <string>
#include <vector>

#include "coreclr_delegates.h"
#include "hostfxr.h"

#include "ck2net_ids.h"

namespace ck2net_internal {

constexpr const char* kPluginName = "CK2NET";
constexpr const char* kPluginAuthor = "CK2SE contributors";


constexpr std::size_t kEventSize = 0x2C8;
constexpr std::size_t kEventTypeOffset = 0x10;
constexpr std::size_t kEventIdOffset = 0x14;
constexpr std::size_t kEventDescVectorOffset = 0x108;
constexpr std::size_t kEventTitleVectorOffset = 0x120;
constexpr std::size_t kEventOptionVectorOffset = 0x150;
constexpr std::size_t kEventKindOffset = 0x1F8;
// The picture list and the border string, at the offsets the parser's own arms write (0x1406C7DD0#L428-L584,
// #L903). One picture entry is the same 0xd0 picker a `title = KEY` line builds.
constexpr std::size_t kEventPictureVectorOffset = 0x138;
constexpr std::size_t kEventBorderOffset = 0x220;
constexpr std::size_t kEventMtthDaysOffset = 0x1F0;
constexpr std::size_t kEventHideWindowOffset = 0x2C0;
constexpr std::size_t kEventTimeBlockOffset = 0x2C0;  // bit0: the +0x168 block is live
constexpr std::size_t kEventModifierOffset = 0x168;
constexpr std::size_t kEventModifierEntriesOffset = 0x10;
constexpr std::size_t kEventModifierBaseOffset = 0x88;
constexpr std::size_t kEventModifierTriggerOffset = 0x28;
constexpr std::size_t kEventTimeEntrySize = 0x68;
// The real entry is 0x68; 0x80 leaves room for a stand-in that zeroes 0x80.
constexpr std::size_t kEventTimeEntryAllocSize = 0x80;
constexpr std::size_t kEventTimeEntryFactorOffset = 0x60;
constexpr std::size_t kEventTimeEntryChildrenOffset = 0x10;
constexpr std::uint64_t kIdEventTimeEntryCtor = 18599;    // 0x140AB6390 CClause base ctor
constexpr std::uint64_t kIdEventTimeEntryVtable = 201101; // 0x141072330 PTR_FUN_141072330
constexpr std::size_t kEventTriggerOffset = 0xF8;
constexpr std::size_t kEventImmediateOffset = 0xE0;
constexpr std::size_t kEventTriggerBlockSize = 0x60;
constexpr std::size_t kEventTriggeredOnlyOffset = 0x2C1;
constexpr std::size_t kEventTriggeredFromCodeOffset = 0x2C2;
// +0x2B8 = 0xAAAAAAAA, +0x2BC = 0x02AA6AAA: no single sentinel, keep what the ctor wrote.
constexpr std::size_t kEventDlcWordAOffset = 0x2B8;
constexpr std::size_t kEventDlcWordBOffset = 0x2BC;
constexpr std::size_t kEventManagerVectorOffset = 0xD8;
constexpr std::size_t kEventManagerNamespaceVectorOffset = 0x10;
constexpr std::size_t kOptionSize = 0x1B8;
constexpr std::size_t kOptionEffectOffset = 0x100;
constexpr std::size_t kOptionTriggerOffset = 0xA0;
constexpr std::size_t kOptionTextVectorOffset = 0x160;
constexpr std::size_t kTextEntrySize = 0x90;
constexpr std::size_t kTextEntryKeyOffset = 0x10;
constexpr std::size_t kPickerSize = 0xD0;
constexpr std::size_t kPickerKeyOffset = 0x10;
constexpr std::size_t kNamespaceSize = 0x28;
constexpr std::size_t kNamespaceBaseOffset = 0x20;
constexpr std::uint32_t kEventType = 0x3D;
// character_event is kind 0 (0x1406CC5B0#L535-L543).
constexpr std::int32_t kEventKindCharacter = 0;
// The one kind whose effect class asserts a province instead of a character (0x1405A0590#L66-L87).
constexpr std::int32_t kEventKindProvince = 4;
// society_quest_event, the last of the eight block names (0x1406CC5B0#L561-L562).
constexpr std::int32_t kEventKindMax = 7;
constexpr std::int32_t kNamespaceBlock = 100000;
constexpr std::int32_t kFirstNamespaceBase = 1000000;
constexpr std::int32_t kIdBlockSize = 1000;
static_assert(kIdBlockSize < kNamespaceBlock,
              "a mod's ids must stay inside the one namespace block it takes");
constexpr std::size_t kMaxEventOptions = 16;
// DAT_1413d5f24, image RVA 0x13D5F24: not in the manifest, only `namespace =` steps it.
constexpr std::uintptr_t kEventCounterRva = 0x13D5F24;
constexpr std::uintptr_t kEventManagerRva = 0x6CC120;
// An option effect that fires its own event recurses; depth 4 stops it.
constexpr int kMaxEventFireDepth = 4;

constexpr std::size_t kDecisionSize = 0x940;
constexpr std::size_t kDecisionPotentialOffset = 0x3B8;
constexpr std::size_t kDecisionAllowOffset = 0x428;
constexpr std::size_t kDecisionEffectOffset = 0x4E8;
constexpr std::size_t kDecisionRevokeOffset = 0x488;
// The icon slot: the parser's own arm assigns the gfx name into the string at +0x890 (0x140466370#L324-L326).
constexpr std::size_t kDecisionIconOffset = 0x890;
constexpr std::size_t kDecisionAiWillDoOffset = 0x608;
constexpr std::size_t kDecisionAiWillDoBaseOffset = 0x88;
constexpr std::size_t kDecisionAiWillDoTriggerOffset = 0x28;
constexpr std::size_t kDecisionManagerMapOffset = 0x10;
constexpr std::size_t kDecisionManagerVectorOffset = 0x20;

// The targeted half. A section is one 0x28-byte pair inside the 0x328-byte manager: a name hash
// {u32 count, u32 buckets=0x1ff, void** bucket} at +0, then a vector {begin, end, cap} at +0x10.
// The loader picks the pair from the block's own word and sets a per-section byte on the object
// (0x14046BE80#L491-L612); 0x14046ABF0 builds every pair.
constexpr std::size_t kDecisionSectionPairStride = 0x28;
constexpr std::size_t kDecisionSectionPairDecisions = 0x10;      // 0x2aa2 -> +0x10/+0x20
constexpr std::size_t kDecisionSectionPairTargeted = 0x128;      // 0x30f2 | 0x33a2 -> +0x128/+0x138
constexpr std::size_t kDecisionSectionPairTitle = 0x150;         // 0x315d -> +0x150/+0x160
constexpr std::size_t kDecisionSectionPairSettlement = 0x178;    // 0x315e -> +0x178/+0x188
constexpr std::size_t kDecisionSectionPairPlot = 0x38;           // 0x2c8e -> +0x38/+0x48
constexpr std::size_t kDecisionSectionPairSociety = 0x60;        // 0x353a -> +0x60/+0x70
constexpr std::size_t kDecisionSectionPairOffmap = 0x88;         // 0x35ad -> +0x88/+0x98
constexpr std::size_t kDecisionSectionPairDynasty = 0xb0;        // 0x2d85 -> +0xb0/+0xc0
constexpr std::size_t kDecisionSectionPairVassal = 0xd8;         // 0x2d86 -> +0xd8/+0xe8
constexpr std::size_t kDecisionSectionPairHolyOrder = 0x100;     // 0x2d87 -> +0x100/+0x110
constexpr std::size_t kDecisionSectionPairTradePost = 0x1a0;     // 0x322c -> +0x1a0/+0x1b0
constexpr std::size_t kDecisionSectionPairFort = 0x1c8;          // 0x322d -> +0x1c8/+0x1d8
constexpr std::size_t kDecisionSectionPairHospital = 0x1f0;      // 0x33d6 -> +0x1f0/+0x200

// The section word each block name interns to (0x14007E3F0 registers them); the object carries one
// byte per section at +0x910..+0x91c, written by the ctor from the loader's own flags.
constexpr std::int32_t kDecisionSectionTokenDecisions = 10914;     // 0x2aa2
constexpr std::int32_t kDecisionSectionTokenPlot = 11406;          // 0x2c8e
constexpr std::int32_t kDecisionSectionTokenDynasty = 11653;       // 0x2d85
constexpr std::int32_t kDecisionSectionTokenVassal = 11654;        // 0x2d86
constexpr std::int32_t kDecisionSectionTokenHolyOrder = 11655;     // 0x2d87
constexpr std::int32_t kDecisionSectionTokenTargetted = 12530;     // 0x30f2
constexpr std::int32_t kDecisionSectionTokenTitle = 12637;         // 0x315d
constexpr std::int32_t kDecisionSectionTokenSettlement = 12638;    // 0x315e
constexpr std::int32_t kDecisionSectionTokenTradePost = 12844;     // 0x322c
constexpr std::int32_t kDecisionSectionTokenFort = 12845;          // 0x322d
constexpr std::int32_t kDecisionSectionTokenTargeted = 13218;      // 0x33a2, the same arm
constexpr std::int32_t kDecisionSectionTokenHospital = 13270;      // 0x33d6
constexpr std::int32_t kDecisionSectionTokenSociety = 13626;       // 0x353a
constexpr std::int32_t kDecisionSectionTokenOffmap = 13741;        // 0x35ad

// The target slots. from_potential and third_party_potential are pointers to a lazily built 0x60
// CClause (like potential at +0x3b8); third_party_allow is an inline CClause block, like allow.
constexpr std::size_t kDecisionFromPotentialOffset = 0x3A8;
constexpr std::size_t kDecisionThirdPartyPotentialOffset = 0x3B0;
constexpr std::size_t kDecisionThirdPartyAllowOffset = 0x3C8;
constexpr std::size_t kDecisionThirdPartyScoreOffset = 0x728;
constexpr std::size_t kDecisionAiAcceptanceOffset = 0x7B8;
constexpr std::size_t kDecisionFilterOffset = 0x8B4;
constexpr std::size_t kDecisionAiTargetFilterOffset = 0x8B8;
constexpr std::size_t kDecisionThirdPartyFilterOffset = 0x8BC;
constexpr std::size_t kDecisionAiThirdPartyFilterOffset = 0x8C0;
constexpr std::size_t kDecisionButtonNameOffset = 0x930;
// third_party = FROM|ROOT: the filter runs from the taker (FROM, 1) or from the target (ROOT, 0).
constexpr std::size_t kDecisionThirdPartyFromOffset = 0x934;
constexpr std::size_t kDecisionShowThirdPartyScoreOffset = 0x938;
constexpr std::size_t kDecisionShowThirdPartyPotentialOffset = 0x939;
// The ai_acceptance block's own fields on top of the weighted base: threshold at +0x90 and the
// "always maybe for a human target" byte at +0x94 (0x14046D9C0#L10-L24).
constexpr std::size_t kDecisionAcceptanceThresholdOffset = 0x90;
constexpr std::size_t kDecisionAcceptanceShowMaybeOffset = 0x94;
// The one section byte a plot decision writes after the ctor (0x14046BE80#L834).
constexpr std::size_t kDecisionPlotFlagOffset = 0x91F;
// is_high_prio: the parser arm writes the bool at +0x91d and mirrors it to +0x91e
// (0x140466370#L197-L204); the tooltip read 0x140474930#L173-L174 reads +0x91d.
constexpr std::size_t kDecisionHighPriorityOffset = 0x91D;
constexpr std::size_t kDecisionHighPriorityPreviousOffset = 0x91E;

// The creator writes these after the factory returns (0x140ACB4A0#L154-L155).
constexpr std::size_t kClauseNameOffset = 0x30;  // std::string: the key name
constexpr std::size_t kClauseKeyIdOffset = 0x50; // u32: the key token's id

constexpr std::size_t kClauseEffectIdOffset = 0x28;  // u32: the effect-type token id
constexpr std::size_t kBlockChildrenOffset = 0x10;   // the parent's {begin, end, cap}
constexpr std::size_t kCustomTooltipKeyOffset = 0x60;   // std::string, 32 bytes
constexpr std::size_t kHiddenTooltipFlagOffset = 0x60;  // byte: 1 hides the describe
constexpr std::size_t kCustomTooltipSize = 0x80;
constexpr std::size_t kHiddenTooltipSize = 0x68;
constexpr int kTooltipShapeCustom = 1;
constexpr int kTooltipShapeHidden = 2;
constexpr std::uint32_t kValidationEffectId = 0x363F; // validation_effect, the unknown-key id
// Token kinds: 1 '=', 3 '{', 4 '}', 0x13 EOF.
constexpr std::int32_t kBlockTokenKind = 3;

// +0x60 holds the key token, never the value (FUN_140ACD980#L30); the value is ctx+0x438 (0x140C33500#L229).
constexpr std::size_t kOperatorTokenOffset = 0x234;
constexpr std::int32_t kEqualsTokenKind = 1;

inline PluginHandle g_handle = kPluginHandle_Invalid;
inline const Ck2seLoggingInterface* g_logging = nullptr;
inline const Ck2seTrampolineInterface* g_trampoline = nullptr;
inline const Ck2seAddressLibraryInterface* g_addressLibrary = nullptr;

inline ck2net::KeyTable g_keys;
inline ck2se::HookHandle g_creatorHook{};
inline ck2se::HookHandle g_effectHook{};
inline const Ck2NetClauseApi* g_clause = nullptr;

using AssignFn = void* (*)(void* destination, const void* source, std::size_t length);
inline AssignFn g_assign = nullptr;

// 0x1400b21e0: the engine's push_back(vector, &value). The effect factory both builds
// and appends, so an effect hook that returns early must append through this call.
using PushBackFn = void (*)(void* vector, void** value);
inline PushBackFn g_pushBack = nullptr;

// The engine half of Ck2NetClause: every pointer comes from CK2AL, none is compiled in.
inline Ck2NetClauseEngine g_engine{};
inline Ck2NetClauseApi g_clauseApi{};

// The by-name path. Two engine vtables copied and patched once, then
// installed on the engine's own raw-text owner objects as the parser builds them; the
// engine's slots are kept as the fall-through for a word no key names.
inline void* g_triggerTextVtable[17] = {};
inline void* g_effectTextVtable[15] = {};
inline void* g_engineTriggerTextVtable = nullptr;
inline void* g_engineEffectTextVtable = nullptr;
inline bool g_textClauseWired = false;
inline unsigned char (*g_originalTextTrigger)(void*, void*) = nullptr;
inline void (*g_originalTextEffect)(void*, void*) = nullptr;

// The on_action half: the fire detour and the name -> COnAction lookup the
// registration uses. g_actionWired is true only when all three ids resolved, the detour
// installed and Ck2NetAction bound the engine; otherwise OnAction refuses with one line.
using ActionManagerFn = void* (*)();
using ActionLookupFn = void* (*)(void*, void*);
inline ActionManagerFn g_actionManagerFn = nullptr;
inline ActionLookupFn g_actionLookupFn = nullptr;
inline ck2se::HookHandle g_actionHook{};
inline Ck2NetActionEngine g_actionEngine{};
inline bool g_actionWired = false;

// The daily update detour the timed flag sweep rides on.
inline ck2se::HookHandle g_dailyUpdateHook{};
bool InstallDailyUpdateHook();
void __cdecl DailyUpdateDetour(void* world);

// Defined with the ScopeLink entry below. The clause engine holds it so a
// scope-typed value goes through the same resolution core a navigation key does.
int ResolveScopeValue(void* scope, int tokenId, const char* text, int declaredKind,
                      void** outObject, int* outKind, unsigned* reportedFlags);

// The by-name form: the unknown clause's value is the word the parser
// captured, so the generated scope-link table (keyed by word) names the row; the same
// resolution core then runs, and a word with no row is the same refusal.
int ResolveScopeValueByName(void* scope, const char* word, int declaredKind,
                            void** outObject, int* outKind, unsigned* reportedFlags);

// The Tier 2 half: the engine's parser and executor, reached by Check/Do.
inline Ck2NetTier2Engine g_tier2Engine{};
inline bool g_tier2Wired = false;

// The engine's id -> name array and its highest-id cell, resolved at Load.
inline std::uintptr_t g_tier2NameArray = 0;
inline std::uintptr_t g_tier2NameMax = 0;

// The modifier family: one engine, four entries. g_modifierWired is true
// only when the two effect bodies, the manager pair and both mutation bodies resolved.
inline Ck2NetModifierEngine g_modifierEngine{};
inline bool g_modifierWired = false;
// InvalidateModifiers (ABI 229): true only when the dirty flush 0x1401B8100 resolved and the
// invalidation engine bound.
inline Ck2NetModifierInvalidateEngine g_modifierInvalidateEngine{};
inline bool g_modifierInvalidateWired = false;

// The decision half. g_decisionWired is true only when every id a decision needs
// resolved; otherwise RegisterDecision refuses and says why, and nothing is built.
using DecisionCtorFn = void* (*)(void*, void*, unsigned char, unsigned char, unsigned char,
                                 unsigned char, unsigned char, unsigned char, unsigned char,
                                 unsigned char, unsigned char, unsigned char, unsigned char,
                                 unsigned char, unsigned char);
using DecisionAllocFn = void* (*)(std::size_t);
using DecisionFreeFn = void (*)(void*);
using DecisionManagerFn = void* (*)(void*, void*, void*, void*);
using DecisionMapInsertFn = void* (*)(void*, void*);
using DecisionVectorPushFn = void (*)(void*, void**);
using DecisionTokenIdFn = std::uint32_t(__cdecl*)(void*);
using DecisionTokenProbeFn = int(__cdecl*)(const void*, const char*);
using DecisionFilterFn = std::int32_t(__cdecl*)(std::int32_t);
inline DecisionCtorFn g_decisionCtor = nullptr;
inline void* g_decisionVtable = nullptr;
inline DecisionAllocFn g_decisionAlloc = nullptr;
inline DecisionFreeFn g_decisionFree = nullptr;
inline DecisionManagerFn g_decisionManager = nullptr;
inline DecisionMapInsertFn g_decisionMapInsert = nullptr;
inline DecisionVectorPushFn g_decisionVectorPush = nullptr;
// `filter` and its three siblings are an int per scope word: the word's token id through the
// interner (0x140C37D50), then the parser's own scope -> int map (0x140469990). The probe
// (0x1401849A0) answers a token id only for a word the table already holds, so a name the engine
// does not know is skipped instead of falling through to the map's default 1.
inline DecisionTokenIdFn g_decisionTokenId = nullptr;
inline DecisionTokenProbeFn g_decisionTokenProbe = nullptr;
inline const void* g_decisionTokenMap = nullptr;
inline DecisionFilterFn g_decisionTargetFilter = nullptr;
inline bool g_decisionWired = false;

// What the host remembers about a decision it built: the name the engine files it
// under, the mod that defined it, and the object/clauses for the harness teardown.
// The engine owns the decision in game; this list is never used to free it there.
struct DecisionRecord {
    char name[ck2net::kKeyTextMax + 1] = {};
    char source[ck2net::kModIdMax + 1] = {};
    void* object = nullptr;
    void* potential = nullptr;
    void* allow = nullptr;
    void* effect = nullptr;
};
inline std::vector<DecisionRecord> g_decisions;

// g_eventWired is true only when every id an event needs resolved.
using EventCtorFn = void* (*)(void*);
using EventOptionCtorFn = void* (*)(void*, void*, void*, void*);
using EventTextCtorFn = void* (*)(void*, void*, void*, void*);
using EventPickerCtorFn = void* (*)(void*, void*);
using EventManagerFn = void* (*)(void*, void*, void*, void*);
using EventNamespaceFindFn = void* (*)(void*, void*);
using EventNamespaceInsertFn = void (*)(void*, void*);
using EventLookupFn = void* (*)(void*, int);
using EventFireFn = void (*)(void*, void*, void*, char, void*, char, unsigned char);
// FUN_14025F090(character, event, context, days): the pending-event queue the effect's
// delayed arm calls (0x1405A0970#L201). The context is cloned by the record's ctor, so the
// fire runs later in the scope the body held now.
using EventScheduleFn = void (*)(void*, void*, void*, int);
inline EventCtorFn g_eventCtor = nullptr;
inline void* g_eventVtable = nullptr;
// The two tooltip effect classes, resolved at Load. Null leaves
// SetEffectTooltip refusing with one line rather than building a wrapper without a class.
inline void* g_customTooltipVtable = nullptr;
inline void* g_hiddenTooltipVtable = nullptr;
// The trigger-side custom_tooltip class (0x1410B7350, base ctor 0x140AB6390, 0x80 bytes, text
// key at +0x60): SetDecisionConditionTooltip wraps a decision's allow clause in it. Null leaves
// that call refusing with one line; the condition then describes no line.
using TriggerTooltipCtorFn = void* (*)(void*, int);
inline void* g_triggerCustomTooltipVtable = nullptr;
inline TriggerTooltipCtorFn g_triggerCustomTooltipCtor = nullptr;
inline constexpr std::size_t kTriggerCustomTooltipSize = 0x80;
inline constexpr std::size_t kTriggerCustomTooltipKeyOffset = 0x60;
inline void* g_eventOptionVtable = nullptr;
inline void* g_eventTextVtable = nullptr;
inline void* g_eventPickerVtable = nullptr;
inline EventOptionCtorFn g_eventOptionCtor = nullptr;
inline EventTextCtorFn g_eventTextCtor = nullptr;
inline EventPickerCtorFn g_eventPickerCtor = nullptr;
// The pre-trigger block ctor and vtable. Both null when the ids did not
// resolve; an event that asks for a trigger is then refused with one line rather than
// built without the gate.
using EventPreTriggerCtorFn = void* (*)(void*);
inline EventPreTriggerCtorFn g_eventPreTriggerCtor = nullptr;
inline void* g_eventPreTriggerVtable = nullptr;
inline EventManagerFn g_eventManager = nullptr;
inline EventNamespaceFindFn g_eventNamespaceFind = nullptr;
inline EventNamespaceInsertFn g_eventNamespaceInsert = nullptr;
inline EventLookupFn g_eventLookup = nullptr;
// The engine"s own duplicate take-over (above). Null when the id did not resolve; an
// override is then refused with one line naming that, rather than half-done.
using EventCopyOverFn = void* (*)(void*, void*);
inline EventCopyOverFn g_eventCopyOver = nullptr;
inline EventFireFn g_eventFire = nullptr;
// The delayed fire's queue. Null when the id did not resolve; a delayed fire
// is then refused with one line and the immediate fire is unaffected.
inline EventScheduleFn g_eventSchedule = nullptr;
// The pulse/MTTH index builder (0x1406CF630). Null when the id did not resolve; an MTTH
// event is then refused before it is built (one line), never left half-bucketed.
using EventIndexBuildFn = void (*)(void*);
inline EventIndexBuildFn g_eventIndexBuild = nullptr;
// The builder's availability gate (0x1406CAA70), required by the insert path.
using EventAvailableFn = unsigned char (*)(void*);
inline EventAvailableFn g_eventAvailable = nullptr;
// NEngine.COURTIERS_MTTTH_EVENTS, or null when the data id did not resolve. A null pointer
// is a refusal: TableSetEventTime fails closed rather than assume the shipped default.
inline const std::uint8_t* g_courtiersMtthEvents = nullptr;
// Set by TableSetEventTime and cleared by the one rebuild after Configure. The rebuild is
// what makes an MTTH event selectable when Configure ran after the campaign-entry build.
inline bool g_eventIndexDirty = false;
// True once a dirty rebuild actually ran, for GET /game/content.
inline std::atomic<bool> g_eventIndexRebuildRan{false};
// The mean_time_to_happen.modifier entry (ABI entry 53). The CClause base ctor and the
// entry class vtable resolve through CK2AL; both null disables the modifier list with one
// line and leaves the base MTTH working.
using EventTimeEntryCtorFn = void* (*)(void*, int);
inline EventTimeEntryCtorFn g_eventTimeEntryCtor = nullptr;
inline void* g_eventTimeEntryVtable = nullptr;
inline bool g_eventWired = false;

// The namespace counter, or null when the event layer is refused. The harness supplies
// its own dword through the seam so the test never reads the game's address.
inline std::int32_t* g_eventCounter = nullptr;
inline std::int32_t* g_eventCounterOverride = nullptr;
inline int g_eventFireDepth = 0;

// The trait registry pointer (DAT_141667540) the attribute entries walk for a character
// with no record. Null in game - BuildCharacterEngine computes main+RVA - and set by a
// harness that has no game image to take a base from.
inline void** g_traitRegistryOverride = nullptr;

// The title database cell (DAT_141667508) the title reads dereference. Null in game -
// BuildCharacterEngine computes main+RVA - and set by a harness with no game image.
inline void** g_titleDatabaseOverride = nullptr;

// The four artifact pointer cells (registry, no-definition sentinel, pool, no-object sentinel).
// Null in game - BuildCharacterEngine computes main+RVA behind the pinned-image proof - and set
// by a harness with no game image.
inline void** g_artifactRegistryCellOverride = nullptr;
inline void** g_artifactNoDefinitionCellOverride = nullptr;
inline void** g_artifactPoolCellOverride = nullptr;
inline void** g_artifactNoObjectCellOverride = nullptr;

// Tracks one fire call so a refusal inside the engine cannot leave the depth raised.
struct FireDepthGuard {
    explicit FireDepthGuard(int& depth) : m_depth(depth) { ++m_depth; }
    ~FireDepthGuard() { --m_depth; }
    int& m_depth;
};

// One id block per mod, named by the mod id. The block is taken on the first Event the
// mod registers; the ids are base + declaration order. `next` is the first unused id.
struct EventBlock {
    char modId[ck2net::kModIdMax + 1] = {};
    std::int32_t base = 0;
    std::int32_t next = 0;
};
inline std::vector<EventBlock> g_eventBlocks;

// One preserved id range: a script namespace, the base the engine files `name.<n>` under, and the mod that asked first.
struct IdNamespace {
    char name[ck2net::kKeyTextMax + 1] = {};
    std::int32_t base = 0;
    char owner[ck2net::kModIdMax + 1] = {};
};
inline std::vector<IdNamespace> g_idNamespaces;

// What the host remembers about one event it built; the engine owns the event in game.
struct EventRecord {
    char name[ck2net::kKeyTextMax + 1] = {};
    char source[ck2net::kModIdMax + 1] = {};
    std::int32_t id = 0;
    void* object = nullptr;
    void* title = nullptr;
    void* desc = nullptr;
    void* trigger = nullptr;
    void* options[kMaxEventOptions] = {};
    void* optionText[kMaxEventOptions] = {};
    void* optionEffect[kMaxEventOptions] = {};
    void* optionTrigger[kMaxEventOptions] = {};
    std::size_t optionCount = 0;
};
inline std::vector<EventRecord> g_events;

// The option array the managed table hands over (docs/ABI.md entry 15). Five pointers,
// in this order: text key, effect body and state, trigger body and state. The managed
// struct mirrors it field for field.
struct EventOptionSpec {
    const char* text;
    void* body;
    void* state;
    void* triggerBody;
    void* triggerState;
};
static_assert(sizeof(EventOptionSpec) == 40, "the option spec is five pointers");

// One mean_time_to_happen.modifier entry the managed table hands over (ABI entry 53).
// `factor` is the engine's own store: thousandths, 1000 = 1.0x. A null body is an
// unconditional factor; a body is the entry's trigger clause.
struct EventTimeModifierSpec {
    int factor;
    int reserved;
    void* body;
    void* state;
};
static_assert(sizeof(EventTimeModifierSpec) == 24, "the modifier spec is 24 bytes");

// One elector stance a SuccessionVoting declaration hands over (ABI SetSuccessionVotingStances):
// `factor` is the int block factor at stance+0x88, `icon` the int at +0xb0, body/state the base
// trigger at +0x28, and specs/count the 0x68 entries at +0x10 (same EventTimeModifierSpec shape).
struct SuccessionVotingStanceSpec {
    const char* name;
    int factor;
    int icon;
    void* body;
    void* state;
    const EventTimeModifierSpec* specs;
    int count;
    int reserved;
};
static_assert(sizeof(SuccessionVotingStanceSpec) == 48,
              "the succession-voting stance spec is 48 bytes");

// One node of a composed effect body (ABI entry 139), pre-order with direct child counts.
// kind 0 is a managed body clause; 1 custom_tooltip; 2 hidden_tooltip.
struct EffectStatementSpec {
    int kind;
    int children;
    void* body;
    void* state;
    const char* textKey;
};
static_assert(sizeof(EffectStatementSpec) == 32, "the statement spec is 32 bytes");

// One targeted decision's section and target slots (ABI entry 124). The ints come first so the
// pointer block starts on an 8-byte boundary with no padding either side can disagree on.
// `showMaybe` and the two `show_*` bytes take -1 for "leave the ctor's default".
struct DecisionScopeSpec {
    int sectionToken;                 // the block word's token id (DecisionSection)
    int thirdPartyFrom;               // 1 = third_party = from (the taker), 0 = root, -1 leaves it
    int showThirdPartyScore;          // +0x938, -1 leaves it
    int showThirdPartyPotential;      // +0x939, -1 leaves it
    int thirdPartyScoreFactor;        // the int at block+0x88; -1 leaves the ctor's 1
    int acceptanceFactor;             // the int at acceptance+0x88; -1 leaves the ctor's 1
    int acceptanceThreshold;          // acceptance+0x90 (yes_threshold)
    int acceptanceShowMaybe;          // acceptance+0x94, -1 leaves it
    int thirdPartyScoreSpecCount;
    int acceptanceSpecCount;
    const char* filter;               // utf8 or null
    const char* aiTargetFilter;
    const char* thirdPartyFilter;
    const char* aiThirdPartyFilter;
    void* fromPotentialBody;          // the clause at +0x3a8
    void* fromPotentialState;
    void* thirdPartyPotentialBody;    // the clause at +0x3b0
    void* thirdPartyPotentialState;
    void* thirdPartyAllowBody;        // the inline block at +0x3c8
    void* thirdPartyAllowState;
    void* thirdPartyScoreBody;        // the block's base trigger at +0x750
    void* thirdPartyScoreState;
    const EventTimeModifierSpec* thirdPartyScoreSpecs;
    void* acceptanceBody;             // the acceptance block's base trigger at +0x7e0
    void* acceptanceState;
    const EventTimeModifierSpec* acceptanceSpecs;
};
static_assert(sizeof(DecisionScopeSpec) == 168, "the scope spec is 40 bytes of ints and 16 pointers");
static_assert(offsetof(DecisionScopeSpec, filter) == 40, "the pointer block follows the ints");

// The managed host, once it is up.
inline HMODULE g_hostfxr = nullptr;
inline hostfxr_handle g_hostContext = nullptr;
inline void* g_hostTable = nullptr;
inline int (*g_loadMod)(const char* utf8Path) = nullptr;

// Content registration is a handshake, not a wait: the per-frame pump runs Configure on the first tick that finds the id table ready.
enum class RegistrationState : int { Waiting = 0, Running = 1, Done = 2 };

inline std::atomic<int> g_registration{static_cast<int>(RegistrationState::Waiting)};
inline std::atomic<std::uint64_t> g_pumpTicks{0};
inline ULONGLONG g_registrationStart = 0;

using RegistryProbe = ck2se::RegistrySignal (*)(void*);
inline std::atomic<RegistryProbe> g_registryProbe{&ck2se::ReadGameRegistrySignal};

using PumpFn = unsigned long long (*)(void*, void*, void*);
inline ck2se::HookHandle g_pumpHook{};
inline std::atomic<PumpFn> g_pumpOriginal{nullptr};

// Game-thread dispatch: managed code queues a plain token, the pump tick hands
// it to the managed executor thunk on the game thread. Raw storage and SRWLOCK only - no STL
// object crosses the DLL boundary.
constexpr int kGameThreadWorkCapacity = 256;
using GameThreadExecutorFn = void(__cdecl*)(void* item);
inline void* g_gameThreadWork[kGameThreadWorkCapacity] = {};
inline int g_gameThreadWorkHead = 0;
inline int g_gameThreadWorkCount = 0;
inline SRWLOCK g_gameThreadWorkLock = SRWLOCK_INIT;
inline std::atomic<GameThreadExecutorFn> g_gameThreadExecutor{nullptr};
// The first thread that runs the pump tick is the game thread; bodies and me.Random may only run there.
inline std::atomic<unsigned long> g_gameThreadId{0};
inline std::atomic<bool> g_saveSerialising{false};
inline std::atomic<unsigned long long> g_saveGuardClearedCount{0};
inline std::atomic<unsigned long long> g_gameThreadWorkDrained{0};
inline std::atomic<unsigned long long> g_gameThreadWorkRefused{0};
inline std::atomic<unsigned long long> g_gameThreadWorkDeferredSave{0};

// The record the bridge hands the installed save-event observer; mirrors
// ck2net/Host/Managed/CoSaveBridge.cs. event: 0 SessionReset, 1 Written, 2 AutoWritten,
// 3 LoadBegin, 4 LoadEnd; every string is valid only for the call.
struct CoSaveEvent {
    std::int32_t event;
    std::int32_t flags;
    std::int32_t result;
    std::int32_t ironman;
    const char* streamPath;
    const char* saveName;
    const char* absolutePath;
};
static_assert(std::is_standard_layout<CoSaveEvent>::value, "CoSaveEvent crosses the ABI");
static_assert(std::is_trivially_copyable<CoSaveEvent>::value, "CoSaveEvent crosses the ABI");
static_assert(sizeof(CoSaveEvent) == 40, "CoSaveEvent is 40 bytes on x64");
using CoSaveEventObserverFn = void(__cdecl*)(const CoSaveEvent* event);
inline std::atomic<CoSaveEventObserverFn> g_saveEventObserver{nullptr};

// The mod folder name whose Configure is running: the script key prefix.
inline char g_currentMod[ck2net::kModIdMax + 1] = {};
// The configuring mod's root (the net folder above ck2se\net removed), set with g_currentMod
// while ConfigureFolder runs; a sprite declaration captures it at record time.
inline char g_currentModRoot[1024] = {};

#if defined(CK2NET_TEST_SEAMS)
inline const char* g_testFolderList = nullptr;
inline int g_testFolderListBytes = 0;
#endif

// One defined_text entry on the wire: the localisation key, the port's trigger body and state,
// then the engine's weight factor (entry+0x118, read at 0x14082E9B0#L15). 32 bytes on x64.
struct DefinedTextEntrySpec
{
    const char* localisationKey;
    void* triggerBody;
    void* triggerState;
    std::int32_t weight;
    std::int32_t reserved;
};
static_assert(std::is_standard_layout<DefinedTextEntrySpec>::value,
              "DefinedTextEntrySpec is part of the ABI wire shape");
static_assert(std::is_trivially_copyable<DefinedTextEntrySpec>::value,
              "DefinedTextEntrySpec is part of the ABI wire shape");
static_assert(sizeof(DefinedTextEntrySpec) == 32,
              "DefinedTextEntrySpec layout is the wire ABI");

// One defined_text entry where the text is either static (a localisation key or literal, carried
// as the entry key) or a scope -> string callback: text is null for a callback, textBody/textState
// are null for static text. 48 bytes on x64.
struct DefinedTextEntrySpecV2
{
    const char* text;
    void* triggerBody;
    void* triggerState;
    std::int32_t weight;
    std::int32_t reserved;
    void* textBody;
    void* textState;
};
static_assert(std::is_standard_layout<DefinedTextEntrySpecV2>::value,
              "DefinedTextEntrySpecV2 is part of the ABI wire shape");
static_assert(std::is_trivially_copyable<DefinedTextEntrySpecV2>::value,
              "DefinedTextEntrySpecV2 is part of the ABI wire shape");
static_assert(sizeof(DefinedTextEntrySpecV2) == 48,
              "DefinedTextEntrySpecV2 layout is the wire ABI");

#include "ck2net_abi_table.g.h"

using ck2net::kSlotAddTrait;
using ck2net::kSlotAddVariable;
using ck2net::kSlotAge;
using ck2net::kSlotAi;
using ck2net::kSlotClearFlag;
using ck2net::kSlotCheck;
using ck2net::kSlotCount;
using ck2net::kSlotDo;
using ck2net::kSlotFrom;
using ck2net::kSlotGetId;
using ck2net::kSlotGetVariable;
using ck2net::kSlotHasDlc;
using ck2net::kSlotHasFlag;
using ck2net::kSlotHasGameRule;
using ck2net::kSlotHasHeresies;
using ck2net::kSlotHasTrait;
using ck2net::kSlotHasVariable;
using ck2net::kSlotInCommand;
using ck2net::kSlotIsAlive;
using ck2net::kSlotIsAtLocation;
using ck2net::kSlotIsFriend;
using ck2net::kSlotIsLiegeOrAbove;
using ck2net::kSlotIsPowerfulVassal;
using ck2net::kSlotIsRival;
using ck2net::kSlotIsSibling;
using ck2net::kSlotIsLover;
using ck2net::kSlotIsFemale;
using ck2net::kSlotIsPatrician;
using ck2net::kSlotIsHeretic;
using ck2net::kSlotIsCloseRelative;
using ck2net::kSlotIsMotherOf;
using ck2net::kSlotHasMinorTitle;
using ck2net::kSlotHasJobTitle;
using ck2net::kSlotHasPlot;
using ck2net::kSlotNumOfCountTitles;
using ck2net::kSlotPrisoner;
using ck2net::kSlotAddFertility;
using ck2net::kSlotAddMilitaryTechPoints;
using ck2net::kSlotAddEconomyTechPoints;
using ck2net::kSlotAddCultureTechPoints;
using ck2net::kSlotDeath;
using ck2net::kSlotGiveNickname;
using ck2net::kSlotAddProvinceModifier;
using ck2net::kSlotRemoveProvinceModifier;
using ck2net::kSlotCreateCharacter;
using ck2net::kSlotSocietyMemberOf;
using ck2net::kSlotSocietyRank;
using ck2net::kSlotSocietyRankIs;
using ck2net::kSlotProvinceCulture;
using ck2net::kSlotProvinceReligion;
using ck2net::kSlotSetCulture;
using ck2net::kSlotSetReligion;
using ck2net::kSlotAbdicate;
using ck2net::kSlotBanish;
using ck2net::kSlotHasGlobalFlag;
using ck2net::kSlotSetGlobalFlag;
using ck2net::kSlotClearGlobalFlag;
using ck2net::kSlotFlagDaysLeft;
using ck2net::kSlotSetTimedFlag;
using ck2net::kSlotReduceFlagDays;
using ck2net::kSlotExtendFlagDays;
using ck2net::kSlotHasArtifact;
using ck2net::kSlotAddArtifact;
using ck2net::kSlotDestroyArtifact;
using ck2net::kSlotArtifactSet;
using ck2net::kSlotIsValid;
using ck2net::kSlotLocationProvince;
using ck2net::kSlotLanded;
using ck2net::kSlotOpinion;
using ck2net::kSlotPiety;
using ck2net::kSlotWealth;
using ck2net::kSlotPrestige;
using ck2net::kSlotPrev;
using ck2net::kSlotRandom;
using ck2net::kSlotRoot;
using ck2net::kSlotSetFlag;
using ck2net::kSlotSetWealth;
using ck2net::kSlotSetVariable;
using ck2net::kSlotLearning;
using ck2net::kSlotMartial;
using ck2net::kSlotTier;
using ck2net::kSlotHasLaw;
using ck2net::kSlotTraitSet;
using ck2net::kSlotRemoveTrait;
using ck2net::kSlotTraitNamed;
using ck2net::kSlotHasTraitId;
using ck2net::kSlotReligionId;
using ck2net::kSlotDiplomacy;
using ck2net::kSlotStewardship;
using ck2net::kSlotIntrigue;
using ck2net::kSlotMarried;
using ck2net::kSlotOppositeSex;
using ck2net::kSlotSameSex;

// A false entry keeps the fail-closed stub rather than answering from a guessed offset.
inline bool g_characterWired[kSlotCount] = {};

inline bool g_containerWired = false;

inline bool g_religionWired = false;

inline bool g_cultureWired = false;

inline bool g_titleWired = false;

inline bool g_worldWired = false;

inline bool g_slotSaid[kSlotCount] = {};

// Random: the plugin's own splitmix64 generator, seeded once from the caller's character id and never the engine's.
// A fresh process loading the same save replays the same sequence, which the engine's unproven RNG could not.
constexpr std::uint64_t kRandomSeedSalt = 0x9E3779B97F4A7C15ull;
inline std::uint64_t g_randomState = 0;
inline bool g_randomSeeded = false;
inline bool g_randomRangeSaid = false;
inline std::atomic<bool> g_randomThreadRefused{false};

bool BuildDecisionEngine();
void BuildDecisionTooltipsEngine();
void* DecisionManager();
DecisionRecord* FindDecision(const char* name);
void DestroyDecisionClause(void* clause);
bool VectorHas(void* vector, void* value);
void* MakeDecisionClause(const char* name, int shape, void* body, void* state, void* token);
void* MakeNamedClause(const char* modId, const char* name, int shape, void* body, void* state,
                      void* token);

bool BuildEventEngine();
void BuildActiveEventEngine();
void* EventManager();
void DestroyEventObject(void* object);
EventRecord* FindEvent(const char* name);
EventBlock* FindEventBlock(const char* modId);
bool EnsureEventBlock(const char* modId);

unsigned char __cdecl TableRegisterEvent(const char* name, const char* title, const char* desc,
                                         void* triggerBody, void* triggerState, int hideWindow,
                                         const EventOptionSpec* options, int optionCount);
int __cdecl TableRegisterEventNamespace(const char* name);
unsigned char __cdecl TableRegisterEventAt(const char* name, const char* namespaceName,
                                           int ordinal, const char* title, const char* desc,
                                           void* triggerBody, void* triggerState, int hideWindow,
                                           const EventOptionSpec* options, int optionCount);
EventRecord* FindEventById(std::int32_t id);
// The block a mod took for a namespace name; null when no mod of this build took one.
IdNamespace* FindIdNamespace(const char* name);
// The console `event` command's fire on the game thread with no body scope: phase must be inGame,
// the receiver is the active player character (world+0x3f0), the context is built clean. Returns
// the status byte documented at ck2net/gen/abi.csv word 162.
unsigned char __cdecl FireEventForPlayer(const char* name, int* outEventId, int* outCharacterId);
// The targeted half of the console fire: characterId 0 is the active player, a positive id is
// resolved through the by-id lookup and becomes the receiver scope, and the local human record
// (0x14078E890) rides as CEvent::Fire's 5th argument for a positive id (the console shape;
// status 6 when it cannot be resolved). Status 9 = no live character, 10 = negative id; the other
// bytes are FireEventForPlayer's (ABI word 180, kept for compatibility; the HTTP route uses
// FireEventWithController).
unsigned char __cdecl FireEventForCharacter(const char* name, int characterId, int* outEventId,
                                            int* outCharacterId);
// The route fire with an explicit 5th-argument mode: controller 0 auto passes null (the
// script/chain shape: an AI receiver takes the engine AI arm, the active player gets its window),
// 1 player passes the local human record (0x14078E890; status 6 fail closed when unresolved), and
// 2 ai passes null like auto (the engine's AI-arm gate 0x1406CE130#L166-L169 checks the receiver's
// human-control bit before the 5th argument, so a human-controlled receiver still behaves as
// auto; no CEvent::Fire parameter forces AI for it). Status 10 = invalid request (negative id or
// controller outside 0..2); the other bytes are FireEventForCharacter's (ABI word 192).
unsigned char __cdecl FireEventWithController(const char* name, int characterId, int controller,
                                              int* outEventId, int* outCharacterId);
unsigned char __cdecl TableFireEvent(const char* name, void* character);
unsigned char __cdecl TableFireEventFrom(const char* name, void* character, void* from);
unsigned char __cdecl TableFireEventDelayed(const char* name, void* character, int days,
                                            int random);
unsigned char __cdecl TableSaveEventTarget(void* object, const char* name, int kind);
void* __cdecl TableResolveEventTarget(void* character, const char* name, int* outKind);
unsigned char __cdecl TableSetEventTime(const char* name, int timeKind, int timeDays);
unsigned char __cdecl TableSetEventTriggeredOnly(const char* name, int triggeredOnly);
unsigned char __cdecl TableSetEventTimeModifiers(const char* name,
                                                 const EventTimeModifierSpec* specs, int count);
unsigned char __cdecl TableSetDecisionExtra(const char* name, int slotKind, float factor,
                                            void* body, void* state,
                                            const EventTimeModifierSpec* specs, int count);
unsigned char __cdecl TableSetEventOptionScore(const char* name, int optionIndex, float factor,
                                               void* body, void* state,
                                               const EventTimeModifierSpec* specs, int count);
unsigned char __cdecl TableSetEventImmediate(const char* name, void* body, void* state);
unsigned char __cdecl TableSetEventKind(const char* name, int kind);
// 0x1406C53D0: one 0xd0 text entry, shared by title, description and a single picture.
void* MakeEventPicker(const char* key);
unsigned char __cdecl TableSetEventVisuals(const char* name, const char* picture,
                                           const char* border);
unsigned char __cdecl TableSetDecisionIcon(const char* name, const char* icon);
unsigned char __cdecl TableSetDecisionFields(const char* name, const char* filter,
                                             const char* aiTargetFilter, const char* buttonName);
unsigned char __cdecl TableSetDecisionHighPriority(const char* name, int highPriority);
unsigned char __cdecl TableAddOpinion(void* character, void* other, const char* modifier, int value,
                                      int years, int months);
void __cdecl TableAddFriend(void* character, void* other);
void __cdecl TableAddRival(void* character, void* other);
void __cdecl TableAddLover(void* character, void* other);

void __cdecl TableAddBetrothal(void* character, void* other);
void __cdecl TableRevealPlot(void* character, void* discoverer);
unsigned char __cdecl TablePrisoner(void* character);
unsigned char __cdecl TableAddFertility(void* character, int milli);
unsigned char __cdecl TableAddMilitaryTechPoints(void* character, int milli);
unsigned char __cdecl TableAddEconomyTechPoints(void* character, int milli);
unsigned char __cdecl TableAddCultureTechPoints(void* character, int milli);
unsigned char __cdecl TableDeath(void* character, const char* reason, void* killer);
unsigned char __cdecl TableGiveNickname(void* character, const char* name);
unsigned char __cdecl TableAddProvinceModifier(int provinceId, const char* name, int days);
unsigned char __cdecl TableRemoveProvinceModifier(int provinceId, const char* name);
int __cdecl TableProvinceTechLevel(int provinceId, const char* name);
unsigned char __cdecl TableTitleAddBuilding(void* title, const char* name);
unsigned char __cdecl TableTitleRemoveBuilding(void* title, const char* name);
unsigned char __cdecl TableCharacterImprison(void* character);
unsigned char __cdecl TableScaledWealth(void* character, int thousandths);
unsigned char __cdecl TableScaledWealthIs(void* character, int thousandths);
unsigned char __cdecl TableSocietyMemberOf(void* character, const char* society);
int __cdecl TableSocietyRank(void* character);
unsigned char __cdecl TableSocietyRankIs(void* character, const char* society, int rank);
int __cdecl TableProvinceCulture(int provinceId, void** outObject);
int __cdecl TableProvinceReligion(int provinceId, int* outId, void** outObject,
                                  void** outGroup);
unsigned char __cdecl TableSetCulture(void* character, void* culture);
unsigned char __cdecl TableSetReligion(void* character, void* religion);
unsigned char __cdecl TableAbdicate(void* character, unsigned char value);
unsigned char __cdecl TableBanish(void* character);
unsigned char __cdecl TableAddModifierInherit(void* character, const char* name, int days,
                                              unsigned char hidden, unsigned char inherit);

int __cdecl TableDeclareContent(const char* kind, const char* modId, const char* name, int order,
                                int hasOrder, const ck2net::content::DeclaredField* fields,
                                int fieldCount);

struct ScopeLinkEngine {
    int version;
    void** contextVtable;  // 0x140FF6C78, the class slot 7 clear and slot 0 dtor belong to
    void (*resolve)(std::int32_t* value, const void* in, void* out, char allowRestricted);
    void (*cloneContext)(void* destination, const void* source, char deep);
    void (*destroyContext)(void* context);
    void (*setCharacter)(void* context, void* character);
    // The chain copy 0x1406D3F90: rebuilds a context's root/from/prev links against a source.
    void (*chainCopy)(void* destination, const void* source, int depth);
    void* (*allocate)(std::size_t size);
    void (*deallocate)(void* block);
    // The cells of a fresh context's default slots (0x1406D5250#L15-L31), as addresses: their
    // values are read at fire time, after the engine's singleton constructor has run.
    void* contextField58Cell;
    void* contextField20Cell;
    void* contextFieldA0Cell;
    void* nullCharacterCell;
    void* contextField28Cell;
};
constexpr int kScopeLinkEngineVersion = 2;
inline ScopeLinkEngine g_scopeLink{};
inline bool g_scopeLinkWired = false;
// The shallow-context size the clone, the save arm and a fire's carry share (0x1406D5510).
constexpr std::size_t kScopeContextSize = 0x108;
inline void (*g_eventTargetSave)(void* context, int nameIndex, void* scope, int reserved) = nullptr;

#if defined(CK2NET_TEST_SEAMS)
inline void* g_scopeLinkContextOverride = nullptr;
#endif

enum ScopeLinkReason : unsigned {
    kScopeLinkReasonUnsettled = 1u << 0,
    kScopeLinkReasonNoContext = 1u << 1,
    kScopeLinkReasonNoEngine = 1u << 2,
    kScopeLinkReasonKindToken = 1u << 3,
    kScopeLinkReasonProvinceMarker = 1u << 4,
    kScopeLinkReasonForeignContext = 1u << 5,
    kScopeLinkReasonInferred = 1u << 6,
    kScopeLinkReasonFault = 1u << 7,
    kScopeLinkReasonDeclaredKind = 1u << 8,
    kScopeLinkReasonValueEmpty = 1u << 9,
};

// One word per row: the reasons reach 1<<9, so a byte row would truncate; DeclaredKind and
// ValueEmpty live in the clause's Head::valueFlags, which also makes them one line per clause.
inline unsigned g_scopeLinkReported[ck2net::kScopeLinkRowCount] = {};
inline std::uint64_t g_scopeLinkUnknown[16] = {};
inline int g_scopeLinkUnknownCount = 0;
struct ScopeLinkTarget {
    int tokenId;
    int slot;
    int kind;
    bool strictKind;
};
// The content applier: definitions recorded at Configure are inserted at the append window.
constexpr std::uint64_t kIdContentOperatorNew = 26477;    // 0x140DC423C operator_new
constexpr std::uint64_t kIdContentStringAssign = 2685;    // 0x1400B1240 std::string::assign
constexpr std::uint64_t kIdContentStringDestroy = 2640;   // 0x1400AF430 std::string destructor
constexpr std::uint64_t kIdContentGrowStringList = 3901;  // 0x14016A170 vector<string> grow
constexpr std::uint64_t kIdHoldingAddBuilding = 17276;     // 0x1409ED4A0 settlement add
constexpr std::uint64_t kIdHoldingRemoveBuilding = 17277;  // 0x1409ED8B0 settlement remove
constexpr std::uint64_t kIdCharacterImprison = 4911;       // 0x14023AD90 the prison action
constexpr std::uint64_t kIdContentFindName = 4122;        // 0x14017C760 registry find
constexpr std::uint64_t kIdContentFindNameHash = 4374;    // 0x1401AC900 the plain name-hash lookup
constexpr std::uint64_t kIdMinorTitleFindName = 18147;    // 0x140A87680 the title DB's own name finder
// game_rule (kinds.csv): the rule DB's by-id lookup, the identity vector's growth, the option
// vector's growth and the option class word. 0x140730270 binary-searches the records by +0x10.
constexpr std::uint64_t kIdGameRuleFind = 13345;          // 0x140730270 rule DB by-id lookup
constexpr std::uint64_t kIdContentIdentityGrow = 3101;    // 0x1400EB840 vector<u32> grow
constexpr std::uint64_t kIdGameRuleOptionGrow = 13372;    // 0x140732810 vector<option> grow
constexpr std::uint64_t kIdGameRuleOptionVtableRva = 0x1067290; // 0x141067290 the option class
constexpr std::uint64_t kIdContentAppendWindow = 7296;    // 0x140387290 the append window
// law / law_group (kinds.csv): the law-group finder in manager+0x268, the default-group attach
// and the default law group sentinel cell at DAT_141665E70.
constexpr std::uint64_t kIdLawGroupFindName = 8897;       // 0x14046DAD0 law-group name finder
constexpr std::uint64_t kIdLawAttachDefaultGroup = 8846;  // 0x1404650A0 law -> group pointer and flags
constexpr std::uint32_t kLawDefaultGroupCellRva = 0x1665E70; // DAT_141665E70, a cell to the default group
// cultures (kinds.csv): the name-alias map insert, the string/int vector pushes, the graphical
// culture lookup and its lazy manager, and the embedded block namer.
constexpr std::uint64_t kIdCultureAliasMap = 8771;        // 0x14045C770 alias map insert
constexpr std::uint64_t kIdCultureStringVectorPush = 3896; // 0x140169E00 vector<string> push
constexpr std::uint64_t kIdCultureIntVectorPush = 3099;   // 0x1400EB720 vector<int> push
// government (kinds.csv): the holding-type and tier token maps the parser's list arms call.
constexpr std::uint64_t kIdHoldingIndexMap = 17322;        // 0x1409FA640 holding name token -> 0..9
constexpr std::uint64_t kIdTierMap = 17933;                // 0x140A4E9D0 tier name token -> 1..5
constexpr std::uint64_t kIdGraphicalCultureManager = 14124; // 0x1407B9820 graphical culture DB
constexpr std::uint64_t kIdGraphicalCultureLookup = 14128;  // 0x1407BA2E0 graphical culture find
constexpr std::uint64_t kIdCultureBlockName = 15268;      // 0x140870910 name the embedded modifier block
constexpr std::uint64_t kIdModifierBlockCtor = 15231;     // 0x14086CD20 the 0x398 modifier block ctor
constexpr std::uint64_t kIdReligionLinker = 16817;       // 0x14099D5C0 religion parent/reformed resolution and inheritance

// defined_text: the loader builds the 0x58 provider inline (0x140463530#L208-L216),
// so there is no provider ctor id; the 0x120 entry keeps its own ctor (0x140462AC0, 8820) and the
// registry is the heap vector behind DAT_141665E68 (0x140808EE0#L31-L37).
constexpr std::uint64_t kIdDefinedTextEntryCtor = 8820;        // 0x140462AC0
constexpr std::uint64_t kIdDefinedTextEvaluate = 8825;         // 0x140462F60 provider evaluation
constexpr std::uint32_t kDefinedTextProviderVtableRva = 0x102C178; // 0x14102C178
constexpr std::uint32_t kDefinedTextEntryVtableRva = 0x102C1A8;   // 0x14102C1A8
constexpr std::uint32_t kDefinedTextRegistryRva = 0x1665E68;      // DAT_141665E68, a cell to the vector
constexpr std::size_t kDefinedTextProviderSize = 0x58;
constexpr std::size_t kDefinedTextEntrySize = 0x120;
constexpr std::size_t kDefinedTextNameOffset = 0x10;
constexpr std::size_t kDefinedTextEntryVectorOffset = 0x30;
constexpr std::size_t kDefinedTextTriggerOffset = 0x30;  // the 0x60 block; children +0x40
constexpr std::size_t kDefinedTextWeightOffset = 0x90;   // the 0x88 block; base at +0x118
constexpr std::size_t kDefinedTextWeightBaseOffset = 0x118;
constexpr std::size_t kDefinedTextFallbackOffset = 0x48;
constexpr std::size_t kDefinedTextUseFirstValidOffset = 0x50;  // the inverted Random
constexpr std::size_t kDefinedTextKeyOffset = 0x10;      // the entry's localisation_key
constexpr std::uint32_t kDefinedTextClassWord = 0x18e;

struct PendingDefinedTextEntry {
    std::string key;
    void* triggerBody = nullptr;
    void* triggerState = nullptr;
    std::int32_t weight = 1;
    void* textBody = nullptr;
    void* textState = nullptr;
};

struct PendingDefinedTextRegistration {
    std::string modId;
    std::string name;
    std::vector<PendingDefinedTextEntry> entries;
    std::string fallback;
    void* fallbackBody = nullptr;
    void* fallbackState = nullptr;
    bool random = true;
};

inline std::vector<PendingDefinedTextRegistration> g_pendingDefinedTexts;

// The defined_text evaluator detour (0x140462F60) and the callback entries it replaces. A callback
// entry carries a unique marker key so the detour recognises the entry the engine chose from the
// string the trampoline returned; static text entries never match a marker.
using DefinedTextEvaluateFn = void* (__cdecl*)(void* provider, void* out, void* context);
using DefinedTextTextFn = const char* (__cdecl*)(void* character, void* state);
inline bool g_definedTextEvaluateWired = false;
inline bool g_definedTextEvaluateMissingLogged = false;
inline ck2se::HookHandle g_definedTextEvaluateHook{};
inline DefinedTextEvaluateFn g_definedTextEvaluateOriginal = nullptr;
inline void* g_definedTextNullCharacterCell = nullptr;

struct PendingContentField {
    std::string field;
    std::uint32_t type = 0;
    std::int64_t integer = 0;
    std::string text;
    std::vector<std::string> items;
};

struct PendingBlockValue {
    std::string script;
    std::uint32_t slot = 0;
    std::int32_t milli = 0;
    std::uint32_t blockOffset = 0;
    bool hasBlockOffset = false;
};

struct PendingContentDeclaration {
    std::string kind;
    std::string modId;
    std::string name;
    std::int32_t order = 0;
    bool hasOrder = false;
    std::vector<PendingContentField> fields;
    std::vector<PendingBlockValue> block;
};

inline std::vector<PendingContentDeclaration> g_pendingContent;
inline std::atomic<bool> g_contentConfigured{false};
inline std::atomic<bool> g_contentWindowFired{false};
inline std::atomic<bool> g_contentApplied{false};
// True once ApplyContent ran the applier pass (GET /game/content "appendRan").
inline std::atomic<bool> g_contentAppendRan{false};

// The content manifest (GET /game/content): one entry per declaration attempt, upgraded as it is
// recorded and applied; game-thread only, like the registries it mirrors.
enum : int {
    kContentStageDeclared = 1,
    kContentStageRecorded = 2,
    kContentStageApplied = 3,
};

struct ContentLedgerItem {
    char modId[ck2net::kModIdMax + 1] = {};
    char kind[24] = {};
    char name[ck2net::kKeyTextMax + 1] = {};
    std::int32_t id = -1;
    std::int32_t stage = kContentStageDeclared;
};
inline std::vector<ContentLedgerItem> g_contentLedger;

struct ContentAppendKindState {
    char kind[32] = {};
    int state = 0;
};
inline std::vector<ContentAppendKindState> g_contentAppendStates;

void NoteContentDeclared(const char* modId, const char* kind, const char* name, int id = -1);
void NoteContentRecorded(const char* modId, const char* kind, const char* name);
void NoteContentApplied(const char* modId, const char* kind, const char* name, int id = -1);
inline bool g_contentWindowInstalled = false;
inline ck2se::HookHandle g_contentWindowHook{};
using ContentWindowFn = void(__cdecl*)(void*);
inline ContentWindowFn g_contentWindowOriginal = nullptr;

struct ModifierSlotRow {
    const char* script;
    std::uint32_t slot;
    const char* locator;
};
// A harness process does not map the game module: a real resolve would fault, so only the test build substitutes.
#if defined(CK2NET_TEST_SEAMS)
inline void* g_contentRegistryOverride = nullptr;
inline std::uint32_t g_contentRvaOverrideRva = 0;
inline void* g_contentRvaOverrideValue = nullptr;
inline const ck2net::Ck2NetKindDesc* const* g_contentKindsOverride = nullptr;
inline std::uint32_t g_contentKindCountOverride = 0;
// defined_text has no descriptor: a harness hands the 0x18 vector and the two class words directly.
inline void* g_definedTextRegistryOverride = nullptr;
inline void* g_definedTextProviderVtableOverride = nullptr;
inline void* g_definedTextEntryVtableOverride = nullptr;
// The DLC list header a harness hands the DLC read (begin, end, cap); unavailable forces the
// unresolved-image path.
inline void* g_dlcListOverride = nullptr;
inline bool g_dlcListUnavailable = false;
#endif

// The DLC registry vector: DAT_141773660 begin, +8 end, +0x10 cap; rows are 0x28 bytes with the
// std::string name at +0 (0x1408E4260#L30-L59, 0x1408E4A20#L10-L16).
constexpr std::uint32_t kDlcListRva = 0x1773660u;
constexpr std::size_t kDlcListRowSize = 0x28;
// Building registration: both clause slots are 0x60 values at +0x490/+0x4F0, so a body joins one as a child of its +0x10 vector.
// The append window has no duplicate check: a second name shadows the first, so this entry refuses it.
namespace buildingkind = ck2net::content::building;
namespace opinionmodifier = ck2net::content::opinion_modifier;
namespace eventmodifier = ck2net::content::event_modifier;
namespace nicknamekind = ck2net::content::nickname;

constexpr std::size_t kBuildingTriggerOffset = 0x490;   // key trigger, token 0x2877
constexpr std::size_t kBuildingPotentialOffset = 0x4F0; // key potential, token 0x2aa1
struct PendingBuildingRegistration {
    std::string modId;
    std::string name;
    void* potentialBody = nullptr;
    void* potentialState = nullptr;
    void* triggerBody = nullptr;
    void* triggerState = nullptr;
};

inline std::vector<PendingBuildingRegistration> g_pendingBuildings;

// Minor titles: the four clause slots are 0x60-byte blocks inside the 0x4b8 definition (the two
// allowed_to_* values and the two effect blocks), so a body joins one as a child of its +0x10 vector.
namespace minortitlekind = ck2net::content::minor_title;

constexpr std::size_t kMinorTitleAllowedToHoldOffset = 0x2f8;  // key allowed_to_hold, token 0x31bf
constexpr std::size_t kMinorTitleAllowedToGrantOffset = 0x358; // key allowed_to_grant, token 0x31c0
constexpr std::size_t kMinorTitleGainEffectOffset = 0x118;     // key gain_effect, token 0x2a8d
constexpr std::size_t kMinorTitleLoseEffectOffset = 0x178;     // key lose_effect, token 0x2a89
// The title DB is a heap singleton behind the pointer at DAT_141667508 (0x140388180#L343-L347).
constexpr std::uint32_t kMinorTitleDbRva = ck2net::kTitleDatabaseRva;
constexpr std::size_t kMinorTitleHashOffset = ck2net::kMinorTitleHashOffset;  // count +0x160, buckets +0x168, vector +0x170

struct PendingMinorTitleRegistration {
    std::string modId;
    std::string name;
    void* holdBody = nullptr;
    void* holdState = nullptr;
    void* grantBody = nullptr;
    void* grantState = nullptr;
    void* gainBody = nullptr;
    void* gainState = nullptr;
    void* loseBody = nullptr;
    void* loseState = nullptr;
};

inline std::vector<PendingMinorTitleRegistration> g_pendingMinorTitles;

// Job titles: the six embedded clause blocks of the 0x380 definition (two trigger and four
// effect slots), found by the field rows of the job_title descriptor.
namespace jobtitlekind = ck2net::content::job_title;

struct PendingJobTitleRegistration {
    std::string modId;
    std::string name;
    void* allowBody = nullptr;
    void* allowState = nullptr;
    void* dismissBody = nullptr;
    void* dismissState = nullptr;
    void* gainBody = nullptr;
    void* gainState = nullptr;
    void* loseBody = nullptr;
    void* loseState = nullptr;
    void* retireBody = nullptr;
    void* retireState = nullptr;
    void* deathBody = nullptr;
    void* deathState = nullptr;
};

inline std::vector<PendingJobTitleRegistration> g_pendingJobTitles;

// One explicit clause install (ABI SetDefinitionClause): kind descriptor + name + field row +
// Attach (0) or Replace (1), applied after the content append window.
struct PendingDefinitionClause {
    std::string kind;
    std::string modId;
    std::string name;
    std::string field;
    int mode = 0;
    void* body = nullptr;
    void* state = nullptr;
};

inline std::vector<PendingDefinitionClause> g_pendingDefinitionClauses;
inline int g_definitionClausesApplied = 0;

// One pending law clause install (ABI SetLawClause): slot 0-2 are the pointer-stored trigger
// clauses (potential, from_potential, third_party_potential), slot 3-6 the inline weighted
// blocks (ai_will_do float, default_selection int + byte +0x921, third_party_score int,
// ai_acceptance int + threshold +0x90 / show-maybe +0x94). Applied after the content window.
struct PendingLawClause {
    std::string modId;
    std::string name;
    int slot = 0;
    float factor = 0.0f;
    void* body = nullptr;
    void* state = nullptr;
    std::vector<EventTimeModifierSpec> specs;
    int yesThreshold = 0;
    int showMaybe = -1;
};

inline std::vector<PendingLawClause> g_pendingLawClauses;
inline int g_lawClausesApplied = 0;

// One pending succession_voting weighted block (ABI SetSuccessionVotingBlock): slot 0
// candidate_vote_score (+0x18), slot 1 elector_selection (+0xa8, its own vtable kept, max_amount
// at +0x138 when hasMaxAmount), slot 2 elector_vote_strength (+0x140). Applied after the content
// window; a supplied block replaces the parsed trigger, entries and factor wholesale.
struct PendingSuccessionVotingBlock {
    std::string modId;
    std::string name;
    int slot = 0;
    int factor = 1;
    int hasMaxAmount = 0;
    int maxAmount = 0;
    void* body = nullptr;
    void* state = nullptr;
    std::vector<EventTimeModifierSpec> specs;
};

inline std::vector<PendingSuccessionVotingBlock> g_pendingSuccessionVotingBlocks;

// One pending succession_voting stance list (ABI SetSuccessionVotingStances): the replacement
// destroys the existing owned 0xb8 stance objects and rebuilds the vector at +0x1d0.
struct PendingSuccessionVotingStance {
    std::string name;
    int factor = 1;
    int icon = 0;
    void* body = nullptr;
    void* state = nullptr;
    std::vector<EventTimeModifierSpec> specs;
};

struct PendingSuccessionVotingStances {
    std::string modId;
    std::string name;
    std::vector<PendingSuccessionVotingStance> stances;
};

inline std::vector<PendingSuccessionVotingStances> g_pendingSuccessionVotingStances;
inline int g_successionVotingBlocksApplied = 0;
inline int g_successionVotingStancesApplied = 0;

// One pending generic weighted-block replacement (ABI SetContentWeightedBlock): the kind and
// field row must resolve to a Ck2NetValueType::WeightedBlock descriptor field; the offset comes
// from that row rather than a per-kind slot table. Applied after the content window.
struct PendingContentWeightedBlock {
    std::string kind;
    std::string modId;
    std::string name;
    std::string field;
    int factor = 1;
    float factorFloat = 1.0f;
    bool factorIsFloat = false;
    void* body = nullptr;
    void* state = nullptr;
    std::vector<EventTimeModifierSpec> specs;
};

inline std::vector<PendingContentWeightedBlock> g_pendingContentWeightedBlocks;
inline int g_contentWeightedBlocksApplied = 0;

// The deferred content queues are recorded at Configure time and drained by the content window;
// a rejected mod's records are trimmed back to the mark taken before its Configure ran.
struct ContentPendingMark {
    std::size_t content = 0;
    std::size_t buildings = 0;
    std::size_t minorTitles = 0;
    std::size_t jobTitles = 0;
    std::size_t definitionClauses = 0;
    std::size_t lawClauses = 0;
    std::size_t successionBlocks = 0;
    std::size_t successionStances = 0;
    std::size_t weightedBlocks = 0;
    std::size_t definedTexts = 0;
    std::size_t ledger = 0;
    std::size_t sprites = 0;
};

ContentPendingMark ContentPendingMarkNow();
std::size_t ContentPendingRollback(const ContentPendingMark& mark);

// The load epoch: the world ctor runs again on every load (0x140389BB0#L76), even at a reused address.
using WorldCtorFn = void(__cdecl*)();
inline ck2se::HookHandle g_worldCtorHook{};
inline WorldCtorFn g_worldCtorOriginal = nullptr;
inline bool g_worldCtorInstalled = false;



#if defined(CK2NET_TEST_SEAMS)
inline void* g_characterContextOverride = nullptr;
#endif

#if defined(CK2NET_TEST_SEAMS)
struct TestScheduledFire {
    int days;
    int random;
    int delay;
};
constexpr int kMaxTestScheduledFires = 32;
inline TestScheduledFire g_testScheduledFires[kMaxTestScheduledFires] = {};
inline int g_testScheduledFireCount = 0;
// One per fire that carried its receiver: the balance check counts those clones too.
inline int g_testScopeCarries = 0;
// One per fresh context the route fire built and destroyed: it clones nothing, so the balance
// check counts these apart.
inline int g_testSessionFireContexts = 0;
#endif

struct FireTarget {
    // The id the name means. No Record: the table may name a vanilla or .txt event.
    std::int32_t id = 0;
    void* object = nullptr;
    void* context = nullptr;
    void* manager = nullptr;
    const char* modId = "?";
};

// The seams: every helper one group calls in another. Each is defined once, in the .cpp that
// owns it; nothing here is a definition.

void Log(int level, const char* format, ...);
void ClauseLog(int level, const char* text);
bool OwnModuleDirectory(wchar_t* out, std::size_t capacity);
bool AddNativeSearchPath(const wchar_t* directory);
void CopyText(char* out, std::size_t capacity, const char* text);
Ck2sePluginVersionData BuildVersionData();
bool ResolveId(std::uint64_t id, const char* label, std::uintptr_t& out);
void* __cdecl ResolveScope(void* context);
bool BuildActionEngine();
bool BuildClauseEngine();
bool BuildTier2Engine();
void* __cdecl OriginalCreator(void* context, char topLevel, void* arg2, void* arg3);
void __cdecl OriginalEffectFactory(void* block, void* context, int id);
void* MakeClause(void* /*user*/, const ck2net::Key& key, void* context, char /*topLevel*/);
bool MakeEffect(void* /*user*/, const ck2net::Key& key, void* block, void* context, int id);
void* __cdecl AdoptUnknownTrigger(void*, void* clause, void* context);
void __cdecl AdoptUnknownEffect(void*, void* block, void* context);
bool BuildTextClauseEngine();
bool BuildOverrideClassIndex();
std::size_t OverrideMark();
void OverrideRollback(std::size_t mark);
unsigned char RegisterOverride(const char* kindName, int shape, const char* key, int wrap,
                               void* body, void* state);
unsigned char __cdecl TableCallOriginalTrigger();
void __cdecl TableCallOriginalEffect();
const char* SlotName(int slot);
void NotWired(int slot, const char* answer);
int __cdecl StubGetId(void*);
unsigned char __cdecl StubIsValid(void*);
int __cdecl StubGetAge(void*);
int __cdecl StubGetPiety(void*);
std::int64_t __cdecl StubGetWealth(void*);
int __cdecl StubGetPrestige(void*);
unsigned char __cdecl StubIsLanded(void*);
unsigned char __cdecl StubMarried(void*);
unsigned char __cdecl StubSameSex(void*, void*);
unsigned char __cdecl StubOppositeSex(void*, void*);
unsigned char __cdecl StubAi(void*);
unsigned char __cdecl StubHasHeresies(void*);
unsigned char __cdecl StubHasDlc(void*, const char*);
unsigned char __cdecl StubHasGameRule(void*, const char*, const char*);
unsigned char __cdecl StubIsFriend(void*, void*);
unsigned char __cdecl StubIsRival(void*, void*);
unsigned char __cdecl StubIsSibling(void*, void*);
unsigned char __cdecl StubIsLiegeOrAbove(void*, void*);
unsigned char __cdecl StubIsAtLocation(void*, int);
unsigned char __cdecl StubIsAlive(void*);
unsigned char __cdecl StubIsPowerfulVassal(void*);
int __cdecl StubLocationProvince(void*);
unsigned char __cdecl StubIsLover(void*, void*);
unsigned char __cdecl StubIsFemale(void*);
unsigned char __cdecl StubIsPatrician(void*);
unsigned char __cdecl StubIsHeretic(void*);
unsigned char __cdecl StubIsCloseRelative(void*, void*);
unsigned char __cdecl StubIsMotherOf(void*, void*);
unsigned char __cdecl StubHasMinorTitle(void*, const char*);
unsigned char __cdecl StubHasJobTitle(void*, const char*);
unsigned char __cdecl StubHasPlot(void*, const char*);
int __cdecl StubNumOfCountTitles(void*);
unsigned char __cdecl StubPrisoner(void*);
unsigned char __cdecl StubAddFertility(void*, int);
unsigned char __cdecl StubAddMilitaryTechPoints(void*, int);
unsigned char __cdecl StubAddEconomyTechPoints(void*, int);
unsigned char __cdecl StubAddCultureTechPoints(void*, int);
unsigned char __cdecl StubDeath(void*, const char*, void*);
unsigned char __cdecl StubGiveNickname(void*, const char*);
unsigned char __cdecl StubAddProvinceModifier(int, const char*, int);
unsigned char __cdecl StubRemoveProvinceModifier(int, const char*);
void* __cdecl StubCreateCharacter(void*, const ck2net::CreateCharacterSpec*);
unsigned char __cdecl StubSocietyMemberOf(void*, const char*);
int __cdecl StubSocietyRank(void*);
unsigned char __cdecl StubSocietyRankIs(void*, const char*, int);
int __cdecl StubProvinceCulture(int, void**);
int __cdecl StubProvinceReligion(int, int*, void**, void**);
unsigned char __cdecl StubSetCulture(void*, void*);
unsigned char __cdecl StubSetReligion(void*, void*);
unsigned char __cdecl StubAbdicate(void*, unsigned char);
unsigned char __cdecl StubBanish(void*);
unsigned char __cdecl StubInCommand(void*);
unsigned char __cdecl StubHasTrait(void*, const char*);
unsigned char __cdecl StubHasFlag(void*, const char*);
unsigned char __cdecl StubHasVariable(void*, const char*);
int __cdecl StubGetVariable(void*, const char*);
void __cdecl StubAddVariable(void*, const char*, int);
void __cdecl StubSetVariable(void*, const char*, int);
void __cdecl StubAddTrait(void*, const char*);
void __cdecl StubSetFlag(void*, const char*);
void __cdecl StubClearFlag(void*, const char*);
unsigned char __cdecl StubHasGlobalFlag(const char*);
void __cdecl StubSetGlobalFlag(const char*);
void __cdecl StubClearGlobalFlag(const char*);
unsigned char __cdecl StubFlagDaysLeft(void*, const char*, int* outDays);
void __cdecl StubSetTimedFlag(void*, const char*, int days);
int __cdecl StubReduceFlagDays(void*, const char*, int days, int* outDays);
int __cdecl StubExtendFlagDays(void*, const char*, int days, int* outDays);
unsigned char __cdecl StubHasArtifact(void*, const char*);
unsigned char __cdecl StubAddArtifact(void*, const char*);
unsigned char __cdecl StubDestroyArtifact(void*, const char*);
int __cdecl StubArtifactSet(void*, int, int*, char*, int, unsigned char*, unsigned char*);
void __cdecl StubSetWealth(void*, double);
int __cdecl StubOpinionOf(void*, void*);
unsigned char __cdecl StubCheck(void*, const char*);
void __cdecl StubDo(void*, const char*);
int __cdecl StubGetLearning(void*);
int __cdecl StubGetMartial(void*);
int __cdecl StubGetDiplomacy(void*);
int __cdecl StubGetStewardship(void*);
int __cdecl StubGetIntrigue(void*);
int __cdecl StubGetTier(void*);
unsigned char __cdecl StubHasLaw(void*, const char*);
int __cdecl StubTraitSet(void*, int, int* outId);
void __cdecl StubRemoveTrait(void*, const char*);
int __cdecl StubTraitNamed(const char*, int* outId, void** outTrait);
unsigned char __cdecl StubHasTraitId(void*, int);
int __cdecl StubReligionId(void*);
int __cdecl StubWorldSourceCount(int, const char*);
int __cdecl StubWorldSourceStep(int, int, int* outId);
int __cdecl StubCharacterById(int, void** outCharacter);
int __cdecl StubReligionOf(void*, int, int* outId, void** outObject, void** outGroup);
int __cdecl StubReligionName(void*, int, char* buffer, int capacity);
int __cdecl StubReligionNamed(const char*, int, void** outObject);
int __cdecl StubCultureOf(void*, void** outObject);
int __cdecl StubCultureName(void*, char* buffer, int capacity);
int __cdecl StubCultureNamed(const char*, void** outObject);
int __cdecl StubTitleGet(int, void** outTitle);
int __cdecl StubTitleName(void*, char* buffer, int capacity);
int __cdecl StubTitleId(void*);
void* __cdecl StubTitleHolder(void*);
int __cdecl StubTitleProvince(void*);
unsigned char __cdecl StubTitleHasBuilding(void*, const char*);
int __cdecl StubContainerCount(void*, int container);
int __cdecl StubContainerStep(void*, int container, int, void** outElement);
int __cdecl StubTitleRank(void*);
unsigned char __cdecl StubIsValidScope(void*, int);
unsigned char __cdecl StubHasModifier(void*, const char*);
unsigned char __cdecl StubAddModifier(void*, const char*, int, unsigned char);
unsigned char __cdecl StubRemoveModifier(void*, const char*);
unsigned char __cdecl StubRemoveModifiers(void*);
unsigned char __cdecl StubModifierDaysLeft(void*, const char*, int*);
int __cdecl StubModifierReduceDays(void*, const char*, int, int*);
int __cdecl StubModifierExtendDays(void*, const char*, int, int*);
unsigned char __cdecl StubInvalidateModifiers(void*);
void NoteGameThread();
void SeedRandom(std::uint64_t seed);
int __cdecl TableRandom(void* character, int min, int max);
void ReleaseManagedState(void*);
unsigned char __cdecl TableRegisterTrigger(const char* name, int valueKind, void* body, void* state);
unsigned char __cdecl TableRegisterEffect(const char* name, int valueKind, void* body, void* state);
unsigned char __cdecl TableRegisterTriggerOverride(const char* name, int wrap, void* body, void* state);
unsigned char __cdecl TableHasScoreValue(const char* name);
unsigned char __cdecl TableRegisterScoreValue(const char* name, int mode, void* body, void* state);
// A Configure-time modifier provider: id (mod-unique), the managed body thunk, its state.
unsigned char __cdecl TableRegisterModifierProvider(const char* id, void* body, void* state);
std::size_t ScoreValueMark();
void ScoreValueRollback(std::size_t mark);
unsigned char __cdecl TableRegisterEffectOverride(const char* name, int wrap, void* body, void* state);
unsigned char __cdecl TableRegisterAction(const char* name, void* body, void* state);
// An event appended to an on_action's own events list, after everything the parse resolved.
unsigned char __cdecl TableAddActionEvent(const char* actionName, const char* eventName);
// The engine's push_back adapter: 1 appended, 0 when g_pushBack did not resolve.
int PushActionEvent(void* vector, void* event);
unsigned char __cdecl TableRegisterDecision(const char* name, void* potentialBody, void* potentialState, void* allowBody, void* allowState, void* effectBody, void* effectState);
// The decision HTTP routes: GET /game/decisions and POST /game/decisions/{name} (ABI 173/174).
// Both run on the game thread; a clean console evaluation context is built for the character
// (no body attribution exists on the pump tick).
unsigned char __cdecl ReadDecisions(void* outBuffer, int outCapacity, int* outWrittenBytes,
                                    int* outDecisionCount, int characterId);
// GET /game/decisions?tooltips=1 (ABI 189): the ReadDecisions buffer with header version 2 and
// 48-byte records carrying the four row tooltip offsets (description, effects, conditions,
// highPriority; -1 omitted), built on the game thread by ck2net_decision_tooltips.cpp.
unsigned char __cdecl ReadDecisionsWithTooltips(void* outBuffer, int outCapacity,
                                                 int* outWrittenBytes, int* outDecisionCount,
                                                 int characterId);
unsigned char __cdecl TakeDecision(const char* nameUtf8, int targetCharacterId,
                                   int* outCharacterId, int* outTargetId);
// GET /game/character/{id} (ABI 175): one character's copied plain values in the flat buffer
// documented in ck2net/gen/abi.csv word 175; runs on the game thread with a route context.
unsigned char __cdecl ReadCharacter(int characterId, void* outBuffer, int outCapacity,
                                    int* outWrittenBytes);
// GET /game/character/{id}/opinion/{otherId} (ABI 187): character `characterId`'s opinion of
// `otherId` (the engine opinion body's clamped total) plus that pair's active opinion rows
// (modifier name, definition value, count) in the flat buffer documented in
// ck2net/gen/abi.csv word 187; runs on the game thread. Status byte: 0 ok, 1 launcher,
// 2 mainMenu, 3 phase unknown, 4 buffer too small, 5 engine unavailable, refusal or fault,
// 6 character not found, 7 other character not found.
unsigned char __cdecl ReadCharacterOpinion(int characterId, int otherId, void* outBuffer,
                                           int outCapacity, int* outWrittenBytes);
// GET /game/title/{id} (ABI 176): a title's copied plain values and present building names in
// the flat buffer documented in ck2net/gen/abi.csv word 176; capital non-zero resolves the
// active player's capital holding instead of titleId. POST /game/title/{id}/building (ABI 177)
// grants or removes a building by that target and writes the resolved id and present state.
unsigned char __cdecl ReadTitle(int titleId, int capital, void* outBuffer, int outCapacity,
                                int* outWrittenBytes);
unsigned char __cdecl SetTitleBuilding(int titleId, int capital, const char* buildingUtf8,
                                       int add, int* outTitleId, int* outPresent);
// GET /game/rulers (ABI 178): landed live rulers filtered by government definition/group name
// (case-insensitive, null/empty = any) and independence (-1 any, 0 false, 1 true), capped at
// limit 1..1000, copied into the flat buffer documented in ck2net/gen/abi.csv word 178.
unsigned char __cdecl ReadRulers(const char* governmentUtf8, int independent, int limit,
                                 void* outBuffer, int outCapacity, int* outWrittenBytes);
// GET /game/content and GET /game/content/{kind} (ABI 181): the registration manifest per mod
// and kind in the flat buffer documented in ck2net/gen/abi.csv word 181; null/empty kind is all.
unsigned char __cdecl ReadContent(const char* kindUtf8, void* outBuffer, int outCapacity,
                                  int* outWrittenBytes);
// Resolves a content declaration reference by kind and name (ABI 209): 1 resolved with its
// recorded or engine id, 0 before the content window, 2 unresolved after it, 6 invalid request.
unsigned char __cdecl ContentLookup(const char* kindUtf8, const char* nameUtf8, int* outId);
// GET /game/gamerules and GET /game/gamerules/{name} (ABI 182): the engine game-rule database
// and each rule's current option in the flat buffer documented in ck2net/gen/abi.csv word 182.
unsigned char __cdecl ReadGameRules(const char* nameUtf8, void* outBuffer, int outCapacity,
                                    int* outWrittenBytes);
// GET /game/dlc and GET /game/dlc/{name} (ABI 183): the engine DLC list with the HasDlc answer
// in the flat buffer documented in ck2net/gen/abi.csv word 183.
unsigned char __cdecl ReadDlc(const char* nameUtf8, void* outBuffer, int outCapacity,
                              int* outWrittenBytes);
// POST /game/console (ABI 184): runs one console line through the engine console executor
// 0x1403F1050 with the session idler's console command table (idler+0x6600 -> window+0x88) and
// copies the engine's UTF-8 result text; status byte documented at ck2net/gen/abi.csv word 184.
unsigned char __cdecl ConsoleCommand(const char* commandUtf8, char* outputUtf8, int outputCapacity,
                                     int* outOutputBytes);
// GET /game/minor-titles (operation 0), GET /game/character/{id}/minor-titles (1) and
// POST /game/character/{id}/minor-title (2): lists the title DB minor-title definitions or the
// ones a character's ordinal byte array holds, or grants/revokes one through the engine's own
// give_minor_title and revoke writers; status byte at ck2net/gen/abi.csv word 185.
unsigned char __cdecl MinorTitleRoute(int operation, int characterId, const char* titleUtf8,
                                      int grant, void* outBuffer, int outCapacity,
                                      int* outWrittenBytes, int* outOrdinal, int* outHeld);
// POST /game/character/{id}/play (ABI 179): switches the active local player to character
// characterId through the engine console `play` handler 0x1403D7F00 when the phase is inGame;
// writes outCharacterId on 0; status byte: 0 switched, 1 launcher, 2 mainMenu, 3 phase unknown,
// 4 character not found, 5 engine unavailable, refusal or fault, 6 invalid request.
unsigned char __cdecl PlayCharacter(int characterId, int* outCharacterId);
// Builds the engine's clean 0x108 evaluation context for a character: the context class vtable,
// the default singletons the engine's own fresh-context initialiser writes and the receiver set
// through the engine setter. Returns false when the scope engine or a default cell is missing.
bool BuildRouteContext(unsigned char* bytes, void* character, int seed) noexcept;
// A decision that carries a target scope: its section pair, the target filters and the five
// target slots. The plain entry above is the same build with section `decisions` and no slots.
unsigned char __cdecl TableRegisterDecisionScoped(const char* name, void* potentialBody,
                                                  void* potentialState, void* allowBody,
                                                  void* allowState, void* effectBody,
                                                  void* effectState,
                                                  const DecisionScopeSpec* spec);
unsigned char __cdecl TableSetEffectTooltip(const char* name, int optionIndex, int shape, const char* textKey);
unsigned char __cdecl TableSetDecisionConditionTooltip(const char* name, const char* textKey);
unsigned char __cdecl TableSetEffectStatements(const char* name, int optionIndex,
                                               const EffectStatementSpec* statements, int count);
void __cdecl TableLog(int level, const unsigned char* text, int length);
bool ReportScopeLinkKey(const char* key);
void* ScopeLinkContext();
bool ScopeLinkReadVtable(const void* context, void** vtable);
bool ScopeLinkCharacterAlive(void* character);
bool ScopeLinkSetScopeCharacter(void* context, void* character);
void ScopeLinkDestroyContext(void* context);
bool ScopeLinkCallSave(void* context, void* object, int kind, int nameIndex);
bool ScopeLinkCarryScope(unsigned char* storage, void* context, void* character);
bool ScopeLinkBuildEventChain(unsigned char* carry, void* context, void* from);
void ScopeLinkDropScopeCarry(void* storage);
bool BuildScopeLinkEngine();
int ScopeLinkCallTarget(const ScopeLinkTarget& target, void* scope, void** outObject, int* outKind, unsigned* reason);
int ScopeLinkCallTargetOnContext(const ScopeLinkTarget& target, void* live, void* scope, void** outObject, int* outKind, unsigned* reason);
int ResolveScopeLinkInContext(void* live, void* scope, const char* key, void** outObject, int* outKind) noexcept;
int ScopeLinkCallEventTarget(int nameIndex, void** outObject, int* outKind, bool* outFaulted);
int __cdecl TableScopeLink(void* scope, const char* key, void** outObject, int* outKind);
void* __cdecl TablePushCharacterScope(void* character, const char* modId);
void __cdecl TablePopCharacterScope(void* token);
int CharacterScopeDestroyCount();
int ResolveScopeValue(void* scope, int tokenId, const char* text, int declaredKind, void** outObject, int* outKind, unsigned* reportedFlags);
int ResolveScopeValueByName(void* scope, const char* word, int declaredKind, void** outObject, int* outKind, unsigned* reportedFlags);
void* __cdecl TableRoot(void*);
void* __cdecl TableFrom(void*);
void* __cdecl TablePrev(void*);
int __cdecl TableScopeProvince(void*);
void* __cdecl TableScopeFromfromTitle(void*);
unsigned char __cdecl TableCheck(void* character, const char* text);
void __cdecl TableDo(void* character, const char* text);
unsigned char __cdecl TableHasModifier(void* character, const char* name);
unsigned char __cdecl TableAddModifier(void* character, const char* name, int days, unsigned char hidden);
unsigned char __cdecl TableRemoveModifier(void* character, const char* name);
unsigned char __cdecl TableRemoveModifiers(void* character);
unsigned char __cdecl TableModifierDaysLeft(void* character, const char* name, int* outDays);
int __cdecl TableModifierReduceDays(void* character, const char* name, int days, int* outDays);
int __cdecl TableModifierExtendDays(void* character, const char* name, int days, int* outDays);
unsigned char __cdecl TableFlagDaysLeft(void* character, const char* name, int* outDays);
void __cdecl TableSetTimedFlag(void* character, const char* name, int days);
int __cdecl TableReduceFlagDays(void* character, const char* name, int days, int* outDays);
int __cdecl TableExtendFlagDays(void* character, const char* name, int days, int* outDays);
unsigned char __cdecl TableHasArtifact(void* character, const char* name);
unsigned char __cdecl TableAddArtifact(void* character, const char* name);
unsigned char __cdecl TableDestroyArtifact(void* character, const char* name);
int __cdecl TableArtifactSet(void* character, int index, int* outId, char* outName,
                             int nameCapacity, unsigned char* outActive,
                             unsigned char* outEquipped);
// Character.InvalidateModifiers (ABI 229): sets the record stale bit and the companion byte,
// then calls the engine dirty flush 0x1401B8100; game-thread only.
unsigned char __cdecl TableInvalidateModifiers(void* character);
const ModifierSlotRow* FindKindBlockField(const char* kind, const char* script);
bool AppendBlockValue(PendingContentDeclaration& declaration, const char* kind, const char* modId, const char* name, const ModifierSlotRow& row, const ck2net::content::DeclaredField& wire, std::uint32_t blockOffset = 0, bool hasBlockOffset = false);
int __cdecl TableDeclareContent(const char* kind, const char* modId, const char* name, int order, int hasOrder, const ck2net::content::DeclaredField* fields, int fieldCount);
void* ContentResolveId(std::uint32_t id);
void* ContentResolveRva(std::uint32_t rva);
void* ContentResolveRegistry(const ck2net::Ck2NetKindDesc& kind);
void* ContentFindName(const ck2net::Ck2NetKindDesc& kind, void* registry, const char* name);
bool ContentLawDeclarationAccepted(const char* modId, const char* name);
bool ContentDeclarationAccepted(const char* kind, const char* modId, const char* name);
void ApplyContent();
void AttachBuildingClauses();
unsigned char __cdecl TableRegisterBuilding(const char* kind, const char* modId, const char* name, int order, int hasOrder, const ck2net::content::DeclaredField* fields, int fieldCount, void* potentialBody, void* potentialState, void* triggerBody, void* triggerState);
unsigned char __cdecl TableRegisterMinorTitle(const char* kind, const char* modId, const char* name, int order, int hasOrder, const ck2net::content::DeclaredField* fields, int fieldCount, void* holdBody, void* holdState, void* grantBody, void* grantState, void* gainBody, void* gainState, void* loseBody, void* loseState);
void AttachMinorTitleClauses();
unsigned char __cdecl TableRegisterJobTitle(const char* kind, const char* modId, const char* name, int order, int hasOrder, const ck2net::content::DeclaredField* fields, int fieldCount, void* allowBody, void* allowState, void* dismissBody, void* dismissState, void* gainBody, void* gainState, void* loseBody, void* loseState, void* retireBody, void* retireState, void* deathBody, void* deathState);
void AttachJobTitleClauses();
unsigned char __cdecl TableSetDefinitionClause(const char* kind, const char* modId, const char* name, const char* field, int mode, void* body, void* state);
void ApplyPendingDefinitionClauses();
unsigned char __cdecl TableSetLawClause(const char* modId, const char* name, int slot, float factor, void* body, void* state, const EventTimeModifierSpec* specs, int count, int yesThreshold, int showMaybe);
void ApplyPendingLawClauses();
unsigned char __cdecl TableSetSuccessionVotingBlock(const char* modId, const char* name, int slot, int factor, int hasMaxAmount, int maxAmount, void* body, void* state, const EventTimeModifierSpec* specs, int count);
unsigned char __cdecl TableSetSuccessionVotingStances(const char* modId, const char* name, const SuccessionVotingStanceSpec* stances, int count);
void ApplyPendingSuccessionVotingBlocks();
void ApplyPendingSuccessionVotingStances();
unsigned char __cdecl TableSetContentWeightedBlock(const char* kind, const char* modId,
                                                   const char* name, const char* field, int factor,
                                                   void* body, void* state,
                                                   const EventTimeModifierSpec* specs, int count);
unsigned char __cdecl TableSetContentWeightedBlockFloat(const char* kind, const char* modId,
                                                        const char* name, const char* field,
                                                        float factor, void* body, void* state,
                                                        const EventTimeModifierSpec* specs,
                                                        int count);
void ApplyPendingContentWeightedBlocks();
bool ContentInstallPointerTrigger(unsigned char* object, const char* modId, const char* kind,
                                 const char* name, const char* field, std::size_t offset,
                                 void* body, void* state, bool replace);
void ContentClearScoreBlock(unsigned char* block);
bool ContentSetWeightedBlock(unsigned char* object, const char* modId, const char* kind,
                             const char* name, const char* field, std::size_t offset, int factor,
                             void* body, void* state, const EventTimeModifierSpec* specs, int count);
bool ContentSetWeightedBlockFloat(unsigned char* object, const char* modId, const char* kind,
                                  const char* name, const char* field, std::size_t offset,
                                  float factor, void* body, void* state,
                                  const EventTimeModifierSpec* specs, int count);
const ck2net::Ck2NetKindDesc* ContentKindDesc(const char* kind);
unsigned char __cdecl TableReadContentFields(const char* kindUtf8, const char* nameUtf8,
                                             void* outBuffer, int outCapacity,
                                             int* outWrittenBytes);
void ContentAfterInsertOffmapPower(const ck2net::Ck2NetKindDesc& kind, void* registry, void* object,
                                   bool existing);
void ContentAfterInsert(const ck2net::Ck2NetKindDesc& kind, void* registry, void* object,
                        bool existing);
bool ContentLinkParent(const ck2net::Ck2NetKindDesc& kind, void* registry, void* object, const char* parentName);
bool ContentLinkParentCulture(const ck2net::Ck2NetKindDesc& kind, void* registry, void* object, const char* parentName);
void ContentAfterInsertLawAndGroup(const ck2net::Ck2NetKindDesc& kind, void* registry, void* object);
void ContentAfterInsertTrait(const ck2net::Ck2NetKindDesc& kind, void* registry, void* object);
void ContentAfterInsertObjective(const ck2net::Ck2NetKindDesc& kind, void* registry, void* object);
void ContentDiscardContent(const ck2net::Ck2NetKindDesc& kind, const char* name);
void ContentClearExecutionMethodNames();
void ContentClearDeferredFields();
bool ContentInstallEmbeddedTrigger(unsigned char* container, const char* modId, const char* kind,
                                   const char* name, const char* field, void* body, void* state,
                                   bool replace);
bool InstallCouncilVotingTrigger(unsigned char* object, const char* modId, const char* name,
                                 const char* key, void* body, void* state, bool replace);
void ContentAfterInsertCbType(const ck2net::Ck2NetKindDesc& kind, void* registry, void* object);
void ContentAfterInsertCulture(const ck2net::Ck2NetKindDesc& kind, void* registry, void* object);
void ContentAfterInsertReligion(const ck2net::Ck2NetKindDesc& kind, void* registry, void* object, bool existing);
unsigned char __cdecl TableRegisterDefinedText(const char* kind, const char* modId, const char* name, const DefinedTextEntrySpec* entries, int entryCount, const char* fallbackKey, unsigned char random);
unsigned char __cdecl TableRegisterDefinedTextV2(const char* kind, const char* modId, const char* name, const DefinedTextEntrySpecV2* entries, int entryCount, const char* fallbackText, void* fallbackBody, void* fallbackState, unsigned char random);
void* __cdecl DefinedTextEvaluateDetour(void* provider, void* out, void* context);
bool BuildDefinedTextEngine();
void BuildDefinedTexts();
void DefinedTextClearCallbacks();
bool InstallContentWindow();
bool InstallWorldEpoch();
bool InstallModifierRecalcHook();
bool InstallModifierInvalidation();
void ContentAfterConfigure();
void FillTable(Table* table, int version);
bool BuildCharacterEngine();
void BuildModifierEngine();
void BuildBaseEngine();
std::size_t VectorCount(void* vector);
void VectorTruncate(void* vector, std::size_t keep);
void DestroyEventEntry(void* entry);
bool TakeEventRange(const char* name, bool shareExisting, std::int32_t* outBase, bool* shared);
void* MakeEventTriggerClause(const char* name, void* body, void* state);
bool ValidateEventRequest(const char* name, const char*& modId, const char* title, const char* desc, void* triggerBody, void* triggerState, int hideWindow, const EventOptionSpec* options, int optionCount, bool allowExistingName = false);
unsigned char RegisterEventBuild(const char* name, const char* modId, std::int32_t id, const char* title, const char* desc, void* triggerBody, void* triggerState, int hideWindow, const EventOptionSpec* options, int optionCount, const char* idLabel, bool place = true);
unsigned char __cdecl TableRegisterEvent(const char* name, const char* title, const char* desc, void* triggerBody, void* triggerState, int hideWindow, const EventOptionSpec* options, int optionCount);
unsigned char __cdecl TableRegisterEventAt(const char* name, const char* namespaceName, int ordinal, const char* title, const char* desc, void* triggerBody, void* triggerState, int hideWindow, const EventOptionSpec* options, int optionCount);
unsigned char __cdecl TableSetEventTimeModifiers(const char* name, const EventTimeModifierSpec* specs, int count);
bool SetScoreBlock(void* blockVoid, const char* name, const char* slotName, const char* modId, float factor, void* body, void* state, const EventTimeModifierSpec* specs, int count, bool factorIsFloat = true);
// Whether the entry was created by this plugin's SetScoreBlock (and is removed from that set).
// Parsed weighted blocks also push shared scripted_score_value entries into block+0x10; those are
// not owned by the block and must not be destroyed on replacement.
bool TakeOwnedScoreEntry(void* entry);
// Whether the base trigger clause was created by this plugin's SetScoreBlock (and is removed from
// that set). Parsed weighted blocks also push shared scripted_score_value top-level trigger
// children into block+0x38; those are not owned by the block and must not be destroyed.
bool TakeOwnedScoreBaseTrigger(void* clause);
unsigned char __cdecl TableSetDecisionExtra(const char* name, int slotKind, float factor, void* body, void* state, const EventTimeModifierSpec* specs, int count);
unsigned char __cdecl TableSetEventOptionScore(const char* name, int optionIndex, float factor, void* body, void* state, const EventTimeModifierSpec* specs, int count);
bool RebuildEventIndex();
unsigned char __cdecl TableFireEventDelayed(const char* name, void* character, int days, int random);
bool ModRootFromNetFolder(const char* netFolder, char* out, std::size_t capacity);
int ConfigureFolder(const char* netFolder, const char* modId);
std::size_t ConfigureList(const char* list, std::size_t bytes);
void OnGameTick();
int ManagedHostStatus();
void DeferRegistration(const ck2se::RegistrySignal& signal);
void __cdecl TableSetGameThreadExecutor(void* executor);
void __cdecl TableSetSaveEventObserver(void* observer);
int __cdecl TableQueueGameThreadWork(void* item);
void DrainGameThreadWork();
void InstallSaveGuard(const Ck2seInterface* ck2se);
void SaveEventObserver(const Ck2seSaveEvent* event);

}  // namespace ck2net_internal
