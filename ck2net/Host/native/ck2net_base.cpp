// The base-member descriptor interpreter. A row reaches the engine only after every CK2AL id
// it needs resolved at bind; every dereference, load, store and engine call sits in __try.

#include "ck2net_base.h"

#include <windows.h>

#include <cstdarg>
#include <cstdio>
#include <cstring>

namespace
{
    constexpr int kBaseMaxRows = ck2net::kBaseMaxRows;

    struct RowBinding
    {
        std::uintptr_t getCall;  // resolved getCall, when getOp is kBaseOpCall
        std::uintptr_t setCall;  // resolved setCall, when setOp is kBaseOpCall
        std::uintptr_t stepCall[ck2net::kBaseMaxSteps]; // per-step call addresses
        std::uint8_t wired;      // every id the row needs resolved
        std::uint8_t said;       // the structural refusal was already written once
        std::uint8_t refuseSaid; // the set=refuse line was already written once
    };

    RowBinding g_bindings[kBaseMaxRows];
    const ck2net::BaseRow* g_rows = nullptr;
    int g_rowCount = 0;
    int g_wiredCount = 0;
    ck2net::BaseCallbacks g_callbacks{};

    void LogLine(int level, const char* format, ...)
    {
        if (g_callbacks.log == nullptr)
            return;
        char text[256];
        va_list arguments;
        va_start(arguments, format);
        std::vsnprintf(text, sizeof(text), format, arguments);
        va_end(arguments);
        g_callbacks.log(level, text, g_callbacks.user);
    }

    const char* RefuseName(std::uint8_t reason)
    {
        switch (reason)
        {
            case ck2net::kBaseRefuseWriteNone: return "write-none";
            case ck2net::kBaseRefuseNoMutator: return "no-mutator";
            case ck2net::kBaseRefuseIdentity: return "identity";
            case ck2net::kBaseRefuseDerived: return "derived";
            default: return "no reason recorded";
        }
    }

    bool ResolveId(std::uint32_t id, std::uintptr_t* outAddress)
    {
        *outAddress = 0;
        if (id == 0 || g_callbacks.resolve == nullptr)
            return false;
        return g_callbacks.resolve(id, g_callbacks.user, outAddress) && *outAddress != 0;
    }

    std::int64_t LoadValue(const unsigned char* address, std::uint8_t type)
    {
        switch (type)
        {
            case ck2net::kBaseTypeI8:
                return *reinterpret_cast<const std::int8_t*>(address);
            case ck2net::kBaseTypeU8:
                return *reinterpret_cast<const std::uint8_t*>(address);
            case ck2net::kBaseTypeI16:
                return *reinterpret_cast<const std::int16_t*>(address);
            case ck2net::kBaseTypeU16:
                return *reinterpret_cast<const std::uint16_t*>(address);
            case ck2net::kBaseTypeI32:
                return *reinterpret_cast<const std::int32_t*>(address);
            case ck2net::kBaseTypeU32:
                return *reinterpret_cast<const std::uint32_t*>(address);
            case ck2net::kBaseTypeI64:
                return *reinterpret_cast<const std::int64_t*>(address);
            case ck2net::kBaseTypeU64:
                return static_cast<std::int64_t>(*reinterpret_cast<const std::uint64_t*>(address));
            case ck2net::kBaseTypeF32:
                return static_cast<std::int64_t>(*reinterpret_cast<const std::uint32_t*>(address));
            case ck2net::kBaseTypePtr:
                return static_cast<std::int64_t>(
                    reinterpret_cast<std::uintptr_t>(*reinterpret_cast<void* const*>(address)));
            default:
                return 0;
        }
    }

    void StoreValue(unsigned char* address, std::uint8_t type, std::int64_t value)
    {
        switch (type)
        {
            case ck2net::kBaseTypeI8:
            case ck2net::kBaseTypeU8:
                *reinterpret_cast<std::uint8_t*>(address) = static_cast<std::uint8_t>(value);
                break;
            case ck2net::kBaseTypeI16:
            case ck2net::kBaseTypeU16:
                *reinterpret_cast<std::uint16_t*>(address) = static_cast<std::uint16_t>(value);
                break;
            case ck2net::kBaseTypeI32:
            case ck2net::kBaseTypeU32:
            case ck2net::kBaseTypeF32:
                *reinterpret_cast<std::uint32_t*>(address) = static_cast<std::uint32_t>(value);
                break;
            case ck2net::kBaseTypeI64:
            case ck2net::kBaseTypeU64:
                *reinterpret_cast<std::int64_t*>(address) = value;
                break;
            case ck2net::kBaseTypePtr:
                *reinterpret_cast<void**>(address) = reinterpret_cast<void*>(
                    static_cast<std::uintptr_t>(value));
                break;
            default:
                break;
        }
    }

