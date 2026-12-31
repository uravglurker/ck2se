#include "ck2se_plugin_api.h"

#include "save_hook.h"

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

int g_failures = 0;
int g_checks = 0;

void check(bool condition, const char* what) {
    ++g_checks;
    if (!condition) {
        ++g_failures;
        std::printf("  FAIL  %s\n", what);
    } else {
        std::printf("  ok    %s\n", what);
    }
}

struct Captured {
    std::uint32_t count = 0;
    std::uint32_t event = 0;
    std::uint32_t flags = 0;
    std::int32_t result = 0;
    std::int32_t serial = 0;
    std::uint32_t ironman = 0;
    std::uint64_t world = 0;
    char stream_path[512] = {};
    char save_name[128] = {};
    char write_dir[512] = {};
    char resolved_path[1024] = {};
};

Captured g_captured;

void CopyText(char* out, std::size_t capacity, const char* source) {
    if (capacity == 0) return;
    std::size_t index = 0;
    if (source != nullptr) {
        while (index + 1 < capacity && source[index] != '\0') {
            out[index] = source[index];
            ++index;
        }
    }
    out[index] = '\0';
}

void CaptureListener(const Ck2seSaveEvent* event) {
    if (event == nullptr) return;
    ++g_captured.count;
    g_captured.event = event->event;
    g_captured.flags = event->flags;
    g_captured.result = event->result;
    g_captured.serial = event->serial;
    g_captured.ironman = event->ironman;
    g_captured.world = event->world;
    CopyText(g_captured.stream_path, sizeof(g_captured.stream_path), event->stream_path);
    CopyText(g_captured.save_name, sizeof(g_captured.save_name), event->save_name);
    CopyText(g_captured.write_dir, sizeof(g_captured.write_dir), event->write_dir);
    CopyText(g_captured.resolved_path, sizeof(g_captured.resolved_path), event->resolved_path);
}

void FaultingListener(const Ck2seSaveEvent*) {
    *reinterpret_cast<volatile int*>(static_cast<std::uintptr_t>(1)) = 1;
}

std::uint32_t g_sequence[16] = {};
volatile int g_sequence_count = 0;

void SequenceListener(const Ck2seSaveEvent* event) {
    if (event == nullptr) return;
    if (g_sequence_count < 16) g_sequence[g_sequence_count] = event->event;
    ++g_sequence_count;
}

struct FakeObject {
    std::uint8_t bytes[0x600];
};

FakeObject g_stream;
FakeObject g_save_object;
FakeObject g_console_path_object;
FakeObject g_path_object;
FakeObject g_world;

void PutString(void* object, std::size_t offset, const char* text, bool heap) {
    auto* base = static_cast<std::uint8_t*>(object) + offset;
    const std::size_t length = std::strlen(text);
    std::uint64_t size = length;
    std::uint64_t capacity = 15;
    if (heap) {
        char* data = new char[length + 1];
        std::memcpy(data, text, length + 1);
        std::memcpy(base, &data, sizeof(data));
        capacity = length > 15 ? length : 16;
    } else {
        std::memcpy(base, text, length + 1);
    }
    std::memcpy(base + 0x10, &size, sizeof(size));
    std::memcpy(base + 0x18, &capacity, sizeof(capacity));
}

void SetWorld(std::int32_t serial, std::uint8_t ironman) {
    std::memcpy(g_world.bytes + 0x434, &serial, sizeof(serial));
    g_world.bytes[0x500] = ironman;
}

volatile int g_serialiser_calls = 0;
volatile int g_magic_calls = 0;
volatile int g_save_calls = 0;
volatile int g_console_save_calls = 0;
volatile char g_console_save_result = 1;
volatile int g_load_begin_calls = 0;
volatile int g_load_payload_calls = 0;

