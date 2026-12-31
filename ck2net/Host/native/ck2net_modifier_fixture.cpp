// Ck2NetModifierFixture: see the header. The offsets are the plugin's constants.

#include "ck2net_modifier_fixture.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <string>

namespace ck2net
{
namespace
{
    constexpr std::size_t kCharacterSize = 0x200;
    constexpr std::size_t kRecordSize = 0x1000;
    constexpr std::size_t kValidityOffset = 0x1e9;
    constexpr unsigned char kValidBit = 2;
    constexpr std::size_t kRecordOffset = 0x28;
    constexpr std::size_t kListOffset = 0x9e4;
    constexpr std::size_t kCountOffset = 0x9f0;
    constexpr std::size_t kCapacityOffset = 0x9ec;
    constexpr std::size_t kEntrySize = 0x20;
    constexpr std::size_t kEntryDefinition = 0x10;
    constexpr std::size_t kEntryDate = 0x18;
    constexpr std::size_t kEntryInherit = 0x1c;
    constexpr std::size_t kEntryHidden = 0x1d;
    constexpr int kCapacity = 8;

    constexpr int kNeverDateWord = 0x29C77F8;
    constexpr int kDayTicks = 0x18;
    constexpr int kMaxDateWord = 446453376;
    // A day-aligned word after the 1.1.1 sentinel.
    constexpr int kNowBase = 44160000;

    unsigned char g_character[kCharacterSize] = {};
    unsigned char g_record[kRecordSize] = {};
    void* g_entries[kCapacity] = {};
    unsigned char g_definitionA = 0;
    unsigned char g_definitionB = 0;
    unsigned char g_manager = 0;
    unsigned char g_vtableMarker = 0;
    unsigned char g_world = 0;
    void* g_worldCell = nullptr;
    int g_now = kNowBase;
    void* g_addVtable[15] = {};
    void* g_removeVtable[15] = {};
    void* g_mutationVtable[15] = {};
    constexpr std::size_t kStandInExecuteSlot = 12;

    volatile int g_executeMarker = 0;
    void StandInAddExecute(void*, void*) { g_executeMarker = 1; }
    void StandInRemoveExecute(void*, void*) { g_executeMarker = 2; }

    int g_addCalls = 0;
    int g_removeCalls = 0;
    int g_logLines = 0;
    int g_errorLines = 0;
    int g_lastAddDays = 0;
    int g_lastAddHidden = 0;
    int g_lastAddInherit = 0;

    void* const kStudent = &g_definitionA;
    void* const kPlanning = &g_definitionB;

    int Count()
    {
        int count = 0;
        std::memcpy(&count, g_record + kCountOffset, sizeof(count));
        return count;
    }

    void SetCount(int count)
    {
        std::memcpy(g_record + kCountOffset, &count, sizeof(count));
    }

    void FreeEntries()
    {
        const int count = Count();
        for (int index = 0; index < count && index < kCapacity; ++index)
        {
            delete[] static_cast<unsigned char*>(g_entries[index]);
            g_entries[index] = nullptr;
        }
        SetCount(0);
    }

    int* __cdecl StandInCurrentDate(void* world)
    {
        if (world != &g_world)
            return nullptr;
        return &g_now;
    }

    void ResetCharacter()
    {
        FreeEntries();
        std::memset(g_character, 0, sizeof(g_character));
        std::memset(g_record, 0, sizeof(g_record));
        g_character[kValidityOffset] = kValidBit;
        void* record = g_record;
        std::memcpy(g_character + kRecordOffset, &record, sizeof(record));
        void* entries = g_entries;
        std::memcpy(g_record + kListOffset, &entries, sizeof(entries));
        int capacity = kCapacity;
        std::memcpy(g_record + kCapacityOffset, &capacity, sizeof(capacity));
        g_now = kNowBase;
        g_worldCell = &g_world;
    }

    void* StandInManager(void*, void*, void*, void*)
    {
        return &g_manager;
    }