    std::int64_t YearOfPackedDate(std::int64_t packed)
    {
        const std::int64_t days = (packed - 43800000) / 24;
        return static_cast<std::int64_t>(static_cast<std::int32_t>(static_cast<double>(days) / 365.0));
    }

    int Walk(const ck2net::BaseRow& row, const RowBinding& binding, void* object,
             unsigned char** base, unsigned char** field, std::int64_t* value)
    {
        auto* pointer = static_cast<unsigned char*>(object);
        *base = pointer;
        *field = pointer;
        *value = 0;
        int status = 1;
        __try
        {
            for (int index = 0; index < row.stepCount; ++index)
            {
                const ck2net::BaseStep& step = row.steps[index];
                switch (step.kind)
                {
                    case ck2net::kBaseStepAdd:
                        pointer += step.operand;
                        break;
                    case ck2net::kBaseStepDeref:
                        pointer = *reinterpret_cast<unsigned char**>(pointer);
                        if (pointer == nullptr)
                            status = 0;
                        break;
                    case ck2net::kBaseStepCall:
                    {
                        auto call = reinterpret_cast<unsigned char*(__cdecl*)(void*)>(
                            binding.stepCall[index]);
                        pointer = call(pointer);
                        if (pointer == nullptr)
                            status = 0;
                        break;
                    }
                    case ck2net::kBaseStepLoad:
                        *value = LoadValue(pointer, static_cast<std::uint8_t>(step.operand));
                        *field = pointer;
                        break;
                    case ck2net::kBaseStepMask:
                        *value &= static_cast<std::int64_t>(step.operand);
                        break;
                    case ck2net::kBaseStepDateYear:
                        *value = YearOfPackedDate(*value);
                        break;
                    default:
                        status = -2;
                        break;
                }
                if (status != 1)
                    break;
            }
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            status = -2;
        }
        return status;
    }

    const char* ShapeError(const ck2net::BaseRow& row)
    {
        if (row.getOp > ck2net::kBaseOpEffect || row.setOp > ck2net::kBaseOpEffect)
            return "an op is not a known kind";
        if (row.setOp == ck2net::kBaseOpCall && row.setSig > ck2net::kBaseSetPtr)
            return "the setter's signature kind is unknown";
        if (row.stepCount > ck2net::kBaseMaxSteps)
            return "the path is longer than the step array";
        for (int index = 0; index < row.stepCount; ++index)
        {
            if (row.steps[index].kind > ck2net::kBaseStepDateYear)
                return "a path step is not a known kind";
        }
        if (row.getOp != ck2net::kBaseOpRaw && row.setOp != ck2net::kBaseOpRaw)
            return nullptr; // a whole-getter or whole-setter call needs no path
        if (row.stepCount == 0)
            return "a raw row has no path";
        const int last = row.stepCount - 1;
        if (row.steps[last].kind == ck2net::kBaseStepLoad)
            return nullptr;
        if (last > 0 && row.steps[last].kind == ck2net::kBaseStepMask &&
            row.steps[last - 1].kind == ck2net::kBaseStepLoad)
            return nullptr;
        if (last > 0 && row.steps[last].kind == ck2net::kBaseStepDateYear &&
            row.steps[last - 1].kind == ck2net::kBaseStepLoad)
            return nullptr;
        return "the path does not end in a terminal load, so there is no field";
    }

    void RefuseOnce(const ck2net::BaseRow& row, std::uint8_t& said, const char* reason)
    {
        if (said != 0)
            return;
        said = 1;
        LogLine(2, "base member '%s' refused: %s - answering -1", row.name, reason);
    }
}

