#include "ck2net_internal.h"

namespace ck2net_internal {

namespace {

void SetCachedPointer(void* manager, std::size_t offset, void* object) {
    std::memcpy(static_cast<unsigned char*>(manager) + offset, &object, sizeof(object));
}

}  // namespace

// The loader's post-parse fan-out (0x1401ABEC0#L272-L339): a permanent cb joins the extra
// vector at manager+0x28 and each named/flag cached pointer at manager+0x40..+0xa8 follows its
// object flag. The all-cbs vector and the name hash are inserted by the generic hash+vector
// insert; this pass is not idempotent and runs for new objects only.
void ContentAfterInsertCbType(const ck2net::Ck2NetKindDesc& kind, void* registry, void* object) {
    if (registry == nullptr || object == nullptr) return;
    auto* manager = static_cast<unsigned char*>(registry) - kind.registry.add;
    auto* cb = static_cast<unsigned char*>(object);

    if (cb[0xbb0] != 0) {
        PushBackFn push = g_pushBack;
        if (push == nullptr)
            push = reinterpret_cast<PushBackFn>(ContentResolveId(kind.insert.push));
        if (push != nullptr) {
            void* value = object;
            push(manager + 0x28, &value);
        }
    }

    if (cb[0xbb2] != 0) SetCachedPointer(manager, 0x50, object);
    if (cb[0xbb3] != 0) SetCachedPointer(manager, 0x58, object);
    if (cb[0xbb4] != 0) {
        if (cb[0xbc8] != 0)
            SetCachedPointer(manager, 0x40, object);
        else
            SetCachedPointer(manager, 0x48, object);
    }
    if (cb[0xbbc] != 0) SetCachedPointer(manager, 0x68, object);
    if (cb[0xbbd] != 0) SetCachedPointer(manager, 0x70, object);
    if (cb[0xbbe] != 0) SetCachedPointer(manager, 0x78, object);
    if (cb[0xbbf] != 0) SetCachedPointer(manager, 0x80, object);
    if (cb[0xbce] != 0) SetCachedPointer(manager, 0x88, object);
    if (cb[0xbcf] != 0) SetCachedPointer(manager, 0x90, object);
    if (cb[0xbd3] != 0) SetCachedPointer(manager, 0x60, object);
    if (cb[0xbd6] != 0) SetCachedPointer(manager, 0x98, object);
    if (cb[0xbda] != 0) SetCachedPointer(manager, 0xa0, object);
    if (cb[0xbdf] != 0) SetCachedPointer(manager, 0xa8, object);
}

}  // namespace ck2net_internal
