#include "c_character.h"
#include "c_clause.h"
#include "c_compound_trigger.h"
#include "c_excommunicate_effect.h"
#include "c_generic_no_arg_effect.h"
#include "c_trigger.h"
#include "ck2se_abi.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <type_traits>

namespace {

static_assert(sizeof(ck2se::StringView) == 16);
static_assert(offsetof(ck2se::StringView, data) == 0x00);
static_assert(offsetof(ck2se::StringView, size) == 0x08);
static_assert(sizeof(ck2se::Span<void*>) == 16);
static_assert(offsetof(ck2se::Span<void*>, data) == 0x00);
static_assert(offsetof(ck2se::Span<void*>, size) == 0x08);
static_assert(sizeof(ck2se::ByteSpan) == 16);

static_assert(sizeof(ck2se::EngineString) == 0x20);
static_assert(offsetof(ck2se::EngineString, storage) == 0x00);
static_assert(offsetof(ck2se::EngineString, size) == 0x10);
static_assert(offsetof(ck2se::EngineString, capacity) == 0x18);

static_assert(sizeof(ck2se::ClauseVector) == 0x18);
static_assert(offsetof(ck2se::ClauseVector, begin) == 0x00);
static_assert(offsetof(ck2se::ClauseVector, end) == 0x08);
static_assert(offsetof(ck2se::ClauseVector, capacity) == 0x10);

static_assert(std::is_standard_layout_v<ck2se::StringView>);
static_assert(std::is_trivially_copyable_v<ck2se::StringView>);
static_assert(std::is_standard_layout_v<ck2se::Span<void*>>);
static_assert(std::is_trivially_copyable_v<ck2se::Span<void*>>);
static_assert(std::is_standard_layout_v<ck2se::ByteSpan>);
static_assert(std::is_trivially_copyable_v<ck2se::ByteSpan>);
static_assert(std::is_standard_layout_v<ck2se::EngineString>);
static_assert(std::is_trivially_copyable_v<ck2se::EngineString>);
static_assert(std::is_standard_layout_v<ck2se::ClauseVector>);
static_assert(std::is_trivially_copyable_v<ck2se::ClauseVector>);

static_assert(sizeof(ck2se::CTrigger) == 0x60);
static_assert(offsetof(ck2se::CTrigger, vtable) == 0x00);
static_assert(offsetof(ck2se::CTrigger, token_id) == 0x08);
static_assert(offsetof(ck2se::CTrigger, unknown_0x0c) == 0x0c);
static_assert(offsetof(ck2se::CTrigger, children) == 0x10);
static_assert(offsetof(ck2se::CTrigger, key_id) == 0x28);
static_assert(offsetof(ck2se::CTrigger, flag_0x2c) == 0x2c);
static_assert(offsetof(ck2se::CTrigger, unknown_0x2d) == 0x2d);
static_assert(offsetof(ck2se::CTrigger, key_name) == 0x30);
static_assert(offsetof(ck2se::CTrigger, field_0x50) == 0x50);
static_assert(offsetof(ck2se::CTrigger, unknown_0x54) == 0x54);
static_assert(offsetof(ck2se::CTrigger, field_0x58) == 0x58);
static_assert(std::is_standard_layout_v<ck2se::CTrigger>);
static_assert(std::is_trivially_copyable_v<ck2se::CTrigger>);

static_assert(sizeof(ck2se::CClause) == 0x60);
static_assert(std::is_base_of_v<ck2se::CTrigger, ck2se::CClause>);
static_assert(std::is_standard_layout_v<ck2se::CClause>);

static_assert(sizeof(ck2se::CTriggerIf) == 0xD0);
static_assert(offsetof(ck2se::CTriggerIf, trigger) == 0x00);
static_assert(offsetof(ck2se::CTriggerIf, clause) == 0x60);
static_assert(offsetof(ck2se::CTriggerIf, else_chain) == 0xC0);
static_assert(offsetof(ck2se::CTriggerIf, flag_0xC8) == 0xC8);
static_assert(offsetof(ck2se::CTriggerIf, unknown_0xC9) == 0xC9);
static_assert(std::is_standard_layout_v<ck2se::CTriggerIf>);
static_assert(std::is_trivially_copyable_v<ck2se::CTriggerIf>);

static_assert(sizeof(ck2se::CCompoundTrigger) == 0x60);
static_assert(std::is_base_of_v<ck2se::CClause, ck2se::CCompoundTrigger>);
static_assert(std::is_standard_layout_v<ck2se::CCompoundTrigger>);

static_assert(sizeof(ck2se::CGenericNoArgEffect) == 0x60);
static_assert(offsetof(ck2se::CGenericNoArgEffect, vtable) == 0x00);
static_assert(offsetof(ck2se::CGenericNoArgEffect, token_id) == 0x08);
static_assert(offsetof(ck2se::CGenericNoArgEffect, unknown_0x0c) == 0x0c);
static_assert(offsetof(ck2se::CGenericNoArgEffect, children) == 0x10);
static_assert(offsetof(ck2se::CGenericNoArgEffect, key_id) == 0x28);
static_assert(offsetof(ck2se::CGenericNoArgEffect, unknown_0x2c) == 0x2c);
static_assert(offsetof(ck2se::CGenericNoArgEffect, location_file) == 0x30);
static_assert(offsetof(ck2se::CGenericNoArgEffect, line) == 0x50);
static_assert(offsetof(ck2se::CGenericNoArgEffect, unknown_0x54) == 0x54);
static_assert(offsetof(ck2se::CGenericNoArgEffect, registry_index) == 0x58);
static_assert(std::is_same_v<ck2se::CEffect, ck2se::CGenericNoArgEffect>);
static_assert(std::is_standard_layout_v<ck2se::CGenericNoArgEffect>);
static_assert(std::is_trivially_copyable_v<ck2se::CGenericNoArgEffect>);

static_assert(sizeof(ck2se::CExcommunicateEffect) == 0x60);
static_assert(std::is_base_of_v<ck2se::CGenericNoArgEffect, ck2se::CExcommunicateEffect>);
static_assert(std::is_standard_layout_v<ck2se::CExcommunicateEffect>);

static_assert(sizeof(ck2se::CCharacter) == 0x1970);
static_assert(ck2se::kCharacterKnownEnd == 0x196d);
static_assert(ck2se::kCharacterDirectFieldCount == 33);

static_assert(offsetof(ck2se::CCharacter, vtable) == 0x000);
static_assert(offsetof(ck2se::CCharacter, opaque_0x08) == 0x008);
static_assert(offsetof(ck2se::CCharacter, vector_begin_0x10) == 0x010);
static_assert(offsetof(ck2se::CCharacter, vector_end_0x18) == 0x018);
static_assert(offsetof(ck2se::CCharacter, unknown_0x20) == 0x020);
static_assert(offsetof(ck2se::CCharacter, record_ptr_0x28) == 0x028);
static_assert(offsetof(ck2se::CCharacter, unknown_0x30) == 0x030);
static_assert(offsetof(ck2se::CCharacter, vector_begin_0x38) == 0x038);
static_assert(offsetof(ck2se::CCharacter, vector_end_0x40) == 0x040);
static_assert(offsetof(ck2se::CCharacter, unknown_0x48) == 0x048);
static_assert(offsetof(ck2se::CCharacter, vector_begin_0x50) == 0x050);
static_assert(offsetof(ck2se::CCharacter, vector_end_0x58) == 0x058);
static_assert(offsetof(ck2se::CCharacter, unknown_0x60) == 0x060);
static_assert(offsetof(ck2se::CCharacter, unknown_0x68) == 0x068);
static_assert(offsetof(ck2se::CCharacter, vector_begin_0x70) == 0x070);
static_assert(offsetof(ck2se::CCharacter, vector_end_0x78) == 0x078);
static_assert(offsetof(ck2se::CCharacter, unknown_0x80) == 0x080);
static_assert(offsetof(ck2se::CCharacter, sub_object_ptr_0x88) == 0x088);
static_assert(offsetof(ck2se::CCharacter, unknown_0x90) == 0x090);
static_assert(offsetof(ck2se::CCharacter, flags_byte_0xa2) == 0x0a2);
static_assert(offsetof(ck2se::CCharacter, unknown_0xa3) == 0x0a3);
static_assert(offsetof(ck2se::CCharacter, wrapper_ptr_0xb0) == 0x0b0);
static_assert(offsetof(ck2se::CCharacter, int_range_begin_0xb8) == 0x0b8);
static_assert(offsetof(ck2se::CCharacter, int_range_end_0xbc) == 0x0bc);
static_assert(offsetof(ck2se::CCharacter, vector_begin_0xc0) == 0x0c0);
static_assert(offsetof(ck2se::CCharacter, who_reference_0xc8) == 0x0c8);
static_assert(offsetof(ck2se::CCharacter, unknown_0xd0) == 0x0d0);
static_assert(offsetof(ck2se::CCharacter, vector_begin_0xe8) == 0x0e8);
static_assert(offsetof(ck2se::CCharacter, map_location_ptr_0xf0) == 0x0f0);
static_assert(offsetof(ck2se::CCharacter, unknown_0xf8) == 0x0f8);
static_assert(offsetof(ck2se::CCharacter, optional_ptr_0x108) == 0x108);
static_assert(offsetof(ck2se::CCharacter, unknown_0x110) == 0x110);
static_assert(offsetof(ck2se::CCharacter, record_ptr_0x118) == 0x118);
static_assert(offsetof(ck2se::CCharacter, unknown_0x120) == 0x120);
static_assert(offsetof(ck2se::CCharacter, optional_ptr_0x128) == 0x128);
static_assert(offsetof(ck2se::CCharacter, record_ptr_0x130) == 0x130);
static_assert(offsetof(ck2se::CCharacter, unknown_0x138) == 0x138);
static_assert(offsetof(ck2se::CCharacter, sub_object_ptr_0x168) == 0x168);
static_assert(offsetof(ck2se::CCharacter, unknown_0x170) == 0x170);
static_assert(offsetof(ck2se::CCharacter, list_next_0x1a8) == 0x1a8);
static_assert(offsetof(ck2se::CCharacter, vector_begin_0x1b0) == 0x1b0);
static_assert(offsetof(ck2se::CCharacter, vector_end_0x1b8) == 0x1b8);
static_assert(offsetof(ck2se::CCharacter, refcount_0x1c0) == 0x1c0);
static_assert(offsetof(ck2se::CCharacter, unknown_0x1c4) == 0x1c4);
static_assert(offsetof(ck2se::CCharacter, vector_begin_0x1c8) == 0x1c8);
static_assert(offsetof(ck2se::CCharacter, vector_end_0x1d0) == 0x1d0);
static_assert(offsetof(ck2se::CCharacter, unknown_0x1d8) == 0x1d8);
static_assert(offsetof(ck2se::CCharacter, validity_flags_0x1e9) == 0x1e9);
static_assert(offsetof(ck2se::CCharacter, unknown_0x1ea) == 0x1ea);
static_assert(offsetof(ck2se::CCharacter, table_index_0x3e4) == 0x3e4);
static_assert(offsetof(ck2se::CCharacter, unknown_0x3e6) == 0x3e6);
static_assert(offsetof(ck2se::CCharacter, unknown_0x498) == 0x498);
static_assert(offsetof(ck2se::CCharacter, unknown_0x4a0) == 0x4a0);
static_assert(offsetof(ck2se::CCharacter, vector_end_0xcf0) == 0xcf0);
static_assert(offsetof(ck2se::CCharacter, unknown_0xcf8) == 0xcf8);
static_assert(offsetof(ck2se::CCharacter, unknown_0x196c) == 0x196c);
static_assert(std::is_standard_layout_v<ck2se::CCharacter>);
static_assert(std::is_trivially_copyable_v<ck2se::CCharacter>);

static_assert(sizeof(ck2se::CCharacterVTable) == 0xE0);
static_assert(offsetof(ck2se::CCharacterVTable, slot_06) == 0x30);
static_assert(offsetof(ck2se::CCharacterVTable, slot_08) == 0x40);
static_assert(offsetof(ck2se::CCharacterVTable, slot_13) == 0x68);
static_assert(offsetof(ck2se::CCharacterVTable, slot_26) == 0xd0);
static_assert(offsetof(ck2se::CCharacterVTable, slot_27) == 0xd8);

static_assert(ck2se::kSecondaryScopeCharacterSlotOffset_0x48 == 0x48);
static_assert(ck2se::kScopeRecordPtrOffset_0x498 == 0x498);
static_assert(ck2se::kTargetVectorBeginOffset_0x1e0 == 0x1e0);
static_assert(ck2se::kTargetVectorEndOffset_0x1e8 == 0x1e8);
static_assert(ck2se::kRecordFlagsOffset_0xd6c == 0xd6c);
static_assert(ck2se::kRecordFlagsOffset_0xd6d == 0xd6d);
static_assert(ck2se::kElementKindOffset_0x3f0 == 0x3f0);
static_assert(ck2se::kSubObjectFlagsOffset_0x196c == 0x196c);
static_assert(ck2se::kElementFlagsOffset_0x9d2 == 0x9d2);
static_assert(ck2se::kConflictingKindCodeOffset_0x2c == 0x2c);
static_assert(ck2se::kU16OverlayOffset_0xe8 == 0xe8);

struct LayoutRange {
    std::size_t offset;
    std::size_t size;
};

constexpr LayoutRange kCharacterRanges[] = {
    {offsetof(ck2se::CCharacter, vtable), sizeof(ck2se::CCharacter::vtable)},
    {offsetof(ck2se::CCharacter, opaque_0x08), sizeof(ck2se::CCharacter::opaque_0x08)},
    {offsetof(ck2se::CCharacter, vector_begin_0x10), sizeof(ck2se::CCharacter::vector_begin_0x10)},
    {offsetof(ck2se::CCharacter, vector_end_0x18), sizeof(ck2se::CCharacter::vector_end_0x18)},
    {offsetof(ck2se::CCharacter, unknown_0x20), sizeof(ck2se::CCharacter::unknown_0x20)},
    {offsetof(ck2se::CCharacter, record_ptr_0x28), sizeof(ck2se::CCharacter::record_ptr_0x28)},
    {offsetof(ck2se::CCharacter, unknown_0x30), sizeof(ck2se::CCharacter::unknown_0x30)},
    {offsetof(ck2se::CCharacter, vector_begin_0x38), sizeof(ck2se::CCharacter::vector_begin_0x38)},
    {offsetof(ck2se::CCharacter, vector_end_0x40), sizeof(ck2se::CCharacter::vector_end_0x40)},
    {offsetof(ck2se::CCharacter, unknown_0x48), sizeof(ck2se::CCharacter::unknown_0x48)},
    {offsetof(ck2se::CCharacter, vector_begin_0x50), sizeof(ck2se::CCharacter::vector_begin_0x50)},
    {offsetof(ck2se::CCharacter, vector_end_0x58), sizeof(ck2se::CCharacter::vector_end_0x58)},
    {offsetof(ck2se::CCharacter, unknown_0x60), sizeof(ck2se::CCharacter::unknown_0x60)},
    {offsetof(ck2se::CCharacter, unknown_0x68), sizeof(ck2se::CCharacter::unknown_0x68)},
    {offsetof(ck2se::CCharacter, vector_begin_0x70), sizeof(ck2se::CCharacter::vector_begin_0x70)},
    {offsetof(ck2se::CCharacter, vector_end_0x78), sizeof(ck2se::CCharacter::vector_end_0x78)},
    {offsetof(ck2se::CCharacter, unknown_0x80), sizeof(ck2se::CCharacter::unknown_0x80)},
    {offsetof(ck2se::CCharacter, sub_object_ptr_0x88), sizeof(ck2se::CCharacter::sub_object_ptr_0x88)},
    {offsetof(ck2se::CCharacter, unknown_0x90), sizeof(ck2se::CCharacter::unknown_0x90)},
    {offsetof(ck2se::CCharacter, flags_byte_0xa2), sizeof(ck2se::CCharacter::flags_byte_0xa2)},
    {offsetof(ck2se::CCharacter, unknown_0xa3), sizeof(ck2se::CCharacter::unknown_0xa3)},
    {offsetof(ck2se::CCharacter, wrapper_ptr_0xb0), sizeof(ck2se::CCharacter::wrapper_ptr_0xb0)},
    {offsetof(ck2se::CCharacter, int_range_begin_0xb8), sizeof(ck2se::CCharacter::int_range_begin_0xb8)},
    {offsetof(ck2se::CCharacter, int_range_end_0xbc), sizeof(ck2se::CCharacter::int_range_end_0xbc)},
    {offsetof(ck2se::CCharacter, vector_begin_0xc0), sizeof(ck2se::CCharacter::vector_begin_0xc0)},
    {offsetof(ck2se::CCharacter, who_reference_0xc8), sizeof(ck2se::CCharacter::who_reference_0xc8)},
    {offsetof(ck2se::CCharacter, unknown_0xd0), sizeof(ck2se::CCharacter::unknown_0xd0)},
    {offsetof(ck2se::CCharacter, vector_begin_0xe8), sizeof(ck2se::CCharacter::vector_begin_0xe8)},
    {offsetof(ck2se::CCharacter, map_location_ptr_0xf0), sizeof(ck2se::CCharacter::map_location_ptr_0xf0)},
    {offsetof(ck2se::CCharacter, unknown_0xf8), sizeof(ck2se::CCharacter::unknown_0xf8)},
    {offsetof(ck2se::CCharacter, optional_ptr_0x108), sizeof(ck2se::CCharacter::optional_ptr_0x108)},
    {offsetof(ck2se::CCharacter, unknown_0x110), sizeof(ck2se::CCharacter::unknown_0x110)},
    {offsetof(ck2se::CCharacter, record_ptr_0x118), sizeof(ck2se::CCharacter::record_ptr_0x118)},
    {offsetof(ck2se::CCharacter, unknown_0x120), sizeof(ck2se::CCharacter::unknown_0x120)},
    {offsetof(ck2se::CCharacter, optional_ptr_0x128), sizeof(ck2se::CCharacter::optional_ptr_0x128)},
    {offsetof(ck2se::CCharacter, record_ptr_0x130), sizeof(ck2se::CCharacter::record_ptr_0x130)},
    {offsetof(ck2se::CCharacter, unknown_0x138), sizeof(ck2se::CCharacter::unknown_0x138)},
    {offsetof(ck2se::CCharacter, sub_object_ptr_0x168), sizeof(ck2se::CCharacter::sub_object_ptr_0x168)},
    {offsetof(ck2se::CCharacter, unknown_0x170), sizeof(ck2se::CCharacter::unknown_0x170)},
    {offsetof(ck2se::CCharacter, list_next_0x1a8), sizeof(ck2se::CCharacter::list_next_0x1a8)},
    {offsetof(ck2se::CCharacter, vector_begin_0x1b0), sizeof(ck2se::CCharacter::vector_begin_0x1b0)},
    {offsetof(ck2se::CCharacter, vector_end_0x1b8), sizeof(ck2se::CCharacter::vector_end_0x1b8)},
    {offsetof(ck2se::CCharacter, refcount_0x1c0), sizeof(ck2se::CCharacter::refcount_0x1c0)},
    {offsetof(ck2se::CCharacter, unknown_0x1c4), sizeof(ck2se::CCharacter::unknown_0x1c4)},
    {offsetof(ck2se::CCharacter, vector_begin_0x1c8), sizeof(ck2se::CCharacter::vector_begin_0x1c8)},
    {offsetof(ck2se::CCharacter, vector_end_0x1d0), sizeof(ck2se::CCharacter::vector_end_0x1d0)},
    {offsetof(ck2se::CCharacter, unknown_0x1d8), sizeof(ck2se::CCharacter::unknown_0x1d8)},
    {offsetof(ck2se::CCharacter, validity_flags_0x1e9), sizeof(ck2se::CCharacter::validity_flags_0x1e9)},
    {offsetof(ck2se::CCharacter, unknown_0x1ea), sizeof(ck2se::CCharacter::unknown_0x1ea)},
    {offsetof(ck2se::CCharacter, table_index_0x3e4), sizeof(ck2se::CCharacter::table_index_0x3e4)},
    {offsetof(ck2se::CCharacter, unknown_0x3e6), sizeof(ck2se::CCharacter::unknown_0x3e6)},
    {offsetof(ck2se::CCharacter, unknown_0x498), sizeof(ck2se::CCharacter::unknown_0x498)},
    {offsetof(ck2se::CCharacter, unknown_0x4a0), sizeof(ck2se::CCharacter::unknown_0x4a0)},
    {offsetof(ck2se::CCharacter, vector_end_0xcf0), sizeof(ck2se::CCharacter::vector_end_0xcf0)},
    {offsetof(ck2se::CCharacter, unknown_0xcf8), sizeof(ck2se::CCharacter::unknown_0xcf8)},
    {offsetof(ck2se::CCharacter, unknown_0x196c), sizeof(ck2se::CCharacter::unknown_0x196c)},
};

constexpr bool character_layout_is_tiled() noexcept {
    std::size_t cursor = 0;
    for (const LayoutRange& range : kCharacterRanges) {
        if (range.offset != cursor || range.size == 0) {
            return false;
        }
        cursor += range.size;
    }
    return cursor == sizeof(ck2se::CCharacter);
}

static_assert(character_layout_is_tiled(), "CCharacter must tile 0x00..0x1970 with no gap or overlap");

bool engine_string_accessors_work() {
    static_assert(sizeof(std::string) == 32, "MSVC x64 std::string must be 32 bytes");
    const std::string short_text = "clause";
    ck2se::EngineString short_mirror{};
    std::memcpy(&short_mirror, &short_text, sizeof(short_mirror));
    const ck2se::StringView short_view = ck2se::engine_string_view(short_mirror);
    if (short_view.size != short_text.size() ||
        std::memcmp(short_view.data, short_text.data(), short_text.size()) != 0) {
        return false;
    }

    const std::string long_text = "a string long enough to leave the small-buffer optimisation";
    ck2se::EngineString long_mirror{};
    std::memcpy(&long_mirror, &long_text, sizeof(long_mirror));
    const ck2se::StringView long_view = ck2se::engine_string_view(long_mirror);
    if (long_view.size != long_text.size() ||
        std::memcmp(long_view.data, long_text.data(), long_text.size()) != 0) {
        return false;
    }

    ck2se::EngineString sso{};
    sso.storage[0] = 'a';
    sso.storage[1] = 'b';
    sso.storage[2] = 'c';
    sso.size = 3;
    sso.capacity = 15;
    const ck2se::StringView sso_view = ck2se::engine_string_view(sso);
    if (sso_view.size != 3 || sso_view.data != sso.storage || sso_view.data[2] != 'c') {
        return false;
    }

    char heap_text[] = "heap";
    ck2se::EngineString heap{};
    char* heap_ptr = heap_text;
    std::memcpy(heap.storage, &heap_ptr, sizeof(heap_ptr));
    heap.size = 4;
    heap.capacity = 32;
    const ck2se::StringView heap_view = ck2se::engine_string_view(heap);
    if (heap_view.size != 4 || heap_view.data != heap_text || heap_view.data[0] != 'h') {
        return false;
    }

    ck2se::ClauseVector empty_vector{};
    if (ck2se::clause_vector_count(empty_vector) != 0) {
        return false;
    }
    return true;
}

}  // namespace

int main() {
    return engine_string_accessors_work() ? 0 : 1;
}