namespace ck2net
{
    int BaseBind(const BaseRow* rows, int count, const BaseCallbacks& callbacks)
    {
        g_rows = nullptr;
        g_rowCount = 0;
        g_wiredCount = 0;
        g_callbacks = callbacks;
        std::memset(g_bindings, 0, sizeof(g_bindings));

        if (rows == nullptr || count <= 0)
        {
            LogLine(2, "base members: BaseBind received no rows - a wiring failure, not a "
                       "by-design absence: every Base member answers -1");
            return 0;
        }
        if (count > kBaseMaxRows)
        {
            LogLine(2, "base members: the table has %d rows, the storage cap is %d - no row is "
                       "wired", count, kBaseMaxRows);
            return 0;
        }

        for (int index = 0; index < count; ++index)
        {
            const BaseRow& row = rows[index];
            RowBinding& binding = g_bindings[index];
            const char* shape = ShapeError(row);
            if (shape != nullptr)
            {
                LogLine(2, "base member '%s': %s - reads and writes answer -1", row.name, shape);
                binding.said = 1;
                continue;
            }
            std::uint32_t missing = 0;
            const char* reason = nullptr;
            bool ready = true;
            std::uintptr_t address = 0;

            if (row.getOp == kBaseOpRefuse)
            {
                ready = false;
                reason = "the getter is marked refuse";
            }
            else if (!ResolveId(row.getWitness, &address))
            {
                ready = false;
                missing = row.getWitness;
                reason = "the getter's witness did not resolve";
            }
            else if (row.getOp == kBaseOpCall)
            {
                if (!ResolveId(row.getCall, &binding.getCall))
                {
                    ready = false;
                    missing = row.getCall;
                    reason = "the getter's call id did not resolve";
                }
            }
            else if (row.getOp != kBaseOpRaw)
            {
                ready = false;
                reason = "the getter has no known op";
            }

            if (ready)
            {
                if (row.setOp == kBaseOpRefuse)
                {
                }
                else if (row.setOp == kBaseOpEffect)
                {
                    if (row.script == nullptr || row.script[0] == '\0')
                    {
                        ready = false;
                        reason = "the effect setter has no script key";
                    }
                    else if (row.effectKind != kBaseEffectDelta && row.effectKind != kBaseEffectBool)
                    {
                        ready = false;
                        reason = "the effect setter has no value form";
                    }
                }
                else if (row.setWitness == 0 || !ResolveId(row.setWitness, &address))
                {
                    ready = false;
                    missing = row.setWitness;
                    reason = "the setter's witness did not resolve";
                }
                else if (row.setOp == kBaseOpCall)
                {
                    if (!ResolveId(row.setCall, &binding.setCall))
                    {
                        ready = false;
                        missing = row.setCall;
                        reason = "the setter's call id did not resolve";
                    }
                }
                else if (row.setOp != kBaseOpRaw)
                {
                    ready = false;
                    reason = "the setter has no known op";
                }
            }

            if (ready)
            {
                for (int step = 0; step < row.stepCount && ready; ++step)
                {
                    if (row.steps[step].kind != kBaseStepCall)
                        continue;
                    if (!ResolveId(row.steps[step].call, &binding.stepCall[step]))
                    {
                        ready = false;
                        missing = row.steps[step].call;
                        reason = "a path call id did not resolve";
                    }
                }
            }

            if (!ready)
            {
                if (missing != 0)
                    LogLine(2, "base member '%s': id %u did not resolve - reads and writes "
                               "answer -1", row.name, missing);
                else
                    LogLine(2, "base member '%s': %s - reads and writes answer -1", row.name,
                            reason != nullptr ? reason : "the row is not wired");
                binding.said = 1; // the one line is written here, not on the first call
                continue;
            }

            binding.wired = 1;
            ++g_wiredCount;
        }

        g_rows = rows;
        g_rowCount = count;
        return g_wiredCount;
    }

    int BaseRowCount() { return g_rowCount; }

    int BaseWiredCount() { return g_wiredCount; }

    const BaseRow* BaseRowAt(int index)
    {
        if (index < 0 || index >= g_rowCount)
            return nullptr;
        return &g_rows[index];
    }

    bool BaseRowIsWired(int index)
    {
        if (index < 0 || index >= g_rowCount)
            return false;
        return g_bindings[index].wired != 0;
    }

