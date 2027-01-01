// The character recalculation hook (0x1401B9300, CK2AL 4515). It calls its trampoline first so
// the original's reset of the record's total block and its own sum are done, then asks the
// registered modifier providers for the character's contributions through the modifier source
// module, which pushes one source block per (character, name).
//
// A hook calls the trampoline, never the hooked target; when the trampoline, the recalc entry
// or the base modifier block class does not resolve, the hook logs once and refuses.

#include "ck2net_internal.h"

namespace ck2net_internal {

namespace {

using RecalcFn = void(__cdecl*)(void*);
using OperatorNewFn = void*(__cdecl*)(std::size_t);
using BlockCtorFn = void(__cdecl*)(void*, void*);
using StringAssignFn = void*(__cdecl*)(void*, const void*, std::size_t);
using StringDestroyFn = void(__cdecl*)(void*);
using PushBackFn = void(__cdecl*)(void*, void**);
using BlockReleaseFn = void(__cdecl*)(void*);

constexpr std::size_t kModifierBlockSize = 0x398;
constexpr std::size_t kModifierBlockReleaseSlot = 0x58;  // the release the vector clear calls
constexpr std::size_t kWorldRecalcDisabledOffset = 0x349; // 0x1401B9300#L88

OperatorNewFn g_modifierBlockAllocate = nullptr;
BlockCtorFn g_modifierBlockConstruct = nullptr;
StringAssignFn g_modifierBlockStringAssign = nullptr;
StringDestroyFn g_modifierBlockStringDestroy = nullptr;
PushBackFn g_modifierBlockPush = nullptr;
void* g_worldPointerCell = nullptr;
RecalcFn g_recalcOriginal = nullptr;
ck2se::HookHandle g_recalcHook{};
bool g_recalcWired = false;

bool ReadPointerValue(const void* address, void*& out) noexcept {
    out = nullptr;
    if (address == nullptr) return false;
    __try {
        std::memcpy(&out, address, sizeof(out));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}

bool ReadByteValue(const void* address, unsigned char& out) noexcept {
    out = 0;
    if (address == nullptr) return false;
    __try {
        std::memcpy(&out, address, sizeof(out));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}

// The original returns before resetting the total when the world's recalculation stop flag is
// set (0x1401B9300#L88-L90); adding provider blocks then would double count the standing total.
bool RecalcStoppedByWorld() noexcept {
    void* world = nullptr;
    if (!ReadPointerValue(g_worldPointerCell, world) || world == nullptr) return false;
    unsigned char stopped = 0;
    if (!ReadByteValue(static_cast<const unsigned char*>(world) + kWorldRecalcDisabledOffset,
                       stopped))
        return false;
    return stopped != 0;
}

void* ModifierBlockAllocateBlock() {
    if (g_modifierBlockAllocate == nullptr) return nullptr;
    return g_modifierBlockAllocate(kModifierBlockSize);
}

// The block ctor takes the engine's std::string layout: build the name in one raw 0x20-byte
// engine string, construct, then destroy the temporary (the ctor copied it into the block).
void ModifierBlockConstructBlock(void* block, const char* name) {
    if (block == nullptr || g_modifierBlockConstruct == nullptr ||
        g_modifierBlockStringAssign == nullptr)
        return;
    const char* value = name != nullptr ? name : "";
    alignas(16) unsigned char text[0x20] = {};
    *reinterpret_cast<std::size_t*>(text + 0x18) = 15;
    g_modifierBlockStringAssign(text, value, std::strlen(value));
    g_modifierBlockConstruct(block, text);
    if (g_modifierBlockStringDestroy != nullptr)
        g_modifierBlockStringDestroy(text);
}

// The engine's own release for a block that was not pushed (vtable +0x58, the call the total
// block's vector clear makes).
void ModifierBlockReleaseBlock(void* block) {
    if (block == nullptr) return;
    void* table = nullptr;
    if (!ReadPointerValue(block, table) || table == nullptr) return;
    void* slot = nullptr;
    if (!ReadPointerValue(static_cast<const unsigned char*>(table) + kModifierBlockReleaseSlot,
                          slot) ||
        slot == nullptr)
        return;
    auto release = reinterpret_cast<BlockReleaseFn>(slot);
    release(block);
}

void ModifierBlockPushSource(void* blockVector, void* block) {
    if (g_modifierBlockPush == nullptr || blockVector == nullptr || block == nullptr) return;
    void* value = block;
    g_modifierBlockPush(blockVector, &value);
}

void ModifierSourceLog(int level, const char* text) {
    Log(level, "%s", text != nullptr ? text : "");
}

void __cdecl RecalcDetour(void* character) {
    RecalcFn original = g_recalcOriginal;
    if (original != nullptr) original(character);
    if (!g_recalcWired || character == nullptr) return;
    if (RecalcStoppedByWorld()) return;
    Ck2NetModifierSource_Contribute(character);
}

}  // namespace

bool InstallModifierRecalcHook() {
    g_recalcWired = false;
    std::uintptr_t finalise = 0;
    std::uintptr_t blockCtor = 0;
    std::uintptr_t operatorNew = 0;
    std::uintptr_t stringAssign = 0;
    std::uintptr_t stringDestroy = 0;
    std::uintptr_t pushBack = 0;
    std::uintptr_t worldCell = 0;
    const bool haveFinalise =
        ResolveId(kIdCharacterFinalise, "the character recalculation", finalise);
    const bool haveBlockCtor =
        ResolveId(kIdModifierBlockCtor, "the modifier block ctor", blockCtor);
    const bool haveOperatorNew = ResolveId(kIdContentOperatorNew,
                                           "the modifier block allocation (operator_new)",
                                           operatorNew);
    const bool haveStringAssign =
        ResolveId(kIdContentStringAssign, "std::string::assign", stringAssign);
    const bool haveStringDestroy =
        ResolveId(kIdContentStringDestroy, "std::string destructor", stringDestroy);
    const bool havePushBack =
        ResolveId(kIdPushBack, "the pointer vector push_back", pushBack);
    const bool haveWorldCell =
        ResolveId(kIdWorldPointerCell, "the world pointer cell", worldCell);
    if (!haveFinalise || !haveBlockCtor || !haveOperatorNew || !haveStringAssign ||
        !haveStringDestroy || !havePushBack || !haveWorldCell) {
        Log(2, "the character recalculation hook is refused: the recalculation, the modifier "
               "block class or one of its helpers did not resolve - registered modifier "
               "providers are never called");
        return false;
    }

    g_modifierBlockAllocate = reinterpret_cast<OperatorNewFn>(operatorNew);
    g_modifierBlockConstruct = reinterpret_cast<BlockCtorFn>(blockCtor);
    g_modifierBlockStringAssign = reinterpret_cast<StringAssignFn>(stringAssign);
    g_modifierBlockStringDestroy = reinterpret_cast<StringDestroyFn>(stringDestroy);
    g_modifierBlockPush = reinterpret_cast<PushBackFn>(pushBack);
    g_worldPointerCell = reinterpret_cast<void*>(worldCell);

    Ck2NetModifierSourceEngine sourceEngine = {};
    sourceEngine.version = CK2NET_MODIFIER_SOURCE_API_VERSION;
    sourceEngine.allocateBlock = &ModifierBlockAllocateBlock;
    sourceEngine.constructBlock = &ModifierBlockConstructBlock;
    sourceEngine.releaseBlock = &ModifierBlockReleaseBlock;
    sourceEngine.pushSource = &ModifierBlockPushSource;
    sourceEngine.log = &ModifierSourceLog;
    if (Ck2NetModifierSource_Initialize(&sourceEngine) != CK2NET_MODIFIER_SOURCE_BOUND) {
        Log(2, "the character recalculation hook is refused: the modifier source engine did not "
               "bind - registered modifier providers are never called");
        return false;
    }

    if (g_trampoline == nullptr || g_trampoline->InstallByID == nullptr ||
        !g_trampoline->InstallByID(g_handle, kIdCharacterFinalise,
                                   reinterpret_cast<void*>(&RecalcDetour), &g_recalcHook)) {
        Log(2, "the character recalculation hook at id %llu (0x1401b9300) could not be "
               "installed - registered modifier providers are never called",
            static_cast<unsigned long long>(kIdCharacterFinalise));
        return false;
    }
    g_recalcOriginal = ck2se::hook_original<RecalcFn>(g_recalcHook);
    if (g_recalcOriginal == nullptr) {
        if (g_trampoline->Uninstall != nullptr)
            g_trampoline->Uninstall(g_handle, &g_recalcHook);
        g_recalcHook = ck2se::HookHandle{};
        Log(2, "the character recalculation hook installed without a trampoline - refused; "
               "registered modifier providers are never called");
        return false;
    }
    g_recalcWired = true;
    Log(0, "detour installed: character recalculation 0x%llx (id %llu), trampoline %p",
        static_cast<unsigned long long>(finalise),
        static_cast<unsigned long long>(kIdCharacterFinalise),
        reinterpret_cast<void*>(g_recalcOriginal));
    return true;
}

}  // namespace ck2net_internal
