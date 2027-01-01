// ck2net test host: proves the managed layer without Crusader Kings II.
//
//   test-host.exe <mod folder> [<mod folder> ...]
//
// Exit codes: 0 all checks passed; 1 hostfxr or its exports missing; 2 runtime init or a
// path failed; 3 no runtime delegate; 4 an entry point or the table size was wrong; 5 bind
// or host initialize failed; 6 an assertion failed or a folder held no mod assembly.

#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <windows.h>
#include <objbase.h>
#include <wincodec.h>

#include <atomic>
#include <chrono>
#include <climits>
#include <condition_variable>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <deque>
#include <initializer_list>
#include <mutex>
#include <new>
#include <string>
#include <thread>
#include <vector>

#include "ck2net_base_table.g.h"

#include "coreclr_delegates.h"
#include "hostfxr.h"
#include "nethost.h"

#include "ck2net_base.h"
#include "ck2net_base_fixture.h"
#include "ck2net_clause.h"
#include "ck2net_content.h"
#include "ck2net_modifier_fixture.h"
#include "ck2net_modifier_provider_fixture.h"
#include "ck2net_modifier_source_fixture.h"
#include "ck2net_modifier_invalidate_fixture.h"
#include "ck2ui_abi.h"
#include "ck2keybind_abi.h"

namespace ck2net { struct CreateCharacterSpec; struct SpriteOptions; }

namespace
{
    // The timeout-path checks prove the same deadlines without real-time waits: the managed
    // host reads CK2NET_TEST_TIMEOUT_SCALE, and this harness scales its own delays and bounds
    // to match, with the same 75 ms floor on a scaled bound. The game never sets the variable.
    constexpr double kTestTimeoutScale = 0.03;
    constexpr wchar_t kTestTimeoutScaleText[] = L"0.03";
    constexpr long long kMinimumScaledTestMs = 75;

    long long ScaleTestMs(long long milliseconds)
    {
        long long scaled = static_cast<long long>(milliseconds * kTestTimeoutScale);
        return scaled < kMinimumScaledTestMs ? kMinimumScaledTestMs : scaled;
    }

    // The host table is generated from ck2net/gen/abi.csv (ck2net_abi_table.g.h).
    struct EventOptionSpec
    {
        const char* text;
        void* body;
        void* state;
        void* triggerBody;
        void* triggerState;
    };
    // Mirrors ck2net::DecisionScopeSpec: ten ints, then sixteen pointers.
    struct DecisionScopeSpec
    {
        int sectionToken;
        int thirdPartyFrom;
        int showThirdPartyScore;
        int showThirdPartyPotential;
        int thirdPartyScoreFactor;
        int acceptanceFactor;
        int acceptanceThreshold;
        int acceptanceShowMaybe;
        int thirdPartyScoreSpecCount;
        int acceptanceSpecCount;
        const char* filter;
        const char* aiTargetFilter;
        const char* thirdPartyFilter;
        const char* aiThirdPartyFilter;
        void* fromPotentialBody;
        void* fromPotentialState;
        void* thirdPartyPotentialBody;
        void* thirdPartyPotentialState;
        void* thirdPartyAllowBody;
        void* thirdPartyAllowState;
        void* thirdPartyScoreBody;
        void* thirdPartyScoreState;
        const void* thirdPartyScoreSpecs;
        void* acceptanceBody;
        void* acceptanceState;
        const void* acceptanceSpecs;
    };
    static_assert(sizeof(DecisionScopeSpec) == 168, "the scope spec is 168 bytes on x64");
    // Mirrors ck2net::DefinedTextEntrySpec: the key, the trigger body and state, the weight factor.
    struct DefinedTextEntrySpec
    {
        const char* localisationKey;
        void* triggerBody;
        void* triggerState;
        std::int32_t weight;
        std::int32_t reserved;
    };
    static_assert(sizeof(DefinedTextEntrySpec) == 32, "the defined_text entry is 32 bytes on x64");
    // Mirrors ck2net::DefinedTextEntrySpecV2: static text or a scope-to-string callback per entry.
    struct DefinedTextEntrySpecV2
    {
        const char* text;
        void* triggerBody;
        void* triggerState;
        std::int32_t weight;
        std::int32_t reserved;
        void* textBody;
        void* textState;
    };
    static_assert(sizeof(DefinedTextEntrySpecV2) == 48, "the defined_text V2 entry is 48 bytes on x64");
    // Mirrors ck2net::EffectStatementSpec: one pre-order node of a composed effect body.
    struct EffectStatementSpec
    {
        int kind;
        int children;
        void* body;
        void* state;
        const char* textKey;
    };
    static_assert(sizeof(EffectStatementSpec) == 32, "the statement spec is 32 bytes on x64");
    struct EventTimeModifierSpec
    {
        int factor;
        int reserved;
        void* body;
        void* state;
    };
    struct SuccessionVotingStanceSpec
    {
        const char* name;
        int factor;
        int icon;
        void* body;
        void* state;
        const EventTimeModifierSpec* specs;
        int count;
        int reserved;
    };
#include "ck2net_abi_table.g.h"

    static_assert(sizeof(Table) == kAbiTableBytes, "the table layout is the ABI (kAbiTableBytes bytes on x64)");

    // The ABI generated for this mirror; Bind refuses any other version before copying.
    constexpr int kExpectedVersion = kAbiTableVersion;

#include "test_host_standins.inc"

    // test-host stubs the host table, so there is no engine object to read the numbers back from:
    // the values RegisterBuilding receives are the ABI field bag. Capture the good fixture's one
    // definition there and assert them below; the plugin harness proves the engine-object write.
    RegisterBuildingFn g_buildingStandin = nullptr;
    int g_fromClauseFields = -1;
    std::string g_fromClauseDesc;
    std::vector<std::pair<std::string, long long>> g_fromClauseValues;

    unsigned char __cdecl CaptureRegisterBuilding(const char* kind, const char* modId,
                                                  const char* name, int order, int hasOrder,
                                                  const ck2net::content::DeclaredField* fields,
                                                  int fieldCount, void* potentialBody,
                                                  void* potentialState, void* triggerBody,
                                                  void* triggerState)
    {
        if (name != nullptr && std::strcmp(name, "from_clause_1") == 0) {
            g_fromClauseFields = fieldCount;
            g_fromClauseDesc.clear();
            g_fromClauseValues.clear();
            for (int index = 0; index < fieldCount; ++index) {
                const ck2net::content::DeclaredField& field = fields[index];
                if (field.field == nullptr) continue;
                if (field.text != nullptr)
                    g_fromClauseDesc = field.text;
                else
                    g_fromClauseValues.emplace_back(field.field, field.integer);
            }
        }
        return g_buildingStandin(kind, modId, name, order, hasOrder, fields, fieldCount,
                                 potentialBody, potentialState, triggerBody, triggerState);
    }

namespace
{
    struct HttpTestResponse
    {
        bool ok = false;
        int status = 0;
        std::string body;
        std::string headers;
        std::string error;
    };

    bool g_winsockReady = false;

    bool StartWinsock()
    {
        if (g_winsockReady) return true;
        WSADATA data{};
        if (WSAStartup(MAKEWORD(2, 2), &data) != 0) return false;
        g_winsockReady = true;
        return true;
    }

    bool ConnectWithTimeout(const char* ip, int port, DWORD timeoutMs, SOCKET& out)
    {
        out = INVALID_SOCKET;
        if (!StartWinsock()) return false;
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_port = htons(static_cast<u_short>(port));
        if (inet_pton(AF_INET, ip, &address.sin_addr) != 1) return false;

        SOCKET socketHandle = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (socketHandle == INVALID_SOCKET) return false;
        u_long nonBlocking = 1;
        ioctlsocket(socketHandle, FIONBIO, &nonBlocking);
        int result = connect(socketHandle, reinterpret_cast<sockaddr*>(&address), sizeof(address));
        if (result == SOCKET_ERROR)
        {
            int error = WSAGetLastError();
            if (error != WSAEWOULDBLOCK)
            {
                closesocket(socketHandle);
                return false;
            }
            fd_set writeSet;
            FD_ZERO(&writeSet);
            FD_SET(socketHandle, &writeSet);
            fd_set exceptSet;
            FD_ZERO(&exceptSet);
            FD_SET(socketHandle, &exceptSet);
            timeval wait{};
            wait.tv_sec = static_cast<long>(timeoutMs / 1000);
            wait.tv_usec = static_cast<long>((timeoutMs % 1000) * 1000);
            int selected = select(0, nullptr, &writeSet, &exceptSet, &wait);
            if (selected <= 0 || FD_ISSET(socketHandle, &exceptSet))
            {
                closesocket(socketHandle);
                return false;
            }
            int socketError = 0;
            int optionLength = sizeof(socketError);
            if (getsockopt(socketHandle, SOL_SOCKET, SO_ERROR,
                           reinterpret_cast<char*>(&socketError), &optionLength) != 0 ||
                socketError != 0)
            {
                closesocket(socketHandle);
                return false;
            }
        }
        nonBlocking = 0;
        ioctlsocket(socketHandle, FIONBIO, &nonBlocking);
        DWORD timeout = timeoutMs;
        setsockopt(socketHandle, SOL_SOCKET, SO_RCVTIMEO,
                   reinterpret_cast<const char*>(&timeout), sizeof(timeout));
        setsockopt(socketHandle, SOL_SOCKET, SO_SNDTIMEO,
                   reinterpret_cast<const char*>(&timeout), sizeof(timeout));
        out = socketHandle;
        return true;
    }

    struct CachedHttpConnection
    {
        SOCKET socket = INVALID_SOCKET;
        int port = 0;
        ~CachedHttpConnection()
        {
            if (socket != INVALID_SOCKET) closesocket(socket);
        }
        void Close()
        {
            if (socket != INVALID_SOCKET) closesocket(socket);
            socket = INVALID_SOCKET;
            port = 0;
        }
    };

    thread_local CachedHttpConnection g_httpConnection;

    void CloseCachedHttpConnection()
    {
        g_httpConnection.Close();
    }

    // Whether raw holds one complete response, and whether the server will close the connection.
    bool HttpResponseComplete(const std::string& raw, const char* method, bool& serverCloses)
    {
        serverCloses = false;
        const size_t headerEnd = raw.find("\r\n\r\n");
        if (headerEnd == std::string::npos) return false;
        std::string headers = raw.substr(0, headerEnd);
        for (char& c : headers)
        {
            if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        }
        serverCloses = headers.find("\r\nconnection: close") != std::string::npos ||
                       headers.find(" 1.0 ") != std::string::npos;
        const bool noBody = std::strncmp(method, "HEAD", 4) == 0 ||
                            headers.find(" 204 ") != std::string::npos ||
                            headers.find(" 304 ") != std::string::npos;
        const size_t bodyStart = headerEnd + 4;
        if (noBody) return true;
        const size_t lengthAt = headers.find("\r\ncontent-length:");
        if (lengthAt != std::string::npos)
        {
            const size_t valueAt = lengthAt + 17;
            const size_t lineEnd = headers.find("\r\n", valueAt);
            const size_t length = std::strtoul(
                headers.substr(valueAt, lineEnd == std::string::npos ? std::string::npos
                                                                     : lineEnd - valueAt)
                    .c_str(),
                nullptr, 10);
            return raw.size() >= bodyStart + length;
        }
        if (headers.find("transfer-encoding: chunked") != std::string::npos)
        {
            size_t cursor = bodyStart;
            while (true)
            {
                const size_t lineEnd = raw.find("\r\n", cursor);
                if (lineEnd == std::string::npos) return false;
                unsigned long sizeValue =
                    std::strtoul(raw.substr(cursor, lineEnd - cursor).c_str(), nullptr, 16);
                cursor = lineEnd + 2;
                if (sizeValue == 0)
                {
                    return raw.size() >= cursor + 2;
                }
                if (cursor + sizeValue + 2 > raw.size()) return false;
                cursor += sizeValue + 2;
            }
        }
        return false;
    }

    bool HttpCallTo(const char* ip, int port, const char* method, const std::string& path,
                    const std::string& body, HttpTestResponse& response, DWORD timeoutMs = 4000,
                    const std::string& extraHeaders = std::string())
    {
        response = HttpTestResponse{};
        std::string request = std::string(method) + " " + path + " HTTP/1.1\r\nHost: " + ip + ":" +
                              std::to_string(port) +
                              "\r\nAccept: application/json\r\nConnection: keep-alive\r\n";
        if (std::strcmp(method, "POST") == 0 || !body.empty())
        {
            request += "Content-Type: application/json\r\n";
            request += "Content-Length: " + std::to_string(body.size()) + "\r\n";
        }
        request += extraHeaders;
        request += "\r\n";
        request += body;

        std::string raw;
        for (int attempt = 0; attempt < 2; ++attempt)
        {
            const bool reused = g_httpConnection.socket != INVALID_SOCKET &&
                                g_httpConnection.port == port &&
                                std::strcmp(ip, "127.0.0.1") == 0;
            SOCKET socketHandle = reused ? g_httpConnection.socket : INVALID_SOCKET;
            if (!reused)
            {
                g_httpConnection.Close();
                if (!ConnectWithTimeout(ip, port, timeoutMs, socketHandle))
                {
                    response.error = "connect failed";
                    return false;
                }
                g_httpConnection.socket = socketHandle;
                g_httpConnection.port = port;
            }
            else
            {
                setsockopt(socketHandle, SOL_SOCKET, SO_RCVTIMEO,
                           reinterpret_cast<const char*>(&timeoutMs), sizeof(timeoutMs));
                setsockopt(socketHandle, SOL_SOCKET, SO_SNDTIMEO,
                           reinterpret_cast<const char*>(&timeoutMs), sizeof(timeoutMs));
            }

            size_t sent = 0;
            bool sentOk = true;
            while (sent < request.size())
            {
                int writeResult = send(socketHandle, request.data() + sent,
                                       static_cast<int>(request.size() - sent), 0);
                if (writeResult <= 0)
                {
                    sentOk = false;
                    break;
                }
                sent += static_cast<size_t>(writeResult);
            }
            if (!sentOk)
            {
                g_httpConnection.Close();
                if (reused) continue;
                response.error = "send failed";
                return false;
            }

            raw.clear();
            char chunk[4096];
            bool complete = false;
            bool serverCloses = false;
            while (true)
            {
                int received = recv(socketHandle, chunk, static_cast<int>(sizeof(chunk)), 0);
                if (received > 0)
                {
                    raw.append(chunk, static_cast<size_t>(received));
                    if (raw.size() > 1024 * 1024) break;
                    if (HttpResponseComplete(raw, method, serverCloses))
                    {
                        complete = true;
                        break;
                    }
                    continue;
                }
                break;
            }
            if (!complete)
            {
                g_httpConnection.Close();
                if (reused && raw.empty()) continue;
                if (raw.empty())
                {
                    response.error = "empty response";
                    return false;
                }
            }
            else if (serverCloses)
            {
                g_httpConnection.Close();
            }
            break;
        }
        if (raw.empty())
        {
            response.error = "empty response";
            return false;
        }

        size_t headerEnd = raw.find("\r\n\r\n");
        if (headerEnd == std::string::npos)
        {
            response.error = "malformed response";
            return false;
        }
        size_t lineEnd = raw.find("\r\n");
        std::string statusLine = raw.substr(0, lineEnd == std::string::npos ? raw.size() : lineEnd);
        size_t firstSpace = statusLine.find(' ');
        if (firstSpace == std::string::npos)
        {
            response.error = "malformed status line";
            return false;
        }
        response.status = std::atoi(statusLine.c_str() + firstSpace + 1);
        std::string headers = raw.substr(0, headerEnd);
        response.headers = headers;
        std::string bodyText = raw.substr(headerEnd + 4);
        if (headers.find("Transfer-Encoding: chunked") != std::string::npos ||
            headers.find("transfer-encoding: chunked") != std::string::npos)
        {
            std::string decoded;
            size_t cursor = 0;
            while (cursor < bodyText.size())
            {
                size_t crlf = bodyText.find("\r\n", cursor);
                if (crlf == std::string::npos) break;
                unsigned long sizeValue =
                    std::strtoul(bodyText.substr(cursor, crlf - cursor).c_str(), nullptr, 16);
                cursor = crlf + 2;
                if (sizeValue == 0) break;
                if (cursor + sizeValue > bodyText.size()) break;
                decoded.append(bodyText, cursor, sizeValue);
                cursor += sizeValue + 2;
            }
            bodyText = decoded;
        }
        response.body = bodyText;
        response.ok = response.status > 0;
        return response.ok;
    }

    int JsonIntField(const std::string& body, const char* name, bool* found = nullptr)
    {
        std::string needle = std::string("\"") + name + "\":";
        size_t at = body.find(needle);
        if (at == std::string::npos)
        {
            if (found != nullptr) *found = false;
            return 0;
        }
        at += needle.size();
        bool negative = false;
        if (at < body.size() && body[at] == '-')
        {
            negative = true;
            ++at;
        }
        int value = 0;
        bool any = false;
        while (at < body.size() && body[at] >= '0' && body[at] <= '9')
        {
            value = value * 10 + (body[at] - '0');
            ++at;
            any = true;
        }
        if (found != nullptr) *found = any;
        return negative ? -value : value;
    }

    // Simulated pump thread for --http: drains the stand-in game-thread queue until paused or stopped.
    // It condition-waits on the queue instead of spinning, wakes at the highest thread priority so a
    // queued route job runs well inside the scaled game-thread timeout, and records each pass so a
    // test can wait for the pump to apply a state change before issuing a request.
    struct HttpPump
    {
        std::atomic<bool> stop{false};
        std::atomic<bool> paused{false};
        std::atomic<DWORD> threadId{0};
        std::thread thread;
        bool started = false;

        void Run()
        {
            threadId.store(GetCurrentThreadId());
            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
            std::unique_lock<std::mutex> lock(g_testGameWorkMutex);
            unsigned long long seenEvents = g_testGameWorkEvents;
            for (;;)
            {
                ++g_testGameWorkPasses;
                g_testGameWorkCv.notify_all();
                if (stop.load()) break;
                if (!paused.load() && !g_testHostPumpHold.load() && !g_testGameWorkQueue.empty())
                {
                    lock.unlock();
                    TestHostDrainGameWork();
                    lock.lock();
                    continue;
                }
                g_testGameWorkCv.wait(lock, [this, &seenEvents]() {
                    return stop.load() || g_testGameWorkEvents != seenEvents;
                });
                seenEvents = g_testGameWorkEvents;
            }
        }

        void Start()
        {
            if (started) return;
            started = true;
            stop.store(false);
            paused.store(false);
            {
                std::lock_guard<std::mutex> lock(g_testGameWorkMutex);
                ++g_testGameWorkEvents;
            }
            thread = std::thread([this]() { Run(); });
        }

        void Stop()
        {
            stop.store(true);
            TestHostWakePump();
            if (thread.joinable()) thread.join();
            started = false;
        }

        // Condition-waits until the pump thread has completed a pass after the caller changed
        // stand-in state (fake game status, paused, hold): the state is visible to the pump
        // before the next request, with no fixed sleep.
        bool SyncState(DWORD timeoutMs = 10000)
        {
            unsigned long long target;
            {
                std::lock_guard<std::mutex> lock(g_testGameWorkMutex);
                target = g_testGameWorkPasses;
                ++g_testGameWorkEvents;
            }
            g_testGameWorkCv.notify_all();
            std::unique_lock<std::mutex> lock(g_testGameWorkMutex);
            return g_testGameWorkCv.wait_for(lock, std::chrono::milliseconds(timeoutMs),
                                             [&target]() { return g_testGameWorkPasses > target; });
        }

        bool Pause()
        {
            paused.store(true);
            return SyncState();
        }

        bool Resume()
        {
            paused.store(false);
            return SyncState();
        }

        ~HttpPump() { Stop(); }
    };

    std::string CheckHttp(int port, const char* label, const char* method, const std::string& path,
                          const std::string& body, int expectedStatus,
                          std::initializer_list<const char*> needles)
    {
        HttpTestResponse response;
        if (!HttpCallTo("127.0.0.1", port, method, path, body, response))
            return std::string(label) + ": request failed (" + response.error + ")";
        Say("[test-host] http %s: %s %s -> %d %s\n", label, method, path.c_str(),
            response.status, response.body.c_str());
        if (response.status != expectedStatus)
        {
            return std::string(label) + ": status " + std::to_string(response.status) +
                   ", expected " + std::to_string(expectedStatus) + " (body: " + response.body + ")";
        }
        for (const char* needle : needles)
        {
            if (response.body.find(needle) == std::string::npos)
                return std::string(label) + ": body missing '" + needle + "': " + response.body;
        }
        return std::string();
    }

    std::string HttpHeaderValue(const HttpTestResponse& response, const char* name)
    {
        const std::string& block = response.headers;
        const size_t nameLength = std::strlen(name);
        size_t lineStart = block.find("\r\n");
        if (lineStart == std::string::npos)
            return std::string();
        lineStart += 2;
        while (lineStart < block.size())
        {
            size_t lineEnd = block.find("\r\n", lineStart);
            if (lineEnd == std::string::npos)
                lineEnd = block.size();
            size_t colon = block.find(':', lineStart);
            if (colon != std::string::npos && colon < lineEnd &&
                colon - lineStart == nameLength)
            {
                bool matches = true;
                for (size_t index = 0; index < nameLength; ++index)
                {
                    char left = block[lineStart + index];
                    char right = name[index];
                    if (left >= 'A' && left <= 'Z')
                        left = static_cast<char>(left - 'A' + 'a');
                    if (right >= 'A' && right <= 'Z')
                        right = static_cast<char>(right - 'A' + 'a');
                    if (left != right)
                    {
                        matches = false;
                        break;
                    }
                }
                if (matches)
                {
                    size_t valueStart = colon + 1;
                    while (valueStart < lineEnd &&
                           (block[valueStart] == ' ' || block[valueStart] == '\t'))
                        ++valueStart;
                    return block.substr(valueStart, lineEnd - valueStart);
                }
            }
            if (lineEnd == block.size())
                break;
            lineStart = lineEnd + 2;
        }
        return std::string();
    }

    bool EnsureTestDirectory(const std::wstring& path)
    {
        if (path.empty())
            return false;
        DWORD attributes = GetFileAttributesW(path.c_str());
        if (attributes != INVALID_FILE_ATTRIBUTES)
            return (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        size_t slash = path.find_last_of(L"\\/");
        if (slash != std::wstring::npos && slash > 2 &&
            !EnsureTestDirectory(path.substr(0, slash)))
            return false;
        if (CreateDirectoryW(path.c_str(), nullptr))
            return true;
        return GetLastError() == ERROR_ALREADY_EXISTS;
    }

    bool WriteTestFile(const std::wstring& path, const char* bytes, std::size_t length)
    {
        size_t slash = path.find_last_of(L"\\/");
        if (slash == std::wstring::npos || !EnsureTestDirectory(path.substr(0, slash)))
            return false;
        HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                                  FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE)
            return false;
        DWORD written = 0;
        bool ok = true;
        if (length > 0)
        {
            ok = WriteFile(file, bytes, static_cast<DWORD>(length), &written, nullptr) != 0 &&
                 written == length;
        }
        CloseHandle(file);
        return ok;
    }

    bool WriteTestText(const std::wstring& path, const char* text)
    {
        return WriteTestFile(path, text, std::strlen(text));
    }

    bool ReadTestFileBytes(const std::wstring& path, std::vector<unsigned char>& bytes)
    {
        HANDLE file = CreateFileW(path.c_str(), GENERIC_READ,
                                  FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                  OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE)
            return false;
        LARGE_INTEGER size{};
        if (!GetFileSizeEx(file, &size) || size.QuadPart < 0 ||
            size.QuadPart > 128LL * 1024 * 1024)
        {
            CloseHandle(file);
            return false;
        }
        bytes.resize(static_cast<size_t>(size.QuadPart));
        DWORD read = 0;
        bool ok = bytes.empty() ||
                  (ReadFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &read, nullptr) &&
                   read == bytes.size());
        CloseHandle(file);
        return ok;
    }

    bool SetTestFileTimeValue(const std::wstring& path, unsigned long long value)
    {
        HANDLE file = CreateFileW(path.c_str(), FILE_WRITE_ATTRIBUTES,
                                  FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                  OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE)
            return false;
        FILETIME time{};
        time.dwLowDateTime = static_cast<DWORD>(value & 0xFFFFFFFFull);
        time.dwHighDateTime = static_cast<DWORD>(value >> 32);
        BOOL ok = SetFileTime(file, nullptr, nullptr, &time);
        CloseHandle(file);
        return ok != 0;
    }

    unsigned long long GetTestFileTimeValue(const std::wstring& path)
    {
        WIN32_FILE_ATTRIBUTE_DATA data{};
        if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data))
            return 0;
        return (static_cast<unsigned long long>(data.ftLastWriteTime.dwHighDateTime) << 32) |
               data.ftLastWriteTime.dwLowDateTime;
    }

    bool CreateSizedTestFile(const std::wstring& path, unsigned long long size)
    {
        size_t slash = path.find_last_of(L"\\/");
        if (slash == std::wstring::npos || !EnsureTestDirectory(path.substr(0, slash)))
            return false;
        HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                                  FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE)
            return false;
        LARGE_INTEGER distance{};
        distance.QuadPart = static_cast<LONGLONG>(size);
        BOOL ok = SetFilePointerEx(file, distance, nullptr, FILE_BEGIN) && SetEndOfFile(file);
        CloseHandle(file);
        return ok != 0;
    }

    void PushLe16(std::vector<unsigned char>& out, unsigned value)
    {
        out.push_back(static_cast<unsigned char>(value & 0xFF));
        out.push_back(static_cast<unsigned char>((value >> 8) & 0xFF));
    }

    void PushLe32(std::vector<unsigned char>& out, unsigned value)
    {
        out.push_back(static_cast<unsigned char>(value & 0xFF));
        out.push_back(static_cast<unsigned char>((value >> 8) & 0xFF));
        out.push_back(static_cast<unsigned char>((value >> 16) & 0xFF));
        out.push_back(static_cast<unsigned char>((value >> 24) & 0xFF));
    }

    void SetLe16(std::vector<unsigned char>& out, size_t offset, unsigned value)
    {
        out[offset] = static_cast<unsigned char>(value & 0xFF);
        out[offset + 1] = static_cast<unsigned char>((value >> 8) & 0xFF);
    }

    void SetLe32(std::vector<unsigned char>& out, size_t offset, unsigned value)
    {
        out[offset] = static_cast<unsigned char>(value & 0xFF);
        out[offset + 1] = static_cast<unsigned char>((value >> 8) & 0xFF);
        out[offset + 2] = static_cast<unsigned char>((value >> 16) & 0xFF);
        out[offset + 3] = static_cast<unsigned char>((value >> 24) & 0xFF);
    }

    void AppendPixel(std::vector<unsigned char>& out, unsigned char r, unsigned char g,
                     unsigned char b, unsigned char a)
    {
        out.push_back(r);
        out.push_back(g);
        out.push_back(b);
        out.push_back(a);
    }

    std::vector<unsigned char> BuildDdsFile(int width, int height, unsigned fourCc,
                                            const std::vector<unsigned char>& pixelData,
                                            int rgbBitCount = 0, unsigned rMask = 0,
                                            unsigned gMask = 0, unsigned bMask = 0,
                                            unsigned aMask = 0, bool dx10 = false,
                                            unsigned dxgiFormat = 0)
    {
        std::vector<unsigned char> out(128, 0);
        SetLe32(out, 0, 0x20534444u);
        SetLe32(out, 4, 124);
        SetLe32(out, 8, 0x00081007u);
        SetLe32(out, 12, static_cast<unsigned>(height));
        SetLe32(out, 16, static_cast<unsigned>(width));
        SetLe32(out, 20, 0);
        SetLe32(out, 28, 1);
        SetLe32(out, 76, 32);
        SetLe32(out, 80, fourCc == 0 ? 0x41u : 0x4u);
        SetLe32(out, 84, fourCc);
        SetLe32(out, 88, static_cast<unsigned>(rgbBitCount));
        SetLe32(out, 92, rMask);
        SetLe32(out, 96, gMask);
        SetLe32(out, 100, bMask);
        SetLe32(out, 104, aMask);
        SetLe32(out, 108, 0x1000u);
        if (dx10)
        {
            out.resize(148, 0);
            SetLe32(out, 128, dxgiFormat);
            SetLe32(out, 132, 3);
            SetLe32(out, 136, 0);
            SetLe32(out, 140, 1);
        }
        out.insert(out.end(), pixelData.begin(), pixelData.end());
        return out;
    }

    std::vector<unsigned char> BuildSolidDds(unsigned char r, unsigned char g, unsigned char b,
                                             unsigned char a)
    {
        std::vector<unsigned char> pixel;
        pixel.push_back(b);
        pixel.push_back(g);
        pixel.push_back(r);
        pixel.push_back(a);
        return BuildDdsFile(1, 1, 0, pixel, 32, 0x00FF0000u, 0x0000FF00u, 0x000000FFu,
                            0xFF000000u);
    }

    std::vector<unsigned char> BuildDxt1Block()
    {
        std::vector<unsigned char> block;
        PushLe16(block, 0xF800u);
        PushLe16(block, 0x07E0u);
        PushLe32(block, 0xE4E4E4E4u);
        return block;
    }

    std::vector<unsigned char> BuildDxt1File()
    {
        return BuildDdsFile(4, 4, 0x31545844u, BuildDxt1Block());
    }

    std::vector<unsigned char> BuildDxt3Block()
    {
        std::vector<unsigned char> block;
        for (int index = 0; index < 8; ++index)
            block.push_back(0x5Au);
        PushLe16(block, 0xF800u);
        PushLe16(block, 0x001Fu);
        PushLe32(block, 0xE4E4E4E4u);
        return block;
    }

    std::vector<unsigned char> BuildDxt3File()
    {
        return BuildDdsFile(4, 4, 0x33545844u, BuildDxt3Block());
    }

    std::vector<unsigned char> BuildDxt5Block()
    {
        std::vector<unsigned char> block;
        block.push_back(255);
        block.push_back(0);
        unsigned long long alphaBits = 0;
        for (int index = 0; index < 16; ++index)
            alphaBits |= static_cast<unsigned long long>(index % 8) << (index * 3);
        for (int index = 0; index < 6; ++index)
            block.push_back(static_cast<unsigned char>((alphaBits >> (index * 8)) & 0xFF));
        PushLe16(block, 0xF800u);
        PushLe16(block, 0x001Fu);
        PushLe32(block, 0xE4E4E4E4u);
        return block;
    }

    std::vector<unsigned char> BuildTga24File()
    {
        std::vector<unsigned char> out(18, 0);
        out[2] = 2;
        SetLe16(out, 12, 2);
        SetLe16(out, 14, 2);
        out[16] = 24;
        out[17] = 0;
        // bottom row first: blue, white; top row: red, green.
        const unsigned char pixels[4][3] = {
            {255, 0, 0}, {255, 255, 255}, {0, 0, 255}, {0, 255, 0},
        };
        for (int index = 0; index < 4; ++index)
        {
            out.push_back(pixels[index][0]);
            out.push_back(pixels[index][1]);
            out.push_back(pixels[index][2]);
        }
        return out;
    }

    std::vector<unsigned char> BuildTga32File()
    {
        std::vector<unsigned char> out(18, 0);
        out[2] = 2;
        SetLe16(out, 12, 2);
        SetLe16(out, 14, 2);
        out[16] = 32;
        out[17] = 8;
        const unsigned char pixels[4][4] = {
            {255, 0, 0, 64},   {255, 255, 0, 0},
            {0, 0, 255, 128},  {0, 255, 0, 255},
        };
        for (int index = 0; index < 4; ++index)
        {
            out.push_back(pixels[index][0]);
            out.push_back(pixels[index][1]);
            out.push_back(pixels[index][2]);
            out.push_back(pixels[index][3]);
        }
        return out;
    }

    std::vector<unsigned char> BuildTgaRleFile()
    {
        std::vector<unsigned char> out(18, 0);
        out[2] = 10;
        SetLe16(out, 12, 2);
        SetLe16(out, 14, 2);
        out[16] = 24;
        out[17] = 0x20;
        out.push_back(0x01); // raw packet: 2 pixels
        out.push_back(0); out.push_back(0); out.push_back(255); // red
        out.push_back(0); out.push_back(255); out.push_back(0); // green
        out.push_back(0x81); // run packet: 2 pixels
        out.push_back(255); out.push_back(0); out.push_back(0); // blue
        return out;
    }

    std::vector<unsigned char> BuildBmp24File()
    {
        const unsigned stride = 8;
        std::vector<unsigned char> out(54 + stride * 2, 0);
        out[0] = 'B';
        out[1] = 'M';
        SetLe32(out, 2, static_cast<unsigned>(out.size()));
        SetLe32(out, 10, 54);
        SetLe32(out, 14, 40);
        SetLe32(out, 18, 2);
        SetLe32(out, 22, 2);
        SetLe16(out, 26, 1);
        SetLe16(out, 28, 24);
        SetLe32(out, 30, 0);
        SetLe32(out, 34, stride * 2);
        // row 0 (bottom): blue, white; row 1 (top): red, green.
        const unsigned char rows[2][2][3] = {
            {{255, 0, 0}, {255, 255, 255}},
            {{0, 0, 255}, {0, 255, 0}},
        };
        for (int row = 0; row < 2; ++row)
        {
            for (int column = 0; column < 2; ++column)
            {
                size_t offset = 54u + static_cast<size_t>(row) * stride +
                                static_cast<size_t>(column) * 3;
                out[offset] = rows[row][column][0];
                out[offset + 1] = rows[row][column][1];
                out[offset + 2] = rows[row][column][2];
            }
        }
        return out;
    }

    std::vector<unsigned char> BuildBmp32File()
    {
        const unsigned stride = 8;
        std::vector<unsigned char> out(54 + stride * 2, 0);
        out[0] = 'B';
        out[1] = 'M';
        SetLe32(out, 2, static_cast<unsigned>(out.size()));
        SetLe32(out, 10, 54);
        SetLe32(out, 14, 40);
        SetLe32(out, 18, 2);
        SetLe32(out, 22, 2);
        SetLe16(out, 26, 1);
        SetLe16(out, 28, 32);
        SetLe32(out, 30, 0);
        SetLe32(out, 34, stride * 2);
        // bottom row: blue alpha 64, yellow alpha 0; top row: red alpha 128, green 255.
        const unsigned char rows[2][2][4] = {
            {{255, 0, 0, 64}, {0, 255, 255, 0}},
            {{0, 0, 255, 128}, {0, 255, 0, 255}},
        };
        for (int row = 0; row < 2; ++row)
        {
            for (int column = 0; column < 2; ++column)
            {
                size_t offset = 54u + static_cast<size_t>(row) * stride +
                                static_cast<size_t>(column) * 4;
                out[offset] = rows[row][column][0];
                out[offset + 1] = rows[row][column][1];
                out[offset + 2] = rows[row][column][2];
                out[offset + 3] = rows[row][column][3];
            }
        }
        return out;
    }

    std::vector<unsigned char> BuildTgaRightFile()
    {
        std::vector<unsigned char> out(18, 0);
        out[2] = 2;
        SetLe16(out, 12, 2);
        SetLe16(out, 14, 2);
        out[16] = 24;
        out[17] = 0x10;
        const unsigned char pixels[4][3] = {
            {255, 255, 255}, {255, 0, 0},
            {0, 255, 0}, {0, 0, 255},
        };
        for (int index = 0; index < 4; ++index)
        {
            out.push_back(pixels[index][0]);
            out.push_back(pixels[index][1]);
            out.push_back(pixels[index][2]);
        }
        return out;
    }

    std::vector<unsigned char> BuildTga32RleFile()
    {
        std::vector<unsigned char> out(18, 0);
        out[2] = 10;
        SetLe16(out, 12, 2);
        SetLe16(out, 14, 2);
        out[16] = 32;
        out[17] = 0x20;
        out.push_back(0x01);
        out.push_back(0); out.push_back(0); out.push_back(255); out.push_back(128);
        out.push_back(0); out.push_back(255); out.push_back(0); out.push_back(255);
        out.push_back(0x81);
        out.push_back(255); out.push_back(0); out.push_back(0); out.push_back(64);
        return out;
    }

    std::vector<unsigned char> BuildBmp8File()
    {
        std::vector<unsigned char> out(70 + 8, 0);
        out[0] = 'B';
        out[1] = 'M';
        SetLe32(out, 2, static_cast<unsigned>(out.size()));
        SetLe32(out, 10, 70);
        SetLe32(out, 14, 40);
        SetLe32(out, 18, 2);
        SetLe32(out, 22, 2);
        SetLe16(out, 26, 1);
        SetLe16(out, 28, 8);
        SetLe32(out, 30, 0);
        SetLe32(out, 34, 8);
        SetLe32(out, 46, 4);
        const unsigned char palette[4][4] = {
            {0, 0, 255, 0}, {0, 255, 0, 0}, {255, 0, 0, 0}, {255, 255, 255, 0},
        };
        for (int index = 0; index < 4; ++index)
        {
            for (int channel = 0; channel < 4; ++channel)
                out[54 + index * 4 + channel] = palette[index][channel];
        }
        // bottom row indices 0,1 (red, green); top row 2,3 (blue, white).
        out[70] = 0;
        out[71] = 1;
        out[74] = 2;
        out[75] = 3;
        return out;
    }

    std::vector<unsigned char> BuildBmp16File()
    {
        std::vector<unsigned char> out(54 + 8, 0);
        out[0] = 'B';
        out[1] = 'M';
        SetLe32(out, 2, static_cast<unsigned>(out.size()));
        SetLe32(out, 10, 54);
        SetLe32(out, 14, 40);
        SetLe32(out, 18, 2);
        SetLe32(out, 22, 2);
        SetLe16(out, 26, 1);
        SetLe16(out, 28, 16);
        SetLe32(out, 30, 0);
        SetLe32(out, 34, 8);
        // bottom row red, green; top row blue, white.
        SetLe16(out, 54, 0x7C00u);
        SetLe16(out, 56, 0x03E0u);
        SetLe16(out, 58, 0x001Fu);
        SetLe16(out, 60, 0x7FFFu);
        return out;
    }

    std::vector<unsigned char> BuildBmp16BitFieldsFile()
    {
        std::vector<unsigned char> out(66 + 8, 0);
        out[0] = 'B';
        out[1] = 'M';
        SetLe32(out, 2, static_cast<unsigned>(out.size()));
        SetLe32(out, 10, 66);
        SetLe32(out, 14, 40);
        SetLe32(out, 18, 2);
        SetLe32(out, 22, 2);
        SetLe16(out, 26, 1);
        SetLe16(out, 28, 16);
        SetLe32(out, 30, 3);
        SetLe32(out, 34, 8);
        SetLe32(out, 54, 0xF800u);
        SetLe32(out, 58, 0x07E0u);
        SetLe32(out, 62, 0x001Fu);
        SetLe16(out, 66, 0xF800u);
        SetLe16(out, 68, 0x07E0u);
        SetLe16(out, 70, 0x001Fu);
        SetLe16(out, 72, 0xFFFFu);
        return out;
    }

    std::vector<unsigned char> BuildBmp24TopDownFile()
    {
        const unsigned stride = 8;
        std::vector<unsigned char> out(54 + stride * 2, 0);
        out[0] = 'B';
        out[1] = 'M';
        SetLe32(out, 2, static_cast<unsigned>(out.size()));
        SetLe32(out, 10, 54);
        SetLe32(out, 14, 40);
        SetLe32(out, 18, 2);
        SetLe32(out, 22, static_cast<unsigned>(-2));
        SetLe16(out, 26, 1);
        SetLe16(out, 28, 24);
        SetLe32(out, 30, 0);
        SetLe32(out, 34, stride * 2);
        const unsigned char rows[2][2][3] = {
            {{0, 0, 255}, {0, 255, 0}},
            {{255, 0, 0}, {255, 255, 255}},
        };
        for (int row = 0; row < 2; ++row)
        {
            for (int column = 0; column < 2; ++column)
            {
                size_t offset = 54u + static_cast<size_t>(row) * stride +
                                static_cast<size_t>(column) * 3;
                out[offset] = rows[row][column][0];
                out[offset + 1] = rows[row][column][1];
                out[offset + 2] = rows[row][column][2];
            }
        }
        return out;
    }

    std::vector<unsigned char> BuildBadHugeDibBmp()
    {
        std::vector<unsigned char> out(60, 0);
        out[0] = 'B';
        out[1] = 'M';
        SetLe32(out, 10, 54);
        SetLe32(out, 14, 0x7FFFFFFFu);
        SetLe32(out, 18, 1);
        SetLe32(out, 22, 1);
        SetLe16(out, 26, 1);
        SetLe16(out, 28, 24);
        return out;
    }

    std::vector<unsigned char> BuildBadMaskBmp()
    {
        std::vector<unsigned char> out(70, 0);
        out[0] = 'B';
        out[1] = 'M';
        SetLe32(out, 2, static_cast<unsigned>(out.size()));
        SetLe32(out, 10, 66);
        SetLe32(out, 14, 40);
        SetLe32(out, 18, 1);
        SetLe32(out, 22, 1);
        SetLe16(out, 26, 1);
        SetLe16(out, 28, 32);
        SetLe32(out, 30, 3);
        SetLe32(out, 34, 4);
        // masks at 54/58/62 stay zero.
        return out;
    }

    std::vector<unsigned char> BuildBadMaskBitsBmp()
    {
        std::vector<unsigned char> out(70, 0);
        out[0] = 'B';
        out[1] = 'M';
        SetLe32(out, 2, static_cast<unsigned>(out.size()));
        SetLe32(out, 10, 66);
        SetLe32(out, 14, 40);
        SetLe32(out, 18, 1);
        SetLe32(out, 22, 1);
        SetLe16(out, 26, 1);
        SetLe16(out, 28, 16);
        SetLe32(out, 30, 3);
        SetLe32(out, 34, 4);
        SetLe32(out, 54, 0x001F0000u);
        SetLe32(out, 58, 0x000007E0u);
        SetLe32(out, 62, 0x0000001Fu);
        return out;
    }

    std::vector<unsigned char> BuildTgaHeaderOnly(int width, int height, int imageType)
    {
        std::vector<unsigned char> out(18, 0);
        out[2] = static_cast<unsigned char>(imageType);
        SetLe16(out, 12, static_cast<unsigned>(width));
        SetLe16(out, 14, static_cast<unsigned>(height));
        out[16] = 24;
        return out;
    }

    template <typename T>
    class TestComRef
    {
    public:
        TestComRef() = default;
        ~TestComRef()
        {
            if (pointer != nullptr)
                pointer->Release();
        }
        T** Put() { return &pointer; }
        T* Get() const { return pointer; }
        T* operator->() const { return pointer; }
    private:
        T* pointer = nullptr;
    };

    struct TestDecodedPng
    {
        bool ok = false;
        std::string error;
        int width = 0;
        int height = 0;
        std::vector<unsigned char> rgba;
    };

    TestDecodedPng DecodePngBody(const std::string& body)
    {
        TestDecodedPng result;
        const unsigned char signature[8] = {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A};
        if (body.size() < 33 ||
            std::memcmp(body.data(), signature, 8) != 0 ||
            std::memcmp(body.data() + 12, "IHDR", 4) != 0)
        {
            result.error = "bad PNG magic or IHDR";
            return result;
        }
        auto readBe32 = [&](size_t offset) -> unsigned {
            return (static_cast<unsigned char>(body[offset]) << 24) |
                   (static_cast<unsigned char>(body[offset + 1]) << 16) |
                   (static_cast<unsigned char>(body[offset + 2]) << 8) |
                   static_cast<unsigned char>(body[offset + 3]);
        };
        result.width = static_cast<int>(readBe32(16));
        result.height = static_cast<int>(readBe32(20));
        if (body[24] != 8 || body[25] != 6)
        {
            result.error = "PNG IHDR is not 8-bit RGBA";
            return result;
        }
        std::vector<BYTE> buffer(body.begin(), body.end());
        try
        {
            TestComRef<IWICImagingFactory> factory;
            HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr,
                                          CLSCTX_INPROC_SERVER, IID_IWICImagingFactory,
                                          reinterpret_cast<void**>(factory.Put()));
            if (FAILED(hr))
            {
                result.error = "WIC factory failed";
                return result;
            }
            TestComRef<IWICStream> stream;
            hr = factory->CreateStream(stream.Put());
            if (FAILED(hr) ||
                FAILED(stream->InitializeFromMemory(buffer.data(),
                                                     static_cast<DWORD>(buffer.size()))))
            {
                result.error = "WIC stream failed";
                return result;
            }
            TestComRef<IWICBitmapDecoder> decoder;
            hr = factory->CreateDecoderFromStream(stream.Get(), nullptr,
                                                  WICDecodeMetadataCacheOnDemand, decoder.Put());
            if (FAILED(hr))
            {
                result.error = "WIC decoder failed";
                return result;
            }
            TestComRef<IWICBitmapFrameDecode> frame;
            hr = decoder->GetFrame(0, frame.Put());
            if (FAILED(hr))
            {
                result.error = "WIC frame failed";
                return result;
            }
            UINT width = 0;
            UINT height = 0;
            hr = frame->GetSize(&width, &height);
            if (FAILED(hr) || width == 0 || height == 0 ||
                static_cast<int>(width) != result.width ||
                static_cast<int>(height) != result.height)
            {
                result.error = "WIC dimensions mismatch";
                return result;
            }
            TestComRef<IWICFormatConverter> converter;
            hr = factory->CreateFormatConverter(converter.Put());
            if (FAILED(hr) ||
                FAILED(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppBGRA,
                                             WICBitmapDitherTypeNone, nullptr, 0,
                                             WICBitmapPaletteTypeCustom)))
            {
                result.error = "WIC converter failed";
                return result;
            }
            std::vector<unsigned char> bgra(static_cast<size_t>(width) * height * 4u);
            hr = converter->CopyPixels(nullptr, width * 4u, static_cast<UINT>(bgra.size()),
                                       bgra.data());
            if (FAILED(hr))
            {
                result.error = "WIC CopyPixels failed";
                return result;
            }
            result.rgba.resize(bgra.size());
            for (size_t index = 0; index < bgra.size(); index += 4)
            {
                result.rgba[index] = bgra[index + 2];
                result.rgba[index + 1] = bgra[index + 1];
                result.rgba[index + 2] = bgra[index];
                result.rgba[index + 3] = bgra[index + 3];
            }
            result.ok = true;
        }
        catch (...)
        {
            result.error = "WIC exception";
        }
        return result;
    }

    std::string RunUiStaticChecks(int port, const std::wstring& uiRootW)
    {
        auto fetch = [&](const char* label, const char* method, const std::string& path,
                         int expectedStatus, HttpTestResponse& response,
                         const std::string& extraHeaders = std::string()) -> std::string {
            if (!HttpCallTo("127.0.0.1", port, method, path, "", response, 4000, extraHeaders))
                return std::string(label) + ": request failed (" + response.error + ")";
            Say("[test-host] http ui %s: %s %s -> %d %s\n", label, method, path.c_str(),
                response.status,
                response.body.size() > 160 ? response.body.substr(0, 160).c_str()
                                           : response.body.c_str());
            if (response.status != expectedStatus)
                return std::string(label) + ": status " + std::to_string(response.status) +
                       ", expected " + std::to_string(expectedStatus) + " (body: " +
                       response.body + ")";
            return std::string();
        };
        auto expectHeader = [&](const HttpTestResponse& response, const char* label,
                                const char* name, const char* expected) -> std::string {
            std::string value = HttpHeaderValue(response, name);
            if (value == expected)
                return std::string();
            return std::string(label) + ": header " + name + " is '" + value +
                   "', expected '" + expected + "'";
        };

        const char* indexBody =
            "<!DOCTYPE html>\n<html><body><h1>httptest-ui</h1></body></html>\n";
        HttpTestResponse index;
        std::string problem = fetch("index", "GET", "/ui/httptest/index.html", 200, index);
        if (!problem.empty())
            return problem;
        if (index.body != indexBody)
            return "ui index: body [" + index.body + "], expected [" + indexBody + "]";
        problem = expectHeader(index, "ui index", "Content-Type", "text/html; charset=utf-8");
        if (!problem.empty())
            return problem;
        problem = expectHeader(index, "ui index", "Cache-Control", "no-cache");
        if (!problem.empty())
            return problem;
        problem = expectHeader(index, "ui index", "X-Content-Type-Options", "nosniff");
        if (!problem.empty())
            return problem;
        std::string indexLength = std::to_string(std::strlen(indexBody));
        problem = expectHeader(index, "ui index", "Content-Length", indexLength.c_str());
        if (!problem.empty())
            return problem;
        std::string indexEtag = HttpHeaderValue(index, "ETag");
        if (indexEtag.empty())
            return "ui index: no ETag header";
        Say("[test-host] http ui index etag: %s\n", indexEtag.c_str());

        // HEAD answers the same headers with an empty body.
        HttpTestResponse head;
        problem = fetch("index HEAD", "HEAD", "/ui/httptest/index.html", 200, head);
        if (!problem.empty())
            return problem;
        if (!head.body.empty())
            return "ui index HEAD wrote a body";
        problem = expectHeader(head, "ui index HEAD", "Content-Type",
                               "text/html; charset=utf-8");
        if (!problem.empty())
            return problem;
        problem = expectHeader(head, "ui index HEAD", "Content-Length", indexLength.c_str());
        if (!problem.empty())
            return problem;
        problem = expectHeader(head, "ui index HEAD", "Cache-Control", "no-cache");
        if (!problem.empty())
            return problem;
        {
            std::string headEtag = HttpHeaderValue(head, "ETag");
            if (headEtag != indexEtag)
                return "ui index HEAD ETag '" + headEtag + "' differs from GET '" + indexEtag + "'";
        }

        // If-None-Match answers 304 with the cache headers and no body; another tag serves the file.
        HttpTestResponse cached;
        problem = fetch("index 304", "GET", "/ui/httptest/index.html", 304, cached,
                        "If-None-Match: " + indexEtag + "\r\n");
        if (!problem.empty())
            return problem;
        if (!cached.body.empty())
            return "ui index 304 wrote a body";
        problem = expectHeader(cached, "ui index 304", "ETag", indexEtag.c_str());
        if (!problem.empty())
            return problem;
        problem = expectHeader(cached, "ui index 304", "Cache-Control", "no-cache");
        if (!problem.empty())
            return problem;
        HttpTestResponse headCached;
        problem = fetch("index HEAD 304", "HEAD", "/ui/httptest/index.html", 304, headCached,
                        "If-None-Match: " + indexEtag + "\r\n");
        if (!problem.empty())
            return problem;
        if (!headCached.body.empty())
            return "ui index HEAD 304 wrote a body";
        HttpTestResponse stale;
        problem = fetch("index stale tag", "GET", "/ui/httptest/index.html", 200, stale,
                        "If-None-Match: \"stale\"\r\n");
        if (!problem.empty())
            return problem;
        if (stale.body != indexBody)
            return "ui index stale tag body [" + stale.body + "]";
        HttpTestResponse wildcard;
        problem = fetch("index star tag", "GET", "/ui/httptest/index.html", 304, wildcard,
                        "If-None-Match: *\r\n");
        if (!problem.empty())
            return problem;

        // Directory paths serve index.html when present; a directory without one is 404.
        const char* panelBody =
            "<!DOCTYPE html>\n<html><body><h1>httptest-panel</h1></body></html>\n";
        HttpTestResponse rootDir;
        problem = fetch("root directory", "GET", "/ui/httptest/", 200, rootDir);
        if (!problem.empty())
            return problem;
        if (rootDir.body != indexBody)
            return "ui root directory body [" + rootDir.body + "]";
        problem = expectHeader(rootDir, "ui root directory", "Content-Type",
                               "text/html; charset=utf-8");
        if (!problem.empty())
            return problem;
        HttpTestResponse panelDir;
        problem = fetch("panel directory", "GET", "/ui/httptest/panel/", 200, panelDir);
        if (!problem.empty())
            return problem;
        if (panelDir.body != panelBody)
            return "ui panel directory body [" + panelDir.body + "]";
        HttpTestResponse noIndex;
        problem = fetch("no listing", "GET", "/ui/httptest/noindex/", 404, noIndex);
        if (!problem.empty())
            return problem;
        if (noIndex.body.find("\"status\":404") == std::string::npos)
            return "ui no listing body is not a 404 JSON error: " + noIndex.body;
        HttpTestResponse noIndexBare;
        problem = fetch("no listing bare", "GET", "/ui/httptest/noindex", 404, noIndexBare);
        if (!problem.empty())
            return problem;
        HttpTestResponse keep;
        problem = fetch("noindex keep file", "GET", "/ui/httptest/noindex/keep.txt", 200, keep);
        if (!problem.empty())
            return problem;
        if (keep.body != "httptest-noindex\n")
            return "ui noindex/keep.txt body [" + keep.body + "]";

        // Content type by extension; unknown extensions are application/octet-stream.
        struct TypeCase
        {
            const char* path;
            const char* contentType;
            const char* body;
        };
        const TypeCase types[] = {
            { "/ui/httptest/assets/app.js", "text/javascript; charset=utf-8",
              "var ui = \"httptest-js\";\n" },
            { "/ui/httptest/types/page.html", "text/html; charset=utf-8", "fixture-html\n" },
            { "/ui/httptest/types/style.css", "text/css; charset=utf-8", "fixture-css\n" },
            { "/ui/httptest/types/app.mjs", "text/javascript; charset=utf-8", "fixture-mjs\n" },
            { "/ui/httptest/types/data.json", "application/json; charset=utf-8", "fixture-json\n" },
            { "/ui/httptest/types/icon.svg", "image/svg+xml", "fixture-svg\n" },
            { "/ui/httptest/types/image.png", "image/png", "fixture-png\n" },
            { "/ui/httptest/types/image.jpg", "image/jpeg", "fixture-jpg\n" },
            { "/ui/httptest/types/image.jpeg", "image/jpeg", "fixture-jpeg\n" },
            { "/ui/httptest/types/image.webp", "image/webp", "fixture-webp\n" },
            { "/ui/httptest/types/image.gif", "image/gif", "fixture-gif\n" },
            { "/ui/httptest/types/favicon.ico", "image/x-icon", "fixture-ico\n" },
            { "/ui/httptest/types/font.woff", "font/woff", "fixture-woff\n" },
            { "/ui/httptest/types/font.woff2", "font/woff2", "fixture-woff2\n" },
            { "/ui/httptest/types/font.ttf", "font/ttf", "fixture-ttf\n" },
            { "/ui/httptest/types/font.otf", "font/otf", "fixture-otf\n" },
            { "/ui/httptest/types/app.js.map", "application/json; charset=utf-8",
              "fixture-map\n" },
            { "/ui/httptest/types/app.wasm", "application/wasm", "fixture-wasm\n" },
            { "/ui/httptest/types/note.txt", "text/plain; charset=utf-8", "fixture-txt\n" },
            { "/ui/httptest/types/clip.wav", "audio/wav", "fixture-wav\n" },
            { "/ui/httptest/types/clip.ogg", "audio/ogg", "fixture-ogg\n" },
            { "/ui/httptest/types/clip.mp3", "audio/mpeg", "fixture-mp3\n" },
            { "/ui/httptest/types/blob.bin", "application/octet-stream", "fixture-bin\n" },
        };
        for (const TypeCase& item : types)
        {
            HttpTestResponse response;
            problem = fetch(item.path, "GET", item.path, 200, response);
            if (!problem.empty())
                return problem;
            if (response.body != item.body)
                return std::string(item.path) + ": body [" + response.body + "]";
            problem = expectHeader(response, item.path, "Content-Type", item.contentType);
            if (!problem.empty())
                return problem;
            if (HttpHeaderValue(response, "ETag").empty())
                return std::string(item.path) + ": no ETag header";
        }

        // Replacing a file changes the ETag, so a stale conditional request serves the new bytes.
        struct RuntimeFileCleanup
        {
            std::wstring path;
            ~RuntimeFileCleanup()
            {
                if (!path.empty())
                    DeleteFileW(path.c_str());
            }
        } runtimeCleanup;
        runtimeCleanup.path = uiRootW + L"\\runtime.txt";
        auto writeRuntime = [&](const char* content) -> bool {
            const std::wstring path = runtimeCleanup.path;
            HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                                      FILE_ATTRIBUTE_NORMAL, nullptr);
            if (file == INVALID_HANDLE_VALUE)
                return false;
            DWORD length = static_cast<DWORD>(std::strlen(content));
            DWORD written = 0;
            bool ok = WriteFile(file, content, length, &written, nullptr) && written == length;
            CloseHandle(file);
            return ok;
        };
        if (!writeRuntime("runtime-one\n"))
            return "could not write the UI runtime fixture file";
        HttpTestResponse runtimeFirst;
        problem = fetch("runtime first", "GET", "/ui/httptest/runtime.txt", 200, runtimeFirst);
        if (!problem.empty())
            return problem;
        if (runtimeFirst.body != "runtime-one\n")
            return "ui runtime first body [" + runtimeFirst.body + "]";
        std::string runtimeEtag = HttpHeaderValue(runtimeFirst, "ETag");
        if (runtimeEtag.empty())
            return "ui runtime first: no ETag header";
        unsigned long long runtimeTime = GetTestFileTimeValue(runtimeCleanup.path);
        if (runtimeTime == 0)
            return "could not read the UI runtime fixture time";
        if (!writeRuntime("runtime-two-longer\n"))
            return "could not rewrite the UI runtime fixture file";
        if (!SetTestFileTimeValue(runtimeCleanup.path, runtimeTime + 20000000ULL))
            return "could not set the UI runtime fixture time";
        HttpTestResponse runtimeSecond;
        problem = fetch("runtime rewritten", "GET", "/ui/httptest/runtime.txt", 200, runtimeSecond,
                        "If-None-Match: " + runtimeEtag + "\r\n");
        if (!problem.empty())
            return problem;
        if (runtimeSecond.body != "runtime-two-longer\n")
            return "ui runtime rewritten body [" + runtimeSecond.body + "]";
        if (HttpHeaderValue(runtimeSecond, "ETag") == runtimeEtag)
            return "ui runtime rewrite kept the old ETag";
        DeleteFileW((uiRootW + L"\\runtime.txt").c_str());

        // Path safety: traversal, encoded traversal and separators, drive/absolute paths and
        // reparse-point escapes are 404.
        const char* deniedPaths[] = {
            "/ui/httptest/../Http.dll",
            "/ui/httptest/panel/../../Http.dll",
            "/ui/httptest/./../Http.dll",
            "/ui/httptest/..%2fHttp.dll",
            "/ui/httptest/%2e%2e/Http.dll",
            "/ui/httptest/%2E%2E/Http.dll",
            "/ui/httptest/%2e%2e%2fHttp.dll",
            "/ui/httptest/..%5cHttp.dll",
            "/ui/httptest/%2fetc/passwd",
            "/ui/httptest/%5cwindows/win.ini",
            "/ui/httptest/assets%2f..%2f..%2fHttp.dll",
            "/ui/httptest/assets%5c..%5cHttp.dll",
            "/ui/httptest/C:/Windows/win.ini",
            "/ui/httptest/C:%5cWindows%5cwin.ini",
            "/ui/httptest/linked/secret.txt",
            "/ui/httptest/linked",
            "/ui/httptest//../Http.dll",
        };
        for (const char* path : deniedPaths)
        {
            HttpTestResponse response;
            problem = fetch(path, "GET", path, 404, response);
            if (!problem.empty())
                return problem;
            if (response.body.find("\"status\":404") == std::string::npos)
                return std::string("denied path ") + path + " body is not a 404 JSON error: " +
                       response.body;
        }

        // Another loaded mod's UI tree is served on its own prefix (shared local origin).
        HttpTestResponse otherMod;
        problem = fetch("other active mod", "GET", "/ui/httpdup/index.html", 200, otherMod);
        if (!problem.empty())
            return problem;
        const char* otherBody =
            "<!DOCTYPE html>\n<html><body><h1>httpdup-ui</h1></body></html>\n";
        if (otherMod.body != otherBody)
            return "ui other active mod body [" + otherMod.body + "]";
        problem = expectHeader(otherMod, "ui other active mod", "Content-Type",
                               "text/html; charset=utf-8");
        if (!problem.empty())
            return problem;
        HttpTestResponse headMissing;
        problem = fetch("index HEAD missing", "HEAD", "/ui/httptest/missing.html", 404,
                        headMissing);
        if (!problem.empty())
            return problem;
        if (!headMissing.body.empty())
            return "ui index HEAD missing wrote a body";
        problem = expectHeader(headMissing, "ui index HEAD missing", "Content-Type",
                               "application/json; charset=utf-8");
        if (!problem.empty())
            return problem;

        // Only configured mods are served: unknown/unloaded mods and missing files in a loaded
        // mod are 404 (another loaded mod's prefix is served above; its missing asset is not).
        const char* missingPaths[] = {
            "/ui/nosuch/index.html",
            "/ui/disabled/secret.txt",
            "/ui/good/index.html",
            "/ui/httpdup/assets/app.js",
            "/ui/",
        };
        for (const char* path : missingPaths)
        {
            HttpTestResponse response;
            problem = fetch(path, "GET", path, 404, response);
            if (!problem.empty())
                return problem;
        }

        // No write routes: POST to a UI file is 405 and the file is unchanged.
        HttpTestResponse post;
        problem = fetch("post refused", "POST", "/ui/httptest/index.html", 405, post);
        if (!problem.empty())
            return problem;
        {
            HttpTestResponse afterPost;
            problem = fetch("index after post", "GET", "/ui/httptest/index.html", 200, afterPost);
            if (!problem.empty())
                return problem;
            if (afterPost.body != indexBody)
                return "ui index changed after POST";
        }
        return std::string();
    }

    std::string RunAssetChecks(int port, const std::wstring& gameRootW,
                              const std::wstring& assetModOneRootW,
                              const std::wstring& assetModTwoRootW,
                              const std::wstring& assetOutsideW,
                              const std::wstring& cacheRootW)
    {
        auto fetch = [&](const char* label, const char* method, const std::string& path,
                         int expectedStatus, HttpTestResponse& response,
                         const std::string& extraHeaders = std::string()) -> std::string {
            if (!HttpCallTo("127.0.0.1", port, method, path, "", response, 4000, extraHeaders))
                return std::string(label) + ": request failed (" + response.error + ")";
            Say("[test-host] http asset %s: %s %s -> %d %s\n", label, method, path.c_str(),
                response.status,
                response.body.size() > 120 ? response.body.substr(0, 120).c_str()
                                           : response.body.c_str());
            if (response.status != expectedStatus)
                return std::string(label) + ": status " + std::to_string(response.status) +
                       ", expected " + std::to_string(expectedStatus) + " (body: " +
                       response.body + ")";
            return std::string();
        };
        auto expectHeader = [&](const HttpTestResponse& response, const char* label,
                                const char* name, const std::string& expected) -> std::string {
            std::string value = HttpHeaderValue(response, name);
            if (value == expected)
                return std::string();
            return std::string(label) + ": header " + name + " is '" + value +
                   "', expected '" + expected + "'";
        };
        auto expectAsset = [&](const char* label, const std::string& path, const char* contentType,
                               const std::string& body) -> std::string {
            HttpTestResponse response;
            std::string problem = fetch(label, "GET", path, 200, response);
            if (!problem.empty())
                return problem;
            if (response.body != body)
                return std::string(label) + ": body [" + response.body + "], expected [" + body + "]";
            problem = expectHeader(response, label, "Content-Type", contentType);
            if (!problem.empty())
                return problem;
            problem = expectHeader(response, label, "Cache-Control", "private, max-age=3600");
            if (!problem.empty())
                return problem;
            problem = expectHeader(response, label, "X-Content-Type-Options", "nosniff");
            if (!problem.empty())
                return problem;
            if (HttpHeaderValue(response, "ETag").empty())
                return std::string(label) + ": no ETag header";
            return std::string();
        };
        auto expectMissing = [&](const char* label, const std::string& path) -> std::string {
            HttpTestResponse response;
            std::string problem = fetch(label, "GET", path, 404, response);
            if (!problem.empty())
                return problem;
            if (response.body.find("\"status\":404") == std::string::npos)
                return std::string(label) + ": body is not a 404 JSON error: " + response.body;
            return expectHeader(response, label, "X-Content-Type-Options", "nosniff");
        };
        auto expectRange = [&](const char* label, const std::string& path, const char* range,
                               int expectedStatus, const std::string& expectedBody,
                               const char* expectedRange) -> std::string {
            HttpTestResponse response;
            std::string problem = fetch(label, "GET", path, expectedStatus, response,
                                        std::string("Range: ") + range + "\r\n");
            if (!problem.empty())
                return problem;
            if (expectedStatus == 416)
            {
                if (response.body.find("\"status\":416") == std::string::npos)
                    return std::string(label) + ": body is not a 416 JSON error: " +
                           response.body;
            }
            else if (response.body != expectedBody)
            {
                return std::string(label) + ": body [" + response.body + "], expected [" +
                       expectedBody + "]";
            }
            problem = expectHeader(response, label, "Content-Range", expectedRange);
            if (!problem.empty())
                return problem;
            problem = expectHeader(response, label, "Accept-Ranges", "bytes");
            if (!problem.empty())
                return problem;
            problem = expectHeader(response, label, "X-Content-Type-Options", "nosniff");
            if (!problem.empty())
                return problem;
            if (expectedStatus == 206 &&
                HttpHeaderValue(response, "ETag").empty())
                return std::string(label) + ": no ETag header";
            return std::string();
        };

        // Overlay: the later configured mod wins over the earlier mod and the game install.
        std::string problem = expectAsset("overlay later mod", "/game/assets/gfx/overlay.png",
                                          "image/png", "mod-later-overlay\n");
        if (!problem.empty())
            return problem;
        problem = expectAsset("early mod only", "/game/assets/gfx/modone.png", "image/png",
                              "mod-early-only\n");
        if (!problem.empty())
            return problem;
        problem = expectAsset("later mod only", "/game/assets/gfx/modtwo.png", "image/png",
                              "mod-later-only\n");
        if (!problem.empty())
            return problem;
        problem = expectAsset("early mod beats game", "/game/assets/gfx/precedence.png",
                              "image/png", "mod-early-precedence\n");
        if (!problem.empty())
            return problem;
        problem = expectAsset("mod sound overlay", "/game/assets/sound/over.wav", "audio/wav",
                              "mod-later-sound");
        if (!problem.empty())
            return problem;
        problem = expectAsset("mod music overlay", "/game/assets/music/over.ogg", "audio/ogg",
                              "mod-later-ogg");
        if (!problem.empty())
            return problem;
        problem = expectAsset("mod data overlay", "/game/assets/data/localisation/over.txt",
                              "text/plain", "later-over-txt");
        if (!problem.empty())
            return problem;
        problem = expectAsset("mod data csv overlay", "/game/assets/data/common/over.csv",
                              "text/csv", "later,over");
        if (!problem.empty())
            return problem;
        problem = expectAsset("early mod data unique", "/game/assets/data/common/early.csv",
                              "text/csv", "early,csv");
        if (!problem.empty())
            return problem;
        problem = expectAsset("early mod interface", "/game/assets/data/interface/early.gui",
                              "application/octet-stream", "early-gui");
        if (!problem.empty())
            return problem;
        problem = expectAsset("early mod history", "/game/assets/data/history/early.yml",
                              "application/octet-stream", "early-yml");
        if (!problem.empty())
            return problem;
        problem = expectAsset("early mod map", "/game/assets/data/map/early.json",
                              "application/json", "{\"early\":true}");
        if (!problem.empty())
            return problem;

        // Game install fallback and pass-through image types.
        problem = expectAsset("game png", "/game/assets/gfx/game.png", "image/png", "game-png\n");
        if (!problem.empty())
            return problem;
        const char* gfxPassThrough[] = {
            "/game/assets/gfx/game.jpg", "/game/assets/gfx/game.jpeg",
            "/game/assets/gfx/game.webp", "/game/assets/gfx/interface/nested.gif",
        };
        const char* gfxContentTypes[] = {
            "image/jpeg", "image/jpeg", "image/webp", "image/gif",
        };
        const char* gfxBodies[] = {
            "game-jpg\n", "game-jpeg\n", "game-webp\n", "game-nested-gif\n",
        };
        for (int index = 0; index < 4; ++index)
        {
            problem = expectAsset(gfxPassThrough[index], gfxPassThrough[index],
                                  gfxContentTypes[index], gfxBodies[index]);
            if (!problem.empty())
                return problem;
        }

        // Fonts: mod fonts, mod gfx\fonts, game install fonts and game gfx\fonts scalable fonts.
        problem = expectAsset("mod early font", "/game/assets/fonts/modearly.woff", "font/woff",
                              "early-woff");
        if (!problem.empty())
            return problem;
        problem = expectAsset("mod later font", "/game/assets/fonts/modlater.woff2",
                              "font/woff2", "later-woff2");
        if (!problem.empty())
            return problem;
        problem = expectAsset("mod gfx fonts", "/game/assets/fonts/modgfx.ttf", "font/ttf",
                              "early-gfx-ttf");
        if (!problem.empty())
            return problem;
        problem = expectAsset("game ttf", "/game/assets/fonts/game.ttf", "font/ttf", "game-ttf");
        if (!problem.empty())
            return problem;
        problem = expectAsset("game otf", "/game/assets/fonts/game.otf", "font/otf", "game-otf");
        if (!problem.empty())
            return problem;
        problem = expectAsset("game woff", "/game/assets/fonts/game.woff", "font/woff",
                              "game-woff");
        if (!problem.empty())
            return problem;
        problem = expectAsset("game woff2", "/game/assets/fonts/game.woff2", "font/woff2",
                              "game-woff2");
        if (!problem.empty())
            return problem;
        problem = expectAsset("game gfx fonts", "/game/assets/fonts/gamefont.ttf", "font/ttf",
                              "game-gfx-ttf\n");
        if (!problem.empty())
            return problem;
        problem = expectMissing("bitmap fnt refused", "/game/assets/fonts/Arial12.fnt");
        if (!problem.empty())
            return problem;
        problem = expectMissing("bitmap font tga refused", "/game/assets/fonts/Arial12.tga");
        if (!problem.empty())
            return problem;

        // Data root subfolders and content types.
        problem = expectAsset("data localisation", "/game/assets/data/localisation/english/game.txt",
                              "text/plain", "loc-game\n");
        if (!problem.empty())
            return problem;
        problem = expectAsset("data common csv", "/game/assets/data/common/game.csv", "text/csv",
                              "a,b\n");
        if (!problem.empty())
            return problem;
        problem = expectAsset("data history yml", "/game/assets/data/history/game.yml",
                              "application/octet-stream", "yml-data");
        if (!problem.empty())
            return problem;
        problem = expectAsset("data interface gui", "/game/assets/data/interface/game.gui",
                              "application/octet-stream", "gui-data");
        if (!problem.empty())
            return problem;
        problem = expectAsset("data map json", "/game/assets/data/map/game.json",
                              "application/json", "{\"x\":1}\n");
        if (!problem.empty())
            return problem;

        // Same relative path in different owners gets a different ETag even with identical
        // size and write time (owner identity is part of the tag).
        if (!assetModTwoRootW.empty() && !assetModOneRootW.empty())
        {
            const std::wstring earlyOverlay = assetModOneRootW + L"\\gfx\\overlay.png";
            const std::wstring laterOverlay = assetModTwoRootW + L"\\gfx\\overlay.png";
            HANDLE first = CreateFileW(earlyOverlay.c_str(), FILE_READ_ATTRIBUTES,
                                       FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                       nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            bool aligned = false;
            if (first != INVALID_HANDLE_VALUE)
            {
                FILETIME writeTime{};
                if (GetFileTime(first, nullptr, nullptr, &writeTime))
                {
                    HANDLE second = CreateFileW(laterOverlay.c_str(), FILE_WRITE_ATTRIBUTES,
                                                FILE_SHARE_READ | FILE_SHARE_WRITE |
                                                    FILE_SHARE_DELETE,
                                                nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL,
                                                nullptr);
                    if (second != INVALID_HANDLE_VALUE)
                    {
                        aligned = SetFileTime(second, nullptr, nullptr, &writeTime) != 0;
                        CloseHandle(second);
                    }
                }
                CloseHandle(first);
            }
            if (!aligned)
                return "could not align the overlay fixture write times";
            HttpTestResponse later;
            problem = fetch("overlay owner later", "GET", "/game/assets/gfx/overlay.png", 200,
                            later);
            if (!problem.empty())
                return problem;
            std::string laterEtag = HttpHeaderValue(later, "ETag");
            const std::wstring parked = laterOverlay + L".parked";
            if (!MoveFileExW(laterOverlay.c_str(), parked.c_str(), 0))
                return "could not park the later mod overlay fixture";
            HttpTestResponse early;
            problem = fetch("overlay owner early", "GET", "/game/assets/gfx/overlay.png", 200,
                            early);
            BOOL restored = MoveFileExW(parked.c_str(), laterOverlay.c_str(), 0);
            if (!problem.empty())
                return problem;
            if (!restored)
                return "could not restore the later mod overlay fixture";
            if (early.body != "mod-early-overlay\n")
                return "asset overlay early owner body [" + early.body + "]";
            std::string earlyEtag = HttpHeaderValue(early, "ETag");
            if (earlyEtag.empty() || earlyEtag == laterEtag)
                return "asset overlay ETag did not change with the owner";
        }

        // ETag / Cache-Control / If-None-Match on the asset route.
        HttpTestResponse png;
        problem = fetch("png etag", "GET", "/game/assets/gfx/game.png", 200, png);
        if (!problem.empty())
            return problem;
        std::string pngEtag = HttpHeaderValue(png, "ETag");
        if (pngEtag.empty())
            return "asset png: no ETag header";
        HttpTestResponse cached;
        problem = fetch("png 304", "GET", "/game/assets/gfx/game.png", 304, cached,
                        "If-None-Match: " + pngEtag + "\r\n");
        if (!problem.empty())
            return problem;
        if (!cached.body.empty())
            return "asset png 304 wrote a body";
        problem = expectHeader(cached, "asset png 304", "ETag", pngEtag);
        if (!problem.empty())
            return problem;
        problem = expectHeader(cached, "asset png 304", "Cache-Control",
                               "private, max-age=3600");
        if (!problem.empty())
            return problem;
        problem = expectHeader(cached, "asset png 304", "X-Content-Type-Options", "nosniff");
        if (!problem.empty())
            return problem;
        HttpTestResponse stale;
        problem = fetch("png stale tag", "GET", "/game/assets/gfx/game.png", 200, stale,
                        "If-None-Match: \"stale\"\r\n");
        if (!problem.empty())
            return problem;
        if (stale.body != "game-png\n")
            return "asset png stale tag body [" + stale.body + "]";

        // Audio content types and ranges: 206 with Content-Range, clamped end, suffix and open
        // ranges.
        problem = expectAsset("audio mp3", "/game/assets/sound/game.mp3", "audio/mpeg",
                              "game-mp3\n");
        if (!problem.empty())
            return problem;
        problem = expectAsset("music wav", "/game/assets/music/game.wav", "audio/wav",
                              "music-wav\n");
        if (!problem.empty())
            return problem;
        const char* wavPath = "/game/assets/sound/game.wav";
        HttpTestResponse fullWav;
        problem = fetch("wav full", "GET", wavPath, 200, fullWav);
        if (!problem.empty())
            return problem;
        if (fullWav.body != "0123456789")
            return "asset wav body [" + fullWav.body + "]";
        problem = expectHeader(fullWav, "asset wav full", "Content-Type", "audio/wav");
        if (!problem.empty())
            return problem;
        problem = expectHeader(fullWav, "asset wav full", "Accept-Ranges", "bytes");
        if (!problem.empty())
            return problem;
        problem = expectHeader(fullWav, "asset wav full", "Cache-Control",
                               "private, max-age=3600");
        if (!problem.empty())
            return problem;
        problem = expectHeader(fullWav, "asset wav full", "X-Content-Type-Options", "nosniff");
        if (!problem.empty())
            return problem;
        std::string wavEtag = HttpHeaderValue(fullWav, "ETag");
        if (wavEtag.empty())
            return "asset wav: no ETag header";
        HttpTestResponse headWav;
        problem = fetch("wav HEAD", "HEAD", wavPath, 200, headWav);
        if (!problem.empty())
            return problem;
        if (!headWav.body.empty())
            return "asset wav HEAD wrote a body";
        problem = expectHeader(headWav, "asset wav HEAD", "Content-Type", "audio/wav");
        if (!problem.empty())
            return problem;
        problem = expectHeader(headWav, "asset wav HEAD", "Content-Length", "10");
        if (!problem.empty())
            return problem;
        problem = expectHeader(headWav, "asset wav HEAD", "ETag", wavEtag);
        if (!problem.empty())
            return problem;
        problem = expectHeader(headWav, "asset wav HEAD", "Accept-Ranges", "bytes");
        if (!problem.empty())
            return problem;
        HttpTestResponse headRange;
        problem = fetch("wav HEAD range", "HEAD", wavPath, 206, headRange,
                        "Range: bytes=2-5\r\n");
        if (!problem.empty())
            return problem;
        if (!headRange.body.empty())
            return "asset wav HEAD range wrote a body";
        problem = expectHeader(headRange, "asset wav HEAD range", "Content-Range",
                               "bytes 2-5/10");
        if (!problem.empty())
            return problem;
        problem = expectHeader(headRange, "asset wav HEAD range", "Content-Length", "4");
        if (!problem.empty())
            return problem;
        problem = expectHeader(headRange, "asset wav HEAD range", "Content-Type", "audio/wav");
        if (!problem.empty())
            return problem;

        const char* rangeCases[][4] = {
            {"bytes=2-5", "2345", "bytes 2-5/10"},
            {"bytes=7-", "789", "bytes 7-9/10"},
            {"bytes=-3", "789", "bytes 7-9/10"},
            {"bytes=8-100", "89", "bytes 8-9/10"},
            {"bytes=0-0", "0", "bytes 0-0/10"},
        };
        for (const auto& item : rangeCases)
        {
            problem = expectRange(item[0], wavPath, item[0], 206, item[1], item[2]);
            if (!problem.empty())
                return problem;
        }
        HttpTestResponse rangeCache;
        problem = fetch("wav range 304", "GET", wavPath, 304, rangeCache,
                        "If-None-Match: " + wavEtag + "\r\nRange: bytes=0-1\r\n");
        if (!problem.empty())
            return problem;
        if (!rangeCache.body.empty())
            return "asset wav range 304 wrote a body";

        const char* badRanges[] = {
            "bytes=10-", "bytes=5-2", "bytes=abc", "bytes=-",
            "bytes=0-1,3-4", "items=0-1", "bytes=", "bytes=999999999999999999999-",
        };
        for (const char* range : badRanges)
        {
            problem = expectRange(range, wavPath, range, 416, "", "bytes */10");
            if (!problem.empty())
                return problem;
        }
        problem = expectRange("music range", "/game/assets/music/game.ogg", "bytes=0-1", 206,
                              "01", "bytes 0-1/10");
        if (!problem.empty())
            return problem;
        HttpTestResponse musicRange;
        problem = fetch("music range type", "GET", "/game/assets/music/game.ogg", 206,
                        musicRange, "Range: bytes=0-1\r\n");
        if (!problem.empty())
            return problem;
        problem = expectHeader(musicRange, "asset music range", "Content-Type", "audio/ogg");
        if (!problem.empty())
            return problem;
        problem = expectAsset("mod wav range overlay", "/game/assets/sound/over.wav",
                              "audio/wav", "mod-later-sound");
        if (!problem.empty())
            return problem;
        problem = expectRange("mod wav range", "/game/assets/sound/over.wav", "bytes=0-3", 206,
                              "mod-", "bytes 0-3/15");
        if (!problem.empty())
            return problem;
        HttpTestResponse emptyWav;
        problem = fetch("empty wav", "GET", "/game/assets/sound/empty.wav", 200, emptyWav);
        if (!problem.empty())
            return problem;
        if (!emptyWav.body.empty())
            return "asset empty wav body not empty";
        problem = expectRange("empty wav range", "/game/assets/sound/empty.wav", "bytes=0-", 416,
                              "", "bytes */0");
        if (!problem.empty())
            return problem;
        HttpTestResponse pngRange;
        problem = fetch("non-audio range ignored", "GET", "/game/assets/gfx/game.png", 200,
                        pngRange, "Range: bytes=0-1\r\n");
        if (!problem.empty())
            return problem;
        if (pngRange.body != "game-png\n")
            return "asset png with Range body [" + pngRange.body + "]";

        // Size caps: 32 MiB for images/data/fonts, 64 MiB for audio; checked before reading
        // and logged once per source.
        problem = expectMissing("image cap", "/game/assets/gfx/oversize.png");
        if (!problem.empty())
            return problem;
        problem = expectMissing("data cap", "/game/assets/data/localisation/oversize.txt");
        if (!problem.empty())
            return problem;
        problem = expectMissing("font cap", "/game/assets/fonts/oversize.ttf");
        if (!problem.empty())
            return problem;
        problem = expectMissing("audio cap", "/game/assets/sound/oversize.wav");
        if (!problem.empty())
            return problem;
        HttpTestResponse oversizeRange;
        problem = fetch("audio cap with range", "GET", "/game/assets/sound/oversize.wav", 404,
                        oversizeRange, "Range: bytes=0-1\r\n");
        if (!problem.empty())
            return problem;
        int audioCapLines = CountLogLinesContaining("asset 'sound/oversize.wav' is too large");
        if (audioCapLines != 1)
            return "audio oversize logged " + std::to_string(audioCapLines) +
                   " line(s), expected one";
        int imageCapLines = CountLogLinesContaining("asset 'gfx/oversize.png' is too large");
        if (imageCapLines != 1)
            return "image oversize logged " + std::to_string(imageCapLines) +
                   " line(s), expected one";
        int fontCapLines = CountLogLinesContaining("asset 'fonts/oversize.ttf' is too large");
        if (fontCapLines != 1)
            return "font oversize logged " + std::to_string(fontCapLines) +
                   " line(s), expected one";
        HttpTestResponse assetHeadMissing;
        problem = fetch("asset HEAD missing", "HEAD", "/game/assets/gfx/missing.png", 404,
                        assetHeadMissing);
        if (!problem.empty())
            return problem;
        if (!assetHeadMissing.body.empty())
            return "asset HEAD missing wrote a body";
        problem = expectHeader(assetHeadMissing, "asset HEAD missing", "Content-Type",
                               "application/json; charset=utf-8");
        if (!problem.empty())
            return problem;
        problem = expectHeader(assetHeadMissing, "asset HEAD missing",
                               "X-Content-Type-Options", "nosniff");
        if (!problem.empty())
            return problem;

        // Image conversion: DDS/TGA/BMP become image/png with the source-sized ETag,
        // 128 MiB cache under <user dir>\ck2se\cache\assets, 2 concurrent conversions.
        struct ComInitGuard
        {
            HRESULT result;
            ComInitGuard() : result(CoInitializeEx(nullptr, COINIT_MULTITHREADED)) {}
            ~ComInitGuard()
            {
                if (SUCCEEDED(result))
                    CoUninitialize();
            }
        } comInit;
        const unsigned long long baseCacheTime = 132000000000000000ULL;
        const std::wstring hugeCache = cacheRootW + L"\\huge.png";
        const std::wstring lockedCache = cacheRootW + L"\\locked.png";
        const std::wstring dummyOneCache = cacheRootW + L"\\dummy1.png";
        const std::wstring dummyTwoCache = cacheRootW + L"\\dummy2.png";
        struct LockedCacheCleanup
        {
            std::wstring path;
            ~LockedCacheCleanup()
            {
                if (!path.empty())
                {
                    SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_NORMAL);
                    DeleteFileW(path.c_str());
                }
            }
        } lockedCleanup;
        lockedCleanup.path = lockedCache;
        if (!CreateSizedTestFile(hugeCache, 130ULL * 1024 * 1024) ||
            !CreateSizedTestFile(lockedCache, 70ULL * 1024 * 1024) ||
            !CreateSizedTestFile(dummyOneCache, 70ULL * 1024 * 1024) ||
            !CreateSizedTestFile(dummyTwoCache, 70ULL * 1024 * 1024))
            return "could not create the cache eviction fixtures";
        if (!SetTestFileTimeValue(lockedCache, baseCacheTime) ||
            !SetTestFileTimeValue(dummyOneCache, baseCacheTime + 100000000000ULL) ||
            !SetTestFileTimeValue(dummyTwoCache, baseCacheTime + 200000000000ULL) ||
            !SetFileAttributesW(lockedCache.c_str(), FILE_ATTRIBUTE_READONLY))
            return "could not prepare the cache eviction fixture attributes";

        // Concurrent conversions on fresh sources while the game-thread status route answers.
        // A 150 ms test-only delay inside each conversion slot makes the 2-slot limit observable:
        // four conversions under two slots take at least two waves (~300 ms).
        struct DelayEnvCleanup
        {
            ~DelayEnvCleanup()
            {
                SetEnvironmentVariableW(L"CK2NET_ASSET_TEST_DELAY_MS", nullptr);
            }
        } delayEnvCleanup;
        if (!SetEnvironmentVariableW(L"CK2NET_ASSET_TEST_DELAY_MS", L"150"))
            return "could not set the conversion test delay";
        const char* concurrentPaths[4] = {
            "/game/assets/gfx/dxt1.dds",
            "/game/assets/gfx/dxt3.dds",
            "/game/assets/gfx/dxt5.dds",
            "/game/assets/gfx/tga24.tga",
        };
        static const unsigned char pngSignature[8] = {
            0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A,
        };
        HttpTestResponse concurrentResponses[4];
        bool concurrentCalls[4] = {false, false, false, false};
        HttpTestResponse concurrentStatus;
        bool statusCall = false;
        std::atomic<bool> concurrentGo{false};
        std::vector<std::thread> concurrentThreads;
        for (int index = 0; index < 4; ++index)
        {
            concurrentThreads.emplace_back([&, index]() {
                while (!concurrentGo.load())
                    Sleep(1);
                concurrentCalls[index] = HttpCallTo(
                    "127.0.0.1", port, "GET", concurrentPaths[index], "",
                    concurrentResponses[index], 15000);
            });
        }
        concurrentThreads.emplace_back([&]() {
            while (!concurrentGo.load())
                Sleep(1);
            statusCall =
                HttpCallTo("127.0.0.1", port, "GET", "/game/status", "", concurrentStatus, 5000);
        });
        uint64_t concurrentStart = GetTickCount64();
        concurrentGo.store(true);
        for (std::thread& worker : concurrentThreads)
            worker.join();
        uint64_t concurrentElapsed = GetTickCount64() - concurrentStart;
        SetEnvironmentVariableW(L"CK2NET_ASSET_TEST_DELAY_MS", nullptr);
        for (int index = 0; index < 4; ++index)
        {
            if (!concurrentCalls[index] || concurrentResponses[index].status != 200)
                return std::string("concurrent conversion failed: ") + concurrentPaths[index] +
                       " status " + std::to_string(concurrentResponses[index].status) + " " +
                       concurrentResponses[index].error;
            if (concurrentResponses[index].body.size() < 8 ||
                std::memcmp(concurrentResponses[index].body.data(), pngSignature, 8) != 0)
                return std::string("concurrent conversion returned no PNG: ") +
                       concurrentPaths[index];
        }
        if (!statusCall || concurrentStatus.status != 200)
            return "game-thread status request failed during concurrent conversions";
        if (concurrentElapsed < 240)
            return "concurrent conversions finished too fast for the 2-slot limit: " +
                   std::to_string(concurrentElapsed) + " ms";
        Say("[test-host] http asset concurrent conversions: 4 PNGs + status in %llu ms\n",
            static_cast<unsigned long long>(concurrentElapsed));

        // Cache cap: pre-existing over-cap and 210 MiB of entries are reduced under 128 MiB;
        // a read-only entry that cannot be deleted is dropped from the index safely.
        if (GetFileAttributesW(hugeCache.c_str()) != INVALID_FILE_ATTRIBUTES)
            return "cache scan left the over-cap huge.png entry";
        if (GetFileAttributesW(lockedCache.c_str()) == INVALID_FILE_ATTRIBUTES)
            return "read-only locked.png was unexpectedly deleted";
        if (GetFileAttributesW(dummyOneCache.c_str()) != INVALID_FILE_ATTRIBUTES)
            return "cache eviction did not remove the oldest deletable dummy";
        if (GetFileAttributesW(dummyTwoCache.c_str()) == INVALID_FILE_ATTRIBUTES)
            return "cache eviction removed too many dummy entries";
        if (!SetFileAttributesW(lockedCache.c_str(), FILE_ATTRIBUTE_NORMAL) ||
            !DeleteFileW(lockedCache.c_str()))
            return "could not clean the locked cache fixture";
        lockedCleanup.path.clear();
        unsigned long long cacheTotal = 0;
        {
            WIN32_FIND_DATAW cacheData{};
            HANDLE search = FindFirstFileW((cacheRootW + L"\\*.png").c_str(), &cacheData);
            if (search != INVALID_HANDLE_VALUE)
            {
                do
                {
                    cacheTotal += (static_cast<unsigned long long>(cacheData.nFileSizeHigh) << 32) |
                                  cacheData.nFileSizeLow;
                } while (FindNextFileW(search, &cacheData));
                FindClose(search);
            }
        }
        if (cacheTotal > 128ULL * 1024 * 1024)
            return "cache total exceeds 128 MiB after eviction";

        auto expectConverted = [&](const char* label, const char* path, int width, int height,
                                   const std::vector<unsigned char>& expected) -> std::string {
            HttpTestResponse response;
            std::string problem = fetch(label, "GET", path, 200, response);
            if (!problem.empty())
                return problem;
            problem = expectHeader(response, label, "Content-Type", "image/png");
            if (!problem.empty())
                return problem;
            problem = expectHeader(response, label, "Cache-Control", "private, max-age=3600");
            if (!problem.empty())
                return problem;
            problem = expectHeader(response, label, "X-Content-Type-Options", "nosniff");
            if (!problem.empty())
                return problem;
            if (HttpHeaderValue(response, "ETag").empty())
                return std::string(label) + ": no ETag header";
            TestDecodedPng decoded = DecodePngBody(response.body);
            if (!decoded.ok)
                return std::string(label) + ": PNG decode failed: " + decoded.error;
            if (decoded.width != width || decoded.height != height)
                return std::string(label) + ": dimensions " + std::to_string(decoded.width) +
                       "x" + std::to_string(decoded.height);
            if (decoded.rgba != expected)
                return std::string(label) + ": pixel data mismatch";
            return std::string();
        };

        std::vector<unsigned char> expectedA8;
        AppendPixel(expectedA8, 255, 0, 0, 255);
        AppendPixel(expectedA8, 0, 255, 0, 255);
        AppendPixel(expectedA8, 0, 0, 255, 255);
        AppendPixel(expectedA8, 255, 255, 0, 128);
        problem = expectConverted("convert a8r8g8b8", "/game/assets/gfx/a8r8g8b8.dds", 2, 2,
                                  expectedA8);
        if (!problem.empty())
            return problem;

        struct ExpectedColor
        {
            unsigned char R;
            unsigned char G;
            unsigned char B;
        };
        const ExpectedColor dxt1Palette[4] = {
            {255, 0, 0}, {0, 255, 0}, {170, 85, 0}, {85, 170, 0},
        };
        std::vector<unsigned char> expectedDxt1;
        for (int y = 0; y < 4; ++y)
        {
            for (int x = 0; x < 4; ++x)
            {
                ExpectedColor color = dxt1Palette[x];
                AppendPixel(expectedDxt1, color.R, color.G, color.B, 255);
            }
        }
        problem = expectConverted("convert dxt1", "/game/assets/gfx/dxt1.dds", 4, 4, expectedDxt1);
        if (!problem.empty())
            return problem;

        const ExpectedColor dxt3Palette[4] = {
            {255, 0, 0}, {0, 0, 255}, {170, 0, 85}, {85, 0, 170},
        };
        std::vector<unsigned char> expectedDxt3;
        for (int y = 0; y < 4; ++y)
        {
            for (int x = 0; x < 4; ++x)
            {
                int pixelIndex = y * 4 + x;
                ExpectedColor color = dxt3Palette[x];
                AppendPixel(expectedDxt3, color.R, color.G, color.B,
                            pixelIndex % 2 == 0 ? 170 : 85);
            }
        }
        problem = expectConverted("convert dxt3", "/game/assets/gfx/dxt3.dds", 4, 4, expectedDxt3);
        if (!problem.empty())
            return problem;

        const unsigned char dxt5Alphas[8] = {255, 0, 218, 182, 145, 109, 72, 36};
        std::vector<unsigned char> expectedDxt5;
        for (int y = 0; y < 4; ++y)
        {
            for (int x = 0; x < 4; ++x)
            {
                int pixelIndex = y * 4 + x;
                ExpectedColor color = dxt3Palette[x];
                AppendPixel(expectedDxt5, color.R, color.G, color.B,
                            dxt5Alphas[pixelIndex % 8]);
            }
        }
        problem = expectConverted("convert dxt5", "/game/assets/gfx/dxt5.dds", 4, 4, expectedDxt5);
        if (!problem.empty())
            return problem;
        problem = expectConverted("convert dx10 bc3", "/game/assets/gfx/dx10bc3.dds", 4, 4,
                                  expectedDxt5);
        if (!problem.empty())
            return problem;
        problem = expectConverted("convert dx10 bc1", "/game/assets/gfx/dx10bc1.dds", 4, 4,
                                  expectedDxt1);
        if (!problem.empty())
            return problem;
        problem = expectConverted("convert dx10 bc2", "/game/assets/gfx/dx10bc2.dds", 4, 4,
                                  expectedDxt3);
        if (!problem.empty())
            return problem;
        problem = expectConverted("convert dx10 rgba8", "/game/assets/gfx/dx10rgba8.dds", 2, 2,
                                  expectedA8);
        if (!problem.empty())
            return problem;
        problem = expectConverted("convert dx10 bgra8", "/game/assets/gfx/dx10bgra8.dds", 2, 2,
                                  expectedA8);
        if (!problem.empty())
            return problem;
        std::vector<unsigned char> expectedBgrx;
        AppendPixel(expectedBgrx, 255, 0, 0, 255);
        AppendPixel(expectedBgrx, 0, 255, 0, 255);
        AppendPixel(expectedBgrx, 0, 0, 255, 255);
        AppendPixel(expectedBgrx, 255, 255, 0, 255);
        problem = expectConverted("convert dx10 bgrx8", "/game/assets/gfx/dx10bgrx8.dds", 2, 2,
                                  expectedBgrx);
        if (!problem.empty())
            return problem;
        std::vector<unsigned char> expected565;
        AppendPixel(expected565, 255, 0, 0, 255);
        AppendPixel(expected565, 0, 255, 0, 255);
        AppendPixel(expected565, 0, 0, 255, 255);
        AppendPixel(expected565, 255, 255, 255, 255);
        problem = expectConverted("convert dx10 565", "/game/assets/gfx/dx10r5g6b5.dds", 2, 2,
                                  expected565);
        if (!problem.empty())
            return problem;
        std::vector<unsigned char> expected5A1;
        AppendPixel(expected5A1, 255, 0, 0, 255);
        AppendPixel(expected5A1, 0, 255, 0, 255);
        AppendPixel(expected5A1, 0, 0, 255, 255);
        AppendPixel(expected5A1, 255, 255, 255, 0);
        problem = expectConverted("convert dx10 5a1", "/game/assets/gfx/dx10b5g5r5a1.dds", 2, 2,
                                  expected5A1);
        if (!problem.empty())
            return problem;

        // Legacy masked uncompressed 8/16/24-bit DDS and odd-size/transparent BC inputs.
        problem = expectConverted("convert masked 24", "/game/assets/gfx/masked24.dds", 2, 2,
                                  expected565);
        if (!problem.empty())
            return problem;
        problem = expectConverted("convert masked 16", "/game/assets/gfx/masked16.dds", 2, 2,
                                  expected565);
        if (!problem.empty())
            return problem;
        problem = expectConverted("convert masked 8", "/game/assets/gfx/masked8.dds", 2, 2,
                                  expected565);
        if (!problem.empty())
            return problem;
        std::vector<unsigned char> expectedDxt1Alpha;
        const ExpectedColor dxt1AlphaPalette[4] = {
            {0, 0, 255}, {255, 0, 0}, {85, 0, 170}, {0, 0, 0},
        };
        for (int y = 0; y < 4; ++y)
        {
            for (int x = 0; x < 4; ++x)
            {
                ExpectedColor color = dxt1AlphaPalette[x];
                AppendPixel(expectedDxt1Alpha, color.R, color.G, color.B,
                            x == 3 ? 0 : 255);
            }
        }
        problem = expectConverted("convert dxt1 transparent", "/game/assets/gfx/dxt1alpha.dds",
                                  4, 4, expectedDxt1Alpha);
        if (!problem.empty())
            return problem;
        std::vector<unsigned char> expectedDxt1Odd;
        for (int y = 0; y < 3; ++y)
        {
            AppendPixel(expectedDxt1Odd, 255, 0, 0, 255);
            AppendPixel(expectedDxt1Odd, 0, 255, 0, 255);
        }
        problem = expectConverted("convert dxt1 odd size", "/game/assets/gfx/dxt1odd.dds", 2, 3,
                                  expectedDxt1Odd);
        if (!problem.empty())
            return problem;

        std::vector<unsigned char> expectedTga24;
        AppendPixel(expectedTga24, 255, 0, 0, 255);
        AppendPixel(expectedTga24, 0, 255, 0, 255);
        AppendPixel(expectedTga24, 0, 0, 255, 255);
        AppendPixel(expectedTga24, 255, 255, 255, 255);
        problem = expectConverted("convert tga 24", "/game/assets/gfx/tga24.tga", 2, 2,
                                  expectedTga24);
        if (!problem.empty())
            return problem;

        std::vector<unsigned char> expectedTga32;
        AppendPixel(expectedTga32, 255, 0, 0, 128);
        AppendPixel(expectedTga32, 0, 255, 0, 255);
        AppendPixel(expectedTga32, 0, 0, 255, 64);
        AppendPixel(expectedTga32, 0, 255, 255, 0);
        problem = expectConverted("convert tga 32", "/game/assets/gfx/tga32.tga", 2, 2,
                                  expectedTga32);
        if (!problem.empty())
            return problem;

        std::vector<unsigned char> expectedTgaRle;
        AppendPixel(expectedTgaRle, 255, 0, 0, 255);
        AppendPixel(expectedTgaRle, 0, 255, 0, 255);
        AppendPixel(expectedTgaRle, 0, 0, 255, 255);
        AppendPixel(expectedTgaRle, 0, 0, 255, 255);
        problem = expectConverted("convert tga rle", "/game/assets/gfx/tgarle.tga", 2, 2,
                                  expectedTgaRle);
        if (!problem.empty())
            return problem;

        problem = expectConverted("convert bmp 24", "/game/assets/gfx/bmp24.bmp", 2, 2,
                                  expectedTga24);
        if (!problem.empty())
            return problem;

        std::vector<unsigned char> expectedBmp32;
        AppendPixel(expectedBmp32, 255, 0, 0, 128);
        AppendPixel(expectedBmp32, 0, 255, 0, 255);
        AppendPixel(expectedBmp32, 0, 0, 255, 64);
        AppendPixel(expectedBmp32, 255, 255, 0, 0);
        problem = expectConverted("convert bmp 32", "/game/assets/gfx/bmp32.bmp", 2, 2,
                                  expectedBmp32);
        if (!problem.empty())
            return problem;

        problem = expectConverted("convert tga right origin", "/game/assets/gfx/tgaright.tga",
                                  2, 2, expectedTga24);
        if (!problem.empty())
            return problem;
        std::vector<unsigned char> expectedTga32Rle;
        AppendPixel(expectedTga32Rle, 255, 0, 0, 128);
        AppendPixel(expectedTga32Rle, 0, 255, 0, 255);
        AppendPixel(expectedTga32Rle, 0, 0, 255, 64);
        AppendPixel(expectedTga32Rle, 0, 0, 255, 64);
        problem = expectConverted("convert tga 32 rle", "/game/assets/gfx/tga32rle.tga", 2, 2,
                                  expectedTga32Rle);
        if (!problem.empty())
            return problem;

        std::vector<unsigned char> expectedBmpPalette;
        AppendPixel(expectedBmpPalette, 0, 0, 255, 255);
        AppendPixel(expectedBmpPalette, 255, 255, 255, 255);
        AppendPixel(expectedBmpPalette, 255, 0, 0, 255);
        AppendPixel(expectedBmpPalette, 0, 255, 0, 255);
        problem = expectConverted("convert bmp 8 palette", "/game/assets/gfx/bmp8.bmp", 2, 2,
                                  expectedBmpPalette);
        if (!problem.empty())
            return problem;
        std::vector<unsigned char> expectedBmp16;
        AppendPixel(expectedBmp16, 0, 0, 255, 255);
        AppendPixel(expectedBmp16, 255, 255, 255, 255);
        AppendPixel(expectedBmp16, 255, 0, 0, 255);
        AppendPixel(expectedBmp16, 0, 255, 0, 255);
        problem = expectConverted("convert bmp 16", "/game/assets/gfx/bmp16.bmp", 2, 2,
                                  expectedBmp16);
        if (!problem.empty())
            return problem;
        problem = expectConverted("convert bmp 16 bitfields", "/game/assets/gfx/bmp16bf.bmp",
                                  2, 2, expectedBmp16);
        if (!problem.empty())
            return problem;
        problem = expectConverted("convert bmp 24 top-down", "/game/assets/gfx/bmp24td.bmp",
                                  2, 2, expectedTga24);
        if (!problem.empty())
            return problem;

        // Cache reuse: a second request serves the cached PNG without rewriting the file.
        HttpTestResponse cacheFirst;
        problem = fetch("convert cache first", "GET", "/game/assets/gfx/a8r8g8b8.dds", 200,
                        cacheFirst);
        if (!problem.empty())
            return problem;
        std::wstring cachedPath;
        {
            WIN32_FIND_DATAW cacheData{};
            HANDLE search = FindFirstFileW((cacheRootW + L"\\*.png").c_str(), &cacheData);
            if (search != INVALID_HANDLE_VALUE)
            {
                do
                {
                    unsigned long long size =
                        (static_cast<unsigned long long>(cacheData.nFileSizeHigh) << 32) |
                        cacheData.nFileSizeLow;
                    if (size != cacheFirst.body.size())
                        continue;
                    std::wstring candidate = cacheRootW + L"\\" + cacheData.cFileName;
                    std::vector<unsigned char> bytes;
                    if (ReadTestFileBytes(candidate, bytes) &&
                        bytes.size() == cacheFirst.body.size() &&
                        std::memcmp(bytes.data(), cacheFirst.body.data(),
                                    bytes.size()) == 0)
                    {
                        cachedPath = candidate;
                        break;
                    }
                } while (FindNextFileW(search, &cacheData));
                FindClose(search);
            }
        }
        if (cachedPath.empty())
            return "converted PNG was not found in the cache directory";
        const unsigned long long cacheStamp = baseCacheTime + 500000000000ULL;
        if (!SetTestFileTimeValue(cachedPath, cacheStamp))
            return "could not set the cached PNG timestamp";
        HttpTestResponse cacheSecond;
        problem = fetch("convert cache second", "GET", "/game/assets/gfx/a8r8g8b8.dds", 200,
                        cacheSecond);
        if (!problem.empty())
            return problem;
        if (cacheSecond.body != cacheFirst.body)
            return "cached conversion response differs on repeat";
        if (GetTestFileTimeValue(cachedPath) != cacheStamp)
            return "cache hit rewrote the cached PNG";

        // Converted responses keep ETag/Cache-Control/nosniff and support 304 and HEAD.
        HttpTestResponse dxt1Response;
        problem = fetch("convert dxt1 headers", "GET", "/game/assets/gfx/dxt1.dds", 200,
                        dxt1Response);
        if (!problem.empty())
            return problem;
        std::string dxt1Etag = HttpHeaderValue(dxt1Response, "ETag");
        if (dxt1Etag.empty())
            return "converted dxt1: no ETag header";
        HttpTestResponse dxt1Cached;
        problem = fetch("convert dxt1 304", "GET", "/game/assets/gfx/dxt1.dds", 304, dxt1Cached,
                        "If-None-Match: " + dxt1Etag + "\r\n");
        if (!problem.empty())
            return problem;
        if (!dxt1Cached.body.empty())
            return "converted dxt1 304 wrote a body";
        problem = expectHeader(dxt1Cached, "convert dxt1 304", "ETag", dxt1Etag);
        if (!problem.empty())
            return problem;
        problem = expectHeader(dxt1Cached, "convert dxt1 304", "Cache-Control",
                               "private, max-age=3600");
        if (!problem.empty())
            return problem;
        problem = expectHeader(dxt1Cached, "convert dxt1 304", "X-Content-Type-Options",
                               "nosniff");
        if (!problem.empty())
            return problem;
        HttpTestResponse dxt1Head;
        problem = fetch("convert dxt1 HEAD", "HEAD", "/game/assets/gfx/dxt1.dds", 200, dxt1Head);
        if (!problem.empty())
            return problem;
        if (!dxt1Head.body.empty())
            return "converted dxt1 HEAD wrote a body";
        problem = expectHeader(dxt1Head, "convert dxt1 HEAD", "Content-Type", "image/png");
        if (!problem.empty())
            return problem;
        problem = expectHeader(dxt1Head, "convert dxt1 HEAD", "ETag", dxt1Etag);
        if (!problem.empty())
            return problem;
        problem = expectHeader(dxt1Head, "convert dxt1 HEAD", "Content-Length",
                               std::to_string(dxt1Response.body.size()));
        if (!problem.empty())
            return problem;

        auto expectSolidConverted = [&](const char* label, const char* path, unsigned char r,
                                        unsigned char g, unsigned char b, unsigned char a,
                                        std::string* outEtag) -> std::string {
            HttpTestResponse response;
            std::string p = fetch(label, "GET", path, 200, response);
            if (!p.empty())
                return p;
            TestDecodedPng decoded = DecodePngBody(response.body);
            if (!decoded.ok)
                return std::string(label) + ": PNG decode failed: " + decoded.error;
            if (decoded.width != 1 || decoded.height != 1)
                return std::string(label) + ": expected a 1x1 image";
            std::vector<unsigned char> expected;
            AppendPixel(expected, r, g, b, a);
            if (decoded.rgba != expected)
                return std::string(label) + ": pixel mismatch";
            if (outEtag != nullptr)
                *outEtag = HttpHeaderValue(response, "ETag");
            return std::string();
        };

        // Source change invalidates the cache key and the converted ETag.
        std::string cacheRedEtag;
        problem = expectSolidConverted("cache source red", "/game/assets/gfx/cache.dds", 255, 0, 0,
                                       255, &cacheRedEtag);
        if (!problem.empty())
            return problem;
        const std::wstring cacheSourcePath = gameRootW + L"\\gfx\\cache.dds";
        unsigned long long sourceTime = GetTestFileTimeValue(cacheSourcePath);
        if (sourceTime == 0)
            return "could not read the cache.dds fixture time";
        std::vector<unsigned char> cacheBlue = BuildSolidDds(0, 0, 255, 255);
        if (!WriteTestFile(cacheSourcePath, reinterpret_cast<const char*>(cacheBlue.data()),
                           cacheBlue.size()) ||
            !SetTestFileTimeValue(cacheSourcePath, sourceTime + 20000000ULL))
            return "could not rewrite the cache.dds fixture";
        std::string cacheBlueEtag;
        problem = expectSolidConverted("cache source blue", "/game/assets/gfx/cache.dds", 0, 0,
                                       255, 255, &cacheBlueEtag);
        if (!problem.empty())
            return problem;
        if (cacheRedEtag.empty() || cacheBlueEtag == cacheRedEtag)
            return "source change kept the converted ETag";

        // Overlay owner change selects another source and a different converted ETag.
        std::string ownerRedEtag;
        problem = expectSolidConverted("owner early red", "/game/assets/gfx/owner.dds", 255, 0, 0,
                                       255, &ownerRedEtag);
        if (!problem.empty())
            return problem;
        const std::wstring ownerModPath = assetModOneRootW + L"\\gfx\\owner.dds";
        const std::wstring ownerParked = ownerModPath + L".parked";
        if (!MoveFileExW(ownerModPath.c_str(), ownerParked.c_str(), 0))
            return "could not park the mod owner.dds fixture";
        std::string ownerBlueEtag;
        problem = expectSolidConverted("owner game blue", "/game/assets/gfx/owner.dds", 0, 0,
                                       255, 255, &ownerBlueEtag);
        BOOL ownerRestored = MoveFileExW(ownerParked.c_str(), ownerModPath.c_str(), 0);
        if (!problem.empty())
            return problem;
        if (!ownerRestored)
            return "could not restore the mod owner.dds fixture";
        if (ownerRedEtag.empty() || ownerBlueEtag == ownerRedEtag)
            return "overlay owner change kept the converted ETag";

        // Corrupt images and decoded-size caps are 404 with one deduplicated log line per source.
        problem = expectMissing("corrupt dds", "/game/assets/gfx/bad.dds");
        if (!problem.empty())
            return problem;
        problem = expectMissing("corrupt dds repeat", "/game/assets/gfx/bad.dds");
        if (!problem.empty())
            return problem;
        problem = expectMissing("corrupt tga", "/game/assets/gfx/bad.tga");
        if (!problem.empty())
            return problem;
        problem = expectMissing("corrupt bmp", "/game/assets/gfx/bad.bmp");
        if (!problem.empty())
            return problem;
        problem = expectMissing("decoded pixel cap", "/game/assets/gfx/hugepixels.dds");
        if (!problem.empty())
            return problem;
        problem = expectMissing("decoded side cap", "/game/assets/gfx/hugeside.dds");
        if (!problem.empty())
            return problem;
        int badDdsLines = CountLogLinesContaining("asset 'gfx/bad.dds' could not be converted to PNG");
        if (badDdsLines != 1)
            return "corrupt dds logged " + std::to_string(badDdsLines) + " line(s), expected one";
        int badTgaLines = CountLogLinesContaining("asset 'gfx/bad.tga' could not be converted to PNG");
        if (badTgaLines != 1)
            return "corrupt tga logged " + std::to_string(badTgaLines) + " line(s), expected one";
        int badBmpLines = CountLogLinesContaining("asset 'gfx/bad.bmp' could not be converted to PNG");
        if (badBmpLines != 1)
            return "corrupt bmp logged " + std::to_string(badBmpLines) + " line(s), expected one";
        int hugeLines = CountLogLinesContaining("asset 'gfx/hugepixels.dds' could not be converted to PNG");
        if (hugeLines != 1)
            return "huge dds logged " + std::to_string(hugeLines) + " line(s), expected one";

        // Tiny malformed big-dimension/offset headers fail before allocating or reading pixels.
        problem = expectMissing("tiny huge dds", "/game/assets/gfx/tinyhuge.dds");
        if (!problem.empty())
            return problem;
        problem = expectMissing("tiny huge tga", "/game/assets/gfx/tinyhuge.tga");
        if (!problem.empty())
            return problem;
        problem = expectMissing("tiny huge rle tga", "/game/assets/gfx/tinyhugerle.tga");
        if (!problem.empty())
            return problem;
        problem = expectMissing("huge bmp dib size", "/game/assets/gfx/badhuge.bmp");
        if (!problem.empty())
            return problem;
        problem = expectMissing("bmp zero masks", "/game/assets/gfx/badmask.bmp");
        if (!problem.empty())
            return problem;
        problem = expectMissing("bmp out-of-range mask", "/game/assets/gfx/badmaskbits.bmp");
        if (!problem.empty())
            return problem;
        problem = expectMissing("zero dimension tga", "/game/assets/gfx/zerodim.tga");
        if (!problem.empty())
            return problem;
        int zeroTgaLines = CountLogLinesContaining(
            "asset 'gfx/zerodim.tga' could not be converted to PNG: TGA dimensions are zero");
        if (zeroTgaLines != 1)
            return "zero dimension tga did not log its explicit error";
        int badTgaEmptyError = CountLogLinesContaining("could not be converted to PNG: - answered 404");
        if (badTgaEmptyError != 0)
            return "a conversion error logged an empty message";
        int tinyHugeLines = CountLogLinesContaining("asset 'gfx/tinyhuge.tga' could not be converted to PNG");
        if (tinyHugeLines != 1)
            return "tiny huge tga logged " + std::to_string(tinyHugeLines) +
                   " line(s), expected one";

        // Conversion with an unresolved active user directory answers 503, then recovers.
        {
            const std::string savedActive = g_testHostActiveSaveDirectory;
            g_testHostActiveSaveDirectory.clear();
            HttpTestResponse unresolved;
            problem = fetch("unresolved user dir", "GET", "/game/assets/gfx/unresolved.dds",
                            503, unresolved);
            g_testHostActiveSaveDirectory = savedActive;
            if (!problem.empty())
                return problem;
            if (unresolved.body.find("\"status\":503") == std::string::npos)
                return "unresolved user dir body is not 503 JSON: " + unresolved.body;
            problem = expectHeader(unresolved, "unresolved user dir",
                                   "X-Content-Type-Options", "nosniff");
            if (!problem.empty())
                return problem;
            problem = expectSolidConverted("unresolved recovery",
                                           "/game/assets/gfx/unresolved.dds", 0, 255, 0, 255,
                                           nullptr);
            if (!problem.empty())
                return problem;
        }


        // Path safety and confinement: traversal, encoded separators, drives, reserved names
        // and reparse points are 404; user directories and unloaded mods are never served.
        const char* deniedPaths[] = {
            "/game/assets/gfx/../game.png",
            "/game/assets/gfx/%2e%2e/game.png",
            "/game/assets/gfx/%2E%2E/game.png",
            "/game/assets/gfx/..%2fgame.png",
            "/game/assets/gfx/assets%2fgame.png",
            "/game/assets/gfx/%2fetc/passwd",
            "/game/assets/gfx/%5cwindows/win.ini",
            "/game/assets/gfx/C:/Windows/win.ini",
            "/game/assets/gfx/assets%5c..%5cgame.png",
            "/game/assets/gfx/./../game.png",
            "/game/assets/gfx/CON.png",
            "/game/assets/gfx/game.png%20",
            "/game/assets/gfx/game.png.",
            "/game/assets/gfx/game.png:ads",
            "/game/assets/gfx/game.png%3Aads",
            "/game/assets/gfx/%252e%252e/game.png",
            "/game/assets/data/localisation/../common/game.csv",
            "/game/assets/data/secret/hidden.txt",
            "/game/assets/gfx/linked/secret.png",
            "/game/assets/gfx/linked/game.png",
            "/game/assets/gfx/linkedgame/game.png",
            "/game/assets/gfx/linkedgame",
            "/game/assets/gfx/disabled.png",
            "/game/assets/data/localisation/useronly.txt",
            "/game/assets/gfx/notallowed.txt",
            "/game/assets/gfx/noext",
            "/game/assets/sound/notallowed.txt",
            "/game/assets/data/localisation/notallowed.png",
            "/game/assets/nope/game.png",
            "/game/assets/gfx/interface",
            "/game/assets/gfx",
            "/game/assets/gfx/",
            "/game/assets",
        };
        for (const char* path : deniedPaths)
        {
            problem = expectMissing(path, path);
            if (!problem.empty())
                return problem;
        }
        HttpTestResponse nulPath;
        problem = fetch("encoded NUL refused", "GET", "/game/assets/gfx/game.png%00", 400,
                        nulPath);
        if (!problem.empty())
            return problem;

        // No write route: POST to an asset path is 405 and the file is unchanged.
        HttpTestResponse post;
        problem = fetch("post refused", "POST", "/game/assets/gfx/game.png", 405, post);
        if (!problem.empty())
            return problem;
        problem = expectHeader(post, "asset post refused", "X-Content-Type-Options", "nosniff");
        if (!problem.empty())
            return problem;
        HttpTestResponse afterPost;
        problem = fetch("png after post", "GET", "/game/assets/gfx/game.png", 200, afterPost);
        if (!problem.empty())
            return problem;
        if (afterPost.body != "game-png\n")
            return "asset png changed after POST";

        // A junction at <owner>\gfx must not let <owner>\gfx\fonts escape the asset root.
        if (!assetModTwoRootW.empty() && !assetOutsideW.empty())
        {
            struct GfxJunctionCleanup
            {
                std::wstring path;
                ~GfxJunctionCleanup()
                {
                    if (!path.empty())
                        RemoveDirectoryW(path.c_str());
                }
            } gfxJunctionCleanup;
            const std::wstring laterGfx = assetModTwoRootW + L"\\gfx";
            const std::wstring laterGfxReal = assetModTwoRootW + L"\\gfx-real";
            if (!MoveFileExW(laterGfx.c_str(), laterGfxReal.c_str(), 0))
                return "could not park the later mod gfx fixture";
            const std::wstring junctionCommand =
                L"cmd.exe /c mklink /J \"" + laterGfx + L"\" \"" + assetOutsideW + L"\"";
            if (_wsystem(junctionCommand.c_str()) != 0)
            {
                MoveFileExW(laterGfxReal.c_str(), laterGfx.c_str(), 0);
                return "could not create the gfx ancestor fixture junction";
            }
            gfxJunctionCleanup.path = laterGfx;
            HttpTestResponse leak;
            problem = fetch("gfx ancestor junction", "GET", "/game/assets/fonts/leak.ttf", 404,
                            leak);
            bool removed = RemoveDirectoryW(laterGfx.c_str()) != 0;
            if (removed)
                gfxJunctionCleanup.path.clear();
            BOOL restored = MoveFileExW(laterGfxReal.c_str(), laterGfx.c_str(), 0);
            if (!problem.empty())
                return problem;
            if (!removed || !restored)
                return "could not restore the later mod gfx fixture";
        }
        return std::string();
    }

    struct HttpHostRuntime
    {
        HMODULE hostfxrModule = nullptr;
        hostfxr_handle context = nullptr;
        hostfxr_close_fn close = nullptr;
        void* version = nullptr;
        void* sizeOfTable = nullptr;
        void* initializeHost = nullptr;
        void* loadMod = nullptr;
        void* shutdown = nullptr;
        int abiVersion = 0;
        int tableSize = 0;
    };

    void* ResolveHostEntry(load_assembly_and_get_function_pointer_fn load,
                           const std::wstring& hostAssembly, const wchar_t* name)
    {
        void* pointer = nullptr;
        int rc = load(hostAssembly.c_str(), L"Ck2Net.Host.HostEntry, ck2net.host", name,
                      UNMANAGEDCALLERSONLY_METHOD, nullptr, &pointer);
        if (rc != 0 || pointer == nullptr)
        {
            Say("[test-host] fatal: %ls -> 0x%08x\n", name, static_cast<unsigned>(rc));
            return nullptr;
        }
        return pointer;
    }

    int OpenHttpHostRuntime(std::wstring& exeDir, HttpHostRuntime& runtime)
    {
        exeDir = ExeDirectory();
        std::wstring runtimeConfig = exeDir + L"\\managed\\ck2net.host.runtimeconfig.json";
        std::wstring hostAssembly = exeDir + L"\\managed\\ck2net.host.dll";
        std::wstring nativeDir = exeDir + L"\\managed";
        if (!SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_DEFAULT_DIRS))
            return Fail("SetDefaultDllDirectories failed (%lu)", GetLastError());
        if (AddDllDirectory(nativeDir.c_str()) == nullptr)
            return Fail("AddDllDirectory('%ls') failed (%lu)", nativeDir.c_str(), GetLastError());

        wchar_t hostfxrPath[MAX_PATH];
        size_t hostfxrPathSize = MAX_PATH;
        int rc = get_hostfxr_path(hostfxrPath, &hostfxrPathSize, nullptr);
        if (rc != 0)
        {
            Say("[test-host] fatal: get_hostfxr_path -> 0x%08x\n", static_cast<unsigned>(rc));
            return 1;
        }
        Say("[test-host] hostfxr: %ls (nethost get_hostfxr_path)\n", hostfxrPath);
        runtime.hostfxrModule = LoadLibraryW(hostfxrPath);
        if (runtime.hostfxrModule == nullptr)
        {
            Say("[test-host] fatal: LoadLibraryW(hostfxr) -> %lu\n", GetLastError());
            return 1;
        }
        auto initialize = Export<hostfxr_initialize_for_runtime_config_fn>(
            runtime.hostfxrModule, "hostfxr_initialize_for_runtime_config");
        auto getDelegate = Export<hostfxr_get_runtime_delegate_fn>(
            runtime.hostfxrModule, "hostfxr_get_runtime_delegate");
        runtime.close = Export<hostfxr_close_fn>(runtime.hostfxrModule, "hostfxr_close");
        if (initialize == nullptr || getDelegate == nullptr || runtime.close == nullptr)
            return 1;

        hostfxr_initialize_parameters parameters{};
        parameters.size = sizeof(hostfxr_initialize_parameters);
        rc = initialize(runtimeConfig.c_str(), &parameters, &runtime.context);
        Say("[test-host] initialize %ls -> 0x%08x\n", runtimeConfig.c_str(),
            static_cast<unsigned>(rc));
        if (rc < 0 || runtime.context == nullptr)
        {
            Say("[test-host] fatal: hostfxr could not initialize the runtime\n");
            return 2;
        }

        load_assembly_and_get_function_pointer_fn load = nullptr;
        rc = getDelegate(runtime.context, hdt_load_assembly_and_get_function_pointer,
                         reinterpret_cast<void**>(&load));
        if (rc != 0 || load == nullptr)
        {
            Say("[test-host] fatal: hostfxr_get_runtime_delegate -> 0x%08x\n",
                static_cast<unsigned>(rc));
            return 3;
        }

        runtime.version = ResolveHostEntry(load, hostAssembly, L"Ck2NetHost_Version");
        runtime.sizeOfTable = ResolveHostEntry(load, hostAssembly, L"Ck2NetHost_SizeOfTable");
        runtime.initializeHost = ResolveHostEntry(load, hostAssembly, L"Ck2NetHost_Initialize");
        runtime.loadMod = ResolveHostEntry(load, hostAssembly, L"Ck2NetHost_LoadMod");
        runtime.shutdown = ResolveHostEntry(load, hostAssembly, L"Ck2NetHost_Shutdown");
        if (runtime.version == nullptr || runtime.sizeOfTable == nullptr ||
            runtime.initializeHost == nullptr || runtime.loadMod == nullptr ||
            runtime.shutdown == nullptr)
            return 4;

        runtime.abiVersion = reinterpret_cast<int(__cdecl*)()>(runtime.version)();
        runtime.tableSize = reinterpret_cast<int(__cdecl*)()>(runtime.sizeOfTable)();
        Say("[test-host] host: Ck2NetHost_Version -> %d, Ck2NetHost_SizeOfTable -> %d bytes\n",
            runtime.abiVersion, runtime.tableSize);
        if (runtime.abiVersion != kExpectedVersion)
            return Fail("the host speaks ABI version %d, this harness is built for %d",
                        runtime.abiVersion, kExpectedVersion);
        if (runtime.tableSize != static_cast<int>(sizeof(Table)))
            return Fail("the host expects a %d-byte table, this harness is built for %d",
                        runtime.tableSize, static_cast<int>(sizeof(Table)));
        return 0;
    }

    // A killed harness can leave a fixture junction behind; clear any stale reparse point
    // before recreating it so a rerun does not share that leftover state.
    void RemoveStaleJunction(const std::wstring& path)
    {
        DWORD attributes = GetFileAttributesW(path.c_str());
        if (attributes != INVALID_FILE_ATTRIBUTES &&
            (attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0)
            RemoveDirectoryW(path.c_str());
    }

    // The fixture driver picks one loopback port per group and passes it here, so parallel
    // fixture processes never race each other for a port between bind(0) and the host bind.
    int EnvHttpPort()
    {
        wchar_t envPort[32] = {};
        DWORD envLength = GetEnvironmentVariableW(L"CK2NET_HTTP_PORT", envPort, 32);
        if (envLength > 0 && envLength < 32)
        {
            int parsed = static_cast<int>(std::wcstol(envPort, nullptr, 10));
            if (parsed >= 1 && parsed <= 65535)
                return parsed;
        }
        return 0;
    }

    int RunHttpTest(int argc, wchar_t** argv, bool busyMode)
    {
        if (!StartWinsock())
            return Fail("WSAStartup failed");
        std::wstring exeDir;
        HttpHostRuntime runtime;
        int opened = OpenHttpHostRuntime(exeDir, runtime);
        if (opened != 0)
            return opened;

        SOCKET listener = INVALID_SOCKET;
        int port = 1066;
        if (busyMode)
        {
            listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
            if (listener == INVALID_SOCKET)
                return Fail("socket() failed (%d)", WSAGetLastError());
            sockaddr_in address{};
            address.sin_family = AF_INET;
            address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
            if (bind(listener, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0 ||
                listen(listener, SOMAXCONN) != 0)
                return Fail("could not pre-bind the busy port (%d)", WSAGetLastError());
            sockaddr_in bound{};
            int length = sizeof(bound);
            if (getsockname(listener, reinterpret_cast<sockaddr*>(&bound), &length) != 0)
                return Fail("getsockname failed (%d)", WSAGetLastError());
            port = ntohs(bound.sin_port);
            wchar_t text[16] = {};
            swprintf_s(text, L"%d", port);
            SetEnvironmentVariableW(L"CK2NET_HTTP_PORT", text);
            Say("[test-host] http busy: pre-bound 127.0.0.1:%d, CK2NET_HTTP_PORT -> %ls\n", port, text);
        }
        else
        {
            const int envPort = EnvHttpPort();
            if (envPort > 0)
                port = envPort;
            Say("[test-host] http expected port: %d\n", port);
        }

        // The save folder POST /game/load resolves under: a temp base folder and a modded folder
        // (the active user dir with a mod user_dir) the ReadActiveSaveDirectory stand-in switches to.
        std::wstring saveRootW;
        std::wstring saveGamesW;
        std::wstring autosavesW;
        std::wstring uiRootW;
        std::wstring uiOutsideW;
        std::wstring uiJunctionW;
        std::wstring gameRootW;
        std::wstring assetModOneRootW;
        std::wstring assetModTwoRootW;
        std::wstring assetOutsideW;
        std::wstring modAssetJunctionW;
        std::wstring gameAssetJunctionW;
        std::string moddedSaveGamesUtf8;
        HANDLE lockedSaveFile = INVALID_HANDLE_VALUE;
        // Removes fixture junctions and temp fixture trees even when a check returns early, so
        // a failed run cannot leave reparse points or game/user fixture trees behind.
        struct FixtureCleanup
        {
            std::vector<std::wstring> junctions;
            std::vector<std::wstring> files;
            std::vector<std::wstring> trees;
            ~FixtureCleanup()
            {
                for (const std::wstring& path : junctions)
                    if (!path.empty())
                        RemoveDirectoryW(path.c_str());
                for (const std::wstring& path : files)
                    if (!path.empty())
                        DeleteFileW(path.c_str());
                for (const std::wstring& path : trees)
                {
                    if (path.empty() ||
                        GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES)
                        continue;
                    const std::wstring command = L"cmd.exe /c rmdir /s /q \"" + path + L"\"";
                    _wsystem(command.c_str());
                }
            }
        } fixtureCleanup;
        if (!busyMode)
        {
            wchar_t tempBase[MAX_PATH] = {};
            const DWORD tempLength = GetTempPathW(MAX_PATH, tempBase);
            if (tempLength == 0 || tempLength >= MAX_PATH)
                return Fail("GetTempPathW failed (%lu)", GetLastError());
            // A runner's TEMP can be an 8.3 short path (RUNNER~1); the managed route canonicalizes
            // paths, so compare against the long form.
            wchar_t tempLong[MAX_PATH] = {};
            const DWORD longLength = GetLongPathNameW(tempBase, tempLong, MAX_PATH);
            if (longLength > 0 && longLength < MAX_PATH)
            {
                wcscpy_s(tempBase, tempLong);
                if (tempBase[wcslen(tempBase) - 1] != L'\\')
                    wcscat_s(tempBase, L"\\");
            }
            wchar_t saveRoot[MAX_PATH * 2] = {};
            swprintf_s(saveRoot, L"%lsck2net-test-host-saves-%lu", tempBase,
                       static_cast<unsigned long>(GetCurrentProcessId()));
            saveRootW = saveRoot;
            saveGamesW = saveRootW + L"\\save games";
            autosavesW = saveGamesW + L"\\Autosaves";
            CreateDirectoryW(saveRootW.c_str(), nullptr);
            CreateDirectoryW(saveGamesW.c_str(), nullptr);
            CreateDirectoryW(autosavesW.c_str(), nullptr);
            auto writeBytes = [](const std::wstring& path, const char* bytes, std::size_t length) {
                HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                                          FILE_ATTRIBUTE_NORMAL, nullptr);
                if (file == INVALID_HANDLE_VALUE) return false;
                DWORD written = 0;
                WriteFile(file, bytes, static_cast<DWORD>(length), &written, nullptr);
                CloseHandle(file);
                return true;
            };
            auto writeSave = [&writeBytes](const std::wstring& path) {
                const char bytes[] =
                    "CK2txt\n\tplayer=\n\t{\n\t\tid=7\n\t\ttype=66\n\t}\n";
                return writeBytes(path, bytes, sizeof(bytes) - 1);
            };
            const char noPlayerSave[] = "CK2txt\n";
            if (!writeSave(saveGamesW + L"\\autosave.ck2") ||
                !writeSave(autosavesW + L"\\Autosave1.ck2") ||
                !writeSave(saveGamesW + L"\\locked.ck2") ||
                !writeBytes(saveGamesW + L"\\noplayer.ck2", noPlayerSave,
                            sizeof(noPlayerSave) - 1))
                return Fail("could not create the save fixture files under %ls",
                            saveGamesW.c_str());
            CreateDirectoryW((saveGamesW + L"\\Adir.ck2").c_str(), nullptr);
            // A modded active user directory: <base>\ModdedUserDir\save games holds the
            // save the game writes when mods carry user_dir; the base folder must not be searched
            // once the game's active directory is this one.
            const std::wstring moddedUserDirW = saveRootW + L"\\ModdedUserDir";
            const std::wstring moddedSaveGamesW = moddedUserDirW + L"\\save games";
            CreateDirectoryW(moddedUserDirW.c_str(), nullptr);
            CreateDirectoryW(moddedSaveGamesW.c_str(), nullptr);
            if (!writeSave(moddedSaveGamesW + L"\\modsave.ck2"))
                return Fail("could not create the modded save fixture file");
            char moddedUtf8[2048] = {};
            if (WideCharToMultiByte(CP_UTF8, 0, moddedSaveGamesW.c_str(), -1, moddedUtf8,
                                    static_cast<int>(sizeof(moddedUtf8)), nullptr, nullptr) <= 0)
                return Fail("could not encode the modded save fixture folder");
            moddedSaveGamesUtf8 = moddedUtf8;
            lockedSaveFile = CreateFileW((saveGamesW + L"\\locked.ck2").c_str(), GENERIC_READ, 0,
                                         nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (lockedSaveFile == INVALID_HANDLE_VALUE)
                return Fail("could not lock the unreadable save fixture");
            // A junction inside save games pointing at a folder outside it: the route refuses a
            // reparse point at any segment inside the save folder.
            const std::wstring outsideFolder = saveRootW + L"\\outside";
            CreateDirectoryW(outsideFolder.c_str(), nullptr);
            if (!writeSave(outsideFolder + L"\\outside.ck2"))
                return Fail("could not create the reparse-point outside file");
            RemoveStaleJunction(saveGamesW + L"\\Linked");
            const std::wstring junctionCommand =
                L"cmd.exe /c mklink /J \"" + saveGamesW + L"\\Linked\" \"" + outsideFolder + L"\"";
            if (_wsystem(junctionCommand.c_str()) != 0)
                return Fail("could not create the reparse-point fixture junction");
            char saveGamesUtf8[2048] = {};
            const int saveGamesUtf8Length = WideCharToMultiByte(
                CP_UTF8, 0, saveGamesW.c_str(), -1, saveGamesUtf8,
                static_cast<int>(sizeof(saveGamesUtf8)), nullptr, nullptr);
            if (saveGamesUtf8Length <= 0)
                return Fail("could not encode the save fixture folder");
            g_testHostSaveDirectory = saveGamesUtf8;
            g_testHostActiveSaveDirectory = saveGamesUtf8;

            // A junction inside the Http fixture's UI folder pointing outside it: the static UI
            // route refuses reparse points at any segment.
            if (argc >= 3)
            {
                wchar_t modFull[MAX_PATH * 2] = {};
                if (GetFullPathNameW(argv[2], MAX_PATH * 2, modFull, nullptr) == 0)
                    return Fail("could not resolve the UI fixture mod folder");
                assetModOneRootW = modFull;
                uiRootW = assetModOneRootW + L"\\ui";
                uiOutsideW = saveRootW + L"\\ui-outside";
                CreateDirectoryW(uiOutsideW.c_str(), nullptr);
                const char uiSecret[] = "ui-outside-secret\n";
                if (!writeBytes(uiOutsideW + L"\\secret.txt", uiSecret, sizeof(uiSecret) - 1))
                    return Fail("could not create the UI reparse-point outside file");
                uiJunctionW = uiRootW + L"\\linked";
                RemoveStaleJunction(uiJunctionW);
                const std::wstring uiJunctionCommand =
                    L"cmd.exe /c mklink /J \"" + uiJunctionW + L"\" \"" + uiOutsideW + L"\"";
                if (_wsystem(uiJunctionCommand.c_str()) != 0)
                    return Fail("could not create the UI reparse-point fixture junction");
                fixtureCleanup.junctions.push_back(uiJunctionW);
                fixtureCleanup.trees.push_back(uiOutsideW);
                if (argc >= 4)
                {
                    wchar_t modTwoFull[MAX_PATH * 2] = {};
                    if (GetFullPathNameW(argv[3], MAX_PATH * 2, modTwoFull, nullptr) != 0)
                        assetModTwoRootW = modTwoFull;
                }

                // Synthetic game install and asset reparse fixtures for /game/assets.
                gameRootW = saveRootW + L"\\game";
                struct GameAssetFixture
                {
                    const wchar_t* Relative;
                    const char* Body;
                };
                const GameAssetFixture gameFiles[] = {
                    {L"gfx\\game.png", "game-png\n"},
                    {L"gfx\\game.jpg", "game-jpg\n"},
                    {L"gfx\\game.jpeg", "game-jpeg\n"},
                    {L"gfx\\game.webp", "game-webp\n"},
                    {L"gfx\\game.gif", "game-gif\n"},
                    {L"gfx\\overlay.png", "game-overlay\n"},
                    {L"gfx\\precedence.png", "game-precedence\n"},
                    {L"gfx\\interface\\nested.gif", "game-nested-gif\n"},
                    {L"gfx\\notallowed.txt", "game-notallowed\n"},
                    {L"gfx\\noext", "game-noext\n"},
                    {L"gfx\\fonts\\gamefont.ttf", "game-gfx-ttf\n"},
                    {L"gfx\\fonts\\Arial12.fnt", "bitmap-fnt\n"},
                    {L"gfx\\fonts\\Arial12.tga", "bitmap-tga\n"},
                    {L"sound\\game.wav", "0123456789"},
                    {L"sound\\game.ogg", "game-ogg\n"},
                    {L"sound\\game.mp3", "game-mp3\n"},
                    {L"sound\\over.wav", "game-sound-over"},
                    {L"sound\\notallowed.txt", "sound-notallowed\n"},
                    {L"music\\game.ogg", "0123456789"},
                    {L"music\\game.mp3", "music-mp3\n"},
                    {L"music\\game.wav", "music-wav\n"},
                    {L"fonts\\game.ttf", "game-ttf"},
                    {L"fonts\\game.otf", "game-otf"},
                    {L"fonts\\game.woff", "game-woff"},
                    {L"fonts\\game.woff2", "game-woff2"},
                    {L"localisation\\english\\game.txt", "loc-game\n"},
                    {L"localisation\\over.txt", "game-over-txt"},
                    {L"localisation\\notallowed.png", "data-notallowed\n"},
                    {L"common\\game.csv", "a,b\n"},
                    {L"common\\over.csv", "game,over"},
                    {L"history\\game.yml", "yml-data"},
                    {L"interface\\game.gui", "gui-data"},
                    {L"map\\game.json", "{\"x\":1}\n"},
                    {L"secret\\hidden.txt", "secret-data\n"},
                };
                for (const GameAssetFixture& item : gameFiles)
                {
                    if (!WriteTestText(gameRootW + L"\\" + item.Relative, item.Body))
                        return Fail("could not create the synthetic game asset fixture %ls",
                                    item.Relative);
                }
                auto writeGameBinary = [&](const wchar_t* relative,
                                           const std::vector<unsigned char>& bytes) -> bool {
                    return WriteTestFile(gameRootW + L"\\" + relative,
                                         reinterpret_cast<const char*>(bytes.data()),
                                         bytes.size());
                };
                std::vector<unsigned char> a8Pixels = {
                    0, 0, 255, 255,     // red
                    0, 255, 0, 255,     // green
                    255, 0, 0, 255,     // blue
                    0, 255, 255, 128,   // yellow, alpha 128
                };
                std::vector<unsigned char> rgbaPixels = {
                    255, 0, 0, 255,     // red
                    0, 255, 0, 255,     // green
                    0, 0, 255, 255,     // blue
                    255, 255, 0, 128,   // yellow, alpha 128
                };
                std::vector<unsigned char> a8Dds = BuildDdsFile(2, 2, 0, a8Pixels, 32,
                    0x00FF0000u, 0x0000FF00u, 0x000000FFu, 0xFF000000u);
                std::vector<unsigned char> dxt1Dds = BuildDxt1File();
                std::vector<unsigned char> dxt3Dds = BuildDxt3File();
                std::vector<unsigned char> dxt5Dds =
                    BuildDdsFile(4, 4, 0x35545844u, BuildDxt5Block());
                std::vector<unsigned char> dx10Dds =
                    BuildDdsFile(4, 4, 0x30315844u, BuildDxt5Block(), 0, 0, 0, 0, 0, true, 77);
                std::vector<unsigned char> dx10Bc1 =
                    BuildDdsFile(4, 4, 0x30315844u, BuildDxt1Block(), 0, 0, 0, 0, 0, true, 71);
                std::vector<unsigned char> dx10Bc2 =
                    BuildDdsFile(4, 4, 0x30315844u, BuildDxt3Block(), 0, 0, 0, 0, 0, true, 74);
                std::vector<unsigned char> dx10Rgba8 =
                    BuildDdsFile(2, 2, 0x30315844u, rgbaPixels, 0, 0, 0, 0, 0, true, 28);
                std::vector<unsigned char> bgraPixels = {
                    0, 0, 255, 255,     0, 255, 0, 255,
                    255, 0, 0, 255,     0, 255, 255, 128,
                };
                std::vector<unsigned char> dx10Bgra8 =
                    BuildDdsFile(2, 2, 0x30315844u, bgraPixels, 0, 0, 0, 0, 0, true, 87);
                std::vector<unsigned char> dx10Bgrx8 =
                    BuildDdsFile(2, 2, 0x30315844u, bgraPixels, 0, 0, 0, 0, 0, true, 88);
                std::vector<unsigned char> dx10Rgb565;
                PushLe16(dx10Rgb565, 0xF800u);
                PushLe16(dx10Rgb565, 0x07E0u);
                PushLe16(dx10Rgb565, 0x001Fu);
                PushLe16(dx10Rgb565, 0xFFFFu);
                std::vector<unsigned char> dx10Rgb565Dds =
                    BuildDdsFile(2, 2, 0x30315844u, dx10Rgb565, 0, 0, 0, 0, 0, true, 85);
                std::vector<unsigned char> dx10Rgb5A1;
                PushLe16(dx10Rgb5A1, 0xFC00u);
                PushLe16(dx10Rgb5A1, 0x83E0u);
                PushLe16(dx10Rgb5A1, 0x801Fu);
                PushLe16(dx10Rgb5A1, 0x7FFFu);
                std::vector<unsigned char> dx10Rgb5A1Dds =
                    BuildDdsFile(2, 2, 0x30315844u, dx10Rgb5A1, 0, 0, 0, 0, 0, true, 86);
                std::vector<unsigned char> masked24 = {
                    0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255,
                };
                std::vector<unsigned char> masked24Dds = BuildDdsFile(2, 2, 0, masked24, 24,
                    0x00FF0000u, 0x0000FF00u, 0x000000FFu, 0);
                std::vector<unsigned char> masked16;
                PushLe16(masked16, 0xF800u);
                PushLe16(masked16, 0x07E0u);
                PushLe16(masked16, 0x001Fu);
                PushLe16(masked16, 0xFFFFu);
                std::vector<unsigned char> masked16Dds = BuildDdsFile(2, 2, 0, masked16, 16,
                    0xF800u, 0x07E0u, 0x001Fu, 0);
                std::vector<unsigned char> masked8 = {0xE0, 0x1C, 0x03, 0xFF};
                std::vector<unsigned char> masked8Dds = BuildDdsFile(2, 2, 0, masked8, 8,
                    0xE0u, 0x1Cu, 0x03u, 0);
                std::vector<unsigned char> dxt1Transparent;
                PushLe16(dxt1Transparent, 0x001Fu);
                PushLe16(dxt1Transparent, 0xF800u);
                PushLe32(dxt1Transparent, 0xE4E4E4E4u);
                std::vector<unsigned char> dxt1TransparentDds =
                    BuildDdsFile(4, 4, 0x31545844u, dxt1Transparent);
                std::vector<unsigned char> dxt1OddDds =
                    BuildDdsFile(2, 3, 0x31545844u, BuildDxt1Block());
                std::vector<unsigned char> tga24 = BuildTga24File();
                std::vector<unsigned char> tga32 = BuildTga32File();
                std::vector<unsigned char> tgaRle = BuildTgaRleFile();
                std::vector<unsigned char> tgaRight = BuildTgaRightFile();
                std::vector<unsigned char> tga32Rle = BuildTga32RleFile();
                std::vector<unsigned char> bmp24 = BuildBmp24File();
                std::vector<unsigned char> bmp32 = BuildBmp32File();
                std::vector<unsigned char> bmp8 = BuildBmp8File();
                std::vector<unsigned char> bmp16 = BuildBmp16File();
                std::vector<unsigned char> bmp16Bf = BuildBmp16BitFieldsFile();
                std::vector<unsigned char> bmp24TopDown = BuildBmp24TopDownFile();
                std::vector<unsigned char> tinyHugeDds =
                    BuildDdsFile(8000, 8000, 0x31545844u, {});
                std::vector<unsigned char> hugeOutlineTga = BuildTgaHeaderOnly(8000, 8000, 2);
                std::vector<unsigned char> hugeOutlineRle = BuildTgaHeaderOnly(8000, 8000, 10);
                std::vector<unsigned char> zeroTga = BuildTgaHeaderOnly(0, 0, 2);
                std::vector<unsigned char> badHugeBmp = BuildBadHugeDibBmp();
                std::vector<unsigned char> badMaskBmp = BuildBadMaskBmp();
                std::vector<unsigned char> badMaskBitsBmp = BuildBadMaskBitsBmp();
                std::vector<unsigned char> unresolvedGreen = BuildSolidDds(0, 255, 0, 255);
                std::vector<unsigned char> hugePixels = BuildDdsFile(8192, 8192, 0x31545844u, {});
                std::vector<unsigned char> hugeSide = BuildDdsFile(8193, 1, 0x31545844u, {});
                std::vector<unsigned char> cacheRed = BuildSolidDds(255, 0, 0, 255);
                std::vector<unsigned char> ownerBlue = BuildSolidDds(0, 0, 255, 255);
                std::vector<unsigned char> ownerRed = BuildSolidDds(255, 0, 0, 255);
                if (!writeGameBinary(L"gfx\\a8r8g8b8.dds", a8Dds) ||
                    !writeGameBinary(L"gfx\\dxt1.dds", dxt1Dds) ||
                    !writeGameBinary(L"gfx\\dxt3.dds", dxt3Dds) ||
                    !writeGameBinary(L"gfx\\dxt5.dds", dxt5Dds) ||
                    !writeGameBinary(L"gfx\\dx10bc1.dds", dx10Bc1) ||
                    !writeGameBinary(L"gfx\\dx10bc2.dds", dx10Bc2) ||
                    !writeGameBinary(L"gfx\\dx10bc3.dds", dx10Dds) ||
                    !writeGameBinary(L"gfx\\dx10rgba8.dds", dx10Rgba8) ||
                    !writeGameBinary(L"gfx\\dx10bgra8.dds", dx10Bgra8) ||
                    !writeGameBinary(L"gfx\\dx10bgrx8.dds", dx10Bgrx8) ||
                    !writeGameBinary(L"gfx\\dx10r5g6b5.dds", dx10Rgb565Dds) ||
                    !writeGameBinary(L"gfx\\dx10b5g5r5a1.dds", dx10Rgb5A1Dds) ||
                    !writeGameBinary(L"gfx\\masked24.dds", masked24Dds) ||
                    !writeGameBinary(L"gfx\\masked16.dds", masked16Dds) ||
                    !writeGameBinary(L"gfx\\masked8.dds", masked8Dds) ||
                    !writeGameBinary(L"gfx\\dxt1alpha.dds", dxt1TransparentDds) ||
                    !writeGameBinary(L"gfx\\dxt1odd.dds", dxt1OddDds) ||
                    !writeGameBinary(L"gfx\\tga24.tga", tga24) ||
                    !writeGameBinary(L"gfx\\tga32.tga", tga32) ||
                    !writeGameBinary(L"gfx\\tgarle.tga", tgaRle) ||
                    !writeGameBinary(L"gfx\\tgaright.tga", tgaRight) ||
                    !writeGameBinary(L"gfx\\tga32rle.tga", tga32Rle) ||
                    !writeGameBinary(L"gfx\\bmp24.bmp", bmp24) ||
                    !writeGameBinary(L"gfx\\bmp32.bmp", bmp32) ||
                    !writeGameBinary(L"gfx\\bmp8.bmp", bmp8) ||
                    !writeGameBinary(L"gfx\\bmp16.bmp", bmp16) ||
                    !writeGameBinary(L"gfx\\bmp16bf.bmp", bmp16Bf) ||
                    !writeGameBinary(L"gfx\\bmp24td.bmp", bmp24TopDown) ||
                    !writeGameBinary(L"gfx\\tinyhuge.dds", tinyHugeDds) ||
                    !writeGameBinary(L"gfx\\tinyhuge.tga", hugeOutlineTga) ||
                    !writeGameBinary(L"gfx\\tinyhugerle.tga", hugeOutlineRle) ||
                    !writeGameBinary(L"gfx\\zerodim.tga", zeroTga) ||
                    !writeGameBinary(L"gfx\\badhuge.bmp", badHugeBmp) ||
                    !writeGameBinary(L"gfx\\badmask.bmp", badMaskBmp) ||
                    !writeGameBinary(L"gfx\\badmaskbits.bmp", badMaskBitsBmp) ||
                    !writeGameBinary(L"gfx\\unresolved.dds", unresolvedGreen) ||
                    !writeGameBinary(L"gfx\\hugepixels.dds", hugePixels) ||
                    !writeGameBinary(L"gfx\\hugeside.dds", hugeSide) ||
                    !writeGameBinary(L"gfx\\cache.dds", cacheRed) ||
                    !writeGameBinary(L"gfx\\owner.dds", ownerBlue) ||
                    !WriteTestText(gameRootW + L"\\gfx\\bad.dds", "not-a-dds\n") ||
                    !WriteTestText(gameRootW + L"\\gfx\\bad.tga", "not-a-tga\n") ||
                    !WriteTestText(gameRootW + L"\\gfx\\bad.bmp", "not-a-bmp\n"))
                    return Fail("could not create the synthetic image conversion fixtures");
                if (!assetModOneRootW.empty())
                {
                    const std::wstring modOwner = assetModOneRootW + L"\\gfx\\owner.dds";
                    if (!WriteTestFile(modOwner, reinterpret_cast<const char*>(ownerRed.data()),
                                       ownerRed.size()))
                        return Fail("could not create the mod image overlay fixture");
                    fixtureCleanup.files.push_back(modOwner);
                }
                if (!WriteTestFile(gameRootW + L"\\sound\\empty.wav", "", 0) ||
                    !CreateSizedTestFile(gameRootW + L"\\gfx\\oversize.png",
                                         32ULL * 1024 * 1024 + 1) ||
                    !CreateSizedTestFile(gameRootW + L"\\localisation\\oversize.txt",
                                         32ULL * 1024 * 1024 + 1) ||
                    !CreateSizedTestFile(gameRootW + L"\\fonts\\oversize.ttf",
                                         32ULL * 1024 * 1024 + 1) ||
                    !CreateSizedTestFile(gameRootW + L"\\sound\\oversize.wav",
                                         64ULL * 1024 * 1024 + 1))
                    return Fail("could not create the synthetic game sized asset fixtures");
                if (!WriteTestText(saveRootW + L"\\localisation\\useronly.txt",
                                   "user-only-data\n"))
                    return Fail("could not create the user directory asset fixture");
                fixtureCleanup.trees.push_back(saveRootW + L"\\localisation");
                assetOutsideW = saveRootW + L"\\asset-outside";
                if (!WriteTestText(assetOutsideW + L"\\secret.png", "outside-secret\n") ||
                    !WriteTestText(assetOutsideW + L"\\game.png", "outside-game\n") ||
                    !WriteTestText(assetOutsideW + L"\\fonts\\leak.ttf", "outside-leak\n"))
                    return Fail("could not create the asset reparse-point outside files");
                fixtureCleanup.trees.push_back(gameRootW);
                fixtureCleanup.trees.push_back(assetOutsideW);
                fixtureCleanup.trees.push_back(saveRootW + L"\\ck2net");
                modAssetJunctionW = assetModOneRootW + L"\\gfx\\linked";
                gameAssetJunctionW = gameRootW + L"\\gfx\\linkedgame";
                RemoveStaleJunction(modAssetJunctionW);
                RemoveStaleJunction(gameAssetJunctionW);
                const std::wstring assetJunctionOne =
                    L"cmd.exe /c mklink /J \"" + modAssetJunctionW + L"\" \"" +
                    assetOutsideW + L"\"";
                const std::wstring assetJunctionTwo =
                    L"cmd.exe /c mklink /J \"" + gameAssetJunctionW + L"\" \"" +
                    assetOutsideW + L"\"";
                if (_wsystem(assetJunctionOne.c_str()) != 0)
                    return Fail("could not create the asset reparse-point fixture junction");
                fixtureCleanup.junctions.push_back(modAssetJunctionW);
                if (_wsystem(assetJunctionTwo.c_str()) != 0)
                    return Fail("could not create the asset reparse-point fixture junction");
                fixtureCleanup.junctions.push_back(gameAssetJunctionW);
                if (SetEnvironmentVariableW(L"CK2NET_GAME_DIR", gameRootW.c_str()) == 0)
                    return Fail("could not set CK2NET_GAME_DIR for the asset fixture");
            }
        }

        auto* table = static_cast<Table*>(std::calloc(1, static_cast<size_t>(runtime.tableSize)));
        if (table == nullptr)
            return Fail("out of memory for the table");
        table->Version = runtime.abiVersion;
        FillTable(table);
        if (g_testHostSaveObserver != nullptr)
            return Fail("the save-event observer stand-in was set before Ck2NetHost_Initialize");
        if (EmitTestSaveEvent(1, "save games/probe.ck2", 0, 0, 0))
            return Fail("a save event reached an observer before Ck2NetHost_Initialize");

        auto initializeHost = reinterpret_cast<int(__cdecl*)(void*)>(runtime.initializeHost);
        auto loadMod = reinterpret_cast<int(__cdecl*)(const char*)>(runtime.loadMod);
        auto version = reinterpret_cast<int(__cdecl*)()>(runtime.version);
        auto shutdown = reinterpret_cast<int(__cdecl*)()>(runtime.shutdown);

        int hostResult = initializeHost(table);
        Say("[test-host] host: Ck2NetHost_Initialize -> %d\n", hostResult);
        if (hostResult != 0)
            return Fail("Ck2NetHost_Initialize answered %d", hostResult);
        if (g_testHostSaveObserver == nullptr)
            return Fail("Ck2NetHost_Initialize did not install the save-event observer through ABI 108");

        if (busyMode)
        {
            bool sawFailure = false;
            DWORD start = GetTickCount();
            while (GetTickCount() - start < 10000)
            {
                if (LogHasLineContaining("HTTP API failed to start"))
                {
                    sawFailure = true;
                    break;
                }
                Sleep(50);
            }
            if (!sawFailure)
                return Fail("a port already bound on 127.0.0.1:%d produced no failed-to-start log line", port);
            std::string line = FirstLogLineContaining("HTTP API failed to start");
            Say("[test-host] http busy line: %s\n", line.c_str());
            if (line.find(std::to_string(port)) == std::string::npos)
                return Fail("the failed-to-start line does not name port %d: %s", port, line.c_str());
            if (line.find("failed to start") == std::string::npos || line.find(": ") == std::string::npos)
                return Fail("the failed-to-start line does not name the error: %s", line.c_str());
            Sleep(500);
            int failureLines = CountLogLinesContaining("HTTP API failed to start");
            if (failureLines != 1)
                return Fail("port-already-bound logged %d failed-to-start line(s), expected one (no retry loop)",
                            failureLines);
            if (version() != kExpectedVersion)
                return Fail("the process did not stay alive after the port-busy failure");
            if (shutdown() != 0)
                return Fail("Ck2NetHost_Shutdown failed after the port-busy failure");
            closesocket(listener);
            runtime.close(runtime.context);
            FreeLibrary(runtime.hostfxrModule);
            Say("[test-host] HTTP BUSY CHECKS PASSED\n");
            return 0;
        }

        if (argc < 3)
            return Fail("usage: test-host.exe --http <mod folder> [<mod folder> ...]");
        for (int index = 2; index < argc; ++index)
        {
            std::wstring modPath = argv[index];
            char utf8[MAX_PATH * 4];
            int written = WideCharToMultiByte(CP_UTF8, 0, modPath.c_str(), -1, utf8,
                                              static_cast<int>(sizeof(utf8)), nullptr, nullptr);
            if (written == 0)
                return Fail("could not encode mod path %ls", modPath.c_str());
            int loaded = loadMod(utf8);
            Say("[test-host] http load mod %ls -> %d\n", modPath.c_str(), loaded);
            if (loaded != 0)
                return Fail("HTTP fixture mod '%ls' was rejected (result %d)", modPath.c_str(), loaded);
        }

        bool ready = false;
        DWORD start = GetTickCount();
        while (GetTickCount() - start < 15000)
        {
            if (LogHasLineContaining("HTTP API failed to start"))
            {
                std::string line = FirstLogLineContaining("HTTP API failed to start");
                return Fail("the HTTP host failed to start: %s", line.c_str());
            }
            HttpTestResponse ping;
            if (HttpCallTo("127.0.0.1", port, "GET", "/game/ping", "", ping, 300) &&
                ping.status == 200)
            {
                ready = true;
                break;
            }
            Sleep(50);
        }
        if (!ready)
            return Fail("the HTTP host did not answer GET /game/ping on 127.0.0.1:%d", port);
        if (!LogHasLineContaining("HTTP API listening on http://127.0.0.1:"))
            return Fail("no HTTP API listening log line was written");

        std::string problem;
        // The C# decision's AllowTooltip reached the host table with the decision name and key.
        if (g_conditionTooltips.size() != 1 ||
            g_conditionTooltips[0].name != "httptest_condition_decision" ||
            g_conditionTooltips[0].textKey != "httptest_condition_line")
            return Fail("the Http fixture's AllowTooltip did not reach SetDecisionConditionTooltip "
                        "with the decision name and key (%zu call(s))",
                        g_conditionTooltips.size());
        Say("[test-host] http condition tooltip: %s -> %s\n",
            g_conditionTooltips[0].name.c_str(), g_conditionTooltips[0].textKey.c_str());
        problem = CheckHttp(port, "core ping", "GET", "/game/ping", "", 200,
                            {"\"ok\":true", "\"service\":\"ck2net\""});
        if (!problem.empty()) return Fail("%s", problem.c_str());
        problem = CheckHttp(port, "mod GET", "GET", "/httptest/hello", "", 200,
                            {"\"message\":\"hello\""});
        if (!problem.empty()) return Fail("%s", problem.c_str());
        problem = CheckHttp(port, "route param + query", "GET", "/httptest/greet/Ada?suffix=!", "", 200,
                            {"\"greeting\":\"hi Ada!\"", "\"name\":\"Ada\"", "\"suffix\":\"!\""});
        if (!problem.empty()) return Fail("%s", problem.c_str());
        problem = CheckHttp(port, "mod POST body", "POST", "/httptest/echo/blue",
                            "{\"value\":\"abc\",\"count\":2}", 200,
                            {"\"tag\":\"blue\"", "\"value\":\"abc\"", "\"count\":2"});
        if (!problem.empty()) return Fail("%s", problem.c_str());
        problem = CheckHttp(port, "created", "GET", "/httptest/created", "", 201, {"\"id\":7"});
        if (!problem.empty()) return Fail("%s", problem.c_str());
        problem = CheckHttp(port, "no content", "GET", "/httptest/nocontent", "", 204, {});
        if (!problem.empty()) return Fail("%s", problem.c_str());
        problem = CheckHttp(port, "bad request", "GET", "/httptest/bad", "", 400,
                            {"\"status\":400", "\"error\":\"bad request fixture\""});
        if (!problem.empty()) return Fail("%s", problem.c_str());
        problem = CheckHttp(port, "not found", "GET", "/httptest/missing", "", 404,
                            {"\"status\":404", "\"error\":\"missing fixture\""});
        if (!problem.empty()) return Fail("%s", problem.c_str());
        problem = CheckHttp(port, "conflict", "GET", "/httptest/conflict", "", 409,
                            {"\"status\":409", "\"error\":\"conflict fixture\""});
        if (!problem.empty()) return Fail("%s", problem.c_str());
        problem = CheckHttp(port, "error", "GET", "/httptest/error", "", 500,
                            {"\"status\":500", "\"error\":\"error fixture\""});
        if (!problem.empty()) return Fail("%s", problem.c_str());
        problem = CheckHttp(port, "unmatched", "GET", "/no/such/route", "", 404,
                            {"\"status\":404"});
        if (!problem.empty()) return Fail("%s", problem.c_str());

        // A duplicate registration must have logged one line naming both mod ids and left the first route in place.
        int duplicateLines = CountLogLinesContaining("route 'GET /httptest/hello'");
        if (duplicateLines != 1)
            return Fail("duplicate route logged %d line(s), expected one", duplicateLines);
        std::string duplicateLine = FirstLogLineContaining("route 'GET /httptest/hello'");
        Say("[test-host] http duplicate line: %s\n", duplicateLine.c_str());
        if (duplicateLine.find("httpdup") == std::string::npos ||
            duplicateLine.find("httptest") == std::string::npos ||
            duplicateLine.find("refused") == std::string::npos)
            return Fail("duplicate line does not name both mod ids and the refusal: %s",
                        duplicateLine.c_str());
        problem = CheckHttp(port, "first wins", "GET", "/httptest/hello", "", 200,
                            {"\"message\":\"hello\""});
        if (!problem.empty()) return Fail("%s", problem.c_str());
        problem = CheckHttp(port, "other method allowed", "POST", "/httptest/hello", "", 200,
                            {"\"message\":\"post-ok\""});
        if (!problem.empty()) return Fail("%s", problem.c_str());

        // Handler exceptions must become 500 JSON with one log line, not process death; the next request still answers.
        problem = CheckHttp(port, "handler throws", "GET", "/httptest/throws", "", 500,
                            {"\"status\":500", "\"error\":\"internal server error\""});
        if (!problem.empty()) return Fail("%s", problem.c_str());
        int throwLines = CountLogLinesContaining("HTTP route GET /httptest/throws threw");
        if (throwLines != 1)
            return Fail("throwing handler logged %d line(s), expected one", throwLines);
        std::string throwLine = FirstLogLineContaining("HTTP route GET /httptest/throws threw");
        Say("[test-host] http throw line: %s\n", throwLine.c_str());
        if (throwLine.find("InvalidOperationException: http handler fixture throws") ==
            std::string::npos)
            return Fail("throw line does not name the exception: %s", throwLine.c_str());
        problem = CheckHttp(port, "alive after throw", "GET", "/game/ping", "", 200,
                            {"\"ok\":true"});
        if (!problem.empty()) return Fail("%s", problem.c_str());

        problem = CheckHttp(port, "async handler throws", "GET", "/httptest/throws-async", "",
                            500, {"\"status\":500", "\"error\":\"internal server error\""});
        if (!problem.empty()) return Fail("%s", problem.c_str());
        int asyncThrowLines = CountLogLinesContaining("HTTP route GET /httptest/throws-async threw");
        if (asyncThrowLines != 1)
            return Fail("throwing async handler logged %d line(s), expected one", asyncThrowLines);
        std::string asyncThrowLine =
            FirstLogLineContaining("HTTP route GET /httptest/throws-async threw");
        Say("[test-host] http async throw line: %s\n", asyncThrowLine.c_str());
        if (asyncThrowLine.find("InvalidOperationException: async handler fixture throws") ==
            std::string::npos)
            return Fail("async throw line does not name the exception: %s",
                        asyncThrowLine.c_str());
        problem = CheckHttp(port, "alive after async throw", "GET", "/game/ping", "", 200,
                            {"\"ok\":true"});
        if (!problem.empty()) return Fail("%s", problem.c_str());

        // Static mod UI route: GET/HEAD /ui/<mod>/... serves the active mod's ui folder.
        {
            std::string uiProblem = RunUiStaticChecks(port, uiRootW);
            if (!uiProblem.empty()) return Fail("%s", uiProblem.c_str());
            Say("[test-host] http ui static checks passed\n");
        }

        // Asset route: GET/HEAD /game/assets/<root>/... serves active mods over the game install.
        {
            HttpPump assetPump;
            assetPump.Start();
            std::string assetProblem = RunAssetChecks(
                port, gameRootW, assetModOneRootW, assetModTwoRootW, assetOutsideW,
                saveRootW + L"\\ck2se\\cache\\assets");
            assetPump.Stop();
            if (!assetProblem.empty()) return Fail("%s", assetProblem.c_str());
            Say("[test-host] http asset checks passed\n");
        }

        // Game-thread dispatch: a route handler awaits OnGameThread; the simulated pump thread
        // drains the native stand-in queue and invokes the managed executor thunk.
        {
            HttpPump pump;
            {
                // No tick is draining the queue yet: status must still answer from the (empty)
                // snapshot with phase unknown instead of hanging or returning 503.
                auto statusStart = std::chrono::steady_clock::now();
                HttpTestResponse noTick;
                if (!HttpCallTo("127.0.0.1", port, "GET", "/game/status", "", noTick))
                    return Fail("status without a pump failed (%s)", noTick.error.c_str());
                const long long statusMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                                               std::chrono::steady_clock::now() - statusStart)
                                               .count();
                Say("[test-host] http status no tick: %d %s (%lld ms)\n", noTick.status,
                    noTick.body.c_str(), statusMs);
                if (noTick.status != 200 || noTick.body != "{\"phase\":\"unknown\"}")
                    return Fail("status without a pump answered %d %s, expected 200 "
                                "{\"phase\":\"unknown\"}",
                                noTick.status, noTick.body.c_str());
                if (statusMs > 3000)
                    return Fail("status without a pump blocked for %lld ms", statusMs);
            }
            pump.Start();
            {
                // Co-save over HTTP: a bare Kestrel handler thread has no ambient mod and is not the
                // game thread, so global and entity calls fail closed without reading the handle;
                // route data access goes through OnGameThread, which carries the route's ModId onto
                // the pump thread, and a second route ModId has its own store section.
                const int offThreadBaseReadsBefore = g_baseReadCalls;
                const int noModLinesBefore = CountLogLinesContaining("no calling mod");
                const int gameThreadLinesBefore = CountLogLinesContaining("not on the game thread");
                problem = CheckHttp(port, "cosave http offthread", "GET", "/httptest/cosave/offthread",
                                    "", 200,
                                    {"\"global\":0", "\"globalHas\":false", "\"value\":0",
                                     "\"has\":false"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (CountLogLinesContaining("no calling mod") < noModLinesBefore + 3)
                    return Fail("bare HTTP cosave global calls did not log the no-calling-mod refusals "
                                "(%d new line(s))",
                                CountLogLinesContaining("no calling mod") - noModLinesBefore);
                if (CountLogLinesContaining("not on the game thread") < gameThreadLinesBefore + 3)
                    return Fail("bare HTTP cosave entity calls did not log the game-thread refusals "
                                "(%d new line(s))",
                                CountLogLinesContaining("not on the game thread") - gameThreadLinesBefore);
                if (g_baseReadCalls != offThreadBaseReadsBefore)
                    return Fail("a bare HTTP cosave entity call read the handle (%d BaseRead call(s))",
                                g_baseReadCalls - offThreadBaseReadsBefore);
                problem = CheckHttp(port, "cosave http ongamethread 1", "GET",
                                    "/httptest/cosave/ongamethread", "", 200,
                                    {"\"value\":1", "\"visits\":10", "\"has\":true"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "cosave http ongamethread 2", "GET",
                                    "/httptest/cosave/ongamethread", "", 200,
                                    {"\"value\":2", "\"visits\":11", "\"has\":true"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "cosave http other mod isolated", "GET",
                                    "/httptest/cosave/other", "", 200, {"\"value\":0"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
            }
            {
                // World collections over HTTP: off the pump thread every member fails closed and
                // touches neither the world source nor a title handle; the OnGameThread job walks
                // the stand-in world and takes the store fast path.
                const int titleGetsBefore = g_titleGetCalls;
                problem = CheckHttp(port, "world http offthread", "GET",
                                    "/httptest/world/offthread", "", 200,
                                    {"\"characterCount\":0", "\"enumerated\":0",
                                     "\"byIdValid\":false", "\"provinceCount\":0",
                                     "\"titleCount\":0", "\"stored\":0"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (CountLogLinesContaining("Characters.Count refused: not on the game thread") < 1 ||
                    CountLogLinesContaining("Characters.GetEnumerator refused: not on the game thread") < 1 ||
                    CountLogLinesContaining("Characters.ById refused: not on the game thread") < 1 ||
                    CountLogLinesContaining("Characters.GetAll('world_key') refused: not on the game thread") < 1 ||
                    CountLogLinesContaining("Provinces.Count refused: not on the game thread") < 1 ||
                    CountLogLinesContaining("Titles.Count refused: not on the game thread") < 1)
                    return Fail("a bare HTTP world call did not log the game-thread refusals");
                if (g_titleGetCalls != titleGetsBefore)
                    return Fail("a bare HTTP world call touched the title pool (%d new TitleGet call(s))",
                                g_titleGetCalls - titleGetsBefore);
                problem = CheckHttp(port, "world http ongamethread", "GET",
                                    "/httptest/world/ongamethread", "", 200,
                                    {"\"characterCount\":3",
                                     "\"characterIds\":\"4242,4243,-2147483648\"",
                                     "\"validCharacters\":2", "\"provinceCount\":1",
                                     "\"provinceIds\":\"7\"", "\"titleCount\":3",
                                     "\"titleIds\":\"0,1,2\"", "\"firstValid\":true",
                                     "\"firstId\":4242", "\"deadValid\":false",
                                     "\"stored\":\"5\"", "\"storedCount\":1",
                                     "\"storedPairs\":1"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_titleGetCalls < titleGetsBefore + 3)
                    return Fail("the OnGameThread title walk did not reach the title pool");
            }
            {
                // Co-save save/load bridge: the managed host installed its observer through ABI
                // 107; synthetic CoSaveEvents drive the bag store, resolving the absolute path
                // from a stand-in playset active user directory plus "save games/<name>.ck2".
                const std::wstring playsetRootW = saveRootW + L"\\PlaysetDir";
                const std::wstring playsetSaveW = playsetRootW + L"\\save games";
                if (!EnsureTestDirectory(playsetSaveW))
                    return Fail("could not create the co-save playset fixture folder");
                fixtureCleanup.trees.push_back(playsetRootW);
                char playsetUtf8[2048] = {};
                if (WideCharToMultiByte(CP_UTF8, 0, playsetRootW.c_str(), -1, playsetUtf8,
                                        static_cast<int>(sizeof(playsetUtf8)), nullptr,
                                        nullptr) <= 0)
                    return Fail("could not encode the co-save playset fixture folder");
                g_testHostActiveUserDirectory = playsetUtf8;
                const char* checksum = "0123456789abcdef0123456789abcdef";
                std::string saveText = "CK2txt\n\tchecksum=\"";
                saveText += checksum;
                saveText += "\"\n";
                auto fileExists = [](const std::wstring& path) {
                    return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
                };
                auto readText = [](const std::wstring& path) {
                    std::vector<unsigned char> bytes;
                    if (!ReadTestFileBytes(path, bytes)) return std::string();
                    return std::string(bytes.begin(), bytes.end());
                };
                auto emit = [&](const char* label, int event, const char* streamPath, int flags,
                                int result, int ironman) -> std::string {
                    const int before = g_testHostSaveEventCalls;
                    if (!EmitTestSaveEvent(event, streamPath, flags, result, ironman) ||
                        g_testHostSaveEventCalls != before + 1)
                        return std::string(label) + ": the managed observer did not run";
                    return std::string();
                };
                if (!WriteTestText(playsetSaveW + L"\\cosavetest.ck2", saveText.c_str()))
                    return Fail("could not write the co-save fixture save");
                problem = CheckHttp(port, "cosave bridge write value", "GET",
                                    "/httptest/cosave/writevalue", "", 200,
                                    {"\"value\":12", "\"visit\":34"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                const int cosaveWriteLines = CountLogLinesContaining("co-save: wrote '");
                const int cosaveWriteInfoLines = CountLogLinesContainingAtLevel("co-save: wrote '", 0);
                const int cosaveWriteWarnLines = CountLogLinesContainingAtLevel("co-save: wrote '", 1);
                problem = emit("cosave written event", 1, "save games/cosavetest.ck2", 0, 0, 0);
                if (!problem.empty()) return Fail("%s", problem.c_str());
                const std::wstring cosavetestSave = playsetSaveW + L"\\cosavetest.ck2";
                const std::wstring cosavetestCosave = cosavetestSave + L".cosave";
                std::string cosaveText = readText(cosavetestCosave);
                const std::string cosaveWriteLine = FirstLogLineContaining("co-save: wrote '");
                const std::string expectedWriteTail =
                    "save games\\cosavetest.ck2.cosave' (" +
                    std::to_string(cosaveText.size()) + " bytes)";
                if (CountLogLinesContaining("co-save: wrote '") != cosaveWriteLines + 1 ||
                    CountLogLinesContainingAtLevel("co-save: wrote '", 0) !=
                        cosaveWriteInfoLines + 1 ||
                    CountLogLinesContainingAtLevel("co-save: wrote '", 1) != cosaveWriteWarnLines ||
                    cosaveWriteLine.find(expectedWriteTail) == std::string::npos)
                    return Fail("Written did not log one co-save write line at info level with "
                                "the absolute path and byte count: %s", cosaveWriteLine.c_str());
                if (cosaveText.find("\"format\":1") == std::string::npos ||
                    cosaveText.find(checksum) == std::string::npos ||
                    cosaveText.find("\"save_value\"") == std::string::npos ||
                    cosaveText.find("\"save_visit\"") == std::string::npos)
                    return Fail("Written did not write the expected <save>.cosave: %s",
                                cosaveText.c_str());
                if (fileExists(saveGamesW + L"\\cosavetest.ck2.cosave"))
                    return Fail("the co-save landed in the base save folder, not the active user directory");
                if (readText(cosavetestSave) != saveText)
                    return Fail("the save event modified the save file bytes");
                problem = emit("cosave reset event", 0, nullptr, 0, 0, 0);
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "cosave reset cleared", "GET", "/httptest/cosave/readvalue",
                                    "", 200, {"\"value\":0", "\"has\":false", "\"visit\":0"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = emit("cosave load begin", 3, "save games/cosavetest.ck2", 0, 0, 0);
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = emit("cosave load end", 4, "save games/cosavetest.ck2", 0, 0, 0);
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "cosave load restored", "GET",
                                    "/httptest/cosave/readvalue", "", 200,
                                    {"\"value\":12", "\"has\":true", "\"visit\":34"});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                // A Written event with result 6 (the game's write failure codes) writes nothing.
                if (!WriteTestText(playsetSaveW + L"\\res6.ck2", saveText.c_str()))
                    return Fail("could not write the failed-save fixture");
                const int res6WriteLines = CountLogLinesContaining("co-save: wrote '");
                problem = emit("cosave failed written event", 1, "save games/res6.ck2", 0, 6, 0);
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (fileExists(playsetSaveW + L"\\res6.ck2.cosave") ||
                    CountLogLinesContaining("co-save: wrote '") != res6WriteLines)
                    return Fail("a Written event with result 6 wrote a co-save or a write line");

                // AutoWritten mirrors the game's autosave.ck2 -> oldautosave -> olderautosave chain:
                // four autosaves in a row keep three co-saves aligned with their saves and drop the oldest.
                const wchar_t* chainNames[] = {L"autosave", L"oldautosave", L"olderautosave"};
                for (const wchar_t* name : chainNames)
                {
                    DeleteFileW((playsetSaveW + L"\\" + name + L".ck2").c_str());
                    DeleteFileW((playsetSaveW + L"\\" + name + L".ck2.cosave").c_str());
                }
                const char* chainChecksums[4] = {
                    "11111111111111111111111111111111",
                    "22222222222222222222222222222222",
                    "33333333333333333333333333333333",
                    "44444444444444444444444444444444",
                };
                auto chainSaveText = [](const char* sum) {
                    std::string text = "CK2txt\n\tchecksum=\"";
                    text += sum;
                    text += "\"\n";
                    return text;
                };
                auto rotateChainSaves = [&]() {
                    const std::wstring autoSavePath = playsetSaveW + L"\\autosave.ck2";
                    const std::wstring oldSavePath = playsetSaveW + L"\\oldautosave.ck2";
                    const std::wstring olderSavePath = playsetSaveW + L"\\olderautosave.ck2";
                    if (!fileExists(autoSavePath))
                        return;
                    if (fileExists(oldSavePath))
                    {
                        if (fileExists(olderSavePath))
                            DeleteFileW(olderSavePath.c_str());
                        MoveFileExW(oldSavePath.c_str(), olderSavePath.c_str(),
                                    MOVEFILE_REPLACE_EXISTING);
                    }
                    MoveFileExW(autoSavePath.c_str(), oldSavePath.c_str(), MOVEFILE_REPLACE_EXISTING);
                };
                auto cosaveShows = [&](const wchar_t* name, const char* sum) {
                    std::string text = readText(playsetSaveW + L"\\" + name + L".ck2.cosave");
                    return text.find("\"format\":1") != std::string::npos &&
                           text.find(sum) != std::string::npos &&
                           text.find("\"saveName\":\"autosave.ck2\"") != std::string::npos;
                };
                const int autoRotateLines = CountLogLinesContaining(
                    "co-save: rotated 'autosave.ck2.cosave' -> 'oldautosave.ck2.cosave'");
                const int oldRotateLines = CountLogLinesContaining(
                    "co-save: rotated 'oldautosave.ck2.cosave' -> 'olderautosave.ck2.cosave'");
                const int dropLines = CountLogLinesContaining(
                    "co-save: dropped 'olderautosave.ck2.cosave'");
                const int autoWriteLines = CountLogLinesContaining("co-save: wrote '");
                const int rotateInfoLines = CountLogLinesContainingAtLevel("co-save: rotated '", 0);
                const int rotateWarnLines = CountLogLinesContainingAtLevel("co-save: rotated '", 1);
                const int dropInfoLines = CountLogLinesContainingAtLevel("co-save: dropped '", 0);
                const int dropWarnLines = CountLogLinesContainingAtLevel("co-save: dropped '", 1);
                const int autoWriteInfoLines = CountLogLinesContainingAtLevel("co-save: wrote '", 0);
                const int autoWriteWarnLines = CountLogLinesContainingAtLevel("co-save: wrote '", 1);
                for (int generation = 0; generation < 4; ++generation)
                {
                    if (generation > 0)
                        rotateChainSaves();
                    std::string chainText = chainSaveText(chainChecksums[generation]);
                    if (!WriteTestText(playsetSaveW + L"\\autosave.ck2", chainText.c_str()))
                        return Fail("could not write the autosave co-save rotation fixture");
                    problem = emit("cosave autosave written event", 2, "save games/autosave.ck2",
                                   0, 0, 0);
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                    if (generation >= 2 &&
                        (!cosaveShows(L"autosave", chainChecksums[generation]) ||
                         !cosaveShows(L"oldautosave", chainChecksums[generation - 1]) ||
                         !cosaveShows(L"olderautosave", chainChecksums[generation - 2])))
                        return Fail("AutoWritten left the autosave co-save chain with the wrong identities");
                }
                for (const wchar_t* name : chainNames)
                    if (readText(playsetSaveW + L"\\" + name + L".ck2.cosave")
                            .find(chainChecksums[0]) != std::string::npos)
                        return Fail("the fourth AutoWritten did not drop the oldest co-save");
                if (CountLogLinesContaining(
                        "co-save: rotated 'autosave.ck2.cosave' -> 'oldautosave.ck2.cosave'") !=
                        autoRotateLines + 3 ||
                    CountLogLinesContaining(
                        "co-save: rotated 'oldautosave.ck2.cosave' -> 'olderautosave.ck2.cosave'") !=
                        oldRotateLines + 2 ||
                    CountLogLinesContaining("co-save: dropped 'olderautosave.ck2.cosave'") !=
                        dropLines + 1 ||
                    CountLogLinesContaining("co-save: wrote '") != autoWriteLines + 4 ||
                    CountLogLinesContainingAtLevel("co-save: rotated '", 0) !=
                        rotateInfoLines + 5 ||
                    CountLogLinesContainingAtLevel("co-save: rotated '", 1) != rotateWarnLines ||
                    CountLogLinesContainingAtLevel("co-save: dropped '", 0) != dropInfoLines + 1 ||
                    CountLogLinesContainingAtLevel("co-save: dropped '", 1) != dropWarnLines ||
                    CountLogLinesContainingAtLevel("co-save: wrote '", 0) !=
                        autoWriteInfoLines + 4 ||
                    CountLogLinesContainingAtLevel("co-save: wrote '", 1) != autoWriteWarnLines)
                    return Fail("AutoWritten rotation did not log one info line per rename, drop and write");

                // Ironman save skips with one line and writes no file.
                if (!WriteTestText(playsetSaveW + L"\\ironman.ck2", saveText.c_str()))
                    return Fail("could not write the ironman save fixture");
                const int ironmanSaveLines = CountLogLinesContaining("ironman save");
                const int ironmanSaveWarnLines = CountLogLinesContainingAtLevel("ironman save", 1);
                const int ironmanWriteLines = CountLogLinesContaining("co-save: wrote '");
                problem = emit("cosave ironman save event", 1, "save games/ironman.ck2", 0, 0, 1);
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (fileExists(playsetSaveW + L"\\ironman.ck2.cosave") ||
                    CountLogLinesContaining("ironman save") != ironmanSaveLines + 1 ||
                    CountLogLinesContainingAtLevel("ironman save", 1) !=
                        ironmanSaveWarnLines + 1 ||
                    CountLogLinesContaining("co-save: wrote '") != ironmanWriteLines)
                    return Fail("an ironman save did not skip with one warning line and no write line");

                // Ironman load clears the store with one line and attaches nothing.
                problem = CheckHttp(port, "cosave bridge write value again", "GET",
                                    "/httptest/cosave/writevalue", "", 200, {"\"value\":12"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                const int ironmanLoadLines = CountLogLinesContaining("ironman load");
                problem = emit("cosave ironman load begin", 3, "save games/cosavetest.ck2", 0, 0, 0);
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = emit("cosave ironman load end", 4, "save games/cosavetest.ck2", 0, 0, 1);
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (CountLogLinesContaining("ironman load") != ironmanLoadLines + 1)
                    return Fail("an ironman load did not log its skip line");
                problem = CheckHttp(port, "cosave ironman load cleared", "GET",
                                    "/httptest/cosave/readvalue", "", 200,
                                    {"\"value\":0", "\"has\":false"});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                // LoadEnd with no path (cloud or multiplayer) clears the store silently.
                problem = CheckHttp(port, "cosave bridge write value for cloud", "GET",
                                    "/httptest/cosave/writevalue", "", 200, {"\"value\":12"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = emit("cosave cloud load end", 4, nullptr, 0, 0, 0);
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "cosave cloud load cleared", "GET",
                                    "/httptest/cosave/readvalue", "", 200,
                                    {"\"value\":0", "\"has\":false"});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                // A missing co-save leaves the store empty with one warning line.
                if (!WriteTestText(playsetSaveW + L"\\missing.ck2", saveText.c_str()))
                    return Fail("could not write the missing co-save fixture");
                problem = CheckHttp(port, "cosave bridge write value for missing", "GET",
                                    "/httptest/cosave/writevalue", "", 200, {"\"value\":12"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                const int missingLines = CountLogLinesContaining("no co-save beside");
                const int missingWarnLines = CountLogLinesContainingAtLevel("no co-save beside", 1);
                problem = emit("cosave missing load begin", 3, "save games/missing.ck2", 0, 0, 0);
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = emit("cosave missing load end", 4, "save games/missing.ck2", 0, 0, 0);
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (CountLogLinesContaining("no co-save beside") != missingLines + 1 ||
                    CountLogLinesContainingAtLevel("no co-save beside", 1) != missingWarnLines + 1)
                    return Fail("a missing co-save did not log one warning line");
                problem = CheckHttp(port, "cosave missing left store empty", "GET",
                                    "/httptest/cosave/readvalue", "", 200,
                                    {"\"value\":0", "\"has\":false"});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                // A mismatched checksum refuses the co-save with one line and leaves the file intact.
                if (!WriteTestText(playsetSaveW + L"\\mismatch.ck2", saveText.c_str()))
                    return Fail("could not write the mismatch save fixture");
                std::string mismatchCosave =
                    "{\"format\":1,\"identity\":{\"scheme\":\"payload-checksum\",\"checksum\":"
                    "\"ffffffffffffffffffffffffffffffff\",\"saveName\":\"mismatch.ck2\","
                    "\"saveSize\":";
                mismatchCosave += std::to_string(saveText.size());
                mismatchCosave += "},\"mods\":{}}";
                if (!WriteTestText(playsetSaveW + L"\\mismatch.ck2.cosave",
                                   mismatchCosave.c_str()))
                    return Fail("could not write the mismatch co-save fixture");
                problem = CheckHttp(port, "cosave bridge write value for mismatch", "GET",
                                    "/httptest/cosave/writevalue", "", 200, {"\"value\":12"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                const int refusalLines = CountLogLinesContaining("co-save refused: checksum");
                const int refusalWarnLines =
                    CountLogLinesContainingAtLevel("co-save refused: checksum", 1);
                problem = emit("cosave mismatch load begin", 3, "save games/mismatch.ck2", 0, 0, 0);
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = emit("cosave mismatch load end", 4, "save games/mismatch.ck2", 0, 0, 0);
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (CountLogLinesContaining("co-save refused: checksum") != refusalLines + 1 ||
                    CountLogLinesContainingAtLevel("co-save refused: checksum", 1) !=
                        refusalWarnLines + 1 ||
                    readText(playsetSaveW + L"\\mismatch.ck2.cosave") != mismatchCosave)
                    return Fail("a mismatched co-save was not refused with one warning line and left untouched");
                problem = CheckHttp(port, "cosave mismatch left store empty", "GET",
                                    "/httptest/cosave/readvalue", "", 200,
                                    {"\"value\":0", "\"has\":false"});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                // A fault inside the managed observer is logged once and never reaches the caller.
                problem = CheckHttp(port, "cosave bridge write value for fault", "GET",
                                    "/httptest/cosave/writevalue", "", 200, {"\"value\":12"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                const std::string cosaveBeforeFault = readText(cosavetestCosave);
                const int faultLines = CountLogLinesContaining("co-save observer failed");
                SetEnvironmentVariableW(L"CK2NET_TEST_COSAVE_FAULT", L"1");
                problem = emit("cosave faulted event", 1, "save games/cosavetest.ck2", 0, 0, 0);
                SetEnvironmentVariableW(L"CK2NET_TEST_COSAVE_FAULT", nullptr);
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (CountLogLinesContaining("co-save observer failed") != faultLines + 1 ||
                    readText(cosavetestCosave) != cosaveBeforeFault)
                    return Fail("a fault in the managed observer was not caught with one log line "
                                "and the native event call did not return");
                g_testHostActiveUserDirectory.clear();
            }
            {
                auto expectStatus = [&](const char* label, int phase, int pausedKnown, int paused,
                                        int speedKnown, int speed, int dateKnown, int date,
                                        int playerKnown, int playerId, const char* playerName,
                                        const char* expected,
                                        int pausedByEvent = -1) -> std::string {
                    SetTestHostGameStatus(phase, pausedKnown, paused, speedKnown, speed, dateKnown,
                                          date, playerKnown, playerId, playerName, pausedByEvent);
                    if (!pump.SyncState())
                        return std::string(label) + ": the pump did not apply the status state";
                    HttpTestResponse response;
                    if (!HttpCallTo("127.0.0.1", port, "GET", "/game/status", "", response))
                        return std::string(label) + ": request failed (" + response.error + ")";
                    Say("[test-host] http %s: GET /game/status -> %d %s\n", label, response.status,
                        response.body.c_str());
                    if (response.status != 200)
                        return std::string(label) + ": status " + std::to_string(response.status) +
                               ", expected 200 (body: " + response.body + ")";
                    if (response.body != expected)
                        return std::string(label) + ": body [" + response.body + "], expected [" +
                               expected + "]";
                    return std::string();
                };
                std::string statusProblem = expectStatus(
                    "status launcher", 1, 1, 1, 1, 5, 1, 10660915, 1, 99, "ignored",
                    "{\"phase\":\"launcher\"}");
                if (!statusProblem.empty()) return Fail("%s", statusProblem.c_str());
                statusProblem = expectStatus("status main menu", 2, 0, 0, 0, 1, 0, 0, 0, 0, "",
                                             "{\"phase\":\"mainMenu\"}");
                if (!statusProblem.empty()) return Fail("%s", statusProblem.c_str());
                statusProblem = expectStatus(
                    "status inGame", 3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada",
                    "{\"phase\":\"inGame\",\"paused\":true,\"speed\":3,\"date\":\"10660915\","
                    "\"player\":{\"id\":4242,\"name\":\"Ada\"}}");
                if (!statusProblem.empty()) return Fail("%s", statusProblem.c_str());
                statusProblem = expectStatus(
                    "status inGame paused false", 3, 1, 0, 1, 5, 1, 9720311, 1, 7, "Bjorn",
                    "{\"phase\":\"inGame\",\"paused\":false,\"speed\":5,\"date\":\"09720311\","
                    "\"player\":{\"id\":7,\"name\":\"Bjorn\"}}");
                if (!statusProblem.empty()) return Fail("%s", statusProblem.c_str());
                statusProblem = expectStatus("status inGame unknown fields", 3, 0, 0, 0, 0, 0, 0,
                                             0, 0, "", "{\"phase\":\"inGame\"}");
                if (!statusProblem.empty()) return Fail("%s", statusProblem.c_str());
                statusProblem = expectStatus(
                    "status inGame pausedByEvent true", 3, 1, 1, 1, 3, 1, 10660915, 1, 4242,
                    "Ada",
                    "{\"phase\":\"inGame\",\"paused\":true,\"pausedByEvent\":true,\"speed\":3,"
                    "\"date\":\"10660915\",\"player\":{\"id\":4242,\"name\":\"Ada\"}}",
                    1);
                if (!statusProblem.empty()) return Fail("%s", statusProblem.c_str());
                statusProblem = expectStatus(
                    "status inGame pausedByEvent false", 3, 1, 1, 1, 3, 1, 10660915, 1, 4242,
                    "Ada",
                    "{\"phase\":\"inGame\",\"paused\":true,\"pausedByEvent\":false,\"speed\":3,"
                    "\"date\":\"10660915\",\"player\":{\"id\":4242,\"name\":\"Ada\"}}",
                    0);
                if (!statusProblem.empty()) return Fail("%s", statusProblem.c_str());
                statusProblem = expectStatus(
                    "status inGame not paused pausedByEvent false", 3, 1, 0, 1, 5, 1, 9720311, 1,
                    7, "Bjorn",
                    "{\"phase\":\"inGame\",\"paused\":false,\"pausedByEvent\":false,"
                    "\"speed\":5,\"date\":\"09720311\",\"player\":{\"id\":7,\"name\":\"Bjorn\"}}",
                    0);
                if (!statusProblem.empty()) return Fail("%s", statusProblem.c_str());
                statusProblem = expectStatus(
                    "status inGame pausedByEvent unknown omit", 3, 1, 1, 1, 3, 1, 10660915, 1,
                    4242, "Ada",
                    "{\"phase\":\"inGame\",\"paused\":true,\"speed\":3,\"date\":\"10660915\","
                    "\"player\":{\"id\":4242,\"name\":\"Ada\"}}",
                    -1);
                if (!statusProblem.empty()) return Fail("%s", statusProblem.c_str());
                statusProblem = expectStatus(
                    "status inGame paused unknown pausedByEvent omit", 3, 0, 0, 0, 1, 0, 0, 0,
                    0, "", "{\"phase\":\"inGame\"}", 0);
                if (!statusProblem.empty()) return Fail("%s", statusProblem.c_str());
                statusProblem = expectStatus(
                    "status launcher pausedByEvent omitted", 1, 1, 1, 1, 5, 1, 10660915, 1, 99,
                    "ignored", "{\"phase\":\"launcher\"}", 1);
                if (!statusProblem.empty()) return Fail("%s", statusProblem.c_str());
                statusProblem = expectStatus(
                    "status main menu pausedByEvent omitted", 2, 1, 1, 1, 3, 1, 10660915, 1, 4242,
                    "Ada", "{\"phase\":\"mainMenu\"}", 1);
                if (!statusProblem.empty()) return Fail("%s", statusProblem.c_str());
                statusProblem = expectStatus("status unknown", 0, 0, 0, 0, 0, 0, 0, 0, 0, "",
                                             "{\"phase\":\"unknown\"}");
                if (!statusProblem.empty()) return Fail("%s", statusProblem.c_str());
                statusProblem = expectStatus("status unknown pausedByEvent omitted", 0, 1, 1, 1,
                                             3, 1, 10660915, 1, 4242, "Ada",
                                             "{\"phase\":\"unknown\"}", 1);
                if (!statusProblem.empty()) return Fail("%s", statusProblem.c_str());
                // Leave the last cached status at the full inGame body for the paused-pump check.
                statusProblem = expectStatus(
                    "status warm snapshot", 3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada",
                    "{\"phase\":\"inGame\",\"paused\":true,\"speed\":3,\"date\":\"10660915\","
                    "\"player\":{\"id\":4242,\"name\":\"Ada\"}}");
                if (!statusProblem.empty()) return Fail("%s", statusProblem.c_str());
            }
            {
                // POST /game/event/{namespace}/{id}: the route runs its fire on the pump thread,
                // the registered event's immediate body changes state another route reads, and
                // the refusals answer their documented JSON shapes.
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
                problem = CheckHttp(port, "event fires before", "GET", "/httptest/event-fires", "",
                                    200, {"\"fires\":0"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                const int routeFiresBefore = g_eventRouteFires;
                const int routeCallsBefore = g_eventRouteCalls;
                problem = CheckHttp(port, "event fires percas.2", "POST", "/game/event/percas/2", "",
                                    200, {"{\"ok\":true,\"event\":\"percas.2\",\"character\":4242}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_eventRouteFires != routeFiresBefore + 1 ||
                    g_eventRouteCalls != routeCallsBefore + 1 ||
                    g_eventRouteLastName != "percas.2" || g_eventRouteLastEventId != 1000002 ||
                    g_eventRouteLastCharacterId != 4242 || g_eventRouteLastController != 0)
                    return Fail("event route fire did not reach the stand-in once with percas.2: "
                                "fires %d calls %d name %s id %d character %d controller %d",
                                g_eventRouteFires, g_eventRouteCalls,
                                g_eventRouteLastName.c_str(), g_eventRouteLastEventId,
                                g_eventRouteLastCharacterId, g_eventRouteLastController);
                if (pump.threadId.load() == 0 || g_eventRouteLastThreadId != pump.threadId.load())
                    return Fail("event route fire ran on thread %lu, not the pump thread %lu",
                                static_cast<unsigned long>(g_eventRouteLastThreadId),
                                static_cast<unsigned long>(pump.threadId.load()));
                problem = CheckHttp(port, "event effect observed", "GET", "/httptest/event-fires", "",
                                    200, {"\"fires\":1"});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                const int missLinesBefore = CountLogLinesContaining("no event answers that namespace and id");
                problem = CheckHttp(port, "event unknown id", "POST", "/game/event/percas/99", "",
                                    404, {"{\"status\":404,\"error\":\"no event named percas.99\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (CountLogLinesContaining("no event answers that namespace and id") !=
                        missLinesBefore + 1)
                    return Fail("unknown event id did not write exactly one log line");
                if (g_eventRouteFires != routeFiresBefore + 1)
                    return Fail("an unknown event id reached the fire");

                const int callsBeforeBadId = g_eventRouteCalls;
                problem = CheckHttp(port, "event non-numeric id", "POST", "/game/event/percas/abc",
                                    "", 400,
                                    {"{\"status\":400,\"error\":\"event id must be decimal digits\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "event negative id", "POST", "/game/event/percas/-1", "",
                                    400, {"\"status\":400"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_eventRouteCalls != callsBeforeBadId)
                    return Fail("a non-numeric id reached the game-thread fire");

                SetTestHostGameStatus(2, 0, 0, 0, 1, 0, 0, 0, 0, "");
                problem = CheckHttp(port, "event mainMenu", "POST", "/game/event/percas/2", "",
                                    409,
                                    {"{\"status\":409,\"error\":\"the game is not in a loaded "
                                     "session (phase: mainMenu)\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                SetTestHostGameStatus(1, 0, 0, 0, 1, 0, 0, 0, 0, "");
                problem = CheckHttp(port, "event launcher", "POST", "/game/event/percas/2", "",
                                    409,
                                    {"{\"status\":409,\"error\":\"the game is not in a loaded "
                                     "session (phase: launcher)\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                SetTestHostGameStatus(0, 0, 0, 0, 1, 0, 0, 0, 0, "");
                problem = CheckHttp(port, "event phase unknown", "POST", "/game/event/percas/2",
                                    "", 409,
                                    {"{\"status\":409,\"error\":\"the game is not in a loaded "
                                     "session (phase: unknown)\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                SetTestHostGameStatus(3, 0, 0, 0, 1, 0, 0, 0, 0, "");
                problem = CheckHttp(port, "event no player", "POST", "/game/event/percas/2", "",
                                    409,
                                    {"{\"status\":409,\"error\":\"the player character is not "
                                     "available\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_eventRouteFires != routeFiresBefore + 1)
                    return Fail("a refused phase reached the fire");
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
            }
            {
                // POST /game/event/{namespace}/{id} with {"character":<id>}: the body targets
                // another live character, absent/null keeps the active player, controller picks
                // the code word 192 receives (default auto), malformed bodies are 400 on the HTTP
                // thread before any game job, unknown id 404, wrong phase 409 and engine fault 503.
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
                g_testHostEventCharacterIds.clear();
                g_testHostEventCharacterIds.push_back(12);
                g_eventRouteCharacterCalls = 0;
                g_eventRouteStatusOverride = -1;

                const int firesBeforeTarget = g_eventRouteFires;
                const int callsBeforeTarget = g_eventRouteCalls;
                problem = CheckHttp(port, "event targeted character", "POST",
                                    "/game/event/percas/2", "{\"character\":12}", 200,
                                    {"{\"ok\":true,\"event\":\"percas.2\",\"character\":12}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_eventRouteCharacterCalls != 1 ||
                    g_eventRouteCalls != callsBeforeTarget + 1 ||
                    g_eventRouteFires != firesBeforeTarget + 1 ||
                    g_eventRouteLastName != "percas.2" ||
                    g_eventRouteLastEventId != 1000002 ||
                    g_eventRouteLastCharacterId != 12 ||
                    g_eventRouteLastController != 0)
                    return Fail("targeted event fire did not reach the character stand-in once "
                                "with target 12: char calls %d calls %d fires %d name %s id %d "
                                "character %d controller %d",
                                g_eventRouteCharacterCalls, g_eventRouteCalls,
                                g_eventRouteFires, g_eventRouteLastName.c_str(),
                                g_eventRouteLastEventId, g_eventRouteLastCharacterId,
                                g_eventRouteLastController);
                if (pump.threadId.load() == 0 || g_eventRouteLastThreadId != pump.threadId.load())
                    return Fail("targeted event fire ran on thread %lu, not the pump thread %lu",
                                static_cast<unsigned long>(g_eventRouteLastThreadId),
                                static_cast<unsigned long>(pump.threadId.load()));

                struct ControllerCase
                {
                    const char* name;
                    const char* body;
                    int controller;
                };
                const ControllerCase targetedControllerCases[] = {
                    {"event targeted controller auto", "{\"character\":12,\"controller\":\"auto\"}",
                     0},
                    {"event targeted controller player",
                     "{\"character\":12,\"controller\":\"player\"}", 1},
                    {"event targeted controller ai", "{\"character\":12,\"controller\":\"ai\"}", 2},
                    {"event targeted controller null",
                     "{\"character\":12,\"controller\":null}", 0},
                };
                int expectedCharacterCalls = g_eventRouteCharacterCalls;
                for (const ControllerCase& item : targetedControllerCases)
                {
                    problem = CheckHttp(port, item.name, "POST", "/game/event/percas/2",
                                        item.body, 200,
                                        {"{\"ok\":true,\"event\":\"percas.2\",\"character\":12}"});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                    ++expectedCharacterCalls;
                    if (g_eventRouteCharacterCalls != expectedCharacterCalls ||
                        g_eventRouteLastController != item.controller ||
                        g_eventRouteLastCharacterId != 12)
                        return Fail("%s reached the stand-in with controller %d (expected %d) "
                                    "and target %d",
                                    item.name, g_eventRouteLastController, item.controller,
                                    g_eventRouteLastCharacterId);
                }

                problem = CheckHttp(port, "event empty object keeps player", "POST",
                                    "/game/event/percas/2", "{}", 200,
                                    {"{\"ok\":true,\"event\":\"percas.2\",\"character\":4242}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_eventRouteLastController != 0)
                    return Fail("an empty event body did not default to controller auto");
                problem = CheckHttp(port, "event null character keeps player", "POST",
                                    "/game/event/percas/2", "{\"character\":null}", 200,
                                    {"{\"ok\":true,\"event\":\"percas.2\",\"character\":4242}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_eventRouteCharacterCalls != expectedCharacterCalls)
                    return Fail("an absent character target reached the targeted stand-in");

                const ControllerCase untargetedControllerCases[] = {
                    {"event untargeted controller auto", "{\"controller\":\"auto\"}", 0},
                    {"event untargeted controller player", "{\"controller\":\"player\"}", 1},
                    {"event untargeted controller ai", "{\"controller\":\"ai\"}", 2},
                    {"event untargeted controller null", "{\"controller\":null}", 0},
                };
                for (const ControllerCase& item : untargetedControllerCases)
                {
                    problem = CheckHttp(port, item.name, "POST", "/game/event/percas/2",
                                        item.body, 200,
                                        {"{\"ok\":true,\"event\":\"percas.2\",\"character\":4242}"});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                    if (g_eventRouteLastController != item.controller ||
                        g_eventRouteLastCharacterId != 4242 ||
                        g_eventRouteCharacterCalls != expectedCharacterCalls)
                        return Fail("%s reached the stand-in with controller %d (expected %d) and "
                                    "character %d, char calls %d (expected %d)",
                                    item.name, g_eventRouteLastController, item.controller,
                                    g_eventRouteLastCharacterId, g_eventRouteCharacterCalls,
                                    expectedCharacterCalls);
                }

                const int callsBeforeBadController = g_eventRouteCalls;
                const char* badControllerBodies[] = {
                    "{\"controller\":\"AUTO\"}", "{\"controller\":\"Player\"}",
                    "{\"controller\":\"AI\"}", "{\"controller\":\"\"}",
                    "{\"controller\":\"auto \"}", "{\"controller\":\"human\"}",
                    "{\"controller\":\"0\"}", "{\"controller\":0}", "{\"controller\":true}",
                    "{\"controller\":[]}", "{\"controller\":{}}",
                    "{\"character\":12,\"controller\":\"nope\"}",
                };
                for (const char* body : badControllerBodies)
                {
                    problem = CheckHttp(port, "event bad controller body", "POST",
                                        "/game/event/percas/2", body, 400,
                                        {"{\"status\":400",
                                         "\"error\":\"controller must be auto, player or ai\"}"});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                }
                if (g_eventRouteCalls != callsBeforeBadController)
                    return Fail("a refused controller body reached the game-thread fire");

                const int charCallsBeforeBad = g_eventRouteCharacterCalls;
                const char* badCharacterBodies[] = {
                    "{\"character\":0}", "{\"character\":-3}", "{\"character\":\"12\"}",
                    "{\"character\":12.0}", "{\"character\":true}", "{\"character\":[]}",
                    "{\"character\":{}}", "{\"character\":2147483648}",
                };
                for (const char* body : badCharacterBodies)
                {
                    problem = CheckHttp(port, "event bad character body", "POST",
                                        "/game/event/percas/2", body, 400,
                                        {"{\"status\":400",
                                         "\"error\":\"character must be a positive integer id\"}"});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                }
                problem = CheckHttp(port, "event invalid json body", "POST",
                                    "/game/event/percas/2", "{\"character\":}", 400,
                                    {"{\"status\":400", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "event array body", "POST", "/game/event/percas/2",
                                    "[]", 400, {"{\"status\":400", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_eventRouteCharacterCalls != charCallsBeforeBad)
                    return Fail("a refused character body reached the targeted stand-in");

                const int firesBeforeUnknown = g_eventRouteFires;
                const int missCharLinesBefore =
                    CountLogLinesContaining("no live character with id 78");
                problem = CheckHttp(port, "event unknown character", "POST",
                                    "/game/event/percas/2", "{\"character\":78}", 404,
                                    {"{\"status\":404",
                                     "\"error\":\"no live character with id 78\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (CountLogLinesContaining("no live character with id 78") !=
                        missCharLinesBefore + 1)
                    return Fail("unknown target character did not write exactly one log line");
                if (g_eventRouteFires != firesBeforeUnknown)
                    return Fail("an unknown target character reached the fire");

                g_eventRouteStatusOverride = 6;
                problem = CheckHttp(port, "event target engine unavailable", "POST",
                                    "/game/event/percas/2", "{\"character\":12}", 503,
                                    {"{\"status\":503", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "event target player record unavailable", "POST",
                                    "/game/event/percas/2",
                                    "{\"character\":12,\"controller\":\"player\"}", 503,
                                    {"{\"status\":503", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_eventRouteStatusOverride = 8;
                problem = CheckHttp(port, "event target fire faulted", "POST",
                                    "/game/event/percas/2", "{\"character\":12}", 503,
                                    {"{\"status\":503", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_eventRouteStatusOverride = 7;
                problem = CheckHttp(port, "event target not fireable", "POST",
                                    "/game/event/percas/2", "{\"character\":12}", 409,
                                    {"{\"status\":409", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_eventRouteStatusOverride = 10;
                problem = CheckHttp(port, "event target invalid status", "POST",
                                    "/game/event/percas/2", "{\"character\":12}", 400,
                                    {"{\"status\":400",
                                     "\"error\":\"character must be a positive integer id\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_eventRouteStatusOverride = -1;

                SetTestHostGameStatus(2, 0, 0, 0, 1, 0, 0, 0, 0, "");
                problem = CheckHttp(port, "event target mainMenu", "POST",
                                    "/game/event/percas/2", "{\"character\":12}", 409,
                                    {"{\"status\":409,\"error\":\"the game is not in a loaded "
                                     "session (phase: mainMenu)\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_eventRouteFires != firesBeforeUnknown)
                    return Fail("a refused phase reached the targeted fire");
                g_testHostEventCharacterIds.clear();
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
            }
            {
                // POST /game/time: validation happens on the HTTP thread before any game work;
                // the write runs on the pump thread and only supplied fields change the state.
                SetTestHostGameStatus(3, 1, 0, 1, 2, 1, 10660915, 1, 4242, "Ada");
                g_testHostPauseOn = 0;

                const int notInGamePhases[] = {1, 2, 0};
                const char* notInGameNames[] = {"launcher", "mainMenu", "unknown"};
                for (int index = 0; index < 3; ++index)
                {
                    SetTestHostGameStatus(notInGamePhases[index], 0, 0, 0, 1, 0, 0, 0, 0, "");
                    const std::string expectedConflict =
                        "{\"status\":409,\"error\":\"the game is not in a loaded session (phase: " +
                        std::string(notInGameNames[index]) + ")\"}";
                    problem = CheckHttp(port, "time not in game", "POST", "/game/time",
                                        "{\"pause\":true}", 409, {expectedConflict.c_str()});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                }
                SetTestHostGameStatus(3, 1, 0, 1, 2, 1, 10660915, 1, 4242, "Ada");
                const int timeCallsBefore = g_gameTimeRouteCalls;

                problem = CheckHttp(port, "time empty body", "POST", "/game/time", "", 400,
                                    {"\"status\":400", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "time no fields", "POST", "/game/time", "{}", 400,
                                    {"\"status\":400", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "time invalid json", "POST", "/game/time",
                                    "{\"pause\":}", 400, {"\"status\":400"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "time non-object json", "POST", "/game/time", "[]",
                                    400, {"\"status\":400"});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                const char* badPauseBodies[] = {"{\"pause\":\"yes\"}", "{\"pause\":1}",
                                                "{\"pause\":null}"};
                for (const char* body : badPauseBodies)
                {
                    problem = CheckHttp(port, "time bad pause", "POST", "/game/time", body, 400,
                                        {"\"status\":400", "\"error\""});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                }
                const char* badSpeedBodies[] = {"{\"speed\":0}", "{\"speed\":6}",
                                                "{\"speed\":2.5}", "{\"speed\":\"3\"}",
                                                "{\"speed\":3.0}", "{\"speed\":true}"};
                for (const char* body : badSpeedBodies)
                {
                    problem = CheckHttp(port, "time bad speed", "POST", "/game/time", body, 400,
                                        {"\"status\":400", "\"error\""});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                }
                const char* badDateBodies[] = {"{\"pauseOn\":\"20241301\"}",
                                               "{\"pauseOn\":\"20240230\"}",
                                               "{\"pauseOn\":\"20240229\"}",
                                               "{\"pauseOn\":\"1066091\"}",
                                               "{\"pauseOn\":\"1066-09-15\"}",
                                               "{\"pauseOn\":\"00000101\"}",
                                               "{\"pauseOn\":10660915}",
                                               "{\"pauseOn\":true}"};
                for (const char* body : badDateBodies)
                {
                    problem = CheckHttp(port, "time bad date", "POST", "/game/time", body, 400,
                                        {"\"status\":400", "\"error\""});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                }
                if (g_gameTimeRouteCalls != timeCallsBefore)
                    return Fail("a refused /game/time request reached the game thread (%d calls)",
                                g_gameTimeRouteCalls - timeCallsBefore);
                if (g_testHostGameStatus.paused != 0 || g_testHostGameStatus.speed != 2 ||
                    g_testHostPauseOn != 0)
                    return Fail("a refused /game/time request changed stand-in state: paused %d "
                                "speed %d pauseOn %d",
                                g_testHostGameStatus.paused, g_testHostGameStatus.speed,
                                g_testHostPauseOn);

                problem = CheckHttp(port, "time pause true", "POST", "/game/time",
                                    "{\"pause\":true}", 200,
                                    {"{\"ok\":true,\"paused\":true,\"speed\":2,\"pauseOn\":null}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostGameStatus.paused != 1 || g_testHostGameStatus.speed != 2 ||
                    g_gameTimeRouteCalls != timeCallsBefore + 1)
                    return Fail("pause true did not apply through the stand-in: paused %d speed %d "
                                "calls %d",
                                g_testHostGameStatus.paused, g_testHostGameStatus.speed,
                                g_gameTimeRouteCalls - timeCallsBefore);
                if (pump.threadId.load() == 0 ||
                    g_gameTimeRouteLastThreadId != pump.threadId.load())
                    return Fail("game time write ran on thread %lu, not the pump thread %lu",
                                static_cast<unsigned long>(g_gameTimeRouteLastThreadId),
                                static_cast<unsigned long>(pump.threadId.load()));

                problem = CheckHttp(port, "time pause false", "POST", "/game/time",
                                    "{\"pause\":false}", 200,
                                    {"{\"ok\":true,\"paused\":false,\"speed\":2,\"pauseOn\":null}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                // Waiting events stop engine time without the pause byte: status and /game/time
                // both report paused:true + pausedByEvent:true, and clearing pause keeps the
                // event stop (the manual byte is 0 so time runs once the events close).
                SetTestHostGameStatus(3, 1, 0, 1, 2, 1, 10660915, 1, 4242, "Ada", 1);
                problem = CheckHttp(port, "status event wait pause byte 0", "GET", "/game/status",
                                    "", 200,
                                    {"{\"phase\":\"inGame\",\"paused\":true,\"pausedByEvent\":true,"
                                     "\"speed\":2,\"date\":\"10660915\",\"player\":{\"id\":4242,"
                                     "\"name\":\"Ada\"}}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "time pause false with event wait", "POST", "/game/time",
                                    "{\"pause\":false}", 200,
                                    {"{\"ok\":true,\"paused\":true,\"pausedByEvent\":true,"
                                     "\"speed\":2,\"pauseOn\":null}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostGameStatus.paused != 0)
                    return Fail("clearing pause with waiting events did not leave the pause byte 0");
                SetTestHostGameStatus(3, 1, 0, 1, 2, 1, 10660915, 1, 4242, "Ada", 0);
                problem = CheckHttp(port, "status after events dismissed", "GET", "/game/status", "",
                                    200,
                                    {"{\"phase\":\"inGame\",\"paused\":false,\"pausedByEvent\":false,"
                                     "\"speed\":2,\"date\":\"10660915\",\"player\":{\"id\":4242,"
                                     "\"name\":\"Ada\"}}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "time pause false after events", "POST", "/game/time",
                                    "{\"pause\":false}", 200,
                                    {"{\"ok\":true,\"paused\":false,\"pausedByEvent\":false,"
                                     "\"speed\":2,\"pauseOn\":null}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                SetTestHostGameStatus(3, 1, 1, 1, 2, 1, 10660915, 1, 4242, "Ada", 0);
                problem = CheckHttp(port, "time manual pause with event state known",
                                    "POST", "/game/time", "{\"pause\":true}", 200,
                                    {"{\"ok\":true,\"paused\":true,\"pausedByEvent\":false,"
                                     "\"speed\":2,\"pauseOn\":null}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                SetTestHostGameStatus(3, 1, 0, 1, 2, 1, 10660915, 1, 4242, "Ada");
                problem = CheckHttp(port, "time pause false reset", "POST", "/game/time",
                                    "{\"pause\":false}", 200,
                                    {"{\"ok\":true,\"paused\":false,\"speed\":2,\"pauseOn\":null}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "time speed only", "POST", "/game/time",
                                    "{\"speed\":5}", 200,
                                    {"{\"ok\":true,\"paused\":false,\"speed\":5,\"pauseOn\":null}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "time pauseOn only", "POST", "/game/time",
                                    "{\"pauseOn\":\"10661001\"}", 200,
                                    {"{\"ok\":true,\"paused\":false,\"speed\":5,"
                                     "\"pauseOn\":\"10661001\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "time omitted pauseOn keeps armed", "POST", "/game/time",
                                    "{\"speed\":3}", 200,
                                    {"{\"ok\":true,\"paused\":false,\"speed\":3,"
                                     "\"pauseOn\":\"10661001\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "time all fields", "POST", "/game/time",
                                    "{\"pause\":true,\"speed\":1,\"pauseOn\":\"10661231\"}", 200,
                                    {"{\"ok\":true,\"paused\":true,\"speed\":1,"
                                     "\"pauseOn\":\"10661231\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostGameStatus.paused != 1 || g_testHostGameStatus.speed != 1 ||
                    g_testHostPauseOn != 10661231)
                    return Fail("all-fields write did not apply: paused %d speed %d pauseOn %d",
                                g_testHostGameStatus.paused, g_testHostGameStatus.speed,
                                g_testHostPauseOn);
                problem = CheckHttp(port, "time status reflects", "GET", "/game/status", "", 200,
                                    {"{\"phase\":\"inGame\",\"paused\":true,\"speed\":1,"
                                     "\"date\":\"10660915\",\"player\":{\"id\":4242,\"name\":"
                                     "\"Ada\"}}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                problem = CheckHttp(port, "time clear pauseOn empty", "POST", "/game/time",
                                    "{\"pauseOn\":\"\"}", 200,
                                    {"{\"ok\":true,\"paused\":true,\"speed\":1,\"pauseOn\":null}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostPauseOn != 0)
                    return Fail("an empty pauseOn did not clear the armed date (%d)",
                                g_testHostPauseOn);
                problem = CheckHttp(port, "time rearm pauseOn", "POST", "/game/time",
                                    "{\"pauseOn\":\"10661231\"}", 200,
                                    {"\"pauseOn\":\"10661231\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "time clear pauseOn null", "POST", "/game/time",
                                    "{\"pauseOn\":null}", 200, {"\"pauseOn\":null"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostPauseOn != 0)
                    return Fail("a null pauseOn did not clear the armed date (%d)",
                                g_testHostPauseOn);
                // A game-thread stall right after a time write answers 200: status times out and
                // answers from the published snapshot, which the time job updated with its
                // post-write read, so the first read already reports the new paused/speed.
                problem = CheckHttp(port, "time status warm before change", "GET", "/game/status",
                                    "", 200,
                                    {"{\"phase\":\"inGame\",\"paused\":true,\"speed\":1,"
                                     "\"date\":\"10660915\",\"player\":{\"id\":4242,\"name\":"
                                     "\"Ada\"}}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "time immediate status after 200", "POST", "/game/time",
                                    "{\"pause\":false,\"speed\":4}", 200,
                                    {"{\"ok\":true,\"paused\":false,\"speed\":4,"
                                     "\"pauseOn\":null}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (!pump.Pause()) return Fail("the pump did not pause");
                problem = CheckHttp(port, "time status stall after time", "GET", "/game/status",
                                    "", 200,
                                    {"{\"phase\":\"inGame\",\"paused\":false,\"speed\":4,"
                                     "\"date\":\"10660915\",\"player\":{\"id\":4242,\"name\":"
                                     "\"Ada\"}}"});
                if (!pump.Resume()) return Fail("the pump did not resume");
                if (!problem.empty()) return Fail("%s", problem.c_str());
                // Restore and re-warm the /game/status snapshot for the paused-pump check below.
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
                g_testHostPauseOn = 0;
                problem = CheckHttp(port, "time status restored", "GET", "/game/status", "", 200,
                                    {"{\"phase\":\"inGame\",\"paused\":true,\"speed\":3,"
                                     "\"date\":\"10660915\",\"player\":{\"id\":4242,\"name\":"
                                     "\"Ada\"}}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
            }
            {
                // GET /game/events/active and POST /game/events/choice: the list and selection run
                // on the pump thread; validation refuses on the HTTP thread first, stale ids 404
                // with one log line, phases 409, engine faults 503, and a consumed event is gone.
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
                ClearTestHostActiveEvents();

                problem = CheckHttp(port, "active events empty", "GET", "/game/events/active", "",
                                    200, {"{\"ok\":true,\"events\":[]}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (pump.threadId.load() == 0 ||
                    g_testHostReadActiveLastThreadId != pump.threadId.load())
                    return Fail("GET /game/events/active did not run on the pump thread");

                TestHostActiveEvent first;
                first.id = "ev-a1";
                first.hasEventName = true;
                first.eventName = "percas.2";
                first.eventId = 1000002;
                first.kind = 0;
                first.windowVariant = 0;
                first.hasCharacter = true;
                first.characterId = 42;
                first.characterName = "Ada";
                first.hasProvince = true;
                first.provinceId = 7;
                first.title = "A Title";
                first.description = "Hello world";
                first.options.push_back({0, "Option one", true, "One line"});
                first.options.push_back({3, "Option two", true, ""});
                AddTestHostActiveEvent(first);
                TestHostActiveEvent second;
                second.id = "ev-b2";
                second.kind = 7;
                second.title = "Second";
                second.options.push_back({2, "Only"});
                AddTestHostActiveEvent(second);

                {
                    HttpTestResponse listResponse;
                    if (!HttpCallTo("127.0.0.1", port, "GET", "/game/events/active", "",
                                    listResponse))
                        return Fail("active events list failed (%s)", listResponse.error.c_str());
                    Say("[test-host] http active events: %d %s\n", listResponse.status,
                        listResponse.body.c_str());
                    if (listResponse.status != 200)
                        return Fail("active events list answered %d: %s", listResponse.status,
                                    listResponse.body.c_str());
                    const char* wanted[] = {
                        "\"ok\":true",
                        "\"id\":\"ev-a1\"",
                        "\"event\":\"percas.2\",\"eventId\":1000002,\"kind\":\"character\"",
                        "\"title\":\"A Title\",\"description\":\"Hello world\"",
                        "\"character\":{\"id\":42,\"name\":\"Ada\"}",
                        "\"province\":7",
                        "\"windowVariant\":0",
                        "\"options\":[{\"index\":0,\"text\":\"Option one\"},"
                        "{\"index\":1,\"text\":\"Option two\"}]",
                        "\"id\":\"ev-b2\",\"kind\":\"society_quest\",\"title\":\"Second\","
                        "\"description\":\"\"",
                        "\"options\":[{\"index\":0,\"text\":\"Only\"}]",
                    };
                    for (const char* fragment : wanted)
                    {
                        if (listResponse.body.find(fragment) == std::string::npos)
                            return Fail("active events body is missing [%s]: %s", fragment,
                                        listResponse.body.c_str());
                    }
                    if (listResponse.body.find("\"tooltip\"") != std::string::npos)
                        return Fail("active events body included a tooltip: %s",
                                    listResponse.body.c_str());
                    if (g_testHostReadActiveWithTooltipsCalls != 0)
                        return Fail("the lean GET called the tooltips word");
                }
                {
                    const int tooltipsBefore = g_testHostReadActiveWithTooltipsCalls;
                    HttpTestResponse tooltips;
                    if (!HttpCallTo("127.0.0.1", port, "GET",
                                    "/game/events/active?tooltips=1", "", tooltips))
                        return Fail("active events tooltips failed (%s)",
                                    tooltips.error.c_str());
                    if (tooltips.status != 200)
                        return Fail("active events tooltips answered %d: %s", tooltips.status,
                                    tooltips.body.c_str());
                    const char* wantedTooltips[] = {
                        "\"options\":[{\"index\":0,\"text\":\"Option one\","
                        "\"tooltip\":\"One line\"},{\"index\":1,\"text\":\"Option two\","
                        "\"tooltip\":\"\"}]",
                        "\"options\":[{\"index\":0,\"text\":\"Only\"}]",
                    };
                    for (const char* fragment : wantedTooltips)
                    {
                        if (tooltips.body.find(fragment) == std::string::npos)
                            return Fail("active events tooltips body is missing [%s]: %s",
                                        fragment, tooltips.body.c_str());
                    }
                    if (tooltips.body.find("\"text\":\"Only\",\"tooltip\"") !=
                        std::string::npos)
                        return Fail("an option without a tooltip line still carried the field: %s",
                                    tooltips.body.c_str());
                    if (g_testHostReadActiveWithTooltipsCalls != tooltipsBefore + 1)
                        return Fail("GET ?tooltips=1 did not call the tooltips word");
                    if (pump.threadId.load() == 0 ||
                        g_testHostReadActiveLastThreadId != pump.threadId.load())
                        return Fail("GET ?tooltips=1 did not run on the pump thread");
                }
                {
                    const int callsBefore = g_testHostReadActiveCalls;
                    const int tooltipsBefore = g_testHostReadActiveWithTooltipsCalls;
                    HttpTestResponse lean;
                    if (!HttpCallTo("127.0.0.1", port, "GET", "/game/events/active?tooltips=0",
                                    "", lean))
                        return Fail("active events tooltips=0 failed (%s)", lean.error.c_str());
                    if (lean.status != 200 ||
                        lean.body.find("\"options\":[{\"index\":0,\"text\":\"Option one\"},") ==
                            std::string::npos ||
                        lean.body.find("\"tooltip\"") != std::string::npos ||
                        g_testHostReadActiveCalls != callsBefore + 1 ||
                        g_testHostReadActiveWithTooltipsCalls != tooltipsBefore)
                        return Fail("tooltips=0 did not keep the lean word: %s", lean.body.c_str());
                    problem = CheckHttp(port, "active events bad tooltips", "GET",
                                        "/game/events/active?tooltips=maybe", "", 400,
                                        {"{\"status\":400", "\"error\""});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                    if (g_testHostReadActiveCalls != callsBefore + 1 ||
                        g_testHostReadActiveWithTooltipsCalls != tooltipsBefore)
                        return Fail("a refused ?tooltips value reached the game thread");
                }
                {
                    g_testHostReadActiveTooltipsAvailable = false;
                    HttpTestResponse closed;
                    if (!HttpCallTo("127.0.0.1", port, "GET",
                                    "/game/events/active?tooltips=1", "", closed))
                        return Fail("active events fail-closed tooltips failed (%s)",
                                    closed.error.c_str());
                    g_testHostReadActiveTooltipsAvailable = true;
                    if (closed.status != 200 ||
                        closed.body.find("\"id\":\"ev-a1\"") == std::string::npos ||
                        closed.body.find("\"tooltip\"") != std::string::npos)
                        return Fail("an unresolved tooltip builder did not omit the field: %s",
                                    closed.body.c_str());
                }
                {
                    // Rendered option tooltips re-roll between reads: a retry that needs a few
                    // more bytes than the probe reported must still succeed.
                    g_testHostReadActivePadBytes = 65536;
                    g_testHostReadActivePadGrowth = 37;
                    g_testHostReadActiveEncodeCalls = 0;
                    const int tooltipsBefore = g_testHostReadActiveWithTooltipsCalls;
                    HttpTestResponse grown;
                    if (!HttpCallTo("127.0.0.1", port, "GET",
                                    "/game/events/active?tooltips=1", "", grown))
                        return Fail("active events grow retry failed (%s)", grown.error.c_str());
                    const int growCalls = g_testHostReadActiveWithTooltipsCalls - tooltipsBefore;
                    g_testHostReadActivePadBytes = 0;
                    g_testHostReadActivePadGrowth = 0;
                    if (grown.status != 200 ||
                        grown.body.find("\"id\":\"ev-a1\"") == std::string::npos ||
                        grown.body.find("\"tooltip\":\"One line\"") == std::string::npos ||
                        growCalls != 2)
                        return Fail("active events grow retry answered %d after %d calls: %s",
                                    grown.status, growCalls, grown.body.c_str());

                    const int capCalls = g_testHostReadActiveCalls;
                    g_testHostReadActivePadBytes = 4 * 1024 * 1024 + 1;
                    g_testHostReadActivePadGrowth = 0;
                    g_testHostReadActiveEncodeCalls = 0;
                    problem = CheckHttp(port, "active events over cap", "GET",
                                        "/game/events/active", "", 503,
                                        {"{\"status\":503",
                                         "the active event list is too large to read"});
                    g_testHostReadActivePadBytes = 0;
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                    if (g_testHostReadActiveCalls != capCalls + 1)
                        return Fail("an over-cap active events reply was retried (%d calls)",
                                    g_testHostReadActiveCalls - capCalls);
                }
                {
                    const int callsBefore = g_testHostReadActiveCalls;
                    HttpTestResponse repeat;
                    if (!HttpCallTo("127.0.0.1", port, "GET", "/game/events/active", "", repeat))
                        return Fail("second active events list failed (%s)", repeat.error.c_str());
                    if (repeat.status != 200 ||
                        repeat.body.find("\"id\":\"ev-a1\"") == std::string::npos ||
                        repeat.body.find("\"id\":\"ev-b2\"") == std::string::npos ||
                        g_testHostReadActiveCalls != callsBefore + 1)
                        return Fail("a repeated GET did not keep the stable ids: %s",
                                    repeat.body.c_str());
                }

                const int notInGamePhases[] = {1, 2, 0};
                const char* notInGameNames[] = {"launcher", "mainMenu", "unknown"};
                for (int index = 0; index < 3; ++index)
                {
                    SetTestHostGameStatus(notInGamePhases[index], 0, 0, 0, 1, 2, 0, 0, 0, "");
                    const std::string conflict =
                        "{\"status\":409,\"error\":\"the game is not in a loaded session (phase: " +
                        std::string(notInGameNames[index]) + ")\"}";
                    problem = CheckHttp(port, "active events not in game", "GET",
                                        "/game/events/active", "", 409, {conflict.c_str()});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                    problem = CheckHttp(port, "choice not in game", "POST", "/game/events/choice",
                                        "{\"event\":\"ev-a1\",\"option\":0}", 409,
                                        {conflict.c_str()});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                }
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");

                {
                    g_testHostReadActiveStatus = 5;
                    problem = CheckHttp(port, "active events unavailable", "GET",
                                        "/game/events/active", "", 503,
                                        {"{\"status\":503", "\"error\""});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                    g_testHostReadActiveStatus = -1;
                }

                // Every malformed choice body is refused on the HTTP thread and reaches no pump job.
                const int selectCallsBefore = g_testHostSelectActiveCalls;
                const char* emptyChoiceBodies[] = {"", "{}", "{\"event\":\"ev-a1\"}",
                                                   "{\"option\":0}"};
                for (const char* body : emptyChoiceBodies)
                {
                    problem = CheckHttp(port, "choice empty body", "POST", "/game/events/choice",
                                        body, 400, {"{\"status\":400", "\"error\""});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                }
                problem = CheckHttp(port, "choice invalid json", "POST", "/game/events/choice",
                                    "{\"event\":}", 400, {"{\"status\":400"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                const char* badChoiceBodies[] = {
                    "{\"event\":\"\",\"option\":0}",
                    "{\"event\":null,\"option\":0}",
                    "{\"event\":7,\"option\":0}",
                    "{\"event\":true,\"option\":0}",
                    "{\"event\":\"ev-a1\",\"option\":-1}",
                    "{\"event\":\"ev-a1\",\"option\":1.5}",
                    "{\"event\":\"ev-a1\",\"option\":\"0\"}",
                    "{\"event\":\"ev-a1\",\"option\":null}",
                    "{\"event\":\"ev-a1\",\"option\":true}",
                };
                for (const char* body : badChoiceBodies)
                {
                    problem = CheckHttp(port, "choice bad body", "POST", "/game/events/choice",
                                        body, 400, {"{\"status\":400", "\"error\""});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                }
                if (g_testHostSelectActiveCalls != selectCallsBefore)
                    return Fail("a refused /game/events/choice body reached the game thread (%d calls)",
                                g_testHostSelectActiveCalls - selectCallsBefore);

                {
                    const int staleLinesBefore =
                        CountLogLinesContaining("active event choice: unknown or stale event id");
                    problem = CheckHttp(port, "choice unknown id", "POST", "/game/events/choice",
                                        "{\"event\":\"ev-nope\",\"option\":0}", 404,
                                        {"{\"status\":404", "\"error\""});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                    if (CountLogLinesContaining("active event choice: unknown or stale event id") !=
                        staleLinesBefore + 1)
                        return Fail("an unknown choice id did not write exactly one log line");
                }
                {
                    problem = CheckHttp(port, "choice option out of range", "POST",
                                        "/game/events/choice", "{\"event\":\"ev-a1\",\"option\":9}",
                                        400, {"{\"status\":400", "\"error\""});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                    // The event is still present and selectable after an out-of-range option.
                    problem = CheckHttp(port, "choice event still listed after range refusal", "GET",
                                        "/game/events/active", "", 200, {"\"id\":\"ev-a1\""});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                }
                {
                    const int selectBefore = g_testHostSelectActiveCalls;
                    problem = CheckHttp(port, "choice success", "POST", "/game/events/choice",
                                        "{\"event\":\"ev-a1\",\"option\":1}", 200,
                                        {"{\"ok\":true,\"event\":\"ev-a1\"}"});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                    if (g_testHostSelectActiveCalls != selectBefore + 1 ||
                        g_testHostSelectLastToken != "ev-a1" ||
                        g_testHostSelectLastOption != 1 || g_testHostSelectLastRawIndex != 3)
                        return Fail("choice success reached the stand-in as token '%s' option %d raw %d",
                                    g_testHostSelectLastToken.c_str(),
                                    g_testHostSelectLastOption, g_testHostSelectLastRawIndex);
                    if (pump.threadId.load() == 0 ||
                        g_testHostSelectActiveLastThreadId != pump.threadId.load())
                        return Fail("POST /game/events/choice did not run on the pump thread");
                }
                {
                    const int staleLinesBefore =
                        CountLogLinesContaining("active event choice: unknown or stale event id");
                    problem = CheckHttp(port, "choice stale after selection", "POST",
                                        "/game/events/choice", "{\"event\":\"ev-a1\",\"option\":0}",
                                        404, {"{\"status\":404", "\"error\""});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                    if (CountLogLinesContaining("active event choice: unknown or stale event id") !=
                        staleLinesBefore + 1)
                        return Fail("a stale choice id did not write exactly one log line");
                    HttpTestResponse remaining;
                    if (!HttpCallTo("127.0.0.1", port, "GET", "/game/events/active", "", remaining))
                        return Fail("active events after choice failed (%s)", remaining.error.c_str());
                    if (remaining.status != 200 ||
                        remaining.body.find("\"id\":\"ev-a1\"") != std::string::npos ||
                        remaining.body.find("\"id\":\"ev-b2\"") == std::string::npos)
                        return Fail("the answered event was not dropped from the active list: %s",
                                    remaining.body.c_str());
                }
                {
                    g_testHostSelectActiveStatus = 6;
                    problem = CheckHttp(port, "choice engine fault", "POST", "/game/events/choice",
                                        "{\"event\":\"ev-b2\",\"option\":0}", 503,
                                        {"{\"status\":503", "\"error\""});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                    g_testHostSelectActiveStatus = -1;
                }
                {
                    // Live shapes: rendered title/description for character and split narrative
                    // events (CP1252 decoded), a chained next event replacing the answered one,
                    // and active-list/token state matching the displayed windows.
                    ClearTestHostActiveEvents();
                    TestHostActiveEvent harvest;
                    harvest.id = "e1-1";
                    harvest.kind = 0;
                    harvest.hasEventName = true;
                    harvest.eventName = "harvest.1";
                    harvest.eventId = 23400001;
                    harvest.hasCharacter = true;
                    harvest.characterId = 82060;
                    harvest.characterName = "Ranulf";
                    harvest.title = "The Harvest Tax";
                    harvest.description = "The reeve has come for his money.";
                    harvest.options.push_back({0, "Pay"});
                    AddTestHostActiveEvent(harvest);

                    TestHostActiveEvent shrine;
                    shrine.id = "e1-2";
                    shrine.kind = 2;
                    shrine.hasEventName = true;
                    shrine.eventName = "events/tont_kitsune_events.txt";
                    shrine.eventId = 223;
                    shrine.hasCharacter = true;
                    shrine.characterId = 82060;
                    shrine.characterName = "Ranulf";
                    shrine.title = "Unusual Shrine";
                    shrine.description =
                        "Today, when inspecting my demesne I found a small shrine; "
                        "Caf\xC3\xA9's offering still lay there.";
                    shrine.options.push_back({0, "Come closer and take a look"});
                    shrine.options.push_back({1, "Destroy it!"});
                    shrine.options.push_back({2, "Leave this place"});
                    AddTestHostActiveEvent(shrine);

                    TestHostActiveEvent chained;
                    chained.id = "e1-3";
                    chained.kind = 2;
                    chained.hasEventName = true;
                    chained.eventName = "events/tont_kitsune_events.txt";
                    chained.eventId = 224;
                    chained.hasCharacter = true;
                    chained.characterId = 82060;
                    chained.characterName = "Ranulf";
                    chained.title = "Unusual Shrine";
                    chained.description = "The shrine light fades as you step away.";
                    chained.options.push_back({0, "Leave this damned place"});
                    chained.options.push_back({1, "Destroy it!"});
                    g_testHostActiveChainedEvents.push_back(chained);

                    HttpTestResponse shapes;
                    if (!HttpCallTo("127.0.0.1", port, "GET", "/game/events/active", "", shapes))
                        return Fail("active events live shapes failed (%s)", shapes.error.c_str());
                    const char* wantedShapes[] = {
                        "\"id\":\"e1-1\"",
                        "\"title\":\"The Harvest Tax\",\"description\":\"The reeve has come for his money.\"",
                        "\"options\":[{\"index\":0,\"text\":\"Pay\"}]",
                        "\"id\":\"e1-2\"",
                        "\"title\":\"Unusual Shrine\",\"description\":\"Today, when inspecting my demesne I found a small shrine; Caf\\u00E9\\u0027s offering still lay there.\"",
                        "{\"index\":2,\"text\":\"Leave this place\"}",
                    };
                    for (const char* fragment : wantedShapes)
                    {
                        if (shapes.body.find(fragment) == std::string::npos)
                            return Fail("active events live shape missing [%s]: %s", fragment,
                                        shapes.body.c_str());
                    }

                    problem = CheckHttp(port, "choice live out of range keeps event", "POST",
                                        "/game/events/choice",
                                        "{\"event\":\"e1-1\",\"option\":9}", 400,
                                        {"{\"status\":400", "\"error\""});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                    problem = CheckHttp(port, "choice live range event kept", "GET",
                                        "/game/events/active", "", 200,
                                        {"\"id\":\"e1-1\"", "\"id\":\"e1-2\""});
                    if (!problem.empty()) return Fail("%s", problem.c_str());

                    problem = CheckHttp(port, "choice live harvest pay", "POST",
                                        "/game/events/choice",
                                        "{\"event\":\"e1-1\",\"option\":0}", 200,
                                        {"{\"ok\":true,\"event\":\"e1-1\"}"});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                    if (g_testHostSelectLastToken != "e1-1" ||
                        g_testHostSelectLastOption != 0 ||
                        g_testHostSelectLastRawIndex != 0)
                        return Fail("live choice args were token '%s' option %d raw %d",
                                    g_testHostSelectLastToken.c_str(),
                                    g_testHostSelectLastOption,
                                    g_testHostSelectLastRawIndex);
                    problem = CheckHttp(port, "choice live stale retry", "POST",
                                        "/game/events/choice",
                                        "{\"event\":\"e1-1\",\"option\":0}", 404,
                                        {"{\"status\":404", "\"error\""});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                    HttpTestResponse afterChain;
                    if (!HttpCallTo("127.0.0.1", port, "GET", "/game/events/active", "",
                                    afterChain))
                        return Fail("active events after chained choice failed (%s)",
                                    afterChain.error.c_str());
                    if (afterChain.status != 200 ||
                        afterChain.body.find("\"id\":\"e1-1\"") != std::string::npos ||
                        afterChain.body.find("\"id\":\"e1-2\"") == std::string::npos ||
                        afterChain.body.find("\"id\":\"e1-3\"") == std::string::npos ||
                        afterChain.body.find(
                            "\"title\":\"Unusual Shrine\",\"description\":\"The shrine "
                            "light fades as you step away.\"") == std::string::npos ||
                        afterChain.body.find(
                            "{\"index\":0,\"text\":\"Leave this damned place\"}") ==
                            std::string::npos)
                        return Fail("chained event did not replace the answered window cleanly: %s",
                                    afterChain.body.c_str());
                }
                {
                    // Default-button windows (no scripted options): the native reader lists the
                    // drawn default choice as option 0 (raw index -1) with its rendered label; the
                    // two message events show "Ok" and the succession dialog shows "So be it".
                    ClearTestHostActiveEvents();
                    TestHostActiveEvent letter;
                    letter.id = "e1-16";
                    letter.kind = 3;
                    letter.hasEventName = true;
                    letter.eventName = "events/on_action_events.txt";
                    letter.eventId = 11;
                    letter.hasCharacter = true;
                    letter.characterId = 82061;
                    letter.characterName = "Richard";
                    letter.title = "UI Missing Text";
                    letter.description =
                        "Dear son,\nPeace be with you. I have been appointed as your Regent.";
                    letter.options.push_back({-1, "Ok"});
                    AddTestHostActiveEvent(letter);

                    TestHostActiveEvent heir;
                    heir.id = "e1-17";
                    heir.kind = 0;
                    heir.hasEventName = true;
                    heir.eventName = "events/on_action_events.txt";
                    heir.eventId = 19;
                    heir.hasCharacter = true;
                    heir.characterId = 82061;
                    heir.characterName = "Richard";
                    heir.title = "UI Missing Text";
                    heir.description =
                        " You have a new Heir. If your character dies now you will play as ";
                    heir.options.push_back({-1, "Ok"});
                    AddTestHostActiveEvent(heir);

                    TestHostActiveEvent succession;
                    succession.id = "e1-18";
                    succession.windowVariant = -1;
                    succession.title = "Succession";
                    succession.description = "Comte Ranulf has given up the ghost.";
                    succession.options.push_back({-1, "So be it"});
                    AddTestHostActiveEvent(succession);

                    HttpTestResponse defaults;
                    if (!HttpCallTo("127.0.0.1", port, "GET", "/game/events/active", "", defaults))
                        return Fail("active default-button list failed (%s)",
                                    defaults.error.c_str());
                    if (defaults.status != 200)
                        return Fail("active default-button list answered %d: %s",
                                    defaults.status, defaults.body.c_str());
                    const char* wantedDefaults[] = {
                        "\"id\":\"e1-16\"",
                        "\"description\":\"Dear son,\\nPeace be with you. I have been appointed "
                        "as your Regent.\"",
                        "\"options\":[{\"index\":0,\"text\":\"Ok\"}]",
                        "\"id\":\"e1-17\"",
                        "\"description\":\" You have a new Heir. If your character dies now you "
                        "will play as \"",
                        "\"id\":\"e1-18\",\"title\":\"Succession\",\"description\":\"Comte Ranulf "
                        "has given up the ghost.\",\"options\":[{\"index\":0,\"text\":\"So be "
                        "it\"}]",
                    };
                    for (const char* fragment : wantedDefaults)
                    {
                        if (defaults.body.find(fragment) == std::string::npos)
                            return Fail("active default-button list is missing [%s]: %s", fragment,
                                        defaults.body.c_str());
                    }
                    if (defaults.body.find("\"options\":[]") != std::string::npos)
                        return Fail("a displayed default-button window was listed with empty "
                                    "options: %s", defaults.body.c_str());

                    problem = CheckHttp(port, "default choice out of range keeps event", "POST",
                                        "/game/events/choice", "{\"event\":\"e1-17\",\"option\":1}",
                                        400, {"{\"status\":400", "\"error\""});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                    problem = CheckHttp(port, "default choice event still listed", "GET",
                                        "/game/events/active", "", 200,
                                        {"\"id\":\"e1-17\"", "\"options\":[{\"index\":0,"
                                                             "\"text\":\"Ok\"}]"});
                    if (!problem.empty()) return Fail("%s", problem.c_str());

                    const char* defaultIds[] = {"e1-17", "e1-16", "e1-18"};
                    for (const char* id : defaultIds)
                    {
                        const std::string body =
                            std::string("{\"event\":\"") + id + "\",\"option\":0}";
                        const std::string reply =
                            std::string("{\"ok\":true,\"event\":\"") + id + "\"}";
                        problem = CheckHttp(port, "default choice success", "POST",
                                            "/game/events/choice", body.c_str(), 200,
                                            {reply.c_str()});
                        if (!problem.empty()) return Fail("%s", problem.c_str());
                        if (g_testHostSelectLastToken != id ||
                            g_testHostSelectLastOption != 0 ||
                            g_testHostSelectLastRawIndex != -1)
                            return Fail("default choice args for %s were token '%s' option %d raw %d",
                                        id, g_testHostSelectLastToken.c_str(),
                                        g_testHostSelectLastOption, g_testHostSelectLastRawIndex);
                        const std::string staleBody = body;
                        problem = CheckHttp(port, "default choice stale retry", "POST",
                                            "/game/events/choice", staleBody.c_str(), 404,
                                            {"{\"status\":404", "\"error\""});
                        if (!problem.empty()) return Fail("%s", problem.c_str());
                    }
                    problem = CheckHttp(port, "default choices cleared", "GET",
                                        "/game/events/active", "", 200,
                                        {"{\"ok\":true,\"events\":[]}"});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                }
                ClearTestHostActiveEvents();
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
            }
            {
                // GET /game/decisions and POST /game/decisions/{name}: the list and the take run
                // on the pump thread; validation refuses on the HTTP thread first, phases are 409,
                // unknown decisions 404 with one log line, engine faults 503.
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
                ClearTestHostDecisions();

                problem = CheckHttp(port, "decisions empty", "GET", "/game/decisions", "", 200,
                                    {"{\"ok\":true", "\"decisions\":[]", "\"id\":4242"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (pump.threadId.load() == 0 ||
                    g_testHostReadDecisionsLastThreadId != pump.threadId.load())
                    return Fail("GET /game/decisions did not run on the pump thread");
                const int decisionsCallsBeforeQuery = g_testHostReadDecisionsCalls;
                problem = CheckHttp(port, "decisions bad character", "GET",
                                    "/game/decisions?character=abc", "", 400,
                                    {"{\"status\":400", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "decisions zero character", "GET",
                                    "/game/decisions?character=0", "", 400,
                                    {"{\"status\":400"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostReadDecisionsCalls != decisionsCallsBeforeQuery)
                    return Fail("a refused /game/decisions query reached the game thread");

                TestHostDecision study;
                study.name = "use_study";
                study.kind = "personal";
                study.potential = 1;
                study.allow = 1;
                g_testHostDecisions.push_back(study);
                TestHostDecision mead;
                mead.name = "convert_mead_cellar_to_wine_cellar";
                mead.kind = "personal";
                mead.potential = 1;
                mead.allow = 0;
                g_testHostDecisions.push_back(mead);
                TestHostDecision cure;
                cure.name = "cure_1st_disease_dynasty";
                cure.kind = "targeted";
                cure.potential = 1;
                cure.allow = 1;
                cure.targeted = true;
                cure.targetCount = 2;
                cure.targets = {11, 22};
                g_testHostDecisions.push_back(cure);
                TestHostDecision title;
                title.name = "some_title_decision";
                title.kind = "title";
                title.potential = 2;
                title.allow = 2;
                g_testHostDecisions.push_back(title);

                problem = CheckHttp(port, "decisions list", "GET", "/game/decisions", "", 200,
                                    {"{\"ok\":true", "\"id\":4242", "\"name\":\"Ada\"",
                                     "\"name\":\"use_study\"", "\"kind\":\"personal\"",
                                     "\"potential\":\"true\"", "\"allow\":\"true\"",
                                     "\"name\":\"cure_1st_disease_dynasty\"",
                                     "\"kind\":\"targeted\"", "\"targetCount\":2",
                                     "\"targets\":[11,22]",
                                     "\"name\":\"convert_mead_cellar_to_wine_cellar\"",
                                     "\"allow\":\"false\"", "\"allow\":\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                // Malformed/truncated decision replies: the managed decode must reject every bad
                // offset/count/string with a 503 instead of reading past the buffer or crashing.
                auto putInt = [](std::vector<unsigned char>& bytes, int at, int value) {
                    std::memcpy(bytes.data() + at, &value, sizeof(value));
                };
                auto decisionHeader = [&](int count) {
                    std::vector<unsigned char> bytes(32, 0);
                    putInt(bytes, 0, 1);
                    putInt(bytes, 4, 32);
                    putInt(bytes, 8, count);
                    putInt(bytes, 12, 4242);
                    putInt(bytes, 16, -1);
                    return bytes;
                };
                auto expectMalformed = [&](const char* label) -> std::string {
                    std::string result = CheckHttp(port, label, "GET", "/game/decisions", "", 503,
                                                   {"{\"status\":503", "\"error\""});
                    g_testHostReadDecisionsRawWritten = -1;
                    g_testHostReadDecisionsUseRaw = false;
                    g_testHostReadDecisionsRaw.clear();
                    return result;
                };

                g_testHostReadDecisionsUseRaw = true;
                g_testHostReadDecisionsRaw.assign(12, 0);
                problem = expectMalformed("decisions truncated reply");
                if (!problem.empty()) return Fail("%s", problem.c_str());

                g_testHostReadDecisionsUseRaw = true;
                g_testHostReadDecisionsRaw = decisionHeader(0x7fffffff);
                problem = expectMalformed("decisions huge count reply");
                if (!problem.empty()) return Fail("%s", problem.c_str());

                g_testHostReadDecisionsUseRaw = true;
                g_testHostReadDecisionsRaw = decisionHeader(2049);
                problem = expectMalformed("decisions count over cap reply");
                if (!problem.empty()) return Fail("%s", problem.c_str());

                g_testHostReadDecisionsUseRaw = true;
                g_testHostReadDecisionsRaw = decisionHeader(0);
                putInt(g_testHostReadDecisionsRaw, 0, 2);
                problem = expectMalformed("decisions bad version reply");
                if (!problem.empty()) return Fail("%s", problem.c_str());

                g_testHostReadDecisionsUseRaw = true;
                g_testHostReadDecisionsRaw = decisionHeader(1);
                g_testHostReadDecisionsRaw.resize(64, 0);
                // Record 0: nameOffset 0x7fffffff (would overflow a naive offset+len check),
                // kindOffset 0x7ffffffc, targetCount 1, targetsOffset 0x7ffffffc, targetListCount 1.
                putInt(g_testHostReadDecisionsRaw, 32 + 0, 0x7fffffff);
                putInt(g_testHostReadDecisionsRaw, 32 + 4, 0x7ffffffc);
                putInt(g_testHostReadDecisionsRaw, 32 + 8, 1);
                putInt(g_testHostReadDecisionsRaw, 32 + 12, 1);
                putInt(g_testHostReadDecisionsRaw, 32 + 16, 1);
                putInt(g_testHostReadDecisionsRaw, 32 + 20, 0x7ffffffc);
                putInt(g_testHostReadDecisionsRaw, 32 + 24, 1);
                problem = expectMalformed("decisions bad record offsets reply");
                if (!problem.empty()) return Fail("%s", problem.c_str());

                g_testHostReadDecisionsUseRaw = true;
                g_testHostReadDecisionsRaw = decisionHeader(1);
                g_testHostReadDecisionsRaw.resize(64, 0);
                g_testHostReadDecisionsRaw.push_back('a');
                g_testHostReadDecisionsRaw.push_back(0);
                // Record 0: valid NUL-terminated name at 64, absent kind, targetCount 1,
                // targetsOffset 0x7ffffffc, targetListCount 1. Only targetsOffset is bad; the old
                // decoder's int at+4 check overflowed and read past the buffer.
                putInt(g_testHostReadDecisionsRaw, 32 + 0, 64);
                putInt(g_testHostReadDecisionsRaw, 32 + 4, -1);
                putInt(g_testHostReadDecisionsRaw, 32 + 8, 1);
                putInt(g_testHostReadDecisionsRaw, 32 + 12, 1);
                putInt(g_testHostReadDecisionsRaw, 32 + 16, 1);
                putInt(g_testHostReadDecisionsRaw, 32 + 20, 0x7ffffffc);
                putInt(g_testHostReadDecisionsRaw, 32 + 24, 1);
                problem = expectMalformed("decisions valid record bad targets offset reply");
                if (!problem.empty()) return Fail("%s", problem.c_str());

                g_testHostReadDecisionsUseRaw = true;
                g_testHostReadDecisionsRaw = decisionHeader(1);
                g_testHostReadDecisionsRaw.resize(64 + 16, 'x');
                putInt(g_testHostReadDecisionsRaw, 32 + 0, 64);
                putInt(g_testHostReadDecisionsRaw, 32 + 4, 64);
                putInt(g_testHostReadDecisionsRaw, 32 + 8, 1);
                putInt(g_testHostReadDecisionsRaw, 32 + 12, 1);
                putInt(g_testHostReadDecisionsRaw, 32 + 16, -1);
                putInt(g_testHostReadDecisionsRaw, 32 + 20, -1);
                putInt(g_testHostReadDecisionsRaw, 32 + 24, 0);
                problem = expectMalformed("decisions unterminated string reply");
                if (!problem.empty()) return Fail("%s", problem.c_str());

                g_testHostReadDecisionsUseRaw = true;
                g_testHostReadDecisionsRaw = decisionHeader(0);
                g_testHostReadDecisionsRawWritten = 200000;
                problem = expectMalformed("decisions written past buffer reply");
                if (!problem.empty()) return Fail("%s", problem.c_str());

                // GET /game/decisions?tooltips=1: the version-2 buffer's four tooltip strings per
                // decision; the lean word stays untouched, tooltips=0 keeps the lean word, a bad
                // value is 400 before the game thread, and an unresolved builder omits the field.
                for (TestHostDecision& decision : g_testHostDecisions)
                {
                    if (decision.name == "use_study")
                    {
                        decision.hasTooltips = true;
                        decision.descriptionTooltip = "Study in your castle";
                        decision.effectsTooltip = "You take some time for yourself.";
                        decision.conditionsTooltip = "Conditions line";
                        decision.highPriorityTooltip = "Mark decision as important";
                    }
                    if (decision.name == "convert_mead_cellar_to_wine_cellar")
                    {
                        decision.hasTooltips = true;
                        decision.descriptionTooltip = "Line one\nLine two";
                        decision.effectsTooltip = "";
                        decision.conditionsTooltip = "Second condition";
                        decision.highPriorityTooltip = "Mark decision as not important";
                    }
                }
                if (g_testHostReadDecisionsWithTooltipsCalls != 0)
                    return Fail("the lean GET /game/decisions called the tooltips word");
                {
                    const int leanCalls = g_testHostReadDecisionsCalls;
                    auto countOf = [](const std::string& text, const std::string& needle) {
                        int count = 0;
                        for (size_t at = text.find(needle); at != std::string::npos;
                             at = text.find(needle, at + needle.size()))
                            ++count;
                        return count;
                    };
                    HttpTestResponse tooltips;
                    if (!HttpCallTo("127.0.0.1", port, "GET", "/game/decisions?tooltips=1", "", tooltips))
                        return Fail("decisions tooltips failed (%s)", tooltips.error.c_str());
                    if (tooltips.status != 200)
                        return Fail("decisions tooltips answered %d: %s", tooltips.status,
                                    tooltips.body.c_str());
                    const char* wanted[] = {
                        "\"name\":\"use_study\",\"kind\":\"personal\",\"potential\":\"true\","
                        "\"allow\":\"true\",\"tooltips\":{\"description\":\"Study in your castle\","
                        "\"effects\":\"You take some time for yourself.\","
                        "\"conditions\":\"Conditions line\","
                        "\"highPriority\":\"Mark decision as important\"}}",
                        "\"description\":\"Line one\\nLine two\",\"effects\":\"\","
                        "\"conditions\":\"Second condition\","
                        "\"highPriority\":\"Mark decision as not important\"",
                    };
                    for (const char* fragment : wanted)
                    {
                        if (tooltips.body.find(fragment) == std::string::npos)
                            return Fail("decisions tooltips body is missing [%s]: %s", fragment,
                                        tooltips.body.c_str());
                    }
                    if (countOf(tooltips.body, "\"tooltips\"") != 2)
                        return Fail("decisions tooltips carried the field for a decision without one: %s",
                                    tooltips.body.c_str());
                    if (g_testHostReadDecisionsCalls != leanCalls ||
                        g_testHostReadDecisionsWithTooltipsCalls != 1)
                        return Fail("GET /game/decisions?tooltips=1 did not call only the tooltips word");
                    if (pump.threadId.load() == 0 ||
                        g_testHostReadDecisionsLastThreadId != pump.threadId.load())
                        return Fail("GET /game/decisions?tooltips=1 did not run on the pump thread");
                }
                {
                    const int leanCalls = g_testHostReadDecisionsCalls;
                    const int tooltipCalls = g_testHostReadDecisionsWithTooltipsCalls;
                    HttpTestResponse lean;
                    if (!HttpCallTo("127.0.0.1", port, "GET", "/game/decisions?tooltips=0", "", lean))
                        return Fail("decisions tooltips=0 failed (%s)", lean.error.c_str());
                    if (lean.status != 200 || lean.body.find("\"tooltips\"") != std::string::npos ||
                        g_testHostReadDecisionsCalls != leanCalls + 1 ||
                        g_testHostReadDecisionsWithTooltipsCalls != tooltipCalls)
                        return Fail("tooltips=0 did not keep the lean word: %s", lean.body.c_str());
                    problem = CheckHttp(port, "decisions bad tooltips", "GET",
                                        "/game/decisions?tooltips=maybe", "", 400,
                                        {"{\"status\":400", "\"error\""});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                    if (g_testHostReadDecisionsCalls != leanCalls + 1 ||
                        g_testHostReadDecisionsWithTooltipsCalls != tooltipCalls)
                        return Fail("a refused ?tooltips value reached the game thread");
                    HttpTestResponse upper;
                    if (!HttpCallTo("127.0.0.1", port, "GET", "/game/decisions?tooltips=TRUE", "", upper))
                        return Fail("decisions tooltips=TRUE failed (%s)", upper.error.c_str());
                    if (upper.status != 200 ||
                        g_testHostReadDecisionsWithTooltipsCalls != tooltipCalls + 1)
                        return Fail("tooltips=TRUE did not take the tooltips word: %s",
                                    upper.body.c_str());
                }
                {
                    // Rendered tooltips re-roll between reads, so the retry read can need more
                    // bytes than the probe reported. A first read over 64 KiB must succeed when
                    // the retry needs a few more bytes.
                    g_testHostReadDecisionsPadBytes = 65536;
                    g_testHostReadDecisionsPadGrowth = 37;
                    g_testHostReadDecisionsEncodeCalls = 0;
                    const int tooltipCalls = g_testHostReadDecisionsWithTooltipsCalls;
                    HttpTestResponse grown;
                    if (!HttpCallTo("127.0.0.1", port, "GET", "/game/decisions?tooltips=1", "",
                                    grown))
                        return Fail("decisions grow retry failed (%s)", grown.error.c_str());
                    const int growCalls =
                        g_testHostReadDecisionsWithTooltipsCalls - tooltipCalls;
                    g_testHostReadDecisionsPadBytes = 0;
                    g_testHostReadDecisionsPadGrowth = 0;
                    if (grown.status != 200 ||
                        grown.body.find("\"name\":\"use_study\"") == std::string::npos ||
                        grown.body.find("\"description\":\"Study in your castle\"") ==
                            std::string::npos ||
                        growCalls != 2)
                        return Fail("decisions grow retry answered %d after %d calls: %s",
                                    grown.status, growCalls, grown.body.c_str());

                    // A probe that needs more than the 8 MiB cap fails closed at once; a retry
                    // whose need grows past the cap also fails closed instead of spinning.
                    const int capCalls = g_testHostReadDecisionsWithTooltipsCalls;
                    g_testHostReadDecisionsPadBytes = 8 * 1024 * 1024 + 1;
                    g_testHostReadDecisionsPadGrowth = 0;
                    g_testHostReadDecisionsEncodeCalls = 0;
                    problem = CheckHttp(port, "decisions over cap", "GET",
                                        "/game/decisions?tooltips=1", "", 503,
                                        {"{\"status\":503",
                                         "the decision list is too large to read"});
                    g_testHostReadDecisionsPadBytes = 0;
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                    if (g_testHostReadDecisionsWithTooltipsCalls != capCalls + 1)
                        return Fail("an over-cap decisions reply was retried (%d calls)",
                                    g_testHostReadDecisionsWithTooltipsCalls - capCalls);

                    g_testHostReadDecisionsPadBytes = 65536;
                    g_testHostReadDecisionsPadGrowth = 8 * 1024 * 1024;
                    g_testHostReadDecisionsEncodeCalls = 0;
                    problem = CheckHttp(port, "decisions grow past cap", "GET",
                                        "/game/decisions?tooltips=1", "", 503,
                                        {"{\"status\":503",
                                         "the decision list is too large to read"});
                    g_testHostReadDecisionsPadBytes = 0;
                    g_testHostReadDecisionsPadGrowth = 0;
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                    if (g_testHostReadDecisionsWithTooltipsCalls != capCalls + 3)
                        return Fail("decisions past-cap retry made %d calls, expected 2",
                                    g_testHostReadDecisionsWithTooltipsCalls - capCalls - 1);

                    // A probe reporting no progress (written not past the current buffer) is
                    // treated as too small without retrying.
                    g_testHostReadDecisionsStatus = 4;
                    const int stallCalls = g_testHostReadDecisionsWithTooltipsCalls;
                    problem = CheckHttp(port, "decisions no progress", "GET",
                                        "/game/decisions?tooltips=1", "", 503,
                                        {"{\"status\":503",
                                         "the decision list is too large to read"});
                    g_testHostReadDecisionsStatus = -1;
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                    if (g_testHostReadDecisionsWithTooltipsCalls != stallCalls + 1)
                        return Fail("a no-progress decisions probe was retried (%d calls)",
                                    g_testHostReadDecisionsWithTooltipsCalls - stallCalls);
                }
                {
                    auto v2Header = decisionHeader(0);
                    putInt(v2Header, 0, 2);
                    putInt(v2Header, 4, 48);
                    g_testHostReadDecisionsUseRaw = true;
                    g_testHostReadDecisionsRaw = v2Header;
                    problem = CheckHttp(port, "decisions v2 empty reply", "GET",
                                        "/game/decisions?tooltips=1", "", 200,
                                        {"{\"ok\":true", "\"decisions\":[]"});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                    auto badV2 = decisionHeader(0);
                    putInt(badV2, 0, 2);  // version 2 with recordSize 32
                    g_testHostReadDecisionsRaw = badV2;
                    problem = CheckHttp(port, "decisions v2 bad record size reply", "GET",
                                        "/game/decisions?tooltips=1", "", 503,
                                        {"{\"status\":503", "\"error\""});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                    g_testHostReadDecisionsUseRaw = false;
                    g_testHostReadDecisionsRaw.clear();
                }
                {
                    g_testHostReadDecisionsTooltipsAvailable = false;
                    const int tooltipCalls = g_testHostReadDecisionsWithTooltipsCalls;
                    HttpTestResponse closed;
                    if (!HttpCallTo("127.0.0.1", port, "GET", "/game/decisions?tooltips=1", "", closed))
                        return Fail("decisions fail-closed tooltips failed (%s)", closed.error.c_str());
                    g_testHostReadDecisionsTooltipsAvailable = true;
                    if (closed.status != 200 ||
                        closed.body.find("\"name\":\"use_study\"") == std::string::npos ||
                        closed.body.find("\"tooltips\"") != std::string::npos ||
                        g_testHostReadDecisionsWithTooltipsCalls != tooltipCalls + 1)
                        return Fail("an unresolved tooltip builder did not omit the field: %s",
                                    closed.body.c_str());
                }

                problem = CheckHttp(port, "decisions character query", "GET",
                                    "/game/decisions?character=4243", "", 200,
                                    {"{\"ok\":true", "\"id\":4243", "\"name\":\"Char4243\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostReadDecisionsLastCharacterId != 4243)
                    return Fail("GET /game/decisions?character did not pass 4243 to the engine (%d)",
                                g_testHostReadDecisionsLastCharacterId);

                g_testHostReadDecisionsStatus = 6;
                problem = CheckHttp(port, "decisions unknown character", "GET",
                                    "/game/decisions?character=77", "", 404,
                                    {"{\"status\":404", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostReadDecisionsStatus = 5;
                problem = CheckHttp(port, "decisions engine unavailable", "GET",
                                    "/game/decisions", "", 503,
                                    {"{\"status\":503", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostReadDecisionsStatus = -1;

                const int notInGameDecisionsPhases[] = {1, 2, 0};
                const char* notInGameDecisionNames[] = {"launcher", "mainMenu", "unknown"};
                for (int index = 0; index < 3; ++index)
                {
                    SetTestHostGameStatus(notInGameDecisionsPhases[index], 0, 0, 0, 1, 0, 0, 0, 0, "");
                    const std::string conflict =
                        "{\"status\":409,\"error\":\"the game is not in a loaded session (phase: " +
                        std::string(notInGameDecisionNames[index]) + ")\"}";
                    problem = CheckHttp(port, "decisions not in game", "GET",
                                        "/game/decisions", "", 409, {conflict.c_str()});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                    problem = CheckHttp(port, "decision take not in game", "POST",
                                        "/game/decisions/use_study", "", 409, {conflict.c_str()});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                }
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");

                const int takeCallsBefore = g_testHostTakeDecisionCalls;
                problem = CheckHttp(port, "decision take study", "POST",
                                    "/game/decisions/use_study", "", 200,
                                    {"{\"ok\":true", "\"decision\":\"use_study\"",
                                     "\"character\":4242"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (pump.threadId.load() == 0 ||
                    g_testHostTakeDecisionLastThreadId != pump.threadId.load())
                    return Fail("POST /game/decisions did not run on the pump thread");
                if (g_testHostTakeDecisionLastName != "use_study" ||
                    g_testHostTakeDecisionLastTarget != 0)
                    return Fail("decision take args were '%s' target %d",
                                g_testHostTakeDecisionLastName.c_str(),
                                g_testHostTakeDecisionLastTarget);

                const int notFoundLinesBefore = CountLogLinesContaining("no decision answers that name");
                problem = CheckHttp(port, "decision take unknown", "POST",
                                    "/game/decisions/no_such_decision", "", 404,
                                    {"{\"status\":404", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (CountLogLinesContaining("no decision answers that name") !=
                    notFoundLinesBefore + 1)
                    return Fail("an unknown decision take did not log one 404 line");

                problem = CheckHttp(port, "decision take targeted no target", "POST",
                                    "/game/decisions/cure_1st_disease_dynasty", "", 400,
                                    {"{\"status\":400", "target"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "decision take targeted target", "POST",
                                    "/game/decisions/cure_1st_disease_dynasty",
                                    "{\"target\":77}", 200,
                                    {"{\"ok\":true", "\"target\":77"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostTakeDecisionLastTarget != 77)
                    return Fail("targeted decision take did not pass target 77 (%d)",
                                g_testHostTakeDecisionLastTarget);

                const int takeCallsBeforeBad = g_testHostTakeDecisionCalls;
                problem = CheckHttp(port, "decision take bad target", "POST",
                                    "/game/decisions/use_study", "{\"target\":\"x\"}", 400,
                                    {"{\"status\":400", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "decision take invalid json", "POST",
                                    "/game/decisions/use_study", "{\"target\":}", 400,
                                    {"{\"status\":400"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostTakeDecisionCalls != takeCallsBeforeBad)
                    return Fail("a refused decision take body reached the game thread (%d calls)",
                                g_testHostTakeDecisionCalls - takeCallsBeforeBad);

                g_testHostTakeDecisionStatus = 5;
                problem = CheckHttp(port, "decision take missing target", "POST",
                                    "/game/decisions/cure_1st_disease_dynasty",
                                    "{\"target\":77}", 404,
                                    {"{\"status\":404", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostTakeDecisionStatus = 6;
                problem = CheckHttp(port, "decision take not allowed", "POST",
                                    "/game/decisions/convert_mead_cellar_to_wine_cellar", "", 409,
                                    {"{\"status\":409", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostTakeDecisionStatus = 7;
                problem = CheckHttp(port, "decision take engine fault", "POST",
                                    "/game/decisions/use_study", "", 503,
                                    {"{\"status\":503", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostTakeDecisionStatus = -1;
                if (g_testHostTakeDecisionCalls <= takeCallsBefore)
                    return Fail("decision takes did not reach the game thread");
                ClearTestHostDecisions();
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
            }
            {
                // GET /game/character/{id}: the full summary and ?fields= narrowing run on the
                // pump thread; validation refuses on the HTTP thread first, phases are 409,
                // unknown ids 404 and engine faults 503.
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
                ClearTestHostCharacter();
                g_testHostCharacter.id = 77;
                g_testHostCharacter.name = "Ranulf";
                g_testHostCharacter.liegeId = 5;
                g_testHostCharacter.liegeName = "King Olaf";

                problem = CheckHttp(port, "character full", "GET", "/game/character/77", "", 200,
                                    {"{\"ok\":true", "\"id\":77", "\"name\":\"Ranulf\"",
                                     "\"age\":33", "\"birthday\":\"10620715\"",
                                     "\"isFemale\":false", "\"isAlive\":true",
                                     "\"isLanded\":true", "\"inCommand\":false", "\"tier\":3",
                                     "\"culture\":\"norse\"", "\"religion\":\"catholic\"",
                                     "\"primaryTitle\":{\"id\":108000,\"name\":\"k_norway\","
                                     "\"tier\":3}",
                                     "\"liege\":{\"id\":5,\"name\":\"King Olaf\"}",
                                     "\"capitalHolding\":{\"id\":160001,\"name\":\"c_oslo\","
                                     "\"tier\":2}",
                                     "\"traits\":[\"genius\",\"brave\"]",
                                     "\"modifiers\":[\"studying_hard\"]",
                                     "\"flags\":[\"do_not_disturb\"]", "\"gold\":150",
                                     "\"prestige\":2.5", "\"piety\":1.2", "\"score\":4.3",
                                     "\"diplomacy\":8", "\"martial\":9", "\"stewardship\":10",
                                     "\"intrigue\":7", "\"learning\":12"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (pump.threadId.load() == 0 ||
                    g_testHostReadCharacterLastThreadId != pump.threadId.load())
                    return Fail("GET /game/character did not run on the pump thread");
                if (g_testHostReadCharacterLastId != 77)
                    return Fail("GET /game/character passed id %d to the engine",
                                g_testHostReadCharacterLastId);

                g_testHostReadCharacterGrow.base = kTestHostGrowBase;
                const int characterGrowCallsBefore = g_testHostReadCharacterCalls;
                problem = CheckHttp(port, "character grow retry", "GET", "/game/character/77", "",
                                    200, {"{\"ok\":true", "\"name\":\"Ranulf\""});
                g_testHostReadCharacterGrow.Reset();
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostReadCharacterCalls - characterGrowCallsBefore != 2)
                    return Fail("character grow retry made %d engine calls, expected 2",
                                g_testHostReadCharacterCalls - characterGrowCallsBefore);

                HttpTestResponse filtered;
                if (!HttpCallTo("127.0.0.1", port, "GET",
                                "/game/character/77?fields=flags,gold,is_female", "", filtered))
                    return Fail("character fields query failed (%s)", filtered.error.c_str());
                if (filtered.status != 200 || filtered.body.find("\"ok\":true") == std::string::npos ||
                    filtered.body.find("\"flags\":[\"do_not_disturb\"]") == std::string::npos ||
                    filtered.body.find("\"gold\":150") == std::string::npos ||
                    filtered.body.find("\"isFemale\":false") == std::string::npos)
                    return Fail("character fields narrowing is wrong: %d %s", filtered.status,
                                filtered.body.c_str());
                const char* unselected[] = {"\"name\"", "\"traits\"", "\"modifiers\"",
                                            "\"tier\"", "\"goldQ15\""};
                for (const char* key : unselected)
                {
                    if (filtered.body.find(key) != std::string::npos)
                        return Fail("fields narrowing leaked %s: %s", key, filtered.body.c_str());
                }

                problem = CheckHttp(port, "character snake aliases", "GET",
                                    "/game/character/77?fields=in_command,capital_holding", "", 200,
                                    {"{\"ok\":true", "\"inCommand\":false",
                                     "\"capitalHolding\":{\"id\":160001,\"name\":\"c_oslo\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                const int characterCallsBefore = g_testHostReadCharacterCalls;
                problem = CheckHttp(port, "character bad field", "GET",
                                    "/game/character/77?fields=nope", "", 400,
                                    {"{\"status\":400", "unknown field"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "character empty fields", "GET",
                                    "/game/character/77?fields=", "", 400,
                                    {"{\"status\":400"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "character empty token", "GET",
                                    "/game/character/77?fields=flags,", "", 400,
                                    {"{\"status\":400"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "character zero id", "GET", "/game/character/0", "",
                                    400, {"{\"status\":400"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "character bad id", "GET", "/game/character/abc", "",
                                    400, {"{\"status\":400"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostReadCharacterCalls != characterCallsBefore)
                    return Fail("a refused /game/character request reached the game thread");

                problem = CheckHttp(port, "character unknown id", "GET", "/game/character/78",
                                    "", 404, {"{\"status\":404", "no live character with id 78"});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                g_testHostReadCharacterStatus = 5;
                problem = CheckHttp(port, "character engine unavailable", "GET",
                                    "/game/character/77", "", 503,
                                    {"{\"status\":503", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostReadCharacterStatus = 4;
                problem = CheckHttp(port, "character buffer too small", "GET",
                                    "/game/character/77", "", 503,
                                    {"{\"status\":503", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostReadCharacterStatus = 6;
                problem = CheckHttp(port, "character status 6", "GET", "/game/character/77", "",
                                    404, {"{\"status\":404", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostReadCharacterStatus = -1;

                const int notInGamePhases[] = {1, 2, 0};
                const char* notInGameNames[] = {"launcher", "mainMenu", "unknown"};
                for (int index = 0; index < 3; ++index)
                {
                    SetTestHostGameStatus(notInGamePhases[index], 0, 0, 0, 1, 0, 0, 0, 0, "");
                    const std::string conflict =
                        "{\"status\":409,\"error\":\"the game is not in a loaded session (phase: " +
                        std::string(notInGameNames[index]) + ")\"}";
                    problem = CheckHttp(port, "character not in game", "GET",
                                        "/game/character/77", "", 409, {conflict.c_str()});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                }
                ClearTestHostCharacter();
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
            }
            {
                // GET /game/character/{id}/opinion/{otherId}: reads one pair's opinion total and
                // active modifier rows on the pump thread; validation refuses on the HTTP thread
                // first, phases are 409, unknown ids 404 and engine faults 503.
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
                ClearTestHostCharacter();
                g_testHostCharacter.id = 77;
                g_testHostOpinionAnswer = 37;
                g_testHostOpinionModifiers.push_back({"training_yard_pos", 20, 1});
                g_testHostOpinionModifiers.push_back({"library_pos", 5, 2});

                problem = CheckHttp(port, "character opinion full", "GET",
                                    "/game/character/77/opinion/78", "", 200,
                                    {"{\"ok\":true", "\"id\":77", "\"other\":78",
                                     "\"opinion\":37",
                                     "\"modifiers\":[{\"name\":\"training_yard_pos\",\"value\":20,"
                                     "\"count\":1},{\"name\":\"library_pos\",\"value\":5,"
                                     "\"count\":2}]"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (pump.threadId.load() == 0 ||
                    g_testHostReadOpinionLastThreadId != pump.threadId.load())
                    return Fail("GET /game/character/{id}/opinion did not run on the pump thread");
                if (g_testHostReadOpinionLastId != 77 || g_testHostReadOpinionLastOther != 78)
                    return Fail("GET /game/character opinion passed (%d, %d) to the engine",
                                g_testHostReadOpinionLastId, g_testHostReadOpinionLastOther);

                g_testHostReadOpinionGrow.base = kTestHostGrowBase;
                const int opinionGrowCallsBefore = g_testHostReadOpinionCalls;
                problem = CheckHttp(port, "character opinion grow retry", "GET",
                                    "/game/character/77/opinion/78", "", 200,
                                    {"{\"ok\":true", "\"opinion\":37"});
                g_testHostReadOpinionGrow.Reset();
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostReadOpinionCalls - opinionGrowCallsBefore != 2)
                    return Fail("character opinion grow retry made %d engine calls, expected 2",
                                g_testHostReadOpinionCalls - opinionGrowCallsBefore);

                g_testHostOpinionAnswer = -12;
                g_testHostOpinionModifiers.clear();
                problem = CheckHttp(port, "character opinion negative", "GET",
                                    "/game/character/77/opinion/78", "", 200,
                                    {"{\"ok\":true", "\"opinion\":-12", "\"modifiers\":[]"});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                const int opinionCallsBefore = g_testHostReadOpinionCalls;
                problem = CheckHttp(port, "character opinion bad id", "GET",
                                    "/game/character/0/opinion/78", "", 400,
                                    {"{\"status\":400", "character id"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "character opinion bad other", "GET",
                                    "/game/character/77/opinion/abc", "", 400,
                                    {"{\"status\":400", "other character id"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "character opinion zero other", "GET",
                                    "/game/character/77/opinion/0", "", 400,
                                    {"{\"status\":400", "other character id"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostReadOpinionCalls != opinionCallsBefore)
                    return Fail("a refused character opinion request reached the game thread");

                problem = CheckHttp(port, "character opinion unknown id", "GET",
                                    "/game/character/79/opinion/78", "", 404,
                                    {"{\"status\":404", "no live character with id 79"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "character opinion unknown other", "GET",
                                    "/game/character/77/opinion/79", "", 404,
                                    {"{\"status\":404", "no live character with id 79"});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                g_testHostReadOpinionStatus = 5;
                problem = CheckHttp(port, "character opinion engine unavailable", "GET",
                                    "/game/character/77/opinion/78", "", 503,
                                    {"{\"status\":503", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostReadOpinionStatus = 4;
                problem = CheckHttp(port, "character opinion buffer too small", "GET",
                                    "/game/character/77/opinion/78", "", 503,
                                    {"{\"status\":503", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostReadOpinionStatus = 7;
                problem = CheckHttp(port, "character opinion status 7", "GET",
                                    "/game/character/77/opinion/78", "", 404,
                                    {"{\"status\":404", "no live character with id 78"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostReadOpinionStatus = -1;

                const int notInGamePhases[] = {1, 2, 0};
                const char* notInGameNames[] = {"launcher", "mainMenu", "unknown"};
                for (int index = 0; index < 3; ++index)
                {
                    SetTestHostGameStatus(notInGamePhases[index], 0, 0, 0, 1, 0, 0, 0, 0, "");
                    const std::string conflict =
                        "{\"status\":409,\"error\":\"the game is not in a loaded session (phase: " +
                        std::string(notInGameNames[index]) + ")\"}";
                    problem = CheckHttp(port, "character opinion not in game", "GET",
                                        "/game/character/77/opinion/78", "", 409,
                                        {conflict.c_str()});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                }
                ClearTestHostCharacter();
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
            }
            {
                // GET /game/title/{id} and POST /game/title/{id}/building: the summary and the
                // building write run on the pump thread; validation refuses on the HTTP thread
                // first, phases are 409, unknown title/building 404 and engine faults 503; the
                // capital alias resolves the active player's capital holding.
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
                ClearTestHostTitle();
                g_testHostTitle.buildings.push_back({"ca_library", true});

                problem = CheckHttp(port, "title full", "GET", "/game/title/160001", "", 200,
                                    {"{\"ok\":true", "\"id\":160001", "\"name\":\"c_oslo\"",
                                     "\"tier\":2", "\"holder\":42", "\"province\":274",
                                     "\"buildings\":[{\"building\":\"ca_library\","
                                     "\"present\":true}]"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (pump.threadId.load() == 0 ||
                    g_testHostReadTitleLastThreadId != pump.threadId.load())
                    return Fail("GET /game/title did not run on the pump thread");
                if (g_testHostReadTitleLastId != 160001 ||
                    g_testHostReadTitleLastCapital != 0)
                    return Fail("GET /game/title passed id %d capital %d to the engine",
                                g_testHostReadTitleLastId, g_testHostReadTitleLastCapital);

                g_testHostReadTitleGrow.base = kTestHostGrowBase;
                const int titleGrowCallsBefore = g_testHostReadTitleCalls;
                problem = CheckHttp(port, "title grow retry", "GET", "/game/title/160001", "",
                                    200, {"{\"ok\":true", "\"name\":\"c_oslo\""});
                g_testHostReadTitleGrow.Reset();
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostReadTitleCalls - titleGrowCallsBefore != 2)
                    return Fail("title grow retry made %d engine calls, expected 2",
                                g_testHostReadTitleCalls - titleGrowCallsBefore);

                problem = CheckHttp(port, "title capital", "GET", "/game/title/capital", "", 200,
                                    {"{\"ok\":true", "\"id\":160001",
                                     "\"name\":\"c_oslo\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostReadTitleLastCapital != 1 || g_testHostReadTitleLastId != 0)
                    return Fail("capital title lookup did not pass capital 1 (id %d capital %d)",
                                g_testHostReadTitleLastId, g_testHostReadTitleLastCapital);
                problem = CheckHttp(port, "title capital query", "GET",
                                    "/game/title/7?capital=true", "", 200,
                                    {"{\"ok\":true", "\"id\":160001"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostReadTitleLastCapital != 1)
                    return Fail("?capital=true did not pass capital 1");

                const int titleCallsBeforeBad = g_testHostReadTitleCalls;
                problem = CheckHttp(port, "title zero id", "GET", "/game/title/0", "", 400,
                                    {"{\"status\":400", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "title bad id", "GET", "/game/title/abc", "", 400,
                                    {"{\"status\":400"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "title bad capital", "GET",
                                    "/game/title/160001?capital=maybe", "", 400,
                                    {"{\"status\":400", "capital must be true or false"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostReadTitleCalls != titleCallsBeforeBad)
                    return Fail("a refused /game/title request reached the game thread");

                problem = CheckHttp(port, "title unknown id", "GET", "/game/title/99", "", 404,
                                    {"{\"status\":404", "no live title with id 99"});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                g_testHostReadTitleStatus = 5;
                problem = CheckHttp(port, "title engine unavailable", "GET",
                                    "/game/title/160001", "", 503,
                                    {"{\"status\":503", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostReadTitleStatus = 4;
                problem = CheckHttp(port, "title buffer too small", "GET",
                                    "/game/title/160001", "", 503,
                                    {"{\"status\":503", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostReadTitleStatus = -1;

                const int titleSetCallsBefore = g_testHostSetTitleCalls;
                problem = CheckHttp(port, "title building add", "POST",
                                    "/game/title/160001/building",
                                    "{\"building\":\"ca_study\",\"add\":true}", 200,
                                    {"{\"ok\":true", "\"id\":160001",
                                     "\"building\":\"ca_study\"", "\"add\":true",
                                     "\"present\":true"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (pump.threadId.load() == 0 ||
                    g_testHostSetTitleLastThreadId != pump.threadId.load())
                    return Fail("POST /game/title/building did not run on the pump thread");
                if (g_testHostSetTitleLastId != 160001 ||
                    g_testHostSetTitleLastCapital != 0 ||
                    g_testHostSetTitleLastBuilding != "ca_study" ||
                    g_testHostSetTitleLastAdd != 1)
                    return Fail("title building add args were id %d capital %d building '%s' add "
                                "%d",
                                g_testHostSetTitleLastId, g_testHostSetTitleLastCapital,
                                g_testHostSetTitleLastBuilding.c_str(),
                                g_testHostSetTitleLastAdd);
                problem = CheckHttp(port, "title reflects add", "GET", "/game/title/160001", "",
                                    200, {"\"buildings\":[{\"building\":\"ca_library\","
                                          "\"present\":true},{\"building\":\"ca_study\","
                                          "\"present\":true}]"});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                problem = CheckHttp(port, "title building remove", "POST",
                                    "/game/title/160001/building",
                                    "{\"building\":\"ca_study\",\"add\":false}", 200,
                                    {"{\"ok\":true", "\"building\":\"ca_study\"",
                                     "\"add\":false", "\"present\":false"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostSetTitleLastAdd != 0)
                    return Fail("title building remove did not pass add 0 (%d)",
                                g_testHostSetTitleLastAdd);
                HttpTestResponse afterRemove;
                if (!HttpCallTo("127.0.0.1", port, "GET", "/game/title/160001", "",
                                afterRemove))
                    return Fail("title after remove query failed (%s)",
                                afterRemove.error.c_str());
                if (afterRemove.status != 200 ||
                    afterRemove.body.find("\"ca_study\"") != std::string::npos ||
                    afterRemove.body.find("\"ca_library\"") == std::string::npos)
                    return Fail("GET /game/title did not drop the removed building: %d %s",
                                afterRemove.status, afterRemove.body.c_str());

                problem = CheckHttp(port, "capital building add", "POST",
                                    "/game/title/capital/building",
                                    "{\"building\":\"fp_study\",\"add\":true}", 200,
                                    {"{\"ok\":true", "\"building\":\"fp_study\"",
                                     "\"present\":true"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostSetTitleLastCapital != 1 ||
                    g_testHostSetTitleLastBuilding != "fp_study")
                    return Fail("capital building add passed capital %d building '%s'",
                                g_testHostSetTitleLastCapital,
                                g_testHostSetTitleLastBuilding.c_str());

                const int titleSetCallsBeforeBad = g_testHostSetTitleCalls;
                problem = CheckHttp(port, "title building empty body", "POST",
                                    "/game/title/160001/building", "", 400,
                                    {"{\"status\":400", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "title building invalid json", "POST",
                                    "/game/title/160001/building", "{\"building\":}", 400,
                                    {"{\"status\":400", "invalid JSON body"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "title building missing fields", "POST",
                                    "/game/title/160001/building", "{}", 400,
                                    {"{\"status\":400"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "title building empty name", "POST",
                                    "/game/title/160001/building",
                                    "{\"building\":\"\",\"add\":true}", 400,
                                    {"{\"status\":400", "building is required"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "title building bad add string", "POST",
                                    "/game/title/160001/building",
                                    "{\"building\":\"ca_study\",\"add\":\"yes\"}", 400,
                                    {"{\"status\":400", "add must be true or false"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "title building bad add number", "POST",
                                    "/game/title/160001/building",
                                    "{\"building\":\"ca_study\",\"add\":1}", 400,
                                    {"{\"status\":400", "add must be true or false"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "title building bad name type", "POST",
                                    "/game/title/160001/building",
                                    "{\"building\":123,\"add\":true}", 400,
                                    {"{\"status\":400", "building must be a string name"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "title building bad id", "POST",
                                    "/game/title/0/building",
                                    "{\"building\":\"ca_study\",\"add\":true}", 400,
                                    {"{\"status\":400"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostSetTitleCalls != titleSetCallsBeforeBad)
                    return Fail("a refused title building request reached the game thread");

                problem = CheckHttp(port, "title building unknown title", "POST",
                                    "/game/title/99/building",
                                    "{\"building\":\"ca_study\",\"add\":true}", 404,
                                    {"{\"status\":404", "no live title with id 99"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "title building unknown building", "POST",
                                    "/game/title/160001/building",
                                    "{\"building\":\"no_such_building\",\"add\":true}", 404,
                                    {"{\"status\":404", "no building named no_such_building"});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                g_testHostSetTitleStatus = 6;
                problem = CheckHttp(port, "title building engine fault", "POST",
                                    "/game/title/160001/building",
                                    "{\"building\":\"ca_study\",\"add\":true}", 503,
                                    {"{\"status\":503", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostSetTitleStatus = 7;
                problem = CheckHttp(port, "title building invalid status", "POST",
                                    "/game/title/160001/building",
                                    "{\"building\":\"ca_study\",\"add\":true}", 400,
                                    {"{\"status\":400", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostSetTitleStatus = -1;
                if (g_testHostSetTitleCalls <= titleSetCallsBefore)
                    return Fail("title building writes did not reach the game thread");

                const int notInGameTitlePhases[] = {1, 2, 0};
                const char* notInGameTitleNames[] = {"launcher", "mainMenu", "unknown"};
                for (int index = 0; index < 3; ++index)
                {
                    SetTestHostGameStatus(notInGameTitlePhases[index], 0, 0, 0, 1, 0, 0, 0, 0,
                                          "");
                    const std::string conflict =
                        "{\"status\":409,\"error\":\"the game is not in a loaded session (phase: " +
                        std::string(notInGameTitleNames[index]) + ")\"}";
                    problem = CheckHttp(port, "title not in game", "GET",
                                        "/game/title/160001", "", 409, {conflict.c_str()});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                    problem = CheckHttp(port, "title building not in game", "POST",
                                        "/game/title/160001/building",
                                        "{\"building\":\"ca_study\",\"add\":true}", 409,
                                        {conflict.c_str()});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                }
                // A holding (tier 1 barony) answers province 0: `province` is the county province id
                // (CTitle+0x3e4, read only for tier 2), and the holding's own province is derived
                // by the engine from its county, not stored in that word.
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
                g_testHostTitle.id = 4942;
                g_testHostTitle.name = "Falaise";
                g_testHostTitle.tier = 1;
                g_testHostTitle.holderId = 82060;
                g_testHostTitle.province = 0;
                problem = CheckHttp(port, "title holding", "GET", "/game/title/4942", "", 200,
                                    {"{\"ok\":true", "\"id\":4942", "\"name\":\"Falaise\"",
                                     "\"tier\":1", "\"holder\":82060", "\"province\":0"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "title capital holding", "GET", "/game/title/capital",
                                    "", 200,
                                    {"{\"ok\":true", "\"id\":4942", "\"tier\":1",
                                     "\"province\":0"});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                ClearTestHostTitle();
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
            }
            {
                // GET /game/minor-titles, GET /game/character/{id}/minor-titles and
                // POST /game/character/{id}/minor-title: the list, held filter and grant/revoke
                // write run on the pump thread; validation is 400 on the HTTP thread, unknown
                // character/title 404, wrong phase 409 and engine faults 503.
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
                ClearTestHostMinorTitles();
                g_testHostMinorTitleCharacters.push_back(4242);
                g_testHostMinorTitleCharacters.push_back(4243);
                TestHostMinorTitle regent;
                regent.name = "title_regent";
                regent.ordinal = 24;
                regent.allowedToHold = true;
                regent.allowedToGrant = false;
                g_testHostMinorTitles.push_back(regent);
                TestHostMinorTitle healer;
                healer.name = "title_court_healer";
                healer.ordinal = 62;
                healer.allowedToHold = true;
                healer.allowedToGrant = true;
                healer.heldBy.push_back(4242);
                g_testHostMinorTitles.push_back(healer);

                problem = CheckHttp(port, "minor titles list", "GET", "/game/minor-titles", "",
                                    200,
                                    {"{\"ok\":true", "\"count\":2", "\"titles\":[",
                                     "{\"name\":\"title_regent\",\"ordinal\":24,"
                                     "\"allowedToHold\":true,\"allowedToGrant\":false}",
                                     "{\"name\":\"title_court_healer\",\"ordinal\":62,"
                                     "\"allowedToHold\":true,\"allowedToGrant\":true}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (pump.threadId.load() == 0 ||
                    g_testHostMinorTitleLastThreadId != pump.threadId.load())
                    return Fail("GET /game/minor-titles did not run on the pump thread");
                if (g_testHostMinorTitleLastOperation != 0 ||
                    g_testHostMinorTitleLastCharacter != 0 ||
                    !g_testHostMinorTitleLastNameNull)
                    return Fail("bare GET /game/minor-titles passed operation %d character %d "
                                "title null %d",
                                g_testHostMinorTitleLastOperation,
                                g_testHostMinorTitleLastCharacter,
                                g_testHostMinorTitleLastNameNull ? 1 : 0);

                g_testHostMinorTitleGrow.base = kTestHostGrowBase;
                const int minorGrowCallsBefore = g_testHostMinorTitleCalls;
                problem = CheckHttp(port, "minor titles grow retry", "GET", "/game/minor-titles",
                                    "", 200, {"{\"ok\":true", "\"count\":2",
                                              "\"name\":\"title_court_healer\""});
                g_testHostMinorTitleGrow.Reset();
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostMinorTitleCalls - minorGrowCallsBefore != 2)
                    return Fail("minor titles grow retry made %d engine calls, expected 2",
                                g_testHostMinorTitleCalls - minorGrowCallsBefore);

                problem = CheckHttp(port, "minor titles held", "GET",
                                    "/game/character/4242/minor-titles", "", 200,
                                    {"{\"ok\":true", "\"character\":4242", "\"count\":1",
                                     "\"name\":\"title_court_healer\"", "\"ordinal\":62"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostMinorTitleLastOperation != 1 ||
                    g_testHostMinorTitleLastCharacter != 4242)
                    return Fail("held minor-title list passed operation %d character %d",
                                g_testHostMinorTitleLastOperation,
                                g_testHostMinorTitleLastCharacter);

                const int minorCallsBeforeBadId = g_testHostMinorTitleCalls;
                problem = CheckHttp(port, "minor titles held zero id", "GET",
                                    "/game/character/0/minor-titles", "", 400,
                                    {"{\"status\":400", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "minor titles held bad id", "GET",
                                    "/game/character/abc/minor-titles", "", 400,
                                    {"{\"status\":400", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "minor title write bad id", "POST",
                                    "/game/character/0/minor-title",
                                    "{\"title\":\"title_regent\",\"grant\":true}", 400,
                                    {"{\"status\":400", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostMinorTitleCalls != minorCallsBeforeBadId)
                    return Fail("a refused minor-title id reached the game thread");

                const int minorCallsBeforeBody = g_testHostMinorTitleCalls;
                const char* badMinorTitleBodies[] = {
                    "",
                    "{}",
                    "{\"title\":\"title_regent\"}",
                    "{\"grant\":true}",
                    "{\"title\":null,\"grant\":true}",
                    "{\"title\":12,\"grant\":true}",
                    "{\"title\":\"\",\"grant\":true}",
                    "{\"title\":\"title with space\",\"grant\":true}",
                    "{\"title\":\"title_regent\",\"grant\":\"yes\"}",
                    "{\"title\":\"title_regent\",\"grant\":1}",
                    "{\"title\":\"title_regent\",\"grant\":null}",
                    "{\"title\":}",
                    "[]",
                };
                for (const char* body : badMinorTitleBodies)
                {
                    problem = CheckHttp(port, "minor title invalid body", "POST",
                                        "/game/character/4243/minor-title", body, 400,
                                        {"{\"status\":400", "\"error\""});
                    if (!problem.empty())
                        return Fail("minor title body %s: %s", body, problem.c_str());
                }
                std::string longTitle = "{\"title\":\"";
                longTitle.append(257, 't');
                longTitle += "\",\"grant\":true}";
                problem = CheckHttp(port, "minor title long name", "POST",
                                    "/game/character/4243/minor-title", longTitle, 400,
                                    {"{\"status\":400", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostMinorTitleCalls != minorCallsBeforeBody)
                    return Fail("a refused minor-title body reached the game thread");

                problem = CheckHttp(port, "minor title grant", "POST",
                                    "/game/character/4243/minor-title",
                                    "{\"title\":\"title_court_healer\",\"grant\":true}", 200,
                                    {"{\"ok\":true", "\"character\":4243",
                                     "\"title\":\"title_court_healer\"", "\"ordinal\":62",
                                     "\"held\":true"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (pump.threadId.load() == 0 ||
                    g_testHostMinorTitleLastThreadId != pump.threadId.load())
                    return Fail("POST /game/character/{id}/minor-title did not run on the pump "
                                "thread");
                if (g_testHostMinorTitleLastOperation != 2 ||
                    g_testHostMinorTitleLastCharacter != 4243 ||
                    g_testHostMinorTitleLastName != "title_court_healer" ||
                    g_testHostMinorTitleLastGrant != 1)
                    return Fail("minor title grant passed op %d character %d title '%s' grant %d",
                                g_testHostMinorTitleLastOperation,
                                g_testHostMinorTitleLastCharacter,
                                g_testHostMinorTitleLastName.c_str(),
                                g_testHostMinorTitleLastGrant);
                problem = CheckHttp(port, "minor title grant reflected", "GET",
                                    "/game/character/4243/minor-titles", "", 200,
                                    {"\"count\":1", "\"name\":\"title_court_healer\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                problem = CheckHttp(port, "minor title revoke", "POST",
                                    "/game/character/4243/minor-title",
                                    "{\"title\":\"title_court_healer\",\"grant\":false}", 200,
                                    {"{\"ok\":true", "\"character\":4243", "\"held\":false"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostMinorTitleLastGrant != 0)
                    return Fail("minor title revoke passed grant %d",
                                g_testHostMinorTitleLastGrant);
                problem = CheckHttp(port, "minor title revoke reflected", "GET",
                                    "/game/character/4243/minor-titles", "", 200,
                                    {"\"count\":0"});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                problem = CheckHttp(port, "minor title unknown name", "POST",
                                    "/game/character/4243/minor-title",
                                    "{\"title\":\"no_such_title\",\"grant\":true}", 404,
                                    {"{\"status\":404",
                                     "\"error\":\"no minor title named no_such_title\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "minor titles held unknown character", "GET",
                                    "/game/character/78/minor-titles", "", 404,
                                    {"{\"status\":404",
                                     "\"error\":\"no live character with id 78\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "minor title unknown character", "POST",
                                    "/game/character/78/minor-title",
                                    "{\"title\":\"title_regent\",\"grant\":true}", 404,
                                    {"{\"status\":404",
                                     "\"error\":\"no live character with id 78\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                g_testHostMinorTitleStatus = 5;
                problem = CheckHttp(port, "minor titles unavailable", "GET",
                                    "/game/minor-titles", "", 503,
                                    {"{\"status\":503", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "minor title write unavailable", "POST",
                                    "/game/character/4243/minor-title",
                                    "{\"title\":\"title_regent\",\"grant\":true}", 503,
                                    {"{\"status\":503", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostMinorTitleStatus = 4;
                problem = CheckHttp(port, "minor titles too large", "GET",
                                    "/game/minor-titles", "", 503,
                                    {"{\"status\":503", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "minor title write too small", "POST",
                                    "/game/character/4243/minor-title",
                                    "{\"title\":\"title_regent\",\"grant\":true}", 503,
                                    {"{\"status\":503", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostMinorTitleStatus = 8;
                problem = CheckHttp(port, "minor titles invalid status", "GET",
                                    "/game/minor-titles", "", 400,
                                    {"{\"status\":400", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "minor title write invalid status", "POST",
                                    "/game/character/4243/minor-title",
                                    "{\"title\":\"title_regent\",\"grant\":true}", 400,
                                    {"{\"status\":400", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostMinorTitleStatus = -1;

                const int notInGameMinorPhases[] = {1, 2, 0};
                const char* notInGameMinorNames[] = {"launcher", "mainMenu", "unknown"};
                for (int index = 0; index < 3; ++index)
                {
                    SetTestHostGameStatus(notInGameMinorPhases[index], 0, 0, 0, 1, 0, 0, 0, 0,
                                          "");
                    const std::string conflict =
                        "{\"status\":409,\"error\":\"the game is not in a loaded session (phase: " +
                        std::string(notInGameMinorNames[index]) + ")\"}";
                    problem = CheckHttp(port, "minor titles list not in game", "GET",
                                        "/game/minor-titles", "", 409, {conflict.c_str()});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                    problem = CheckHttp(port, "minor titles held not in game", "GET",
                                        "/game/character/4242/minor-titles", "", 409,
                                        {conflict.c_str()});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                    problem = CheckHttp(port, "minor title write not in game", "POST",
                                        "/game/character/4243/minor-title",
                                        "{\"title\":\"title_regent\",\"grant\":true}", 409,
                                        {conflict.c_str()});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                }
                ClearTestHostMinorTitles();
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
            }
            {
                // GET /game/rulers: the list runs on the pump thread; bare lists independent rulers,
                // government searches every landed ruler, independent/limit narrow it; validation
                // refuses on the HTTP thread, phases are 409 and engine faults 503.
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
                ClearTestHostRulers();
                TestHostRulerSummary doge;
                doge.id = 10;
                doge.name = "Doge Ordelafo";
                doge.age = 44;
                doge.tier = 4;
                doge.independent = true;
                doge.primaryTitle = TestHostCharacterTitle{108000, "k_venice", 4};
                doge.realmId = 10;
                doge.realmName = "Doge Ordelafo";
                doge.government = "merchant_republic_government";
                doge.governmentGroup = "republic";
                g_testHostRulers.push_back(doge);
                TestHostRulerSummary patrician;
                patrician.id = 20;
                patrician.name = "Patrician Marco";
                patrician.age = 31;
                patrician.tier = 2;
                patrician.independent = false;
                patrician.isPatrician = true;
                patrician.primaryTitle = TestHostCharacterTitle{160010, "c_venice", 2};
                patrician.realmId = 10;
                patrician.realmName = "Doge Ordelafo";
                patrician.government = "merchant_republic_government";
                patrician.governmentGroup = "republic";
                g_testHostRulers.push_back(patrician);
                TestHostRulerSummary olaf;
                olaf.id = 30;
                olaf.name = "King Olaf";
                olaf.age = 50;
                olaf.tier = 4;
                olaf.independent = true;
                olaf.primaryTitle = TestHostCharacterTitle{108001, "k_norway", 4};
                olaf.realmId = 30;
                olaf.realmName = "King Olaf";
                olaf.government = "feudal_government";
                olaf.governmentGroup = "feudal";
                g_testHostRulers.push_back(olaf);

                problem = CheckHttp(port, "rulers bare", "GET", "/game/rulers", "", 200,
                                    {"{\"ok\":true", "\"count\":2", "\"total\":2",
                                     "\"id\":10", "\"name\":\"Doge Ordelafo\"",
                                     "\"age\":44", "\"isFemale\":false", "\"tier\":4",
                                     "\"primaryTitle\":{\"id\":108000,\"name\":\"k_venice\","
                                     "\"tier\":4}",
                                     "\"realm\":{\"id\":10,\"name\":\"Doge Ordelafo\"}",
                                     "\"independent\":true",
                                     "\"government\":\"merchant_republic_government\"",
                                     "\"governmentGroup\":\"republic\"",
                                     "\"isPatrician\":false", "\"id\":30"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (pump.threadId.load() == 0 ||
                    g_testHostReadRulersLastThreadId != pump.threadId.load())
                    return Fail("GET /game/rulers did not run on the pump thread");
                if (!g_testHostReadRulersLastGovernmentNull ||
                    g_testHostReadRulersLastIndependent != 1 ||
                    g_testHostReadRulersLastLimit != 100)
                    return Fail("bare GET /game/rulers passed government null %d independent %d "
                                "limit %d",
                                g_testHostReadRulersLastGovernmentNull ? 1 : 0,
                                g_testHostReadRulersLastIndependent,
                                g_testHostReadRulersLastLimit);

                g_testHostReadRulersGrow.base = kTestHostGrowBase;
                const int rulersGrowCallsBefore = g_testHostReadRulersCalls;
                problem = CheckHttp(port, "rulers grow retry", "GET", "/game/rulers", "", 200,
                                    {"{\"ok\":true", "\"count\":2", "\"total\":2"});
                g_testHostReadRulersGrow.Reset();
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostReadRulersCalls - rulersGrowCallsBefore != 2)
                    return Fail("rulers grow retry made %d engine calls, expected 2",
                                g_testHostReadRulersCalls - rulersGrowCallsBefore);

                HttpTestResponse bare;
                if (!HttpCallTo("127.0.0.1", port, "GET", "/game/rulers", "", bare))
                    return Fail("rulers bare query failed (%s)", bare.error.c_str());
                if (bare.body.find("\"id\":20") != std::string::npos)
                    return Fail("bare GET /game/rulers leaked the vassal patrician: %s",
                                bare.body.c_str());

                problem = CheckHttp(port, "rulers government group", "GET",
                                    "/game/rulers?government=republic", "", 200,
                                    {"{\"ok\":true", "\"count\":2", "\"total\":2",
                                     "\"id\":10", "\"id\":20",
                                     "\"name\":\"Patrician Marco\"", "\"age\":31",
                                     "\"tier\":2", "\"independent\":false",
                                     "\"isPatrician\":true",
                                     "\"primaryTitle\":{\"id\":160010,\"name\":\"c_venice\","
                                     "\"tier\":2}",
                                     "\"realm\":{\"id\":10,\"name\":\"Doge Ordelafo\"}",
                                     "\"government\":\"merchant_republic_government\"",
                                     "\"governmentGroup\":\"republic\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostReadRulersLastGovernmentNull ||
                    g_testHostReadRulersLastGovernment != "republic" ||
                    g_testHostReadRulersLastIndependent != -1)
                    return Fail("government query passed government '%s' (null %d) independent %d",
                                g_testHostReadRulersLastGovernment.c_str(),
                                g_testHostReadRulersLastGovernmentNull ? 1 : 0,
                                g_testHostReadRulersLastIndependent);
                HttpTestResponse republic;
                if (!HttpCallTo("127.0.0.1", port, "GET", "/game/rulers?government=republic", "",
                                republic))
                    return Fail("rulers government query failed (%s)", republic.error.c_str());
                if (republic.body.find("\"id\":30") != std::string::npos)
                    return Fail("government query leaked the feudal ruler: %s",
                                republic.body.c_str());

                problem = CheckHttp(port, "rulers exact + independent + limit", "GET",
                                    "/game/rulers?government=merchant_republic_government"
                                    "&independent=false&limit=1",
                                    "", 200,
                                    {"{\"ok\":true", "\"count\":1", "\"total\":1", "\"id\":20",
                                     "\"isPatrician\":true", "\"independent\":false"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostReadRulersLastGovernment != "merchant_republic_government" ||
                    g_testHostReadRulersLastIndependent != 0 ||
                    g_testHostReadRulersLastLimit != 1)
                    return Fail("exact query passed government '%s' independent %d limit %d",
                                g_testHostReadRulersLastGovernment.c_str(),
                                g_testHostReadRulersLastIndependent,
                                g_testHostReadRulersLastLimit);

                problem = CheckHttp(port, "rulers case-insensitive", "GET",
                                    "/game/rulers?government=FEUDAL_government", "", 200,
                                    {"{\"ok\":true", "\"count\":1", "\"total\":1", "\"id\":30",
                                     "\"government\":\"feudal_government\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                problem = CheckHttp(port, "rulers limit total", "GET", "/game/rulers?limit=1", "",
                                    200, {"{\"ok\":true", "\"count\":1", "\"total\":2",
                                          "\"id\":10"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostReadRulersLastLimit != 1 ||
                    g_testHostReadRulersLastIndependent != 1 ||
                    !g_testHostReadRulersLastGovernmentNull)
                    return Fail("bare ?limit=1 passed government null %d independent %d limit %d",
                                g_testHostReadRulersLastGovernmentNull ? 1 : 0,
                                g_testHostReadRulersLastIndependent,
                                g_testHostReadRulersLastLimit);
                HttpTestResponse limited;
                if (!HttpCallTo("127.0.0.1", port, "GET", "/game/rulers?limit=1", "", limited))
                    return Fail("rulers limit query failed (%s)", limited.error.c_str());
                if (limited.body.find("\"id\":30") != std::string::npos)
                    return Fail("?limit=1 returned a second ruler: %s", limited.body.c_str());

                problem = CheckHttp(port, "rulers independent false", "GET",
                                    "/game/rulers?independent=0", "", 200,
                                    {"{\"ok\":true", "\"count\":1", "\"total\":1", "\"id\":20",
                                     "\"independent\":false"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostReadRulersLastIndependent != 0 || !g_testHostReadRulersLastGovernmentNull)
                    return Fail("?independent=0 passed government null %d independent %d",
                                g_testHostReadRulersLastGovernmentNull ? 1 : 0,
                                g_testHostReadRulersLastIndependent);

                const int rulerCallsBefore = g_testHostReadRulersCalls;
                problem = CheckHttp(port, "rulers empty government", "GET",
                                    "/game/rulers?government=", "", 400,
                                    {"{\"status\":400", "government must be"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "rulers bad government", "GET",
                                    "/game/rulers?government=bad-name", "", 400,
                                    {"{\"status\":400", "government must be"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "rulers zero limit", "GET", "/game/rulers?limit=0", "",
                                    400, {"{\"status\":400", "limit must be"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "rulers bad limit", "GET", "/game/rulers?limit=abc", "",
                                    400, {"{\"status\":400", "limit must be"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "rulers big limit", "GET", "/game/rulers?limit=1001",
                                    "", 400, {"{\"status\":400", "limit must be"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "rulers bad independent", "GET",
                                    "/game/rulers?independent=maybe", "", 400,
                                    {"{\"status\":400", "independent must be true or false"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostReadRulersCalls != rulerCallsBefore)
                    return Fail("a refused /game/rulers request reached the game thread");

                g_testHostReadRulersStatus = 5;
                problem = CheckHttp(port, "rulers engine unavailable", "GET", "/game/rulers", "",
                                    503, {"{\"status\":503", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostReadRulersStatus = 4;
                problem = CheckHttp(port, "rulers buffer too small", "GET", "/game/rulers", "",
                                    503, {"{\"status\":503", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostReadRulersStatus = 6;
                problem = CheckHttp(port, "rulers invalid status", "GET", "/game/rulers", "",
                                    400, {"{\"status\":400", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostReadRulersStatus = -1;

                const int notInGameRulerPhases[] = {1, 2, 0};
                const char* notInGameRulerNames[] = {"launcher", "mainMenu", "unknown"};
                for (int index = 0; index < 3; ++index)
                {
                    SetTestHostGameStatus(notInGameRulerPhases[index], 0, 0, 0, 1, 0, 0, 0, 0,
                                          "");
                    const std::string conflict =
                        "{\"status\":409,\"error\":\"the game is not in a loaded session (phase: " +
                        std::string(notInGameRulerNames[index]) + ")\"}";
                    problem = CheckHttp(port, "rulers not in game", "GET", "/game/rulers", "",
                                        409, {conflict.c_str()});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                }
                ClearTestHostRulers();
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
            }
            {
                // GET /game/content and GET /game/content/{kind}: the manifest runs on the pump
                // thread, lists declared/recorded/applied per kind with item stages and append
                // state plus namespace ranges, filters by canonical name or alias, validates on
                // the HTTP thread (400 reaches no game-thread job) and works in any phase.
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
                ClearTestHostContent();
                TestHostContentMod testmod;
                testmod.mod = "testmod";
                TestHostContentKind events;
                events.kind = "events";
                events.declared = 3;
                events.recorded = 2;
                events.applied = 2;
                events.appendState = 0;
                events.items.push_back(TestHostContentItem{"casper.1", 1030001, 3});
                events.items.push_back(TestHostContentItem{"casper.2", 1030002, 3});
                events.items.push_back(TestHostContentItem{"casper.3", -1, 1});
                testmod.kinds.push_back(events);
                TestHostContentKind buildings;
                buildings.kind = "buildings";
                buildings.declared = 2;
                buildings.recorded = 2;
                buildings.applied = 0;
                buildings.appendState = 3;
                buildings.items.push_back(TestHostContentItem{"ca_library", -1, 2});
                buildings.items.push_back(TestHostContentItem{"ca_study", -1, 2});
                testmod.kinds.push_back(buildings);
                TestHostContentKind namespaces;
                namespaces.kind = "namespaces";
                namespaces.declared = 1;
                namespaces.recorded = 1;
                namespaces.applied = 1;
                namespaces.appendState = 0;
                namespaces.items.push_back(TestHostContentItem{"casper", 1030000, 3});
                testmod.kinds.push_back(namespaces);
                testmod.namespaces.push_back(TestHostContentRange{"casper", 1030000, 1030003, 1});
                testmod.namespaces.push_back(
                    TestHostContentRange{"testmod", 1023000, 1023138, 2});
                g_testHostContentMods.push_back(testmod);
                g_testHostContentEventIndexRebuildRan = 1;

                problem = CheckHttp(port, "content manifest", "GET", "/game/content", "", 200,
                                    {"{\"ok\":true", "\"configured\":true", "\"appendRan\":true",
                                     "\"eventIndexRebuildRan\":true", "\"eventIndexDirty\":false",
                                     "\"modCount\":1", "\"mod\":\"testmod\"",
                                     "\"kind\":\"events\"", "\"declared\":3", "\"recorded\":2",
                                     "\"applied\":2", "\"name\":\"casper.1\"",
                                     "\"id\":1030001", "\"stage\":\"applied\"",
                                     "\"name\":\"casper.3\"", "\"stage\":\"declared\"",
                                     "\"kind\":\"buildings\"", "\"appendState\":\"refused\"",
                                     "\"name\":\"ca_library\"", "\"stage\":\"recorded\"",
                                     "\"name\":\"ca_study\"",
                                     "\"namespaces\":[", "\"name\":\"casper\"",
                                     "\"base\":1030000", "\"next\":1030003",
                                     "\"kind\":\"namespace\"", "\"kind\":\"event_block\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (pump.threadId.load() == 0 ||
                    g_testHostReadContentLastThreadId != pump.threadId.load())
                    return Fail("GET /game/content did not run on the pump thread");
                if (!g_testHostReadContentLastKindNull)
                    return Fail("bare GET /game/content passed a kind filter '%s'",
                                g_testHostReadContentLastKind.c_str());

                g_testHostReadContentGrow.base = kTestHostGrowBase;
                const int contentGrowCallsBefore = g_testHostReadContentCalls;
                problem = CheckHttp(port, "content grow retry", "GET", "/game/content", "", 200,
                                    {"{\"ok\":true", "\"mod\":\"testmod\"",
                                     "\"name\":\"casper.1\""});
                g_testHostReadContentGrow.Reset();
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostReadContentCalls - contentGrowCallsBefore != 2)
                    return Fail("content grow retry made %d engine calls, expected 2",
                                g_testHostReadContentCalls - contentGrowCallsBefore);

                problem = CheckHttp(port, "content filter route", "GET", "/game/content/events",
                                    "", 200,
                                    {"\"ok\":true", "\"kind\":\"events\"",
                                     "\"name\":\"casper.1\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostReadContentLastKind != "events")
                    return Fail("GET /game/content/events passed kind '%s'",
                                g_testHostReadContentLastKind.c_str());
                HttpTestResponse filtered;
                if (!HttpCallTo("127.0.0.1", port, "GET", "/game/content/events", "", filtered))
                    return Fail("GET /game/content/events failed to read");
                if (filtered.body.find("buildings") != std::string::npos)
                    return Fail("GET /game/content/events leaked another kind: %s",
                                filtered.body.c_str());

                problem = CheckHttp(port, "content filter alias", "GET", "/game/content/building",
                                    "", 200, {"\"kind\":\"buildings\"", "\"name\":\"ca_library\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostReadContentLastKind != "buildings")
                    return Fail("GET /game/content/building passed kind '%s' (expected the "
                                "canonical buildings)",
                                g_testHostReadContentLastKind.c_str());

                problem = CheckHttp(port, "content filter query", "GET",
                                    "/game/content?kind=opinion_modifiers", "", 200,
                                    {"\"ok\":true", "\"kind\":\"opinion_modifiers\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostReadContentLastKind != "opinion_modifiers")
                    return Fail("GET /game/content?kind=opinion_modifiers passed kind '%s'",
                                g_testHostReadContentLastKind.c_str());

                problem = CheckHttp(port, "content filter governments", "GET",
                                    "/game/content/government", "", 200,
                                    {"\"ok\":true", "\"kind\":\"governments\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostReadContentLastKind != "governments")
                    return Fail("GET /game/content/government passed kind '%s' (expected the "
                                "canonical governments)",
                                g_testHostReadContentLastKind.c_str());
                problem = CheckHttp(port, "content filter governments canonical", "GET",
                                    "/game/content/governments", "", 200,
                                    {"\"ok\":true", "\"kind\":\"governments\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "content filter cb_types", "GET",
                                    "/game/content/cb_type", "", 200,
                                    {"\"ok\":true", "\"kind\":\"cb_types\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostReadContentLastKind != "cb_types")
                    return Fail("GET /game/content/cb_type passed kind '%s'",
                                g_testHostReadContentLastKind.c_str());
                problem = CheckHttp(port, "content filter mercenaries", "GET",
                                    "/game/content/mercenary", "", 200,
                                    {"\"ok\":true", "\"kind\":\"mercenaries\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostReadContentLastKind != "mercenaries")
                    return Fail("GET /game/content/mercenary passed kind '%s'",
                                g_testHostReadContentLastKind.c_str());

                const int contentCallsBefore = g_testHostReadContentCalls;
                problem = CheckHttp(port, "content unknown kind", "GET", "/game/content/unknown",
                                    "", 400, {"{\"status\":400", "kind must be one of"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostReadContentCalls != contentCallsBefore)
                    return Fail("a refused /game/content kind reached the game thread");

                g_testHostReadContentStatus = 5;
                problem = CheckHttp(port, "content unavailable", "GET", "/game/content", "", 503,
                                    {"{\"status\":503", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostReadContentStatus = 4;
                problem = CheckHttp(port, "content buffer too small", "GET", "/game/content",
                                    "", 503, {"{\"status\":503", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostReadContentStatus = 6;
                problem = CheckHttp(port, "content invalid status", "GET", "/game/content", "",
                                    400, {"{\"status\":400", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostReadContentStatus = -1;

                SetTestHostGameStatus(0, 0, 0, 0, 1, 0, 0, 0, 0, "");
                problem = CheckHttp(port, "content any phase", "GET", "/game/content/events", "",
                                    200, {"\"ok\":true", "\"kind\":\"events\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                ClearTestHostContent();
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
            }
            {
                // GET /game/gamerules and GET /game/gamerules/{name}: the rule list and the
                // single-rule read run on the pump thread, return the selected option id/index/name
                // and every option, validate the name on the HTTP thread (400 reaches no job),
                // answer 404 for an unknown rule and 503 for an unavailable/faulted engine.
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
                ClearTestHostRules();
                TestHostRule rule;
                rule.name = "childhood_event_targets";
                rule.ruleId = 404;
                rule.title = "CHILDHOOD_TARGETS";
                rule.dlc = "The Reaper's Due";
                rule.active = true;
                rule.valueId = 405;
                rule.valueIndex = 1;
                rule.value = "realm";
                rule.valueText = "RULE_CHILDHOOD_TARGETS_REALM";
                rule.options.push_back(TestHostRuleOption{
                    "dynasty", 407, "RULE_CHILDHOOD_TARGETS_DYNASTY",
                    "RULE_CHILDHOOD_TARGETS_DYNASTY_DESC", true, true});
                rule.options.push_back(TestHostRuleOption{
                    "realm", 405, "RULE_CHILDHOOD_TARGETS_REALM",
                    "RULE_CHILDHOOD_TARGETS_REALM_DESC", true, true});
                rule.options.push_back(TestHostRuleOption{
                    "all", 406, "RULE_CHILDHOOD_TARGETS_ALL",
                    "RULE_CHILDHOOD_TARGETS_ALL_DESC", true, false});
                g_testHostRules.push_back(rule);

                problem = CheckHttp(port, "game rules list", "GET", "/game/gamerules", "", 200,
                                    {"{\"ok\":true", "\"count\":1",
                                     "\"name\":\"childhood_event_targets\"", "\"ruleId\":404",
                                     "\"title\":\"CHILDHOOD_TARGETS\"",
                                     "\"dlc\":\"The Reaper\\u0027s Due\"", "\"active\":true",
                                     "\"value\":\"realm\"", "\"valueId\":405",
                                     "\"valueIndex\":1",
                                     "\"valueText\":\"RULE_CHILDHOOD_TARGETS_REALM\"",
                                     "\"options\":[",
                                     "{\"index\":0,\"name\":\"dynasty\",\"id\":407,"
                                     "\"text\":\"RULE_CHILDHOOD_TARGETS_DYNASTY\","
                                     "\"desc\":\"RULE_CHILDHOOD_TARGETS_DYNASTY_DESC\","
                                     "\"achievements\":true,\"altStartAchievements\":true}",
                                     "{\"index\":1,\"name\":\"realm\",\"id\":405,",
                                     "{\"index\":2,\"name\":\"all\",\"id\":406,"
                                     "\"text\":\"RULE_CHILDHOOD_TARGETS_ALL\","
                                     "\"desc\":\"RULE_CHILDHOOD_TARGETS_ALL_DESC\","
                                     "\"achievements\":true,\"altStartAchievements\":false}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (pump.threadId.load() == 0 ||
                    g_testHostReadGameRulesLastThreadId != pump.threadId.load())
                    return Fail("GET /game/gamerules did not run on the pump thread");
                if (!g_testHostReadGameRulesLastNameNull)
                    return Fail("bare GET /game/gamerules passed a name filter '%s'",
                                g_testHostReadGameRulesLastName.c_str());

                g_testHostReadGameRulesGrow.base = kTestHostGrowBase;
                const int rulesGrowCallsBefore = g_testHostReadGameRulesCalls;
                problem = CheckHttp(port, "game rules grow retry", "GET", "/game/gamerules", "",
                                    200, {"{\"ok\":true", "\"name\":\"childhood_event_targets\""});
                g_testHostReadGameRulesGrow.Reset();
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostReadGameRulesCalls - rulesGrowCallsBefore != 2)
                    return Fail("game rules grow retry made %d engine calls, expected 2",
                                g_testHostReadGameRulesCalls - rulesGrowCallsBefore);

                problem = CheckHttp(port, "game rule by name", "GET",
                                    "/game/gamerules/childhood_event_targets", "", 200,
                                    {"{\"ok\":true",
                                     "\"name\":\"childhood_event_targets\"",
                                     "\"value\":\"realm\"", "\"valueIndex\":1"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostReadGameRulesLastName != "childhood_event_targets")
                    return Fail("GET /game/gamerules/childhood_event_targets passed '%s'",
                                g_testHostReadGameRulesLastName.c_str());

                problem = CheckHttp(port, "game rule query name", "GET",
                                    "/game/gamerules?name=childhood_event_targets", "", 200,
                                    {"{\"ok\":true",
                                     "\"name\":\"childhood_event_targets\"",
                                     "\"value\":\"realm\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostReadGameRulesLastName != "childhood_event_targets")
                    return Fail("GET /game/gamerules?name= passed '%s'",
                                g_testHostReadGameRulesLastName.c_str());

                problem = CheckHttp(port, "unknown game rule", "GET",
                                    "/game/gamerules/no_such_rule", "", 404,
                                    {"{\"status\":404", "no game rule named no_such_rule"});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                const int ruleCallsBefore = g_testHostReadGameRulesCalls;
                std::string longRuleName(257, 'a');
                problem = CheckHttp(port, "game rule name too long", "GET",
                                    "/game/gamerules/" + longRuleName, "", 400,
                                    {"{\"status\":400", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostReadGameRulesCalls != ruleCallsBefore)
                    return Fail("a refused /game/gamerules name reached the game thread");

                g_testHostReadGameRulesStatus = 5;
                problem = CheckHttp(port, "game rules unavailable", "GET", "/game/gamerules",
                                    "", 503, {"{\"status\":503", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostReadGameRulesStatus = 4;
                problem = CheckHttp(port, "game rules too large", "GET", "/game/gamerules",
                                    "", 503, {"{\"status\":503", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostReadGameRulesStatus = 6;
                problem = CheckHttp(port, "game rules invalid status", "GET",
                                    "/game/gamerules", "", 400, {"{\"status\":400", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostReadGameRulesStatus = -1;

                ClearTestHostRules();
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
            }
            {
                // GET /game/dlc and GET /game/dlc/{name}: the engine DLC list with active flags
                // on the pump thread, the clause aliases (Reapers, Mystics, Monks and Mystics)
                // resolving to the list's canonical name, 404 unknown, 503 unavailable.
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
                ClearTestHostDlc();
                g_testHostDlcs.push_back(TestHostDlc{"The Reaper's Due", true});
                g_testHostDlcs.push_back(TestHostDlc{"Holy Fury", false});
                g_testHostDlcs.push_back(TestHostDlc{"Monks And Mystics", false});

                problem = CheckHttp(port, "dlc list", "GET", "/game/dlc", "", 200,
                                    {"{\"ok\":true", "\"count\":3", "\"activeCount\":1",
                                     "\"dlc\":[",
                                     "{\"name\":\"The Reaper\\u0027s Due\",\"active\":true}",
                                     "{\"name\":\"Holy Fury\",\"active\":false}",
                                     "{\"name\":\"Monks And Mystics\",\"active\":false}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (pump.threadId.load() == 0 ||
                    g_testHostReadDlcLastThreadId != pump.threadId.load())
                    return Fail("GET /game/dlc did not run on the pump thread");
                if (!g_testHostReadDlcLastNameNull)
                    return Fail("bare GET /game/dlc passed a name filter '%s'",
                                g_testHostReadDlcLastName.c_str());

                g_testHostReadDlcGrow.base = kTestHostGrowBase;
                const int dlcGrowCallsBefore = g_testHostReadDlcCalls;
                problem = CheckHttp(port, "dlc grow retry", "GET", "/game/dlc", "", 200,
                                    {"{\"ok\":true", "\"count\":3", "\"activeCount\":1"});
                g_testHostReadDlcGrow.Reset();
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostReadDlcCalls - dlcGrowCallsBefore != 2)
                    return Fail("dlc grow retry made %d engine calls, expected 2",
                                g_testHostReadDlcCalls - dlcGrowCallsBefore);

                problem = CheckHttp(port, "dlc HasDlc alias", "GET", "/game/dlc/Reapers", "",
                                    200, {"{\"ok\":true", "\"name\":\"Reapers\"",
                                          "\"dlc\":\"The Reaper\\u0027s Due\"",
                                          "\"active\":true"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostReadDlcLastName != "Reapers")
                    return Fail("GET /game/dlc/Reapers passed '%s'",
                                g_testHostReadDlcLastName.c_str());

                problem = CheckHttp(port, "dlc canonical name", "GET", "/game/dlc/Holy%20Fury",
                                    "", 200, {"{\"ok\":true", "\"name\":\"Holy Fury\"",
                                              "\"dlc\":\"Holy Fury\"", "\"active\":false"});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                problem = CheckHttp(port, "dlc query name", "GET", "/game/dlc?name=Mystics", "",
                                    200, {"{\"ok\":true", "\"name\":\"Mystics\"",
                                          "\"dlc\":\"Monks And Mystics\"", "\"active\":false"});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                problem = CheckHttp(port, "unknown dlc", "GET", "/game/dlc/No%20Such%20Dlc", "",
                                    404, {"{\"status\":404", "no DLC named No Such Dlc"});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                const int dlcCallsBefore = g_testHostReadDlcCalls;
                std::string longDlcName(257, 'd');
                problem = CheckHttp(port, "dlc name too long", "GET", "/game/dlc/" + longDlcName,
                                    "", 400, {"{\"status\":400", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostReadDlcCalls != dlcCallsBefore)
                    return Fail("a refused /game/dlc name reached the game thread");

                g_testHostReadDlcStatus = 5;
                problem = CheckHttp(port, "dlc unavailable", "GET", "/game/dlc", "", 503,
                                    {"{\"status\":503", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostReadDlcStatus = 4;
                problem = CheckHttp(port, "dlc too large", "GET", "/game/dlc", "", 503,
                                    {"{\"status\":503", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostReadDlcStatus = 6;
                problem = CheckHttp(port, "dlc invalid status", "GET", "/game/dlc", "", 400,
                                    {"{\"status\":400", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostReadDlcStatus = -1;

                ClearTestHostDlc();
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
            }
            {
                // POST /game/character/{id}/play: the switch runs on the pump thread through the
                // engine play handler; the 200 player and GET /game/status agree; validation is
                // 400 on the HTTP thread, unknown id 404, wrong phase 409 and engine refusal 503.
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
                ClearTestHostPlay();
                g_testHostPlayCharacters.push_back(TestHostPlayCharacter{4242, "Ada"});
                g_testHostPlayCharacters.push_back(TestHostPlayCharacter{10, "Doge Ordelafo"});
                problem = CheckHttp(port, "play status before", "GET", "/game/status", "", 200,
                                    {"\"phase\":\"inGame\"",
                                     "\"player\":{\"id\":4242,\"name\":\"Ada\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                problem = CheckHttp(port, "play switch", "POST", "/game/character/10/play", "",
                                    200, {"{\"ok\":true",
                                          "\"player\":{\"id\":10,\"name\":\"Doge Ordelafo\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (pump.threadId.load() == 0 ||
                    g_testHostPlayLastThreadId != pump.threadId.load())
                    return Fail("POST /game/character/{id}/play did not run on the pump thread");
                if (g_testHostPlayLastId != 10 || g_testHostPlaySwitchedId != 10 ||
                    g_testHostPlayPreviousId != 4242)
                    return Fail("play switch passed id %d (last %d, switched %d, previous %d)",
                                g_testHostPlayLastId, g_testHostPlaySwitchedId,
                                g_testHostPlayPreviousId);
                // A game-thread stall right after play (the live switch's UI/map follow pass):
                // status times out and answers from the published snapshot, which the play job
                // updated, so the first read already reports the new player.
                if (!pump.Pause()) return Fail("the pump did not pause");
                problem = CheckHttp(port, "play status stall after switch", "GET",
                                    "/game/status", "", 200,
                                    {"{\"phase\":\"inGame\",\"paused\":true,\"speed\":3,"
                                     "\"date\":\"10660915\",\"player\":{\"id\":10,"
                                     "\"name\":\"Doge Ordelafo\"}}"});
                if (!pump.Resume()) return Fail("the pump did not resume");
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "play status follows", "GET", "/game/status", "", 200,
                                    {"\"phase\":\"inGame\"",
                                     "\"player\":{\"id\":10,\"name\":\"Doge Ordelafo\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                problem = CheckHttp(port, "play body ignored", "POST",
                                    "/game/character/4242/play", "{}", 200,
                                    {"\"player\":{\"id\":4242,\"name\":\"Ada\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostPlayPreviousId != 10 || g_testHostPlaySwitchedId != 4242)
                    return Fail("play with body did not switch from 10 to 4242 (previous %d "
                                "switched %d)",
                                g_testHostPlayPreviousId, g_testHostPlaySwitchedId);

                const int playCallsBefore = g_testHostPlayCalls;
                problem = CheckHttp(port, "play zero id", "POST", "/game/character/0/play", "",
                                    400, {"{\"status\":400", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "play bad id", "POST", "/game/character/abc/play", "",
                                    400, {"{\"status\":400"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "play negative id", "POST", "/game/character/-1/play",
                                    "", 400, {"{\"status\":400"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostPlayCalls != playCallsBefore)
                    return Fail("a refused /game/character/play request reached the game thread");

                problem = CheckHttp(port, "play unknown id", "POST", "/game/character/78/play",
                                    "", 404, {"{\"status\":404", "no live character with id 78"});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                g_testHostPlayStatus = 5;
                problem = CheckHttp(port, "play engine refusal", "POST",
                                    "/game/character/4242/play", "", 503,
                                    {"{\"status\":503", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostPlayStatus = 6;
                problem = CheckHttp(port, "play invalid status", "POST",
                                    "/game/character/4242/play", "", 400,
                                    {"{\"status\":400", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostPlayStatus = -1;

                const int notInGamePlayPhases[] = {1, 2, 0};
                const char* notInGamePlayNames[] = {"launcher", "mainMenu", "unknown"};
                for (int index = 0; index < 3; ++index)
                {
                    SetTestHostGameStatus(notInGamePlayPhases[index], 0, 0, 0, 1, 0, 0, 0, 0,
                                          "");
                    const std::string conflict =
                        "{\"status\":409,\"error\":\"the game is not in a loaded session (phase: " +
                        std::string(notInGamePlayNames[index]) + ")\"}";
                    problem = CheckHttp(port, "play not in game", "POST",
                                        "/game/character/10/play", "", 409, {conflict.c_str()});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                }
                ClearTestHostPlay();
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
            }
            {
                // POST /game/console {"command":"..."}: the line runs on the pump thread through
                // the console executor; the body and command validate on the HTTP thread (400
                // reaches no pump job); 200 carries ok and the engine text, an engine rejection
                // is 200 with ok:false and the engine's own message, wrong phase 409, unresolved
                // or faulted 503; the native call is made once with the full 64 KiB cap, so a
                // BufferTooSmall reply or past-cap output is 503 without a second execution.
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
                ClearTestHostConsole();

                problem = CheckHttp(port, "console gold", "POST", "/game/console",
                                    "{\"command\":\"gold 500\"}", 200,
                                    {"{\"ok\":true", "\"command\":\"gold 500\"",
                                     "\"output\":\"Added 500 gold\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (pump.threadId.load() == 0 ||
                    g_testConsoleLastThreadId != pump.threadId.load())
                    return Fail("POST /game/console did not run on the pump thread");
                if (g_testConsoleLastCommand != "gold 500")
                    return Fail("POST /game/console passed '%s'",
                                g_testConsoleLastCommand.c_str());

                problem = CheckHttp(port, "console event", "POST", "/game/console",
                                    "{\"command\":\"event percas.2\"}", 200,
                                    {"{\"ok\":true", "\"output\":\"ran event percas.2\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                problem = CheckHttp(port, "console engine rejection", "POST", "/game/console",
                                    "{\"command\":\"nonsense\"}", 200,
                                    {"{\"ok\":false", "\"command\":\"nonsense\"",
                                     "\"output\":\"Unknown command\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                const int consoleCallsBefore = g_testConsoleCalls;
                const char* badConsoleBodies[] = {
                    "",
                    "{}",
                    "{\"command\":null}",
                    "{\"command\":12}",
                    "{\"command\":true}",
                    "{\"command\":[]}",
                    "{\"command\":}",
                    "[]",
                    "{\"command\":\"\"}",
                    "{\"command\":\"   \"}",
                    "{\"command\":\"gold\\t500\"}",
                    "{\"command\":\"gold\\u00e9\"}",
                };
                for (const char* body : badConsoleBodies)
                {
                    problem = CheckHttp(port, "console invalid body", "POST", "/game/console",
                                        body, 400, {"{\"status\":400", "\"error\""});
                    if (!problem.empty())
                        return Fail("console body %s: %s", body, problem.c_str());
                }
                std::string longCommand = "{\"command\":\"";
                longCommand.append(513, 'a');
                longCommand += "\"}";
                problem = CheckHttp(port, "console long command", "POST", "/game/console",
                                    longCommand, 400, {"{\"status\":400", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testConsoleCalls != consoleCallsBefore)
                    return Fail("a refused /game/console request reached the game thread");

                const int largeCallsBefore = g_testConsoleCalls;
                g_testConsoleRequired = 20000;
                problem = CheckHttp(port, "console large output", "POST", "/game/console",
                                    "{\"command\":\"help\"}", 200,
                                    {"{\"ok\":true", "\"command\":\"help\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testConsoleLastCapacity != 65536)
                    return Fail("console did not pass the full 64 KiB buffer (capacity %d)",
                                g_testConsoleLastCapacity);
                if (g_testConsoleCalls != largeCallsBefore + 1)
                    return Fail("console large output executed the command %d times",
                                g_testConsoleCalls - largeCallsBefore);
                const int tooLargeCallsBefore = g_testConsoleCalls;
                g_testConsoleRequired = 100000;
                problem = CheckHttp(port, "console output too large", "POST", "/game/console",
                                    "{\"command\":\"help\"}", 503,
                                    {"{\"status\":503", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testConsoleCalls != tooLargeCallsBefore + 1)
                    return Fail("console output too large executed the command %d times",
                                g_testConsoleCalls - tooLargeCallsBefore);
                g_testConsoleRequired = 0;

                g_testConsoleStatus = 5;
                problem = CheckHttp(port, "console unavailable", "POST", "/game/console",
                                    "{\"command\":\"gold 500\"}", 503,
                                    {"{\"status\":503", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testConsoleStatus = 6;
                problem = CheckHttp(port, "console faulted", "POST", "/game/console",
                                    "{\"command\":\"gold 500\"}", 503,
                                    {"{\"status\":503", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testConsoleStatus = 7;
                problem = CheckHttp(port, "console invalid status", "POST", "/game/console",
                                    "{\"command\":\"gold 500\"}", 400,
                                    {"{\"status\":400", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testConsoleStatus = 8;
                const int tooSmallCallsBefore = g_testConsoleCalls;
                problem = CheckHttp(port, "console too small status", "POST", "/game/console",
                                    "{\"command\":\"gold 500\"}", 503,
                                    {"{\"status\":503", "\"error\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testConsoleCalls != tooSmallCallsBefore + 1)
                    return Fail("a BufferTooSmall reply re-invoked the console executor (%d calls)",
                                g_testConsoleCalls - tooSmallCallsBefore);
                g_testConsoleStatus = -1;

                const int notInGameConsolePhases[] = {1, 2, 0};
                const char* notInGameConsoleNames[] = {"launcher", "mainMenu", "unknown"};
                for (int index = 0; index < 3; ++index)
                {
                    SetTestHostGameStatus(notInGameConsolePhases[index], 0, 0, 0, 1, 0, 0, 0, 0,
                                          "");
                    const std::string conflict =
                        "{\"status\":409,\"error\":\"the game is not in a loaded session (phase: " +
                        std::string(notInGameConsoleNames[index]) + ")\"}";
                    problem = CheckHttp(port, "console not in game", "POST", "/game/console",
                                        "{\"command\":\"gold 500\"}", 409, {conflict.c_str()});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                }
                ClearTestHostConsole();
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
            }
            {
                // POST /game/load: the body and the path validate on the HTTP thread (400 reaches
                // no pump job); the save folder is read from the active user directory on the pump
                // thread, the file is checked on the HTTP thread (404 reaches no LoadSave), and
                // the surviving load runs on the pump thread; status reports the loaded fields.
                SetTestHostGameStatus(3, 1, 0, 1, 2, 1, 10660915, 1, 4242, "Ada");
                g_testHostLoadStatus = -1;
                const int loadCallsBefore = g_testHostLoadCalls;
                const int readCallsBefore = g_testHostReadSaveDirectoryCalls;

                problem = CheckHttp(port, "load empty body", "POST", "/game/load", "", 400,
                                    {"{\"status\":400", "request body is required"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "load invalid json", "POST", "/game/load",
                                    "{\"save\":}", 400, {"{\"status\":400", "invalid JSON body"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "load non-object json", "POST", "/game/load", "[]", 400,
                                    {"{\"status\":400"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                const char* badSaveBodies[] = {
                    "{}",
                    "{\"save\":null}",
                    "{\"save\":12}",
                    "{\"save\":true}",
                    "{\"save\":\"\"}",
                    "{\"save\":\"../autosave\"}",
                    "{\"save\":\"..\\\\autosave\"}",
                    "{\"save\":\"Autosaves/../autosave\"}",
                    "{\"save\":\"a/../b\"}",
                    "{\"save\":\"C:\\\\autosave.ck2\"}",
                    "{\"save\":\"/autosave\"}",
                    "{\"save\":\"\\\\autosave\"}",
                    "{\"save\":\"save games/../autosave\"}",
                    "{\"save\":\"save games/\"}",
                    "{\"save\":\"Auto//save\"}",
                    "{\"save\":\"autosave.ck2/\"}",
                    "{\"save\":\"x:stream\"}",
                    "{\"save\":\"autosave \"}",
                    "{\"save\":\"auto.\"}",
                    "{\"save\":\"aut\\u0001osave\"}",
                    "{\"save\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
                    "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
                    "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}",
                };
                for (const char* body : badSaveBodies)
                {
                    problem = CheckHttp(port, "load bad save", "POST", "/game/load", body, 400,
                                        {"{\"status\":400", "\"error\""});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                }
                if (g_testHostLoadCalls != loadCallsBefore ||
                    g_testHostReadSaveDirectoryCalls != readCallsBefore)
                    return Fail("a refused /game/load body reached the game thread (%d calls)",
                                g_testHostLoadCalls - loadCallsBefore);

                const char* missingBodies[] = {
                    "{\"save\":\"nosuch\"}",
                    "{\"save\":\"locked\"}",
                    "{\"save\":\"Adir\"}",
                    "{\"save\":\"Autosaves\"}",
                    "{\"save\":\"save games/missing.ck2\"}",
                    "{\"save\":\"Linked/outside\"}",
                };
                for (const char* body : missingBodies)
                {
                    problem = CheckHttp(port, "load missing save", "POST", "/game/load", body, 404,
                                        {"{\"status\":404", "no save file named"});
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                }
                if (g_testHostLoadCalls != loadCallsBefore)
                    return Fail("a 404 /game/load reached the game thread (%d calls)",
                                g_testHostLoadCalls - loadCallsBefore);

                problem = CheckHttp(port, "load missing player header 503", "POST",
                                    "/game/load", "{\"save\":\"noplayer\"}", 503,
                                    {"{\"status\":503",
                                     "does not name a saved player character"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostLoadCalls != loadCallsBefore)
                    return Fail("a save without a player header reached the game thread");
                // From inGame the load is refused fail-closed before any engine call: the engine
                // has no in-game load and the kept-idler post-restore sequence faulted at
                // 0x1402330EE, so the live session is left untouched.
                const int refuseCallsBefore = g_testHostLoadCalls;
                const int refuseArmCallsBefore = g_testHostArmCalls;
                problem = CheckHttp(port, "load inGame refused 409", "POST", "/game/load",
                                    "{\"save\":\"autosave\"}", 409,
                                    {"{\"status\":409,\"error\":\"a save cannot be loaded while a game "
                                     "session is in progress (phase: inGame): the engine has no "
                                     "in-game load; the live session is unchanged\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostLoadCalls != refuseCallsBefore + 1 ||
                    g_testHostLoadLastPath != "save games/autosave.ck2" ||
                    g_testHostLoadLastPhase != 3 ||
                    g_testHostLoadLastPlayerType != 66 ||
                    g_testHostLoadLastPlayerId != 7)
                    return Fail("the refused inGame load reached the stand-in as '%s' phase %d player %d:%d (%d calls)",
                                g_testHostLoadLastPath.c_str(), g_testHostLoadLastPhase,
                                g_testHostLoadLastPlayerType, g_testHostLoadLastPlayerId,
                                g_testHostLoadCalls - refuseCallsBefore);
                if (g_testHostArmCalls != refuseArmCallsBefore)
                    return Fail("the refused inGame load armed the frontend launch (%d calls)",
                                g_testHostArmCalls - refuseArmCallsBefore);
                if (pump.threadId.load() == 0 ||
                    g_testHostLoadLastThreadId != pump.threadId.load())
                    return Fail("game load ran on thread %lu, not the pump thread %lu",
                                static_cast<unsigned long>(g_testHostLoadLastThreadId),
                                static_cast<unsigned long>(pump.threadId.load()));
                if (g_testHostReadSaveDirectoryLastThreadId != pump.threadId.load())
                    return Fail("the active save folder was read on thread %lu, not the pump thread %lu",
                                static_cast<unsigned long>(g_testHostReadSaveDirectoryLastThreadId),
                                static_cast<unsigned long>(pump.threadId.load()));
                problem = CheckHttp(port, "load inGame status untouched", "GET", "/game/status", "", 200,
                                    {"{\"phase\":\"inGame\",\"paused\":false,\"speed\":2,"
                                     "\"date\":\"10660915\",\"player\":{\"id\":4242,\"name\":"
                                     "\"Ada\"}}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "load inGame live session still usable",
                                    "POST", "/game/event/percas/2", "", 200,
                                    {"{\"ok\":true,\"event\":\"percas.2\",\"character\":4242}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                // From mainMenu the loader half runs into the world, then the route arms the
                // frontend launch on the pump thread (ABI 171); the simulated frontend tick moves
                // the phase to inGame and the route answers 200 with status reporting the loaded
                // save's session fields.
                SetTestHostGameStatus(2, 0, 0, 0, 1, 0, 0, 0, 0, "");
                g_testHostLaunchArmed = false;
                g_testHostArmStatus = -1;
                const int armCallsBefore = g_testHostArmCalls;
                const int mainMenuLoadCallsBefore = g_testHostLoadCalls;
                problem = CheckHttp(port, "load mainMenu drives launch 200", "POST", "/game/load",
                                    "{\"save\":\"autosave\"}", 200,
                                    {"{\"ok\":true,\"save\":\"save games/autosave.ck2\","
                                     "\"phase\":\"inGame\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostLoadCalls != mainMenuLoadCallsBefore + 1 ||
                    g_testHostLoadLastPhase != 2 ||
                    g_testHostLoadLastPlayerType != 66 ||
                    g_testHostLoadLastPlayerId != 7)
                    return Fail("the mainMenu load reached the stand-in with phase %d player %d:%d (%d calls)",
                                g_testHostLoadLastPhase, g_testHostLoadLastPlayerType,
                                g_testHostLoadLastPlayerId,
                                g_testHostLoadCalls - mainMenuLoadCallsBefore);
                if (g_testHostArmCalls != armCallsBefore + 1 || g_testHostArmLastPhase != 2)
                    return Fail("the mainMenu load armed the launch %d times in phase %d",
                                g_testHostArmCalls - armCallsBefore, g_testHostArmLastPhase);
                if (g_testHostLoadDrain < 0 || g_testHostArmDrain != g_testHostLoadDrain)
                    return Fail("the mainMenu load and arm ran in different pump jobs (%d vs %d)",
                                g_testHostLoadDrain, g_testHostArmDrain);
                if (pump.threadId.load() == 0 ||
                    g_testHostArmLastThreadId != pump.threadId.load())
                    return Fail("the launch arm ran on thread %lu, not the pump thread %lu",
                                static_cast<unsigned long>(g_testHostArmLastThreadId),
                                static_cast<unsigned long>(pump.threadId.load()));
                problem = CheckHttp(port, "load mainMenu status reports loaded save", "GET",
                                    "/game/status", "", 200,
                                    {"{\"phase\":\"inGame\",\"paused\":false,\"speed\":2,"
                                     "\"date\":\"09720311\",\"player\":{\"id\":7,\"name\":"
                                     "\"Bjorn\"}}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "load mainMenu event fires on loaded player",
                                    "POST", "/game/event/percas/2", "", 200,
                                    {"{\"ok\":true,\"event\":\"percas.2\",\"character\":7}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                // A game-thread stall right after a mainMenu load answers 200 (the live
                // first-frame loading work): status times out and answers from the published
                // snapshot, which the load route's poll updated with the loaded inGame snapshot,
                // so the first read reports the loaded save, never the pre-load mainMenu state.
                SetTestHostGameStatus(2, 0, 0, 0, 1, 0, 0, 0, 0, "");
                g_testHostLaunchArmed = false;
                g_testHostArmStatus = -1;
                problem = CheckHttp(port, "load status warm mainMenu", "GET", "/game/status",
                                    "", 200, {"{\"phase\":\"mainMenu\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "load immediate status after 200", "POST",
                                    "/game/load", "{\"save\":\"autosave\"}", 200,
                                    {"{\"ok\":true,\"save\":\"save games/autosave.ck2\","
                                     "\"phase\":\"inGame\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (!pump.Pause()) return Fail("the pump did not pause");
                problem = CheckHttp(port, "load status stall after load", "GET",
                                    "/game/status", "", 200,
                                    {"{\"phase\":\"inGame\",\"paused\":false,\"speed\":2,"
                                     "\"date\":\"09720311\",\"player\":{\"id\":7,\"name\":"
                                     "\"Bjorn\"}}"});
                if (!pump.Resume()) return Fail("the pump did not resume");
                if (!problem.empty()) return Fail("%s", problem.c_str());

                // Path normalization on a successful load: a backslash subfolder and an explicit
                // "save games/" prefix reach the load word as the normalized engine path.
                SetTestHostGameStatus(2, 0, 0, 0, 1, 0, 0, 0, 0, "");
                g_testHostLaunchArmed = false;
                g_testHostArmStatus = -1;
                problem = CheckHttp(port, "load subfolder backslash", "POST", "/game/load",
                                    "{\"save\":\"Autosaves\\\\Autosave1\"}", 200,
                                    {"{\"ok\":true,\"save\":\"save games/Autosaves/Autosave1.ck2\","
                                     "\"phase\":\"inGame\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostLoadLastPath != "save games/Autosaves/Autosave1.ck2")
                    return Fail("the subfolder load reached the stand-in as '%s'",
                                g_testHostLoadLastPath.c_str());
                SetTestHostGameStatus(2, 0, 0, 0, 1, 0, 0, 0, 0, "");
                g_testHostLaunchArmed = false;
                g_testHostArmStatus = -1;
                problem = CheckHttp(port, "load save games prefix", "POST", "/game/load",
                                    "{\"save\":\"save games/autosave.ck2\"}", 200,
                                    {"{\"ok\":true,\"save\":\"save games/autosave.ck2\","
                                     "\"phase\":\"inGame\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                // Arm refusals: unavailable/fault answer 202 with launch unavailable (the world
                // holds the save, phase stays mainMenu); not-main-menu answers 409; an already
                // launching frontend still reaches inGame through the poll.
                SetTestHostGameStatus(2, 0, 0, 0, 1, 0, 0, 0, 0, "");
                g_testHostLaunchArmed = false;
                g_testHostArmStatus = 3;
                problem = CheckHttp(port, "load mainMenu launch unavailable 202", "POST",
                                    "/game/load", "{\"save\":\"autosave\"}", 202,
                                    {"{\"ok\":true,\"accepted\":true,\"save\":"
                                     "\"save games/autosave.ck2\",\"phase\":\"mainMenu\","
                                     "\"launch\":\"unavailable\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "load mainMenu unavailable status stays mainMenu",
                                    "GET", "/game/status", "", 200,
                                    {"{\"phase\":\"mainMenu\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostArmStatus = 4;
                problem = CheckHttp(port, "load mainMenu launch faulted 202", "POST",
                                    "/game/load", "{\"save\":\"autosave\"}", 202,
                                    {"{\"ok\":true,\"accepted\":true",
                                     "\"phase\":\"mainMenu\",\"launch\":\"unavailable\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostArmStatus = 2;
                problem = CheckHttp(port, "load mainMenu arm not main menu 409", "POST",
                                    "/game/load", "{\"save\":\"autosave\"}", 409,
                                    {"{\"status\":409,\"error\":\"the game is not in the main menu "
                                     "to start the loaded session\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                SetTestHostGameStatus(2, 0, 0, 0, 1, 0, 0, 0, 0, "");
                g_testHostArmStatus = 1;
                g_testHostLaunchArmed = true;
                g_testHostLaunchTicks = 1;
                problem = CheckHttp(port, "load mainMenu already launching 200", "POST",
                                    "/game/load", "{\"save\":\"autosave\"}", 200,
                                    {"{\"ok\":true,\"save\":\"save games/autosave.ck2\","
                                     "\"phase\":\"inGame\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostArmStatus = -1;
                g_testHostLaunchArmed = false;

                // A slow frontend launch that reaches inGame after the old 5 s poll window still
                // answers 200 once the status phase is inGame.
                SetTestHostGameStatus(2, 0, 0, 0, 1, 0, 0, 0, 0, "");
                g_testHostArmStatus = -1;
                g_testHostLaunchArmed = false;
                g_testHostLaunchDelayMs = static_cast<unsigned long long>(ScaleTestMs(5600));
                const auto slowLaunchStart = std::chrono::steady_clock::now();
                HttpTestResponse slowLaunch;
                if (!HttpCallTo("127.0.0.1", port, "POST", "/game/load",
                                "{\"save\":\"autosave\"}", slowLaunch, 15000))
                    return Fail("load mainMenu slow launch request failed (%s)",
                                slowLaunch.error.c_str());
                const long long slowLaunchMs =
                    std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::steady_clock::now() - slowLaunchStart)
                        .count();
                Say("[test-host] http load mainMenu slow launch: %d %s (%lld ms)\n",
                    slowLaunch.status, slowLaunch.body.c_str(), slowLaunchMs);
                if (slowLaunch.status != 200 ||
                    slowLaunch.body.find("{\"ok\":true,\"save\":\"save games/autosave.ck2\","
                                         "\"phase\":\"inGame\"}") == std::string::npos)
                    return Fail("load mainMenu slow launch answered %d %s, expected 200 inGame JSON",
                                slowLaunch.status, slowLaunch.body.c_str());
                if (slowLaunchMs <= ScaleTestMs(5000))
                    return Fail("load mainMenu slow launch reached inGame in %lld ms, inside the "
                                "old 5 s window", slowLaunchMs);
                problem = CheckHttp(port, "load mainMenu slow launch status reports loaded save",
                                    "GET", "/game/status", "", 200,
                                    {"{\"phase\":\"inGame\",\"paused\":false,\"speed\":2,"
                                     "\"date\":\"09720311\",\"player\":{\"id\":7,\"name\":"
                                     "\"Bjorn\"}}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostLaunchDelayMs = 0;

                // An armed launch whose simulated frontend tick never completes: the save is
                // loaded and the launch armed, so the wait ends with 202 launch pending (not a
                // failure) and status stays mainMenu.
                SetTestHostGameStatus(2, 0, 0, 0, 1, 0, 0, 0, 0, "");
                g_testHostArmStatus = 0;
                const auto launchWaitStart = std::chrono::steady_clock::now();
                HttpTestResponse launchPending;
                if (!HttpCallTo("127.0.0.1", port, "POST", "/game/load",
                                "{\"save\":\"autosave\"}", launchPending, 28000))
                    return Fail("load mainMenu launch pending request failed (%s)",
                                launchPending.error.c_str());
                const long long launchPendingMs =
                    std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::steady_clock::now() - launchWaitStart)
                        .count();
                Say("[test-host] http load mainMenu launch pending: %d %s (%lld ms)\n",
                    launchPending.status, launchPending.body.c_str(), launchPendingMs);
                if (launchPending.status != 202 ||
                    launchPending.body.find(
                        "{\"ok\":true,\"accepted\":true,\"save\":\"save games/autosave.ck2\","
                        "\"phase\":\"mainMenu\",\"launch\":\"pending\"}") == std::string::npos)
                    return Fail("load mainMenu launch wait answered %d %s, expected 202 pending JSON",
                                launchPending.status, launchPending.body.c_str());
                if (launchPendingMs < ScaleTestMs(15000))
                    return Fail("load mainMenu launch wait ended after only %lld ms",
                                launchPendingMs);
                problem = CheckHttp(port, "load mainMenu launch pending status stays mainMenu",
                                    "GET", "/game/status", "", 200,
                                    {"{\"phase\":\"mainMenu\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                // A slow world load that reaches inGame after the wait: the route answers 202
                // launch pending and a status poll sees the load complete in the loaded save.
                SetTestHostGameStatus(2, 0, 0, 0, 1, 0, 0, 0, 0, "");
                g_testHostArmStatus = -1;
                g_testHostLaunchArmed = false;
                g_testHostLaunchDelayMs = static_cast<unsigned long long>(ScaleTestMs(26000));
                problem = CheckHttp(port, "load mainMenu slow world load 202 pending", "POST",
                                    "/game/load", "{\"save\":\"autosave\"}", 202,
                                    {"{\"ok\":true,\"accepted\":true,\"save\":"
                                     "\"save games/autosave.ck2\",\"phase\":\"mainMenu\","
                                     "\"launch\":\"pending\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                const DWORD loadAfterWait = GetTickCount();
                bool loadedLater = false;
                while (GetTickCount() - loadAfterWait < 5000)
                {
                    HttpTestResponse lateStatus;
                    if (!HttpCallTo("127.0.0.1", port, "GET", "/game/status", "", lateStatus, 5000))
                        return Fail("load late status request failed (%s)",
                                    lateStatus.error.c_str());
                    if (lateStatus.status == 200 &&
                        lateStatus.body.find("{\"phase\":\"inGame\",\"paused\":false,\"speed\":2,"
                                             "\"date\":\"09720311\",\"player\":{\"id\":7,"
                                             "\"name\":\"Bjorn\"}}") != std::string::npos)
                    {
                        loadedLater = true;
                        break;
                    }
                    Sleep(10);
                }
                if (!loadedLater)
                    return Fail("the slow world load never reached inGame in the status poll");
                g_testHostLaunchDelayMs = 0;
                g_testHostArmStatus = -1;
                g_testHostLaunchArmed = false;

                // A modded active user directory (the game mounts <user dir>\<mod user_dirs>):
                // the active save folder replaces the base folder for file checks and loads.
                SetTestHostGameStatus(2, 0, 0, 0, 1, 0, 0, 0, 0, "");
                g_testHostLaunchArmed = false;
                g_testHostArmStatus = -1;
                g_testHostActiveSaveDirectory = moddedSaveGamesUtf8;
                const int moddedLoadCallsBefore = g_testHostLoadCalls;
                problem = CheckHttp(port, "load save under modded user_dir", "POST", "/game/load",
                                    "{\"save\":\"modsave\"}", 200,
                                    {"{\"ok\":true,\"save\":\"save games/modsave.ck2\","
                                     "\"phase\":\"inGame\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostLoadCalls != moddedLoadCallsBefore + 1 ||
                    g_testHostLoadLastPath != "save games/modsave.ck2")
                    return Fail("the modded-user_dir load reached the stand-in as '%s' (%d calls)",
                                g_testHostLoadLastPath.c_str(),
                                g_testHostLoadCalls - moddedLoadCallsBefore);
                problem = CheckHttp(port, "load base save hidden under modded user_dir", "POST",
                                    "/game/load", "{\"save\":\"autosave\"}", 404,
                                    {"{\"status\":404", "no save file named"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostLoadCalls != moddedLoadCallsBefore + 1)
                    return Fail("a 404 under the modded active folder reached LoadSave");
                g_testHostActiveSaveDirectory.clear();
                problem = CheckHttp(port, "load active save folder unresolved", "POST",
                                    "/game/load", "{\"save\":\"autosave\"}", 503,
                                    {"{\"status\":503", "active user directory did not resolve"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostLoadCalls != moddedLoadCallsBefore + 1)
                    return Fail("an unresolved active save folder reached LoadSave");
                g_testHostActiveSaveDirectory = g_testHostSaveDirectory;

                SetTestHostGameStatus(1, 0, 0, 0, 1, 0, 0, 0, 0, "");
                problem = CheckHttp(port, "load launcher", "POST", "/game/load",
                                    "{\"save\":\"autosave\"}", 409,
                                    {"{\"status\":409,\"error\":\"the game is not in a menu or a "
                                     "loaded session (phase: launcher)\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                SetTestHostGameStatus(0, 0, 0, 0, 1, 0, 0, 0, 0, "");
                problem = CheckHttp(port, "load phase unknown", "POST", "/game/load",
                                    "{\"save\":\"autosave\"}", 409,
                                    {"{\"status\":409,\"error\":\"the game is not in a menu or a "
                                     "loaded session (phase: unknown)\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                SetTestHostGameStatus(2, 0, 0, 0, 1, 0, 0, 0, 0, "");
                g_testHostLoadStatus = 4;
                problem = CheckHttp(port, "load engine unavailable", "POST", "/game/load",
                                    "{\"save\":\"autosave\"}", 503,
                                    {"{\"status\":503", "save engine is unavailable"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostLoadStatus = 5;
                problem = CheckHttp(port, "load faulted", "POST", "/game/load",
                                    "{\"save\":\"autosave\"}", 503,
                                    {"{\"status\":503", "save engine is unavailable"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostLoadStatus = -1;

                // Restore and re-warm the /game/status snapshot for the paused-pump check below.
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
                problem = CheckHttp(port, "load status restored", "GET", "/game/status", "", 200,
                                    {"{\"phase\":\"inGame\",\"paused\":true,\"speed\":3,"
                                     "\"date\":\"10660915\",\"player\":{\"id\":4242,\"name\":"
                                     "\"Ada\"}}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
            }
            {
                // POST /game/launch: the Play request is marshalled to the pump thread; the
                // stand-in derives the status from the harness phase and applies the native
                // idempotency rule (a second call while launching answers 3, never a second Play).
                g_testHostLaunchStatus = -1;
                g_testHostLaunchAccepted = false;
                g_testHostLaunchAcceptedCount = 0;
                const int launchCallsBefore = g_testHostLaunchCalls;
                SetTestHostGameStatus(1, 0, 0, 0, 0, 0, 0, 0, 0, "");
                problem = CheckHttp(port, "launch accepted", "POST", "/game/launch", "", 200,
                                    {"{\"ok\":true,\"phase\":\"launcher\",\"launch\":\"started\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostLaunchCalls != launchCallsBefore + 1 ||
                    g_testHostLaunchAcceptedCount != 1)
                    return Fail("launch accepted reached the stand-in %d times (%d accepted)",
                                g_testHostLaunchCalls - launchCallsBefore,
                                g_testHostLaunchAcceptedCount);
                if (pump.threadId.load() == 0 ||
                    g_testHostLaunchLastThreadId != pump.threadId.load())
                    return Fail("game launch ran on thread %lu, not the pump thread %lu",
                                static_cast<unsigned long>(g_testHostLaunchLastThreadId),
                                static_cast<unsigned long>(pump.threadId.load()));

                // Two rapid calls: the second is refused as already launching, no second Play.
                problem = CheckHttp(port, "launch second call 409", "POST", "/game/launch", "",
                                    409,
                                    {"{\"status\":409,\"error\":\"the launcher is already "
                                     "launching or exiting\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostLaunchCalls != launchCallsBefore + 2 ||
                    g_testHostLaunchAcceptedCount != 1)
                    return Fail("the second launch called Play again (%d accepted)",
                                g_testHostLaunchAcceptedCount);

                g_testHostLaunchAccepted = false;
                SetTestHostGameStatus(2, 0, 0, 0, 0, 0, 0, 0, 0, "");
                problem = CheckHttp(port, "launch mainMenu", "POST", "/game/launch", "", 409,
                                    {"{\"status\":409,\"error\":\"the game is already past the "
                                     "launcher\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
                problem = CheckHttp(port, "launch inGame", "POST", "/game/launch", "", 409,
                                    {"{\"status\":409,\"error\":\"the game is already past the "
                                     "launcher\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostLaunchAcceptedCount != 1)
                    return Fail("a launch past the launcher invoked Play again");

                SetTestHostGameStatus(0, 0, 0, 0, 0, 0, 0, 0, 0, "");
                problem = CheckHttp(port, "launch phase unknown", "POST", "/game/launch", "", 409,
                                    {"{\"status\":409,\"error\":\"the game is not in a launchable "
                                     "phase (phase: unknown)\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                SetTestHostGameStatus(1, 0, 0, 0, 0, 0, 0, 0, 0, "");
                g_testHostLaunchStatus = 3;
                problem = CheckHttp(port, "launch already leaving", "POST", "/game/launch", "",
                                    409,
                                    {"{\"status\":409,\"error\":\"the launcher is already "
                                     "launching or exiting\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostLaunchStatus = 4;
                problem = CheckHttp(port, "launch unavailable", "POST", "/game/launch", "", 503,
                                    {"{\"status\":503", "the launcher Play path is unavailable"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostLaunchStatus = -1;
                g_testHostLaunchAccepted = false;

                // Restore and re-warm the /game/status snapshot for the paused-pump checks below.
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
                problem = CheckHttp(port, "launch status restored", "GET", "/game/status", "", 200,
                                    {"{\"phase\":\"inGame\",\"paused\":true,\"speed\":3,"
                                     "\"date\":\"10660915\",\"player\":{\"id\":4242,\"name\":"
                                     "\"Ada\"}}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
            }
            {
                // POST /game/quit: the route arms the clean exit on the pump thread, answers 200,
                // and only after the reply is completed queues the commit job that pushes the
                // engine's SDL_QUIT event. The stand-in holds the pump after the arm so the 200
                // is observed while no commit has run; releasing the pump runs the deferred
                // commit once, as the next distinct game-thread job, and the phase is unchanged
                // (the engine's own pump sees the event later). Phase mapping and fail-closed
                // answers cover launcher, mainMenu, phase unknown and an unresolved exit entry.
                auto waitForQuitCommit = [&](int expected) -> bool {
                    DWORD start = GetTickCount();
                    while (g_testHostQuitCommitCalls < expected && GetTickCount() - start < 2000)
                        Sleep(5);
                    return g_testHostQuitCommitCalls == expected;
                };

                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
                ClearTestHostQuit();
                g_testHostHoldPumpOnArm = true;
                HttpTestResponse quitResponse;
                if (!HttpCallTo("127.0.0.1", port, "POST", "/game/quit", "", quitResponse))
                    return Fail("quit inGame request failed (%s)", quitResponse.error.c_str());
                Say("[test-host] http quit inGame: POST /game/quit -> %d %s\n", quitResponse.status,
                    quitResponse.body.c_str());
                if (quitResponse.status != 200 ||
                    quitResponse.body !=
                        "{\"ok\":true,\"phase\":\"inGame\",\"quit\":\"requested\"}")
                    return Fail("quit inGame answered %d %s", quitResponse.status,
                                quitResponse.body.c_str());
                if (g_testHostQuitArmCalls != 1 || g_testHostQuitCommitCalls != 0 ||
                    g_testHostQuitPushCalls != 0)
                    return Fail("quit armed %d committed %d pushed %d before the reply was written",
                                g_testHostQuitArmCalls, g_testHostQuitCommitCalls,
                                g_testHostQuitPushCalls);
                if (pump.threadId.load() == 0 || g_testHostQuitLastThreadId != pump.threadId.load())
                    return Fail("POST /game/quit arm did not run on the pump thread");
                g_testHostPumpHold.store(false);
                TestHostWakePump();
                if (!waitForQuitCommit(1) || g_testHostQuitPushCalls != 1)
                    return Fail("the deferred quit commit did not run once (commit %d push %d)",
                                g_testHostQuitCommitCalls, g_testHostQuitPushCalls);
                if (g_testHostQuitCommitDrain != g_testHostQuitArmDrain + 1)
                    return Fail("the quit commit was not the next separate game-thread job "
                                "(arm drain %d, commit drain %d)",
                                g_testHostQuitArmDrain, g_testHostQuitCommitDrain);
                if (g_testHostQuitLastThreadId != pump.threadId.load())
                    return Fail("the quit commit did not run on the pump thread");
                problem = CheckHttp(port, "quit status unchanged", "GET", "/game/status", "", 200,
                                    {"\"phase\":\"inGame\""});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                // Launcher and mainMenu answer 200 with their phase and still commit after the
                // reply.
                const int quitPhases[] = {1, 2};
                const char* quitPhaseNames[] = {"launcher", "mainMenu"};
                for (int index = 0; index < 2; ++index)
                {
                    SetTestHostGameStatus(quitPhases[index], 0, 0, 0, 1, 0, 0, 0, 0, "");
                    ClearTestHostQuit();
                    g_testHostHoldPumpOnArm = true;
                    if (!HttpCallTo("127.0.0.1", port, "POST", "/game/quit", "", quitResponse))
                        return Fail("quit %s request failed (%s)", quitPhaseNames[index],
                                    quitResponse.error.c_str());
                    Say("[test-host] http quit %s: POST /game/quit -> %d %s\n",
                        quitPhaseNames[index], quitResponse.status, quitResponse.body.c_str());
                    const std::string expected =
                        std::string("{\"ok\":true,\"phase\":\"") + quitPhaseNames[index] +
                        "\",\"quit\":\"requested\"}";
                    if (quitResponse.status != 200 || quitResponse.body != expected)
                        return Fail("quit %s answered %d %s", quitPhaseNames[index],
                                    quitResponse.status, quitResponse.body.c_str());
                    if (g_testHostQuitArmCalls != 1 || g_testHostQuitCommitCalls != 0)
                        return Fail("quit %s committed before the reply was written",
                                    quitPhaseNames[index]);
                    g_testHostPumpHold.store(false);
                    TestHostWakePump();
                    if (!waitForQuitCommit(1) || g_testHostQuitPushCalls != 1)
                        return Fail("quit %s deferred commit did not run", quitPhaseNames[index]);
                }

                // Phase unknown and an unresolved exit signal fail closed with 503 and no push.
                SetTestHostGameStatus(0, 0, 0, 0, 0, 0, 0, 0, 0, "");
                ClearTestHostQuit();
                problem = CheckHttp(port, "quit phase unknown", "POST", "/game/quit", "", 503,
                                    {"{\"status\":503", "the game state is unavailable"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostQuitCalls != 1 || g_testHostQuitCommitCalls != 0 ||
                    g_testHostQuitPushCalls != 0)
                    return Fail("quit phase unknown pushed an exit event");
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
                ClearTestHostQuit();
                g_testHostQuitSignalAvailable = false;
                problem = CheckHttp(port, "quit signal unavailable", "POST", "/game/quit", "",
                                    503,
                                    {"{\"status\":503",
                                     "the clean exit path is unavailable"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_testHostQuitCalls != 1 || g_testHostQuitPushCalls != 0)
                    return Fail("quit signal unavailable armed or pushed an exit event");
                ClearTestHostQuit();

                // A game-thread stall right after return-to-menu answers 200: status times out
                // and answers from the published snapshot, which the route's poll updated with
                // the mainMenu read, so the first read reports mainMenu, never the previous
                // inGame snapshot.
                ClearTestHostReturnToMenu();
                g_testHostReturnDelayTicks = 1;
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
                problem = CheckHttp(port, "return-to-menu status warm inGame", "GET",
                                    "/game/status", "", 200,
                                    {"{\"phase\":\"inGame\",\"paused\":true,\"speed\":3,"
                                     "\"date\":\"10660915\",\"player\":{\"id\":4242,\"name\":"
                                     "\"Ada\"}}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                problem = CheckHttp(port, "return-to-menu immediate status after 200", "POST",
                                    "/game/return-to-menu", "", 200,
                                    {"{\"ok\":true,\"phase\":\"mainMenu\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (!pump.Pause()) return Fail("the pump did not pause");
                problem = CheckHttp(port, "return-to-menu status stall after return", "GET",
                                    "/game/status", "", 200, {"{\"phase\":\"mainMenu\"}"});
                if (!pump.Resume()) return Fail("the pump did not resume");
                if (!problem.empty()) return Fail("%s", problem.c_str());

                // POST /game/return-to-menu: asks the engine quit-to-menu action on the pump
                // thread and answers 200 only once status reports mainMenu (the simulated idler
                // tick moves the phase after the configured ticks); the same save then loads
                // again through POST /game/load.
                ClearTestHostReturnToMenu();
                g_testHostReturnDelayTicks = 1;
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
                HttpTestResponse returnResponse;
                if (!HttpCallTo("127.0.0.1", port, "POST", "/game/return-to-menu", "",
                                returnResponse))
                    return Fail("return-to-menu request failed (%s)", returnResponse.error.c_str());
                Say("[test-host] http return-to-menu inGame: POST /game/return-to-menu -> %d %s\n",
                    returnResponse.status, returnResponse.body.c_str());
                if (returnResponse.status != 200 ||
                    returnResponse.body != "{\"ok\":true,\"phase\":\"mainMenu\"}")
                    return Fail("return-to-menu inGame answered %d %s", returnResponse.status,
                                returnResponse.body.c_str());
                if (g_testHostReturnCalls != 1 || pump.threadId.load() == 0 ||
                    g_testHostReturnLastThreadId != pump.threadId.load())
                    return Fail("return-to-menu did not call the engine entry once on the pump "
                                "thread (%d calls, thread %lu vs %lu)",
                                g_testHostReturnCalls,
                                static_cast<unsigned long>(g_testHostReturnLastThreadId),
                                static_cast<unsigned long>(pump.threadId.load()));
                problem = CheckHttp(port, "return-to-menu status mainMenu", "GET",
                                    "/game/status", "", 200, {"{\"phase\":\"mainMenu\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                // The same save loads again from the main menu reached through the route.
                g_testHostActiveSaveDirectory = g_testHostSaveDirectory;
                g_testHostLoadStatus = -1;
                g_testHostArmStatus = -1;
                g_testHostLoadLastPlayerType = -1;
                g_testHostLoadLastPlayerId = -1;
                problem = CheckHttp(port, "return-to-menu then load", "POST", "/game/load",
                                    "{\"save\":\"autosave\"}", 200,
                                    {"{\"ok\":true,\"save\":\"save games/autosave.ck2\","
                                     "\"phase\":\"inGame\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                // Phase refusals and the unavailable entry.
                SetTestHostGameStatus(2, 0, 0, 0, 1, 0, 0, 0, 0, "");
                problem = CheckHttp(port, "return-to-menu mainMenu", "POST", "/game/return-to-menu",
                                    "", 409,
                                    {"{\"status\":409,\"error\":\"the game is not in a loaded "
                                     "session (phase: mainMenu)\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                SetTestHostGameStatus(1, 0, 0, 0, 1, 0, 0, 0, 0, "");
                problem = CheckHttp(port, "return-to-menu launcher", "POST",
                                    "/game/return-to-menu", "", 409,
                                    {"{\"status\":409,\"error\":\"the game is not in a loaded "
                                     "session (phase: launcher)\"}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                SetTestHostGameStatus(0, 0, 0, 0, 0, 0, 0, 0, 0, "");
                problem = CheckHttp(port, "return-to-menu phase unknown", "POST",
                                    "/game/return-to-menu", "", 503,
                                    {"{\"status\":503", "the game state is unavailable"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
                ClearTestHostReturnToMenu();
                g_testHostReturnStatus = 4;
                problem = CheckHttp(port, "return-to-menu unavailable", "POST",
                                    "/game/return-to-menu", "", 503,
                                    {"{\"status\":503",
                                     "the return-to-menu path is unavailable"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                ClearTestHostReturnToMenu();
                ClearTestHostQuit();

                // Restore and re-warm the /game/status snapshot for the screenshot checks.
                g_testHostLaunchArmed = false;
                g_testHostArmStatus = -1;
                g_testHostLoadStatus = -1;
                SetTestHostGameStatus(3, 1, 1, 1, 3, 1, 10660915, 1, 4242, "Ada");
                problem = CheckHttp(port, "session status restored", "GET", "/game/status", "",
                                    200,
                                    {"{\"phase\":\"inGame\",\"paused\":true,\"speed\":3,"
                                     "\"date\":\"10660915\",\"player\":{\"id\":4242,\"name\":"
                                     "\"Ada\"}}"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
            }
            {
                // POST /game/screenshot: body and path validation on the HTTP thread (400 with
                // no game work queued), valid 720p/1080p/native replies, overwrite, and the
                // 409/503/500 status mapping.
                auto wideToUtf8 = [](const std::wstring& value) -> std::string {
                    if (value.empty()) return std::string();
                    char buffer[4096] = {};
                    if (WideCharToMultiByte(CP_UTF8, 0, value.c_str(), -1, buffer,
                                            static_cast<int>(sizeof(buffer)), nullptr, nullptr) <= 0)
                        return std::string();
                    return std::string(buffer);
                };
                auto jsonEscape = [](const std::string& value) -> std::string {
                    std::string out;
                    for (char c : value)
                    {
                        if (c == '\\' || c == '"') out.push_back('\\');
                        out.push_back(c);
                    }
                    return out;
                };
                auto callShot = [&](const char* label, const std::string& body, int expectedStatus,
                                    HttpTestResponse* outResponse = nullptr) -> std::string {
                    HttpTestResponse response;
                    if (!HttpCallTo("127.0.0.1", port, "POST", "/game/screenshot", body, response))
                        return std::string(label) + ": request failed (" + response.error + ")";
                    Say("[test-host] http %s: POST /game/screenshot -> %d %s\n", label,
                        response.status, response.body.c_str());
                    if (outResponse != nullptr) *outResponse = response;
                    if (response.status != expectedStatus)
                        return std::string(label) + ": status " + std::to_string(response.status) +
                               ", expected " + std::to_string(expectedStatus) + " (body: " +
                               response.body + ")";
                    if (expectedStatus >= 400 &&
                        response.body.find("\"status\":" + std::to_string(expectedStatus)) ==
                            std::string::npos)
                        return std::string(label) + ": error body is not the status JSON: " +
                               response.body;
                    if (expectedStatus >= 400 &&
                        response.body.find("\"error\":\"") == std::string::npos)
                        return std::string(label) + ": error body has no error message: " +
                               response.body;
                    return std::string();
                };

                g_testHostScreenshotPhase = 0;
                g_testHostScreenshotSubmitStatus = -1;
                g_testHostScreenshotPollStatus = -1;
                g_testHostScreenshotSourceWidth = 1920;
                g_testHostScreenshotSourceHeight = 1080;
                g_testHostActiveSaveDirectory = g_testHostSaveDirectory;
                const int submitBefore = g_testHostScreenshotSubmitCalls;
                const int pollBefore = g_testHostScreenshotPollCalls;
                const int readBefore = g_testHostReadSaveDirectoryCalls;
                const std::string saveRootUtf8 = wideToUtf8(saveRootW);
                const std::string exeDirUtf8 = wideToUtf8(ExeDirectory());

                const std::string installBody =
                    "{\"res\":\"720p\",\"path\":\"" +
                    jsonEscape(exeDirUtf8 + "\\refused.png") + "\"}";
                const std::string longBody =
                    "{\"res\":\"720p\",\"path\":\"" + std::string(520, 'a') + ".png\"}";
                const std::string badBodies[] = {
                    "",
                    "{\"res\":",
                    "[]",
                    "{}",
                    "{\"res\":\"720p\"}",
                    "{\"path\":\"a.png\"}",
                    "{\"res\":720,\"path\":\"a.png\"}",
                    "{\"res\":\"720p\",\"path\":5}",
                    "{\"res\":\"null\",\"path\":\"a.png\"}",
                    "{\"res\":\"4k\",\"path\":\"a.png\"}",
                    "{\"res\":\"720P\",\"path\":\"a.png\"}",
                    "{\"res\":\"720p\",\"path\":\"\"}",
                    "{\"res\":\"720p\",\"path\":\"shot.jpg\"}",
                    "{\"res\":\"720p\",\"path\":\"shot\"}",
                    "{\"res\":\"720p\",\"path\":\"shot.png.exe\"}",
                    "{\"res\":\"720p\",\"path\":\"../shot.png\"}",
                    "{\"res\":\"720p\",\"path\":\"..\\\\shot.png\"}",
                    "{\"res\":\"720p\",\"path\":\"a/../shot.png\"}",
                    "{\"res\":\"720p\",\"path\":\"a/./shot.png\"}",
                    "{\"res\":\"720p\",\"path\":\"a?.png\"}",
                    "{\"res\":\"720p\",\"path\":\"a*.png\"}",
                    "{\"res\":\"720p\",\"path\":\"a<b.png\"}",
                    "{\"res\":\"720p\",\"path\":\"CON.png\"}",
                    "{\"res\":\"720p\",\"path\":\"nul.png\"}",
                    "{\"res\":\"720p\",\"path\":\"a\\u0001b.png\"}",
                    "{\"res\":\"720p\",\"path\":\"C:relative.png\"}",
                    "{\"res\":\"720p\",\"path\":\"/rooted.png\"}",
                    "{\"res\":\"720p\",\"path\":\"\\\\\\\\server\\\\share\\\\shot.png\"}",
                    longBody,
                    installBody,
                };
                for (const std::string& badBody : badBodies)
                {
                    problem = callShot("screenshot bad request", badBody, 400);
                    if (!problem.empty()) return Fail("%s", problem.c_str());
                }
                if (g_testHostScreenshotSubmitCalls != submitBefore ||
                    g_testHostScreenshotPollCalls != pollBefore ||
                    g_testHostReadSaveDirectoryCalls != readBefore)
                    return Fail("a refused /game/screenshot body reached the game thread "
                                "(submit +%d, poll +%d, active dir read +%d)",
                                g_testHostScreenshotSubmitCalls - submitBefore,
                                g_testHostScreenshotPollCalls - pollBefore,
                                g_testHostReadSaveDirectoryCalls - readBefore);

                HttpTestResponse response;
                problem = callShot("screenshot 720p relative",
                                   "{\"res\":\"720p\",\"path\":\"shot720.png\"}", 200, &response);
                if (!problem.empty()) return Fail("%s", problem.c_str());
                {
                    const std::string expectedBody =
                        "{\"ok\":true,\"res\":\"720p\",\"path\":\"" +
                        jsonEscape(saveRootUtf8 + "\\Screenshots\\shot720.png") +
                        "\",\"width\":1280,\"height\":720}";
                    if (response.body != expectedBody)
                        return Fail("screenshot 720p body [%s], expected [%s]",
                                    response.body.c_str(), expectedBody.c_str());
                    if (g_testHostScreenshotLastMode != 1 ||
                        g_testHostScreenshotLastPath != "shot720.png")
                        return Fail("screenshot 720p submit reached the stand-in mode %d path '%s'",
                                    g_testHostScreenshotLastMode,
                                    g_testHostScreenshotLastPath.c_str());
                    if (g_testHostScreenshotSubmitCalls != submitBefore + 1 ||
                        g_testHostScreenshotPollCalls != pollBefore + 1 ||
                        g_testHostReadSaveDirectoryCalls != readBefore + 1)
                        return Fail("screenshot 720p calls submit +%d poll +%d active dir +%d",
                                    g_testHostScreenshotSubmitCalls - submitBefore,
                                    g_testHostScreenshotPollCalls - pollBefore,
                                    g_testHostReadSaveDirectoryCalls - readBefore);
                    if (pump.threadId.load() == 0 ||
                        g_testHostScreenshotLastSubmitThreadId != pump.threadId.load() ||
                        g_testHostScreenshotLastThreadId != pump.threadId.load())
                        return Fail("screenshot 720p did not run on the pump thread (%lu/%lu vs %lu)",
                                    static_cast<unsigned long>(g_testHostScreenshotLastSubmitThreadId),
                                    static_cast<unsigned long>(g_testHostScreenshotLastThreadId),
                                    static_cast<unsigned long>(pump.threadId.load()));
                }

                const std::wstring abs1080 = saveRootW + L"\\abs\\shot1080.png";
                g_testHostScreenshotSourceWidth = 1600;
                g_testHostScreenshotSourceHeight = 900;
                problem = callShot("screenshot 1080p absolute",
                                   "{\"res\":\"1080p\",\"path\":\"" +
                                       jsonEscape(wideToUtf8(abs1080)) + "\"}",
                                   200, &response);
                if (!problem.empty()) return Fail("%s", problem.c_str());
                {
                    const std::string expectedBody =
                        "{\"ok\":true,\"res\":\"1080p\",\"path\":\"" +
                        jsonEscape(wideToUtf8(abs1080)) + "\",\"width\":1920,\"height\":1080}";
                    if (response.body != expectedBody)
                        return Fail("screenshot 1080p body [%s], expected [%s]",
                                    response.body.c_str(), expectedBody.c_str());
                    if (g_testHostScreenshotLastMode != 2 ||
                        g_testHostScreenshotLastPath != wideToUtf8(abs1080) ||
                        g_testHostReadSaveDirectoryCalls != readBefore + 1)
                        return Fail("screenshot 1080p absolute used mode %d path '%s' (active dir reads %d)",
                                    g_testHostScreenshotLastMode,
                                    g_testHostScreenshotLastPath.c_str(),
                                    g_testHostReadSaveDirectoryCalls);
                }

                const int submitsBeforeNative = g_testHostScreenshotSubmitCalls;
                const std::wstring absNative = saveRootW + L"\\abs\\native.png";
                g_testHostScreenshotSourceWidth = 1366;
                g_testHostScreenshotSourceHeight = 768;
                const std::string nativeBody =
                    "{\"res\":\"native\",\"path\":\"" + jsonEscape(wideToUtf8(absNative)) + "\"}";
                const std::string expectedNativeBody =
                    "{\"ok\":true,\"res\":\"native\",\"path\":\"" +
                    jsonEscape(wideToUtf8(absNative)) + "\",\"width\":1366,\"height\":768}";
                problem = callShot("screenshot native absolute", nativeBody, 200, &response);
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (response.body != expectedNativeBody)
                    return Fail("screenshot native body [%s], expected [%s]",
                                response.body.c_str(), expectedNativeBody.c_str());
                if (g_testHostScreenshotLastMode != 0 ||
                    g_testHostScreenshotLastPath != wideToUtf8(absNative))
                    return Fail("screenshot native used mode %d path '%s'",
                                g_testHostScreenshotLastMode,
                                g_testHostScreenshotLastPath.c_str());
                problem = callShot("screenshot overwrite same path", nativeBody, 200, &response);
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (response.body != expectedNativeBody ||
                    g_testHostScreenshotSubmitCalls != submitsBeforeNative + 2)
                    return Fail("screenshot overwrite changed the reply or did not run again: %s",
                                response.body.c_str());

                g_testHostScreenshotSubmitStatus = 1;
                problem = callShot("screenshot busy", nativeBody, 409, &response);
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (response.body != "{\"status\":409,\"error\":\"another screenshot is in progress\"}")
                    return Fail("screenshot busy body is %s", response.body.c_str());
                g_testHostScreenshotSubmitStatus = 2;
                problem = callShot("screenshot submit invalid", nativeBody, 400);
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostScreenshotSubmitStatus = 3;
                problem = callShot("screenshot path refused", nativeBody, 400);
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostScreenshotSubmitStatus = 4;
                problem = callShot("screenshot renderer not ready", nativeBody, 503, &response);
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (response.body.find("renderer has not presented a frame yet") ==
                    std::string::npos)
                    return Fail("screenshot renderer-not-ready body is %s", response.body.c_str());
                g_testHostScreenshotSubmitStatus = 5;
                problem = callShot("screenshot device lost at submit", nativeBody, 503, &response);
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (response.body.find("renderer is lost or resetting") == std::string::npos)
                    return Fail("screenshot device-lost body is %s", response.body.c_str());
                g_testHostScreenshotSubmitStatus = -1;

                g_testHostScreenshotPollStatus = 6;
                problem = callShot("screenshot device lost while waiting", nativeBody, 503,
                                   &response);
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (response.body.find("renderer is lost or resetting") == std::string::npos)
                    return Fail("screenshot poll device-lost body is %s", response.body.c_str());
                g_testHostScreenshotPollStatus = 3;
                problem = callShot("screenshot capture failed", nativeBody, 500, &response);
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (response.body !=
                    "{\"status\":500,\"error\":\"the screenshot frame could not be captured\"}")
                    return Fail("screenshot capture-failed body is %s", response.body.c_str());
                g_testHostScreenshotPollStatus = 4;
                problem = callShot("screenshot write failed", nativeBody, 500, &response);
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (response.body !=
                    "{\"status\":500,\"error\":\"screenshot was captured but could not be written\"}")
                    return Fail("screenshot write-failed body is %s", response.body.c_str());
                g_testHostScreenshotPollStatus = 5;
                problem = callShot("screenshot poll path refused", nativeBody, 400);
                if (!problem.empty()) return Fail("%s", problem.c_str());
                g_testHostScreenshotPollStatus = -1;
                g_testHostScreenshotPhase = 0;

                const std::string savedActive = g_testHostActiveSaveDirectory;
                g_testHostActiveSaveDirectory.clear();
                problem = callShot("screenshot active user dir unresolved",
                                   "{\"res\":\"native\",\"path\":\"nouser.png\"}", 503, &response);
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (response.body.find("active user directory did not resolve") ==
                    std::string::npos)
                    return Fail("screenshot unresolved-user-dir body is %s", response.body.c_str());
                g_testHostActiveSaveDirectory = savedActive;

                // Deadline landing while the job is still polling (stand-in reports it as
                // encoding): the cancel frees the slot and the next submit succeeds.
                g_testHostScreenshotSubmitStatus = -1;
                g_testHostScreenshotPollStatus = -1;
                g_testHostScreenshotPhase = 0;
                g_testHostScreenshotJobEncoding = 0;
                g_testHostScreenshotHoldPending = 1;
                g_testHostScreenshotLastCancelStatus = -1;
                const int cancelBeforeDeadline = g_testHostScreenshotCancelCalls;
                const auto deadlineStart = std::chrono::steady_clock::now();
                problem = callShot("screenshot deadline while encoding",
                                   "{\"res\":\"native\",\"path\":\"deadline.png\"}", 503,
                                   &response);
                if (!problem.empty()) return Fail("%s", problem.c_str());
                {
                    const long long deadlineMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                                                     std::chrono::steady_clock::now() - deadlineStart)
                                                     .count();
                    Say("[test-host] http screenshot deadline: %lld ms, cancel status %d, phase %d\n",
                        deadlineMs, g_testHostScreenshotLastCancelStatus, g_testHostScreenshotPhase);
                    if (response.body.find("no frame was captured within 3 s") == std::string::npos)
                        return Fail("screenshot deadline body is %s", response.body.c_str());
                    if (deadlineMs < ScaleTestMs(2500) || deadlineMs > ScaleTestMs(6000))
                        return Fail("screenshot deadline fired after %lld ms", deadlineMs);
                    if (g_testHostScreenshotPhase != 0 ||
                        g_testHostScreenshotJobEncoding != 0 ||
                        g_testHostScreenshotLastCancelStatus != 2 ||
                        g_testHostScreenshotCancelCalls != cancelBeforeDeadline + 1)
                        return Fail("screenshot deadline cancel did not free the slot (phase %d, "
                                    "cancel status %d, cancel +%d)",
                                    g_testHostScreenshotPhase, g_testHostScreenshotLastCancelStatus,
                                    g_testHostScreenshotCancelCalls - cancelBeforeDeadline);
                }
                g_testHostScreenshotHoldPending = 0;
                problem = callShot("screenshot after deadline",
                                   "{\"res\":\"native\",\"path\":\"after-deadline.png\"}", 200,
                                   &response);
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (response.body.find("\"ok\":true") == std::string::npos)
                    return Fail("screenshot after deadline body is %s", response.body.c_str());

                // A poll-time pump stall after submit: the submit job itself holds the pump,
                // so the handler's poll wait throws GameThreadUnavailableException even when the
                // test thread loses the race to pause after submit; it abandons the slot
                // directly and the host answers 503; once the pump resumes the next submit
                // succeeds (no 409 wedge).
                g_testHostScreenshotPhase = 0;
                g_testHostScreenshotJobEncoding = 0;
                g_testHostScreenshotHoldPending = 0;
                g_testHostScreenshotSubmitStatus = -1;
                g_testHostScreenshotPollStatus = -1;
                const int submitBeforeStall = g_testHostScreenshotSubmitCalls;
                const int cancelBeforeStall = g_testHostScreenshotCancelCalls;
                g_testHostScreenshotHoldPumpOnSubmit = true;
                HttpTestResponse stallResponse;
                std::thread stalledClient([&]() {
                    HttpCallTo("127.0.0.1", port, "POST", "/game/screenshot",
                               "{\"res\":\"native\",\"path\":\"stall.png\"}", stallResponse, 9000);
                });
                stalledClient.join();
                g_testHostScreenshotHoldPumpOnSubmit = false;
                g_testHostPumpHold.store(false);
                if (!pump.Resume())
                {
                    return Fail("the pump did not resume after the screenshot poll stall");
                }
                if (g_testHostScreenshotSubmitCalls != submitBeforeStall + 1)
                {
                    return Fail("the poll-stall request did not reach submit");
                }
                Say("[test-host] http screenshot poll stall: %d %s (cancel +%d, phase %d)\n",
                    stallResponse.status, stallResponse.body.c_str(),
                    g_testHostScreenshotCancelCalls - cancelBeforeStall, g_testHostScreenshotPhase);
                if (stallResponse.status != 503 ||
                    stallResponse.body.find("\"status\":503") == std::string::npos ||
                    stallResponse.body.find("\"error\"") == std::string::npos)
                    return Fail("screenshot poll stall answered %d %s, expected 503 JSON",
                                stallResponse.status, stallResponse.body.c_str());
                if (g_testHostScreenshotPhase != 0 ||
                    g_testHostScreenshotCancelCalls < cancelBeforeStall + 1)
                    return Fail("screenshot poll stall left the slot busy (phase %d, cancel +%d)",
                                g_testHostScreenshotPhase,
                                g_testHostScreenshotCancelCalls - cancelBeforeStall);
                problem = callShot("screenshot after poll stall",
                                   "{\"res\":\"native\",\"path\":\"after-stall.png\"}", 200,
                                   &response);
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (response.body.find("\"ok\":true") == std::string::npos)
                    return Fail("screenshot after poll stall body is %s", response.body.c_str());

                // Client abort mid-poll: close the socket (RST) after submit; the next submit
                // must succeed once the abandoned job is freed.
                g_testHostScreenshotPhase = 0;
                g_testHostScreenshotJobEncoding = 0;
                g_testHostScreenshotSubmitStatus = -1;
                g_testHostScreenshotPollStatus = -1;
                g_testHostScreenshotHoldPending = 1;
                const int submitBeforeAbort = g_testHostScreenshotSubmitCalls;
                SOCKET abortSocket = INVALID_SOCKET;
                if (!ConnectWithTimeout("127.0.0.1", port, 2000, abortSocket))
                    return Fail("could not connect the client-abort socket");
                {
                    const std::string abortBody = "{\"res\":\"native\",\"path\":\"abort.png\"}";
                    const std::string abortRequest =
                        "POST /game/screenshot HTTP/1.1\r\nHost: 127.0.0.1:" +
                        std::to_string(port) +
                        "\r\nContent-Type: application/json\r\nContent-Length: " +
                        std::to_string(abortBody.size()) + "\r\nConnection: close\r\n\r\n" +
                        abortBody;
                    send(abortSocket, abortRequest.data(),
                         static_cast<int>(abortRequest.size()), 0);
                }
                const DWORD abortWait = GetTickCount();
                while (g_testHostScreenshotSubmitCalls == submitBeforeAbort &&
                       GetTickCount() - abortWait < 3000)
                {
                    Sleep(0);
                }
                if (g_testHostScreenshotSubmitCalls != submitBeforeAbort + 1)
                {
                    closesocket(abortSocket);
                    g_testHostScreenshotHoldPending = 0;
                    return Fail("the client-abort request did not reach submit");
                }
                {
                    linger reset{1, 0};
                    setsockopt(abortSocket, SOL_SOCKET, SO_LINGER,
                               reinterpret_cast<const char*>(&reset), sizeof(reset));
                    closesocket(abortSocket);
                }
                const DWORD abortRelease = GetTickCount();
                while (g_testHostScreenshotPhase == 1 && GetTickCount() - abortRelease < 5000)
                    Sleep(10);
                g_testHostScreenshotHoldPending = 0;
                Say("[test-host] http screenshot client abort: slot phase %d after %lu ms\n",
                    g_testHostScreenshotPhase,
                    static_cast<unsigned long>(GetTickCount() - abortRelease));
                if (g_testHostScreenshotPhase != 0)
                    return Fail("client abort left the screenshot slot busy");
                Sleep(30);
                problem = callShot("screenshot after client abort",
                                   "{\"res\":\"native\",\"path\":\"after-abort.png\"}", 200,
                                   &response);
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (response.body.find("\"ok\":true") == std::string::npos)
                    return Fail("screenshot after client abort body is %s", response.body.c_str());
                Say("[test-host] http screenshot: 720p/1080p/native, overwrite and every status mapped\n");
            }
            int firstWorkThread = 0;
            for (int pass = 0; pass < 2; ++pass)
            {
                HttpTestResponse response;
                if (!HttpCallTo("127.0.0.1", port, "GET", "/httptest/dispatch/thread", "", response))
                    return Fail("dispatch thread request failed (%s)", response.error.c_str());
                Say("[test-host] http dispatch thread[%d]: %d %s\n", pass, response.status,
                    response.body.c_str());
                if (response.status != 200)
                    return Fail("dispatch thread answered %d: %s", response.status,
                                response.body.c_str());
                bool foundHandler = false;
                bool foundWork = false;
                bool foundNested = false;
                int handlerThread = JsonIntField(response.body, "handlerThreadId", &foundHandler);
                int workThread = JsonIntField(response.body, "workThreadId", &foundWork);
                int nestedThread = JsonIntField(response.body, "nestedThreadId", &foundNested);
                if (!foundHandler || !foundWork || !foundNested)
                    return Fail("dispatch thread body is missing thread ids: %s",
                                response.body.c_str());
                if (handlerThread == workThread)
                    return Fail("game-thread work ran on the HTTP handler thread: %s",
                                response.body.c_str());
                if (nestedThread != workThread)
                    return Fail("re-entrant OnGameThread did not run inline on the game thread: %s",
                                response.body.c_str());
                if (response.body.find("\"handlerOnGameThread\":false") == std::string::npos ||
                    response.body.find("\"workOnGameThread\":true") == std::string::npos ||
                    response.body.find("\"nestedCompleted\":true") == std::string::npos)
                    return Fail("dispatch thread flags are wrong: %s", response.body.c_str());
                if (pass == 0)
                    firstWorkThread = workThread;
                else if (workThread != firstWorkThread)
                    return Fail("game-thread work ran on a different thread than the pump thread");
            }

            {
                const int pushesBefore = g_characterScopePushCalls;
                const int popsBefore = g_characterScopePopCalls;
                g_characterScopeLastCharacter = nullptr;
                g_characterScopeLastMod.clear();
                g_characterScopeLastPushToken = nullptr;
                g_characterScopeLastPopToken = nullptr;
                problem = CheckHttp(port, "scope on game thread", "GET", "/httptest/scope", "",
                                    200,
                                    {"\"id\":4242", "\"valid\":true", "\"ran\":true"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_characterScopePushCalls != pushesBefore + 1 ||
                    g_characterScopePopCalls != popsBefore + 1 ||
                    g_characterScopeLastCharacter == nullptr ||
                    g_characterScopeLastMod != "httptest" ||
                    g_characterScopeLastPushToken == nullptr ||
                    g_characterScopeLastPushToken != g_characterScopeLastPopToken)
                {
                    return Fail("scope route did not open and close one attributed scope: pushes "
                                "%d pops %d mod '%s'",
                                g_characterScopePushCalls - pushesBefore,
                                g_characterScopePopCalls - popsBefore,
                                g_characterScopeLastMod.c_str());
                }

                const int offThreadPushes = g_characterScopePushCalls;
                problem = CheckHttp(port, "scope off game thread refused", "GET",
                                    "/httptest/scope-offthread", "", 200,
                                    {"\"id\":4242", "\"valid\":true", "\"ran\":false"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (g_characterScopePushCalls != offThreadPushes)
                    return Fail("off-thread InScope still called the native scope entry");
                if (CountLogLinesContaining("Character.InScope refused: not on the game thread") !=
                    1)
                {
                    return Fail("off-thread InScope did not write its one refusal line");
                }
            }

            problem = CheckHttp(port, "dispatch POST body", "POST",
                                "/httptest/dispatch/echo/blue",
                                "{\"value\":\"abc\",\"count\":2}", 200,
                                {"\"tag\":\"blue\"", "\"value\":\"abc\"", "\"count\":2"});
            if (!problem.empty()) return Fail("%s", problem.c_str());
            problem = CheckHttp(port, "dispatch exception", "GET",
                                "/httptest/dispatch/throws", "", 200,
                                {"\"caught\":\"dispatch fixture throws\""});
            if (!problem.empty()) return Fail("%s", problem.c_str());

            // Pause the pump so the queued work cannot run: the handler must answer 503 JSON promptly.
            // Status keeps answering from the last snapshot, not the changed stand-in state.
            SetTestHostGameStatus(1, 0, 0, 0, 0, 0, 0, 0, 0, "");
            if (!pump.Pause()) return Fail("the pump did not pause");
            {
                HttpTestResponse stale;
                if (!HttpCallTo("127.0.0.1", port, "GET", "/game/status", "", stale))
                    return Fail("status with a paused pump failed (%s)", stale.error.c_str());
                Say("[test-host] http status paused pump: %d %s\n", stale.status,
                    stale.body.c_str());
                const char* expected =
                    "{\"phase\":\"inGame\",\"paused\":true,\"speed\":3,\"date\":\"10660915\","
                    "\"player\":{\"id\":4242,\"name\":\"Ada\"}}";
                if (stale.status != 200 || stale.body != expected)
                    return Fail("status with a paused pump answered %d %s, expected the last "
                                "snapshot %s",
                                stale.status, stale.body.c_str(), expected);
            }
            {
                // The event fire awaits its pump job: a paused pump answers 503 JSON.
                const auto eventStart = std::chrono::steady_clock::now();
                HttpTestResponse eventPaused;
                if (!HttpCallTo("127.0.0.1", port, "POST", "/game/event/percas/2", "",
                                eventPaused, 9000))
                    return Fail("event fire with a paused pump failed (%s)",
                                eventPaused.error.c_str());
                const long long eventMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                                              std::chrono::steady_clock::now() - eventStart)
                                              .count();
                Say("[test-host] http event paused pump: %d %s (%lld ms)\n", eventPaused.status,
                    eventPaused.body.c_str(), eventMs);
                if (eventPaused.status != 503 ||
                    eventPaused.body.find("\"status\":503") == std::string::npos ||
                    eventPaused.body.find("\"error\"") == std::string::npos)
                    return Fail("event fire with a paused pump answered %d %s, expected 503 JSON",
                                eventPaused.status, eventPaused.body.c_str());
            }
            {
                // A game-time write waits for its pump job the same way.
                HttpTestResponse timePaused;
                if (!HttpCallTo("127.0.0.1", port, "POST", "/game/time", "{\"pause\":true}",
                                timePaused, 9000))
                    return Fail("game time with a paused pump failed (%s)",
                                timePaused.error.c_str());
                Say("[test-host] http time paused pump: %d %s\n", timePaused.status,
                    timePaused.body.c_str());
                if (timePaused.status != 503 ||
                    timePaused.body.find("\"status\":503") == std::string::npos ||
                    timePaused.body.find("\"error\"") == std::string::npos)
                    return Fail("game time with a paused pump answered %d %s, expected 503 JSON",
                                timePaused.status, timePaused.body.c_str());
            }
            {
                // A game load waits for the pump the same way: the active save folder read is a
                // game-thread job, so with the pump paused it times out in the dispatcher.
                HttpTestResponse loadPaused;
                if (!HttpCallTo("127.0.0.1", port, "POST", "/game/load",
                                "{\"save\":\"autosave\"}", loadPaused, 9000))
                    return Fail("game load with a paused pump failed (%s)",
                                loadPaused.error.c_str());
                Say("[test-host] http load paused pump: %d %s\n", loadPaused.status,
                    loadPaused.body.c_str());
                if (loadPaused.status != 503 ||
                    loadPaused.body.find("\"status\":503") == std::string::npos ||
                    loadPaused.body.find("\"error\"") == std::string::npos)
                    return Fail("game load with a paused pump answered %d %s, expected 503 JSON",
                                loadPaused.status, loadPaused.body.c_str());
            }
            {
                // A launch with a paused pump waits for the game thread the same way.
                HttpTestResponse launchPaused;
                if (!HttpCallTo("127.0.0.1", port, "POST", "/game/launch", "", launchPaused, 9000))
                    return Fail("game launch with a paused pump failed (%s)",
                                launchPaused.error.c_str());
                Say("[test-host] http launch paused pump: %d %s\n", launchPaused.status,
                    launchPaused.body.c_str());
                if (launchPaused.status != 503 ||
                    launchPaused.body.find("\"status\":503") == std::string::npos ||
                    launchPaused.body.find("\"error\"") == std::string::npos)
                    return Fail("game launch with a paused pump answered %d %s, expected 503 JSON",
                                launchPaused.status, launchPaused.body.c_str());
            }
            {
                // A screenshot with a paused pump waits for the game thread the same way: the
                // active user directory read is a game-thread job and times out in the dispatcher.
                const auto shotStart = std::chrono::steady_clock::now();
                HttpTestResponse shotPaused;
                if (!HttpCallTo("127.0.0.1", port, "POST", "/game/screenshot",
                                "{\"res\":\"native\",\"path\":\"paused.png\"}", shotPaused, 9000))
                    return Fail("screenshot with a paused pump failed (%s)",
                                shotPaused.error.c_str());
                const long long shotMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                                             std::chrono::steady_clock::now() - shotStart)
                                             .count();
                Say("[test-host] http screenshot paused pump: %d %s (%lld ms)\n", shotPaused.status,
                    shotPaused.body.c_str(), shotMs);
                if (shotPaused.status != 503 ||
                    shotPaused.body.find("\"status\":503") == std::string::npos ||
                    shotPaused.body.find("\"error\"") == std::string::npos)
                    return Fail("screenshot with a paused pump answered %d %s, expected 503 JSON",
                                shotPaused.status, shotPaused.body.c_str());
                if (shotMs > 3000)
                    return Fail("screenshot paused-pump 503 blocked the HTTP thread for %lld ms",
                                shotMs);
            }
            {
                // Active events and choice wait for the game thread the same way.
                HttpTestResponse activePaused;
                if (!HttpCallTo("127.0.0.1", port, "GET", "/game/events/active", "",
                                activePaused, 9000))
                    return Fail("active events with a paused pump failed (%s)",
                                activePaused.error.c_str());
                Say("[test-host] http active events paused pump: %d %s\n", activePaused.status,
                    activePaused.body.c_str());
                if (activePaused.status != 503 ||
                    activePaused.body.find("\"status\":503") == std::string::npos ||
                    activePaused.body.find("\"error\"") == std::string::npos)
                    return Fail("active events with a paused pump answered %d %s, expected 503 JSON",
                                activePaused.status, activePaused.body.c_str());
                HttpTestResponse choicePaused;
                if (!HttpCallTo("127.0.0.1", port, "POST", "/game/events/choice",
                                "{\"event\":\"ev-a1\",\"option\":0}", choicePaused, 9000))
                    return Fail("choice with a paused pump failed (%s)",
                                choicePaused.error.c_str());
                Say("[test-host] http choice paused pump: %d %s\n", choicePaused.status,
                    choicePaused.body.c_str());
                if (choicePaused.status != 503 ||
                    choicePaused.body.find("\"status\":503") == std::string::npos ||
                    choicePaused.body.find("\"error\"") == std::string::npos)
                    return Fail("choice with a paused pump answered %d %s, expected 503 JSON",
                                choicePaused.status, choicePaused.body.c_str());
            }
            auto started = std::chrono::steady_clock::now();
            HttpTestResponse timeoutResponse;
            if (!HttpCallTo("127.0.0.1", port, "GET", "/httptest/dispatch/timeout", "",
                            timeoutResponse))
                return Fail("dispatch timeout request failed (%s)",
                            timeoutResponse.error.c_str());
            long long elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                                      std::chrono::steady_clock::now() - started)
                                      .count();
            Say("[test-host] http dispatch timeout: %d %s (%lld ms)\n", timeoutResponse.status,
                timeoutResponse.body.c_str(), elapsedMs);
            if (timeoutResponse.status != 503)
                return Fail("dispatch timeout answered %d, expected 503: %s",
                            timeoutResponse.status, timeoutResponse.body.c_str());
            if (timeoutResponse.body.find("\"status\":503") == std::string::npos ||
                timeoutResponse.body.find("\"error\"") == std::string::npos)
                return Fail("dispatch timeout body is not the 503 JSON error: %s",
                            timeoutResponse.body.c_str());
            if (elapsedMs > 3000)
                return Fail("dispatch timeout blocked the HTTP thread for %lld ms", elapsedMs);

            if (!pump.Resume()) return Fail("the pump did not resume after the pause checks");
            problem = CheckHttp(port, "dispatch after timeout", "GET",
                                "/httptest/dispatch/thread", "", 200,
                                {"\"workOnGameThread\":true"});
            if (!problem.empty()) return Fail("%s", problem.c_str());
            problem = CheckHttp(port, "status resumes after pause", "GET", "/game/status", "", 200,
                                {"{\"phase\":\"launcher\"}"});
            if (!problem.empty()) return Fail("%s", problem.c_str());
            problem = CheckHttp(port, "dispatch abandoned work never ran", "GET",
                                "/httptest/dispatch/counter", "", 200,
                                {"\"timedOutWorkRuns\":0"});
            if (!problem.empty()) return Fail("%s", problem.c_str());

            // An uncaught exception from game-thread work is caught by the pump callback, faults the
            // awaiting handler, and becomes 500 JSON; the pump thread and process survive.
            problem = CheckHttp(port, "uncaught pump work throws", "GET",
                                "/httptest/dispatch/throw-uncaught", "", 500,
                                {"\"status\":500", "\"error\":\"internal server error\""});
            if (!problem.empty()) return Fail("%s", problem.c_str());
            int uncaughtLines =
                CountLogLinesContaining("HTTP route GET /httptest/dispatch/throw-uncaught threw");
            if (uncaughtLines != 1)
                return Fail("uncaught pump work logged %d line(s), expected one", uncaughtLines);
            std::string uncaughtLine =
                FirstLogLineContaining("HTTP route GET /httptest/dispatch/throw-uncaught threw");
            Say("[test-host] http pump work throw line: %s\n", uncaughtLine.c_str());
            if (uncaughtLine.find("InvalidOperationException: pump work fixture throws") ==
                std::string::npos)
                return Fail("pump work throw line does not name the exception: %s",
                            uncaughtLine.c_str());
            problem = CheckHttp(port, "dispatch survives pump work throw", "GET",
                                "/httptest/dispatch/thread", "", 200,
                                {"\"workOnGameThread\":true"});
            if (!problem.empty()) return Fail("%s", problem.c_str());
            problem = CheckHttp(port, "alive after pump work throw", "GET", "/game/ping", "", 200,
                                {"\"ok\":true"});
            if (!problem.empty()) return Fail("%s", problem.c_str());

            // Concurrent requests: parallel handlers touch shared mod state and the game-thread
            // dispatcher; a late route registration from a handler thread is refused while they run.
            {
                constexpr int kWorkers = 12;
                constexpr int kPerWorker = 8;
                struct WorkerResult
                {
                    std::vector<int> counterValues;
                    std::vector<int> gameValues;
                    std::string error;
                };
                std::vector<WorkerResult> results(kWorkers);
                std::vector<std::thread> workers;
                workers.reserve(kWorkers);
                for (int worker = 0; worker < kWorkers; ++worker)
                {
                    workers.emplace_back([&, worker]() {
                        WorkerResult& result = results[worker];
                        for (int index = 0; index < kPerWorker; ++index)
                        {
                            HttpTestResponse counterResponse;
                            if (!HttpCallTo("127.0.0.1", port, "GET",
                                            "/httptest/concurrent/counter", "", counterResponse,
                                            8000))
                            {
                                result.error = "counter request failed: " +
                                               counterResponse.error;
                                return;
                            }
                            if (counterResponse.status != 200)
                            {
                                result.error = "counter status " +
                                               std::to_string(counterResponse.status) + ": " +
                                               counterResponse.body;
                                return;
                            }
                            bool foundCounter = false;
                            int counterValue =
                                JsonIntField(counterResponse.body, "value", &foundCounter);
                            if (!foundCounter)
                            {
                                result.error = "counter body has no value: " +
                                               counterResponse.body;
                                return;
                            }
                            result.counterValues.push_back(counterValue);

                            HttpTestResponse gameResponse;
                            if (!HttpCallTo("127.0.0.1", port, "GET",
                                            "/httptest/concurrent/game", "", gameResponse, 8000))
                            {
                                result.error = "game request failed: " + gameResponse.error;
                                return;
                            }
                            if (gameResponse.status != 200)
                            {
                                result.error = "game status " +
                                               std::to_string(gameResponse.status) + ": " +
                                               gameResponse.body;
                                return;
                            }
                            if (gameResponse.body.find("\"onGameThread\":true") ==
                                std::string::npos)
                            {
                                result.error = "game work did not report the game thread: " +
                                               gameResponse.body;
                                return;
                            }
                            bool foundGame = false;
                            int gameValue = JsonIntField(gameResponse.body, "value", &foundGame);
                            if (!foundGame)
                            {
                                result.error = "game body has no value: " + gameResponse.body;
                                return;
                            }
                            result.gameValues.push_back(gameValue);
                        }
                    });
                }

                HttpTestResponse lateResponse;
                bool lateOk = HttpCallTo("127.0.0.1", port, "GET", "/httptest/registration/late",
                                         "", lateResponse, 8000);
                for (std::thread& worker : workers) worker.join();
                if (!lateOk)
                    return Fail("late registration request failed (%s)",
                                lateResponse.error.c_str());
                if (lateResponse.status != 200 ||
                    lateResponse.body.find("\"registered\":false") == std::string::npos)
                    return Fail("late route registration from a handler answered %d %s",
                                lateResponse.status, lateResponse.body.c_str());

                const int expectedCount = kWorkers * kPerWorker;
                std::vector<int> allCounters;
                std::vector<int> allGames;
                allCounters.reserve(expectedCount);
                allGames.reserve(expectedCount);
                for (int worker = 0; worker < kWorkers; ++worker)
                {
                    if (!results[worker].error.empty())
                        return Fail("concurrent request[%d]: %s", worker,
                                    results[worker].error.c_str());
                    allCounters.insert(allCounters.end(), results[worker].counterValues.begin(),
                                       results[worker].counterValues.end());
                    allGames.insert(allGames.end(), results[worker].gameValues.begin(),
                                    results[worker].gameValues.end());
                }
                auto verifyValues = [&](const std::vector<int>& values, const char* label,
                                        std::string& out) {
                    if (static_cast<int>(values.size()) != expectedCount)
                    {
                        out = std::string(label) + " returned " +
                              std::to_string(values.size()) + " value(s), expected " +
                              std::to_string(expectedCount);
                        return;
                    }
                    std::vector<int> seen(expectedCount + 1, 0);
                    for (int value : values)
                    {
                        if (value < 1 || value > expectedCount)
                        {
                            out = std::string(label) + " value out of range: " +
                                  std::to_string(value);
                            return;
                        }
                        if (++seen[value] != 1)
                        {
                            out = std::string(label) + " repeated value: " +
                                  std::to_string(value);
                            return;
                        }
                    }
                };
                std::string counterProblem;
                verifyValues(allCounters, "concurrent counter", counterProblem);
                if (!counterProblem.empty()) return Fail("%s", counterProblem.c_str());
                std::string gameProblem;
                verifyValues(allGames, "concurrent game", gameProblem);
                if (!gameProblem.empty()) return Fail("%s", gameProblem.c_str());
                Say("[test-host] http concurrent: %d worker(s) x %d request(s) x 2 routes, "
                    "counter and game values unique 1..%d\n",
                    kWorkers, kPerWorker, expectedCount);

                int lateLines = CountLogLinesContaining(
                    "route 'GET /httptest/registration/dynamic' registered outside a mod's "
                    "Configure - refused");
                if (lateLines != 1)
                    return Fail("late route registration logged %d line(s), expected one",
                                lateLines);
                std::string lateLine = FirstLogLineContaining(
                    "route 'GET /httptest/registration/dynamic' registered outside a mod's "
                    "Configure - refused");
                Say("[test-host] http late registration line: %s\n", lateLine.c_str());
                problem = CheckHttp(port, "refused route not registered", "GET",
                                    "/httptest/registration/dynamic", "", 404,
                                    {"\"status\":404"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
            }
            pump.Stop();
        }

        // Bind is loopback-only: every up, non-loopback IPv4 address on this machine must refuse.
        ULONG adapterBytes = 15000;
        std::vector<unsigned char> adapterBuffer(adapterBytes);
        ULONG adapterResult = GetAdaptersAddresses(
            AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER,
            nullptr, reinterpret_cast<PIP_ADAPTER_ADDRESSES>(adapterBuffer.data()), &adapterBytes);
        if (adapterResult == ERROR_BUFFER_OVERFLOW)
        {
            adapterBuffer.resize(adapterBytes);
            adapterResult = GetAdaptersAddresses(
                AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER,
                nullptr, reinterpret_cast<PIP_ADAPTER_ADDRESSES>(adapterBuffer.data()), &adapterBytes);
        }
        if (adapterResult != NO_ERROR)
            return Fail("GetAdaptersAddresses failed (%lu)", adapterResult);
        int nonLoopbackProbed = 0;
        for (PIP_ADAPTER_ADDRESSES adapter =
                 reinterpret_cast<PIP_ADAPTER_ADDRESSES>(adapterBuffer.data());
             adapter != nullptr; adapter = adapter->Next)
        {
            if (adapter->OperStatus != IfOperStatusUp) continue;
            for (PIP_ADAPTER_UNICAST_ADDRESS unicast = adapter->FirstUnicastAddress;
                 unicast != nullptr; unicast = unicast->Next)
            {
                if (unicast->Address.lpSockaddr == nullptr ||
                    unicast->Address.lpSockaddr->sa_family != AF_INET)
                    continue;
                auto* ipv4 = reinterpret_cast<sockaddr_in*>(unicast->Address.lpSockaddr);
                char text[INET_ADDRSTRLEN] = {};
                inet_ntop(AF_INET, &ipv4->sin_addr, text, sizeof(text));
                if (std::strncmp(text, "127.", 4) == 0) continue;
                ++nonLoopbackProbed;
                SOCKET socketHandle = INVALID_SOCKET;
                if (ConnectWithTimeout(text, port, 400, socketHandle))
                {
                    closesocket(socketHandle);
                    return Fail("the HTTP listener accepted a connection on non-loopback %s:%d",
                                text, port);
                }
            }
        }
        if (nonLoopbackProbed == 0)
            return Fail("no up non-loopback IPv4 address exists to prove the loopback-only bind");
        Say("[test-host] http loopback-only: %d non-loopback IPv4 address(es) refused the connection\n",
            nonLoopbackProbed);

        if (lockedSaveFile != INVALID_HANDLE_VALUE) CloseHandle(lockedSaveFile);
        if (!uiJunctionW.empty()) RemoveDirectoryW(uiJunctionW.c_str());
        if (!modAssetJunctionW.empty()) RemoveDirectoryW(modAssetJunctionW.c_str());
        if (!gameAssetJunctionW.empty()) RemoveDirectoryW(gameAssetJunctionW.c_str());
        if (!uiRootW.empty()) DeleteFileW((uiRootW + L"\\runtime.txt").c_str());
        if (!uiOutsideW.empty())
        {
            DeleteFileW((uiOutsideW + L"\\secret.txt").c_str());
            RemoveDirectoryW(uiOutsideW.c_str());
        }
        if (!gameRootW.empty())
        {
            const std::wstring removeGame = L"cmd.exe /c rmdir /s /q \"" + gameRootW + L"\"";
            _wsystem(removeGame.c_str());
        }
        if (!assetOutsideW.empty())
        {
            const std::wstring removeOutside =
                L"cmd.exe /c rmdir /s /q \"" + assetOutsideW + L"\"";
            _wsystem(removeOutside.c_str());
        }
        if (!saveRootW.empty())
        {
            const std::wstring removeCache =
                L"cmd.exe /c rmdir /s /q \"" + saveRootW + L"\\ck2net\"";
            _wsystem(removeCache.c_str());
            DeleteFileW((saveRootW + L"\\localisation\\useronly.txt").c_str());
            RemoveDirectoryW((saveRootW + L"\\localisation").c_str());
        }
        if (!saveRootW.empty())
        {
            const std::wstring outsideFolder = saveRootW + L"\\outside";
            RemoveDirectoryW((saveGamesW + L"\\Linked").c_str());
            DeleteFileW((saveGamesW + L"\\autosave.ck2").c_str());
            DeleteFileW((saveGamesW + L"\\noplayer.ck2").c_str());
            DeleteFileW((autosavesW + L"\\Autosave1.ck2").c_str());
            DeleteFileW((saveGamesW + L"\\locked.ck2").c_str());
            RemoveDirectoryW((saveGamesW + L"\\Adir.ck2").c_str());
            RemoveDirectoryW(autosavesW.c_str());
            RemoveDirectoryW(saveGamesW.c_str());
            DeleteFileW((outsideFolder + L"\\outside.ck2").c_str());
            RemoveDirectoryW(outsideFolder.c_str());
            RemoveDirectoryW(saveRootW.c_str());
        }

        CloseCachedHttpConnection();
        int stopResult = shutdown();
        Say("[test-host] host: Ck2NetHost_Shutdown -> %d\n", stopResult);
        if (stopResult != 0)
            return Fail("Ck2NetHost_Shutdown answered %d", stopResult);
        SOCKET afterStop = INVALID_SOCKET;
        if (ConnectWithTimeout("127.0.0.1", port, 500, afterStop))
        {
            closesocket(afterStop);
            return Fail("the HTTP listener still accepted connections after shutdown");
        }
        SOCKET rebind = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (rebind == INVALID_SOCKET)
            return Fail("socket() failed after shutdown (%d)", WSAGetLastError());
        sockaddr_in rebindAddress{};
        rebindAddress.sin_family = AF_INET;
        rebindAddress.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        rebindAddress.sin_port = htons(static_cast<u_short>(port));
        int rebindResult = bind(rebind, reinterpret_cast<sockaddr*>(&rebindAddress), sizeof(rebindAddress));
        closesocket(rebind);
        if (rebindResult != 0)
            return Fail("could not rebind 127.0.0.1:%d after shutdown (%d)", port, WSAGetLastError());
        if (!LogHasLineContaining("HTTP API stopped on http://127.0.0.1:"))
            return Fail("no HTTP API stopped log line was written");

        runtime.close(runtime.context);
        FreeLibrary(runtime.hostfxrModule);
        Say("[test-host] HTTP CHECKS PASSED\n");
        return 0;
    }

    template <typename T>
    T UiExport(HMODULE module, const char* name)
    {
        return reinterpret_cast<T>(GetProcAddress(module, name));
    }

    struct UiStandinControl
    {
        HMODULE module = nullptr;
        void (__cdecl* reset)(uint32_t, int32_t, int32_t) = nullptr;
        uint32_t (__cdecl* availability)(void) = nullptr;
        int (__cdecl* commandCount)(void) = nullptr;
        int (__cdecl* command)(int, char*, int) = nullptr;
        int (__cdecl* viewCount)(void) = nullptr;
        int (__cdecl* findView)(const char*, const char*) = nullptr;
        uint64_t (__cdecl* viewDocument)(int) = nullptr;
        void (__cdecl* fireAvailability)(uint32_t, const char*) = nullptr;
        void (__cdecl* fireClientArea)(int32_t, int32_t) = nullptr;
        void (__cdecl* fireShown)(int, uint64_t) = nullptr;
        void (__cdecl* fireReady)(int, uint64_t) = nullptr;
        void (__cdecl* fireMessage)(int, uint64_t, const char*, const char*) = nullptr;
        void (__cdecl* fireClosed)(int, uint64_t, uint32_t) = nullptr;
        void (__cdecl* fireFailed)(int, uint64_t, const char*) = nullptr;
        void (__cdecl* fireKeyboard)(int, uint64_t, uint8_t) = nullptr;
        void (__cdecl* fireGeometry)(int, uint64_t, int32_t, int32_t, int32_t, int32_t,
                                     uint32_t) = nullptr;
        void (__cdecl* setHoldLock)(uint8_t) = nullptr;

        bool Load(const std::wstring& path)
        {
            module = LoadLibraryW(path.c_str());
            if (module == nullptr) return false;
            reset = UiExport<void (__cdecl*)(uint32_t, int32_t, int32_t)>(
                module, "ck2ui_standin_reset");
            availability = UiExport<uint32_t (__cdecl*)()>(module, "ck2ui_standin_availability");
            commandCount = UiExport<int (__cdecl*)()>(module, "ck2ui_standin_command_count");
            command = UiExport<int (__cdecl*)(int, char*, int)>(module, "ck2ui_standin_command");
            viewCount = UiExport<int (__cdecl*)()>(module, "ck2ui_standin_view_count");
            findView = UiExport<int (__cdecl*)(const char*, const char*)>(module,
                "ck2ui_standin_find_view");
            viewDocument = UiExport<uint64_t (__cdecl*)(int)>(module,
                "ck2ui_standin_view_document");
            fireAvailability = UiExport<void (__cdecl*)(uint32_t, const char*)>(module,
                "ck2ui_standin_fire_availability");
            fireClientArea = UiExport<void (__cdecl*)(int32_t, int32_t)>(module,
                "ck2ui_standin_fire_client_area");
            fireShown = UiExport<void (__cdecl*)(int, uint64_t)>(module,
                "ck2ui_standin_fire_shown");
            fireReady = UiExport<void (__cdecl*)(int, uint64_t)>(module,
                "ck2ui_standin_fire_ready");
            fireMessage = UiExport<void (__cdecl*)(int, uint64_t, const char*, const char*)>(
                module, "ck2ui_standin_fire_message");
            fireClosed = UiExport<void (__cdecl*)(int, uint64_t, uint32_t)>(module,
                "ck2ui_standin_fire_closed");
            fireFailed = UiExport<void (__cdecl*)(int, uint64_t, const char*)>(module,
                "ck2ui_standin_fire_failed");
            fireKeyboard = UiExport<void (__cdecl*)(int, uint64_t, uint8_t)>(module,
                "ck2ui_standin_fire_keyboard");
            fireGeometry = UiExport<void (__cdecl*)(int, uint64_t, int32_t, int32_t, int32_t,
                                                    int32_t, uint32_t)>(module,
                "ck2ui_standin_fire_geometry");
            setHoldLock = UiExport<void (__cdecl*)(uint8_t)>(module,
                "ck2ui_standin_set_hold_lock");
            return reset != nullptr && availability != nullptr && commandCount != nullptr &&
                   command != nullptr && viewCount != nullptr && findView != nullptr &&
                   viewDocument != nullptr && fireAvailability != nullptr &&
                   fireClientArea != nullptr && fireShown != nullptr && fireReady != nullptr &&
                   fireMessage != nullptr && fireClosed != nullptr && fireFailed != nullptr &&
                   fireKeyboard != nullptr && fireGeometry != nullptr &&
                   setHoldLock != nullptr;
        }
    };

    void DrainUiWork()
    {
        for (int pass = 0; pass < 32; ++pass)
        {
            if (TestHostDrainGameWork() == 0)
                break;
        }
    }

    int FindUiEffectIndex(const char* name)
    {
        for (size_t index = 0; index < g_effects.size(); ++index)
            if (g_effects[index].name == name && g_effects[index].body != nullptr)
                return static_cast<int>(index);
        return -1;
    }

    bool InvokeUiEffect(const char* name)
    {
        const int index = FindUiEffectIndex(name);
        if (index < 0) return false;
        const Registration& registration = g_effects[static_cast<size_t>(index)];
        auto body = reinterpret_cast<void(__cdecl*)(void*, void*, void*)>(registration.body);
        body(FakeCharacter, nullptr, registration.state);
        return true;
    }

    std::string UiStandinCommandAt(UiStandinControl& control, int index)
    {
        char buffer[1024] = {};
        const int length = control.command(index, buffer, static_cast<int>(sizeof(buffer)));
        if (length < 0 || length >= static_cast<int>(sizeof(buffer))) return std::string();
        return std::string(buffer, static_cast<size_t>(length));
    }

    bool UiHasCommand(UiStandinControl& control, const std::string& needle)
    {
        const int count = control.commandCount();
        for (int index = 0; index < count; ++index)
            if (UiStandinCommandAt(control, index).find(needle) != std::string::npos)
                return true;
        return false;
    }

    int FindFreeLoopbackPort()
    {
        SOCKET handle = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (handle == INVALID_SOCKET) return 0;
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        address.sin_port = 0;
        int port = 0;
        if (bind(handle, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0 &&
            listen(handle, 1) == 0)
        {
            sockaddr_in bound{};
            int length = sizeof(bound);
            if (getsockname(handle, reinterpret_cast<sockaddr*>(&bound), &length) == 0)
                port = ntohs(bound.sin_port);
        }
        closesocket(handle);
        return port;
    }

    int RunUiTest(int argc, wchar_t** argv, const char* mode)
    {
        if (argc < 3)
            return Fail("usage: test-host.exe --ui[-...] <mod folder>");
        const bool busy = std::strcmp(mode, "busy") == 0;
        const bool good = std::strcmp(mode, "starting") == 0 ||
                          std::strcmp(mode, "available") == 0;
        const bool starting = std::strcmp(mode, "starting") == 0;

        if (!StartWinsock())
            return Fail("WSAStartup failed");

        std::wstring exeDir;
        HttpHostRuntime runtime;
        int opened = OpenHttpHostRuntime(exeDir, runtime);
        if (opened != 0)
            return opened;

        std::wstring tempRoot;
        {
            wchar_t tempBase[MAX_PATH] = {};
            const DWORD tempLength = GetTempPathW(MAX_PATH, tempBase);
            if (tempLength == 0 || tempLength >= MAX_PATH)
                return Fail("GetTempPathW failed (%lu)", GetLastError());
            wchar_t root[MAX_PATH * 2] = {};
            swprintf_s(root, L"%lsck2net-test-host-ui-%lu", tempBase,
                       static_cast<unsigned long>(GetCurrentProcessId()));
            tempRoot = root;
        }
        const std::wstring saveGamesW = tempRoot + L"\\save games";
        const std::wstring geometryDirW = tempRoot + L"\\ck2se\\cache\\ui";
        const std::wstring geometryPathW = geometryDirW + L"\\uitest.json";
        if (!EnsureTestDirectory(saveGamesW) || !EnsureTestDirectory(geometryDirW))
            return Fail("could not create the UI fixture user directory");
        const char* seedJson =
            "{\"saved\":{\"x\":-100,\"y\":-50,\"width\":5000,\"height\":700},"
            "\"off\":{\"x\":1800,\"y\":1000,\"width\":400,\"height\":300},"
            "\"anchored\":{\"x\":5,\"y\":6,\"width\":111,\"height\":222},"
            "\"gone\":{\"x\":1,\"y\":2,\"width\":100,\"height\":100}}";
        if (!WriteTestText(geometryPathW, seedJson))
            return Fail("could not seed the UI geometry fixture");

        struct UiFixtureCleanup
        {
            std::wstring root;
            ~UiFixtureCleanup()
            {
                g_testHostSaveDirectory.clear();
                g_testHostActiveSaveDirectory.clear();
                if (root.empty()) return;
                const std::wstring command = L"cmd.exe /c rmdir /s /q \"" + root + L"\"";
                _wsystem(command.c_str());
            }
        } cleanup;
        cleanup.root = tempRoot;

        char saveGamesUtf8[2048] = {};
        if (WideCharToMultiByte(CP_UTF8, 0, saveGamesW.c_str(), -1, saveGamesUtf8,
                                static_cast<int>(sizeof(saveGamesUtf8)), nullptr, nullptr) <= 0)
            return Fail("could not encode the UI fixture save folder");
        g_testHostSaveDirectory = saveGamesUtf8;
        g_testHostActiveSaveDirectory = saveGamesUtf8;

        struct UiSocketGuard
        {
            SOCKET handle = INVALID_SOCKET;
            ~UiSocketGuard()
            {
                if (handle != INVALID_SOCKET) closesocket(handle);
            }
        } busyGuard;
        int port = 0;
        if (busy)
        {
            SOCKET handle = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
            if (handle == INVALID_SOCKET)
                return Fail("could not create the busy UI listener socket");
            sockaddr_in address{};
            address.sin_family = AF_INET;
            address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
            address.sin_port = 0;
            sockaddr_in bound{};
            int length = sizeof(bound);
            if (bind(handle, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0 ||
                listen(handle, 1) != 0 ||
                getsockname(handle, reinterpret_cast<sockaddr*>(&bound), &length) != 0)
                return Fail("could not pre-bind the busy UI listener");
            busyGuard.handle = handle;
            port = ntohs(bound.sin_port);
        }
        else
        {
            port = EnvHttpPort();
            if (port <= 0)
                port = FindFreeLoopbackPort();
        }
        if (port <= 0)
            return Fail("could not reserve a loopback port for the UI fixture");
        wchar_t portText[16] = {};
        swprintf_s(portText, L"%d", port);
        SetEnvironmentVariableW(L"CK2NET_HTTP_PORT", portText);
        const std::string origin = "http://127.0.0.1:" + std::to_string(port);
        Say("[test-host] ui mode %s: port %d, origin %s\n", mode, port, origin.c_str());

        UiStandinControl control;
        if (good)
        {
            const std::wstring pluginPath = exeDir + L"\\managed\\ck2ui.dll";
            if (!control.Load(pluginPath))
                return Fail("the UI stand-in did not load from %ls", pluginPath.c_str());
            control.reset(starting ? kCk2UiAvailability_Starting
                                   : kCk2UiAvailability_Available,
                          1920, 1080);
        }
        auto uiFireAvailability = [&](uint32_t availability, const char* lastError) {
            control.fireAvailability(availability, lastError);
            DrainUiWork();
        };
        auto uiFireClientArea = [&](int32_t width, int32_t height) {
            control.fireClientArea(width, height);
            DrainUiWork();
        };
        auto uiFireShown = [&](int index, uint64_t document) {
            control.fireShown(index, document);
            DrainUiWork();
        };
        auto uiFireReady = [&](int index, uint64_t document) {
            control.fireReady(index, document);
            DrainUiWork();
        };
        auto uiFireMessage = [&](int index, uint64_t document, const char* type, const char* json) {
            control.fireMessage(index, document, type, json);
            DrainUiWork();
        };
        auto uiFireClosed = [&](int index, uint64_t document, uint32_t reason) {
            control.fireClosed(index, document, reason);
            DrainUiWork();
        };
        auto uiFireFailed = [&](int index, uint64_t document, const char* error) {
            control.fireFailed(index, document, error);
            DrainUiWork();
        };
        auto uiFireKeyboard = [&](int index, uint64_t document, uint8_t captured) {
            control.fireKeyboard(index, document, captured);
            DrainUiWork();
        };
        auto uiFireGeometry = [&](int index, uint64_t document, int32_t x, int32_t y,
                                  int32_t width, int32_t height, uint32_t source) {
            control.fireGeometry(index, document, x, y, width, height, source);
            DrainUiWork();
        };

        auto* table = static_cast<Table*>(std::calloc(1, static_cast<size_t>(runtime.tableSize)));
        if (table == nullptr)
            return Fail("out of memory for the UI test host table");
        table->Version = runtime.abiVersion;
        FillTable(table);
        auto initializeHost = reinterpret_cast<int(__cdecl*)(void*)>(runtime.initializeHost);
        auto loadMod = reinterpret_cast<int(__cdecl*)(const char*)>(runtime.loadMod);
        auto shutdown = reinterpret_cast<int(__cdecl*)()>(runtime.shutdown);

        const int hostResult = initializeHost(table);
        Say("[test-host] ui: Ck2NetHost_Initialize -> %d\n", hostResult);
        if (hostResult != 0)
            return Fail("Ck2NetHost_Initialize answered %d", hostResult);

        if (good)
        {
            if (!LogHasLineContaining("CK2UI bridge attached"))
                return Fail("the good CK2UI stand-in did not attach");
            if (!UiHasCommand(control, "setorigin:" + origin))
                return Fail("the bridge did not pass the listener origin to CK2UI");
            if (control.availability() != (starting ? kCk2UiAvailability_Starting
                                                     : kCk2UiAvailability_Available))
                return Fail("the UI stand-in availability changed unexpectedly");
        }
        else if (busy)
        {
            if (!LogHasLineContaining("HTTP API failed to start on 127.0.0.1:" +
                                      std::to_string(port)))
                return Fail("the busy listener did not log its failed start");
            if (!LogHasLineContaining(
                    "the HTTP listener is not available; the web UI is unavailable"))
                return Fail("a failed listener did not mark the web UI unavailable");
            if (LogHasLineContaining("CK2UI bridge attached"))
                return Fail("the UI bridge attached with an unbound listener origin");
            if (CountLogLinesContaining("ck2net: ui:") != 1)
                return Fail("busy-listener fallback wrote %d ui log line(s), expected one",
                            CountLogLinesContaining("ck2net: ui:"));
        }
        else
        {
            if (LogHasLineContaining("CK2UI bridge attached"))
                return Fail("a missing or bad CK2UI plugin attached as available");
            if (CountLogLinesContaining("ck2net: ui:") != 1)
                return Fail("plugin fallback wrote %d ui log line(s), expected one",
                            CountLogLinesContaining("ck2net: ui:"));
            const char* expectedError = "";
            if (std::strcmp(mode, "missing") == 0)
                expectedError = "not found in the host plugin directory";
            else if (std::strcmp(mode, "bad-export") == 0)
                expectedError = "missing export Ck2ui_AbiVersion";
            else if (std::strcmp(mode, "bad-version") == 0)
                expectedError = "speaks ABI 2";
            else if (std::strcmp(mode, "bad-table") == 0)
                expectedError = "table size 208";
            else if (std::strcmp(mode, "null-entry") == 0)
                expectedError = "ABI table has null entries";
            else if (std::strcmp(mode, "null-table") == 0)
                expectedError = "returned no ABI table";
            else if (std::strcmp(mode, "refuse-origin") == 0)
                expectedError = "refused the host origin";
            else if (std::strcmp(mode, "refuse-callbacks") == 0)
                expectedError = "refused the host callbacks";
            else if (std::strcmp(mode, "missing-getapi") == 0)
                expectedError = "missing export Ck2ui_GetApi";
            if (expectedError[0] == '\0' || !LogHasLineContaining(expectedError))
                return Fail("mode %s did not log the expected fallback reason '%s'", mode,
                            expectedError);
        }

        std::wstring modPath = argv[2];
        char modUtf8[MAX_PATH * 4];
        if (WideCharToMultiByte(CP_UTF8, 0, modPath.c_str(), -1, modUtf8,
                                static_cast<int>(sizeof(modUtf8)), nullptr, nullptr) == 0)
            return Fail("could not encode mod path %ls", modPath.c_str());
        const int loaded = loadMod(modUtf8);
        Say("[test-host] ui: load mod %ls -> %d\n", modPath.c_str(), loaded);
        if (loaded != 0)
            return Fail("the UI fixture mod was rejected (result %d)", loaded);

        if (!LogHasLineContaining("uitest: configure availability=" +
                                  std::string(good ? (starting ? "Starting" : "Available")
                                                   : "Unavailable")))
            return Fail("the UI fixture did not log its configured availability");
        if (busy)
        {
            if (!LogHasLineContaining("origin= base=/ui/uitest/"))
                return Fail("a failed listener still reported an origin");
        }
        else if (!LogHasLineContaining("origin=" + origin + " base=" + origin + "/ui/uitest/"))
        {
            return Fail("UiApi.Origin or BaseUrl did not match the live listener origin %s",
                        origin.c_str());
        }

        if (!good)
        {
            if (!LogHasLineContaining("client=0x0 phase=Unknown"))
                return Fail("the unavailable fallback did not report an empty client area");
            if (busy)
            {
                if (!LogHasLineContaining("error=the HTTP listener is not available"))
                    return Fail("busy-listener fallback did not name the listener failure");
            }
            else if (!LogHasLineContaining("error=ck2ui.dll"))
            {
                return Fail("the unavailable fallback LastError does not name the plugin failure");
            }
            if (!InvokeUiEffect("ui_try_show"))
                return Fail("the UI fixture has no ui_try_show effect");
            if (!LogHasLineContaining("uitest: tryshow False state Registered"))
                return Fail("Show was not refused while the plugin was unavailable");
            CloseCachedHttpConnection();
            int stopResult = shutdown();
            if (stopResult != 0)
                return Fail("Ck2NetHost_Shutdown answered %d", stopResult);
            runtime.close(runtime.context);
            FreeLibrary(runtime.hostfxrModule);
            Say(busy ? "[test-host] UI BUSY CHECKS PASSED\n"
                     : "[test-host] UI FALLBACK CHECKS PASSED\n");
            return 0;
        }

        {
            HttpTestResponse ping;
            if (!HttpCallTo("127.0.0.1", port, "GET", "/game/ping", "", ping, 2000) ||
                ping.status != 200)
                return Fail("the UI fixture HTTP listener did not answer on 127.0.0.1:%d", port);
        }

        if (!LogHasLineContaining("client=1920x1080 phase=InGame"))
            return Fail("the bridge did not report the native client area and phase");
        if (!UiHasCommand(control, "origin:uitest:https://cdn.example.com"))
            return Fail("AllowRemoteOrigin did not reach CK2UI");
        if (!UiHasCommand(control, "audio:uitest:1:0.5"))
            return Fail("UiAudio settings did not reach CK2UI");

        if (starting)
        {
            if (control.viewCount() != 0)
                return Fail("views were created while the stand-in was not Available");
            if (!UiHasCommand(control, "viewcreate-refused:uitest/main"))
                return Fail("the bridge did not attempt ViewCreate before Available");
            if (!InvokeUiEffect("ui_try_show"))
                return Fail("the UI fixture has no ui_try_show effect");
            if (!LogHasLineContaining("uitest: tryshow False state Registered"))
                return Fail("Show was accepted while the runtime was Starting");
            if (!InvokeUiEffect("ui_report_rects"))
                return Fail("the UI fixture has no ui_report_rects effect");
            if (!LogHasLineContaining(
                    "saved=0,0,600,500 savedRect=0,0,600,500 off=1620,780,300,300 "
                    "anchored=1400,800,300,200 plain=800,420,320,240"))
                return Fail("persisted geometry did not load/clamp or anchored views did not bypass it");

            control.setHoldLock(1);
            uiFireAvailability(kCk2UiAvailability_Available, "");
            control.setHoldLock(0);
            if (!LogHasLineContaining("uitest: availability Available"))
                return Fail("AvailabilityChanged did not fire when CK2UI became Available");
            if (control.viewCount() != 5)
                return Fail("the bridge did not sync registered views on Available (%d created)",
                            control.viewCount());
            if (!UiHasCommand(control, "viewcreate:uitest/main") ||
                !UiHasCommand(control, "viewcreate:uitest/plain"))
                return Fail("views were not created after CK2UI became Available");
            if (!UiHasCommand(control, "show:uitest/main"))
                return Fail("VisibleOnStart did not show the view after CK2UI became Available");
            const std::string mainConfigure =
                "configure:uitest/main:source=panel/index.html;rect=100,120,400,300;hasRect=1;"
                "min=64,48;max=800,600;opacity=0.75;z=50;zMode=1;hAnchor=0;vAnchor=0;"
                "flags=1111011110";
            if (!UiHasCommand(control, mainConfigure))
                return Fail("the main view configuration did not reach CK2UI as expected");
            if (!UiHasCommand(control,
                    "configure:uitest/saved:source=saved.html;rect=0,0,600,500;hasRect=1;"
                    "min=32,32;max=600,500;"))
                return Fail("the saved geometry did not override the configured rect");
            if (!UiHasCommand(control,
                    "configure:uitest/off:source=off.html;rect=1620,780,300,300;hasRect=1;"
                    "min=100,32;max=300,4096;"))
                return Fail("the clamped saved geometry did not reach CK2UI");
            if (!UiHasCommand(control,
                    "configure:uitest/anchored:source=anchored.html;rect=1400,800,300,200;"
                    "hasRect=1;") ||
                !UiHasCommand(control, "hAnchor=2;vAnchor=2;"))
                return Fail("the anchored view did not keep its configured rect and anchors");
            if (!UiHasCommand(control,
                    "configure:uitest/plain:source=index.html;rect=800,420,320,240;hasRect=0;"
                    "min=32,32;max=4096,4096;opacity=1;z=0;zMode=0;hAnchor=0;vAnchor=0;"
                    "flags=0000001001"))
                return Fail("the default view configuration did not reach CK2UI as expected");
        }
        else
        {
            if (control.viewCount() != 5)
                return Fail("views were not created during Configure while Available (%d)",
                            control.viewCount());
            if (UiHasCommand(control, "viewcreate-refused:"))
                return Fail("a view creation was refused while CK2UI was Available");
            if (!UiHasCommand(control, "configure:uitest/main:") ||
                !UiHasCommand(control, "show:uitest/main"))
                return Fail("the Available path did not configure and show the view");
            if (control.viewDocument(control.findView("uitest", "main")) != 1)
                return Fail("the Available path did not create the first document");
        }

        const int mainIndex = control.findView("uitest", "main");
        const int offIndex = control.findView("uitest", "off");
        const int anchoredIndex = control.findView("uitest", "anchored");
        const int savedIndex = control.findView("uitest", "saved");
        const int plainIndex = control.findView("uitest", "plain");
        if (mainIndex < 0 || offIndex < 0 || anchoredIndex < 0 || savedIndex < 0 ||
            plainIndex < 0)
            return Fail("the stand-in is missing one of the fixture views");

        if (starting)
        {
            if (control.viewDocument(mainIndex) != 1)
                return Fail("the first document generation is %llu, expected 1",
                            static_cast<unsigned long long>(control.viewDocument(mainIndex)));

            uiFireReady(mainIndex, 9);
            if (CountLogLinesContaining("uitest: ready main") != 0)
                return Fail("a Ready callback with a stale document generation was delivered");
            uiFireShown(mainIndex, 1);
            if (!InvokeUiEffect("ui_state"))
                return Fail("the UI fixture has no ui_state effect");
            if (!LogHasLineContaining("uitest: state Shown ready=False visible=True error="))
                return Fail("viewShown with the current document did not move the view to Shown");
            control.setHoldLock(1);
            uiFireReady(mainIndex, 1);
            control.setHoldLock(0);
            if (CountLogLinesContaining("uitest: ready main") != 1)
                return Fail("Ready did not fire once for the current document");
            if (!UiHasCommand(control, "send:uitest/main:ready:{\"id\":\"main\"}"))
                return Fail("the Ready callback Send did not reach CK2UI");
            uiFireReady(mainIndex, 1);
            if (CountLogLinesContaining("uitest: ready main") != 1)
                return Fail("Ready fired more than once for the same document");

            uiFireMessage(mainIndex, 9, "stale", "null");
            if (CountLogLinesContaining("uitest: message stale") != 0)
                return Fail("a Message with a stale document generation was delivered");
            uiFireMessage(mainIndex, 1, "hello", "{\"a\":1}");
            if (!LogHasLineContaining("uitest: message hello {\"a\":1}"))
                return Fail("the Message callback did not receive type and JSON");
            uiFireMessage(mainIndex, 1, "throw", "null");
            if (!LogHasLineContaining("Message callback threw"))
                return Fail("a throwing Message callback did not log its failure");
            uiFireMessage(mainIndex, 1, "after", "null");
            if (!LogHasLineContaining("uitest: message after null"))
                return Fail("a callback exception broke later Message delivery");

            uiFireKeyboard(mainIndex, 1, 1);
            uiFireKeyboard(mainIndex, 1, 0);
            if (!LogHasLineContaining("uitest: keyboard main 1") ||
                !LogHasLineContaining("uitest: keyboard main 0"))
                return Fail("KeyboardChanged notifications were not delivered");

            uiFireGeometry(offIndex, 0, 150, 160, 220, 140,
                                 kCk2UiGeometrySource_Explicit);
            if (!LogHasLineContaining("rects main="))
                return Fail("missing report line");
            std::vector<unsigned char> geometryBytes;
            if (!ReadTestFileBytes(geometryPathW, geometryBytes))
                return Fail("the UI geometry file disappeared");
            std::string geometryText(geometryBytes.begin(), geometryBytes.end());
            if (geometryText.find("\"off\":{\"x\":150,\"y\":160,\"width\":220,\"height\":140}") ==
                std::string::npos)
                return Fail("explicit geometry was not persisted: %s", geometryText.c_str());
            uiFireGeometry(offIndex, 0, 160, 170, 220, 140,
                                 kCk2UiGeometrySource_Clamp);
            geometryBytes.clear();
            if (!ReadTestFileBytes(geometryPathW, geometryBytes))
                return Fail("the UI geometry file disappeared");
            geometryText.assign(geometryBytes.begin(), geometryBytes.end());
            if (geometryText.find("\"off\":{\"x\":150,\"y\":160,\"width\":220,\"height\":140}") ==
                std::string::npos)
                return Fail("a clamp geometry result overwrote the persisted rect");

            uiFireGeometry(anchoredIndex, 0, 100, 200, 300, 200,
                                 kCk2UiGeometrySource_Bounceoff);
            uiFireClientArea(1280, 720);
            if (!LogHasLineContaining("uitest: area 1280x720 anchored=760,440,300,200"))
                return Fail("a bounceoff geometry result changed the anchor margins");
            uiFireGeometry(anchoredIndex, 0, 50, 60, 300, 200,
                                 kCk2UiGeometrySource_Player);
            uiFireClientArea(1920, 1080);
            if (!LogHasLineContaining("uitest: area 1920x1080 anchored=690,420,300,200"))
                return Fail("a player geometry result did not re-derive anchor margins");
            geometryBytes.clear();
            if (!ReadTestFileBytes(geometryPathW, geometryBytes))
                return Fail("the UI geometry file disappeared");
            geometryText.assign(geometryBytes.begin(), geometryBytes.end());
            if (geometryText.find("\"anchored\":{\"x\":5,\"y\":6,\"width\":111,\"height\":222}") ==
                std::string::npos)
                return Fail("anchored view geometry was written to the persistence file");

            if (!InvokeUiEffect("ui_ops"))
                return Fail("the UI fixture has no ui_ops effect");
            if (!LogHasLineContaining(
                    "uitest: ops hide=True show=True reload=True nav=True navabs=True focus=True "
                    "release=True send=True audio=True devtools=True"))
                return Fail("a runtime UI operation was refused");
            if (!UiHasCommand(control, "hide:uitest/main") ||
                !UiHasCommand(control, "show:uitest/main") ||
                !UiHasCommand(control, "reload:uitest/main") ||
                !UiHasCommand(control, "navigate:uitest/main:panel/page2.html") ||
                !UiHasCommand(control, "navigate:uitest/main:panel/page3.html") ||
                !UiHasCommand(control, "focus:uitest/main") ||
                !UiHasCommand(control, "releasekeyboard:uitest/main") ||
                !UiHasCommand(control, "send:uitest/main:ping:{\"n\":1}") ||
                !UiHasCommand(control, "audioenabled:uitest/main:1") ||
                !UiHasCommand(control, "devtools:uitest/main"))
                return Fail("the runtime UI operations did not reach CK2UI");
            if (control.viewDocument(mainIndex) != 4)
                return Fail("document generation after reload/navigate is %llu, expected 4",
                            static_cast<unsigned long long>(control.viewDocument(mainIndex)));
            uiFireReady(mainIndex, 4);
            if (CountLogLinesContaining("uitest: ready main") != 2)
                return Fail("Ready did not fire for the reloaded/navigated document");
            if (!InvokeUiEffect("ui_state"))
                return Fail("the UI fixture has no ui_state effect");
            if (!LogHasLineContaining("uitest: state Shown ready=True visible=True error="))
                return Fail("the view is not Shown and ready after the operations");

            // main is Shown with document generation 4 after Reload/Navigate.
            geometryBytes.clear();
            if (!ReadTestFileBytes(geometryPathW, geometryBytes))
                return Fail("the UI geometry file disappeared");
            geometryText.assign(geometryBytes.begin(), geometryBytes.end());
            if (geometryText.find("\"main\"") != std::string::npos)
                return Fail("main geometry was persisted before any accepted update");
            uiFireGeometry(mainIndex, 3, 111, 222, 333, 222,
                                 kCk2UiGeometrySource_Player);
            geometryBytes.clear();
            if (!ReadTestFileBytes(geometryPathW, geometryBytes))
                return Fail("the UI geometry file disappeared");
            geometryText.assign(geometryBytes.begin(), geometryBytes.end());
            if (geometryText.find("\"main\"") != std::string::npos)
                return Fail("stale geometry after Reload/Navigate was persisted");
            uiFireGeometry(mainIndex, 4, 200, 300, 250, 180,
                                 kCk2UiGeometrySource_Player);
            geometryBytes.clear();
            if (!ReadTestFileBytes(geometryPathW, geometryBytes))
                return Fail("the UI geometry file disappeared");
            geometryText.assign(geometryBytes.begin(), geometryBytes.end());
            if (geometryText.find("\"main\":{\"x\":200,\"y\":300,\"width\":250,\"height\":180}") ==
                std::string::npos)
                return Fail("current-document geometry was not persisted: %s",
                            geometryText.c_str());
            if (!InvokeUiEffect("ui_report_rects"))
                return Fail("the UI fixture has no ui_report_rects effect");
            if (!LogHasLineContaining("uitest: rects main=200,300,250,180"))
                return Fail("current-document geometry did not update the view rect");

            if (!InvokeUiEffect("ui_setrect"))
                return Fail("the UI fixture has no ui_setrect effect");
            if (!LogHasLineContaining(
                    "uitest: setrect True True True saved=100,120,340,250 off=33,44,220,140 "
                    "plain=800,420,180,140"))
                return Fail("SetRect/MoveTo/Resize did not update the current rects");
            if (!UiHasCommand(control, "setrect:uitest/saved:100,120,340,250") ||
                !UiHasCommand(control, "moveto:uitest/off:33,44") ||
                !UiHasCommand(control, "resize:uitest/plain:180,140"))
                return Fail("SetRect/MoveTo/Resize did not reach CK2UI");
            geometryBytes.clear();
            if (!ReadTestFileBytes(geometryPathW, geometryBytes))
                return Fail("the UI geometry file disappeared");
            geometryText.assign(geometryBytes.begin(), geometryBytes.end());
            if (geometryText.find("\"saved\":{\"x\":100,\"y\":120,\"width\":340,\"height\":250}") ==
                    std::string::npos ||
                geometryText.find("\"off\":{\"x\":33,\"y\":44,\"width\":220,\"height\":140}") ==
                    std::string::npos ||
                geometryText.find("\"plain\":{\"x\":800,\"y\":420,\"width\":180,\"height\":140}") ==
                    std::string::npos ||
                geometryText.find("\"gone\":{\"x\":1,\"y\":2,\"width\":100,\"height\":100}") ==
                    std::string::npos)
                return Fail("SetRect persistence is wrong: %s", geometryText.c_str());

            if (!InvokeUiEffect("ui_anchor_off"))
                return Fail("the UI fixture has no ui_anchor_off effect");
            if (!LogHasLineContaining("uitest: anchoroff True anchored=690,420,300,200"))
                return Fail("SetAnchors(None, None) did not keep the current rect");
            if (!UiHasCommand(control, "setanchors:uitest/anchored:0,0"))
                return Fail("SetAnchors did not reach CK2UI");
            geometryBytes.clear();
            if (!ReadTestFileBytes(geometryPathW, geometryBytes))
                return Fail("the UI geometry file disappeared");
            geometryText.assign(geometryBytes.begin(), geometryBytes.end());
            if (geometryText.find("\"anchored\":{\"x\":690,\"y\":420,\"width\":300,\"height\":200}") ==
                std::string::npos)
                return Fail("disabling anchors did not make the rect persist");
            uiFireGeometry(anchoredIndex, 0, 200, 210, 300, 200,
                                 kCk2UiGeometrySource_Player);
            geometryBytes.clear();
            if (!ReadTestFileBytes(geometryPathW, geometryBytes))
                return Fail("the UI geometry file disappeared");
            geometryText.assign(geometryBytes.begin(), geometryBytes.end());
            if (geometryText.find("\"anchored\":{\"x\":200,\"y\":210,\"width\":300,\"height\":200}") ==
                std::string::npos)
                return Fail("geometry after disabling anchors was not persisted");

            if (!InvokeUiEffect("ui_audio"))
                return Fail("the UI fixture has no ui_audio effect");
            if (!UiHasCommand(control, "audio:uitest:0:0.5") ||
                !UiHasCommand(control, "audio:uitest:0:0.25"))
                return Fail("UiAudio changes did not reach CK2UI");

            if (!InvokeUiEffect("ui_close"))
                return Fail("the UI fixture has no ui_close effect");
            if (!LogHasLineContaining("uitest: close True state Closed"))
                return Fail("Close did not move the view to Closed");
            if (!UiHasCommand(control, "close:uitest/main"))
                return Fail("Close did not reach CK2UI");
            uiFireGeometry(mainIndex, 4, 300, 300, 250, 180,
                                 kCk2UiGeometrySource_Player);
            geometryBytes.clear();
            if (!ReadTestFileBytes(geometryPathW, geometryBytes))
                return Fail("the UI geometry file disappeared");
            geometryText.assign(geometryBytes.begin(), geometryBytes.end());
            if (geometryText.find("\"main\":{\"x\":200,\"y\":300,\"width\":250,\"height\":180}") ==
                std::string::npos ||
                geometryText.find("\"main\":{\"x\":300") != std::string::npos)
                return Fail("geometry after Close was applied or persisted");
            uiFireClosed(mainIndex, 4, kCk2UiCloseReason_ModRequest);
            if (!LogHasLineContaining("uitest: closed main ModRequest"))
                return Fail("Closed(ModRequest) was not delivered");

            if (!InvokeUiEffect("ui_show"))
                return Fail("the UI fixture has no ui_show effect");
            if (!LogHasLineContaining("uitest: show True state Loading"))
                return Fail("Show from Closed did not move the view to Loading");
            if (control.viewDocument(mainIndex) != 5)
                return Fail("the recreated document generation is %llu, expected 5",
                            static_cast<unsigned long long>(control.viewDocument(mainIndex)));
            uiFireGeometry(mainIndex, 4, 310, 310, 250, 180,
                                 kCk2UiGeometrySource_Player);
            geometryBytes.clear();
            if (!ReadTestFileBytes(geometryPathW, geometryBytes))
                return Fail("the UI geometry file disappeared");
            geometryText.assign(geometryBytes.begin(), geometryBytes.end());
            if (geometryText.find("\"main\":{\"x\":200,\"y\":300,\"width\":250,\"height\":180}") ==
                std::string::npos ||
                geometryText.find("\"main\":{\"x\":310") != std::string::npos)
                return Fail("stale geometry after Close/Show was applied or persisted");
            uiFireShown(mainIndex, 5);
            uiFireReady(mainIndex, 5);
            if (CountLogLinesContaining("uitest: ready main") != 3)
                return Fail("Ready did not fire for the recreated document");

            uiFireFailed(mainIndex, 5, "browser crashed");
            if (!LogHasLineContaining("uitest: closed main Failed"))
                return Fail("viewFailed did not deliver Closed(Failed)");
            if (!InvokeUiEffect("ui_state"))
                return Fail("the UI fixture has no ui_state effect");
            if (!LogHasLineContaining("uitest: state RuntimeFailed ready=False visible=False error=browser crashed"))
                return Fail("viewFailed did not set RuntimeFailed and LastError");

            if (!InvokeUiEffect("ui_show"))
                return Fail("the UI fixture has no ui_show effect");
            if (control.viewDocument(mainIndex) != 6)
                return Fail("the retried document generation is %llu, expected 6",
                            static_cast<unsigned long long>(control.viewDocument(mainIndex)));
            uiFireShown(mainIndex, 6);
            uiFireReady(mainIndex, 6);
            if (CountLogLinesContaining("uitest: ready main") != 4)
                return Fail("Ready did not fire after retrying a failed view");
            uiFireClosed(mainIndex, 6, kCk2UiCloseReason_PageRequest);
            if (!LogHasLineContaining("uitest: closed main PageRequest"))
                return Fail("a page-requested close was not delivered");

            uiFireAvailability(kCk2UiAvailability_Unavailable, "runtime lost");
            if (!LogHasLineContaining("uitest: availability Unavailable error=runtime lost"))
                return Fail("AvailabilityChanged did not report the lost runtime");
            if (!InvokeUiEffect("ui_try_show"))
                return Fail("the UI fixture has no ui_try_show effect");
            if (!LogHasLineContaining("uitest: tryshow False state Closed"))
                return Fail("Show was accepted while the runtime was Unavailable");
            uiFireAvailability(kCk2UiAvailability_Available, "");
            if (!InvokeUiEffect("ui_try_show"))
                return Fail("the UI fixture has no ui_try_show effect");
            if (!LogHasLineContaining("uitest: tryshow True state Loading"))
                return Fail("Show was not accepted after the runtime returned");
            if (control.viewDocument(mainIndex) != 7)
                return Fail("the document generation after recovery is %llu, expected 7",
                            static_cast<unsigned long long>(control.viewDocument(mainIndex)));
            uiFireShown(mainIndex, 7);
            uiFireReady(mainIndex, 7);
            if (CountLogLinesContaining("uitest: ready main") != 5)
                return Fail("Ready did not fire after availability recovery");
        }

        CloseCachedHttpConnection();
        const int stopResult = shutdown();
        Say("[test-host] ui: Ck2NetHost_Shutdown -> %d\n", stopResult);
        if (stopResult != 0)
            return Fail("Ck2NetHost_Shutdown answered %d", stopResult);
        runtime.close(runtime.context);
        FreeLibrary(runtime.hostfxrModule);
        Say("[test-host] UI CHECKS PASSED\n");
        return 0;
    }

    struct KeybindStandinControl
    {
        HMODULE module = nullptr;
        void (__cdecl* reset)(uint32_t) = nullptr;
        uint32_t (__cdecl* availability)(void) = nullptr;
        void (__cdecl* setAvailability)(uint32_t) = nullptr;
        int (__cdecl* commandCount)(void) = nullptr;
        int (__cdecl* command)(int, char*, int) = nullptr;
        int (__cdecl* actionCount)(void) = nullptr;
        int (__cdecl* findAction)(const char*) = nullptr;
        int (__cdecl* actionChord)(int, char*, int) = nullptr;
        int (__cdecl* actionOverride)(int) = nullptr;
        uint32_t (__cdecl* callbacksVersion)(void) = nullptr;
        int (__cdecl* menuOpen)(void) = nullptr;
        void (__cdecl* fireToggle)(void) = nullptr;
        void (__cdecl* fireCaptureCompleted)(const char*, const char*, uint32_t) = nullptr;
        void (__cdecl* fireActionTriggered)(const char*) = nullptr;
        void (__cdecl* addDormantOverride)(const char*, const char*) = nullptr;
        void (__cdecl* reloadOverride)(const char*, const char*) = nullptr;
        void (__cdecl* setInjectStatus)(uint32_t, uint32_t) = nullptr;
        void (__cdecl* setInjectMouseStatus)(uint32_t) = nullptr;

        bool Load(const std::wstring& path)
        {
            module = LoadLibraryW(path.c_str());
            if (module == nullptr) return false;
            reset = UiExport<void (__cdecl*)(uint32_t)>(module, "ck2keybind_standin_reset");
            availability = UiExport<uint32_t (__cdecl*)()>(module,
                "ck2keybind_standin_availability");
            setAvailability = UiExport<void (__cdecl*)(uint32_t)>(module,
                "ck2keybind_standin_set_availability");
            commandCount = UiExport<int (__cdecl*)()>(module, "ck2keybind_standin_command_count");
            command = UiExport<int (__cdecl*)(int, char*, int)>(module,
                "ck2keybind_standin_command");
            actionCount = UiExport<int (__cdecl*)()>(module, "ck2keybind_standin_action_count");
            findAction = UiExport<int (__cdecl*)(const char*)>(module,
                "ck2keybind_standin_find_action");
            actionChord = UiExport<int (__cdecl*)(int, char*, int)>(module,
                "ck2keybind_standin_action_chord");
            actionOverride = UiExport<int (__cdecl*)(int)>(module,
                "ck2keybind_standin_action_override");
            callbacksVersion = UiExport<uint32_t (__cdecl*)()>(module,
                "ck2keybind_standin_callbacks_version");
            menuOpen = UiExport<int (__cdecl*)()>(module, "ck2keybind_standin_menu_open");
            fireToggle = UiExport<void (__cdecl*)()>(module, "ck2keybind_standin_fire_toggle");
            fireCaptureCompleted = UiExport<void (__cdecl*)(const char*, const char*, uint32_t)>(
                module, "ck2keybind_standin_fire_capture_completed");
            fireActionTriggered = UiExport<void (__cdecl*)(const char*)>(module,
                "ck2keybind_standin_fire_action_triggered");
            addDormantOverride = UiExport<void (__cdecl*)(const char*, const char*)>(module,
                "ck2keybind_standin_add_dormant_override");
            reloadOverride = UiExport<void (__cdecl*)(const char*, const char*)>(module,
                "ck2keybind_standin_reload_override");
            setInjectStatus = UiExport<void (__cdecl*)(uint32_t, uint32_t)>(module,
                "ck2keybind_standin_set_inject_status");
            setInjectMouseStatus = UiExport<void (__cdecl*)(uint32_t)>(module,
                "ck2keybind_standin_set_inject_mouse_status");
            return reset != nullptr && availability != nullptr && setAvailability != nullptr &&
                   commandCount != nullptr && command != nullptr && actionCount != nullptr &&
                   findAction != nullptr && actionChord != nullptr &&
                   actionOverride != nullptr && callbacksVersion != nullptr &&
                   menuOpen != nullptr && fireToggle != nullptr &&
                   fireCaptureCompleted != nullptr && fireActionTriggered != nullptr &&
                   addDormantOverride != nullptr && reloadOverride != nullptr &&
                   setInjectStatus != nullptr && setInjectMouseStatus != nullptr;
        }
    };

    std::string KeybindStandinCommandAt(KeybindStandinControl& control, int index)
    {
        char buffer[2048] = {};
        const int length = control.command(index, buffer, static_cast<int>(sizeof(buffer)));
        if (length < 0 || length >= static_cast<int>(sizeof(buffer))) return std::string();
        return std::string(buffer, static_cast<size_t>(length));
    }

    bool KeybindHasCommand(KeybindStandinControl& control, const std::string& needle)
    {
        const int count = control.commandCount();
        for (int index = 0; index < count; ++index)
            if (KeybindStandinCommandAt(control, index).find(needle) != std::string::npos)
                return true;
        return false;
    }

    std::string KeybindActionChord(KeybindStandinControl& control, const char* id)
    {
        const int index = control.findAction(id);
        if (index < 0) return std::string();
        char buffer[128] = {};
        const int length = control.actionChord(index, buffer, static_cast<int>(sizeof(buffer)));
        if (length < 0 || length >= static_cast<int>(sizeof(buffer))) return std::string();
        return std::string(buffer, static_cast<size_t>(length));
    }

    int RunKeybindTest(int argc, wchar_t** argv, const char* mode)
    {
        if (argc < 3)
            return Fail("usage: test-host.exe --keybind[-...] <mod folder>");
        const bool active = std::strcmp(mode, "good") == 0 || std::strcmp(mode, "env") == 0;
        const bool unavailable = std::strcmp(mode, "unavailable") == 0;

        if (!StartWinsock())
            return Fail("WSAStartup failed");

        std::wstring exeDir;
        HttpHostRuntime runtime;
        int opened = OpenHttpHostRuntime(exeDir, runtime);
        if (opened != 0)
            return opened;

        int port = EnvHttpPort();
        if (port <= 0)
            port = FindFreeLoopbackPort();
        if (port <= 0)
            return Fail("could not reserve a loopback port for the keybind fixture");
        wchar_t portText[16] = {};
        swprintf_s(portText, L"%d", port);
        SetEnvironmentVariableW(L"CK2NET_HTTP_PORT", portText);
        Say("[test-host] keybind mode %s: port %d\n", mode, port);

        KeybindStandinControl control;
        const std::wstring pluginPath = exeDir + L"\\managed\\" +
            (std::strcmp(mode, "env") == 0 ? L"ck2keybind_standin.dll" : L"ck2keybind.dll");
        if (active)
        {
            if (!control.Load(pluginPath))
                return Fail("the keybind stand-in did not load from %ls", pluginPath.c_str());
            control.reset(kCk2KeybindAvailability_Available);
        }

        auto* table = static_cast<Table*>(std::calloc(1, static_cast<size_t>(runtime.tableSize)));
        if (table == nullptr)
            return Fail("out of memory for the keybind test host table");
        table->Version = runtime.abiVersion;
        FillTable(table);
        auto initializeHost = reinterpret_cast<int(__cdecl*)(void*)>(runtime.initializeHost);
        auto loadMod = reinterpret_cast<int(__cdecl*)(const char*)>(runtime.loadMod);
        auto shutdown = reinterpret_cast<int(__cdecl*)()>(runtime.shutdown);

        const int hostResult = initializeHost(table);
        Say("[test-host] keybind: Ck2NetHost_Initialize -> %d\n", hostResult);
        if (hostResult != 0)
            return Fail("Ck2NetHost_Initialize answered %d", hostResult);

        if (active)
        {
            if (!LogHasLineContaining("CK2KEYBIND bridge attached"))
                return Fail("the good CK2KEYBIND stand-in did not attach");
            if (control.callbacksVersion() != CK2KEYBIND_CALLBACKS_VERSION)
                return Fail("the host installed callbacks version %u, expected %u",
                            control.callbacksVersion(),
                            static_cast<unsigned>(CK2KEYBIND_CALLBACKS_VERSION));
            if (!KeybindHasCommand(control, "setcallbacks:3:48"))
                return Fail("the host passed an unexpected callbacks struct to CK2KEYBIND");
        }
        else if (unavailable)
        {
            if (!LogHasLineContaining("CK2KEYBIND bridge attached"))
                return Fail("the unavailable CK2KEYBIND stand-in did not attach as a plugin");
            if (CountLogLinesContaining("keybinds are unavailable") != 0)
                return Fail("an attached contract was reported as an absent plugin");
        }
        else
        {
            if (LogHasLineContaining("CK2KEYBIND bridge attached"))
                return Fail("a missing or bad CK2KEYBIND plugin attached as available");
            if (CountLogLinesContaining("keybinds are unavailable") != 1)
                return Fail("plugin fallback wrote %d keybind log line(s), expected one",
                            CountLogLinesContaining("keybinds are unavailable"));
            const char* expectedError = "";
            if (std::strcmp(mode, "missing") == 0)
                expectedError = "not found in the host plugin directory";
            else if (std::strcmp(mode, "bad-export") == 0)
                expectedError = "missing export Ck2keybind_AbiVersion";
            else if (std::strcmp(mode, "bad-version") == 0)
                expectedError = "speaks ABI 2";
            else if (std::strcmp(mode, "bad-table") == 0)
                expectedError = "table size 112";
            else if (std::strcmp(mode, "null-entry") == 0)
                expectedError = "ABI table has null entries";
            else if (std::strcmp(mode, "null-table") == 0)
                expectedError = "returned no ABI table";
            else if (std::strcmp(mode, "refuse-callbacks") == 0 ||
                     std::strcmp(mode, "callbacks-v1") == 0)
                expectedError = "refused the host callbacks";
            else if (std::strcmp(mode, "missing-getapi") == 0)
                expectedError = "missing export Ck2keybind_GetApi";
            if (expectedError[0] == '\0' || !LogHasLineContaining(expectedError))
                return Fail("mode %s did not log the expected fallback reason '%s'", mode,
                            expectedError);
        }

        std::wstring modPath = argv[2];
        char modUtf8[MAX_PATH * 4];
        if (WideCharToMultiByte(CP_UTF8, 0, modPath.c_str(), -1, modUtf8,
                                static_cast<int>(sizeof(modUtf8)), nullptr, nullptr) == 0)
            return Fail("could not encode mod path %ls", modPath.c_str());
        const int loaded = loadMod(modUtf8);
        Say("[test-host] keybind: load mod %ls -> %d\n", modPath.c_str(), loaded);
        if (loaded != 0)
            return Fail("the keybind fixture mod was rejected (result %d)", loaded);

        if (active)
        {
            if (!LogHasLineContaining(
                    "keybindtest: configure available=True error= toggle='F10' actions=4"))
                return Fail("the keybind fixture did not report its configured state");
            if (!LogHasLineContaining("keybindtest: register keybindtest_fire ok id=keybindtest_fire"))
                return Fail("the custom action keybindtest_fire was not accepted");
            if (!LogHasLineContaining(
                    "keybindtest: duplicate refused=True error=duplicate action 'keybindtest_fire' (first owner 'keybindtest')"))
                return Fail("the duplicate custom action was not refused with the first owner");
            if (!LogHasLineContaining(
                    "keybindtest: badprefix refused=True error=action id must start with 'keybindtest_'"))
                return Fail("a foreign id prefix was not refused");
            if (!LogHasLineContaining(
                    "keybindtest: badchord refused=True error=invalid chord: expected order CTRL+ALT+SHIFT+KEY"))
                return Fail("an invalid custom default chord was not refused");
            if (!LogHasLineContaining("keybindtest: register keybindtest_throw ok id=keybindtest_throw"))
                return Fail("the throwing fixture action was not accepted");
            if (!LogHasLineContaining("keybindtest: empty id threw=True") ||
                !LogHasLineContaining("keybindtest: null handler threw=True"))
                return Fail("null or empty custom action arguments did not throw ArgumentNullException");
            if (control.actionCount() != 6)
                return Fail("the stand-in has %d actions, expected 6", control.actionCount());
            if (!KeybindHasCommand(control,
                    "register:0:keybindtest_fire:keybindtest:Fire test action:CTRL+ALT+K") ||
                !KeybindHasCommand(control,
                    "register:0:keybindtest_throw:keybindtest:Throwing action:CTRL+ALT+T"))
                return Fail("accepted custom actions did not reach RegisterCustomAction");
            if (!KeybindHasCommand(control,
                    "register:7:other_action:keybindtest:Bad prefix:CTRL+ALT+P"))
                return Fail("a refused prefix did not reach RegisterCustomAction");
            if (KeybindHasCommand(control, "keybindtest_null") ||
                KeybindHasCommand(control, "Empty id"))
                return Fail("a managed ArgumentNullException path reached the native API");
            if (CountLogLinesContaining("keybindtest: bindings changed") < 2)
                return Fail("BindingsChanged did not fire for accepted custom actions");

            if (!InvokeUiEffect("keybind_report"))
                return Fail("the keybind fixture has no keybind_report effect");
            if (!LogHasLineContaining(
                    "keybindtest: report count=6 available=True menuOpen=False toggle='F10'"))
                return Fail("the managed action snapshot did not report the expected count");
            if (!LogHasLineContaining(
                    "keybindtest: action mapmode_realms.shortcut kind=Gui source=vanilla "
                    "group=main > minimap > mapmodes label=Mapmode realms property=shortcut "
                    "default='W' current='W' override=False divergent=False declarations=2"))
                return Fail("the built-in GUI action row did not copy through the ABI");
            if (!LogHasLineContaining(
                    "keybindtest: action close_button.shortcut kind=Gui source=vanilla "
                    "group=multiple label=Close button property=shortcut default='ESCAPE' "
                    "current='ESCAPE' override=False divergent=True declarations=4"))
                return Fail("the divergent GUI action row did not copy through the ABI");
            if (!LogHasLineContaining(
                    "keybindtest: action engine.camera.up kind=EngineHold source=ck2keybind "
                    "group=Engine label=Camera up property= default='' current='' override=False "
                    "divergent=False declarations=0"))
                return Fail("the engine action row did not copy through the ABI");
            if (!LogHasLineContaining(
                    "keybindtest: action keybindtest_fire kind=Mod source=keybindtest "
                    "group=keybindtest label=Fire test action property=custom "
                    "default='CTRL+ALT+K' current='CTRL+ALT+K' override=False divergent=False "
                    "declarations=0"))
                return Fail("the custom action row did not copy through the ABI");

            const int reloadChangesBefore =
                CountLogLinesContaining("keybindtest: bindings changed thread=game");
            control.reloadOverride("mapmode_realms.shortcut", "Y");
            if (CountLogLinesContaining("keybindtest: bindings changed thread=game") !=
                reloadChangesBefore)
                return Fail("the reload bindingsChanged callback was delivered inline");
            if (!KeybindHasCommand(control, "reload:mapmode_realms.shortcut:Y"))
                return Fail("the reload did not reach the stand-in");
            if (KeybindActionChord(control, "mapmode_realms.shortcut") != "Y" ||
                control.actionOverride(control.findAction("mapmode_realms.shortcut")) != 1)
                return Fail("the stand-in reload did not apply the override");
            DrainUiWork();
            if (CountLogLinesContaining("keybindtest: bindings changed thread=game") !=
                reloadChangesBefore + 1)
                return Fail("BindingsChanged did not fire on the game thread for the native reload");
            if (!InvokeUiEffect("keybind_report"))
                return Fail("the keybind fixture has no keybind_report effect");
            if (!LogHasLineContaining(
                    "keybindtest: action mapmode_realms.shortcut kind=Gui source=vanilla "
                    "group=main > minimap > mapmodes label=Mapmode realms property=shortcut "
                    "default='W' current='Y' override=True divergent=False declarations=2"))
                return Fail("the managed action snapshot did not refresh after the native config reload");
            if (KeybindHasCommand(control, "setchord:"))
                return Fail("the reload refresh called SetChord instead of reading the reloaded state");
            const int clearChangesBefore =
                CountLogLinesContaining("keybindtest: bindings changed thread=game");
            control.reloadOverride("mapmode_realms.shortcut", "");
            DrainUiWork();
            if (CountLogLinesContaining("keybindtest: bindings changed thread=game") !=
                clearChangesBefore + 1)
                return Fail("BindingsChanged did not fire for the clearing reload");
            if (!InvokeUiEffect("keybind_report"))
                return Fail("the keybind fixture has no keybind_report effect");
            if (CountLogLinesContaining(
                    "keybindtest: action mapmode_realms.shortcut kind=Gui source=vanilla "
                    "group=main > minimap > mapmodes label=Mapmode realms property=shortcut "
                    "default='W' current='W' override=False divergent=False declarations=2") != 2)
                return Fail("the managed action snapshot did not clear the reloaded override");

            if (!InvokeUiEffect("keybind_chords"))
                return Fail("the keybind fixture has no keybind_chords effect");
            if (!LogHasLineContaining(
                    "keybindtest: setchord Ok current='CTRL+SHIFT+W' override=True error="))
                return Fail("SetChord did not update the action snapshot");
            if (!LogHasLineContaining(
                    "keybindtest: setchord invalid=InvalidChord error=invalid chord: expected order CTRL+ALT+SHIFT+KEY"))
                return Fail("an invalid chord was not refused with the grammar error");
            if (!LogHasLineContaining(
                    "keybindtest: setchord unknown=NotFound error=unknown action 'no_such_action'"))
                return Fail("an unknown action id was not refused NotFound");
            if (!LogHasLineContaining(
                    "keybindtest: setchord reserved=Reserved error=reserved: 'F10' is the menu toggle"))
                return Fail("the toggle chord was not refused Reserved");
            if (!LogHasLineContaining(
                    "keybindtest: setchord unbound=Ok current='' override=True"))
                return Fail("an empty chord did not bind the action unbound");
            if (!LogHasLineContaining(
                    "keybindtest: reset Ok current='W' override=False"))
                return Fail("ResetChord did not restore the default");
            if (!LogHasLineContaining("keybindtest: setchord again=Ok current='Y'"))
                return Fail("the second SetChord did not apply");
            if (!LogHasLineContaining(
                    "keybindtest: resetall Ok current='W' override=False error="))
                return Fail("ResetAll did not clear the override");
            if (!KeybindHasCommand(control, "setchord:mapmode_realms.shortcut:CTRL+SHIFT+W") ||
                !KeybindHasCommand(control, "setchord-invalid:mapmode_realms.shortcut") ||
                !KeybindHasCommand(control, "setchord-notfound:no_such_action") ||
                !KeybindHasCommand(control, "setchord-reserved:mapmode_realms.shortcut") ||
                !KeybindHasCommand(control, "setchord:mapmode_realms.shortcut:") ||
                !KeybindHasCommand(control, "resetchord:mapmode_realms.shortcut") ||
                !KeybindHasCommand(control, "setchord:mapmode_realms.shortcut:Y") ||
                !KeybindHasCommand(control, "resetall"))
                return Fail("the chord calls did not reach CK2KEYBIND as expected");

            if (!InvokeUiEffect("keybind_menu"))
                return Fail("the keybind fixture has no keybind_menu effect");
            if (!LogHasLineContaining("keybindtest: menu open=True") ||
                !LogHasLineContaining("keybindtest: menu closed=False"))
                return Fail("MenuOpen did not round-trip through the ABI");
            if (!KeybindHasCommand(control, "menuopen:1") ||
                !KeybindHasCommand(control, "menuopen:0") || control.menuOpen() != 0)
                return Fail("MenuOpen did not reach SetMenuOpen");

            if (!InvokeUiEffect("keybind_capture"))
                return Fail("the keybind fixture has no keybind_capture effect");
            if (!LogHasLineContaining(
                    "keybindtest: capture closed=NotAllowed error=chord capture requires the menu to be open"))
                return Fail("BeginCapture was not refused while the menu was closed");
            if (!LogHasLineContaining("keybindtest: capture armed=Ok error="))
                return Fail("BeginCapture was not accepted with the menu open");
            if (!LogHasLineContaining(
                    "keybindtest: capture busy=CaptureBusy error=a chord capture is already active"))
                return Fail("a second BeginCapture was not refused CaptureBusy");
            if (control.menuOpen() != 1)
                return Fail("the stand-in menu-open flag was not set");
            if (!KeybindHasCommand(control, "begincapture:mapmode_realms.shortcut") ||
                !KeybindHasCommand(control, "begincapture-busy:mapmode_realms.shortcut"))
                return Fail("BeginCapture did not reach CK2KEYBIND");

            const int captureBefore =
                CountLogLinesContaining("keybindtest: capture mapmode_realms.shortcut");
            control.fireCaptureCompleted("mapmode_realms.shortcut", "CTRL+ALT+Q",
                                         kCk2KeybindCapture_Chosen);
            if (CountLogLinesContaining("keybindtest: capture mapmode_realms.shortcut") !=
                captureBefore)
                return Fail("a capture callback was delivered inline instead of on the pump tick");
            DrainUiWork();
            if (CountLogLinesContaining(
                    "keybindtest: capture mapmode_realms.shortcut chord='CTRL+ALT+Q' Chosen thread=game") != 1)
                return Fail("the capture completed event was not delivered on the game thread");

            if (!InvokeUiEffect("keybind_capture_rearm"))
                return Fail("the keybind fixture has no keybind_capture_rearm effect");
            if (!LogHasLineContaining("keybindtest: capture rearm=Ok error="))
                return Fail("BeginCapture could not be re-armed");
            if (!InvokeUiEffect("keybind_cancel"))
                return Fail("the keybind fixture has no keybind_cancel effect");
            if (!LogHasLineContaining("keybindtest: cancel called"))
                return Fail("CancelCapture did not run");
            if (CountLogLinesContaining(
                    "keybindtest: capture mapmode_realms.shortcut chord='' Cancelled") != 0)
                return Fail("a cancel capture callback was delivered inline");
            DrainUiWork();
            if (CountLogLinesContaining(
                    "keybindtest: capture mapmode_realms.shortcut chord='' Cancelled thread=game") != 1)
                return Fail("CancelCapture did not deliver a Cancelled capture event");
            if (!KeybindHasCommand(control, "cancelcapture:mapmode_realms.shortcut") ||
                control.menuOpen() != 0)
                return Fail("CancelCapture did not reach CK2KEYBIND or close the menu");
            if (KeybindActionChord(control, "mapmode_realms.shortcut") != "W" ||
                control.actionOverride(control.findAction("mapmode_realms.shortcut")) != 0)
                return Fail("a completed capture auto-applied its chord");

            const int toggleBefore = CountLogLinesContaining("keybindtest: toggle requested");
            control.fireToggle();
            if (CountLogLinesContaining("keybindtest: toggle requested") != toggleBefore)
                return Fail("the toggle callback was delivered inline");
            DrainUiWork();
            if (CountLogLinesContaining("keybindtest: toggle requested thread=game") != 1)
                return Fail("the toggle event was not delivered on the game thread");

            const int fireBefore =
                CountLogLinesContaining("keybindtest: custom handler keybindtest_fire fired");
            control.fireActionTriggered("keybindtest_fire");
            if (CountLogLinesContaining("keybindtest: custom handler keybindtest_fire fired") !=
                fireBefore)
                return Fail("a custom action handler ran inline from the native callback");
            DrainUiWork();
            if (CountLogLinesContaining(
                    "keybindtest: custom handler keybindtest_fire fired thread=game") != 1)
                return Fail("the custom action handler did not run on the game thread pump");
            if (CountLogLinesContaining("keybindtest: duplicate handler fired") != 0)
                return Fail("the refused duplicate registration replaced the first handler");

            if (!InvokeUiEffect("keybind_custom"))
                return Fail("the keybind fixture has no keybind_custom effect");
            if (!LogHasLineContaining(
                    "keybindtest: custom setchord Ok current='CTRL+ALT+J' override=True"))
                return Fail("a custom action could not be rebound");
            if (!LogHasLineContaining(
                    "keybindtest: custom reset Ok current='CTRL+ALT+K' override=False"))
                return Fail("ResetChord did not return the custom action to its registered default");
            if (KeybindActionChord(control, "keybindtest_fire") != "CTRL+ALT+K" ||
                control.actionOverride(control.findAction("keybindtest_fire")) != 0)
                return Fail("the custom action reset did not reach CK2KEYBIND");
            if (!KeybindHasCommand(control, "setchord:keybindtest_fire:CTRL+ALT+J") ||
                !KeybindHasCommand(control, "resetchord:keybindtest_fire"))
                return Fail("custom action chord calls did not reach CK2KEYBIND");

            control.fireActionTriggered("keybindtest_throw");
            DrainUiWork();
            if (CountLogLinesContaining("keybindtest: throw handler entered thread=game") != 1)
                return Fail("the throwing custom handler was not invoked");
            if (CountLogLinesContaining(
                    "ck2net: keybind: handler for 'keybindtest_throw' threw InvalidOperationException: keybindtest handler exploded") != 1)
                return Fail("a throwing custom handler did not log its failure once");
            control.fireActionTriggered("keybindtest_throw");
            DrainUiWork();
            if (CountLogLinesContaining("keybindtest: throw handler entered thread=game") != 2)
                return Fail("a throwing custom handler was not invoked on the next trigger");
            if (CountLogLinesContaining(
                    "ck2net: keybind: handler for 'keybindtest_throw' threw InvalidOperationException: keybindtest handler exploded") != 1)
                return Fail("a throwing custom handler logged more than once");
            control.fireActionTriggered("keybindtest_fire");
            DrainUiWork();
            if (CountLogLinesContaining(
                    "keybindtest: custom handler keybindtest_fire fired thread=game") != 2)
                return Fail("the pump did not keep dispatching custom actions after a handler threw");

            if (!InvokeUiEffect("keybind_late"))
                return Fail("the keybind fixture has no keybind_late effect");
            if (!LogHasLineContaining(
                    "keybindtest: late refused=True error=keybind actions can be registered only inside a mod's Configure"))
                return Fail("RegisterAction outside Configure was not refused NotAllowed");
            if (!LogHasLineContaining(
                    "ck2net: keybind: mod 'keybindtest': action 'keybindtest_late' refused: keybind actions can be registered only inside a mod's Configure"))
                return Fail("a refused late registration did not log one refusal line");
            if (KeybindHasCommand(control, "keybindtest_late"))
                return Fail("a late registration reached the native API");
        }
        else if (unavailable)
        {
            if (!LogHasLineContaining(
                    "keybindtest: configure available=False error=CK2KEYBIND is not available toggle='' actions=0"))
                return Fail("the unavailable keybind API did not report an empty state");
            if (!LogHasLineContaining(
                    "keybindtest: register keybindtest_fire refused error=CK2KEYBIND is not available"))
                return Fail("RegisterAction was not refused while CK2KEYBIND was unavailable");
            if (!InvokeUiEffect("keybind_unavailable_ops"))
                return Fail("the keybind fixture has no keybind_unavailable_ops effect");
            if (!LogHasLineContaining(
                    "keybindtest: unavailable setchord=Unavailable error=CK2KEYBIND is not available"))
                return Fail("SetChord did not answer Unavailable with the plugin error");
            if (!LogHasLineContaining(
                    "keybindtest: unavailable reset=Unavailable resetall=Unavailable begin=Unavailable menuOpen=False actions=0 toggle=''"))
                return Fail("the unavailable API did not answer empty and refuse");
            if (!LogHasLineContaining("keybindtest: unavailable menu=False"))
                return Fail("MenuOpen changed while the plugin was unavailable");
        }
        else
        {
            if (!LogHasLineContaining("keybindtest: configure available=False error=") ||
                !LogHasLineContaining("keybindtest: register keybindtest_fire refused error="))
                return Fail("the keybind fixture did not report the unavailable backend");
            if (!InvokeUiEffect("keybind_unavailable_ops"))
                return Fail("the keybind fixture has no keybind_unavailable_ops effect");
            if (!LogHasLineContaining("keybindtest: unavailable setchord=Unavailable") ||
                !LogHasLineContaining("toggle=''"))
                return Fail("the unavailable backend did not answer empty and refuse");
        }

        if (active)
        {
            HttpPump pump;
            pump.Start();
            const int commandsBefore = control.commandCount();
            std::string problem = CheckHttp(port, "input key tap", "POST", "/game/input/key",
                                            "{\"key\":\"F10\"}", 200,
                                            {"{\"ok\":true", "\"key\":\"F10\"",
                                             "\"action\":\"tap\"", "\"modifiers\":[]",
                                             "\"scancode\":67",
                                             "\"events\":{\"keydown\":1,\"keyup\":0,\"text\":0}",
                                             "\"scheduledKeyups\":1", "\"character\":false"});
            if (!problem.empty()) return Fail("%s", problem.c_str());
            if (control.commandCount() != commandsBefore + 1 ||
                !KeybindHasCommand(control, "injectkey:F10:0:0"))
                return Fail("POST /game/input/key did not call InjectKey on the game thread");

            problem = CheckHttp(port, "input key down mods", "POST", "/game/input/key",
                                "{\"key\":\"w\",\"action\":\"down\",\"modifiers\":[\"ctrl\",\"shift\"]}",
                                200,
                                {"{\"ok\":true", "\"key\":\"w\"", "\"action\":\"down\"",
                                 "\"modifiers\":[\"ctrl\",\"shift\"]", "\"scancode\":26",
                                 "\"events\":{\"keydown\":1,\"keyup\":0,\"text\":0}",
                                 "\"scheduledKeyups\":0"});
            if (!problem.empty()) return Fail("%s", problem.c_str());
            if (!KeybindHasCommand(control, "injectkey:w:1:5"))
                return Fail("the down action/modifiers did not reach InjectKey as bits 5");

            problem = CheckHttp(port, "input key up", "POST", "/game/input/key",
                                "{\"key\":\"W\",\"action\":\"up\",\"modifiers\":[\"alt\"]}", 200,
                                {"{\"ok\":true", "\"key\":\"W\"", "\"action\":\"up\"",
                                 "\"modifiers\":[\"alt\"]", "\"scancode\":26",
                                 "\"events\":{\"keydown\":0,\"keyup\":1,\"text\":0}",
                                 "\"scheduledKeyups\":0"});
            if (!problem.empty()) return Fail("%s", problem.c_str());
            if (!KeybindHasCommand(control, "injectkey:W:2:2"))
                return Fail("the up action/modifiers did not reach InjectKey");

            const int invalidBefore = control.commandCount();
            const std::string longKeyBody =
                "{\"key\":\"" + std::string(33, 'a') + "\"}";
            const char* badKeyBodies[] = {
                "",
                "{}",
                "[]",
                "{\"key\":}",
                "{\"key\":null}",
                "{\"key\":12}",
                "{\"key\":true}",
                "{\"key\":\"\"}",
                "{\"key\":\"\\u00e9\"}",
                "{\"key\":\"F10\",\"action\":\"press\"}",
                "{\"key\":\"F10\",\"action\":\"\"}",
                "{\"key\":\"F10\",\"action\":7}",
                "{\"key\":\"F10\",\"modifiers\":\"ctrl\"}",
                "{\"key\":\"F10\",\"modifiers\":[\"win\"]}",
                "{\"key\":\"F10\",\"modifiers\":[1]}",
            };
            for (const char* body : badKeyBodies)
            {
                problem = CheckHttp(port, "input key invalid", "POST", "/game/input/key", body,
                                    400, {"{\"status\":400", "\"error\""});
                if (!problem.empty()) return Fail("input key body %s: %s", body, problem.c_str());
            }
            problem = CheckHttp(port, "input key long", "POST", "/game/input/key", longKeyBody,
                                400, {"{\"status\":400", "\"error\""});
            if (!problem.empty()) return Fail("%s", problem.c_str());
            if (control.commandCount() != invalidBefore)
                return Fail("a refused /game/input/key body reached the game thread");

            problem = CheckHttp(port, "input key unknown", "POST", "/game/input/key",
                                "{\"key\":\"BOGUS\"}", 400,
                                {"{\"status\":400", "unknown key", "BOGUS"});
            if (!problem.empty()) return Fail("%s", problem.c_str());
            if (!KeybindHasCommand(control, "injectkey-invalid:BOGUS"))
                return Fail("the unknown key did not reach InjectKey for validation");

            problem = CheckHttp(port, "input key extra property", "POST", "/game/input/key",
                                "{\"key\":\"F10\",\"extra\":1}", 200, {"{\"ok\":true"});
            if (!problem.empty()) return Fail("%s", problem.c_str());

            const int textBefore = control.commandCount();
            problem = CheckHttp(port, "input text", "POST", "/game/input/text",
                                "{\"text\":\"hello\"}", 200,
                                {"{\"ok\":true", "\"text\":\"hello\"",
                                 "\"events\":{\"keydown\":0,\"keyup\":0,\"text\":5}"});
            if (!problem.empty()) return Fail("%s", problem.c_str());
            if (control.commandCount() != textBefore + 1 ||
                !KeybindHasCommand(control, "injecttext:hello"))
                return Fail("POST /game/input/text did not call InjectText on the game thread");

            const std::string unicodeInput = "{\"text\":\"a\\u00e9\"}";
            const std::string unicodeNeedle = "\"text\":\"a\\u00E9\"";
            problem = CheckHttp(port, "input text unicode", "POST", "/game/input/text",
                                unicodeInput, 200,
                                {"{\"ok\":true", unicodeNeedle.c_str(),
                                 "\"events\":{\"keydown\":0,\"keyup\":0,\"text\":2}"});
            if (!problem.empty()) return Fail("%s", problem.c_str());
            if (!KeybindHasCommand(control, std::string("injecttext:a") + "\xc3" "\xa9"))
                return Fail("the UTF-8 text did not reach InjectText");

            const int textInvalidBefore = control.commandCount();
            std::string longTextBody = "{\"text\":\"";
            longTextBody.append(1025, 'a');
            longTextBody += "\"}";
            const char* badTextBodies[] = {
                "",
                "{}",
                "[]",
                "{\"text\":}",
                "{\"text\":null}",
                "{\"text\":12}",
                "{\"text\":false}",
                "{\"text\":\"\"}",
                "{\"text\":\"a\\u0000b\"}",
            };
            for (const char* body : badTextBodies)
            {
                problem = CheckHttp(port, "input text invalid", "POST", "/game/input/text", body,
                                    400, {"{\"status\":400", "\"error\""});
                if (!problem.empty()) return Fail("input text body %s: %s", body, problem.c_str());
            }
            problem = CheckHttp(port, "input text long", "POST", "/game/input/text", longTextBody,
                                400, {"{\"status\":400", "\"error\""});
            if (!problem.empty()) return Fail("%s", problem.c_str());
            if (control.commandCount() != textInvalidBefore)
                return Fail("a refused /game/input/text body reached the game thread");

            control.setInjectStatus(kCk2KeybindInject_Unavailable, kCk2KeybindInject_Unavailable);
            problem = CheckHttp(port, "input key unavailable", "POST", "/game/input/key",
                                "{\"key\":\"F10\"}", 503,
                                {"{\"status\":503", "standin inject key code 3"});
            if (!problem.empty()) return Fail("%s", problem.c_str());
            problem = CheckHttp(port, "input text unavailable", "POST", "/game/input/text",
                                "{\"text\":\"x\"}", 503,
                                {"{\"status\":503", "standin inject text code 3"});
            if (!problem.empty()) return Fail("%s", problem.c_str());

            control.setInjectStatus(kCk2KeybindInject_InvalidKey, kCk2KeybindInject_InvalidText);
            problem = CheckHttp(port, "input key invalid result", "POST", "/game/input/key",
                                "{\"key\":\"F10\"}", 400,
                                {"{\"status\":400", "standin inject key code 1"});
            if (!problem.empty()) return Fail("%s", problem.c_str());
            problem = CheckHttp(port, "input text invalid result", "POST", "/game/input/text",
                                "{\"text\":\"x\"}", 400,
                                {"{\"status\":400", "standin inject text code 2"});
            if (!problem.empty()) return Fail("%s", problem.c_str());

            control.setInjectStatus(kCk2KeybindInject_Faulted, kCk2KeybindInject_Faulted);
            problem = CheckHttp(port, "input key faulted", "POST", "/game/input/key",
                                "{\"key\":\"F10\"}", 503,
                                {"{\"status\":503", "standin inject key code 4"});
            if (!problem.empty()) return Fail("%s", problem.c_str());
            problem = CheckHttp(port, "input text faulted", "POST", "/game/input/text",
                                "{\"text\":\"x\"}", 503,
                                {"{\"status\":503", "standin inject text code 4"});
            if (!problem.empty()) return Fail("%s", problem.c_str());
            control.setInjectStatus(kCk2KeybindInject_Ok, kCk2KeybindInject_Ok);

            {
                const int mouseBefore = control.commandCount();
                problem = CheckHttp(port, "input mouse click", "POST", "/game/input/mouse",
                                    "{\"x\":285,\"y\":40}", 200,
                                    {"{\"ok\":true", "\"x\":285", "\"y\":40",
                                     "\"action\":\"click\"", "\"button\":\"left\"",
                                     "\"clicks\":1", "\"delta\":0", "\"events\":1",
                                     "\"scheduled\":2", "\"renderWidth\":2560",
                                     "\"renderHeight\":1080", "\"pointerActive\":true"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (control.commandCount() != mouseBefore + 1 ||
                    !KeybindHasCommand(control, "injectmouse:285:40:1:0:1:0"))
                    return Fail("POST /game/input/mouse did not call InjectMouse on the game thread");

                problem = CheckHttp(port, "input mouse move", "POST", "/game/input/mouse",
                                    "{\"x\":10,\"y\":20,\"action\":\"move\"}", 200,
                                    {"{\"ok\":true", "\"action\":\"move\"", "\"events\":1",
                                     "\"scheduled\":0"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (!KeybindHasCommand(control, "injectmouse:10:20:0:0:1:0"))
                    return Fail("the move action did not reach InjectMouse");

                problem = CheckHttp(port, "input mouse down right", "POST", "/game/input/mouse",
                                    "{\"x\":100,\"y\":200,\"action\":\"down\",\"button\":\"right\",\"clicks\":2}",
                                    200,
                                    {"{\"ok\":true", "\"action\":\"down\"",
                                     "\"button\":\"right\"", "\"clicks\":2", "\"events\":1",
                                     "\"scheduled\":1"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (!KeybindHasCommand(control, "injectmouse:100:200:2:1:2:0"))
                    return Fail("the down button/clicks did not reach InjectMouse");

                problem = CheckHttp(port, "input mouse up middle", "POST", "/game/input/mouse",
                                    "{\"x\":0,\"y\":1079,\"action\":\"up\",\"button\":\"middle\"}", 200,
                                    {"{\"ok\":true", "\"action\":\"up\"", "\"button\":\"middle\"",
                                     "\"events\":1", "\"scheduled\":1"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (!KeybindHasCommand(control, "injectmouse:0:1079:3:2:1:0"))
                    return Fail("the up action did not reach InjectMouse");

                problem = CheckHttp(port, "input mouse wheel", "POST", "/game/input/mouse",
                                    "{\"x\":1280,\"y\":540,\"action\":\"wheel\",\"delta\":-3}",
                                    200,
                                    {"{\"ok\":true", "\"action\":\"wheel\"", "\"delta\":-3",
                                     "\"events\":1", "\"scheduled\":1"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                if (!KeybindHasCommand(control, "injectmouse:1280:540:4:0:1:-3"))
                    return Fail("the wheel delta did not reach InjectMouse");

                problem = CheckHttp(port, "input mouse extra property", "POST", "/game/input/mouse",
                                    "{\"x\":1,\"y\":2,\"extra\":1}", 200, {"{\"ok\":true"});
                if (!problem.empty()) return Fail("%s", problem.c_str());

                const int mouseInvalidBefore = control.commandCount();
                const char* badMouseBodies[] = {
                    "",
                    "{}",
                    "[]",
                    "{\"x\":}",
                    "{\"x\":1}",
                    "{\"y\":2}",
                    "{\"x\":null,\"y\":2}",
                    "{\"x\":1,\"y\":null}",
                    "{\"x\":\"1\",\"y\":2}",
                    "{\"x\":1,\"y\":\"2\"}",
                    "{\"x\":1.5,\"y\":2}",
                    "{\"x\":-1,\"y\":2}",
                    "{\"x\":1,\"y\":-1}",
                    "{\"x\":1,\"y\":2,\"action\":\"press\"}",
                    "{\"x\":1,\"y\":2,\"action\":\"\"}",
                    "{\"x\":1,\"y\":2,\"action\":7}",
                    "{\"x\":1,\"y\":2,\"button\":\"back\"}",
                    "{\"x\":1,\"y\":2,\"button\":1}",
                    "{\"x\":1,\"y\":2,\"clicks\":0}",
                    "{\"x\":1,\"y\":2,\"clicks\":9}",
                    "{\"x\":1,\"y\":2,\"clicks\":1.5}",
                    "{\"x\":1,\"y\":2,\"clicks\":\"1\"}",
                    "{\"x\":1,\"y\":2,\"action\":\"wheel\"}",
                    "{\"x\":1,\"y\":2,\"action\":\"wheel\",\"delta\":0}",
                    "{\"x\":1,\"y\":2,\"action\":\"wheel\",\"delta\":33}",
                    "{\"x\":1,\"y\":2,\"action\":\"wheel\",\"delta\":-33}",
                    "{\"x\":1,\"y\":2,\"delta\":1.5}",
                };
                for (const char* body : badMouseBodies)
                {
                    problem = CheckHttp(port, "input mouse invalid", "POST", "/game/input/mouse",
                                        body, 400, {"{\"status\":400", "\"error\""});
                    if (!problem.empty())
                        return Fail("input mouse body %s: %s", body, problem.c_str());
                }
                if (control.commandCount() != mouseInvalidBefore)
                    return Fail("a refused /game/input/mouse body reached the game thread");

                control.setInjectMouseStatus(kCk2KeybindInject_InvalidPointer);
                problem = CheckHttp(port, "input mouse invalid pointer", "POST",
                                    "/game/input/mouse", "{\"x\":1,\"y\":2}", 400,
                                    {"{\"status\":400", "standin inject mouse code 5"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                control.setInjectMouseStatus(kCk2KeybindInject_OutOfBounds);
                problem = CheckHttp(port, "input mouse out of bounds", "POST",
                                    "/game/input/mouse", "{\"x\":99999,\"y\":2}", 400,
                                    {"{\"status\":400", "standin inject mouse code 6"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                control.setInjectMouseStatus(kCk2KeybindInject_Unavailable);
                problem = CheckHttp(port, "input mouse unavailable", "POST", "/game/input/mouse",
                                    "{\"x\":1,\"y\":2}", 503,
                                    {"{\"status\":503", "standin inject mouse code 3"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                control.setInjectMouseStatus(kCk2KeybindInject_Faulted);
                problem = CheckHttp(port, "input mouse faulted", "POST", "/game/input/mouse",
                                    "{\"x\":1,\"y\":2}", 503,
                                    {"{\"status\":503", "standin inject mouse code 4"});
                if (!problem.empty()) return Fail("%s", problem.c_str());
                control.setInjectMouseStatus(kCk2KeybindInject_Ok);
            }
            pump.Stop();
        }
        else if (unavailable)
        {
            HttpPump pump;
            pump.Start();
            std::string problem = CheckHttp(port, "input key unavailable plugin", "POST",
                                            "/game/input/key", "{\"key\":\"F10\"}", 503,
                                            {"{\"status\":503",
                                             "CK2KEYBIND is not available"});
            if (!problem.empty()) return Fail("%s", problem.c_str());
            problem = CheckHttp(port, "input text unavailable plugin", "POST",
                                "/game/input/text", "{\"text\":\"x\"}", 503,
                                {"{\"status\":503", "CK2KEYBIND is not available"});
            if (!problem.empty()) return Fail("%s", problem.c_str());
            problem = CheckHttp(port, "input mouse unavailable plugin", "POST",
                                "/game/input/mouse", "{\"x\":1,\"y\":2}", 503,
                                {"{\"status\":503", "CK2KEYBIND is not available"});
            if (!problem.empty()) return Fail("%s", problem.c_str());
            pump.Stop();
        }

        CloseCachedHttpConnection();
        const int stopResult = shutdown();
        Say("[test-host] keybind: Ck2NetHost_Shutdown -> %d\n", stopResult);
        if (stopResult != 0)
            return Fail("Ck2NetHost_Shutdown answered %d", stopResult);
        runtime.close(runtime.context);
        FreeLibrary(runtime.hostfxrModule);
        Say(active ? "[test-host] KEYBIND CHECKS PASSED\n"
                   : "[test-host] KEYBIND FALLBACK CHECKS PASSED\n");
        return 0;
    }
}

int wmain(int argc, wchar_t** argv)
{
    SetEnvironmentVariableW(L"CK2NET_TEST_TIMEOUT_SCALE", kTestTimeoutScaleText);
    if (argc >= 2 && std::wcscmp(argv[1], L"--http") == 0)
        return RunHttpTest(argc, argv, false);
    if (argc >= 2 && std::wcscmp(argv[1], L"--http-busy") == 0)
        return RunHttpTest(argc, argv, true);
    if (argc >= 2 && std::wcscmp(argv[1], L"--ui") == 0)
        return RunUiTest(argc, argv, "starting");
    if (argc >= 2 && std::wcscmp(argv[1], L"--ui-available") == 0)
        return RunUiTest(argc, argv, "available");
    if (argc >= 2 && std::wcscmp(argv[1], L"--ui-missing") == 0)
        return RunUiTest(argc, argv, "missing");
    if (argc >= 2 && std::wcscmp(argv[1], L"--ui-bad-export") == 0)
        return RunUiTest(argc, argv, "bad-export");
    if (argc >= 2 && std::wcscmp(argv[1], L"--ui-bad-version") == 0)
        return RunUiTest(argc, argv, "bad-version");
    if (argc >= 2 && std::wcscmp(argv[1], L"--ui-bad-table") == 0)
        return RunUiTest(argc, argv, "bad-table");
    if (argc >= 2 && std::wcscmp(argv[1], L"--ui-null-entry") == 0)
        return RunUiTest(argc, argv, "null-entry");
    if (argc >= 2 && std::wcscmp(argv[1], L"--ui-null-table") == 0)
        return RunUiTest(argc, argv, "null-table");
    if (argc >= 2 && std::wcscmp(argv[1], L"--ui-refuse-origin") == 0)
        return RunUiTest(argc, argv, "refuse-origin");
    if (argc >= 2 && std::wcscmp(argv[1], L"--ui-refuse-callbacks") == 0)
        return RunUiTest(argc, argv, "refuse-callbacks");
    if (argc >= 2 && std::wcscmp(argv[1], L"--ui-missing-getapi") == 0)
        return RunUiTest(argc, argv, "missing-getapi");
    if (argc >= 2 && std::wcscmp(argv[1], L"--ui-busy") == 0)
        return RunUiTest(argc, argv, "busy");

    if (argc >= 2 && std::wcscmp(argv[1], L"--keybind") == 0)
        return RunKeybindTest(argc, argv, "good");
    if (argc >= 2 && std::wcscmp(argv[1], L"--keybind-env") == 0)
        return RunKeybindTest(argc, argv, "env");
    if (argc >= 2 && std::wcscmp(argv[1], L"--keybind-missing") == 0)
        return RunKeybindTest(argc, argv, "missing");
    if (argc >= 2 && std::wcscmp(argv[1], L"--keybind-bad-export") == 0)
        return RunKeybindTest(argc, argv, "bad-export");
    if (argc >= 2 && std::wcscmp(argv[1], L"--keybind-bad-version") == 0)
        return RunKeybindTest(argc, argv, "bad-version");
    if (argc >= 2 && std::wcscmp(argv[1], L"--keybind-bad-table") == 0)
        return RunKeybindTest(argc, argv, "bad-table");
    if (argc >= 2 && std::wcscmp(argv[1], L"--keybind-null-entry") == 0)
        return RunKeybindTest(argc, argv, "null-entry");
    if (argc >= 2 && std::wcscmp(argv[1], L"--keybind-null-table") == 0)
        return RunKeybindTest(argc, argv, "null-table");
    if (argc >= 2 && std::wcscmp(argv[1], L"--keybind-refuse-callbacks") == 0)
        return RunKeybindTest(argc, argv, "refuse-callbacks");
    if (argc >= 2 && std::wcscmp(argv[1], L"--keybind-callbacks-v1") == 0)
        return RunKeybindTest(argc, argv, "callbacks-v1");
    if (argc >= 2 && std::wcscmp(argv[1], L"--keybind-unavailable") == 0)
        return RunKeybindTest(argc, argv, "unavailable");
    if (argc >= 2 && std::wcscmp(argv[1], L"--keybind-missing-getapi") == 0)
        return RunKeybindTest(argc, argv, "missing-getapi");

    if (argc < 2)
    {
        Say("usage: test-host.exe <mod folder> [<mod folder> ...]\n");
        return 1;
    }

    Say("[test-host] base members: fixture proof\n");
    const int baseFailures = ck2net::RunBaseFixtureCheck(&ReportBaseCheck);
    if (baseFailures != 0)
        return Fail("the base fixture check failed (%d)", baseFailures);

    Say("[test-host] character modifiers: fixture proof\n");
    const int modifierFailures = ck2net::RunModifierFixtureCheck(&ReportModifierCheck);
    if (modifierFailures != 0)
        return Fail("the modifier fixture check failed (%d)", modifierFailures);
    FakeCharacter = ck2net::ModifierFixtureCharacter();
    if (FakeCharacter == nullptr)
        return Fail("the modifier fixture left no character");

    Say("[test-host] modifier providers: fixture proof\n");
    const int providerFailures = ck2net::RunModifierProviderFixtureCheck(&ReportModifierProviderCheck);
    if (providerFailures != 0)
        return Fail("the modifier provider fixture check failed (%d)", providerFailures);

    Say("[test-host] modifier sources: fixture proof\n");
    const int sourceFailures = ck2net::RunModifierSourceFixtureCheck(&ReportModifierSourceCheck);
    if (sourceFailures != 0)
        return Fail("the modifier source fixture check failed (%d)", sourceFailures);

    Say("[test-host] modifier invalidation: fixture proof\n");
    const int invalidateFailures =
        ck2net::RunModifierInvalidateFixtureCheck(&ReportModifierInvalidateCheck);
    if (invalidateFailures != 0)
        return Fail("the modifier invalidation fixture check failed (%d)", invalidateFailures);

    std::wstring exeDir = ExeDirectory();
    std::wstring runtimeConfig = exeDir + L"\\managed\\ck2net.host.runtimeconfig.json";
    std::wstring hostAssembly = exeDir + L"\\managed\\ck2net.host.dll";

    std::wstring nativeDir = exeDir + L"\\managed";
    if (!SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_DEFAULT_DIRS))
        return Fail("SetDefaultDllDirectories failed (%lu)", GetLastError());
    if (AddDllDirectory(nativeDir.c_str()) == nullptr)
        return Fail("AddDllDirectory('%ls') failed (%lu)", nativeDir.c_str(), GetLastError());
    Say("[test-host] native search: %ls (AddDllDirectory)\n", nativeDir.c_str());

    wchar_t hostfxrPath[MAX_PATH];
    size_t hostfxrPathSize = MAX_PATH;
    int rc = get_hostfxr_path(hostfxrPath, &hostfxrPathSize, nullptr);
    if (rc != 0)
    {
        Say("[test-host] fatal: get_hostfxr_path -> 0x%08x\n", static_cast<unsigned>(rc));
        return 1;
    }
    Say("[test-host] hostfxr: %ls (nethost get_hostfxr_path)\n", hostfxrPath);

    HMODULE hostfxr = LoadLibraryW(hostfxrPath);
    if (hostfxr == nullptr)
    {
        Say("[test-host] fatal: LoadLibraryW(hostfxr) -> %lu\n", GetLastError());
        return 1;
    }

    using InitializeFn = hostfxr_initialize_for_runtime_config_fn;
    using GetDelegateFn = hostfxr_get_runtime_delegate_fn;
    using CloseFn = hostfxr_close_fn;
    InitializeFn initialize = Export<InitializeFn>(hostfxr, "hostfxr_initialize_for_runtime_config");
    GetDelegateFn getDelegate = Export<GetDelegateFn>(hostfxr, "hostfxr_get_runtime_delegate");
    CloseFn close = Export<CloseFn>(hostfxr, "hostfxr_close");
    if (initialize == nullptr || getDelegate == nullptr || close == nullptr)
        return 1;

    hostfxr_initialize_parameters parameters = {};
    parameters.size = sizeof(hostfxr_initialize_parameters);
    hostfxr_handle context = nullptr;
    rc = initialize(runtimeConfig.c_str(), &parameters, &context);
    Say("[test-host] initialize %ls -> 0x%08x\n", runtimeConfig.c_str(), static_cast<unsigned>(rc));
    if (rc < 0 || context == nullptr)
    {
        Say("[test-host] fatal: hostfxr could not initialize the runtime\n");
        return 2;
    }

    load_assembly_and_get_function_pointer_fn load = nullptr;
    rc = getDelegate(context, hdt_load_assembly_and_get_function_pointer, reinterpret_cast<void**>(&load));
    if (rc != 0 || load == nullptr)
    {
        Say("[test-host] fatal: hostfxr_get_runtime_delegate -> 0x%08x\n", static_cast<unsigned>(rc));
        return 3;
    }

    void* versionPointer = nullptr;
    void* sizePointer = nullptr;
    void* initializeHostPointer = nullptr;
    void* loadModPointer = nullptr;
    rc = load(hostAssembly.c_str(), L"Ck2Net.Host.HostEntry, ck2net.host",
              L"Ck2NetHost_Version", UNMANAGEDCALLERSONLY_METHOD, nullptr, &versionPointer);
    if (rc != 0)
    {
        Say("[test-host] fatal: Ck2NetHost_Version -> 0x%08x\n", static_cast<unsigned>(rc));
        return 4;
    }
    rc = load(hostAssembly.c_str(), L"Ck2Net.Host.HostEntry, ck2net.host",
              L"Ck2NetHost_SizeOfTable", UNMANAGEDCALLERSONLY_METHOD, nullptr, &sizePointer);
    if (rc != 0)
    {
        Say("[test-host] fatal: Ck2NetHost_SizeOfTable -> 0x%08x\n", static_cast<unsigned>(rc));
        return 4;
    }
    rc = load(hostAssembly.c_str(), L"Ck2Net.Host.HostEntry, ck2net.host",
              L"Ck2NetHost_Initialize", UNMANAGEDCALLERSONLY_METHOD, nullptr, &initializeHostPointer);
    if (rc != 0)
    {
        Say("[test-host] fatal: Ck2NetHost_Initialize -> 0x%08x\n", static_cast<unsigned>(rc));
        return 4;
    }
    rc = load(hostAssembly.c_str(), L"Ck2Net.Host.HostEntry, ck2net.host",
              L"Ck2NetHost_LoadMod", UNMANAGEDCALLERSONLY_METHOD, nullptr, &loadModPointer);
    if (rc != 0)
    {
        Say("[test-host] fatal: Ck2NetHost_LoadMod -> 0x%08x\n", static_cast<unsigned>(rc));
        return 4;
    }

    int abiVersion = reinterpret_cast<int(__cdecl*)()>(versionPointer)();
    int tableSize = reinterpret_cast<int(__cdecl*)()>(sizePointer)();
    Say("[test-host] host: Ck2NetHost_Version -> %d, Ck2NetHost_SizeOfTable -> %d bytes\n",
        abiVersion, tableSize);
    if (abiVersion != kExpectedVersion)
        return Fail("the host speaks ABI version %d, this harness is built for %d", abiVersion,
                    kExpectedVersion);
    if (tableSize != static_cast<int>(sizeof(Table)))
    {
        Say("[test-host] fatal: this harness is built for a %d-byte table\n",
            static_cast<int>(sizeof(Table)));
        return 4;
    }

    auto* table = static_cast<Table*>(std::calloc(1, static_cast<size_t>(tableSize)));
    if (table == nullptr)
    {
        Say("[test-host] fatal: out of memory for the table\n");
        return 4;
    }

    // Bind reads the version int first and refuses each older shape rather than copying it out
    // of the smaller allocation. The four version bytes end a page whose successor is
    // PAGE_NOACCESS, so an over-read faults instead of landing in slack.
    SYSTEM_INFO systemInfo{};
    GetSystemInfo(&systemInfo);
    const size_t page = systemInfo.dwPageSize;
    auto* guard = static_cast<unsigned char*>(
        VirtualAlloc(nullptr, page * 2, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (guard == nullptr)
    {
        Say("[test-host] fatal: no memory for the version-1 guard test\n");
        return 4;
    }
    DWORD previousProtection = 0;
    VirtualProtect(guard + page, page, PAGE_NOACCESS, &previousProtection);
    int badVersion = 0;
    int badResult = 0;
    for (int oldVersionValue = 1; oldVersionValue < kExpectedVersion; ++oldVersionValue)
    {
        int* oldVersion = reinterpret_cast<int*>(guard + page - sizeof(int));
        *oldVersion = oldVersionValue;
        int oldResult = reinterpret_cast<int(__cdecl*)(void*)>(initializeHostPointer)(oldVersion);
        Say("[test-host] host: Ck2NetHost_Initialize(v%d, 4 bytes at a guard page) -> %d\n",
            oldVersionValue, oldResult);
        if (oldResult != 2 && badVersion == 0)
        {
            badVersion = oldVersionValue;
            badResult = oldResult;
        }
    }
    VirtualFree(guard, 0, MEM_RELEASE);
    if (badVersion != 0)
        return Fail("a version %d table returned %d, expected 2", badVersion, badResult);

    table->Version = abiVersion;
    FillTable(table);
    g_buildingStandin = table->RegisterBuilding;
    table->RegisterBuilding = &CaptureRegisterBuilding;
    SeedTargetStandIns();

    int hostResult = reinterpret_cast<int(__cdecl*)(void*)>(initializeHostPointer)(table);
    Say("[test-host] host: Ck2NetHost_Initialize -> %d\n", hostResult);
    if (hostResult != 0)
    {
        Say("[test-host] fatal: the managed host did not attach, no mod is loaded\n");
        return 5;
    }

    // The three global flag rows are wired to their stand-ins: the probe answers 0 and the writes
    // log their name and do nothing.
    if (table->HasGlobalFlag("table_probe") != 0)
        return Fail("the HasGlobalFlag table stand-in answered nonzero");
    table->SetGlobalFlag("table_probe");
    table->ClearGlobalFlag("table_probe");
    Say("[test-host] global flags: the three table words reach their stand-ins\n");

    // The three modifier duration rows reach the fixture's modifier engine.
    {
        int days = -2;
        if (table->ModifierDaysLeft(FakeCharacter, "student_of_strategy", &days) != 0 ||
            days != -2)
            return Fail("the ModifierDaysLeft table word answered for an unheld modifier");
        if (table->AddModifier(FakeCharacter, "student_of_strategy", 10, 0) != 1)
            return Fail("the fixture refused a timed modifier before the duration rows");
        if (table->ModifierDaysLeft(FakeCharacter, "student_of_strategy", &days) != 1 ||
            days != 10)
            return Fail("ModifierDaysLeft did not report the 10 days the add set (reported %d)",
                        days);
        if (table->ModifierReduceDays(FakeCharacter, "student_of_strategy", 3, &days) != 1 ||
            days != 7)
            return Fail("ModifierReduceDays did not take 3 days off (reported %d)", days);
        if (table->ModifierExtendDays(FakeCharacter, "student_of_strategy", 5, &days) != 1 ||
            days != 12)
            return Fail("ModifierExtendDays did not add 5 days (reported %d)", days);
        if (table->ModifierReduceDays(FakeCharacter, "student_of_strategy", 12, &days) != 2)
            return Fail("ModifierReduceDays did not remove the modifier at zero");
        if (table->HasModifier(FakeCharacter, "student_of_strategy") != 0)
            return Fail("the modifier survived a reduce to zero");
        Say("[test-host] modifier duration: the three table words reach their stand-ins\n");
    }

    // The four timed-flag rows reach the stand-ins: the read writes outDays and answers held.
    {
        int days = -2;
        if (table->FlagDaysLeft(FakeCharacter, "table_probe", &days) != 1 || days != 3)
            return Fail("the FlagDaysLeft table stand-in did not answer 3 days");
        table->SetTimedFlag(FakeCharacter, "table_probe", 4);
        if (table->ReduceFlagDays(FakeCharacter, "table_probe", 1, &days) != 1 || days != 1)
            return Fail("the ReduceFlagDays table stand-in did not answer changed");
        if (table->ExtendFlagDays(FakeCharacter, "table_probe", 2, &days) != 1 || days != 2)
            return Fail("the ExtendFlagDays table stand-in did not answer changed");
        Say("[test-host] timed flags: the four table words reach their stand-ins\n");
    }

    // The four artifact rows reach the stand-ins: the name rows record the name, ArtifactSet
    // writes the id, name and the two bytes and answers the live count.
    {
        if (table->HasArtifact(FakeCharacter, "crown") != 1 ||
            table->HasArtifact(FakeCharacter, "none") != 0)
            return Fail("the HasArtifact table stand-in did not answer present/absent");
        if (table->AddArtifact(FakeCharacter, "crown") != 1 ||
            table->DestroyArtifact(FakeCharacter, "crown") != 1)
            return Fail("the AddArtifact or DestroyArtifact table stand-in did not answer 1");
        int id = -1;
        char name[32] = {};
        unsigned char active = 0;
        unsigned char equipped = 0;
        if (table->ArtifactSet(FakeCharacter, 0, &id, name, static_cast<int>(sizeof(name)),
                               &active, &equipped) != 1 ||
            id != 101 || std::strcmp(name, "iron_crown") != 0 || active != 1 || equipped != 1)
            return Fail("the ArtifactSet table stand-in did not answer the entry");
        Say("[test-host] artifacts: the four table words reach their stand-ins\n");
    }

    int hostResultAgain = reinterpret_cast<int(__cdecl*)(void*)>(initializeHostPointer)(table);
    Say("[test-host] host: Ck2NetHost_Initialize (again) -> %d\n", hostResultAgain);
    if (hostResultAgain != 0)
        return Fail("a second Ck2NetHost_Initialize returned %d, expected 0", hostResultAgain);

    void* verifyPointer = nullptr;
    rc = load(hostAssembly.c_str(), L"Ck2Net.Host.ClauseSelfTest, ck2net.host",
              L"Ck2NetHost_VerifyClause", UNMANAGEDCALLERSONLY_METHOD, nullptr, &verifyPointer);
    if (rc != 0 || verifyPointer == nullptr)
    {
        Say("[test-host] fatal: Ck2NetHost_VerifyClause -> 0x%08x\n", static_cast<unsigned>(rc));
        return 4;
    }

    BuildStandInEngine();
    int clauseBound = Ck2NetClause_Initialize(&g_standInEngine);
    Ck2NetClauseApi clauseApi = {};
    Ck2NetClause_FillApi(&clauseApi);
    Say("[test-host] clause: Ck2NetClause_Initialize -> %d (engine v%d, %d-byte trigger, %d-byte effect)\n",
        clauseBound, g_standInEngine.version, static_cast<int>(kStandInTriggerBase),
        static_cast<int>(kStandInEffectBase));
    if (clauseBound != CK2NET_CLAUSE_BOUND)
        return Fail("the clause engine stand-ins were refused");

    int clauseResult = reinterpret_cast<int(__cdecl*)(const Ck2NetClauseApi*, void*)>(verifyPointer)(
        &clauseApi, reinterpret_cast<void*>(&HarnessParentRun));
    Say("[test-host] clause: Ck2NetHost_VerifyClause -> %d\n", clauseResult);
    if (clauseResult != 0)
        return Fail("the clause harness failed (%d)", clauseResult);
    if (clauseApi.liveCount() != 0 || clauseApi.allocationCount() != clauseApi.freeCount())
        return Fail("clause memory did not balance: live %d, allocations %d, frees %d",
                    clauseApi.liveCount(), clauseApi.allocationCount(), clauseApi.freeCount());
    if (clauseApi.baseDestructionCount() == 0)
        return Fail("no clause chained to the engine base destructor");
    if (clauseApi.useAfterDestroyCount() == 0)
        return Fail("the use-after-destroy tripwire never fired");

    Say("[test-host] clause stand-ins: %d ctors, %d base dtors, %d block dtors, %d walked children\n",
        g_clauseCtorCalls, g_clauseBaseDtorCalls, g_blockDtorCalls, g_walkerChildren);
    if (g_clauseBaseDtorCalls != clauseApi.baseDestructionCount())
        return Fail("the engine base destructor ran %d time(s), the clause counted %d",
                    g_clauseBaseDtorCalls, clauseApi.baseDestructionCount());
    if (g_clauseCtorCalls != clauseApi.allocationCount())
        return Fail("the engine ctor ran %d time(s), the clause allocated %d",
                    g_clauseCtorCalls, clauseApi.allocationCount());

    int loaded = 0;
    int rejected = 0;
    for (int index = 1; index < argc; ++index)
    {
        std::wstring modPath = argv[index];
        char utf8[MAX_PATH * 4];
        int written = WideCharToMultiByte(CP_UTF8, 0, modPath.c_str(), -1, utf8,
                                          static_cast<int>(sizeof(utf8)), nullptr, nullptr);
        if (written == 0)
        {
            Say("[test-host] fatal: could not encode the path %ls\n", modPath.c_str());
            return 1;
        }

        int errorsBefore = g_errorLogs;
        int loudBefore = g_loudLogs;
        int triggersBefore = static_cast<int>(g_triggers.size());
        int effectsBefore = static_cast<int>(g_effects.size());
        int decisionsBefore = static_cast<int>(g_decisions.size());
        int eventsBefore = static_cast<int>(g_events.size());
        int preservedBefore = g_preservedRegistrations;
        int immediateRefusalsBefore = g_eventImmediateRefusals;
        Say("[test-host] load mod: %ls\n", modPath.c_str());
        int result = reinterpret_cast<int(__cdecl*)(const char*)>(loadModPointer)(utf8);
        Say("[test-host] load mod -> %d\n", result);

        if (result == 0)
            ++loaded;
        else
            ++rejected;

        if (result == 2)
            return Fail("the folder '%ls' held no mod assembly", modPath.c_str());
        if (g_eventImmediateRefusals != immediateRefusalsBefore)
            return Fail("mod '%ls' asked the immediate table for %d immediate(s) it refused - "
                        "the engine keeps every event's immediate",
                        modPath.c_str(), g_eventImmediateRefusals - immediateRefusalsBefore);

        if (LastSegmentIs(modPath, L"good") && result != 0)
            return Fail("the good fixture was rejected (result %d)", result);
        if (LastSegmentIs(modPath, L"bad"))
        {
            if (result != 1)
                return Fail("the bad fixture returned %d, expected 1", result);
            if (g_errorLogs == errorsBefore)
                return Fail("the bad fixture was rejected with nothing logged at level 2");
        }
        if (result != 0 && g_loudLogs == loudBefore)
            return Fail("a mod was rejected with nothing logged at level 1 or 2");
        if (result == 0 && LastSegmentIs(modPath, L"native-dup") && g_loudLogs == loudBefore)
            return Fail("the native-dup fixture configured without the one-copy warning");
        if (result == 0 && LastSegmentIs(modPath, L"preserved") &&
            g_preservedRegistrations - preservedBefore != 2)
            return Fail("the preserved fixture reached the table with %d preserved-id "
                        "registration(s), expected 2 (derived at 1000, named at 1055)",
                        g_preservedRegistrations - preservedBefore);

        if (result == 0)
        {
            for (int slot = triggersBefore; slot < static_cast<int>(g_triggers.size()); ++slot)
                g_triggers[slot].live = true;
            for (int slot = effectsBefore; slot < static_cast<int>(g_effects.size()); ++slot)
                g_effects[slot].live = true;
            for (int slot = decisionsBefore; slot < static_cast<int>(g_decisions.size()); ++slot)
                g_decisions[slot].live = true;
            for (int slot = eventsBefore; slot < static_cast<int>(g_events.size()); ++slot)
                g_events[slot].live = true;
        }
        else
        {
            int leftLive = (static_cast<int>(g_triggers.size()) - triggersBefore) +
                           (static_cast<int>(g_effects.size()) - effectsBefore);
            Say("[test-host] %d registration(s) left live by a rejected mod\n", leftLive);
        }

        Say("[test-host] registered so far: %d trigger(s), %d effect(s), %d decision(s), %d event(s)\n",
            static_cast<int>(g_triggers.size()), static_cast<int>(g_effects.size()),
            static_cast<int>(g_decisions.size()), static_cast<int>(g_events.size()));
    }

    int invokedTriggers = 0;
    int trueTriggers = 0;
    bool goodDemesneFailed = false;
    bool goodSiblingsFailed = false;
    bool goodProvinceScopeFailed = false;
    bool goodPrimaryTitleFailed = false;
    int nativeFixtureBodies = 0;
    bool nativeFixtureFailed = false;
    bool goodDelayedFireInvoked = false;
    bool goodBoreInvoked = false;
    bool goodCustomModifierInvoked = false;
    bool goodDynamicModifierInvoked = false;
    bool goodTargetReadInvoked = false;
    bool goodRoundTripInvoked = false;
    bool goodFireFromInvoked = false;
    g_primaryTitleAnswer = FakeTitleCounty;
    for (const Registration& registration : g_triggers)
    {
        if (!registration.live || registration.body == nullptr)
            continue;
        auto body = reinterpret_cast<unsigned char(__cdecl*)(void*, void*, void*)>(registration.body);
        unsigned char result = body(FakeCharacter, nullptr, registration.state);
        Say("[test-host] invoke trigger %s -> %u\n", registration.name.c_str(),
            static_cast<unsigned>(result));
        ++invokedTriggers;
        if (result != 0)
            ++trueTriggers;
        if (registration.name == "native_call" || registration.name == "native_dup_call")
        {
            ++nativeFixtureBodies;
            if (result == 0)
                nativeFixtureFailed = true;
        }
        if (registration.name == "good_demesne" && result == 0)
            goodDemesneFailed = true;
        if (registration.name == "good_siblings" && result == 0)
            goodSiblingsFailed = true;
        if (registration.name == "good_province_scope" && result == 0)
            goodProvinceScopeFailed = true;
        if (registration.name == "good_primary_title" && result == 0)
            goodPrimaryTitleFailed = true;
    }
    g_primaryTitleAnswer = nullptr;
    if (goodPrimaryTitleFailed)
        return Fail("the good_primary_title trigger answered 0 - Character.PrimaryTitle did not "
                    "resolve the landed fixture's county title (Id 0, Mopsouestia, County) or an "
                    "unlanded/empty handle did not answer the empty Title");
    if (goodDemesneFailed)
        return Fail("the good_demesne trigger answered 0 - the DemesneProvinces container did "
                    "not round-trip through the shipped table (one county of three titles, "
                    "province id 7)");
    if (goodSiblingsFailed)
        return Fail("the good_siblings trigger answered 0 - the Siblings container or Any did "
                    "not walk two elements in order (not-AI then AI through the table)");
    if (goodProvinceScopeFailed)
        return Fail("the good_province_scope trigger answered 0 - Character.HasTier, "
                    "Character.CapitalHolding or Character.Capital.TechLevel did not reach the "
                    "table's stand-ins");

    // defined_text: the fixture's four providers. good_text puts a triggered entry ahead of an
    // unconditional one with Random = false, so the first qualifying entry returns the triggered
    // key; fallback_only has no qualifying entry and answers its fallback; the random pair proves
    // the inverted use_first_valid changes the choice. The bodies are the port's own, called here
    // the way the engine calls a clause.
    if (const DefinedTextRecord* text = FindDefinedText("good_text"))
    {
        if (text->keys.size() != 2 || text->keys[0] != "good_text_first" ||
            text->keys[1] != "good_text_second" || text->triggered[0] != 1 ||
            text->triggered[1] != 0 || text->fallback != "good_text_fallback" ||
            text->random)
            return Fail("good_text reached the table as %zu entr%s (triggered %u/%u, fallback "
                        "'%s', random %d) - expected good_text_first (triggered), "
                        "good_text_second (unconditional), fallback good_text_fallback and "
                        "Random = false",
                        text->keys.size(), text->keys.size() == 1 ? "y" : "ies",
                        text->keys.empty() ? 0 : static_cast<unsigned>(text->triggered[0]),
                        text->keys.size() < 2 ? 0 : static_cast<unsigned>(text->triggered[1]),
                        text->fallback.c_str(), text->random ? 1 : 0);
        if (text->chosen != "good_text_first")
            return Fail("good_text chose '%s' - the trigger-bearing entry ahead of the "
                        "unconditional one must be the engine's first valid answer",
                        text->chosen.c_str());
        const DefinedTextRecord* fallbackOnly = FindDefinedText("good_text_fallback_only");
        if (fallbackOnly == nullptr || fallbackOnly->chosen != "good_text_fallback")
            return Fail("good_text_fallback_only chose '%s' - with no qualifying entry the "
                        "fallback must answer",
                        fallbackOnly != nullptr ? fallbackOnly->chosen.c_str() : "(no provider)");

        // Random = false is the inverted use_first_valid. The pair carries the same two qualifying
        // entries, weight 1 then 5: random_off answers the first (lighter) entry, random_on's
        // weighted choice takes the heavier one, so the flag changes the choice rather than being
        // carried and ignored.
        const DefinedTextRecord* randomOff = FindDefinedText("good_text_random_off");
        const DefinedTextRecord* randomOn = FindDefinedText("good_text_random_on");
        if (randomOff == nullptr || randomOn == nullptr)
            return Fail("the random_off/random_on defined_text pair did not reach the table");
        if (randomOff->random || !randomOn->random)
            return Fail("the random flag reached the table inverted (random_off %d, random_on %d)",
                        randomOff->random ? 1 : 0, randomOn->random ? 1 : 0);
        if (randomOff->weights.size() != 2 || randomOff->weights[0] != 1 ||
            randomOff->weights[1] != 5 || randomOn->weights.size() != 2 ||
            randomOn->weights[0] != 1 || randomOn->weights[1] != 5)
            return Fail("the random pair did not carry its weights 1 then 5");
        if (randomOff->chosen != "good_text_first_light")
            return Fail("Random = false chose '%s' - it must answer the first qualifying entry "
                        "(the weight-1 one), not the heaviest",
                        randomOff->chosen.c_str());
        if (randomOn->chosen != "good_text_heavy")
            return Fail("Random = true chose '%s' - the weighted choice must take the weight-5 "
                        "entry, so the pair proves the flag changes the choice",
                        randomOn->chosen.c_str());
    }

    // The clause itself: the Good fixture's building potential is FROM = { tier = KING
    // capital_holding = { title = FROMFROM } } - the FROM/capital_holding/title chain of
    // ct_rep_arsenal_1 (game:common/buildings/00_buildings.txt#L142-L150) with the
    // is_merchant_republic test replaced by tier = KING - and its trigger reads
    // TECH_CITY_CONSTRUCTION >= 4 like ct_rep_arsenal_2 (#L173). The host keeps the two bodies
    // RegisterBuilding was handed and calls them here the way the engine would; the stand-ins
    // answer a kingdom whose capital holding FROMFROM holds.
    if (g_goodFixtureSeen && !g_buildingFixtureFound)
        return Fail("the Good fixture registered no building - its from_clause_1 declaration is "
                    "missing, so the clause check has nothing to answer");
    if (g_buildingFixtureFound)
    {
        if (g_buildingCount != 1)
            return Fail("the good fixture registered %d building(s), expected 1 - its single "
                        "from_clause_1 declaration", g_buildingCount);
        if (FindBuildingClause("from_clause_1") == nullptr)
            return Fail("from_clause_1 is not in the building registry");
        auto value = [](const char* script) -> long long {
            for (const auto& entry : g_fromClauseValues)
                if (entry.first == script) return entry.second;
            return -1;
        };
        if (g_fromClauseFields != 11 || g_fromClauseDesc != "from_clause_1_desc")
            return Fail("from_clause_1 reached the host with %d field(s) and desc '%s', expected "
                        "11 - holding plus the source's ten - and from_clause_1_desc",
                        g_fromClauseFields, g_fromClauseDesc.c_str());
        if (value("gold_cost") != 200000 || value("build_time") != 730 ||
            value("ai_creation_factor") != 70 || value("extra_tech_building_start") != 100000 ||
            value("add_number_to_name") != 0 || value("liege_piety") != 250 ||
            value("economy_techpoints") != 20 || value("military_techpoints") != 10 ||
            value("culture_techpoints") != 50)
            return Fail("from_clause_1's numbers reached the host as gold %lld, time %lld, ai "
                        "%lld, extra %lld, number-to-name %lld, piety %lld, economy %lld, "
                        "military %lld, culture %lld - expected 200000/730/70/100000/0/250/20/"
                        "10/50",
                        value("gold_cost"), value("build_time"), value("ai_creation_factor"),
                        value("extra_tech_building_start"), value("add_number_to_name"),
                        value("liege_piety"), value("economy_techpoints"),
                        value("military_techpoints"), value("culture_techpoints"));
    }

    if (g_buildingFixtureFound &&
        (g_buildingPotentialBody == nullptr || g_buildingTriggerBody == nullptr))
        return Fail("RegisterBuilding kept no potential/trigger body for from_clause_1 (saw "
                    "'%s', potential %d, trigger %d) - the clause is not written in C#",
                    g_buildingClauseName.c_str(),
                    g_buildingPotentialBody != nullptr ? 1 : 0,
                    g_buildingTriggerBody != nullptr ? 1 : 0);
    if (g_buildingFixtureFound)
    {
        auto potential = reinterpret_cast<unsigned char(__cdecl*)(void*, void*, void*)>(
            g_buildingPotentialBody);
        auto clauseTrigger = reinterpret_cast<unsigned char(__cdecl*)(void*, void*, void*)>(
            g_buildingTriggerBody);
        g_rulerCharacter = FakeRuler;
        g_fromfromCharacter = FakeHolding;
        g_kingdomHolder = FakeHolding;
        g_tierAnswer = 4;  // Kingdom
        g_provinceTechAnswer = 4;  // the arsenal's gate
        const unsigned char holds = potential(FakeCharacter, nullptr, g_buildingPotentialState);
        const unsigned char gated = clauseTrigger(FakeCharacter, nullptr, g_buildingTriggerState);
        Say("[test-host] building %s potential -> %u, trigger -> %u\n",
            g_buildingClauseName.c_str(), static_cast<unsigned>(holds),
            static_cast<unsigned>(gated));
        g_tierAnswer = 3;  // Duchy, the good_province_scope answer
        const unsigned char ducal = potential(FakeCharacter, nullptr, g_buildingPotentialState);
        g_tierAnswer = 4;
        g_kingdomHolder = FakeOtherCharacter;
        const unsigned char foreign = potential(FakeCharacter, nullptr, g_buildingPotentialState);
        g_kingdomHolder = FakeHolding;
        g_provinceTechAnswer = 3;
        const unsigned char shortOf = clauseTrigger(FakeCharacter, nullptr,
                                                    g_buildingTriggerState);
        g_rulerCharacter = nullptr;
        g_fromfromCharacter = nullptr;
        g_kingdomHolder = nullptr;
        g_tierAnswer = 3;
        g_provinceTechAnswer = 3;
        if (holds != 1)
            return Fail("the C# clause FROM = { tier = KING capital_holding = { title = FROMFROM "
                        "} } answered 0 for a kingdom whose capital holding FROMFROM holds - "
                        "HasTier, CapitalHolding or Holder did not reach the table");
        if (ducal != 0)
            return Fail("the clause answered 1 for a duchy - the tier arm is not part of the "
                        "answer");
        if (foreign != 0)
            return Fail("the clause answered 1 with the capital holding held by another "
                        "character - title = FROMFROM is not compared");
        if (gated != 1)
            return Fail("the clause's trigger answered 0 at TECH_CITY_CONSTRUCTION 4 for >= 4 - "
                        "the province technology read did not reach the table");
        if (shortOf != 0)
            return Fail("the clause's trigger answered 1 at level 3 for >= 4 - the comparison is "
                        "not the level");
    }

    // The port's 24 definitions: the sample registers every one with its numbers, and ca_library's
    // bag is the source's ten values in the units the engine stores (x1000 for the costs, plain
    // days for build_time, the plain integer for ai_creation_factor).
    if (g_sampleBuildings > 0) {
        if (g_sampleBuildings != 24)
            return Fail("the sample registered %d building definition(s), expected 24",
                        g_sampleBuildings);
        if (g_sampleOrdersDup || g_sampleOrders != 24)
            return Fail("the 24 definitions carry %d distinct order(s)%s - the kind is saved by "
                        "name and ordinal, so every declaration needs its own",
                        g_sampleOrders, g_sampleOrdersDup ? " and at least one is missing or twice" : "");
        auto value = [](const char* script) -> long long {
            for (const auto& entry : g_caLibraryValues)
                if (entry.first == script) return entry.second;
            return -1;
        };
        if (g_caLibraryFields != 11 || !g_caLibraryPotential || !g_caLibraryTrigger)
            return Fail("ca_library reached the host with %d field(s) (potential %d, trigger %d), "
                        "expected 11 - holding plus the source's ten - and both clauses",
                        g_caLibraryFields, g_caLibraryPotential ? 1 : 0,
                        g_caLibraryTrigger ? 1 : 0);
        if (value("gold_cost") != 350000 || value("build_time") != 1100 ||
            value("ai_creation_factor") != 90 || value("extra_tech_building_start") != 100000 ||
            value("add_number_to_name") != 0 || value("liege_piety") != 250 ||
            value("economy_techpoints") != 20 || value("military_techpoints") != 10 ||
            value("culture_techpoints") != 50 || g_caLibraryDesc != "ca_library_desc")
            return Fail("ca_library's numbers reached the host as gold %lld, time %lld, ai %lld, "
                        "extra %lld, number-to-name %lld, piety %lld, economy %lld, military %lld, "
                        "culture %lld, desc '%s' - the source is 350000/1100/90/100000/0/250/"
                        "20/10/50 and ca_library_desc",
                        value("gold_cost"), value("build_time"), value("ai_creation_factor"),
                        value("extra_tech_building_start"), value("add_number_to_name"),
                        value("liege_piety"), value("economy_techpoints"),
                        value("military_techpoints"), value("culture_techpoints"),
                        g_caLibraryDesc.c_str());

        // The sample's own clause bodies, answered through the table. Each body is the one the mod
        // registered; the stand-ins are arranged per case.
        auto clause = [](const char* name, bool potential) -> unsigned char {
            const BuildingClauseBodies* bodies = FindBuildingClause(name);
            if (bodies == nullptr) return 0;
            void* body = potential ? bodies->potentialBody : bodies->triggerBody;
            void* state = potential ? bodies->potentialState : bodies->triggerState;
            if (body == nullptr) return 0;
            return reinterpret_cast<unsigned char(__cdecl*)(void*, void*, void*)>(body)(
                FakeCharacter, nullptr, state);
        };
        if (FindBuildingClause("ca_library") == nullptr ||
            FindBuildingClause("fp_study") == nullptr ||
            FindBuildingClause("ca_garden_2") == nullptr)
            return Fail("the sample's ca_library, fp_study or ca_garden_2 bodies did not reach "
                        "the host");

        // ca_library (castle): FROM = { OR = { tier = KING tier = EMPEROR ai = no }
        // capital_holding = { title = FROMFROM } } - the capital arm (the capital holding's title
        // is the FROMFROM title), then the FROMFROM = { has_building = ca_library } arm on the
        // building's own holding.
        g_rulerCharacter = FakeVassalA;  // ai = no (StubAi answers 0 for this character)
        g_tierAnswer = 4;  // Kingdom
        g_fromfromTitle = FakeTitleKingdom;  // the building's holding title is the capital's
        g_buildingHasTitle = FakeTitleKingdom;
        g_buildingHasNames.clear();
        g_buildingHasNames.push_back("ca_library");
        if (clause("ca_library", true) != 1)
            return Fail("ca_library's potential answered 0 for a king whose capital holding is "
                        "the building's holding - the castle capital arm is not reached");
        g_fromfromTitle = FakeTitleCounty;  // the building is not in the capital holding
        g_buildingHasTitle = FakeTitleCounty;
        g_buildingHasNames.clear();
        if (clause("ca_library", true) != 0)
            return Fail("ca_library's potential answered 1 for a king whose capital holding's "
                        "title is not FROMFROM - title = FROMFROM is not compared");
        g_tierAnswer = 3;  // Duchy: the tier arm is false; only FROMFROM decides
        g_buildingHasNames.push_back("ca_library");
        if (clause("ca_library", true) != 1)
            return Fail("ca_library's potential answered 0 for a duke whose own holding (title "
                        "not the capital's) holds ca_library - FROMFROM = { has_building } did "
                        "not read the FROMFROM title");
        g_buildingHasTitle = FakeTitleKingdom;  // the capital holds it; the building's holding does not
        if (clause("ca_library", true) != 0)
            return Fail("ca_library's potential answered 1 from the capital holding's buildings "
                        "when the FROMFROM title is another holding");
        // trigger = { TECH_CONSTRUCTION = 0 }: the holding province's level.
        g_provinceTechAnswer = 0;
        if (clause("ca_library", false) != 1)
            return Fail("ca_library's trigger answered 0 at TECH_CONSTRUCTION 0 for >= 0");
        g_provinceTechAnswer = 0;

        // fp_study (family palace): OR = { FROM = { OR = { tier = DUKE tier = KING tier = EMPEROR }
        // } FROMFROM = { has_building = ca_study } } - the tier arm, then the palace's own arm.
        g_tierAnswer = 3;  // Duchy
        g_buildingHasTitle = nullptr;
        g_buildingHasNames.clear();
        if (clause("fp_study", true) != 1)
            return Fail("fp_study's potential answered 0 for a duke - the family palace's tier "
                        "arm is not reached");
        g_tierAnswer = 2;  // County: below the source's three tiers
        g_fromfromTitle = FakeTitleCounty;  // the palace holding's own title
        g_buildingHasTitle = FakeTitleCounty;
        if (clause("fp_study", true) != 0)
            return Fail("fp_study's potential answered 1 for a count with no study in the palace");
        g_buildingHasNames.push_back("ca_study");
        if (clause("fp_study", true) != 1)
            return Fail("fp_study's potential answered 0 for a count whose family palace holds "
                        "ca_study - the palace arm is not read");
        g_buildingHasTitle = FakeTitleEmpire;  // the family_palace link's title holds it instead
        if (clause("fp_study", true) != 0)
            return Fail("fp_study's potential answered 1 from the family_palace link's title "
                        "when the FROMFROM title is another holding");

        // ca_garden_2 (castle): OR = { FROM = { ... tier ... } FROMFROM = { has_building =
        // ca_garden_2 } } - the upgrade arm on a holding that is not the ruler's capital: the
        // capital_holding link answers FakeTitleKingdom while FROMFROM is the building's own
        // holding title FakeTitleCounty, and only FakeTitleCounty holds ca_garden_2.
        g_tierAnswer = 3;  // Duchy, so the first arm is false either way
        g_fromfromTitle = FakeTitleCounty;
        g_buildingHasTitle = FakeTitleCounty;
        g_buildingHasNames.clear();
        g_buildingHasNames.push_back("ca_garden_2");
        if (clause("ca_garden_2", true) != 1)
            return Fail("ca_garden_2's upgrade arm answered 0 with ca_garden_2 in its own "
                        "non-capital holding - the FROMFROM title arm is not read");
        g_buildingHasTitle = FakeTitleKingdom;  // the capital has it; the FROMFROM holding does not
        if (clause("ca_garden_2", true) != 0)
            return Fail("ca_garden_2's upgrade arm answered 1 from the capital holding's "
                        "buildings when the FROMFROM title is another holding");
        // And the gates: the castle's trigger reads the holding province's level, and a level
        // below the source's N answers 0.
        g_buildingHasTitle = FakeTitleKingdom;
        g_provinceTechAnswer = 0;
        if (clause("ca_garden_2", false) != 1)
            return Fail("ca_garden_2's trigger answered 0 at TECH_CONSTRUCTION 0 for >= 0 - the "
                        "province read is not reached");
        g_provinceTechAnswer = 1;
        if (clause("ca_library_2", false) != 0)
            return Fail("ca_library_2's trigger answered 1 at TECH_CONSTRUCTION 1 for >= 2");
        g_provinceTechAnswer = 2;
        if (clause("ca_library_2", false) != 1)
            return Fail("ca_library_2's trigger answered 0 at TECH_CONSTRUCTION 2 for >= 2 - the "
                        "level is not compared");
        // The building's own province, not the ruler's capital: the context carries a non-capital
        // holding's province 77 while the capital link still answers 42. Only 77 has a level, so a
        // body that read the capital would answer 0 at >= 2.
        g_scopeProvinceAnswer = 77;
        g_scopeProvinceOnly = true;
        g_provinceTechAnswer = 2;
        if (clause("ca_library_2", false) != 1)
            return Fail("ca_library_2's trigger answered 0 for its own non-capital province 77 at "
                        "TECH_CONSTRUCTION 2 for >= 2 - ScopeProvince did not read context+0x14");
        g_provinceTechAnswer = 1;
        if (clause("ca_library_2", false) != 0)
            return Fail("ca_library_2's trigger answered 1 at TECH_CONSTRUCTION 1 for >= 2 - the "
                        "province level is not compared");

        // Restore the stand-ins the later blocks expect.
        g_rulerCharacter = nullptr;
        g_fromfromCharacter = nullptr;
        g_fromfromTitle = nullptr;
        g_kingdomHolder = nullptr;
        g_buildingHasTitle = nullptr;
        g_buildingHasNames.clear();
        g_tierAnswer = 3;
        g_provinceTechAnswer = 3;
        g_scopeProvinceAnswer = 42;
        g_scopeProvinceOnly = false;
    }

    if (goodDelayedFireInvoked)
    {
        if (g_delayedFires.size() != 2)
            return Fail("the table saw %zu delayed fire(s), expected 2 (days = 3 and days = 1, "
                        "random = 2)", g_delayedFires.size());
        if (g_delayedFires[0].name != "good.1" || g_delayedFires[0].days != 3 ||
            g_delayedFires[0].random != 0)
            return Fail("the first delayed fire was not %s days = 3 random = 0",
                        g_delayedFires[0].name.c_str());
        if (g_delayedFires[1].name != "good.1" || g_delayedFires[1].days != 1 ||
            g_delayedFires[1].random != 2)
            return Fail("the second delayed fire was not %s days = 1 random = 2",
                        g_delayedFires[1].name.c_str());
        if (g_fireEventCalls != 1)
            return Fail("a days = 0 fire took the delayed entry (%d immediate fire(s), "
                        "expected exactly the one the fixture made)", g_fireEventCalls);
        if (!g_negativeDelayLogged)
            return Fail("a days = -1 fire was refused without the one log line the contract "
                        "names");
    }

    if (nativeFixtureBodies > 0)
    {
        if (nativeFixtureFailed)
            return Fail("a native fixture trigger answered 0: its wrapper's P/Invoke did not "
                        "reach the host's stand-in");
        std::wstring standinPath = exeDir + L"\\managed\\ck2net_standin.dll";
        HMODULE standin = LoadLibraryW(standinPath.c_str());
        if (standin == nullptr)
            return Fail("the stand-in native library did not load from %ls (%lu)",
                        standinPath.c_str(), GetLastError());
        auto calls = reinterpret_cast<int(__cdecl*)()>(
            GetProcAddress(standin, "ck2net_standin_calls"));
        if (calls == nullptr)
            return Fail("the stand-in has no ck2net_standin_calls export");
        const int seen = calls();
        Say("[test-host] native copy: %d call(s) through the host's image for %d fixture "
            "body/bodies\n", seen, nativeFixtureBodies);
        if (seen != nativeFixtureBodies)
            return Fail("the host's stand-in saw %d call(s) for %d native fixture body/bodies: "
                        "a second copy of the native library was loaded", seen, nativeFixtureBodies);
    }

    for (const Registration& registration : g_effects)
    {
        if (!registration.live || registration.body == nullptr)
            continue;
        auto body = reinterpret_cast<void(__cdecl*)(void*, void*, void*)>(registration.body);
        Say("[test-host] invoke effect %s ...\n", registration.name.c_str());
        body(FakeCharacter, nullptr, registration.state);
        Say("[test-host] invoke effect %s -> done\n", registration.name.c_str());
        if (registration.name == "good_fire_delayed")
            goodDelayedFireInvoked = true;
        if (registration.name == "good_fire_from")
            goodFireFromInvoked = true;
        if (registration.name == "good_bore")
            goodBoreInvoked = true;
        if (registration.name == "good_custom_modifier")
            goodCustomModifierInvoked = true;
        if (registration.name == "good_dynamic_modifier")
            goodDynamicModifierInvoked = true;
        if (registration.name == "good_target_read")
            goodTargetReadInvoked = true;
        if (registration.name == "round_trip")
            goodRoundTripInvoked = true;
    }
    // The stand-in enforces the plugin's contract (ck2net/Plugin/ck2net_event.cpp
    // ValidateEventRequest): a description key is required exactly when the window opens,
    // every option's text is required, and a title is optional. A stand-in more permissive than
    // the plugin is how a port the game would refuse passed this run, so probe both registration
    // entries in both directions here.
    {
        EventOptionSpec good{"contract_ok", nullptr, nullptr, nullptr, nullptr};
        EventOptionSpec noText{nullptr, nullptr, nullptr, nullptr, nullptr};
        if (StubRegisterEvent("contract_no_title", nullptr, "contract_desc", nullptr, nullptr, 0,
                              &good, 1) == 0)
            return Fail("the stand-in refused an event with a description and no title");
        if (StubRegisterEventAt("contract_no_title.1", "contract_no_title", 1, "", "contract_desc",
                                nullptr, nullptr, 0, &good, 1) == 0)
            return Fail("the stand-in refused a preserved-id event with a description and no "
                        "title");
        // A windowless event may carry no desc: with an empty +0x108 vector the builder writes
        // the empty string into the Description element instead of refusing
        // (0x1406EAA00#L1448-L1456, #L1578-L1586).
        if (StubRegisterEvent("contract_hidden_no_desc", "contract_title", nullptr, nullptr,
                              nullptr, 1, &good, 1) == 0)
            return Fail("the stand-in refused a windowless event with no description key");
        if (StubRegisterEventAt("contract_hidden_no_desc.1", "contract_hidden_no_desc", 1,
                                "contract_title", "", nullptr, nullptr, 1, &good, 1) == 0)
            return Fail("the stand-in refused a preserved-id windowless event with no "
                        "description key");
        if (StubRegisterEvent("contract_no_desc", "contract_title", nullptr, nullptr, nullptr, 0,
                              &good, 1) != 0)
            return Fail("the stand-in accepted a visible event with no description key");
        if (StubRegisterEventAt("contract_no_desc.1", "contract_no_desc", 1, "contract_title",
                                nullptr, nullptr, nullptr, 0, &good, 1) != 0)
            return Fail("the stand-in accepted a preserved-id visible event with no description "
                        "key");
        if (StubRegisterEvent("contract_no_option_text", "contract_title", "contract_desc",
                              nullptr, nullptr, 0, &noText, 1) != 0)
            return Fail("the stand-in accepted an option with no text key");
        // No option at all: legal when the window never opens (the engine's loader only warns about
        // a visible one, 0x1406CC5B0#L661-L680), refused when it opens, where the engine would show
        // a window with nothing to click (0x1406EAA00#L1627-L1674).
        if (StubRegisterEvent("contract_hidden_no_option", "contract_title", nullptr, nullptr,
                              nullptr, 1, nullptr, 0) == 0)
            return Fail("the stand-in refused a windowless event with no option");
        if (StubRegisterEventAt("contract_hidden_no_option.1", "contract_hidden_no_option", 1,
                                "contract_title", "", nullptr, nullptr, 1, nullptr, 0) == 0)
            return Fail("the stand-in refused a preserved-id windowless event with no option");
        const char* noOptionName = "contract_no_option";
        if (StubRegisterEvent(noOptionName, "contract_title", "contract_desc", nullptr, nullptr, 0,
                              nullptr, 0) != 0)
            return Fail("the stand-in accepted a visible event with no option");
        if (StubRegisterEventAt("contract_no_option.1", "contract_no_option", 1, "contract_title",
                                "contract_desc", nullptr, nullptr, 0, nullptr, 0) != 0)
            return Fail("the stand-in accepted a preserved-id visible event with no option");
    }

    if (g_goodModifierFailed)
        return Fail("the good_modifier effect reported a failed round-trip - Add/Has/Remove "
                    "did not reach the shipped table");

    // The custom-modifier fixture: the declaration reached the content window and the surface
    // (Set/Change/Remove/Has) answered through the managed host, which registered its one
    // internal modifier provider.
    if (g_goodCustomModifierFailed)
        return Fail("the good_custom_modifier effect reported a failed custom-modifier round-trip "
                    "- net.CustomModifier or Set/Change/Remove/HasCustomModifier did not answer");
    if (goodCustomModifierInvoked) {
        if (g_goodCustomModifierOk != 1)
            return Fail("the good_custom_modifier effect reported ok %d time(s), expected once",
                        g_goodCustomModifierOk);
        if (g_modifierProviderCount != 1 ||
            g_lastModifierProviderId != "ck2net_custom_modifier")
            return Fail("the custom-modifier store registered %d modifier provider(s), the last "
                        "id '%s': expected one internal provider named ck2net_custom_modifier",
                        g_modifierProviderCount, g_lastModifierProviderId.c_str());
        bool declared = false;
        for (const EventModifierRecord& record : g_eventModifierRecords)
            if (record.name == "good_custom_martial" && record.hasIcon && record.icon == 3 &&
                record.hasMartial)
                declared = true;
        if (!declared)
            return Fail("net.CustomModifier's event_modifier declaration did not reach the "
                        "content window with its icon and base slot");
    }

    // The dynamic-modifier fixture: the declaration created no engine definition, the surface
    // (Add/Remove/Has) answered through the managed host and the one internal provider serves
    // both modifier surfaces.
    if (g_goodDynamicModifierFailed)
        return Fail("the good_dynamic_modifier effect reported a failed dynamic-modifier "
                    "round-trip - net.DynamicModifier or Add/Remove/HasDynamicModifier did not answer");
    if (goodDynamicModifierInvoked) {
        if (g_goodDynamicModifierOk != 1)
            return Fail("the good_dynamic_modifier effect reported ok %d time(s), expected once",
                        g_goodDynamicModifierOk);
        if (g_modifierProviderCount != 1 ||
            g_lastModifierProviderId != "ck2net_custom_modifier")
            return Fail("the dynamic-modifier store registered %d modifier provider(s), the last "
                        "id '%s': expected the one internal provider named ck2net_custom_modifier",
                        g_modifierProviderCount, g_lastModifierProviderId.c_str());
        for (const EventModifierRecord& record : g_eventModifierRecords)
            if (record.name == "good_dynamic_martial")
                return Fail("net.DynamicModifier declared an event_modifier definition for "
                            "'good_dynamic_martial': a dynamic modifier has no definition");
    }

    // The holding effects, answered through the table. A run that does not
    // register the fixture's effect (the sample's own run) has none of them to answer.
    if (g_holdingEffectRegistered) {
        if (g_holdingEffectsLine !=
            "good holding effects: add 1 read 1 remove 1 gone 1 imprison 1 inherit 1")
            return Fail("the holding effects did not all answer 1 - add_building/remove_building, "
                        "imprison or AddModifier's inherit argument did not reach the table");
        if (g_imprisonCalls != 1)
            return Fail("the prison action ran %d time(s), expected once", g_imprisonCalls);
        if (g_inheritSeen != 1)
            return Fail("AddModifier's inherit byte reached the table as %u, expected 1",
                        static_cast<unsigned>(g_inheritSeen));
        if (!g_holdingBuildings.empty())
            return Fail("the holding still lists %zu building(s) after remove_building",
                        g_holdingBuildings.size());



    }

    if (goodFireFromInvoked)
    {
        if (g_fireEventFromCalls != 1)
            return Fail("the FireEvent callback reached the table %d time(s), expected exactly "
                        "the one explicit FROM the fixture set", g_fireEventFromCalls);
        if (g_fireEventFromLastFrom != FakeCharacter)
            return Fail("the FireEvent callback handed the table %p as FROM, expected the "
                        "fixture's own character %p", g_fireEventFromLastFrom, FakeCharacter);
        if (!g_fireFromDefaultSeen || g_fireFromDefaultCharacter != FakeCharacter)
            return Fail("the FireEvent without a callback did not reach the default entry with "
                        "the receiving character - the default path was not exercised");
    }

    if (goodRoundTripInvoked)
    {
        if (g_roundTripFailed != 0)
            return Fail("the round_trip immediate read a different character, title or province "
                        "back than the body saved before the fire, or a wrong-kind read was not "
                        "empty");
        if (g_roundTripOk != 1)
            return Fail("the round_trip immediate never reported the saved character - "
                        "the fired event's body could not read the table");
        if (g_eventImmediateCalls < 1)
            return Fail("the FireEvent stand-in never ran an event immediate");
    }

    if (goodBoreInvoked &&
        (g_addVariableCalls != 1 || g_addVariableName != "boredom" || g_addVariableValue != 1000))
        return Fail("the good fixture's AddVariable(\"boredom\", 1) reached the table %d time(s) "
                    "as ('%s', %d), expected once as ('boredom', 1000): a script point is 1000 "
                    "thousandths", g_addVariableCalls, g_addVariableName.c_str(),
                    g_addVariableValue);

    if (goodTargetReadInvoked)
    {
        bool keeperWritten = false;
        for (int index = 0; index < g_savedTargetCount; ++index)
            if (g_savedTargets[index].name == "good_keeper" &&
                g_savedTargets[index].object != nullptr)
                keeperWritten = true;
        if (!keeperWritten)
            return Fail("the event-target save never reached the table under 'good_keeper' "
                        "(entry 68)");
    }
    {
        const int expectedTargetReads = (goodTargetReadInvoked ? 14 : 0) +
                                        (goodRoundTripInvoked ? 4 : 0);
        if (g_resolvedTargetCalls != expectedTargetReads)
            return Fail("the table saw %d event-target read(s), expected %d (the saved character, "
                        "an unsaved name, a read from a handle that is not the body, the title "
                        "and province entries, three wrong-kind reads, five erased reads "
                        "including the kind-5 object, the kind-5 object read again as a Character, "
                        "and the round trip's four reads in the fired body - character, title, "
                        "province and the wrong-kind read)",
                        g_resolvedTargetCalls, expectedTargetReads);
        if (g_goodTargetFailed)
            return Fail("the good_target_read effect reported a failed round-trip - the "
                        "character the save stored did not come back from the read");
    }

    int liveDecisions = 0;
    for (const DecisionRegistration& decision : g_decisions)
        if (decision.live)
            ++liveDecisions;
    int liveEvents = 0;
    for (const EventRegistration& event : g_events)
        if (event.live)
            ++liveEvents;
    const int liveDefinitions = liveDecisions + liveEvents + g_buildingCount + g_minorTitleCount;

    Say("[test-host] registered %d trigger(s), %d effect(s), %d decision(s), %d event(s), "
        "%d building(s), %d minor title(s) from %d mod folder(s); invoked %d trigger(s) from "
        "configured mods, %d returned true, %d scope link(s) resolved\n",
        static_cast<int>(g_triggers.size()), static_cast<int>(g_effects.size()),
        static_cast<int>(g_decisions.size()), static_cast<int>(g_events.size()), g_buildingCount,
        g_minorTitleCount, loaded + rejected, invokedTriggers, trueTriggers,
        g_scopeLinksResolved);
    if (invokedTriggers == 0 && liveDefinitions > 0)
    {
        std::string names;
        for (const DecisionRegistration& decision : g_decisions)
            if (decision.live)
                names += (names.empty() ? "decision " : ", decision ") + decision.name;
        for (const EventRegistration& event : g_events)
            if (event.live)
                names += (names.empty() ? "event " : ", event ") + event.name;
        Say("[test-host] definitions-only run: %d decision(s), %d event(s) live from configured mods: %s\n",
            liveDecisions, liveEvents, names.c_str());
    }

    // Every clause must be destroyed before the runtime that releases their handles unloads,
    // and the module refuses to shut down while one is live.
    int shutdown = clauseApi.shutdown();
    Say("[test-host] clause: Ck2NetClause_Shutdown -> %d (live %d, allocations %d, frees %d)\n",
        shutdown, clauseApi.liveCount(), clauseApi.allocationCount(), clauseApi.freeCount());
    if (shutdown != CK2NET_CLAUSE_BOUND)
        return Fail("the clause module shut down with %d clause(s) still live", clauseApi.liveCount());

    close(context);
    FreeLibrary(hostfxr);

    if (loaded > 0 && invokedTriggers == 0 && liveDefinitions == 0)
        return Fail("a configured mod registered no trigger and no definition");
    if (invokedTriggers > 0 && trueTriggers == 0)
        return Fail("no trigger from a configured mod returned true");
    if (invokedTriggers > 0 && g_scopeLinks == 0)
        return Fail("no trigger resolved a scope link through the table's ScopeLink entry");
    if (invokedTriggers > 0 && g_scopeLinksResolved == 0)
        return Fail("the ScopeLink stand-in resolved no link");
    if (g_namespacesDeclared > 0 && g_preservedRegistrations == 0)
        return Fail("a mod declared a namespace and no preserved-id registration reached "
                    "the table's RegisterEventAt entry");
    if (g_preservedNameMismatch > 0)
        return Fail("%d preserved-id registration(s) reached the table with a name that is "
                    "not <namespace>.<ordinal>", g_preservedNameMismatch);

    Say("[test-host] ALL CHECKS PASSED\n");
    return 0;
}
