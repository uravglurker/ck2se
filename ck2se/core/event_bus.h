#pragma once

#include "ck2se_plugin_api.h"

#include <cstddef>
#include <cstdint>

namespace ck2se {

void EventBusRemoveListeners(PluginHandle handle);

bool EventBusRegisterListener(PluginHandle listener, const char* sender,
                              Ck2seMessageCallback handler);

std::size_t EventBusDispatch(PluginHandle sender, std::uint32_t messageType, void* data,
                             std::uint32_t dataLength, const char* receiver);

std::size_t EventBusListenerCount();

}  // namespace ck2se
