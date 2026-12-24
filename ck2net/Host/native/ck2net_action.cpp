
#include "ck2net_action.h"

#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

static_assert(sizeof(Ck2NetActionEngine) == 48, "Engine has one int and five pointers");

namespace
{
    constexpr std::size_t kNameOffset = 0x10;
    constexpr std::size_t kNameSizeOffset = 0x20;
    constexpr std::size_t kNameCapacityOffset = 0x28;
    constexpr std::size_t kStringSsoCapacity = 0x10;
    constexpr std::size_t kEventsListOffset = 0x60;

    struct Listener
    {
        bool live;
        char name[CK2NET_ACTION_NAME_MAX + 1];
        char modId[CK2NET_ACTION_MOD_MAX + 1];
        void* body;
        void* state;
        void (*releaseState)(void* state);
    };

    Listener g_listeners[CK2NET_ACTION_MAX_LISTENERS];
    int g_listenerCount = 0;
    bool g_closed = false;

    const Ck2NetActionEngine* g_engine = nullptr;

    thread_local int g_depth = 0;
    thread_local bool g_depthReported = false;
    thread_local bool g_unreadableReported = false;

    void Log(const Ck2NetActionEngine* engine, int level, const char* text)
    {
        if (engine != nullptr && engine->log != nullptr && text != nullptr)
            engine->log(level, text);
    }

    bool ReadActionName(void* action, char* out, std::size_t capacity)
    {
        if (action == nullptr || out == nullptr || capacity == 0)
            return false;
        out[0] = '\0';
        __try
        {
            const auto* bytes = static_cast<const unsigned char*>(action);
            const std::size_t size = *reinterpret_cast<const std::size_t*>(bytes + kNameSizeOffset);
            const std::size_t stringCapacity =
                *reinterpret_cast<const std::size_t*>(bytes + kNameCapacityOffset);
            const char* text = stringCapacity < kStringSsoCapacity
                                   ? reinterpret_cast<const char*>(bytes + kNameOffset)
                                   : *reinterpret_cast<const char* const*>(bytes + kNameOffset);
            if (text == nullptr || size == 0 || size >= capacity)
                return false;
            std::memcpy(out, text, size);
            out[size] = '\0';
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            out[0] = '\0';
            return false;
        }
    }

    enum BodyOutcome
    {
        kBodyRan = 0,
        kBodyCppThrew = 1,
        kBodyFaulted = 2,
    };

    bool InvokeBody(void* body, void* character, void* value, void* state)
    {
        try
        {
            reinterpret_cast<void(__cdecl*)(void*, void*, void*)>(body)(character, value, state);
            return true;
        }
        catch (...)
        {
            return false;
        }
    }

    BodyOutcome CallBody(void* body, void* character, void* value, void* state,
                         unsigned long& code)
    {
        code = 0;
        __try
        {
            return InvokeBody(body, character, value, state) ? kBodyRan : kBodyCppThrew;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            code = GetExceptionCode();
            return kBodyFaulted;
        }
    }

    void* InvokeResolveScope(void* (*resolveScope)(void*), void* context)
    {
        try
        {
            return resolveScope(context);
        }
        catch (...)
        {
            return nullptr;
        }
    }

    void* ResolveScopeGuarded(void* (*resolveScope)(void*), void* context)
    {
        __try
        {
            return InvokeResolveScope(resolveScope, context);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return nullptr;
        }
    }

    void Dispatch(const Ck2NetActionEngine* engine, const char* name, void* context)
    {
        if (g_depth >= CK2NET_ACTION_MAX_DEPTH)
        {
            if (!g_depthReported)
            {
                g_depthReported = true;
                char line[256];
                std::snprintf(line, sizeof(line),
                              "ck2net: action '%s' body recursion reached depth %d - bodies "
                              "skipped, the engine still runs",
                              name, CK2NET_ACTION_MAX_DEPTH);
                Log(engine, CK2NET_ACTION_LOG_WARNING, line);
            }
            return;
        }

        ++g_depth;
        void* character = engine->resolveScope != nullptr
                              ? ResolveScopeGuarded(engine->resolveScope, context)
                              : nullptr;

        for (int index = 0; index < g_listenerCount; ++index)
        {
            Listener& listener = g_listeners[index];
            if (!listener.live || std::strcmp(listener.name, name) != 0)
                continue;

            unsigned long fault = 0;
            const BodyOutcome outcome =
                CallBody(listener.body, character, listener.name, listener.state, fault);
            if (outcome != kBodyRan)
            {
                char line[320];
                if (outcome == kBodyFaulted)
                {
                    std::snprintf(line, sizeof(line),
                                  "ck2net: action body failed: mod=%s action=%s scope=%p "
                                  "(exception 0x%08lx) - contained, the process keeps running",
                                  listener.modId[0] != '\0' ? listener.modId : "?",
                                  listener.name, character, fault);
                }
                else
                {
                    std::snprintf(line, sizeof(line),
                                  "ck2net: action body failed: mod=%s action=%s scope=%p "
                                  "(native C++ exception) - contained, the process keeps running",
                                  listener.modId[0] != '\0' ? listener.modId : "?",
                                  listener.name, character);
                }
                Log(engine, CK2NET_ACTION_LOG_ERROR, line);
            }
        }

        --g_depth;
    }