    void* StandInFind(void* manager, const void* name)
    {
        if (manager == nullptr || name == nullptr)
            return nullptr;
        const auto& key = *static_cast<const std::string*>(name);
        if (key == "student_of_strategy")
            return kStudent;
        if (key == "planning_claimant_adventure")
            return kPlanning;
        return nullptr;
    }

    // The engine's add stores the sentinel for days < 0 and now + days * 0x18 otherwise
    // (0x1401B8160#L58-L64), overwriting the held instance's expiry in place when stacking is 0.
    void StandInAdd(void*, const void* name, int days, unsigned char hidden,
                    unsigned char inherit, unsigned char stacking)
    {
        ++g_addCalls;
        g_lastAddDays = days;
        g_lastAddHidden = hidden;
        g_lastAddInherit = inherit;
        void* definition = StandInFind(&g_manager, name);
        if (definition == nullptr)
        {
            ++g_logLines;
            return;
        }
        const int expiry = days < 0 ? kNeverDateWord : g_now + days * kDayTicks;

        int count = Count();
        if (stacking == 0)
        {
            for (int index = 0; index < count && index < kCapacity; ++index)
            {
                auto* entry = static_cast<unsigned char*>(g_entries[index]);
                void* held = nullptr;
                std::memcpy(&held, entry + kEntryDefinition, sizeof(held));
                if (held == definition)
                {
                    std::memcpy(entry + kEntryDate, &expiry, sizeof(expiry));
                    return;
                }
            }
        }
        if (count >= kCapacity)
            return;

        auto* entry = new (std::nothrow) unsigned char[kEntrySize];
        if (entry == nullptr)
            return;
        std::memset(entry, 0, kEntrySize);
        std::memcpy(entry + kEntryDefinition, &definition, sizeof(definition));
        std::memcpy(entry + kEntryDate, &expiry, sizeof(expiry));
        entry[kEntryInherit] = inherit;
        entry[kEntryHidden] = hidden;
        g_entries[count] = entry;
        SetCount(count + 1);
    }

    void StandInRemove(void*, void* definition)
    {
        ++g_removeCalls;
        int count = Count();
        for (int index = count - 1; index >= 0 && index < kCapacity; --index)
        {
            auto* entry = static_cast<unsigned char*>(g_entries[index]);
            void* held = nullptr;
            std::memcpy(&held, entry + kEntryDefinition, sizeof(held));
            if (held != definition)
                continue;
            g_entries[index] = g_entries[count - 1];
            g_entries[count - 1] = nullptr;
            delete[] entry;
            --count;
        }
        SetCount(count);
    }

    void StandInLog(int level, const char* text)
    {
        ++g_logLines;
        if (level >= 1)
            ++g_logLines;
        if (level == 2)
            ++g_errorLines;
        if (text != nullptr)
            std::printf("[modifier log %d] %s\n", level, text);
    }

    Ck2NetModifierEngine FullEngine()
    {
        Ck2NetModifierEngine engine{};
        engine.version = CK2NET_MODIFIER_API_VERSION;
        engine.modifierManager = reinterpret_cast<void*>(&StandInManager);
        engine.modifierFind = reinterpret_cast<void*>(&StandInFind);
        engine.addModifier = reinterpret_cast<void*>(&StandInAdd);
        engine.removeModifier = reinterpret_cast<void*>(&StandInRemove);
        for (int slot = 0; slot < 15; ++slot)
        {
            g_addVtable[slot] = &g_vtableMarker;
            g_removeVtable[slot] = &g_vtableMarker;
        }
        for (int slot = 0; slot < 15; ++slot)
            g_mutationVtable[slot] = &g_vtableMarker;
        g_mutationVtable[kStandInExecuteSlot] = reinterpret_cast<void*>(&StandInAdd);
        g_addVtable[kStandInExecuteSlot] = reinterpret_cast<void*>(&StandInAddExecute);
        g_removeVtable[kStandInExecuteSlot] = reinterpret_cast<void*>(&StandInRemoveExecute);
        engine.addEffectVtable = g_addVtable;
        engine.removeEffectVtable = g_removeVtable;
        engine.addEffectExecute = reinterpret_cast<void*>(&StandInAddExecute);
        engine.removeEffectExecute = reinterpret_cast<void*>(&StandInRemoveExecute);
        engine.log = &StandInLog;
        engine.worldPointerCell = &g_worldCell;
        engine.currentDate = reinterpret_cast<void*>(&StandInCurrentDate);
        return engine;
    }

