// The event-modifier registration: the 0x17 registry, the 0x420 in-place definition entry, the
// icon at +0x340 and the shared modifier block slot at +0x28+4*slot.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

namespace eventdef = ck2net::content::event_modifier;

void RunEventModifierTests(HMODULE module) {
    std::printf("\n[event modifier: the 0x17 registry and the 0x420 definition entry]\n");
    using namespace ck2net;
    using namespace ck2net::content;

    auto declareContent = reinterpret_cast<int (*)(const char*, const char*, const char*, int,
                                                    int, const DeclaredField*, int)>(
        GetProcAddress(module, "Ck2NetTest_DeclareContent"));
    auto applyContent = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ApplyContent"));
    auto resetApplied = reinterpret_cast<void (*)()>(
        GetProcAddress(module, "Ck2NetTest_ResetContentApplied"));
    auto clearPending = reinterpret_cast<void (*)()>(
        GetProcAddress(module, "Ck2NetTest_ClearPendingContent"));
    auto setContentRegistry = reinterpret_cast<void (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_SetContentRegistry"));
    auto object = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_EventModifierObject"));
    Check(declareContent != nullptr && applyContent != nullptr && resetApplied != nullptr &&
              clearPending != nullptr && setContentRegistry != nullptr && object != nullptr,
          "the event-modifier seams are exported");
    if (declareContent == nullptr || applyContent == nullptr || resetApplied == nullptr ||
        clearPending == nullptr || setContentRegistry == nullptr || object == nullptr)
        return;

    Check(eventdef::kCtorId == 15264, "the event-modifier ctor id is 15264 (0x1408700E0)");
    Check(eventdef::kInsertId == 15289, "the event-modifier insert id is 15289 (0x140874C60)");
    Check(eventdef::kPushId == 2710, "the event-modifier push id is 2710 (0x1400B21E0)");
    Check(eventdef::kSize == 0x420u, "the definition entry is 0x420 bytes");
    Check(eventdef::kRegistryRva == 0x17726d8u && eventdef::kKind.registry.indirect == 1 &&
              eventdef::kKind.registry.add == 0u,
          "the registry root is DAT_1417726D8 dereferenced, with no add");
    Check(eventdef::kKind.nameOffset == 0x368u, "the name is the std::string at +0x368");
    Check(eventdef::kFieldCount == 1 && eventdef::kOffsetIcon == 0x340u &&
              eventdef::kWidthIcon == 4u,
          "the only declared field is icon at +0x340, four bytes");

    // The real path: child_dog declares its icon as a field and martial as a modifier-block key.
    // The host writes the block at construct, after the ctor; the applier writes the icon.
    ResetEventModifierStandIn();
    setContentRegistry(EventModifierStandInSlot());
    clearPending();
    resetApplied();

    DeclaredField fields[2] = {};
    fields[0].field = "icon";
    fields[0].type = static_cast<std::uint32_t>(Ck2NetValueType::Int32);
    fields[0].integer = 45;
    float martial = 1.0f;
    std::int32_t bits = 0;
    std::memcpy(&bits, &martial, sizeof(bits));
    fields[1].field = "martial";
    fields[1].type = static_cast<std::uint32_t>(Ck2NetValueType::Float);
    fields[1].integer = bits;

    Check(declareContent("event_modifier", "testmod", "child_dog", 0, 0, fields, 2) == 1,
          "child_dog declares through the table's DeclareContent entry (ABI 44)");
    applyContent();
    Check(PluginLogged("content append: 1 kind(s)"),
          "the real applier runs the event-modifier kind");
    Check(EventModifierStandInInserts() == 1,
          "child_dog went through the name-hash insert, not only the vector");

    void* dog = object("child_dog");
    Check(dog != nullptr, "child_dog is found by name in the registry");
    if (dog != nullptr) {
        auto* bytes = static_cast<unsigned char*>(dog);
        const char* name = MsStringText(bytes + 0x368);
        int icon = 0;
        int stored = 0;
        std::memcpy(&icon, bytes + 0x340, sizeof(icon));
        std::memcpy(&stored, bytes + 0x28 + 4 * 85, sizeof(stored));
        Check(std::strcmp(name, "child_dog") == 0, "child_dog carries its own name at +0x368");
        Check(icon == 45, "child_dog reads back icon 45 at +0x340");
        Check(stored == 1000,
              "child_dog reads back martial 1 at +0x17c - slot 0x55, the x1000 store");
        Check(bytes[0x391] == 0,
              "the block's +0x391 is cleared beside the store, so the value is read");
    }

    // A vocabulary key this build does not carry is one line naming it and is not written.
    clearPending();
    resetApplied();
    DeclaredField unplaced[1] = {};
    unplaced[0].field = "ambitious_opinion";
    unplaced[0].type = static_cast<std::uint32_t>(Ck2NetValueType::Float);
    unplaced[0].integer = bits;
    Check(declareContent("event_modifier", "testmod", "unplaced_modifier", 0, 0, unplaced, 1) ==
              1,
          "a declaration naming a key with no slot still records");
    applyContent();
    Check(PluginLogged("modifier key 'ambitious_opinion' is recorded in the bag but the "
                       "modifier block has no slot this build can place"),
          "the unplaced key is one line naming the key");
    void* unplacedObject = object("unplaced_modifier");
    if (unplacedObject != nullptr) {
        int icon = 0;
        std::memcpy(&icon, static_cast<unsigned char*>(unplacedObject) + 0x340, sizeof(icon));
        Check(icon == -1,
              "the unplaced key is not guessed: the object keeps the ctor's icon default -1");
    } else {
        Check(false, "the declaration with one unplaced key still builds the definition");
    }

    // Two declarations of one name in one Configure are one refusal line, and nothing is built.
    clearPending();
    resetApplied();
    DeclaredField iconOnly[1] = {};
    iconOnly[0].field = "icon";
    iconOnly[0].type = static_cast<std::uint32_t>(Ck2NetValueType::Int32);
    iconOnly[0].integer = 7;
    Check(declareContent("event_modifier", "testmod", "twin_modifier", 0, 0, iconOnly, 1) == 1 &&
              declareContent("event_modifier", "testmod", "twin_modifier", 0, 0, iconOnly, 1) ==
                  1,
          "two declarations of one name both record");
    applyContent();
    Check(PluginLogged("declaration 'twin_modifier' refused: name already declared by "
                       "'testmod'"),
          "the duplicate name is one line naming the earlier mod");
    Check(object("twin_modifier") == nullptr, "a duplicate name appends no object");

    clearPending();
    resetApplied();
    setContentRegistry(nullptr);
    ResetEventModifierStandIn();
}

}  // namespace ck2net_test
