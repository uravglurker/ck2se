#pragma once

#include "ck2se_abi.h"

namespace ck2se {

struct CCharacterVTable {
    std::uintptr_t slot_00;
    std::uintptr_t slot_01;
    std::uintptr_t slot_02;
    std::uintptr_t slot_03;
    std::uintptr_t slot_04;
    std::uintptr_t slot_05;
    std::uintptr_t slot_06;  // vtable +0x30: method slot observed on characters
    std::uintptr_t slot_07;
    std::uintptr_t slot_08;  // vtable +0x40: method slot observed on characters
    std::uintptr_t slot_09;
    std::uintptr_t slot_10;
    std::uintptr_t slot_11;
    std::uintptr_t slot_12;
    std::uintptr_t slot_13;  // vtable +0x68: method slot observed on characters
    std::uintptr_t slot_14;
    std::uintptr_t slot_15;
    std::uintptr_t slot_16;
    std::uintptr_t slot_17;
    std::uintptr_t slot_18;
    std::uintptr_t slot_19;
    std::uintptr_t slot_20;
    std::uintptr_t slot_21;
    std::uintptr_t slot_22;
    std::uintptr_t slot_23;
    std::uintptr_t slot_24;
    std::uintptr_t slot_25;
    std::uintptr_t slot_26;  // vtable +0xd0: method slot observed on characters
    std::uintptr_t slot_27;  // vtable +0xd8: method slot observed on characters
};

struct CCharacter {
    const CCharacterVTable* vtable;     // +0x00
    std::uint64_t opaque_0x08;          // +0x08  documented 8-byte read; role unknown (292 bodies)
    void* vector_begin_0x10;            // +0x10  begin of the +0x18 vector
    void* vector_end_0x18;              // +0x18  end; (end-begin) >> 3
    std::uint8_t unknown_0x20[8];       // +0x20  UNKNOWN: no character field
    void* record_ptr_0x28;              // +0x28  null-checked pointer; its +0xb0 and +0xd6c/+0xd6d are read
    std::uint8_t unknown_0x30[8];       // +0x30  UNKNOWN data; the vtable slot at +0x30 is a method
    void* vector_begin_0x38;            // +0x38  begin of the +0x40 vector; 8-byte elements
    void* vector_end_0x40;              // +0x40  end; (end-begin) >> 3. Also a method slot in the vtable
    std::uint8_t unknown_0x48[8];       // +0x48  UNKNOWN on the character: the catalogue row reads *(scope+0xb0)+0x48
    void* vector_begin_0x50;            // +0x50  begin of the +0x58 vector
    void* vector_end_0x58;              // +0x58  end; (end-begin) >> 3
    std::uint8_t unknown_0x60[8];       // +0x60  UNKNOWN: no character field
    std::uint8_t unknown_0x68[8];       // +0x68  UNKNOWN data; the vtable slot at +0x68 is a method
    void* vector_begin_0x70;            // +0x70  begin of the +0x78 vector
    void* vector_end_0x78;              // +0x78  end; (end-begin) >> 3
    std::uint8_t unknown_0x80[8];       // +0x80  UNKNOWN: no character field
    void* sub_object_ptr_0x88;          // +0x88  pointer to an object with a flags byte at +0x196c
    std::uint8_t unknown_0x90[0x12];    // +0x90  UNKNOWN: no character field
    std::uint8_t flags_byte_0xa2;       // +0xa2  byte flag on an array element
    std::uint8_t unknown_0xa3[0x0d];    // +0xa3  UNKNOWN: no character field
    void* wrapper_ptr_0xb0;             // +0xb0  null-checked wrapper; its +0x8 and +0xf4 are read
    std::int32_t int_range_begin_0xb8;  // +0xb8  inclusive lower bound
    std::int32_t int_range_end_0xbc;    // +0xbc  exclusive upper bound
    void* vector_begin_0xc0;            // +0xc0  begin of the +0xc8 vector; 32-byte elements
    void* who_reference_0xc8;           // +0xc8  identity pointer compared with the clause's who argument
    std::uint8_t unknown_0xd0[0x18];    // +0xd0  UNKNOWN data; vtable slots at +0xd0/+0xd8 are methods
    void* vector_begin_0xe8;            // +0xe8  begin of the +0xf0 vector; a 2-byte read overlays these bytes
    void* map_location_ptr_0xf0;        // +0xf0  record with signed 16-bit map coords at +0xa4/+0xa6
    std::uint8_t unknown_0xf8[0x10];    // +0xf8  UNKNOWN: no character field
    void* optional_ptr_0x108;           // +0x108 null-checked pointer
    std::uint8_t unknown_0x110[8];      // +0x110 UNKNOWN: no character field
    void* record_ptr_0x118;             // +0x118 pointer, role unknown (10 bodies)
    std::uint8_t unknown_0x120[8];      // +0x120 UNKNOWN: no character field
    void* optional_ptr_0x128;           // +0x128 null-checked pointer
    void* record_ptr_0x130;             // +0x130 pointer; its target's +0x28 is read
    std::uint8_t unknown_0x138[0x30];   // +0x138 UNKNOWN: no character field
    void* sub_object_ptr_0x168;         // +0x168 sub-object; its +0xb9b/+0x1a14 or +0x110 is used
    std::uint8_t unknown_0x170[0x38];   // +0x170 UNKNOWN: no character field
    void* list_next_0x1a8;              // +0x1a8 next pointer walked in a <=4-hop loop
    void* vector_begin_0x1b0;           // +0x1b0 begin of the +0x1b8 vector
    void* vector_end_0x1b8;             // +0x1b8 end; (end-begin) >> 3
    std::int32_t refcount_0x1c0;        // +0x1c0 refcount, incremented under LOCK()/UNLOCK()
    std::uint8_t unknown_0x1c4[4];      // +0x1c4 UNKNOWN: no character field
    void* vector_begin_0x1c8;           // +0x1c8 begin of the +0x1d0 vector
    void* vector_end_0x1d0;             // +0x1d0 end; (end-begin) >> 3
    std::uint8_t unknown_0x1d8[0x11];   // +0x1d8 UNKNOWN: the +0x1e0/+0x1e8 pair is read on the +0x28 target
    std::uint8_t validity_flags_0x1e9;  // +0x1e9 bit 1 = IsValid (928 of 967 accesses)
    std::uint8_t unknown_0x1ea[0x1fa];  // +0x1ea UNKNOWN: no character field
    std::uint16_t table_index_0x3e4;    // +0x3e4 index into a global table
    std::uint8_t unknown_0x3e6[0xb2];   // +0x3e6 UNKNOWN: no character field
    std::uint8_t unknown_0x498[8];      // +0x498 UNKNOWN on the character: the catalogue row reads a scope object
    std::uint8_t unknown_0x4a0[0x850];  // +0x4a0 UNKNOWN: no character field
    void* vector_end_0xcf0;             // +0xcf0 end of the +0xce8 vector; 4-byte elements
    std::uint8_t unknown_0xcf8[0xc74];  // +0xcf8 UNKNOWN: no character field
    std::uint8_t unknown_0x196c[4];     // +0x196c UNKNOWN: source lower bound is 0x196d; padded to 0x1970
};

inline constexpr std::size_t kCharacterKnownEnd = 0x196d;  // highest named byte + 1; NOT a sizeof
inline constexpr std::size_t kCharacterModelledSize = 0x1970;
inline constexpr std::size_t kCharacterDirectFieldCount = 33;

inline constexpr std::size_t kSecondaryScopeCharacterSlotOffset_0x48 = 0x48;  // on *(scope+0xb0)
inline constexpr std::size_t kScopeRecordPtrOffset_0x498 = 0x498;             // on the eval-context scope object
inline constexpr std::size_t kTargetVectorBeginOffset_0x1e0 = 0x1e0;          // on *(*(char+0x28)+0xb0)+8
inline constexpr std::size_t kTargetVectorEndOffset_0x1e8 = 0x1e8;            // same target as 0x1e0
inline constexpr std::size_t kRecordFlagsOffset_0xd6c = 0xd6c;                // on *(character+0x28)
inline constexpr std::size_t kRecordFlagsOffset_0xd6d = 0xd6d;                // on *(character+0x28), next byte
inline constexpr std::size_t kElementKindOffset_0x3f0 = 0x3f0;                // on a vector element
inline constexpr std::size_t kSubObjectFlagsOffset_0x196c = 0x196c;           // on *(character+0x88)
inline constexpr std::size_t kElementFlagsOffset_0x9d2 = 0x9d2;               // on a vector element

// Not modelled: the +0x2c kind_code row overlaps the 8-byte record_ptr_0x28.
inline constexpr std::size_t kConflictingKindCodeOffset_0x2c = 0x2c;
inline constexpr std::size_t kU16OverlayOffset_0xe8 = 0xe8;

inline Span<void*> character_ptr_vector_8(void* begin, void* end) noexcept {
    const auto* first = static_cast<const char*>(begin);
    const auto* last = static_cast<const char*>(end);
    if (first == nullptr || last == nullptr || last < first) {
        return {nullptr, 0};
    }
    return {static_cast<void**>(begin), static_cast<std::size_t>(last - first) / 8};
}

static_assert(sizeof(CCharacterVTable) == 0xE0, "CCharacterVTable documented prefix must be 0xE0");
static_assert(offsetof(CCharacterVTable, slot_06) == 0x30, "CCharacterVTable slot 6 offset");
static_assert(offsetof(CCharacterVTable, slot_08) == 0x40, "CCharacterVTable slot 8 offset");
static_assert(offsetof(CCharacterVTable, slot_13) == 0x68, "CCharacterVTable slot 13 offset");
static_assert(offsetof(CCharacterVTable, slot_26) == 0xd0, "CCharacterVTable slot 26 offset");
static_assert(offsetof(CCharacterVTable, slot_27) == 0xd8, "CCharacterVTable slot 27 offset");
static_assert(std::is_standard_layout_v<CCharacterVTable>, "CCharacterVTable must be standard-layout");
static_assert(std::is_trivially_copyable_v<CCharacterVTable>, "CCharacterVTable must be trivially copyable");

static_assert(sizeof(CCharacter) == kCharacterModelledSize, "CCharacter modelled size must be 0x1970");
static_assert(offsetof(CCharacter, vtable) == 0x000, "CCharacter::vtable offset");
static_assert(offsetof(CCharacter, opaque_0x08) == 0x008, "CCharacter::opaque_0x08 offset");
static_assert(offsetof(CCharacter, vector_begin_0x10) == 0x010, "CCharacter::vector_begin_0x10 offset");
static_assert(offsetof(CCharacter, vector_end_0x18) == 0x018, "CCharacter::vector_end_0x18 offset");
static_assert(offsetof(CCharacter, unknown_0x20) == 0x020, "CCharacter::unknown_0x20 offset");
static_assert(offsetof(CCharacter, record_ptr_0x28) == 0x028, "CCharacter::record_ptr_0x28 offset");
static_assert(offsetof(CCharacter, unknown_0x30) == 0x030, "CCharacter::unknown_0x30 offset");
static_assert(offsetof(CCharacter, vector_begin_0x38) == 0x038, "CCharacter::vector_begin_0x38 offset");
static_assert(offsetof(CCharacter, vector_end_0x40) == 0x040, "CCharacter::vector_end_0x40 offset");
static_assert(offsetof(CCharacter, unknown_0x48) == 0x048, "CCharacter::unknown_0x48 offset");
static_assert(offsetof(CCharacter, vector_begin_0x50) == 0x050, "CCharacter::vector_begin_0x50 offset");
static_assert(offsetof(CCharacter, vector_end_0x58) == 0x058, "CCharacter::vector_end_0x58 offset");
static_assert(offsetof(CCharacter, unknown_0x60) == 0x060, "CCharacter::unknown_0x60 offset");
static_assert(offsetof(CCharacter, unknown_0x68) == 0x068, "CCharacter::unknown_0x68 offset");
static_assert(offsetof(CCharacter, vector_begin_0x70) == 0x070, "CCharacter::vector_begin_0x70 offset");
static_assert(offsetof(CCharacter, vector_end_0x78) == 0x078, "CCharacter::vector_end_0x78 offset");
static_assert(offsetof(CCharacter, unknown_0x80) == 0x080, "CCharacter::unknown_0x80 offset");
static_assert(offsetof(CCharacter, sub_object_ptr_0x88) == 0x088, "CCharacter::sub_object_ptr_0x88 offset");
static_assert(offsetof(CCharacter, unknown_0x90) == 0x090, "CCharacter::unknown_0x90 offset");
static_assert(offsetof(CCharacter, flags_byte_0xa2) == 0x0a2, "CCharacter::flags_byte_0xa2 offset");
static_assert(offsetof(CCharacter, unknown_0xa3) == 0x0a3, "CCharacter::unknown_0xa3 offset");
static_assert(offsetof(CCharacter, wrapper_ptr_0xb0) == 0x0b0, "CCharacter::wrapper_ptr_0xb0 offset");
static_assert(offsetof(CCharacter, int_range_begin_0xb8) == 0x0b8, "CCharacter::int_range_begin_0xb8 offset");
static_assert(offsetof(CCharacter, int_range_end_0xbc) == 0x0bc, "CCharacter::int_range_end_0xbc offset");
static_assert(offsetof(CCharacter, vector_begin_0xc0) == 0x0c0, "CCharacter::vector_begin_0xc0 offset");
static_assert(offsetof(CCharacter, who_reference_0xc8) == 0x0c8, "CCharacter::who_reference_0xc8 offset");
static_assert(offsetof(CCharacter, unknown_0xd0) == 0x0d0, "CCharacter::unknown_0xd0 offset");
static_assert(offsetof(CCharacter, vector_begin_0xe8) == 0x0e8, "CCharacter::vector_begin_0xe8 offset");
static_assert(offsetof(CCharacter, map_location_ptr_0xf0) == 0x0f0, "CCharacter::map_location_ptr_0xf0 offset");
static_assert(offsetof(CCharacter, unknown_0xf8) == 0x0f8, "CCharacter::unknown_0xf8 offset");
static_assert(offsetof(CCharacter, optional_ptr_0x108) == 0x108, "CCharacter::optional_ptr_0x108 offset");
static_assert(offsetof(CCharacter, unknown_0x110) == 0x110, "CCharacter::unknown_0x110 offset");
static_assert(offsetof(CCharacter, record_ptr_0x118) == 0x118, "CCharacter::record_ptr_0x118 offset");
static_assert(offsetof(CCharacter, unknown_0x120) == 0x120, "CCharacter::unknown_0x120 offset");
static_assert(offsetof(CCharacter, optional_ptr_0x128) == 0x128, "CCharacter::optional_ptr_0x128 offset");
static_assert(offsetof(CCharacter, record_ptr_0x130) == 0x130, "CCharacter::record_ptr_0x130 offset");
static_assert(offsetof(CCharacter, unknown_0x138) == 0x138, "CCharacter::unknown_0x138 offset");
static_assert(offsetof(CCharacter, sub_object_ptr_0x168) == 0x168, "CCharacter::sub_object_ptr_0x168 offset");
static_assert(offsetof(CCharacter, unknown_0x170) == 0x170, "CCharacter::unknown_0x170 offset");
static_assert(offsetof(CCharacter, list_next_0x1a8) == 0x1a8, "CCharacter::list_next_0x1a8 offset");
static_assert(offsetof(CCharacter, vector_begin_0x1b0) == 0x1b0, "CCharacter::vector_begin_0x1b0 offset");
static_assert(offsetof(CCharacter, vector_end_0x1b8) == 0x1b8, "CCharacter::vector_end_0x1b8 offset");
static_assert(offsetof(CCharacter, refcount_0x1c0) == 0x1c0, "CCharacter::refcount_0x1c0 offset");
static_assert(offsetof(CCharacter, unknown_0x1c4) == 0x1c4, "CCharacter::unknown_0x1c4 offset");
static_assert(offsetof(CCharacter, vector_begin_0x1c8) == 0x1c8, "CCharacter::vector_begin_0x1c8 offset");
static_assert(offsetof(CCharacter, vector_end_0x1d0) == 0x1d0, "CCharacter::vector_end_0x1d0 offset");
static_assert(offsetof(CCharacter, unknown_0x1d8) == 0x1d8, "CCharacter::unknown_0x1d8 offset");
static_assert(offsetof(CCharacter, validity_flags_0x1e9) == 0x1e9, "CCharacter::validity_flags_0x1e9 offset");
static_assert(offsetof(CCharacter, unknown_0x1ea) == 0x1ea, "CCharacter::unknown_0x1ea offset");
static_assert(offsetof(CCharacter, table_index_0x3e4) == 0x3e4, "CCharacter::table_index_0x3e4 offset");
static_assert(offsetof(CCharacter, unknown_0x3e6) == 0x3e6, "CCharacter::unknown_0x3e6 offset");
static_assert(offsetof(CCharacter, unknown_0x498) == 0x498, "CCharacter::unknown_0x498 offset");
static_assert(offsetof(CCharacter, unknown_0x4a0) == 0x4a0, "CCharacter::unknown_0x4a0 offset");
static_assert(offsetof(CCharacter, vector_end_0xcf0) == 0xcf0, "CCharacter::vector_end_0xcf0 offset");
static_assert(offsetof(CCharacter, unknown_0xcf8) == 0xcf8, "CCharacter::unknown_0xcf8 offset");
static_assert(offsetof(CCharacter, unknown_0x196c) == 0x196c, "CCharacter::unknown_0x196c offset");
static_assert(std::is_standard_layout_v<CCharacter>, "CCharacter must be standard-layout");
static_assert(std::is_trivially_copyable_v<CCharacter>, "CCharacter must be trivially copyable");

static_assert(kCharacterKnownEnd == 0x196d, "CCharacter known end");
static_assert(kCharacterDirectFieldCount == 33, "CCharacter direct field count");
static_assert(kSecondaryScopeCharacterSlotOffset_0x48 == 0x48, "sub-object offset 0x48");
static_assert(kScopeRecordPtrOffset_0x498 == 0x498, "sub-object offset 0x498");
static_assert(kTargetVectorBeginOffset_0x1e0 == 0x1e0, "sub-object offset 0x1e0");
static_assert(kTargetVectorEndOffset_0x1e8 == 0x1e8, "sub-object offset 0x1e8");
static_assert(kRecordFlagsOffset_0xd6c == 0xd6c, "sub-object flags offset 0xd6c");
static_assert(kRecordFlagsOffset_0xd6d == 0xd6d, "sub-object flags offset 0xd6d");
static_assert(kElementKindOffset_0x3f0 == 0x3f0, "sub-object element kind offset 0x3f0");
static_assert(kSubObjectFlagsOffset_0x196c == 0x196c, "sub-object flags offset 0x196c");
static_assert(kElementFlagsOffset_0x9d2 == 0x9d2, "sub-object element flags offset 0x9d2");
static_assert(kConflictingKindCodeOffset_0x2c == 0x2c, "conflicting row 0x2c");
static_assert(kU16OverlayOffset_0xe8 == 0xe8, "overlay row 0xe8");

}  // namespace ck2se