    int __cdecl BaseRead(void* object, int entity, int member, int witness,
                         std::int64_t* outValue)
    {
        if (outValue != nullptr)
            *outValue = 0;
        if (member < 0 || member >= g_rowCount)
            return -1;

        const BaseRow& row = g_rows[member];
        RowBinding& binding = g_bindings[member];
        if (row.entity != static_cast<std::uint32_t>(entity))
        {
            RefuseOnce(row, binding.said, "the entity does not match the row");
            return -1;
        }
        if (row.getWitness != static_cast<std::uint32_t>(witness))
        {
            RefuseOnce(row, binding.said, "the witness does not match the row");
            return -1;
        }
        if (binding.wired == 0)
            return -1; // refused at bind, one line already written
        if (row.getOp == kBaseOpRefuse)
        {
            RefuseOnce(row, binding.said, "the getter is marked refuse");
            return -1;
        }
        if (object == nullptr)
            return 0;

        std::int64_t value = 0;
        int status = 1;
        if (row.getOp == kBaseOpCall)
        {
            auto call = reinterpret_cast<std::int64_t(__cdecl*)(void*)>(binding.getCall);
            __try
            {
                value = call(object);
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                status = -2;
            }
        }
        else
        {
            unsigned char* base = nullptr;
            unsigned char* field = nullptr;
            status = Walk(row, binding, object, &base, &field, &value);
        }

        if (status != 1)
            return status;
        if (outValue != nullptr)
            *outValue = value;
        return 1;
    }

    int __cdecl BaseWrite(void* object, int entity, int member, int witness,
                          std::int64_t value)
    {
        if (member < 0 || member >= g_rowCount)
            return -1;

        const BaseRow& row = g_rows[member];
        RowBinding& binding = g_bindings[member];
        if (row.entity != static_cast<std::uint32_t>(entity))
        {
            RefuseOnce(row, binding.said, "the entity does not match the row");
            return -1;
        }
        if (row.setWitness != static_cast<std::uint32_t>(witness))
        {
            RefuseOnce(row, binding.said, "the witness does not match the row");
            return -1;
        }
        if (binding.wired == 0)
            return -1;
        if (row.setOp == kBaseOpRefuse)
        {
            if (binding.refuseSaid == 0)
            {
                binding.refuseSaid = 1;
                LogLine(2, "base member '%s' set refused: %s - nothing written", row.name,
                        RefuseName(row.refuseReason));
            }
            return -1;
        }
        if (object == nullptr)
            return 0;

        if (row.setOp == kBaseOpEffect)
        {
            if (g_callbacks.effect == nullptr)
            {
                if (binding.refuseSaid == 0)
                {
                    binding.refuseSaid = 1;
                    LogLine(2, "base member '%s' set refused: no effect executor - nothing "
                               "written", row.name);
                }
                return -1;
            }
            int answer = 0;
            __try
            {
                answer = g_callbacks.effect(g_callbacks.user, object, row.script,
                                            static_cast<int>(row.effectKind), value);
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                return -2;
            }
            return answer == 1 ? 1 : -1;
        }

        if (row.setOp == kBaseOpCall)
        {
            __try
            {
                switch (row.setSig)
                {
                    case kBaseSetVoid:
                        reinterpret_cast<void(__cdecl*)(void*)>(binding.setCall)(object);
                        break;
                    case kBaseSetI32:
                        reinterpret_cast<void(__cdecl*)(void*, std::int32_t)>(binding.setCall)(
                            object, static_cast<std::int32_t>(value));
                        break;
                    case kBaseSetI64:
                        reinterpret_cast<void(__cdecl*)(void*, std::int64_t)>(binding.setCall)(
                            object, value);
                        break;
                    case kBaseSetPtr:
                        reinterpret_cast<void(__cdecl*)(void*, void*)>(binding.setCall)(
                            object, reinterpret_cast<void*>(static_cast<std::uintptr_t>(value)));
                        break;
                    default:
                        return -1; // refused at bind; unreachable for a wired row
                }
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                return -2;
            }
            return 1;
        }

        unsigned char* base = nullptr;
        unsigned char* field = nullptr;
        std::int64_t ignored = 0;
        const int status = Walk(row, binding, object, &base, &field, &ignored);
        if (status != 1)
            return status;

        __try
        {
            StoreValue(field, row.type, value);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return -2;
        }
        return 1;
    }
}
