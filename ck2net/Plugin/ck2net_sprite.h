// CK2NET sprite declarations: the managed Sprite surface's native seam, the sprite-name and
// source-path rules, the engine-free worker pipeline stages and the pending queue the content
// window hands to the sprite worker.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "ck2net_image.h"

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

// What the strip stage produces: a horizontal strip of frameWidth x frameHeight frames in frame
// order (frame i at columns [i * frameWidth, (i + 1) * frameWidth)) and the animation schedule
// the definition extension carries.
struct SpriteStrip {
    int frameWidth = 0;
    int frameHeight = 0;
    int frameCount = 0;
    int width = 0;                   // frameWidth * frameCount
    int height = 0;                  // frameHeight
    std::vector<std::uint8_t> rgba;  // width * height * 4, straight RGBA8
    std::vector<float> delays;       // seconds per frame; 2+ frames only
    std::uint32_t totalPlays = 0;    // 0 = forever, N = plays; 1 frame: unused (0)
    bool looping = false;            // the def+0x18c looping byte: 1 when the effective loop is forever
};

// Worker pipeline stages (engine-free; the plugin test links ck2net_sprite_transform.cpp).
// transformKind 0 is a no-op; any other kind is refused with a message.
bool ApplySpriteTransform(DecodedImage* image, const SpriteOptions& options,
                          std::string* error = nullptr);
bool BuildSpriteStrip(const DecodedImage& image, const SpriteOptions& options, SpriteStrip* out,
                      std::string* error = nullptr);

}  // namespace ck2net

namespace ck2net_internal {

constexpr std::size_t kSpritePathWideMax = 1024;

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
void SpriteTick();
void SpriteShutdown();
void SpriteClearPending() noexcept;
void SpriteMarkRegistered(const char* name);

// Resolves a mod-relative source against the captured mod root. Refuses an empty, relative or
// reparse-point root, a rooted or traversing source, a path outside the root and the game
// install; out receives the canonical absolute path.
bool ResolveSpritePath(const char* modRootUtf8, const char* sourceUtf8, wchar_t* out,
                       std::size_t capacity, std::string* error);

#if defined(CK2NET_TEST_SEAMS)
std::size_t SpriteReadyCount() noexcept;
bool SpriteWorkerIdle() noexcept;
bool SpriteWorkerRunning() noexcept;
bool SpriteReadyInfo(const char* name, int* out);
bool SpriteReadyName(int index, char* out, std::size_t capacity);
bool SpriteReadyPixel(const char* name, int x, int y, unsigned char* rgba);
void SpriteTestSetGameDir(const char* utf8) noexcept;
#endif

}  // namespace ck2net_internal
