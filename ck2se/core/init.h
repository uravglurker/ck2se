#pragma once

#include <cstdint>
#include <windows.h>

namespace ck2se {

constexpr uint64_t kExpectedImageSize = 24'236'024ull;
constexpr const char* kExpectedSha256 =
    "a0cc8e92287ac900b0552f5cca20df5acedf4773244923a77b15bcdbe143b13d";
constexpr uint32_t kExpectedGameVersion[4] = {3, 3, 3, 0};

void InitializeCore();

bool IsEnabled();
const char* DisabledReason();

}  // namespace ck2se

extern "C" __declspec(dllexport) void CK2SE_Initialize(void);
extern "C" __declspec(dllexport) int CK2SE_IsEnabled(void);