__declspec(noinline) std::uint64_t StandInSerialiser(void* stream, void* a2, void* a3,
                                                    void* a4, void* a5, void* a6) {
    ++g_serialiser_calls;
    const std::uint64_t mixed = reinterpret_cast<std::uintptr_t>(stream) ^
                                reinterpret_cast<std::uintptr_t>(a2) ^
                                reinterpret_cast<std::uintptr_t>(a3) ^
                                reinterpret_cast<std::uintptr_t>(a4) ^
                                reinterpret_cast<std::uintptr_t>(a5) ^
                                reinterpret_cast<std::uintptr_t>(a6);
    return (mixed * 2654435761ull) + 0x5AA5ull;
}

__declspec(noinline) std::uint64_t StandInMagic(void* stream, void* a2, void* a3, void* a4) {
    ++g_magic_calls;
    return (reinterpret_cast<std::uintptr_t>(stream) + reinterpret_cast<std::uintptr_t>(a2) +
            reinterpret_cast<std::uintptr_t>(a3) + reinterpret_cast<std::uintptr_t>(a4)) *
           3ull;
}

__declspec(noinline) std::uint32_t StandInSaveCall(void* context, void* save_object, char a3,
                                                   char a4) {
    ++g_save_calls;
    (void)context;
    (void)save_object;
    return static_cast<std::uint32_t>((a3 != 0 ? 1u : 0u) | (a4 != 0 ? 2u : 0u));
}

__declspec(noinline) void StandInLoadBegin(void* world, void* path_object) {
    ++g_load_begin_calls;
    (void)world;
    (void)path_object;
}

__declspec(noinline) void StandInLoadPayload(void* world, void* stream) {
    ++g_load_payload_calls;
    (void)world;
    (void)stream;
}

using SerialiserFn = std::uint64_t (*)(void*, void*, void*, void*, void*, void*);
using MagicFn = std::uint64_t (*)(void*, void*, void*, void*);
using SaveFn = std::uint32_t (*)(void*, void*, char, char);
using ConsoleSaveFn = char (*)(void*, void*, char, char);
using AutoSaveFn = void (*)(void*);
using LoadBeginFn = void (*)(void*, void*);
using LoadPayloadFn = void (*)(void*, void*);

std::uint64_t CallSerialiser(void* stream, std::uintptr_t a2);

std::uint64_t CallSerialiser(void* stream, std::uintptr_t a2) {
    volatile SerialiserFn fn = &StandInSerialiser;
    return fn(stream, reinterpret_cast<void*>(a2), reinterpret_cast<void*>(0x11),
              reinterpret_cast<void*>(0x22), reinterpret_cast<void*>(0x33),
              reinterpret_cast<void*>(0x44));
}

std::uint64_t CallMagic(void* stream, std::uintptr_t a2) {
    volatile MagicFn fn = &StandInMagic;
    return fn(stream, reinterpret_cast<void*>(a2), reinterpret_cast<void*>(0x55),
              reinterpret_cast<void*>(0x66));
}

std::uint32_t CallSave(void* save_object, char a3, char a4) {
    volatile SaveFn fn = &StandInSaveCall;
    return fn(reinterpret_cast<void*>(0x1000), save_object, a3, a4);
}

__declspec(noinline) char StandInConsoleSave(void* context, void* path_object, char a3,
                                             char a4) {
    ++g_console_save_calls;
    (void)context;
    (void)path_object;
    (void)a3;
    (void)a4;
    static int argument = 0;
    (void)CallSerialiser(&g_stream, reinterpret_cast<std::uintptr_t>(&argument));
    return g_console_save_result;
}

char CallConsoleSave(void* path_object, char a3, char a4) {
    volatile ConsoleSaveFn fn = &StandInConsoleSave;
    return fn(reinterpret_cast<void*>(0x2000), path_object, a3, a4);
}

volatile int g_auto_save_calls = 0;
__declspec(noinline) void StandInAutoSave(void* world) {
    ++g_auto_save_calls;
    (void)world;
    static int argument = 0;
    (void)CallSerialiser(&g_stream, reinterpret_cast<std::uintptr_t>(&argument));
}

void CallAutoSave(void* world) {
    volatile AutoSaveFn fn = &StandInAutoSave;
    fn(world);
}

void CallLoadBegin(void* world, void* path_object) {
    volatile LoadBeginFn fn = &StandInLoadBegin;
    fn(world, path_object);
}

