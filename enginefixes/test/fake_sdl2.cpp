// Minimal SDL2.dll stand-in for enginefixes_plugin_test: exposes the two
// window queries the resize sampler resolves from SDL2.dll.
#include <windows.h>

namespace {
int g_width = 2560;
int g_height = 1080;
int g_minWidth = 0;
int g_minHeight = 0;
int g_posX = 0;
int g_posY = 0;
int g_setSizeCalls = 0;
int g_setPositionCalls = 0;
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

__declspec(dllexport) void SDL_SetWindowSize(void* window, int width, int height) {
    (void)window;
    g_width = width;
    g_height = height;
    ++g_setSizeCalls;
}

__declspec(dllexport) void SDL_SetWindowPosition(void* window, int x, int y) {
    (void)window;
    g_posX = x;
    g_posY = y;
    ++g_setPositionCalls;
}

__declspec(dllexport) void FakeSdlGetPosition(int* x, int* y) {
    if (x != nullptr) *x = g_posX;
    if (y != nullptr) *y = g_posY;
}

__declspec(dllexport) void FakeSdlGetCounters(int* setSizeCalls, int* setPositionCalls) {
    if (setSizeCalls != nullptr) *setSizeCalls = g_setSizeCalls;
    if (setPositionCalls != nullptr) *setPositionCalls = g_setPositionCalls;
}

__declspec(dllexport) void FakeSdlResetCounters() {
    g_setSizeCalls = 0;
    g_setPositionCalls = 0;
}

}  // extern "C"
