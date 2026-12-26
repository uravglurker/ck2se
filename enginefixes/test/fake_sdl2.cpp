// Minimal SDL2.dll stand-in for enginefixes_plugin_test: exposes the two
// window queries the resize sampler resolves from SDL2.dll.
#include <windows.h>

namespace {
int g_width = 2560;
int g_height = 1080;
int g_minWidth = 0;
int g_minHeight = 0;
}  // namespace

extern "C" {

__declspec(dllexport) void FakeSdlSetSize(int width, int height) {
    g_width = width;
    g_height = height;
}

__declspec(dllexport) void FakeSdlGetSize(int* width, int* height) {
    if (width != nullptr) *width = g_width;
    if (height != nullptr) *height = g_height;
}

__declspec(dllexport) void FakeSdlGetMinimumSize(int* width, int* height) {
    if (width != nullptr) *width = g_minWidth;
    if (height != nullptr) *height = g_minHeight;
}

__declspec(dllexport) void SDL_GetWindowSize(void* window, int* width, int* height) {
    (void)window;
    if (width != nullptr) *width = g_width;
    if (height != nullptr) *height = g_height;
}

__declspec(dllexport) void SDL_SetWindowMinimumSize(void* window, int width, int height) {
    (void)window;
    g_minWidth = width;
    g_minHeight = height;
}

}  // extern "C"
