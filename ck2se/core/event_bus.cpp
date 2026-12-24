#include "event_bus.h"

#include "log.h"
#include "plugin_loader.h"

#include <windows.h>

#include <algorithm>
#include <mutex>
#include <string>
#include <vector>

namespace ck2se {
namespace {

struct Listener {
    PluginHandle owner;
    std::string sender;
    Ck2seMessageCallback callback;
};

std::mutex g_mutex;
std::vector<Listener> g_listeners;

enum class CallStatus { Ok, Crashed };

CallStatus CallListenerSeh(Ck2seMessageCallback callback, const Ck2seMessage* message,
                           unsigned long& exceptionCode) {
    __try {
        callback(message);
        exceptionCode = 0;
        return CallStatus::Ok;
    } __except (exceptionCode = GetExceptionCode(), EXCEPTION_EXECUTE_HANDLER) {
        return CallStatus::Crashed;
    }
}

std::vector<Listener> SnapshotForSender(const std::string& sender) {
    std::vector<Listener> snapshot;
    std::lock_guard<std::mutex> lock(g_mutex);
    for (const Listener& listener : g_listeners) {
        if (listener.sender == sender) snapshot.push_back(listener);
    }
    return snapshot;
}

}  // namespace

void EventBusRemoveListeners(PluginHandle handle) {
    std::lock_guard<std::mutex> lock(g_mutex);
    std::size_t removed = g_listeners.size();
    g_listeners.erase(std::remove_if(g_listeners.begin(), g_listeners.end(),
                                     [handle](const Listener& listener) {
                                         return listener.owner == handle;
                                     }),
                      g_listeners.end());
    removed -= g_listeners.size();
    if (removed > 0) {
        LogWrite(LogLevel::Info, "messaging: dropped %zu listener(s) of a plugin that failed to load",
                 removed);
    }
}

bool EventBusRegisterListener(PluginHandle listener, const char* sender,
                              Ck2seMessageCallback handler) {
    if (handler == nullptr || sender == nullptr || sender[0] == '\0') return false;
    if (!IsLoadedPlugin(listener)) {
        LogWrite(LogLevel::Warn, "messaging: register refused - 0x%x is not a loaded plugin",
                 static_cast<unsigned>(listener));
        return false;
    }

    const std::string senderName(sender);
    const std::string listenerName = PluginNameOf(listener);
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        for (const Listener& existing : g_listeners) {
            if (existing.owner == listener && existing.sender == senderName) return false;
        }
        g_listeners.push_back(Listener{listener, senderName, handler});
    }
    LogWrite(LogLevel::Info, "messaging: plugin '%s' listens for '%s'", listenerName.c_str(),
             senderName.c_str());
    return true;
}

std::size_t EventBusDispatch(PluginHandle sender, std::uint32_t messageType, void* data,
                             std::uint32_t dataLength, const char* receiver) {
    const std::string senderName =
        sender == kPluginHandle_Invalid ? std::string(kSender_Ck2se) : PluginNameOf(sender);
    if (senderName.empty()) return 0;

    const std::vector<Listener> snapshot = SnapshotForSender(senderName);
    if (snapshot.empty()) return 0;

    Ck2seMessage message{};
    message.sender = sender;
    message.messageType = messageType;
    message.dataLength = dataLength;
    message.data = data;

    std::size_t delivered = 0;
    for (const Listener& listener : snapshot) {
        const std::string name = PluginNameOf(listener.owner);
        if (name.empty()) continue;  // rejected while this dispatch was being prepared
        if (receiver != nullptr && receiver[0] != '\0' && name != receiver) continue;

        unsigned long exceptionCode = 0;
        PluginContextScope scope(listener.owner);
        try {
            if (CallListenerSeh(listener.callback, &message, exceptionCode) == CallStatus::Ok) {
                ++delivered;
            } else {
                LogWrite(LogLevel::Error,
                         "messaging: listener '%s' faulted on message %u (exception 0x%08lx) - "
                         "skipped, other listeners continue",
                         name.c_str(), static_cast<unsigned>(messageType), exceptionCode);
            }
        } catch (...) {
            LogWrite(LogLevel::Error,
                     "messaging: listener '%s' threw on message %u - skipped, other listeners "
                     "continue",
                     name.c_str(), static_cast<unsigned>(messageType));
        }
    }
    return delivered;
}

std::size_t EventBusListenerCount() {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_listeners.size();
}

}  // namespace ck2se