void CallLoadPayload(void* world, void* stream) {
    volatile LoadPayloadFn fn = &StandInLoadPayload;
    fn(world, stream);
}

void ResetCapture() {
    g_captured = Captured{};
}

void RunHookedPathTest() {
    std::printf("\n[hook fires with a stand-in path]\n");

    ck2se::SaveHookStopForTests();
    check(!ck2se::SaveHookAddListener(3, "pre-install", &CaptureListener),
          "registering before the hooks are installed is refused");
    check(ck2se::SaveHookListenerCount() == 0,
          "a refused registration stores no listener");

    SetWorld(77, 1);
    void* world_pointer = &g_world;
    PutString(&g_stream, 0x18, "save games/Probe/stand_in.ck2", true);
    PutString(&g_save_object, 0x28, "save games/Probe/named_save.ck2", true);
    PutString(&g_console_path_object, 0x00, "save games/Probe/console_save.ck2", true);
    PutString(&g_path_object, 0x00, "save games/Probe/loaded.ck2", true);

    const std::uint64_t before_serialiser = CallSerialiser(&g_stream, 10);
    const std::uint64_t before_magic = CallMagic(&g_stream, 20);
    const std::uint32_t before_save = CallSave(&g_save_object, 0, 0);
    const char before_console = CallConsoleSave(&g_console_path_object, 0, 1);

    ck2se::SaveHookAddresses addresses{};
    addresses.serialiser = reinterpret_cast<void*>(&StandInSerialiser);
    addresses.magic_serialiser = reinterpret_cast<void*>(&StandInMagic);
    addresses.save_call = reinterpret_cast<void*>(&StandInSaveCall);
    addresses.console_save = reinterpret_cast<void*>(&StandInConsoleSave);
    addresses.auto_save = reinterpret_cast<void*>(&StandInAutoSave);
    addresses.load_begin = reinterpret_cast<void*>(&StandInLoadBegin);
    addresses.load_payload = reinterpret_cast<void*>(&StandInLoadPayload);
    addresses.world_global = &world_pointer;

    check(ck2se::SaveHookStartForTests(addresses, "C:\\stand-in"),
          "install the seven detours on the stand-ins");

    check(CallSerialiser(&g_stream, 10) == before_serialiser,
          "installed with no listener: the target is unchanged");

    check(ck2se::SaveHookAddListener(1, "harness", &CaptureListener),
          "register one listener");
    check(ck2se::SaveHookListenerCount() == 1, "one listener is registered");
    check(!ck2se::SaveHookAddListener(1, "harness", &CaptureListener),
          "the same callback twice is refused");

    ResetCapture();
    g_serialiser_calls = 0;
    const std::uint64_t after_serialiser = CallSerialiser(&g_stream, 10);
    check(after_serialiser == before_serialiser,
          "the serialiser returns exactly what it did unhooked");
    check(g_serialiser_calls == 1, "the serialiser body ran once");
    check(g_captured.count == 1, "the listener saw one event");
    check(g_captured.event == kSaveEvent_Serialiser, "event is the compressed serialiser");
    check(std::strcmp(g_captured.stream_path, "save games/Probe/stand_in.ck2") == 0,
          "the listener receives the game's relative path");
    check(std::strcmp(g_captured.save_name, "stand_in.ck2") == 0,
          "the listener receives the save name");
    check(std::strcmp(g_captured.write_dir, "C:\\stand-in") == 0,
          "the listener receives the stand-in write directory");
    check(std::strcmp(g_captured.resolved_path,
                      "C:\\stand-in/save games/Probe/stand_in.ck2") == 0,
          "the resolved path is write_dir joined with the relative path");
    check(g_captured.world == reinterpret_cast<std::uint64_t>(&g_world),
          "the listener receives the world pointer");
    check(g_captured.serial == 77, "the listener receives world+0x434");
    check(g_captured.ironman == 1, "the listener receives world+0x500");

    ResetCapture();
    const std::uint64_t after_magic = CallMagic(&g_stream, 20);
    check(after_magic == before_magic, "the magic serialiser returns the unhooked value");
    check(g_captured.count == 1 && g_captured.event == kSaveEvent_MagicSerialiser,
          "the magic serialiser emits its own event");

    ResetCapture();
    const std::uint32_t after_save = CallSave(&g_save_object, 0, 0);
    check(after_save == before_save, "the named save returns the unhooked value");
    check(g_captured.count == 1 && g_captured.event == kSaveEvent_Written,
          "the named save emits the post-write event");
    check(g_captured.result == static_cast<std::int32_t>(after_save),
          "the post-write event carries the call's return value");
    check(std::strcmp(g_captured.stream_path, "save games/Probe/named_save.ck2") == 0,
          "the post-write event carries the save object's path");

    check(ck2se::SaveHookAddListener(5, "sequence", &SequenceListener),
          "register the event-order listener");
    ResetCapture();
    g_sequence_count = 0;
    g_console_save_calls = 0;
    g_console_save_result = 1;
    const char after_console = CallConsoleSave(&g_console_path_object, 0, 1);
    check(after_console == before_console,
          "the console save returns the unhooked value");
    check(g_console_save_calls == 1, "the console save body ran once");
    check(g_sequence_count == 2 && g_sequence[0] == kSaveEvent_Serialiser &&
              g_sequence[1] == kSaveEvent_Written,
          "the console save emits the serialiser event before its Written event");
    check(g_captured.event == kSaveEvent_Written,
          "the console save emits the post-write event on return");
    check(g_captured.result == 0,
          "a non-zero console save return maps to success result 0");
    check(std::strcmp(g_captured.stream_path, "save games/Probe/console_save.ck2") == 0,
          "the post-write event carries the console path from param_2 offset 0");
    check(std::strcmp(g_captured.save_name, "console_save.ck2") == 0,
          "the post-write event carries the console save name");

    ResetCapture();
    g_sequence_count = 0;
    g_console_save_result = 0;
    const char failed_console = CallConsoleSave(&g_console_path_object, 0, 1);
    check(failed_console == 0, "the console save returns the stand-in failure value");
    check(g_sequence_count == 2 && g_sequence[0] == kSaveEvent_Serialiser &&
              g_sequence[1] == kSaveEvent_Written,
          "a failed console save still emits the serialiser event before Written");
    check(g_captured.event == kSaveEvent_Written && g_captured.result == 6,
          "a zero console save return maps to write-failure result 6");
    check(std::strcmp(g_captured.stream_path, "save games/Probe/console_save.ck2") == 0,
          "a failed console save event still carries the path");
    g_console_save_result = 1;

    ResetCapture();
    CallLoadBegin(&g_world, &g_path_object);
    check(g_captured.count == 1 && g_captured.event == kSaveEvent_LoadBegin,
          "the load entry emits its event");
    check(std::strcmp(g_captured.stream_path, "save games/Probe/loaded.ck2") == 0,
          "the load entry receives the load path");
    check(std::strcmp(g_captured.save_name, "loaded.ck2") == 0,
          "the load entry receives the save name");
    check(g_captured.serial == 77, "the load entry reads the serial before the load");

    SetWorld(0, 1);  // the loader zeroes the counter
    ResetCapture();
    CallLoadPayload(&g_world, &g_stream);
    check(g_captured.count == 1 && g_captured.event == kSaveEvent_LoadEnd,
          "the payload return emits its event");
    check(g_captured.serial == 0, "the payload return reads the serial after the load");
    check(std::strcmp(g_captured.stream_path, "save games/Probe/loaded.ck2") == 0,
          "the payload return keeps the path the load entry saw");

    SetWorld(9, 0);
    PutString(&g_stream, 0x18, "save games/autosave.ck2", true);
    ResetCapture();
    g_auto_save_calls = 0;
    CallAutoSave(&g_world);
    check(g_auto_save_calls == 1, "the autosave body ran once");
    check(g_captured.event == kSaveEvent_AutoWritten,
          "the autosave body emits its post-write event on return");
    check(std::strcmp(g_captured.stream_path, "save games/autosave.ck2") == 0,
          "the post-write event carries the serialiser's path");
    check(std::strcmp(g_captured.save_name, "autosave.ck2") == 0,
          "the post-write event carries the save name");
    check(g_captured.serial == 9, "the post-write event reads the world serial");

    ck2se::SaveHookStopForTests();
}

