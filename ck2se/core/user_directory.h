// One answer to "where is the CK2 user directory?"; the resolver is the only writer.
#pragma once

#include <cstdint>
#include <string>

namespace ck2se {

enum class UserDirSource {
    None = 0,
    Game,         // the value the game published after its own resolution
    Override,     // CK2SE_MOD_DIR, a test override for the mod directory only
    CommandLine,  // -userdir= (fallback before the game has resolved it)
    UserDirFile,  // userdir.txt next to CK2game.exe (fallback)
    Documents,    // the real Documents known folder + Paradox Interactive\Crusader Kings II
};

const char* UserDirSourceName(UserDirSource source) noexcept;

struct UserDirResolution {
    std::wstring path;
    UserDirSource source = UserDirSource::None;
};

using GameUserDirectoryFn = bool (*)(std::wstring& out);

void SetGameUserDirectoryProvider(GameUserDirectoryFn provider);

// Must be called early: the game later replaces the same global with the mod mount.
void StartGameUserDirectoryCapture();

UserDirResolution ResolveUserDirectory();
// Computes the current resolution without caching it (used before the core log opens).
UserDirResolution PeekUserDirectory();
UserDirResolution ResolveModDirectory();

bool ResolvedUserDirectoryIfKnown(std::wstring& out);

bool WaitForGameUserDirectory(std::uint32_t timeoutMs);

bool ReadHostUserDirectory(std::wstring& out);

// The engine's live active user directory (mods' user_dir included): reads the published global
// at 0x1855808 fresh on the calling thread and answers false unless it is an existing directory.
// Before the app builds its mod mount this is the base user dir; call on the game thread after.
bool ResolveActiveUserDirectory(std::wstring& out);

bool ReadHostUserDirectoryAtRvaForTests(std::uintptr_t rva, bool requireDirectory,
                                        std::wstring& out);

void SetUserDirectoryTestGameDirectory(const std::wstring& directory);
void SetUserDirectoryTestCommandLine(const std::wstring& commandLine);
void ResetUserDirectoryForTests();

}  // namespace ck2se
