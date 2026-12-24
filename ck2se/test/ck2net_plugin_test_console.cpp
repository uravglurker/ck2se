// The POST /game/console seam: the engine console executor stand-in, the command table at
// idler+0x6600 -> window+0x88, the token vector and the result block handling.
#include "ck2net_plugin_test_fixture.h"
#include "ck2net_plugin_test_managed_host.h"

namespace ck2net_test {

namespace {

struct StandInConsoleCall {
    void* table = nullptr;
    void* commandContext = nullptr;
    void* humanRecord = nullptr;
    char runDirect = 0;
    std::vector<std::string> tokens;
};

StandInConsoleCall g_consoleCall;
int g_consoleExecuteCalls = 0;
bool g_consoleExecuteFault = false;
bool g_consoleAnswerOk = true;
std::string g_consoleAnswerText = "ok";
int g_consoleFreed = 0;
int g_consoleResultShape = 0;  // 1 corrupt size > capacity, 2 heap pointer that faults on read
void* g_consoleFakeHeap = nullptr;

}  // namespace

int g_consoleRecordCalls = 0;
void* g_consoleRecordWorld = nullptr;
void* g_consoleRecordAnswer = nullptr;

void* __cdecl StandInConsoleRecordLocal(void* world) {
    ++g_consoleRecordCalls;
    g_consoleRecordWorld = world;
    return g_consoleRecordAnswer;
}

void __cdecl StandInStringFree(void* /*text*/, void* buffer, std::size_t /*size*/) {
    if (buffer == nullptr) return;
    ++g_consoleFreed;
    if (buffer == g_consoleFakeHeap) return;
    ::operator delete(buffer);
}

// FUN_1403F1050(table, result, commandContext, humanRecord, args, runDirect): the harness reads
// the token vector the plugin built, then writes the 0x28-byte result block (bool + std::string).
void* __cdecl StandInConsoleExecute(void* table, void* result, void* commandContext,
                                    void* humanRecord, const void* args, char runDirect) {
    ++g_consoleExecuteCalls;
    g_consoleCall.table = table;
    g_consoleCall.commandContext = commandContext;
    g_consoleCall.humanRecord = humanRecord;
    g_consoleCall.runDirect = runDirect;
    g_consoleCall.tokens.clear();
    if (args != nullptr) {
        const unsigned char* begin =
            *reinterpret_cast<const unsigned char* const*>(args);
        const unsigned char* end =
            *(reinterpret_cast<const unsigned char* const*>(args) + 1);
        for (const unsigned char* at = begin; at < end; at += 0x20) {
            const std::string* token = reinterpret_cast<const std::string*>(at);
            g_consoleCall.tokens.push_back(*token);
        }
    }
    if (g_consoleExecuteFault) *reinterpret_cast<volatile int*>(16) = 1;
    unsigned char* field = static_cast<unsigned char*>(result) + 8;
    if (g_consoleResultShape == 2) {
        std::memset(field, 0, 0x20);
        void* bad = reinterpret_cast<void*>(0x10);
        const std::uint64_t size = 4;
        const std::uint64_t capacity = 0x20;
        std::memcpy(field, &bad, sizeof(bad));
        std::memcpy(field + 0x10, &size, sizeof(size));
        std::memcpy(field + 0x18, &capacity, sizeof(capacity));
    } else {
        new (field) std::string(g_consoleAnswerText);
        if (g_consoleResultShape == 1) {
            std::uint64_t capacity = 0;
            std::memcpy(&capacity, field + 0x18, sizeof(capacity));
            const std::uint64_t badSize = capacity + 1;
            std::memcpy(field + 0x10, &badSize, sizeof(badSize));
        }
    }
    *static_cast<unsigned char*>(result) = g_consoleAnswerOk ? 1 : 0;
    return result;
}

void ManagedHost::ConsolePath() {
    std::printf("\n[console route: one console line through the engine executor]\n");

    Check(consoleCommand != nullptr, "the console seam is exported");
    if (consoleCommand == nullptr) return;

    void* savedWorld = g_worldCell;
    void* savedIdler = g_idlerCell;
    alignas(16) unsigned char world[0x80] = {};
    alignas(16) unsigned char idler[0x6610] = {};
    alignas(16) unsigned char window[0x90] = {};
    alignas(16) unsigned char tableMarker[0x10] = {};
    alignas(16) unsigned char record[0x40] = {};
    char out[1024] = {};
    int written = -1;

    g_consoleExecuteCalls = 0;
    g_consoleExecuteFault = false;
    g_consoleAnswerOk = true;
    g_consoleAnswerText = "ok";
    g_consoleCall = StandInConsoleCall{};
    g_consoleFreed = 0;
    g_consoleResultShape = 0;
    g_consoleFakeHeap = nullptr;
    g_consoleRecordCalls = 0;
    g_consoleRecordWorld = nullptr;
    g_consoleRecordAnswer = record;

    g_worldCell = nullptr;
    g_idlerCell = nullptr;
    Check(consoleCommand("gold 500", out, sizeof(out), &written) == 1 && written == 0 &&
              g_consoleExecuteCalls == 0,
          "no world answers launcher with no engine call");
    g_worldCell = world;
    g_idlerCell = nullptr;
    Check(consoleCommand("gold 500", out, sizeof(out), &written) == 2 && written == 0,
          "a world with no session idler answers mainMenu");
    g_idlerCell = idler;
    Check(consoleCommand("gold 500", out, sizeof(out), &written) == 5 && written == 0 &&
              g_consoleExecuteCalls == 0,
          "an idler without a console window answers engine unavailable, with no engine call");
    Place(idler, 0x6600, static_cast<void*>(window));
    Check(consoleCommand("gold 500", out, sizeof(out), &written) == 5,
          "a console window without a command table answers engine unavailable");
    Place(window, 0x88, static_cast<void*>(tableMarker));
    g_consoleRecordAnswer = nullptr;
    Check(consoleCommand("gold 500", out, sizeof(out), &written) == 5,
          "a session without a local human record answers engine unavailable");
    g_consoleRecordAnswer = record;
    Check(g_consoleExecuteCalls == 0, "none of the refused sessions reached the executor");

    g_consoleAnswerOk = true;
    g_consoleAnswerText = "Added 500 gold";
    g_pluginLog.clear();
    g_consoleRecordCalls = 0;
    g_consoleRecordWorld = nullptr;
    Check(consoleCommand("gold 500", out, sizeof(out), &written) == 0,
          "a command the engine accepts answers ran");
    Check(std::string(out) == "Added 500 gold" &&
              written == static_cast<int>(std::strlen("Added 500 gold")),
          "the engine text is copied out as NUL-terminated UTF-8 with its byte count");
    Check(g_consoleExecuteCalls == 1 && g_consoleCall.tokens.size() == 2 &&
              g_consoleCall.tokens[0] == "gold" && g_consoleCall.tokens[1] == "500",
          "the line is split on spaces into the argument vector");
    Check(g_consoleCall.table == tableMarker,
          "the command table is the console window's +0x88 table");
    Check(g_consoleCall.commandContext == record && g_consoleCall.humanRecord == record,
          "the local human record is passed in both command-context slots");
    Check(g_consoleCall.runDirect == 0,
          "the executor is called as the console window calls it: run-direct 0");
    Check(g_consoleRecordWorld == world && g_consoleRecordCalls == 1,
          "the local human record is resolved from the session world");
    Check(PluginLogged("console: ran 'gold 500' -> engine ok"), "the run is logged");

    // A repeated space is an empty token, as the engine's own splitter answers; a token over 15
    // bytes lives on the heap and is freed through the engine's own free.
    g_consoleAnswerText = "ok";
    Check(consoleCommand("event  percas.2 12", out, sizeof(out), &written) == 0 &&
              g_consoleCall.tokens.size() == 4 && g_consoleCall.tokens[0] == "event" &&
              g_consoleCall.tokens[1] == "" && g_consoleCall.tokens[2] == "percas.2" &&
              g_consoleCall.tokens[3] == "12",
          "a repeated space keeps an empty token between the words");
    Check(consoleCommand(" lead", out, sizeof(out), &written) == 0 &&
              g_consoleCall.tokens.size() == 2 && g_consoleCall.tokens[0] == "" &&
              g_consoleCall.tokens[1] == "lead",
          "a leading space is an empty first token");
    Check(consoleCommand("trail ", out, sizeof(out), &written) == 0 &&
              g_consoleCall.tokens.size() == 2 && g_consoleCall.tokens[0] == "trail" &&
              g_consoleCall.tokens[1] == "",
          "a trailing space is an empty last token");
    g_consoleFreed = 0;
    g_consoleAnswerText = "Added 500 gold to the player umbrella";
    Check(consoleCommand("give_minor_title 1234567890", out, sizeof(out), &written) == 0 &&
              g_consoleCall.tokens.size() == 2 &&
              g_consoleCall.tokens[0] == "give_minor_title" &&
              g_consoleCall.tokens[1] == "1234567890",
          "a token longer than the inline buffer crosses intact");
    Check(g_consoleFreed == 1, "a heap result string is freed through the engine free");
    {
        const int freedBefore = g_consoleFreed;
        g_consoleAnswerText = "a short reply";
        Check(consoleCommand("play 10", out, sizeof(out), &written) == 0 &&
                  g_consoleFreed == freedBefore,
              "a short result lives inline and frees nothing");
    }

    g_consoleAnswerOk = false;
    g_consoleAnswerText = "Unknown command";
    g_pluginLog.clear();
    Check(consoleCommand("nonsense", out, sizeof(out), &written) == 4 &&
              std::string(out) == "Unknown command" && written == 15,
          "a command the engine rejects answers rejected with its own error text");
    Check(PluginLogged("console: the engine rejected 'nonsense': Unknown command - 200"),
          "the rejection is logged with the engine text");
    g_consoleAnswerOk = true;
    g_consoleAnswerText = "Added 500 gold";

    written = -1;
    out[0] = 'x';
    Check(consoleCommand("gold 500", out, 5, &written) == 8 && written == 14 && out[0] == '\0',
          "a buffer too small answers buffer too small with the required byte count");
    written = -1;
    Check(consoleCommand("gold 500", nullptr, 0, &written) == 8 && written == 14,
          "a null buffer with zero capacity asks for the required byte count");

    written = -1;
    const int callsBeforeInvalid = g_consoleExecuteCalls;
    Check(consoleCommand(nullptr, out, sizeof(out), &written) == 7 && written == 0,
          "a null command is an invalid request");
    Check(consoleCommand("", out, sizeof(out), &written) == 7, "an empty command is invalid");
    std::string tooLong(513, 'a');
    Check(consoleCommand(tooLong.c_str(), out, sizeof(out), &written) == 7,
          "a command over 512 bytes is invalid");
    Check(consoleCommand("gold 500", out, -1, &written) == 7,
          "a negative output capacity is invalid");
    Check(consoleCommand("gold 500", nullptr, 5, &written) == 7,
          "a null output buffer with a non-zero capacity is invalid");
    Check(g_consoleExecuteCalls == callsBeforeInvalid, "an invalid request calls no engine");

    g_consoleExecuteFault = true;
    g_pluginLog.clear();
    Check(consoleCommand("gold 500", out, sizeof(out), &written) == 6,
          "an executor that faults answers faulted");
    Check(PluginLogged("console: the console executor faulted - 503"),
          "the fault is logged once naming the 503");
    g_consoleExecuteFault = false;

    g_consoleFreed = 0;
    g_consoleAnswerText = "Added 500 gold to the player umbrella";
    g_consoleResultShape = 1;
    g_pluginLog.clear();
    Check(consoleCommand("gold 500", out, sizeof(out), &written) == 6 && written == 0,
          "a result string whose size exceeds its capacity fails closed as faulted");
    Check(PluginLogged("console: the engine result text was unreadable - 503"),
          "the unreadable result is logged once naming the 503");
    Check(g_consoleFreed == 1, "and the engine result buffer is freed on failure");
    g_consoleResultShape = 0;

    g_consoleFreed = 0;
    g_consoleResultShape = 2;
    g_consoleFakeHeap = reinterpret_cast<void*>(0x10);
    g_pluginLog.clear();
    Check(consoleCommand("gold 500", out, sizeof(out), &written) == 6 && written == 0,
          "a result heap pointer that faults on read fails closed as faulted");
    Check(PluginLogged("console: the engine result text was unreadable - 503"),
          "the faulted read logs the unreadable 503 line");
    Check(g_consoleFreed == 1, "and the faulted heap pointer is still handed to the engine free");
    g_consoleResultShape = 0;
    g_consoleFakeHeap = nullptr;

    g_worldCell = savedWorld;
    g_idlerCell = savedIdler;
    g_consoleCall = StandInConsoleCall{};
    g_consoleAnswerText = "ok";
    g_consoleAnswerOk = true;
}

}  // namespace ck2net_test