void RunDeclinedTest() {
    std::printf("\n[a declined hook still runs the trampoline]\n");

    SetWorld(5, 0);
    PutString(&g_stream, 0x18, "save games/Probe/declined.ck2", true);

    ck2se::SaveHookAddresses addresses{};
    addresses.serialiser = reinterpret_cast<void*>(&StandInSerialiser);
    addresses.save_call = reinterpret_cast<void*>(&StandInSaveCall);
    addresses.world_global = &g_world;

    check(ck2se::SaveHookStartForTests(addresses, ""),
          "install on the stand-ins with no write directory");

    const std::uint64_t before = CallSerialiser(&g_stream, 30);

    ResetCapture();
    ck2se::SaveHookAddListener(2, "harness", &FaultingListener);
    ck2se::SaveHookAddListener(2, "harness", &CaptureListener);
    g_serialiser_calls = 0;
    const std::uint64_t after = CallSerialiser(&g_stream, 30);
    check(after == before, "a faulting listener does not change the return value");
    check(g_serialiser_calls == 1, "the trampoline still ran the original body");
    check(g_captured.count == 1,
          "a faulting listener is contained and the next listener still runs");
    check((g_captured.flags & kSaveFlag_NoWriteDir) != 0,
          "an empty write directory sets the NoWriteDir flag");
    check(std::strcmp(g_captured.resolved_path, "save games/Probe/declined.ck2") == 0,
          "with no write directory the resolved path is the relative path");

    ResetCapture();
    ck2se::SaveHookRemoveListeners(2);
    check(ck2se::SaveHookListenerCount() == 0, "removing the listeners leaves none");
    const std::uint64_t unlistened = CallSerialiser(&g_stream, 30);
    check(unlistened == before, "with no listener the target is byte-for-byte unchanged");
    check(g_captured.count == 0, "with no listener no event is emitted");

    ck2se::SaveHookStopForTests();
}

