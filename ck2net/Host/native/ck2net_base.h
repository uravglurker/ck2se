// The base-member descriptor: the row SHAPE; the ROWS live in the generated
// gen/ck2net_base_table.g.h, which includes this header.
//
// Entity and witness are compared before any walk, so mismatched manifests refuse instead of
// reading a moved row.

#ifndef CK2NET_BASE_H
#define CK2NET_BASE_H

#include <cstdint>
#include <type_traits>

namespace ck2net
{
    constexpr int kBaseMaxSteps = 8;

    constexpr int kBaseMaxRows = 16384;

    constexpr bool BaseRowsFit(int count) { return count > 0 && count <= kBaseMaxRows; }

    enum BaseOp : std::uint8_t
    {
        kBaseOpRaw = 0,    // a direct field read or store
        kBaseOpCall = 1,   // the CK2AL id in getCall / setCall
        kBaseOpRefuse = 2, // no write: one line from refuseReason, nothing stored
        kBaseOpEffect = 3,
    };

    enum BaseEffectKind : std::uint8_t
    {
        kBaseEffectNone = 0,
        kBaseEffectDelta = 1,
        kBaseEffectBool = 2,
    };

    enum BaseRefuseReason : std::uint8_t
    {
        kBaseRefuseNone = 0,
        kBaseRefuseWriteNone = 1, // no body writes the field
        kBaseRefuseNoMutator = 2, // a guarded write exists, no engine mutator is proved
        kBaseRefuseIdentity = 3,  // the object's id, ordinal or slot index
        kBaseRefuseDerived = 4,   // the engine computes it, or the finaliser owns it
    };

    enum BaseValueType : std::uint8_t
    {
        kBaseTypeI8 = 0,
        kBaseTypeU8 = 1,
        kBaseTypeI16 = 2,
        kBaseTypeU16 = 3,
        kBaseTypeI32 = 4,
        kBaseTypeU32 = 5,
        kBaseTypeI64 = 6,
        kBaseTypeU64 = 7,
        kBaseTypeF32 = 8,
        kBaseTypePtr = 9,
    };

    enum BaseSetSig : std::uint8_t
    {
        kBaseSetVoid = 0, // void(void*): the object only
        kBaseSetI32 = 1,  // void(void*, int)
        kBaseSetI64 = 2,  // void(void*, long long)
        kBaseSetPtr = 3,  // void(void*, void*)
    };

    enum BaseStepKind : std::uint8_t
    {
        kBaseStepAdd = 0,   // pointer += operand
        kBaseStepDeref = 1, // pointer = *(void**)pointer; a null here is the empty answer
        kBaseStepCall = 2,  // pointer = fn(pointer), fn resolved from the CK2AL id in call,
        kBaseStepLoad = 3,  // read the terminal type in operand at the pointer
        kBaseStepMask = 4,  // value &= operand (the &0xNN step of the grammar)
        kBaseStepDateYear = 5, // after a load: value := the packed date's year, the engine's own
                               // unpack ((v - 43800000) / 24 / 365.0, both constants from the
                               // bodies; FUN_1400b27c0 and the trigger at 0x140B6A670#L17)
    };

    struct BaseStep
    {
        std::uint8_t kind;     // BaseStepKind
        std::uint32_t operand; // add: byte offset; load: BaseValueType; mask: the mask
        std::uint32_t call;    // the CK2AL id when kind is kBaseStepCall
    };

    struct BaseRow
    {
        const char* name;
        std::uint32_t entity;      // the Base's generated entity id
        std::uint32_t member;      // the flat generated index; the row's own position
        std::uint32_t getWitness;  // CK2AL id of the body proving the getter
        std::uint32_t setWitness;  // CK2AL id of the body proving the setter
        std::uint32_t getCall;     // CK2AL id when getOp is kBaseOpCall
        std::uint32_t setCall;     // CK2AL id when setOp is kBaseOpCall
        std::uint8_t getOp;        // BaseOp
        std::uint8_t setOp;        // BaseOp
        std::uint8_t refuseReason; // BaseRefuseReason, named only by a refuse setter
        std::uint8_t setSig;       // BaseSetSig of a set=call mutator
        std::uint8_t type;         // BaseValueType of the terminal load and the store
        std::uint8_t stepCount;    // 0 only for a get=call row with a refusing setter
        std::uint8_t reserved[2];
        BaseStep steps[kBaseMaxSteps];
        const char* script;
        std::uint8_t effectKind; // BaseEffectKind
        std::uint8_t reserved2[7];
    };

    static_assert(std::is_standard_layout<BaseStep>::value, "BaseStep is standard-layout");
    static_assert(std::is_trivially_copyable<BaseStep>::value, "BaseStep is trivially copyable");
    static_assert(std::is_standard_layout<BaseRow>::value, "BaseRow is standard-layout");
    static_assert(std::is_trivially_copyable<BaseRow>::value, "BaseRow is trivially copyable");

    using BaseResolveFn = bool (*)(std::uint32_t id, void* user, std::uintptr_t* outAddress);

    using BaseLogFn = void (*)(int level, const char* text, void* user);

    using BaseEffectFn = int (*)(void* user, void* object, const char* script, int effectKind,
                                 std::int64_t amount);

    struct BaseCallbacks
    {
        BaseResolveFn resolve;
        BaseLogFn log;
        void* user;
        BaseEffectFn effect;
    };

    int BaseBind(const BaseRow* rows, int count, const BaseCallbacks& callbacks);

    int BaseRowCount();
    int BaseWiredCount();
    const BaseRow* BaseRowAt(int index);
    bool BaseRowIsWired(int index);

// The two ABI entries (docs/ABI.md 23 and 24): 1 written, 0 empty handle, -1 refused, -2
// fault. An effect row's value is the delta the caller computed.
    int __cdecl BaseRead(void* object, int entity, int member, int witness,
                         std::int64_t* outValue);
    int __cdecl BaseWrite(void* object, int entity, int member, int witness,
                          std::int64_t value);
}

#endif
