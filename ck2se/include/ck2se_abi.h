#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>

namespace ck2se {

// Bump only for a breaking layout or signature change, not for appended fields.
inline constexpr std::uint32_t kAbiVersion = 1;

struct StringView {
    const char* data;
    std::size_t size;

    constexpr bool empty() const noexcept { return size == 0; }
    constexpr const char* begin() const noexcept { return data; }
    constexpr const char* end() const noexcept { return data + size; }
};

template <typename T>
struct Span {
    T* data;
    std::size_t size;

    constexpr bool empty() const noexcept { return size == 0; }
    constexpr T* begin() const noexcept { return data; }
    constexpr T* end() const noexcept { return data + size; }
    constexpr T& operator[](std::size_t index) const noexcept { return data[index]; }
};

struct ByteSpan {
    void* data;
    std::size_t size;

    constexpr bool empty() const noexcept { return size == 0; }
};

inline constexpr std::size_t kEngineStringSsoCapacity = 16;

struct EngineString {
    char storage[kEngineStringSsoCapacity];  // +0x00: inline buffer, or a char* in the first 8 bytes
    std::size_t size;                        // +0x10: character count
    std::size_t capacity;                    // +0x18: capacity; >= 16 means storage holds a heap pointer
};

struct ClauseVector {
    void* begin;     // +0x00
    void* end;       // +0x08
    void* capacity;  // +0x10
};

inline const char* engine_string_data(const EngineString& string) noexcept {
    if (string.capacity < kEngineStringSsoCapacity) {
        return string.storage;
    }
    const char* heap = nullptr;
    std::memcpy(&heap, string.storage, sizeof(heap));
    return heap;
}

inline StringView engine_string_view(const EngineString& string) noexcept {
    return {engine_string_data(string), string.size};
}

inline std::size_t clause_vector_count(const ClauseVector& vector) noexcept {
    const auto* begin = static_cast<const char*>(vector.begin);
    const auto* end = static_cast<const char*>(vector.end);
    if (begin == nullptr || end == nullptr || end < begin) {
        return 0;
    }
    return static_cast<std::size_t>(end - begin) / sizeof(void*);
}

inline Span<void*> clause_vector_span(const ClauseVector& vector) noexcept {
    return {static_cast<void**>(vector.begin), clause_vector_count(vector)};
}

static_assert(sizeof(StringView) == 16, "StringView must stay two 8-byte words");
static_assert(offsetof(StringView, data) == 0x00, "StringView::data offset");
static_assert(offsetof(StringView, size) == 0x08, "StringView::size offset");
static_assert(std::is_standard_layout_v<StringView>, "StringView must be standard-layout");
static_assert(std::is_trivially_copyable_v<StringView>, "StringView must be trivially copyable");

static_assert(sizeof(Span<void*>) == 16, "Span must stay two 8-byte words");
static_assert(offsetof(Span<void*>, data) == 0x00, "Span::data offset");
static_assert(offsetof(Span<void*>, size) == 0x08, "Span::size offset");
static_assert(std::is_standard_layout_v<Span<void*>>, "Span must be standard-layout");
static_assert(std::is_trivially_copyable_v<Span<void*>>, "Span must be trivially copyable");

static_assert(sizeof(ByteSpan) == 16, "ByteSpan must stay two 8-byte words");
static_assert(offsetof(ByteSpan, data) == 0x00, "ByteSpan::data offset");
static_assert(offsetof(ByteSpan, size) == 0x08, "ByteSpan::size offset");
static_assert(std::is_standard_layout_v<ByteSpan>, "ByteSpan must be standard-layout");
static_assert(std::is_trivially_copyable_v<ByteSpan>, "ByteSpan must be trivially copyable");

static_assert(sizeof(EngineString) == 0x20, "EngineString must mirror the 32-byte MSVC std::string");
static_assert(offsetof(EngineString, storage) == 0x00, "EngineString::storage offset");
static_assert(offsetof(EngineString, size) == 0x10, "EngineString::size offset");
static_assert(offsetof(EngineString, capacity) == 0x18, "EngineString::capacity offset");
static_assert(std::is_standard_layout_v<EngineString>, "EngineString must be standard-layout");
static_assert(std::is_trivially_copyable_v<EngineString>, "EngineString must be trivially copyable");

static_assert(sizeof(ClauseVector) == 0x18, "ClauseVector must mirror the 24-byte MSVC vector");
static_assert(offsetof(ClauseVector, begin) == 0x00, "ClauseVector::begin offset");
static_assert(offsetof(ClauseVector, end) == 0x08, "ClauseVector::end offset");
static_assert(offsetof(ClauseVector, capacity) == 0x10, "ClauseVector::capacity offset");
static_assert(std::is_standard_layout_v<ClauseVector>, "ClauseVector must be standard-layout");
static_assert(std::is_trivially_copyable_v<ClauseVector>, "ClauseVector must be trivially copyable");

}  // namespace ck2se
