// CK2NET sprite declarations: the managed Sprite surface's native seam, the sprite-name and
// source-path rules, and the pending queue the content window hands to the sprite worker.
#pragma once

#include <cstddef>
#include <cstdint>

namespace ck2net {

// Append-only standard-layout options block, docs/ABI.md DeclareSprite and design 2.2:
// size/version first; a later field group extends the struct and bumps version.
struct SpriteOptions {
    int size;           // caller's struct byte size; must be >= 32
    int version;        // 1
    int flags;          // bit 0: PlayOnShow (1 = play while visible); bit 1: loopCount valid
    int loopCount;      // valid when bit 1 of flags is set: 0 forever, n > 0 repeat count
    int transformKind;  // 0 none; future 1 pad-to-aspect, 2 crop-to-aspect
    int transformA;     // future: aspect width units
    int transformB;     // future: aspect height units
    int reserved;       // 0
};

constexpr int kSpriteOptionsSize = 32;
constexpr int kSpriteOptionsVersion = 1;
constexpr int kSpriteFlagPlayOnShow = 1;
constexpr int kSpriteFlagLoopCount = 2;

static_assert(sizeof(SpriteOptions) == kSpriteOptionsSize,
              "SpriteOptions layout is the ABI wire shape");

// The sprite-name rule: 1..511 printable ASCII bytes (0x21..0x7E), no '/' or '\'. Mixed case is
// allowed and expected (GFX_* names); this is deliberately NOT KeyTextProblem.
const char* SpriteNameProblem(const char* text) noexcept;

// The source-path rule: relative to the mod root, 1..512 characters, not rooted, no '..'
// segment, no control characters. The filesystem root/reparse policy is the worker's.
const char* SpriteSourceProblem(const char* text) noexcept;

}  // namespace ck2net

namespace ck2net_internal {

// ABI DeclareSprite (word 211): records one sprite declaration for the content window.
unsigned char __cdecl TableDeclareSprite(const char* modId, const char* name,
                                         const char* sourceUtf8,
                                         const ck2net::SpriteOptions* options);

// ABI HasSprite (word 212): 1 while pending, queued for the worker or registered; else 0.
unsigned char __cdecl TableHasSprite(const char* name);

bool SpriteHasPending() noexcept;
std::size_t SpritePendingMark() noexcept;
std::size_t SpritePendingRollback(std::size_t keep) noexcept;
std::size_t SpriteWorkerCount() noexcept;
void ApplyPendingSprites();
void SpriteClearPending() noexcept;
void SpriteMarkRegistered(const char* name);

}  // namespace ck2net_internal