    void CopyText(char* out, std::size_t capacity, const char* text, std::size_t length)
    {
        if (capacity == 0)
            return;
        if (length >= capacity)
            length = capacity - 1;
        std::memcpy(out, text, length);
        out[length] = '\0';
    }
}

int Ck2NetAction_Initialize(const Ck2NetActionEngine* engine)
{
    if (engine == nullptr || engine->version != CK2NET_ACTION_API_VERSION ||
        engine->lookup == nullptr || engine->resolveScope == nullptr ||
        engine->pushBack == nullptr || engine->original == nullptr)
    {
        Log(engine, CK2NET_ACTION_LOG_ERROR,
            "ck2net: action engine incomplete, no action listener will be built");
        return CK2NET_ACTION_REFUSED;
    }
    if (g_engine != nullptr && g_engine != engine)
    {
        Log(engine, CK2NET_ACTION_LOG_ERROR,
            "ck2net: a second action engine was offered, refused");
        return CK2NET_ACTION_REFUSED;
    }

    g_engine = engine;
    return CK2NET_ACTION_BOUND;
}

int Ck2NetAction_Register(const char* modId, const char* name, void* body, void* state,
                          void (*releaseState)(void* state))
{
    const Ck2NetActionEngine* engine = g_engine;
    if (engine == nullptr)
    {
        Log(g_engine, CK2NET_ACTION_LOG_ERROR,
            "ck2net: the action module is not initialized, listener refused");
        return CK2NET_ACTION_REFUSED_REGISTRATION;
    }
    if (g_closed)
    {
        Log(engine, CK2NET_ACTION_LOG_ERROR,
            "ck2net: the action module is shut down, listener refused");
        return CK2NET_ACTION_REFUSED_REGISTRATION;
    }
    if (name == nullptr || name[0] == '\0')
    {
        Log(engine, CK2NET_ACTION_LOG_ERROR, "ck2net: an action listener was registered without a name - refused");
        return CK2NET_ACTION_REFUSED_REGISTRATION;
    }
    if (body == nullptr)
    {
        Log(engine, CK2NET_ACTION_LOG_ERROR, "ck2net: an action listener was registered without a body - refused");
        return CK2NET_ACTION_REFUSED_REGISTRATION;
    }
    if (state != nullptr && releaseState == nullptr)
    {
        Log(engine, CK2NET_ACTION_LOG_ERROR,
            "ck2net: an action listener state has no release, listener refused rather than leaked");
        return CK2NET_ACTION_REFUSED_REGISTRATION;
    }

    const std::size_t nameLength = std::strlen(name);
    if (nameLength > CK2NET_ACTION_NAME_MAX)
    {
        char line[320];
        std::snprintf(line, sizeof(line),
                      "ck2net: mod '%s': action name is longer than %d bytes - listener refused",
                      modId != nullptr && modId[0] != '\0' ? modId : "?", CK2NET_ACTION_NAME_MAX);
        Log(engine, CK2NET_ACTION_LOG_ERROR, line);
        return CK2NET_ACTION_REFUSED_REGISTRATION;
    }

    const std::size_t modLength = modId != nullptr ? std::strlen(modId) : 0;
    if (modLength > CK2NET_ACTION_MOD_MAX)
    {
        Log(engine, CK2NET_ACTION_LOG_ERROR,
            "ck2net: an action listener's mod id is too long - listener refused");
        return CK2NET_ACTION_REFUSED_REGISTRATION;
    }

    if (engine->lookup(name) == nullptr)
    {
        char line[320];
        std::snprintf(line, sizeof(line),
                      "ck2net: mod '%s': action '%s' is not in this build's on_action table "
                      "- listener refused",
                      modId != nullptr && modId[0] != '\0' ? modId : "?", name);
        Log(engine, CK2NET_ACTION_LOG_ERROR, line);
        return CK2NET_ACTION_REFUSED_REGISTRATION;
    }

    if (g_listenerCount >= CK2NET_ACTION_MAX_LISTENERS)
    {
        char line[256];
        std::snprintf(line, sizeof(line),
                      "ck2net: the action listener table is full (%d) - action '%s' refused",
                      CK2NET_ACTION_MAX_LISTENERS, name);
        Log(engine, CK2NET_ACTION_LOG_ERROR, line);
        return CK2NET_ACTION_REFUSED_REGISTRATION;
    }

    Listener& listener = g_listeners[g_listenerCount];
    listener.live = true;
    CopyText(listener.name, sizeof(listener.name), name, nameLength);
    CopyText(listener.modId, sizeof(listener.modId), modId != nullptr ? modId : "", modLength);
    listener.body = body;
    listener.state = state;
    listener.releaseState = releaseState;
    ++g_listenerCount;

    char line[320];
    std::snprintf(line, sizeof(line), "ck2net: registered action listener: mod=%s action=%s",
                  listener.modId[0] != '\0' ? listener.modId : "?", listener.name);
    Log(engine, CK2NET_ACTION_LOG_INFO, line);
    return CK2NET_ACTION_REGISTERED;
}