void RunFaultFallbackTest() {
    std::printf("\n[faults in SaveHook reads take the local fallback]\n");

    ck2se::SaveHookStopForTests();
    SetWorld(55, 1);
    PutString(&g_stream, 0x18, "save games/Probe/fault.ck2", true);
    PutString(&g_save_object, 0x28, "save games/Probe/named_fault.ck2", true);
    void* bad_stream = reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x1000));
    const std::uint64_t bad_stream_expected = CallSerialiser(bad_stream, 70);
    const std::uint64_t valid_stream_expected = CallSerialiser(&g_stream, 71);

    void* world_slot = &g_world;
    ck2se::SaveHookAddresses addresses{};
    addresses.serialiser = reinterpret_cast<void*>(&StandInSerialiser);
    addresses.save_call = reinterpret_cast<void*>(&StandInSaveCall);
    addresses.world_global = &world_slot;
    check(ck2se::SaveHookStartForTests(addresses, "C:\\stand-in"),
          "install on the stand-ins for the fault-fallback checks");
    check(ck2se::SaveHookAddListener(4, "harness", &CaptureListener),
          "register the capture listener for the fault-fallback checks");

    ResetCapture();
    g_serialiser_calls = 0;
    const std::uint64_t bad_stream_result = CallSerialiser(bad_stream, 70);
    check(bad_stream_result == bad_stream_expected,
          "an unreadable stream path still returns the original result");
    check(g_serialiser_calls == 1,
          "an unreadable stream path still runs the original body once");
    check(g_captured.count == 1 && g_captured.event == kSaveEvent_Serialiser,
          "an unreadable stream path still emits the event");
    check((g_captured.flags & kSaveFlag_PathUnreadable) != 0,
          "an unreadable stream path sets PathUnreadable");
    check(g_captured.stream_path[0] == '\0',
          "an unreadable stream path reports an empty path");
    check(g_captured.serial == 55 && g_captured.ironman == 1,
          "the world is still read after the path fallback");

    world_slot = reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x20));
    ResetCapture();
    g_serialiser_calls = 0;
    const std::uint64_t bad_world_result = CallSerialiser(&g_stream, 71);
    check(bad_world_result == valid_stream_expected,
          "a faulting world read still returns the original result");
    check(g_serialiser_calls == 1,
          "a faulting world read still runs the original body once");
    check(g_captured.count == 1 && g_captured.event == kSaveEvent_Serialiser,
          "a faulting world read still emits the event");
    check(g_captured.world == 0x20,
          "a faulting world read still reports the world pointer");
    check(g_captured.serial == 0 && g_captured.ironman == 0,
          "a faulting world read falls back to zero serial and ironman");
    check((g_captured.flags & kSaveFlag_SerialUnreadable) != 0 &&
              (g_captured.flags & kSaveFlag_WorldUnreadable) == 0,
          "a faulting world read sets SerialUnreadable only");
    check(std::strcmp(g_captured.stream_path, "save games/Probe/fault.ck2") == 0,
          "the stream path survives a faulting world read");

    ck2se::SaveHookStopForTests();
    addresses.world_global = reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x1000));
    check(ck2se::SaveHookStartForTests(addresses, "C:\\stand-in"),
          "reinstall with an unreadable world-global address");
    check(ck2se::SaveHookAddListener(4, "harness", &CaptureListener),
          "register the capture listener again");

    ResetCapture();
    g_serialiser_calls = 0;
    const std::uint64_t bad_global_result = CallSerialiser(&g_stream, 71);
    check(bad_global_result == valid_stream_expected,
          "a faulting world-global read still returns the original result");
    check(g_serialiser_calls == 1,
          "a faulting world-global read still runs the serialiser body once");
    check(g_captured.count == 1 && g_captured.event == kSaveEvent_Serialiser,
          "a faulting world-global read still emits the event");
    check(g_captured.world == 0,
          "a faulting world-global read reports no world pointer");
    check((g_captured.flags &
           (kSaveFlag_WorldUnreadable | kSaveFlag_SerialUnreadable)) ==
              (kSaveFlag_WorldUnreadable | kSaveFlag_SerialUnreadable),
          "a faulting world-global read sets both unreadable flags");

    ResetCapture();
    g_save_calls = 0;
    const std::uint32_t bad_global_save = CallSave(&g_save_object, 1, 0);
    check(bad_global_save == 1,
          "a faulting world-global read after a named save keeps its result");
    check(g_save_calls == 1,
          "a faulting world-global read after a named save is not re-run");
    check(g_captured.count == 1 && g_captured.event == kSaveEvent_Written,
          "a faulting world-global read after a named save still emits the event");
    check(g_captured.result == 1 && g_captured.world == 0,
          "the post-write event keeps the result and the null world fallback");

    ck2se::SaveHookStopForTests();
}

void RunRefusedInstallTest() {
    std::printf("\n[a refused install patches nothing]\n");

    std::uint8_t saved[32];
    std::memcpy(saved, reinterpret_cast<const void*>(&StandInSerialiser), sizeof(saved));
    const std::uint64_t before = CallSerialiser(&g_stream, 40);

    check(!ck2se::SaveHookStart(), "install-by-id without a resolver is refused");
    check(std::strstr(ck2se::SaveHookLastError(), "refused") != nullptr,
          "the refusal names the reason");

    check(std::memcmp(saved, reinterpret_cast<const void*>(&StandInSerialiser),
                      sizeof(saved)) == 0,
          "a refused install leaves the target byte-for-byte unchanged");
    check(CallSerialiser(&g_stream, 40) == before,
          "a refused install leaves the target's result unchanged");
}

}  // namespace

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    std::printf("save/load hook surface harness\n");
    RunHookedPathTest();
    RunDeclinedTest();
    RunFaultFallbackTest();
    RunRefusedInstallTest();

    std::printf("\n%d checks, %d failure(s)\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
