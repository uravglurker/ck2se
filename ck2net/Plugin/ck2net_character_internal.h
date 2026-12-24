// Shared by the two halves of the Character surface: the engine state, the recorded reads and the
// helpers one half calls in the other. Every variable here was one object in the old single TU.
#pragma once

#include "ck2net_character.h"

#include <windows.h>

#include <climits>
#include <cstdio>
#include <cstring>
#include <string>

namespace ck2net {
namespace character_host {

inline CharacterEngine g_engine{};
inline bool g_unknownBuildingSaid = false;

inline const unsigned char* Bytes(const void* object) noexcept {
    return static_cast<const unsigned char*>(object);
}
template <typename T>
T Read(const void* base, std::size_t offset) noexcept {
    T value{};
    std::memcpy(&value, Bytes(base) + offset, sizeof(T));
    return value;
}

template <typename T>
bool SafeRead(const void* base, std::size_t offset, T& out) noexcept {
    if (base == nullptr) return false;
    __try {
        out = Read<T>(base, offset);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}

template <typename T>
bool SafeWrite(void* base, std::size_t offset, T value) noexcept {
    if (base == nullptr) return false;
    __try {
        std::memcpy(static_cast<unsigned char*>(base) + offset, &value, sizeof(T));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}

// Resolves either title handle shape to the pool record whose +0x50 building vector
// has_building reads; false for a null, unknown or shape-less handle.
bool ResolveTitleRecord(const void* title, void** outRecord) noexcept;

// Defined in ck2net_character.cpp, called from ck2net_title.cpp.
void Log(int level, const char* text) noexcept;
bool Alive(const void* character) noexcept;
unsigned char AskObject(void* object, std::size_t slotOffset) noexcept;
void ValidityKindNotProved(int kind) noexcept;
void DynastyCharacterEmpty() noexcept;
void DynastyFieldEmpty() noexcept;
void* ResolveBuilding(const char* name);
bool ReligionNameIs(const void* object, std::size_t nameOffset, const char* name) noexcept;
int ReadReligionName(const void* object, std::size_t nameOffset, char* buffer,
                  int capacity) noexcept;

}  // namespace character_host

// These two already had external linkage in ck2net, outside every anonymous block.
int TitleTierOnCtitle(const void* ctitle) noexcept;
int TitleProvinceOnCtitle(const void* ctitle) noexcept;

}  // namespace ck2net