int Ck2NetAction_AddEvent(const char* name, void* event)
{
    const Ck2NetActionEngine* engine = g_engine;
    if (engine == nullptr)
    {
        Log(g_engine, CK2NET_ACTION_LOG_ERROR,
            "ck2net: the action module is not initialized, the action event was not added");
        return 0;
    }
    if (g_closed)
    {
        Log(engine, CK2NET_ACTION_LOG_ERROR,
            "ck2net: the action module is shut down, the action event was not added");
        return 0;
    }
    if (name == nullptr || name[0] == '\0')
    {
        Log(engine, CK2NET_ACTION_LOG_ERROR,
            "ck2net: an action event was added without an action name - refused");
        return 0;
    }
    if (event == nullptr)
    {
        Log(engine, CK2NET_ACTION_LOG_ERROR,
            "ck2net: an action event was added without an event - refused");
        return 0;
    }

    void* action = engine->lookup(name);
    if (action == nullptr)
    {
        char line[320];
        std::snprintf(line, sizeof(line),
                      "ck2net: action '%s' is not in this build's on_action table - event not "
                      "added",
                      name);
        Log(engine, CK2NET_ACTION_LOG_ERROR, line);
        return 0;
    }

    if (!engine->pushBack(static_cast<unsigned char*>(action) + kEventsListOffset, event))
    {
        char line[320];
        std::snprintf(line, sizeof(line),
                      "ck2net: action '%s': the engine's push_back did not append - the event "
                      "was not added",
                      name);
        Log(engine, CK2NET_ACTION_LOG_ERROR, line);
        return 0;
    }

    char line[320];
    std::snprintf(line, sizeof(line), "ck2net: action '%s' gained an event in its own list", name);
    Log(engine, CK2NET_ACTION_LOG_INFO, line);
    return 1;
}

void __cdecl Ck2NetAction_Fire(void* action, void* context)
{
    const Ck2NetActionEngine* engine = g_engine;
    if (engine == nullptr || engine->original == nullptr)
        return;

    if (g_listenerCount == 0)
    {
        engine->original(action, context);
        return;
    }

    char name[CK2NET_ACTION_NAME_MAX + 1];
    if (ReadActionName(action, name, sizeof(name)))
    {
        Dispatch(engine, name, context);
    }
    else if (!g_unreadableReported)
    {
        g_unreadableReported = true;
        char line[256];
        std::snprintf(line, sizeof(line),
                      "ck2net: an on_action fire carried a name that cannot be read "
                      "(action=%p) - no body called, the engine still runs",
                      action);
        Log(engine, CK2NET_ACTION_LOG_WARNING, line);
    }

    engine->original(action, context);
}

int Ck2NetAction_Shutdown(void)
{
    for (int index = 0; index < g_listenerCount; ++index)
    {
        Listener& listener = g_listeners[index];
        if (!listener.live)
            continue;
        if (listener.releaseState != nullptr && listener.state != nullptr)
            listener.releaseState(listener.state);
        listener.live = false;
    }
    g_listenerCount = 0;
    g_closed = true;
    return CK2NET_ACTION_BOUND;
}

int Ck2NetAction_LiveCount(void)
{
    return g_listenerCount;
}

int Ck2NetAction_MaxDepth(void)
{
    return CK2NET_ACTION_MAX_DEPTH;
}
