// Compiles and links the pinned WebView2 SDK and the Windows SDK C++/WinRT headers so
// the build verifies both dependencies without starting the browser. Kept in the
// image by the /INCLUDE link option; no code here runs at plugin load.
#include <windows.h>
#include <objbase.h>

#include <WebView2.h>
#include <winrt/base.h>

extern "C" HRESULT Ck2ui_CreateWebView2Environment(
    const wchar_t* userDataFolder,
    ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler* completedHandler) {
    return CreateCoreWebView2EnvironmentWithOptions(nullptr, userDataFolder, nullptr,
                                                    completedHandler);
}

// Same build-time check for the Windows SDK C++/WinRT headers; no WinRT activation.
extern "C" std::uint32_t Ck2ui_WinRtHeaderProbe() {
    const winrt::hstring label(L"CK2UI");
    return static_cast<std::uint32_t>(label.size());
}