    int EntryExpiry(int index)
    {
        int expiry = 0;
        if (index < 0 || index >= Count())
            return 0;
        std::memcpy(&expiry,
                    static_cast<const unsigned char*>(g_entries[index]) + kEntryDate,
                    sizeof(expiry));
        return expiry;
    }
}

int RunModifierFixtureCheck(void (*report)(const char* what, int ok))
{
    if (report == nullptr)
        return 1;

    int failures = 0;
    const auto check = [&](const char* what, bool ok) {
        report(what, ok ? 1 : 0);
        if (!ok)
            ++failures;
    };

    ResetCharacter();
    g_addCalls = 0;
    g_removeCalls = 0;
    g_logLines = 0;
    g_errorLines = 0;
    g_lastAddDays = 0;
    g_lastAddHidden = 0;
    g_lastAddInherit = 0;

    static Ck2NetModifierEngine binding;
    binding = FullEngine();
    const Ck2NetModifierEngine& full = binding;
    {
        Ck2NetModifierEngine broken = full;
        broken.version = CK2NET_MODIFIER_API_VERSION + 1;
        check("an engine with the wrong version is refused",
              Ck2NetModifier_Initialize(&broken) == CK2NET_MODIFIER_REFUSED);
        check("the first refusal is logged through the offered engine",
              g_logLines > 0 && g_errorLines > 0);
    }
    for (int slot = 0; slot < 7; ++slot)
    {
        Ck2NetModifierEngine broken = full;
        if (slot == 0)
            broken.modifierManager = nullptr;
        else if (slot == 1)
            broken.modifierFind = nullptr;
        else if (slot == 2)
            broken.addModifier = nullptr;
        else if (slot == 3)
            broken.removeModifier = nullptr;
        else if (slot == 4)
            broken.addEffectVtable = nullptr;
        else if (slot == 5)
            broken.removeEffectVtable = nullptr;
        else
            broken.log = nullptr;
        char what[96];
        std::snprintf(what, sizeof(what),
                      "an engine missing pointer %d is refused (the entry stays inert)",
                      slot + 1);
        check(what, Ck2NetModifier_Initialize(&broken) == CK2NET_MODIFIER_REFUSED);
    }
    {
        Ck2NetModifierEngine broken = full;
        broken.addEffectVtable = g_removeVtable;
        check("an add class vtable whose slot 12 is another Execute is refused",
              Ck2NetModifier_Initialize(&broken) == CK2NET_MODIFIER_REFUSED);
        Ck2NetModifierEngine brokenRemove = full;
        brokenRemove.removeEffectVtable = g_addVtable;
        check("a remove class vtable whose slot 12 is another Execute is refused",
              Ck2NetModifier_Initialize(&brokenRemove) == CK2NET_MODIFIER_REFUSED);

        Ck2NetModifierEngine wrongBody = full;
        wrongBody.addEffectVtable = g_mutationVtable;
        check("a vtable whose slot 12 is the mutation body, not the Execute, is refused",
              Ck2NetModifier_Initialize(&wrongBody) == CK2NET_MODIFIER_REFUSED);
        Ck2NetModifierEngine wrongExecute = full;
        wrongExecute.addEffectExecute = reinterpret_cast<void*>(&StandInAdd);
        check("an engine whose offered Execute is not the vtable's slot is refused",
              Ck2NetModifier_Initialize(&wrongExecute) == CK2NET_MODIFIER_REFUSED);
    }
    check("before a complete engine no entry adds anything",
          Ck2NetModifier_Add(g_character, "student_of_strategy", 30, 0) == 0 && Count() == 0);
    check("before a complete engine no entry removes anything",
          Ck2NetModifier_Remove(g_character, "student_of_strategy") == 0 && Count() == 0);
    check("before a complete engine Has answers false",
          Ck2NetModifier_Has(g_character, "student_of_strategy") == 0);
    {
        int days = 7;
        check("before a complete engine the duration entries refuse and DaysLeft clears to -2",
              Ck2NetModifier_DaysLeft(g_character, "student_of_strategy", &days) == 0 &&
                  days == -2 &&
                  Ck2NetModifier_ReduceDays(g_character, "student_of_strategy", 1, &days) == 0 &&
                  Ck2NetModifier_ExtendDays(g_character, "student_of_strategy", 1, &days) == 0);
    }

    check("the complete engine binds", Ck2NetModifier_Initialize(&full) == CK2NET_MODIFIER_BOUND);
    check("the same engine offered again binds (a reload)",
          Ck2NetModifier_Initialize(&full) == CK2NET_MODIFIER_BOUND);

    check("Has is false before the add", Ck2NetModifier_Has(g_character, "student_of_strategy") == 0);
    check("Add resolves the name and calls the engine's add path",
          Ck2NetModifier_Add(g_character, "student_of_strategy", 30, 0) == 1);
    check("the list holds one entry", Count() == 1);
    check("the add path received the days unchanged and wrote now + days * 0x18",
          g_lastAddDays == 30 && EntryExpiry(0) == kNowBase + 30 * kDayTicks);
    check("hidden = false wrote 0 at entry+0x1d",
          static_cast<unsigned char*>(g_entries[0])[kEntryHidden] == 0);
    check("Has is true after the add", Ck2NetModifier_Has(g_character, "student_of_strategy") == 1);

    check("Add of a second name writes a second entry",
          Ck2NetModifier_Add(g_character, "planning_claimant_adventure", 0, 1) == 1 && Count() == 2);
    check("days 0 reached the engine as the permanent -1 and stored the sentinel",
          g_lastAddDays == -1 && EntryExpiry(1) == kNeverDateWord);
    check("hidden = true wrote 1 at entry+0x1d",
          static_cast<unsigned char*>(g_entries[1])[kEntryHidden] == 1);
    check("Has is true for the second name",
          Ck2NetModifier_Has(g_character, "planning_claimant_adventure") == 1);

    const int removeBefore = g_removeCalls;
    check("Remove calls the engine's remove path and the modifier is gone",
          Ck2NetModifier_Remove(g_character, "student_of_strategy") == 1 &&
              g_removeCalls == removeBefore + 1);
    check("Has is false after the remove", Ck2NetModifier_Has(g_character, "student_of_strategy") == 0);
    check("the other entry survives", Count() == 1);

    const int errorsBeforeUnknown = g_errorLines;
    check("Add of a name the registry does not hold refuses",
          Ck2NetModifier_Add(g_character, "no_such_modifier", 0, 0) == 0);
    check("the missing definition wrote no entry", Count() == 1);
    check("Has of a name the registry does not hold answers false",
          Ck2NetModifier_Has(g_character, "no_such_modifier") == 0);
    check("Remove of a name the registry does not hold refuses",
          Ck2NetModifier_Remove(g_character, "no_such_modifier") == 0);
    check("the missing definition wrote a warning line, not an error",
          g_logLines > 0 && g_errorLines == errorsBeforeUnknown);

    check("Add of an empty name refuses", Ck2NetModifier_Add(g_character, "", 0, 0) == 0);
    check("Add of a null name refuses", Ck2NetModifier_Add(g_character, nullptr, 0, 0) == 0);

    check("a second add of the same name refreshes the one entry",
          Ck2NetModifier_Add(g_character, "planning_claimant_adventure", 10, 0) == 1 && Count() == 1);
    check("the re-add re-armed the expiry to now + 10 * 0x18",
          g_lastAddDays == 10 && EntryExpiry(0) == kNowBase + 10 * kDayTicks);

    check("RemoveAll empties the list", Ck2NetModifier_RemoveAll(g_character) == 1 && Count() == 0);
    check("RemoveAll is true on an already empty list", Ck2NetModifier_RemoveAll(g_character) == 1);
    check("Has is false for both names after RemoveAll",
          Ck2NetModifier_Has(g_character, "student_of_strategy") == 0 &&
              Ck2NetModifier_Has(g_character, "planning_claimant_adventure") == 0);

    check("Remove of a known modifier the character does not hold is true (it is gone)",
          Ck2NetModifier_Remove(g_character, "student_of_strategy") == 1);

    // --- modifier duration (engine API version 2) ---

    ResetCharacter();
    // Planning is permanent (the sentinel), student is timed at 10 days from kNowBase.
    check("Add stores the sentinel for a permanent modifier",
          Ck2NetModifier_Add(g_character, "planning_claimant_adventure", 0, 0) == 1 &&
              EntryExpiry(0) == kNeverDateWord);
    check("Add stores now + days * 0x18 for a timed modifier",
          Ck2NetModifier_Add(g_character, "student_of_strategy", 10, 0) == 1 &&
              EntryExpiry(1) == kNowBase + 10 * kDayTicks && Count() == 2);

    {
        int days = -2;
        check("ModifierDaysLeft reads the timed expiry as 10 days",
              Ck2NetModifier_DaysLeft(g_character, "student_of_strategy", &days) == 1 &&
                  days == 10);
        check("ModifierDaysLeft reads a permanent modifier as -1",
              Ck2NetModifier_DaysLeft(g_character, "planning_claimant_adventure", &days) == 1 &&
                  days == -1);
        g_now = kNowBase + 4 * kDayTicks;
        check("ModifierDaysLeft reads 6 after four days (now comes from the date accessor)",
              Ck2NetModifier_DaysLeft(g_character, "student_of_strategy", &days) == 1 &&
                  days == 6);
        g_now = kNowBase + 10 * kDayTicks;
        check("ModifierDaysLeft reads 0 on the expiry day itself",
              Ck2NetModifier_DaysLeft(g_character, "student_of_strategy", &days) == 1 &&
                  days == 0);
        g_now = kNowBase + 12 * kDayTicks;
        check("ModifierDaysLeft clamps a past expiry at 0",
              Ck2NetModifier_DaysLeft(g_character, "student_of_strategy", &days) == 1 &&
                  days == 0);
        g_now = kNowBase;
        days = 5;
        check("ModifierDaysLeft of an unknown name answers 0 and -2",
              Ck2NetModifier_DaysLeft(g_character, "no_such_modifier", &days) == 0 && days == -2);
    }

    {
        // Reduce: 10 days left minus 4 is Changed with the new expiry written.
        int days = 0;
        check("ModifierReduceDays writes entry+0x18 and answers Changed",
              Ck2NetModifier_ReduceDays(g_character, "student_of_strategy", 4, &days) == 1 &&
                  days == 6 && EntryExpiry(1) == kNowBase + 6 * kDayTicks);
        const int expiryBefore = EntryExpiry(1);
        const int linesBefore = g_logLines;
        check("ModifierReduceDays refuses days < 1 with one line and the expiry unchanged",
              Ck2NetModifier_ReduceDays(g_character, "student_of_strategy", 0, &days) == 0 &&
                  Ck2NetModifier_ReduceDays(g_character, "student_of_strategy", -3, &days) == 0 &&
                  EntryExpiry(1) == expiryBefore && g_logLines > linesBefore);
        check("ModifierReduceDays of a permanent modifier answers 3 and leaves the sentinel",
              Ck2NetModifier_ReduceDays(g_character, "planning_claimant_adventure", 5, &days) == 3 &&
                  EntryExpiry(0) == kNeverDateWord && Count() == 2);

        const int removesBefore = g_removeCalls;
        check("ModifierReduceDays to exactly today removes through the engine remove body",
              Ck2NetModifier_ReduceDays(g_character, "student_of_strategy", 6, &days) == 2 &&
                  days == 0 && g_removeCalls == removesBefore + 1 && Count() == 1 &&
                  Ck2NetModifier_Has(g_character, "student_of_strategy") == 0);
    }
    check("ModifierReduceDays below today removes without writing a past or sentinel expiry",
          [] {
              if (Ck2NetModifier_Add(g_character, "student_of_strategy", 3, 0) != 1)
                  return false;
              int days = 0;
              const int removesBefore = g_removeCalls;
              return Ck2NetModifier_ReduceDays(g_character, "student_of_strategy", 5, &days) == 2 &&
                     days == 0 && g_removeCalls == removesBefore + 1 && Count() == 1;
          }());
    check("ModifierReduceDays far past the sentinel removes instead of writing it",
          [] {
              if (Ck2NetModifier_Add(g_character, "student_of_strategy", 10, 0) != 1)
                  return false;
              int days = 0;
              return Ck2NetModifier_ReduceDays(g_character, "student_of_strategy", 2000000,
                                               &days) == 2 &&
                     Count() == 1 && Ck2NetModifier_Has(g_character, "student_of_strategy") == 0;
          }());
    {
        int days = 5;
        const int linesBefore = g_logLines;
        check("the duration entries refuse a known modifier the character does not hold with no line",
              Ck2NetModifier_DaysLeft(g_character, "student_of_strategy", &days) == 0 &&
                  days == -2 &&
                  Ck2NetModifier_ReduceDays(g_character, "student_of_strategy", 1, &days) == 0 &&
                  Ck2NetModifier_ExtendDays(g_character, "student_of_strategy", 1, &days) == 0 &&
                  g_logLines == linesBefore);
    }

    check("ModifierExtendDays adds the days to the expiry and answers Changed",
          [] {
              if (Ck2NetModifier_Add(g_character, "student_of_strategy", 4, 0) != 1)
                  return false;
              int days = 0;
              return Ck2NetModifier_ExtendDays(g_character, "student_of_strategy", 5, &days) == 1 &&
                     days == 9 && EntryExpiry(1) == kNowBase + 9 * kDayTicks;
          }());
    {
        int days = 0;
        const int expiryBefore = EntryExpiry(1);
        const int linesBefore = g_logLines;
        check("ModifierExtendDays refuses days < 1 with one line and the expiry unchanged",
              Ck2NetModifier_ExtendDays(g_character, "student_of_strategy", 0, &days) == 0 &&
                  Ck2NetModifier_ExtendDays(g_character, "student_of_strategy", -2, &days) == 0 &&
                  EntryExpiry(1) == expiryBefore && g_logLines > linesBefore);
        check("ModifierExtendDays of a permanent modifier answers 3 and leaves the sentinel",
              Ck2NetModifier_ExtendDays(g_character, "planning_claimant_adventure", 5, &days) == 3 &&
                  EntryExpiry(0) == kNeverDateWord && Count() == 2);
    }
    check("ModifierExtendDays refuses an expiry past 446453376 and keeps the old expiry",
          [] {
              const int daysToCap = (kMaxDateWord - kNowBase) / kDayTicks;
              if (Ck2NetModifier_Remove(g_character, "student_of_strategy") != 1 ||
                  Ck2NetModifier_Add(g_character, "student_of_strategy", daysToCap, 0) != 1)
                  return false;
              if (EntryExpiry(1) != kMaxDateWord)
                  return false;
              int days = 0;
              const int linesBefore = g_logLines;
              return Ck2NetModifier_ExtendDays(g_character, "student_of_strategy", 1, &days) == 0 &&
                     EntryExpiry(1) == kMaxDateWord && g_logLines > linesBefore;
          }());

    {
        // Unknown names and missing pointer fields match the existing entries' pattern.
        const int linesBefore = g_logLines;
        int days = 0;
        check("the duration entries refuse an unknown name with a warning line",
              Ck2NetModifier_DaysLeft(g_character, "no_such_modifier", &days) == 0 &&
                  Ck2NetModifier_ReduceDays(g_character, "no_such_modifier", 1, &days) == 0 &&
                  Ck2NetModifier_ExtendDays(g_character, "no_such_modifier", 1, &days) == 0 &&
                  g_logLines > linesBefore);
    }
    {
        const int countBefore = Count();
        const int expiryBefore = EntryExpiry(1);
        binding.worldPointerCell = nullptr;
        const int linesBefore = g_logLines;
        int days = 0;
        check("without the world pointer cell the duration entries refuse with one line each",
              Ck2NetModifier_DaysLeft(g_character, "student_of_strategy", &days) == 0 &&
                  days == -2 &&
                  Ck2NetModifier_ReduceDays(g_character, "student_of_strategy", 1, &days) == 0 &&
                  Ck2NetModifier_ExtendDays(g_character, "student_of_strategy", 1, &days) == 0 &&
                  g_logLines >= linesBefore + 6 &&
                  Count() == countBefore && EntryExpiry(1) == expiryBefore);
        check("Has keeps working without the date accessor",
              Ck2NetModifier_Has(g_character, "student_of_strategy") == 1);
        binding.worldPointerCell = &g_worldCell;
        binding.currentDate = nullptr;
        check("without the date accessor the duration entries still refuse",
              Ck2NetModifier_DaysLeft(g_character, "student_of_strategy", &days) == 0 &&
                  Ck2NetModifier_ReduceDays(g_character, "student_of_strategy", 1, &days) == 0 &&
                  Ck2NetModifier_ExtendDays(g_character, "student_of_strategy", 1, &days) == 0);
        binding.currentDate = reinterpret_cast<void*>(&StandInCurrentDate);
        check("with the accessor back the timed read works again",
              Ck2NetModifier_DaysLeft(g_character, "student_of_strategy", &days) == 1);
    }

    check("a null character refuses every entry",
          Ck2NetModifier_Has(nullptr, "student_of_strategy") == 0 &&
              Ck2NetModifier_Add(nullptr, "student_of_strategy", 0, 0) == 0 &&
              Ck2NetModifier_Remove(nullptr, "student_of_strategy") == 0 &&
              Ck2NetModifier_RemoveAll(nullptr) == 0 &&
              Ck2NetModifier_DaysLeft(nullptr, "student_of_strategy", nullptr) == 0 &&
              Ck2NetModifier_ReduceDays(nullptr, "student_of_strategy", 1, nullptr) == 0 &&
              Ck2NetModifier_ExtendDays(nullptr, "student_of_strategy", 1, nullptr) == 0);
    g_character[kValidityOffset] = 0;
    check("a destroyed character refuses every entry",
          Ck2NetModifier_Has(g_character, "student_of_strategy") == 0 &&
              Ck2NetModifier_Add(g_character, "student_of_strategy", 0, 0) == 0 &&
              Ck2NetModifier_RemoveAll(g_character) == 0 &&
              Ck2NetModifier_DaysLeft(g_character, "student_of_strategy", nullptr) == 0 &&
              Ck2NetModifier_ReduceDays(g_character, "student_of_strategy", 1, nullptr) == 0 &&
              Ck2NetModifier_ExtendDays(g_character, "student_of_strategy", 1, nullptr) == 0);
    g_character[kValidityOffset] = kValidBit;
    void* savedRecord = nullptr;
    std::memcpy(&savedRecord, g_character + kRecordOffset, sizeof(savedRecord));
    void* none = nullptr;
    std::memcpy(g_character + kRecordOffset, &none, sizeof(none));
    {
        int days = 0;
        const int linesBefore = g_logLines;
        check("a character with no record refuses Add, Remove and the duration entries",
              Ck2NetModifier_Add(g_character, "student_of_strategy", 0, 0) == 0 &&
                  Ck2NetModifier_Remove(g_character, "student_of_strategy") == 0 &&
                  Ck2NetModifier_DaysLeft(g_character, "student_of_strategy", &days) == 0 &&
                  Ck2NetModifier_ReduceDays(g_character, "student_of_strategy", 1, &days) == 0 &&
                  Ck2NetModifier_ExtendDays(g_character, "student_of_strategy", 1, &days) == 0 &&
                  g_logLines > linesBefore);
    }
    std::memcpy(g_character + kRecordOffset, &savedRecord, sizeof(savedRecord));

    ResetCharacter();
    return failures;
}

void* ModifierFixtureCharacter()
{
    return g_character;
}
}
