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

// The instance state one animated tick step reads and writes (design 5.1): frame is 1-based
// (instance + 0x62), accumulator and playsDone live in the instance extension, totalPlays 0
// means forever. Engine-free so the schedule is unit tested without the game image.
struct SpriteAnimState {
    int frame = 1;                // 1-based current frame
    bool playing = false;         // the playing byte (instance + 0x1f4)
    float accumulator = 0.0f;     // seconds carried across ticks (instance + 0x1f0)
    std::uint32_t playsDone = 0;  // completed plays (instance + 0x1f8)
};

// One tick step: per-frame delays in seconds, finished check before accumulating, a while loop
// so a large delta spans several delays, and a last-frame hold that never stores frames + 1.
void SpriteAnimAdvance(SpriteAnimState* state, const float* delays, int frameCount,
                       std::uint32_t totalPlays, bool playOnShow, float delta) noexcept;

}  // namespace ck2net

namespace ck2net_internal {

constexpr std::size_t kSpritePathWideMax = 1024;

// ABI DeclareSprite (word 211): records one sprite declaration for the content window.
unsigned char __cdecl TableDeclareSprite(const char* modId, const char* name,
                                         const char* sourceUtf8,
                                         const ck2net::SpriteOptions* options);

// ABI HasSprite (word 212): 1 while pending, queued for the worker or registered; else 0.
unsigned char __cdecl TableHasSprite(const char* name);

// ABI ReadSpriteOptions (word 213): reads the previous definition's builder options at
// Configure time so an override's builder starts from the previous definition's state.
// Status 0 found, 1 no previous definition, 6 invalid request.
unsigned char __cdecl TableReadSpriteOptions(const char* name, int* outPlayOnShow,
                                             int* outLoopCount);

bool SpriteHasPending() noexcept;
std::size_t SpritePendingMark() noexcept;
std::size_t SpritePendingRollback(std::size_t keep) noexcept;
std::size_t SpriteWorkerCount() noexcept;
void ApplyPendingSprites();
void SpriteTick();
void SpriteShutdown();
void SpriteClearPending() noexcept;
void SpriteMarkRegistered(const char* name);
// Releases a texture handler slot through FUN_140c97570 (the successful upload keeps its slot
// for the process lifetime; a later registration failure calls this to undo it). Game thread
// only.
void SpriteReleaseTextureSlot(void* handler, int index) noexcept;

// Resolves a mod-relative source against the captured mod root. Refuses an empty, relative or
// reparse-point root, a rooted or traversing source, a path outside the root and the game
// install; out receives the canonical absolute path.
bool ResolveSpritePath(const char* modRootUtf8, const char* sourceUtf8, wchar_t* out,
                       std::size_t capacity, std::string* error);

// Installs the FUN_1406849f0 detour at plugin load: a CK2NET GFX_<base> resolves from the
// map before the PHYSFS probe and returns 1; every other call takes the trampoline. The origin
// test is membership in the same plugin-side definition set as the tick, never a read past an
// engine definition.
void InstallSpriteGfxHelper();

// Installs the FUN_140C83FC0 detour at plugin load: a CK2NET animated instance runs the
// per-frame delay schedule, every other instance takes the trampoline. The origin test is a
// plugin-side set of the definitions BuildSpriteType inserted (game thread only), never a read
// past an engine definition.
void InstallSpriteAnimTick();

#if defined(CK2NET_TEST_SEAMS)
std::size_t SpriteReadyCount() noexcept;
bool SpriteWorkerIdle() noexcept;
bool SpriteWorkerRunning() noexcept;
bool SpriteReadyInfo(const char* name, int* out);
bool SpriteReadyName(int index, char* out, std::size_t capacity);
bool SpriteReadyPixel(const char* name, int x, int y, unsigned char* rgba);
void SpriteTestSetGameDir(const char* utf8) noexcept;

// Game-thread upload test double. The harness installs a fake device/handler scene so the
// upload path (caps limit, POT padding, swizzle, wrapper layout, registration, failure cleanup
// and retry) runs without D3D or the game image.
// Fault mask bits: 1 CreateTexture, 2 LockRect, 4 UnlockRect, 8 wrapper allocation,
// 16 slot registration returns -1, 32 device caps failure, 64 slot table reported full.
void SpriteTestUploadReset(int potOption, int maxWidth, int maxHeight) noexcept;
void SpriteTestUploadScene(int graphics, int device, int handler, int cooperative) noexcept;
void SpriteTestUploadFault(int mask) noexcept;
void SpriteTestUploadMapHit(int hit) noexcept;
// out[17]: createCalls, lockCalls, unlockCalls, releaseTextureCalls, allocCalls, freeCalls,
// registerCalls, releaseSlotCalls, mapLookupCalls, width, height, pitch, slotIndex,
// liveTextures, liveWrappers, pixelProbes, wrapperLayoutOk.
void SpriteTestUploadMetrics(int* out) noexcept;
bool SpriteTestUploadPixel(int x, int y, unsigned char* bgra) noexcept;
// The seam query: looks the registered record up, asks the handler map for its key and fills
// out[0] = width, out[1] = height, out[2] = slot index, out[3] = frame count.
bool SpriteTestTextureSlot(const char* name, int* out) noexcept;
bool SpriteTestTextureSlotKey(const char* name, char* out, std::size_t capacity) noexcept;
bool SpriteTestReleaseTextureSlot(const char* name) noexcept;

// Sprite-type registration test double: the fake sprite-type map, the fake engine
// vtable pair and counters for allocation, ctor, insert, finalise and destructor order.
// Fault mask bits: 1 type 0x1a8 allocation, 2 delay table allocation, 4 animated vtable copy,
// 8 animated instance allocation, 16 finalise slot 0x30 faults.
void SpriteTestRegistryFault(int mask) noexcept;
void SpriteTestRegistryMetrics(int* out) noexcept;
bool SpriteTestTypeInfo(const char* name, int* out) noexcept;
bool SpriteTestTypeName(const char* name, char* out, std::size_t capacity) noexcept;
bool SpriteTestTypeKey(const char* name, char* out, std::size_t capacity) noexcept;
bool SpriteTestTypeDelayBits(const char* name, int index, int* out) noexcept;
void* SpriteTestTypePointer(const char* name) noexcept;
int SpriteTestTypeMappedCount(const char* name) noexcept;
void* SpriteTestRegistrySeedType(const char* name) noexcept;
void* SpriteTestRegistrySeedAnimatedType(const char* name, int playOnShow, int looping) noexcept;
bool SpriteTestRegistrySimulateModeSwitch(const char* name) noexcept;
void* SpriteTestRegistryCreateInstance(const char* name, int flags) noexcept;
bool SpriteTestRegistryDestroyType(const char* name) noexcept;
void SpriteTestInstanceInfo(void* instance, int* out) noexcept;
int SpriteTestGfxHelper(const char* baseName, int* out) noexcept;

// Schedule test seam: delayBits/frameCount/totalPlays/playOnShow and stateIn (frame, playing,
// accumulator bits, playsDone) feed one SpriteAnimAdvance step; stateOut takes the same shape.
void SpriteTestAnimStep(const int* delayBits, int frameCount, int totalPlays, int playOnShow,
                        const int* stateIn, float delta, int* stateOut) noexcept;
// Runs the tick detour body against a fake instance. 1 when the instance took the trampoline
// (engine path), 0 when the CK2NET schedule ran.
int SpriteTestAnimTick(void* instance, float delta) noexcept;
// The live frame query: first live animated instance whose definition name (def+0x10) matches,
// 1-based frame (instance + 0x62), 0 when none. Game thread only.
int SpriteTestSpriteFrame(const char* name) noexcept;
// The origin set size and whether the pointer is a CK2NET definition.
int SpriteTestDefinitionCount() noexcept;
int SpriteTestIsDefinition(void* definition) noexcept;
// Drops one per-frame delay from a finished job waiting in the completion list (the worker
// always fills frameCount delays, so this exercises the truncated-delay refusal).
bool SpriteTestReadyTrimDelays(const char* name) noexcept;
#endif

}  // namespace ck2net_internal
