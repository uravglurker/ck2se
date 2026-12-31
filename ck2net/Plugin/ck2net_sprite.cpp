// CK2NET sprite declarations: validation, the pending queue rolled back with a rejected
// Configure, the content-window handoff to the worker queue, and HasSprite.
#include "ck2net_internal.h"

#include <string>
#include <vector>

namespace ck2net {

namespace {

bool IsAsciiLetter(char c) noexcept {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

std::size_t CodePointCount(const char* text) noexcept {
    std::size_t count = 0;
    for (const unsigned char* cursor = reinterpret_cast<const unsigned char*>(text); *cursor != 0;
         ++cursor) {
        if ((*cursor & 0xC0) != 0x80) ++count;
    }
    return count;
}

}  // namespace

const char* SpriteNameProblem(const char* text) noexcept {
    if (text == nullptr) return "is null";
    const std::size_t length = std::strlen(text);
    if (length == 0) return "is empty";
    if (length > 511) return "is longer than 511 bytes";
    for (std::size_t index = 0; index < length; ++index) {
        const unsigned char c = static_cast<unsigned char>(text[index]);
        if (c == '/' || c == '\\')
            return "contains a path separator (it is a map key, not a path)";
        if (c < 0x21 || c > 0x7E)
            return "has a character outside printable ASCII 0x21..0x7E";
    }
    return nullptr;
}

const char* SpriteSourceProblem(const char* text) noexcept {
    if (text == nullptr) return "is null";
    const std::size_t length = std::strlen(text);
    if (length == 0) return "is empty";
    if (CodePointCount(text) > 512) return "is longer than 512 characters";
    if (length >= 2 && text[1] == ':' && IsAsciiLetter(text[0]))
        return "is rooted (drive letter) - it must be relative to the mod root";
    if (text[0] == '/' || text[0] == '\\')
        return "is rooted (leading separator) - it must be relative to the mod root";
    for (std::size_t index = 0; index < length; ++index) {
        const unsigned char c = static_cast<unsigned char>(text[index]);
        if (c < 0x20 || c == 0x7F) return "has a control character";
    }
    std::size_t start = 0;
    while (start <= length) {
        std::size_t end = start;
        while (end < length && text[end] != '/' && text[end] != '\\') ++end;
        if (end - start == 2 && text[start] == '.' && text[start + 1] == '.')
            return "has a '..' segment - it must stay under the mod root";
        if (end >= length) break;
        start = end + 1;
    }
    return nullptr;
}

}  // namespace ck2net

namespace ck2net_internal {

namespace {

struct PendingSprite {
    std::string modId;
    std::string name;
    std::string source;   // normalised to '/' for the log and the worker
    std::string modRoot;  // the configuring mod's root, captured at record time
    ck2net::SpriteOptions options{};
};

std::vector<PendingSprite> g_pendingSprites;
std::vector<PendingSprite> g_workerSprites;   // stub worker queue, drained by a later card
std::vector<std::string> g_registeredSprites;

std::string NormalizeSource(const char* source) {
    std::string normalised(source != nullptr ? source : "");
    for (char& c : normalised) {
        if (c == '\\') c = '/';
    }
    return normalised;
}

bool ContainsName(const std::vector<PendingSprite>& values, const char* name) {
    for (const PendingSprite& value : values) {
        if (value.name == name) return true;
    }
    return false;
}

}  // namespace

unsigned char __cdecl TableDeclareSprite(const char* modId, const char* name,
                                         const char* source,
                                         const ck2net::SpriteOptions* options) {
    if (modId == nullptr || modId[0] == '\0') {
        Log(2, "a sprite declaration was made without a mod - refused");
        return 0;
    }
    if (name == nullptr || name[0] == '\0') {
        Log(2, "a sprite declaration (mod '%s') was made without a name - refused", modId);
        return 0;
    }
    if (g_currentMod[0] == '\0') {
        Log(2, "sprite '%s' (mod '%s') declared outside a mod's Configure - refused", name,
            modId);
        return 0;
    }
    if (source == nullptr || source[0] == '\0') {
        Log(2, "sprite '%s' (mod '%s'): the source is missing - refused", name, modId);
        return 0;
    }
    if (const char* problem = ck2net::SpriteNameProblem(name)) {
        Log(2, "sprite '%s' (mod '%s'): the name %s - refused", name, modId, problem);
        return 0;
    }
    if (const char* problem = ck2net::SpriteSourceProblem(source)) {
        Log(2, "sprite '%s' (mod '%s'): the source '%s' %s - refused", name, modId, source,
            problem);
        return 0;
    }
    if (options == nullptr) {
        Log(2, "sprite '%s' (mod '%s'): the options block is missing - refused", name, modId);
        return 0;
    }
    if (options->size < ck2net::kSpriteOptionsSize) {
        Log(2, "sprite '%s' (mod '%s'): the options block is %d bytes, need at least %d - refused",
            name, modId, options->size, ck2net::kSpriteOptionsSize);
        return 0;
    }
    if (options->version != ck2net::kSpriteOptionsVersion) {
        Log(2, "sprite '%s' (mod '%s'): options version %d is not supported - refused", name,
            modId, options->version);
        return 0;
    }
    if (options->reserved != 0) {
        Log(2, "sprite '%s' (mod '%s'): the options reserved word is not zero - refused", name,
            modId);
        return 0;
    }
    if (options->transformKind != 0) {
        Log(2, "sprite '%s' (mod '%s'): transformKind %d is not carried in this build - refused",
            name, modId, options->transformKind);
        return 0;
    }
    if (options->loopCount < -1) {
        Log(2, "sprite '%s' (mod '%s'): loop count %d is below -1 - refused", name, modId,
            options->loopCount);
        return 0;
    }
    if ((options->flags & ck2net::kSpriteFlagLoopCount) != 0 && options->loopCount < 0) {
        Log(2, "sprite '%s' (mod '%s'): loop count %d is negative with the loop flag set - refused",
            name, modId, options->loopCount);
        return 0;
    }

    PendingSprite pending;
    pending.modId = modId;
    pending.name = name;
    pending.source = NormalizeSource(source);
    pending.modRoot = g_currentModRoot;
    pending.options = *options;
    g_pendingSprites.push_back(std::move(pending));
    Log(0, "sprite '%s' (mod '%s'): recorded for the content window (source '%s')", name, modId,
        g_pendingSprites.back().source.c_str());
    return 1;
}

unsigned char __cdecl TableHasSprite(const char* name) {
    if (name == nullptr || name[0] == '\0') return 0;
    if (ContainsName(g_pendingSprites, name) || ContainsName(g_workerSprites, name)) return 1;
    for (const std::string& registered : g_registeredSprites) {
        if (registered == name) return 1;
    }
    return 0;
}

bool SpriteHasPending() noexcept {
    return !g_pendingSprites.empty();
}

std::size_t SpritePendingMark() noexcept {
    return g_pendingSprites.size();
}

std::size_t SpritePendingRollback(std::size_t keep) noexcept {
    if (g_pendingSprites.size() <= keep) return 0;
    const std::size_t dropped = g_pendingSprites.size() - keep;
    g_pendingSprites.resize(keep);
    return dropped;
}

std::size_t SpriteWorkerCount() noexcept {
    return g_workerSprites.size();
}

void ApplyPendingSprites() {
    for (const PendingSprite& pending : g_pendingSprites) {
        g_workerSprites.push_back(pending);
        Log(0, "sprite '%s' (mod '%s'): handed to the worker (source '%s')",
            pending.name.c_str(), pending.modId.c_str(), pending.source.c_str());
    }
}

void SpriteClearPending() noexcept {
    g_pendingSprites.clear();
    g_workerSprites.clear();
    g_registeredSprites.clear();
}

void SpriteMarkRegistered(const char* name) {
    if (name == nullptr || name[0] == '\0') return;
    for (const std::string& registered : g_registeredSprites) {
        if (registered == name) return;
    }
    g_registeredSprites.emplace_back(name);
}

}  // namespace ck2net_internal
