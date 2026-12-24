// POST /game/console: runs one console line through the engine's own console command executor on
// the game thread.
#include "ck2net_internal.h"
#include "ck2net_character_internal.h"

namespace ck2net_internal {

namespace {

enum ConsoleStatus : unsigned char {
    kConsoleRan = 0,
    kConsoleLauncher = 1,
    kConsoleMainMenu = 2,
    kConsolePhaseUnknown = 3,
    kConsoleRejected = 4,
    kConsoleEngineUnavailable = 5,
    kConsoleFaulted = 6,
    kConsoleInvalidRequest = 7,
    kConsoleBufferTooSmall = 8,
};

constexpr std::size_t kMaxConsoleCommandBytes = 512;
constexpr std::size_t kMaxConsoleResultBytes = 1u << 20;
// 0x140665DA1: the idler ctor stores the console window object at idler+0x6600 (0x140661910#L2573,
// field 0xcc0); the window holds its command table at +0x88 (0x1403CA3E0 stores it, 0x140665DC3
// reads it).
constexpr std::size_t kIdlerConsoleWindowOffset = 0x6600;
constexpr std::size_t kConsoleWindowCommandTableOffset = 0x88;
constexpr std::size_t kMsStringSizeOffset = 0x10;
constexpr std::size_t kMsStringCapacityOffset = 0x18;
constexpr std::size_t kMsStringSmallCapacity = 0x0f;
constexpr std::size_t kMsStringBytes = 0x20;
constexpr std::size_t kConsoleResultBytes = 0x28;

bool ReadPointerAt(const void* base, std::size_t offset, void*& out) noexcept {
    out = nullptr;
    if (base == nullptr) return false;
    __try {
        out = *reinterpret_cast<void* const*>(static_cast<const unsigned char*>(base) + offset);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// FUN_1403F1050(commandTable, result, commandContext, humanRecord, args, runDirect): the engine
// console executor the console window (0x1403CB460) and the broadcast command (0x14079C630) call.
// r8 is handed to the command handler as its second argument; r9 is the human record whose +0x40
// soft ref the multiplayer gate resolves and the console window passes the same record for both.
// The result block is a bool plus an MSVC std::string. runDirect 0 is the console window's own
// call: kind-0/1 commands run in place, kind-2 commands are queued as server_console_command.
using ConsoleExecuteFn = void* (__cdecl*)(void*, void*, void*, void*, const void*, char);

bool CallStringFree(void* freeFn, void* text, void* buffer, std::size_t size) noexcept {
    __try {
        auto fn = reinterpret_cast<void(__cdecl*)(void*, void*, std::size_t)>(freeFn);
        fn(text, buffer, size);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void* CallHumanRecord(void* fn, void* world) noexcept {
    void* record = nullptr;
    __try {
        record = reinterpret_cast<void*(__cdecl*)(void*)>(fn)(world);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        record = nullptr;
    }
    return record;
}

bool CallConsoleExecute(void* fn, void* table, void* result, void* record,
                        const void* args) noexcept {
    __try {
        reinterpret_cast<ConsoleExecuteFn>(fn)(table, result, record, record, args, 0);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool CopyBytesAt(const void* base, std::size_t offset, void* out, std::size_t length) noexcept {
    if (base == nullptr || out == nullptr) return false;
    __try {
        std::memcpy(out, static_cast<const unsigned char*>(base) + offset, length);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// Reads one MSVC std::string at base+offset as Windows-1252 bytes and converts it to UTF-8;
// empty answers "". A fault, an impossible size/capacity or a missing heap pointer fails closed.
bool ReadMsString(const void* base, std::size_t offset, std::string& out) {
    out.clear();
    if (base == nullptr) return false;
    unsigned char text[kMsStringBytes] = {};
    if (!CopyBytesAt(base, offset, text, sizeof(text))) return false;
    std::uint64_t size = 0;
    std::uint64_t capacity = 0;
    std::memcpy(&size, text + kMsStringSizeOffset, sizeof(size));
    std::memcpy(&capacity, text + kMsStringCapacityOffset, sizeof(capacity));
    if (size > kMaxConsoleResultBytes || capacity > kMaxConsoleResultBytes || size > capacity)
        return false;
    const char* data = nullptr;
    if (capacity > kMsStringSmallCapacity) {
        void* heap = nullptr;
        std::memcpy(&heap, text, sizeof(heap));
        if (heap == nullptr) return size == 0;
        data = static_cast<const char*>(heap);
    } else {
        data = reinterpret_cast<const char*>(text);
    }
    if (size == 0) return true;
    try {
        std::string raw(static_cast<std::size_t>(size), '\0');
        if (!CopyBytesAt(data, 0, raw.data(), raw.size())) return false;
        int wideLength = MultiByteToWideChar(1252, 0, raw.data(), static_cast<int>(raw.size()),
                                             nullptr, 0);
        if (wideLength <= 0) {
            out = raw;
            return true;
        }
        std::wstring wide(static_cast<std::size_t>(wideLength), L'\0');
        wideLength = MultiByteToWideChar(1252, 0, raw.data(), static_cast<int>(raw.size()),
                                         wide.data(), wideLength);
        if (wideLength <= 0) {
            out = raw;
            return true;
        }
        const int bytes = WideCharToMultiByte(CP_UTF8, 0, wide.data(), wideLength, nullptr, 0,
                                              nullptr, nullptr);
        if (bytes <= 0) {
            out = raw;
            return true;
        }
        out.resize(static_cast<std::size_t>(bytes));
        WideCharToMultiByte(CP_UTF8, 0, wide.data(), wideLength, out.data(), bytes, nullptr,
                            nullptr);
        return true;
    } catch (...) {
        out.clear();
        return false;
    }
}

void CopyLabel(const char* command, char* out, std::size_t capacity) noexcept {
    out[0] = '\0';
    if (command == nullptr || capacity < 4) return;
    std::size_t length = std::strlen(command);
    std::size_t limit = capacity - 4;
    bool clipped = false;
    if (length > limit) {
        length = limit;
        clipped = true;
    }
    for (std::size_t index = 0; index < length; ++index) out[index] = command[index];
    out[length] = '\0';
    if (clipped) {
        out[length] = '.';
        out[length + 1] = '.';
        out[length + 2] = '.';
        out[length + 3] = '\0';
    }
}

// The engine's own splitter 0x140D5D0A0: every delimiter byte ends a token and the remainder after
// the last delimiter is the last token; a repeated or trailing space yields an empty token.
std::size_t SplitCommand(const char* command, std::size_t length, std::size_t* starts,
                         std::size_t* lengths) noexcept {
    std::size_t count = 0;
    std::size_t start = 0;
    for (std::size_t index = 0; index < length; ++index) {
        if (command[index] != ' ') continue;
        starts[count] = start;
        lengths[count] = index - start;
        ++count;
        start = index + 1;
    }
    starts[count] = start;
    lengths[count] = length - start;
    return count + 1;
}

unsigned char CopyOutput(const std::string& text, char* outputUtf8, int outputCapacity,
                         int* outOutputBytes) {
    if (outOutputBytes != nullptr) *outOutputBytes = 0;
    if (outputUtf8 != nullptr && outputCapacity > 0) outputUtf8[0] = '\0';
    const int required = static_cast<int>(text.size());
    if (outOutputBytes != nullptr) *outOutputBytes = required;
    if (outputUtf8 == nullptr || outputCapacity < required + 1) return kConsoleBufferTooSmall;
    if (required > 0) std::memcpy(outputUtf8, text.data(), static_cast<std::size_t>(required));
    outputUtf8[required] = '\0';
    return kConsoleRan;
}

}  // namespace

unsigned char __cdecl ConsoleCommand(const char* commandUtf8, char* outputUtf8,
                                     int outputCapacity, int* outOutputBytes) {
    if (outOutputBytes != nullptr) *outOutputBytes = 0;
    if (outputUtf8 != nullptr && outputCapacity > 0) outputUtf8[0] = '\0';
    if (commandUtf8 == nullptr || commandUtf8[0] == '\0') return kConsoleInvalidRequest;
    const std::size_t commandLength = std::strlen(commandUtf8);
    if (commandLength > kMaxConsoleCommandBytes) return kConsoleInvalidRequest;
    if (outputCapacity < 0 || (outputUtf8 == nullptr && outputCapacity != 0))
        return kConsoleInvalidRequest;

    void* world = nullptr;
    void* idler = nullptr;
    const int phase = ck2net::SessionWorldIdlerRead(&world, &idler);
    if (phase == 1) return kConsoleLauncher;
    if (phase == 2) return kConsoleMainMenu;
    if (phase != 3) return kConsolePhaseUnknown;

    char label[128];
    CopyLabel(commandUtf8, label, sizeof(label));
    void* consoleWindow = nullptr;
    if (!ReadPointerAt(idler, kIdlerConsoleWindowOffset, consoleWindow) ||
        consoleWindow == nullptr) {
        Log(2, "console: the console window is not in this session - 503");
        return kConsoleEngineUnavailable;
    }
    void* table = nullptr;
    if (!ReadPointerAt(consoleWindow, kConsoleWindowCommandTableOffset, table) ||
        table == nullptr) {
        Log(2, "console: the console window has no command table - 503");
        return kConsoleEngineUnavailable;
    }
    void* execute = ck2net::character_host::g_engine.consoleExecute;
    void* vectorFree = ck2net::character_host::g_engine.vectorFree;
    void* recordLocal = ck2net::character_host::g_engine.humanRecordLocal;
    if (execute == nullptr || vectorFree == nullptr || recordLocal == nullptr) {
        Log(2, "console: the console executor is not wired in this load - 503");
        return kConsoleEngineUnavailable;
    }
    void* record = CallHumanRecord(recordLocal, world);
    if (record == nullptr) {
        Log(2, "console: the local human record is unavailable - 503");
        return kConsoleEngineUnavailable;
    }

    std::size_t starts[kMaxConsoleCommandBytes + 1] = {};
    std::size_t lengths[kMaxConsoleCommandBytes + 1] = {};
    const std::size_t tokenCount = SplitCommand(commandUtf8, commandLength, starts, lengths);
    static_assert(sizeof(std::string) == kMsStringBytes,
                  "the engine's argument vector is an array of 0x20-byte std::string entries");
    std::vector<std::string> tokens;
    tokens.reserve(tokenCount);
    for (std::size_t index = 0; index < tokenCount; ++index) {
        tokens.emplace_back(commandUtf8 + starts[index], lengths[index]);
    }
    void* arguments[3] = {tokens.data(), tokens.data() + tokens.size(),
                          tokens.data() + tokens.size()};
    alignas(8) unsigned char result[kConsoleResultBytes] = {};
    const bool executed = CallConsoleExecute(execute, table, result, record, arguments);
    if (!executed) {
        Log(2, "console: the console executor faulted - 503");
        return kConsoleFaulted;
    }
    const bool engineOk = result[0] != 0;
    std::string utf8;
    const bool textRead = ReadMsString(result, 8, utf8);
    void* resultHeap = nullptr;
    std::size_t resultCapacity = 0;
    std::memcpy(&resultCapacity, result + 8 + kMsStringCapacityOffset, sizeof(resultCapacity));
    if (resultCapacity > kMsStringSmallCapacity) {
        std::memcpy(&resultHeap, result + 8, sizeof(resultHeap));
    }
    if (resultHeap != nullptr && resultCapacity <= kMaxConsoleResultBytes)
        CallStringFree(vectorFree, result + 8, resultHeap, resultCapacity + 1);
    if (!textRead) {
        Log(2, "console: the engine result text was unreadable - 503");
        return kConsoleFaulted;
    }

    // kConsoleBufferTooSmall means the engine line already ran once and its text did not fit;
    // *outOutputBytes carries the required size. Callers must not retry by calling back in with a
    // larger buffer: that would execute the command a second time (the host passes its full 64 KiB
    // cap on the single call and maps 8 to 503).
    const unsigned char status = CopyOutput(utf8, outputUtf8, outputCapacity, outOutputBytes);
    if (status == kConsoleBufferTooSmall) return kConsoleBufferTooSmall;
    if (engineOk) {
        Log(0, "console: ran '%s' -> engine ok (%d byte output)", label,
            static_cast<int>(utf8.size()));
        return kConsoleRan;
    }
    Log(1, "console: the engine rejected '%s': %s - 200", label,
        utf8.empty() ? "(no text)" : utf8.c_str());
    return kConsoleRejected;
}

}  // namespace ck2net_internal
