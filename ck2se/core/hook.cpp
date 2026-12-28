#include "hook_internal.h"

namespace ck2se {
namespace hook_detail {

void set_tail_data(std::uint8_t* stub, void* next) {
    std::uint8_t* data = stub + kLinkStubDataOffset;
    InterlockedExchange64(
        reinterpret_cast<volatile LONG64*>(data + kLinkDataNext),
        static_cast<LONG64>(reinterpret_cast<std::uintptr_t>(next)));
}

bool build_tail_stub(std::uint8_t* destination) {
    std::uint8_t body[kLinkStubSize];
    StubWriter w{body, 0, kLinkStubSize};

    auto put_rip_disp = [&w](std::uint32_t data_offset) {
        const std::uint32_t at = w.mark();
        w.put32(0);
        const std::int64_t disp =
            static_cast<std::int64_t>(data_offset) -
            static_cast<std::int64_t>(at + 4);
        w.patch32(at, static_cast<std::int32_t>(disp));
    };

    w.put(0x53);
    w.put(0x48); w.put(0x83); w.put(0xEC); w.put(0x70);
    w.put(0x48); w.put(0x89); w.put(0x4C); w.put(0x24); w.put(0x00);  // mov [rsp+00], rcx
    w.put(0x48); w.put(0x89); w.put(0x54); w.put(0x24); w.put(0x08);  // mov [rsp+08], rdx
    w.put(0x4C); w.put(0x89); w.put(0x44); w.put(0x24); w.put(0x10);  // mov [rsp+10], r8
    w.put(0x4C); w.put(0x89); w.put(0x4C); w.put(0x24); w.put(0x18);  // mov [rsp+18], r9
    w.put(0x48); w.put(0x89); w.put(0x44); w.put(0x24); w.put(0x68);  // mov [rsp+68], rax
    w.put(0x0F); w.put(0x11); w.put(0x44); w.put(0x24); w.put(0x20);  // movups [rsp+20], xmm0
    w.put(0x0F); w.put(0x11); w.put(0x4C); w.put(0x24); w.put(0x30);
    w.put(0x0F); w.put(0x11); w.put(0x54); w.put(0x24); w.put(0x40);
    w.put(0x0F); w.put(0x11); w.put(0x5C); w.put(0x24); w.put(0x50);
    w.put(0x48); w.put(0x83); w.put(0xEC); w.put(0x20);  // sub rsp,0x20
    w.put(0x49); w.put(0xBA);
    w.put64(reinterpret_cast<std::uint64_t>(&disarm_guard));
    w.put(0x41); w.put(0xFF); w.put(0xD2);
    w.put(0x48); w.put(0x83); w.put(0xC4); w.put(0x20);  // add rsp,0x20
    w.put(0x48); w.put(0x8B); w.put(0x4C); w.put(0x24); w.put(0x00);
    w.put(0x48); w.put(0x8B); w.put(0x54); w.put(0x24); w.put(0x08);
    w.put(0x4C); w.put(0x8B); w.put(0x44); w.put(0x24); w.put(0x10);
    w.put(0x4C); w.put(0x8B); w.put(0x4C); w.put(0x24); w.put(0x18);
    w.put(0x48); w.put(0x8B); w.put(0x44); w.put(0x24); w.put(0x68);
    w.put(0x0F); w.put(0x10); w.put(0x44); w.put(0x24); w.put(0x20);
    w.put(0x0F); w.put(0x10); w.put(0x4C); w.put(0x24); w.put(0x30);
    w.put(0x0F); w.put(0x10); w.put(0x54); w.put(0x24); w.put(0x40);
    w.put(0x0F); w.put(0x10); w.put(0x5C); w.put(0x24); w.put(0x50);
    w.put(0x48); w.put(0x83); w.put(0xC4); w.put(0x70);
    w.put(0x5B);
    w.put(0xFF); w.put(0x25);
    put_rip_disp(kLinkStubDataOffset + kLinkDataNext);

    if (w.size > kLinkStubDataOffset || w.size > kLinkStubSize) {
        return false;
    }
    return publish_body(destination, body, w.size);
}

TargetRecord* find_target(void* target) {
    for (std::uint32_t i = 0; i < kMaxTargets; ++i) {
        if (g_targets[i].active && g_targets[i].target == target) {
            return &g_targets[i];
        }
    }
    return nullptr;
}

TargetRecord* find_free_target() {
    for (std::uint32_t i = 0; i < kMaxTargets; ++i) {
        if (!g_targets[i].active) {
            return &g_targets[i];
        }
    }
    return nullptr;
}

std::uint32_t target_index(const TargetRecord* record) {
    return static_cast<std::uint32_t>(record - g_targets);
}

ListenerRecord* find_free_listener() {
    for (std::uint32_t i = 0; i < kMaxHooks; ++i) {
        if (!g_listeners[i].active) {
            return &g_listeners[i];
        }
    }
    return nullptr;
}

void reset_listener(ListenerRecord* listener) {
    std::memset(listener, 0, sizeof(*listener));
}

void reset_target(TargetRecord* record) {
    std::memset(record, 0, sizeof(*record));
}

void relink(TargetRecord* record, ListenerRecord* retired,
            void* retired_destination) {
    const std::uint32_t count = record->count;
    if (count == 0) {
        return;
    }

    if (retired != nullptr) {
        set_destination(retired->trampoline_stub, retired_destination);
    }

    const auto continuation_for = [&](std::uint32_t i) -> void* {
        if (i + 1 < count) {
            return static_cast<void*>(g_listeners[record->listeners[i + 1]].link_stub);
        }
        return static_cast<void*>(record->tail_stub);
    };
    for (std::uint32_t i = 0; i < count; ++i) {
        ListenerRecord* listener = &g_listeners[record->listeners[i]];
        set_link_data(listener->link_stub, listener->detour, continuation_for(i),
                      record->target, listener->token, listener->fault_context);
    }

    for (std::uint32_t i = 0; i < count; ++i) {
        ListenerRecord* listener = &g_listeners[record->listeners[i]];
        set_destination(listener->trampoline_stub, continuation_for(i));
    }

    install_vectored_handler_once();
    set_relay_head(record->relay,
                   static_cast<void*>(g_listeners[record->listeners[0]].link_stub));
}

HookResult build_trampoline(void* target, std::uint32_t* out_chunk,
                            std::uint32_t* out_slot, std::uint8_t** out_trampoline,
                            std::uint32_t* out_displaced) {
    Piece pieces[kMaxPieces];
    std::uint32_t piece_count = 0;
    std::uint32_t displaced = 0;
    while (displaced < kMinDisplace) {
        if (piece_count >= kMaxPieces || displaced >= kMaxDisplace) {
            return HookResult::RefusedTooLong;
        }
        DecodedInstruction decoded{};
        const DecodeStatus status = hook_internal::decode_instruction(
            static_cast<const std::uint8_t*>(target) + displaced,
            kMaxDisplace - displaced, &decoded);
        if (status != DecodeStatus::Ok || decoded.length == 0) {
            return HookResult::RefusedUnknownEncoding;
        }
        if (decoded.unrelocatable_rel8) {
            return HookResult::RefusedUnrelocatable;
        }
        if (decoded.no_fallthrough && displaced + decoded.length < kMinDisplace) {
            return HookResult::RefusedTooShort;
        }
        pieces[piece_count].offset = displaced;
        pieces[piece_count].decoded = decoded;
        ++piece_count;
        displaced += decoded.length;
    }
    if (displaced > kMaxDisplace) {
        return HookResult::RefusedTooLong;
    }

    std::uint32_t chunk = 0;
    std::uint32_t slot = 0;
    if (!pool_acquire(target, &chunk, &slot)) {
        return HookResult::RefusedPoolExhausted;
    }
    std::uint8_t* slot_base = chunk_slot_address(chunk, slot);
    std::uint8_t* trampoline = slot_base + kTrampolineOffset;


    const std::int64_t delta =
        static_cast<std::int64_t>(reinterpret_cast<std::uintptr_t>(trampoline)) -
        static_cast<std::int64_t>(reinterpret_cast<std::uintptr_t>(target));

    bool relocatable = true;
    HookResult relocation_failure = HookResult::RefusedOutOfRange;
    for (std::uint32_t i = 0; i < piece_count && relocatable; ++i) {
        const std::uint8_t* source =
            static_cast<const std::uint8_t*>(target) + pieces[i].offset;
        std::uint8_t* destination = trampoline + pieces[i].offset;
        std::memcpy(destination, source, pieces[i].decoded.length);

        if (pieces[i].decoded.rip_disp_offset != kNoOffset) {
            const std::int64_t old_disp =
                load_i32(source + pieces[i].decoded.rip_disp_offset);
            const std::int64_t new_disp = old_disp - delta;
            if (!fits_rel32(new_disp)) {
                relocatable = false;
                break;
            }
            store_i32(destination + pieces[i].decoded.rip_disp_offset,
                      static_cast<std::int32_t>(new_disp));
        }
        if (pieces[i].decoded.rel_size == 4) {
            const std::int64_t old_rel =
                load_i32(source + pieces[i].decoded.rel_offset);
            const std::int64_t new_rel = old_rel - delta;
            if (!fits_rel32(new_rel)) {
                relocatable = false;
                break;
            }
            store_i32(destination + pieces[i].decoded.rel_offset,
                      static_cast<std::int32_t>(new_rel));
        }
        if (pieces[i].decoded.rel_size == 1) {
            relocation_failure = HookResult::RefusedUnrelocatable;
            relocatable = false;
            break;
        }
    }
    if (!relocatable) {
        pool_release(chunk, slot);
        return relocation_failure;
    }

    const std::int64_t back =
        static_cast<std::int64_t>(
            reinterpret_cast<std::uintptr_t>(target) + displaced) -
        static_cast<std::int64_t>(
            reinterpret_cast<std::uintptr_t>(trampoline) + displaced + 5);
    if (!fits_rel32(back)) {
        pool_release(chunk, slot);
        return HookResult::RefusedOutOfRange;
    }
    trampoline[displaced] = 0xE9;
    store_i32(trampoline + displaced + 1, static_cast<std::int32_t>(back));
    FlushInstructionCache(GetCurrentProcess(), slot_base, kSlotSize);

    *out_chunk = chunk;
    *out_slot = slot;
    *out_trampoline = trampoline;
    *out_displaced = displaced;
    return HookResult::Ok;
}

HookResult patch_target(void* target, std::uint8_t* relay) {
    std::uint8_t patch[5];
    patch[0] = 0xE9;
    const std::int64_t forward =
        static_cast<std::int64_t>(reinterpret_cast<std::uintptr_t>(relay)) -
        static_cast<std::int64_t>(reinterpret_cast<std::uintptr_t>(target) + 5);
    if (!fits_rel32(forward)) {
        return HookResult::RefusedOutOfRange;
    }
    store_i32(patch + 1, static_cast<std::int32_t>(forward));

    ThreadFreeze freeze;
    if (!freeze.begin()) {
        return HookResult::RefusedThreadFreeze;
    }

    PageProtection protection{};
    if (!make_writable(target, sizeof(patch), &protection)) {
        return HookResult::RefusedProtection;
    }
    std::memcpy(target, patch, sizeof(patch));
    FlushInstructionCache(GetCurrentProcess(), target, sizeof(patch));
    restore_protection(&protection);

    return HookResult::Ok;
}

HookResult restore_target(void* target, const std::uint8_t* saved,
                          std::uint32_t saved_length) {
    ThreadFreeze freeze;
    if (!freeze.begin()) {
        return HookResult::RefusedThreadFreeze;
    }

    PageProtection protection{};
    if (!make_writable(target, saved_length, &protection)) {
        return HookResult::RefusedProtection;
    }
    std::memcpy(target, saved, saved_length);
    FlushInstructionCache(GetCurrentProcess(), target, saved_length);
    restore_protection(&protection);

    return HookResult::Ok;
}

void release_listener_stubs(ListenerRecord* listener) {
    stub_free(listener->trampoline_stub, kStubKindTrampoline);
    stub_free(listener->link_stub, kStubKindLink);
    listener->trampoline_stub = nullptr;
    listener->link_stub = nullptr;
}

HookResult install_locked(void* target, void* detour, std::uint64_t id,
                          void* fault_context, HookHandle* out_handle) {
    if (target == nullptr || detour == nullptr || out_handle == nullptr) {
        return HookResult::RefusedInvalidArgument;
    }
    if (target == detour) {
        return HookResult::RefusedInvalidArgument;
    }

    TargetRecord* record = find_target(target);
    const bool create_target = (record == nullptr);

    if (record != nullptr) {
        if (record->count >= kMaxListenersPerTarget) {
            return HookResult::RefusedNoFreeSlot;
        }
        for (std::uint32_t i = 0; i < record->count; ++i) {
            if (g_listeners[record->listeners[i]].detour == detour) {
                return HookResult::RefusedAlreadyHooked;
            }
        }
    }

    ListenerRecord* listener = find_free_listener();
    if (listener == nullptr) {
        return HookResult::RefusedNoFreeSlot;
    }

    if (create_target) {
        record = find_free_target();
        if (record == nullptr) {
            return HookResult::RefusedNoFreeSlot;
        }
    }

    std::uint32_t chunk = 0;
    std::uint32_t slot = 0;
    std::uint8_t* trampoline = nullptr;
    std::uint32_t displaced = 0;
    if (create_target) {
        const HookResult built = build_trampoline(target, &chunk, &slot,
                                                  &trampoline, &displaced);
        if (built != HookResult::Ok) {
            return built;
        }
    }

    const bool needs_tail = create_target || record->tail_stub == nullptr;
    std::uint8_t* trampoline_stub = stub_alloc(kStubKindTrampoline, target);
    std::uint8_t* link_stub = stub_alloc(kStubKindLink, target);
    std::uint8_t* tail_stub = needs_tail ? stub_alloc(kStubKindTail, target)
                                         : nullptr;
    if (trampoline_stub == nullptr || link_stub == nullptr ||
        (needs_tail && tail_stub == nullptr) || !build_link_stub(link_stub) ||
        (needs_tail && !build_tail_stub(tail_stub))) {
        stub_free(trampoline_stub, kStubKindTrampoline);
        stub_free(link_stub, kStubKindLink);
        stub_free(tail_stub, kStubKindTail);
        if (create_target) {
            pool_release(chunk, slot);
        }
        return HookResult::RefusedNoFreeSlot;
    }
    volatile LONG* write_gate = nullptr;
    if (create_target) {
        std::uint8_t* relay = chunk_slot_address(chunk, slot) + kRelayOffset;
        write_gate = relay_gate_ptr(relay);
        gate_begin_write(write_gate);
        reset_target(record);
        record->target = target;
        record->relay = relay;
        record->trampoline = trampoline;
        record->chunk = chunk;
        record->slot = slot;
        record->saved_length = static_cast<std::uint8_t>(displaced);
        std::memcpy(record->saved, target, displaced);
        set_relay_target(relay, target);
        if (!build_relay_stub(relay)) {
            stub_free(trampoline_stub, kStubKindTrampoline);
            stub_free(link_stub, kStubKindLink);
            stub_free(tail_stub, kStubKindTail);
            reset_target(record);
            pool_release(chunk, slot);
            gate_end_write(write_gate);
            return HookResult::RefusedNoFreeSlot;
        }
        record->active = true;
    } else {
        write_gate = relay_gate_ptr(record->relay);
        gate_begin_write(write_gate);
    }

    write_destination_stub(trampoline_stub, record->trampoline);

    reset_listener(listener);
    listener->detour = detour;
    listener->trampoline_stub = trampoline_stub;
    listener->link_stub = link_stub;
    listener->id = id;
    listener->token = g_next_token++;
    if (g_next_token == 0) {
        g_next_token = 1;
    }
    listener->fault_context = fault_context;
    listener->target = target_index(record);
    listener->active = true;

    const std::uint32_t position = record->count;
    record->listeners[position] = static_cast<std::uint32_t>(listener - g_listeners);
    record->count = position + 1;
    ++g_active_hooks;

    if (needs_tail) {
        record->tail_stub = tail_stub;
        set_tail_data(record->tail_stub, record->trampoline);
    }

    relink(record, nullptr, nullptr);

    if (create_target) {
        const HookResult patched = patch_target(target, record->relay);
        if (patched != HookResult::Ok) {
            --record->count;
            --g_active_hooks;
            // A stale relay reader must land on the disabled stub, not a freed link stub.
            set_relay_head(record->relay,
                           static_cast<void*>(record->relay + kRelayDisabledOffset));
            release_listener_stubs(listener);
            reset_listener(listener);
            stub_free(record->tail_stub, kStubKindTail);
            reset_target(record);
            pool_release(chunk, slot);
            gate_end_write(write_gate);
            return patched;
        }
    }

    gate_end_write(write_gate);
    out_handle->target = target;
    out_handle->detour = detour;
    out_handle->trampoline = trampoline_stub;
    out_handle->id = id;
    out_handle->token = listener->token;
    out_handle->reserved = 0;
    return HookResult::Ok;
}

HookResult uninstall_locked(const HookHandle* handle) {
    if (handle == nullptr || handle->target == nullptr ||
        handle->trampoline == nullptr) {
        return HookResult::RefusedInvalidArgument;
    }

    TargetRecord* record = find_target(handle->target);
    if (record == nullptr) {
        return HookResult::NotHooked;
    }

    std::uint32_t position = kMaxListenersPerTarget;
    ListenerRecord* listener = nullptr;
    for (std::uint32_t i = 0; i < record->count; ++i) {
        ListenerRecord* candidate = &g_listeners[record->listeners[i]];
        if (candidate->token == handle->token &&
            candidate->detour == handle->detour &&
            candidate->trampoline_stub == handle->trampoline) {
            listener = candidate;
            position = i;
            break;
        }
    }
    if (listener == nullptr) {
        return HookResult::NotHooked;
    }

    void* continuation =
        (position + 1 < record->count)
            ? static_cast<void*>(g_listeners[record->listeners[position + 1]].link_stub)
            : static_cast<void*>(record->tail_stub);

    volatile LONG* write_gate = relay_gate_ptr(record->relay);
    if (record->count == 1) {
        gate_begin_write(write_gate);
        const HookResult restored = restore_target(record->target, record->saved,
                                                   record->saved_length);
        if (restored != HookResult::Ok) {
            gate_end_write(write_gate);
            return restored;
        }
        set_relay_head(record->relay,
                       static_cast<void*>(record->relay + kRelayDisabledOffset));
        record->count = 0;
        --g_active_hooks;
        set_destination(listener->trampoline_stub, record->target);
        release_listener_stubs(listener);
        reset_listener(listener);
        pool_retire(record->chunk, record->slot);
        stub_free(record->tail_stub, kStubKindTail);
        reset_target(record);
        gate_end_write(write_gate);
        return HookResult::Ok;
    }

    gate_begin_write(write_gate);
    for (std::uint32_t i = position; i + 1 < record->count; ++i) {
        record->listeners[i] = record->listeners[i + 1];
    }
    --record->count;
    --g_active_hooks;

    relink(record, listener, continuation);

    release_listener_stubs(listener);
    reset_listener(listener);
    gate_end_write(write_gate);
    return HookResult::Ok;
}


}  // namespace hook_detail

using namespace hook_detail;

HookResult hook_set_address_resolver(HookAddressResolver resolver,
                                    void* context) noexcept {
    AcquireSRWLockExclusive(&g_lock);
    g_resolver = resolver;
    g_resolver_context = context;
    ReleaseSRWLockExclusive(&g_lock);
    return HookResult::Ok;
}

HookResult hook_set_fault_reporter(HookFaultReporter reporter,
                                  void* context) noexcept {
    AcquireSRWLockExclusive(&g_lock);
    g_fault_reporter = reporter;
    g_fault_context = context;
    ReleaseSRWLockExclusive(&g_lock);
    return HookResult::Ok;
}

HookResult hook_install(void* target, void* detour,
                        HookHandle* out_handle) noexcept {
    return hook_install_with_fault_context(target, detour, nullptr, out_handle);
}

HookResult hook_install_with_fault_context(void* target, void* detour,
                                           void* fault_context,
                                           HookHandle* out_handle) noexcept {
    AcquireSRWLockExclusive(&g_lock);
    const HookResult result = install_locked(target, detour, 0, fault_context, out_handle);
    ReleaseSRWLockExclusive(&g_lock);
    return result;
}

HookResult hook_install_by_id(std::uint64_t id, void* detour,
                              HookHandle* out_handle) noexcept {
    return hook_install_by_id_with_fault_context(id, detour, nullptr, out_handle);
}

HookResult hook_install_by_id_with_fault_context(std::uint64_t id, void* detour,
                                                 void* fault_context,
                                                 HookHandle* out_handle) noexcept {
    if (id == 0) {
        return HookResult::RefusedInvalidArgument;
    }
    AcquireSRWLockExclusive(&g_lock);
    const HookAddressResolver resolver = g_resolver;
    void* context = g_resolver_context;
    ReleaseSRWLockExclusive(&g_lock);

    if (resolver == nullptr) {
        return HookResult::RefusedNoResolver;
    }
    const std::uintptr_t address = resolver(id, context);
    if (address == 0) {
        return HookResult::RefusedUnresolvedId;
    }
    HookResult result = hook_install_with_fault_context(reinterpret_cast<void*>(address), detour,
                                                        fault_context, out_handle);
    if (result == HookResult::Ok && out_handle != nullptr) {
        out_handle->id = id;
    }
    return result;
}

HookFaultSite hook_fault_site_of(const void* instruction, const void* target) noexcept {
    return locate_fault_site(instruction, target).site;
}

HookResult hook_uninstall(const HookHandle* handle) noexcept {
    AcquireSRWLockExclusive(&g_lock);
    const HookResult result = uninstall_locked(handle);
    ReleaseSRWLockExclusive(&g_lock);
    return result;
}

HookResult hook_query_stats(HookStats* out_stats) noexcept {
    if (out_stats == nullptr) {
        return HookResult::RefusedInvalidArgument;
    }
    AcquireSRWLockExclusive(&g_lock);
    out_stats->active_hooks = g_active_hooks;
    out_stats->trampolines_in_use = g_slots_in_use;
    out_stats->trampoline_bytes_in_use =
        static_cast<std::uint64_t>(g_slots_in_use) * kSlotSize;
    out_stats->pool_chunks = g_chunk_count;
    out_stats->max_active_hooks = kMaxHooks;
    ReleaseSRWLockExclusive(&g_lock);
    return HookResult::Ok;
}

const char* hook_result_text(HookResult result) noexcept {
    switch (result) {
        case HookResult::Ok:
            return "Ok";
        case HookResult::RefusedInvalidArgument:
            return "RefusedInvalidArgument";
        case HookResult::RefusedUnknownEncoding:
            return "RefusedUnknownEncoding";
        case HookResult::RefusedUnrelocatable:
            return "RefusedUnrelocatable";
        case HookResult::RefusedTooShort:
            return "RefusedTooShort";
        case HookResult::RefusedTooLong:
            return "RefusedTooLong";
        case HookResult::RefusedOutOfRange:
            return "RefusedOutOfRange";
        case HookResult::RefusedAlreadyHooked:
            return "RefusedAlreadyHooked";
        case HookResult::RefusedNoFreeSlot:
            return "RefusedNoFreeSlot";
        case HookResult::RefusedPoolExhausted:
            return "RefusedPoolExhausted";
        case HookResult::RefusedProtection:
            return "RefusedProtection";
        case HookResult::RefusedUnresolvedId:
            return "RefusedUnresolvedId";
        case HookResult::RefusedNoResolver:
            return "RefusedNoResolver";
        case HookResult::NotHooked:
            return "NotHooked";
        case HookResult::RefusedThreadFreeze:
            return "RefusedThreadFreeze";
    }
    return "UnknownHookResult";
}


}  // namespace ck2se
