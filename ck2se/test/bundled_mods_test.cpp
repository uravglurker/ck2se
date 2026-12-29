// CK2SE_EnabledNetFolders: bundled mods (mods\<id>\ck2se\net beside the binary) are listed
// before enabled CK2 mod folders, in case-insensitive name order.
#include "plugin_loader.h"

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

int g_checks = 0;
int g_failures = 0;

void Check(bool condition, const char* description) {
    ++g_checks;
    if (condition) {
        std::printf("PASS %s\n", description);
    } else {
        ++g_failures;
        std::printf("FAIL %s\n", description);
    }
}

std::wstring ModuleDir() {
    wchar_t path[MAX_PATH * 4];
    const DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH * 4);
    if (length == 0 || length >= MAX_PATH * 4) return std::wstring();
    std::wstring out(path, length);
    return out.substr(0, out.find_last_of(L"\\/"));
}

std::string Utf8(const std::wstring& text) {
    if (text.empty()) return std::string();
    const int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
                                         nullptr, 0, nullptr, nullptr);
    if (size <= 0) return std::string();
    std::string out(static_cast<std::size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), size,
                        nullptr, nullptr);
    return out;
}

void WriteText(const std::filesystem::path& path, const char* text) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file << text;
}

std::vector<std::string> NetFolders(const std::wstring& coreDirectory) {
    std::vector<std::string> folders;
    const std::size_t required = ck2se::EnabledNetFoldersFor(coreDirectory, nullptr, 0);
    if (required == 0) return folders;
    std::vector<char> buffer(required);
    ck2se::EnabledNetFoldersFor(coreDirectory, buffer.data(), buffer.size());
    for (const char* at = buffer.data(); *at != '\0'; at += std::strlen(at) + 1) {
        folders.emplace_back(at);
    }
    return folders;
}

bool EndsWith(const std::string& text, const std::string& suffix) {
    return text.size() >= suffix.size() &&
           text.compare(text.size() - suffix.size(), suffix.size(), suffix) == 0;
}

}  // namespace

int main() {
    // A private fixture directory: the test never touches the shared test output folder
    // (tests\mods holds the ck2net plugin harness fixture mods).
    const std::filesystem::path fixture =
        std::filesystem::path(ModuleDir()) / L"bundled_mods_fixture";
    const std::filesystem::path root = fixture / L"mods";
    const std::filesystem::path fakeUser = root / L"fakeuser";
    const std::filesystem::path modBase = fakeUser / L"mod";
    std::error_code ec;
    std::filesystem::remove_all(fixture, ec);
    std::filesystem::create_directories(fixture);

    // Bundled mods: one with a net folder, one without, one named so sort order is provable.
    std::filesystem::create_directories(root / L"BundleB" / L"ck2se" / L"net");
    std::filesystem::create_directories(root / L"bundlea" / L"ck2se" / L"net");
    std::filesystem::create_directories(root / L"nonet" / L"ck2se" / L"plugins");
    WriteText(root / L"loose.txt", "not a mod folder");

    // One enabled CK2 mod folder, so the bundled-before-mod order is visible.
    std::filesystem::create_directories(modBase / L"GoodMod" / L"ck2se" / L"net");
    WriteText(modBase / L"GoodMod.mod", "name = \"Good Mod\"\npath = \"mod/GoodMod\"\n");

    SetEnvironmentVariableW(L"CK2SE_MOD_DIR", modBase.c_str());
    SetEnvironmentVariableW(L"CK2SE_MODS", L"mod/GoodMod.mod");

    const std::string core = Utf8(fixture.wstring());
    const std::wstring coreWide = fixture.wstring();
    const std::vector<std::string> folders = NetFolders(coreWide);

    Check(folders.size() == 3, "two bundled net folders and one enabled mod net folder");
    if (folders.size() == 3) {
        Check(folders[0] == core + "\\mods\\bundlea\\ck2se\\net",
              "bundled mods come first, sorted case-insensitively (bundlea before BundleB)");
        Check(folders[1] == core + "\\mods\\BundleB\\ck2se\\net", "BundleB follows bundlea");
        Check(EndsWith(folders[2], "\\mod\\GoodMod\\ck2se\\net"),
              "enabled CK2 mod folders follow bundled mods");
    }

    // A missing net folder is skipped rather than listed.
    Check(!std::any_of(folders.begin(), folders.end(),
                       [](const std::string& f) { return f.find("nonet") != std::string::npos; }),
          "a bundled mod without ck2se\\net is skipped");

    // Without bundled folders the mod folder still lists.
    std::filesystem::remove_all(root / L"BundleB", ec);
    std::filesystem::remove_all(root / L"bundlea", ec);
    const std::vector<std::string> remaining = NetFolders(coreWide);
    Check(remaining.size() == 1 && EndsWith(remaining[0], "\\mod\\GoodMod\\ck2se\\net"),
          "an enabled mod folder is listed without bundled mods");

    const std::vector<std::wstring> bundled = ck2se::BundledNetFoldersIn(coreWide);
    Check(bundled.empty(), "BundledNetFoldersIn reports no folders when mods\\ has no net folders");

    std::filesystem::remove_all(fixture, ec);
    SetEnvironmentVariableW(L"CK2SE_MOD_DIR", nullptr);
    SetEnvironmentVariableW(L"CK2SE_MODS", nullptr);

    std::printf("\n%d/%d checks passed\n", g_checks - g_failures, g_checks);
    return g_failures == 0 ? 0 : 1;
}
