// Scripted score values: the anchor mechanism, apply thunk math, rollback, refusals, define.
#include "ck2net_plugin_test_fixture.h"

#include <cmath>
#include <limits>

namespace ck2net_test {

namespace {

constexpr std::size_t kModifierVtableSlots = 24;
constexpr std::size_t kModifierFactorOffset = 0x60;
constexpr std::size_t kContextCharacterOffset = 0x48;
constexpr std::uint64_t kIdScoreValueSingleton = 17206;
constexpr std::uint64_t kIdScoreValueFind = 17211;
constexpr std::uint64_t kIdScoreValueInsert = 17195;
constexpr std::uint64_t kIdScoreValueVtable = 201193;
constexpr std::uint64_t kIdScoreValueMultVtable = 201101;
constexpr std::uint64_t kIdScoreValueAddVtable = 201098;

alignas(16) std::uintptr_t g_multVtable[kModifierVtableSlots];
alignas(16) std::uintptr_t g_addVtable[kModifierVtableSlots];
alignas(16) std::uintptr_t g_scoreObjectVtable[kModifierVtableSlots];
alignas(16) std::uintptr_t g_sentinelVtable[kModifierVtableSlots];

alignas(16) unsigned char g_fakeSingleton[0x4C0];
alignas(16) unsigned char g_sentinelObject[0x50];
alignas(16) unsigned char g_context[0x108];
void* g_scoreCharacter = reinterpret_cast<void*>(0x123450);

int g_multFloatCalls = 0;
int g_multIntCalls = 0;
int g_addFloatCalls = 0;
int g_addIntCalls = 0;
int g_scoreAllocs = 0;
int g_scoreFrees = 0;

void* __cdecl CountingScoreAlloc(std::size_t size) {
    ++g_scoreAllocs;
    return ::operator new(size);
}

void __cdecl CountingScoreFree(void* block) {
    ++g_scoreFrees;
    ::operator delete(block);
}

void* __cdecl ScoreUnusedSlot() { return nullptr; }
unsigned char __cdecl ScoreAlwaysTrue(void*, void*) { return 1; }

void __cdecl StandInMultFloat(void* self, float* value, char* keepGoing, void*) {
    ++g_multFloatCalls;
    const int factor = *reinterpret_cast<int*>(static_cast<unsigned char*>(self) + kModifierFactorOffset);
    const float result = *value * (static_cast<float>(factor) / 1000.0f);
    *value = result;
    if (!(result > 0.0f) && keepGoing != nullptr) *keepGoing = 0;
}

void __cdecl StandInMultInt(void* self, int* value, char* keepGoing, void*) {
    ++g_multIntCalls;
    const int factor = *reinterpret_cast<int*>(static_cast<unsigned char*>(self) + kModifierFactorOffset);
    const int result = static_cast<int>((static_cast<long long>(*value) * factor) / 1000);
    *value = result;
    if (result <= 0 && keepGoing != nullptr) *keepGoing = 0;
}

void __cdecl StandInAddFloat(void* self, float* value, char*, void*) {
    ++g_addFloatCalls;
    const int points = *reinterpret_cast<int*>(static_cast<unsigned char*>(self) + kModifierFactorOffset);
    *value += static_cast<float>(points) / 1000.0f;
}

void __cdecl StandInAddInt(void* self, int* value, char*, void*) {
    ++g_addIntCalls;
    const int points = *reinterpret_cast<int*>(static_cast<unsigned char*>(self) + kModifierFactorOffset);
    *value += points;
}

struct FakeScoreMapEntry {
    std::string name;
    void* object = nullptr;
};

constexpr int kMaxFakeEntries = 16;
FakeScoreMapEntry g_fakeMap[kMaxFakeEntries];
int g_fakeMapCount = 0;

std::string ReadRawString(void* rawString) {
    auto* bytes = static_cast<unsigned char*>(rawString);
    std::size_t size = 0;
    std::size_t capacity = 0;
    std::memcpy(&size, bytes + 0x10, sizeof(size));
    std::memcpy(&capacity, bytes + 0x18, sizeof(capacity));
    const char* data = capacity < 0x10 ? reinterpret_cast<const char*>(bytes)
                                       : *reinterpret_cast<const char**>(bytes);
    return std::string(data, size);
}

void ResetScoreMap() {
    for (int index = 0; index < kMaxFakeEntries; ++index) {
        g_fakeMap[index].name.clear();
        g_fakeMap[index].object = nullptr;
    }
    g_fakeMapCount = 0;
    std::memset(g_fakeSingleton, 0, sizeof(g_fakeSingleton));
    std::memset(g_sentinelObject, 0, sizeof(g_sentinelObject));
    void* sentinelVtable = g_sentinelVtable;
    std::memcpy(g_sentinelObject, &sentinelVtable, sizeof(sentinelVtable));
}

void MapAdd(const char* name, void* object) {
    if (g_fakeMapCount >= kMaxFakeEntries) return;
    g_fakeMap[g_fakeMapCount].name = name;
    g_fakeMap[g_fakeMapCount].object = object;
    ++g_fakeMapCount;
}

void* __cdecl FakeScoreSingleton() { return g_fakeSingleton; }

void* __cdecl FakeScoreFind(void* singleton, void* rawString) {
    if (singleton != g_fakeSingleton) return g_sentinelObject;
    const std::string name = ReadRawString(rawString);
    for (int index = 0; index < g_fakeMapCount; ++index) {
        if (g_fakeMap[index].name == name) return g_fakeMap[index].object;
    }
    return g_sentinelObject;
}

void* __cdecl FakeScoreInsert(void* map, void* rawString) {
    if (map != g_fakeSingleton + 0x480) return nullptr;
    const std::string name = ReadRawString(rawString);
    for (int index = 0; index < g_fakeMapCount; ++index) {
        if (g_fakeMap[index].name == name) return &g_fakeMap[index].object;
    }
    if (g_fakeMapCount >= kMaxFakeEntries) return nullptr;
    g_fakeMap[g_fakeMapCount].name = name;
    g_fakeMap[g_fakeMapCount].object = nullptr;
    return &g_fakeMap[g_fakeMapCount++].object;
}

struct FakeModifier {
    alignas(16) unsigned char bytes[0x88];
};

struct FakeScoreObject {
    alignas(16) unsigned char bytes[0x50];
    void* modifiers[8];
};

void InitModifier(FakeModifier& modifier, std::uintptr_t* vtable, int factor) {
    std::memset(modifier.bytes, 0, sizeof(modifier.bytes));
    void* vtablePointer = vtable;
    std::memcpy(modifier.bytes, &vtablePointer, sizeof(vtablePointer));
    const std::uint32_t classWord = 0x18e;
    std::memcpy(modifier.bytes + 0x08, &classWord, sizeof(classWord));
    std::memcpy(modifier.bytes + kModifierFactorOffset, &factor, sizeof(factor));
}

void InitScoreObject(FakeScoreObject& object, FakeModifier** modifiers, std::size_t count) {
    std::memset(&object, 0, sizeof(object));
    void* vtable = g_scoreObjectVtable;
    std::memcpy(object.bytes, &vtable, sizeof(vtable));
    const std::uint32_t classWord = 0x18e;
    std::memcpy(object.bytes + 0x08, &classWord, sizeof(classWord));
    for (std::size_t index = 0; index < count && index < 8; ++index)
        object.modifiers[index] = modifiers[index];
    void** begin = count > 0 ? &object.modifiers[0] : nullptr;
    void** end = count > 0 ? &object.modifiers[count] : nullptr;
    std::memcpy(object.bytes + 0x10, &begin, sizeof(begin));
    std::memcpy(object.bytes + 0x18, &end, sizeof(end));
    std::memcpy(object.bytes + 0x20, &end, sizeof(end));
}

void InitVtables() {
    for (std::size_t slot = 0; slot < kModifierVtableSlots; ++slot) {
        g_multVtable[slot] = reinterpret_cast<std::uintptr_t>(&ScoreUnusedSlot);
        g_addVtable[slot] = reinterpret_cast<std::uintptr_t>(&ScoreUnusedSlot);
        g_scoreObjectVtable[slot] = reinterpret_cast<std::uintptr_t>(&ScoreUnusedSlot);
        g_sentinelVtable[slot] = reinterpret_cast<std::uintptr_t>(&ScoreUnusedSlot);
    }
    g_multVtable[6] = reinterpret_cast<std::uintptr_t>(&ScoreAlwaysTrue);
    g_addVtable[6] = reinterpret_cast<std::uintptr_t>(&ScoreAlwaysTrue);
    g_multVtable[19] = reinterpret_cast<std::uintptr_t>(&StandInMultFloat);
    g_multVtable[20] = reinterpret_cast<std::uintptr_t>(&StandInMultInt);
    g_addVtable[19] = reinterpret_cast<std::uintptr_t>(&StandInAddFloat);
    g_addVtable[20] = reinterpret_cast<std::uintptr_t>(&StandInAddInt);
    g_scoreObjectVtable[6] = reinterpret_cast<std::uintptr_t>(&ScoreAlwaysTrue);
}

void* VtableOf(const void* object) {
    void* vtable = nullptr;
    std::memcpy(&vtable, object, sizeof(vtable));
    return vtable;
}

float CallFloat(void* object, float value, char& keepGoing, void* context) {
    auto* vtable = static_cast<std::uintptr_t*>(VtableOf(object));
    auto apply = reinterpret_cast<void(__cdecl*)(void*, float*, char*, void*)>(vtable[19]);
    apply(object, &value, &keepGoing, context);
    return value;
}

int CallInt(void* object, int value, char& keepGoing, void* context) {
    auto* vtable = static_cast<std::uintptr_t*>(VtableOf(object));
    auto apply = reinterpret_cast<void(__cdecl*)(void*, int*, char*, void*)>(vtable[20]);
    apply(object, &value, &keepGoing, context);
    return value;
}

int CountLinesWith(const char* needle) {
    int count = 0;
    for (const std::string& line : g_pluginLog) {
        if (line.find(needle) != std::string::npos) ++count;
    }
    return count;
}

}  // namespace

void RunScoreValueTests(HMODULE module) {
    std::printf("\n[score values: anchor, apply thunk math, rollback, define]\n");

    auto registerScoreValue = reinterpret_cast<int (*)(const char*, const char*, int, int)>(
        GetProcAddress(module, "Ck2NetTest_RegisterScoreValue"));
    auto hasScoreValue = reinterpret_cast<int (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_HasScoreValue"));
    auto scoreMark = reinterpret_cast<unsigned long long (*)()>(
        GetProcAddress(module, "Ck2NetTest_ScoreValueMark"));
    auto scoreRollback = reinterpret_cast<void (*)(unsigned long long)>(
        GetProcAddress(module, "Ck2NetTest_ScoreValueRollback"));
    auto setAnswer = reinterpret_cast<void (*)(double)>(
        GetProcAddress(module, "Ck2NetTest_SetScoreValueAnswer"));
    auto resetBody = reinterpret_cast<void (*)()>(
        GetProcAddress(module, "Ck2NetTest_ResetScoreValueBody"));
    auto bodyCalls = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ScoreValueBodyCalls"));
    auto lastInput = reinterpret_cast<double (*)()>(
        GetProcAddress(module, "Ck2NetTest_ScoreValueLastInput"));
    auto lastScope = reinterpret_cast<void* (*)()>(
        GetProcAddress(module, "Ck2NetTest_ScoreValueLastScope"));

    Check(registerScoreValue != nullptr && hasScoreValue != nullptr && scoreMark != nullptr &&
              scoreRollback != nullptr && setAnswer != nullptr && resetBody != nullptr &&
              bodyCalls != nullptr && lastInput != nullptr && lastScope != nullptr,
          "the score-value seams are exported");
    if (registerScoreValue == nullptr || hasScoreValue == nullptr || scoreMark == nullptr ||
        scoreRollback == nullptr || setAnswer == nullptr || resetBody == nullptr ||
        bodyCalls == nullptr || lastInput == nullptr || lastScope == nullptr) {
        return;
    }

    const std::vector<std::string> savedLog = g_pluginLog;
    const unsigned long long initialMark = scoreMark();
    InitVtables();
    ResetScoreMap();
    std::memset(g_context, 0, sizeof(g_context));
    std::memcpy(g_context + kContextCharacterOffset, &g_scoreCharacter, sizeof(g_scoreCharacter));

    StubAddOverrideClass(kIdScoreValueMultVtable, g_multVtable);
    StubAddOverrideClass(kIdScoreValueAddVtable, g_addVtable);
    StubAddOverrideClass(kIdScoreValueVtable, g_scoreObjectVtable);
    StubAddOverrideClass(kIdScoreValueSingleton, reinterpret_cast<void*>(&FakeScoreSingleton));
    StubAddOverrideClass(kIdScoreValueFind, reinterpret_cast<void*>(&FakeScoreFind));
    StubAddOverrideClass(kIdScoreValueInsert, reinterpret_cast<void*>(&FakeScoreInsert));
    StubAddOverrideClass(26477, reinterpret_cast<void*>(&CountingScoreAlloc));
    StubAddOverrideClass(26486, reinterpret_cast<void*>(&CountingScoreFree));

    // 1. A name absent from the engine map is refused with one line.
    g_pluginLog.clear();
    Check(registerScoreValue("moda", "missing_score", 0, 0) == 0,
          "an override of a name not in common/scripted_score_values is refused");
    Check(CountLinesWith("score value 'missing_score'") == 1 &&
              PluginLogged("not defined in common/scripted_score_values") &&
              PluginLogged("refused"),
          "the missing-name refusal is one line and names the map");
    Check(hasScoreValue("missing_score") == 0,
          "HasScoreValue answers false for an absent name");

    // 2. A score value with no modifiers has no anchor: one clear refusal.
    {
        FakeScoreObject object;
        InitScoreObject(object, nullptr, 0);
        MapAdd("no_anchor_score", object.bytes);
        g_pluginLog.clear();
        Check(registerScoreValue("moda", "no_anchor_score", 0, 0) == 0,
              "a score value with no modifier is refused");
        Check(CountLinesWith("score value 'no_anchor_score'") == 1 &&
                  PluginLogged("no modifier to take over") &&
                  PluginLogged("placeholder modifier") &&
                  PluginLogged("refused"),
              "the missing-anchor refusal tells the author to add a placeholder modifier");
        Check(VtableOf(object.bytes) == static_cast<void*>(g_scoreObjectVtable),
              "the refused score value object is left untouched");
    }

    // 3. Multiply override: vtable copy/patch, both families, neutered other modifier,
    //    first-wins duplicate, rollback restores the original vtable.
    {
        ResetScoreMap();
        FakeModifier anchor;
        FakeModifier other;
        InitModifier(anchor, g_multVtable, 1500);
        InitModifier(other, g_addVtable, 250);
        FakeModifier* modifiers[2] = {&anchor, &other};
        FakeScoreObject object;
        InitScoreObject(object, modifiers, 2);
        MapAdd("score_mult", object.bytes);

        char keepGoing = 1;
        g_multIntCalls = 0;
        Check(CallInt(anchor.bytes, 10000, keepGoing, g_context) == 15000 &&
                  keepGoing == 1 && g_multIntCalls == 1,
              "before registration the anchor runs the engine-style modifier math");
        Check(VtableOf(anchor.bytes) == static_cast<void*>(g_multVtable),
              "before registration the anchor keeps its class vtable");

        const unsigned long long mark = scoreMark();
        g_pluginLog.clear();
        resetBody();
        setAnswer(2.0);
        Check(registerScoreValue("moda", "score_mult", 0, 0) == 1,
              "a multiply override on a multiplicative anchor registers");
        Check(PluginLogged("score value 'score_mult' (multiply override, mod 'moda')") &&
                  PluginLogged("multiplicative") && PluginLogged("1 other modifier(s) neutered"),
              "the registration line names the score value, mode, anchor class and neutering");
        Check(bodyCalls() == 0, "registration itself runs no body");

        void* anchorVtable = VtableOf(anchor.bytes);
        void* otherVtable = VtableOf(other.bytes);
        Check(anchorVtable != static_cast<void*>(g_multVtable),
              "the anchor object's vptr is swapped to the host vtable copy");
        Check(otherVtable != static_cast<void*>(g_addVtable),
              "the other shared modifier's vptr is swapped too");
        auto* copied = static_cast<std::uintptr_t*>(anchorVtable);
        Check(copied[6] == g_multVtable[6] && copied[17] == g_multVtable[17] &&
                  copied[21] == g_multVtable[21] &&
                  copied[19] != g_multVtable[19] && copied[20] != g_multVtable[20],
              "the host vtable copy keeps the class's other slots and patches only 19/20");

        keepGoing = 1;
        Check(CallInt(anchor.bytes, 10000, keepGoing, g_context) == 20000 &&
                  keepGoing == 1 && bodyCalls() == 1 && lastScope() == g_scoreCharacter &&
                  std::fabs(lastInput() - 1.5) < 1e-9,
              "the int apply path multiplies thousandths and passes the scope character");
        keepGoing = 1;
        const float floatResult = CallFloat(anchor.bytes, 1.25f, keepGoing, g_context);
        Check(std::fabs(floatResult - 2.5f) < 1e-6 && keepGoing == 1,
              "the float apply path multiplies the float");

        setAnswer(1.3);
        keepGoing = 1;
        const float fractional = CallFloat(anchor.bytes, 1.0f, keepGoing, g_context);
        Check(std::fabs(fractional - 1.3f) < 1e-6 &&
                  static_cast<int>(fractional * 1000.0f) != 1000,
              "the float path keeps the fractional result with no int truncation");
        setAnswer(1.5);
        keepGoing = 1;
        Check(CallInt(anchor.bytes, 333, keepGoing, g_context) == 499,
              "the int path truncates like the engine (333 * 1500 / 1000 = 499)");

        setAnswer(0.0);
        keepGoing = 1;
        Check(CallInt(anchor.bytes, 10000, keepGoing, g_context) == 0 && keepGoing == 0,
              "a non-positive int result sets keepGoing to 0");
        keepGoing = 1;
        const float zeroFloat = CallFloat(anchor.bytes, 4.0f, keepGoing, g_context);
        Check(zeroFloat == 0.0f && keepGoing == 0,
              "a non-positive float result sets keepGoing to 0");

        const int multBefore = g_multIntCalls;
        const int addBefore = g_addIntCalls;
        keepGoing = 1;
        Check(CallInt(other.bytes, 10000, keepGoing, g_context) == 10000 &&
                  keepGoing == 1 && g_addIntCalls == addBefore,
              "the neutered additive modifier is a no-op and calls no original slot");
        keepGoing = 1;
        Check(std::fabs(CallFloat(other.bytes, 2.5f, keepGoing, g_context) - 2.5f) < 1e-6,
              "the neutered modifier is a no-op on the float path too");
        (void)multBefore;

        g_pluginLog.clear();
        resetBody();
        Check(registerScoreValue("modb", "score_mult", 0, 0) == 0,
              "a second mod registering the same score value is refused");
        Check(PluginLogged("already registered by mod 'moda'") &&
                  PluginLogged("the first registration wins"),
              "the duplicate refusal names the first mod and first-wins");
        Check(bodyCalls() == 0 && VtableOf(anchor.bytes) == anchorVtable,
              "the refused duplicate did not run a body or change the anchor");

        scoreRollback(mark);
        Check(VtableOf(anchor.bytes) == static_cast<void*>(g_multVtable) &&
                  VtableOf(other.bytes) == static_cast<void*>(g_addVtable),
              "rollback restores every anchor and neutered modifier vptr");
        g_multIntCalls = 0;
        keepGoing = 1;
        Check(CallInt(anchor.bytes, 10000, keepGoing, g_context) == 15000 &&
                  g_multIntCalls == 1,
              "after rollback the engine-style modifier math runs again");
        resetBody();
        Check(registerScoreValue("modc", "score_mult", 1, 0) == 1,
              "after rollback another mod may claim the same score value");
        scoreRollback(mark);
    }

    // 4. Add-points override, set override, wrap and add-modifier on both anchor classes.
    {
        ResetScoreMap();
        FakeModifier anchor;
        FakeModifier other;
        InitModifier(anchor, g_addVtable, 250);
        InitModifier(other, g_multVtable, 1500);
        FakeModifier* modifiers[2] = {&anchor, &other};
        FakeScoreObject object;
        InitScoreObject(object, modifiers, 2);
        MapAdd("score_add", object.bytes);

        const unsigned long long mark = scoreMark();
        setAnswer(3.0);
        resetBody();
        g_pluginLog.clear();
        Check(registerScoreValue("moda", "score_add", 1, 0) == 1,
              "an add-points override on an additive anchor registers");
        Check(PluginLogged("additive") && PluginLogged("1 other modifier(s) neutered"),
              "the additive anchor is taken over by its own class vtable copy");
        char keepGoing = 1;
        Check(CallInt(anchor.bytes, 10000, keepGoing, g_context) == 13000 &&
                  keepGoing == 1,
              "int add-points adds points * 1000 thousandths");
        keepGoing = 1;
        Check(std::fabs(CallFloat(anchor.bytes, 2.0f, keepGoing, g_context) - 5.0f) < 1e-6,
              "float add-points adds points with no truncation");
        keepGoing = 1;
        setAnswer(-20.0);
        Check(CallInt(anchor.bytes, 10000, keepGoing, g_context) == -10000 &&
                  keepGoing == 0,
              "an add that drives the value <= 0 stops later modifiers");
        scoreRollback(mark);

        setAnswer(7.5);
        resetBody();
        Check(registerScoreValue("moda", "score_add", 2, 0) == 1,
              "a set override registers");
        keepGoing = 1;
        Check(CallInt(anchor.bytes, 100, keepGoing, g_context) == 7500 &&
                  keepGoing == 1,
              "int set writes the absolute value in thousandths");
        keepGoing = 1;
        Check(std::fabs(CallFloat(anchor.bytes, 1.0f, keepGoing, g_context) - 7.5f) < 1e-6,
              "float set writes the absolute float");
        scoreRollback(mark);

        // Wrap on the multiplicative anchor: input is +0x60 / 1000, result applies as multiply.
        ResetScoreMap();
        InitModifier(anchor, g_multVtable, 1500);
        InitModifier(other, g_addVtable, 250);
        InitScoreObject(object, modifiers, 2);
        MapAdd("score_wrap_mult", object.bytes);
        setAnswer(2.0);
        resetBody();
        Check(registerScoreValue("moda", "score_wrap_mult", 3, 0) == 1,
              "a wrap on a multiplicative anchor registers");
        keepGoing = 1;
        Check(CallInt(anchor.bytes, 10000, keepGoing, g_context) == 20000 &&
                  std::fabs(lastInput() - 1.5) < 1e-9,
              "wrap delivers the original factor (1.5) and applies the result as a multiplier");
        keepGoing = 1;
        Check(std::fabs(CallFloat(anchor.bytes, 2.0f, keepGoing, g_context) - 4.0f) < 1e-6,
              "wrap on the float path multiplies by the returned factor");
        Check(VtableOf(other.bytes) == static_cast<void*>(g_addVtable),
              "wrap leaves the score value's other modifiers live");
        scoreRollback(mark);

        // Wrap on an additive anchor: input is points, result applies as add.
        InitModifier(anchor, g_addVtable, 250);
        InitModifier(other, g_multVtable, 1500);
        InitScoreObject(object, modifiers, 2);
        MapAdd("score_wrap_add", object.bytes);
        setAnswer(3.5);
        resetBody();
        Check(registerScoreValue("moda", "score_wrap_add", 3, 0) == 1,
              "a wrap on an additive anchor registers");
        keepGoing = 1;
        Check(CallInt(anchor.bytes, 10000, keepGoing, g_context) == 13500 &&
                  std::fabs(lastInput() - 0.25) < 1e-9,
              "wrap delivers the original points (0.25) and adds the returned points");
        keepGoing = 1;
        Check(std::fabs(CallFloat(anchor.bytes, 2.0f, keepGoing, g_context) - 5.5f) < 1e-6,
              "wrap on the additive float path adds the returned points");
        Check(VtableOf(other.bytes) == static_cast<void*>(g_multVtable),
              "additive wrap leaves the other modifier live");
        scoreRollback(mark);

        // Add-modifier keeps the original math then adds points.
        setAnswer(0.5);
        resetBody();
        g_addIntCalls = 0;
        g_addFloatCalls = 0;
        Check(registerScoreValue("moda", "score_wrap_add", 4, 0) == 1,
              "an add-modifier on an additive anchor registers");
        keepGoing = 1;
        Check(CallInt(anchor.bytes, 10000, keepGoing, g_context) == 10750 &&
                  g_addIntCalls == 1,
              "add-modifier runs the original additive slot then adds points");
        keepGoing = 1;
        Check(std::fabs(CallFloat(anchor.bytes, 2.0f, keepGoing, g_context) - 2.75f) < 1e-6 &&
                  g_addFloatCalls == 1,
              "add-modifier on the float path keeps the original addition and adds points");
        scoreRollback(mark);

        InitModifier(anchor, g_multVtable, 1500);
        InitModifier(other, g_addVtable, 250);
        InitScoreObject(object, modifiers, 2);
        MapAdd("score_addmod_mult", object.bytes);
        setAnswer(0.5);
        resetBody();
        g_multIntCalls = 0;
        Check(registerScoreValue("moda", "score_addmod_mult", 4, 0) == 1,
              "an add-modifier on a multiplicative anchor registers");
        keepGoing = 1;
        Check(CallInt(anchor.bytes, 10000, keepGoing, g_context) == 15500 &&
                  g_multIntCalls == 1,
              "add-modifier after a multiplier keeps the multiply then adds points");
        keepGoing = 1;
        Check(std::fabs(CallFloat(anchor.bytes, 2.0f, keepGoing, g_context) - 3.5f) < 1e-6,
              "add-modifier after a float multiplier adds points");
        scoreRollback(mark);

        // NaN and missing scope are identity.
        ResetScoreMap();
        InitModifier(anchor, g_multVtable, 1500);
        InitScoreObject(object, modifiers, 1);
        MapAdd("score_nan", object.bytes);
        g_pluginLog.clear();
        resetBody();
        Check(registerScoreValue("moda", "score_nan", 0, 1) == 1,
              "an override with a non-finite body answer registers");
        keepGoing = 1;
        Check(CallInt(anchor.bytes, 10000, keepGoing, g_context) == 10000 &&
                  keepGoing == 1 && bodyCalls() == 1,
              "a NaN body answer is treated as identity (factor 1)");
        Check(PluginLogged("non-finite value - treated as identity"),
              "the non-finite body is reported once");
        scoreRollback(mark);

        g_pluginLog.clear();
        ResetScoreMap();
        InitModifier(anchor, g_multVtable, 1500);
        InitScoreObject(object, modifiers, 1);
        MapAdd("score_noscope", object.bytes);
        setAnswer(2.0);
        resetBody();
        Check(registerScoreValue("moda", "score_noscope", 0, 0) == 1,
              "an override with no scope available registers");
        unsigned char bareContext[0x108] = {};
        keepGoing = 1;
        Check(CallInt(anchor.bytes, 10000, keepGoing, bareContext) == 10000 &&
                  keepGoing == 1 && bodyCalls() == 0,
              "a missing scope character is identity and the body is not called");
        Check(PluginLogged("no scope character in the evaluation context"),
              "the missing scope is reported once");
        scoreRollback(mark);
    }

    // 5. Defining a new name inserts a host modifier into the engine map.
    {
        ResetScoreMap();
        const unsigned long long mark = scoreMark();
        g_pluginLog.clear();
        resetBody();
        setAnswer(2.0);
        Check(registerScoreValue("moda", "defined_score", 5, 0) == 1,
              "ScoreValue mode 5 defines a missing name");
        Check(PluginLogged("score value 'defined_score' defined (mod 'moda')") &&
                  PluginLogged("dropped at parse"),
              "the define line states the late-load limit honestly");
        Check(hasScoreValue("defined_score") == 1,
              "the defined name resolves through the engine map lookup");
        void* definedObject = nullptr;
        for (int index = 0; index < g_fakeMapCount; ++index) {
            if (g_fakeMap[index].name == "defined_score") definedObject = g_fakeMap[index].object;
        }
        Check(definedObject != nullptr &&
                  VtableOf(definedObject) == static_cast<void*>(g_scoreObjectVtable),
              "the defined score object carries the engine score-value vtable");
        if (definedObject != nullptr) {
            auto* bytes = static_cast<unsigned char*>(definedObject);
            void* begin = nullptr;
            void* end = nullptr;
            std::memcpy(&begin, bytes + 0x10, sizeof(begin));
            std::memcpy(&end, bytes + 0x18, sizeof(end));
            Check(begin != nullptr && end > begin &&
                      (static_cast<unsigned char*>(end) -
                       static_cast<unsigned char*>(begin)) == sizeof(void*),
                  "the defined score object holds one modifier pointer");
            if (begin != nullptr && end > begin) {
                void* modifier = nullptr;
                std::memcpy(&modifier, begin, sizeof(modifier));
                void* modifierVtable = VtableOf(modifier);
                Check(modifier != nullptr &&
                          modifierVtable != static_cast<void*>(g_multVtable),
                      "the defined modifier carries the host vtable copy");
                char keepGoing = 1;
                Check(CallInt(modifier, 10000, keepGoing, g_context) == 20000 &&
                          bodyCalls() == 1 && lastScope() == g_scoreCharacter,
                      "the defined modifier's int apply calls the managed-shaped body");
                keepGoing = 1;
                Check(std::fabs(CallFloat(modifier, 1.25f, keepGoing, g_context) - 2.5f) <
                          1e-6,
                      "the defined modifier's float apply multiplies without truncation");
                scoreRollback(mark);
                Check(VtableOf(modifier) == static_cast<void*>(g_multVtable),
                      "rollback restores the created modifier's original class vtable");
            }
        }

        // A define of an existing .txt name is refused; an override of a defined name is a
        // duplicate claim.
        ResetScoreMap();
        FakeModifier existing;
        InitModifier(existing, g_multVtable, 1000);
        FakeModifier* modifiers[1] = {&existing};
        FakeScoreObject object;
        InitScoreObject(object, modifiers, 1);
        MapAdd("shipped_score", object.bytes);
        g_pluginLog.clear();
        Check(registerScoreValue("moda", "shipped_score", 5, 0) == 0,
              "defining a name the engine map already holds is refused");
        Check(PluginLogged("already defined in common/scripted_score_values") &&
                  PluginLogged("use the ScoreValue builder to change it"),
              "the define collision tells the mod to use the ScoreValue builder instead");

        ResetScoreMap();
        const unsigned long long secondMark = scoreMark();
        Check(registerScoreValue("moda", "defined_twice", 5, 0) == 1,
              "the first define of a new name registers");
        g_pluginLog.clear();
        Check(registerScoreValue("modb", "defined_twice", 5, 0) == 0,
              "a second define of the same name is refused");
        Check(PluginLogged("already defined by mod 'moda'"),
              "the duplicate define names the first mod");
        g_pluginLog.clear();
        Check(registerScoreValue("modb", "defined_twice", 0, 0) == 0,
              "an override of a name already registered is refused first-wins");
        Check(PluginLogged("already registered by mod 'moda'") &&
                  PluginLogged("the first registration wins"),
              "the override of a defined name follows the first-wins rule");
        scoreRollback(secondMark);
    }

    // 6. A long name exercises the heap-allocated temporary string path.
    {
        ResetScoreMap();
        FakeModifier anchor;
        InitModifier(anchor, g_multVtable, 1000);
        FakeModifier* modifiers[1] = {&anchor};
        FakeScoreObject object;
        InitScoreObject(object, modifiers, 1);
        const char* longName = "ck2net_very_long_score_value_name";
        MapAdd(longName, object.bytes);
        const unsigned long long mark = scoreMark();
        setAnswer(1.75);
        resetBody();
        g_scoreAllocs = 0;
        g_scoreFrees = 0;
        Check(hasScoreValue(longName) == 1, "the long name resolves in the map probe");
        Check(g_scoreAllocs == 1 && g_scoreFrees == 1,
              "a long-name HasScoreValue lookup frees its temporary heap string");
        g_scoreAllocs = 0;
        g_scoreFrees = 0;
        Check(registerScoreValue("moda", longName, 0, 0) == 1,
              "a score value name longer than 15 bytes resolves through a heap string");
        Check(g_scoreAllocs == 1 && g_scoreFrees == 1,
              "a long-name registration lookup frees its temporary heap string");
        char keepGoing = 1;
        Check(CallInt(anchor.bytes, 1000, keepGoing, g_context) == 1750,
              "the long-name registration applies its body");
        scoreRollback(mark);
    }

    // 7. Registration refusals: outside Configure and an illegal name.
    {
        g_pluginLog.clear();
        Check(registerScoreValue("", "outside_score", 0, 0) == 0 &&
                  PluginLogged("registered outside a mod's Configure - refused"),
              "a score value registered outside Configure is refused");
        g_pluginLog.clear();
        Check(registerScoreValue("moda", "BadName", 0, 0) == 0 &&
                  PluginLogged("not a usable script key"),
              "an illegal score value name is refused");
    }

    scoreRollback(initialMark);
    StubClearOverrideClasses();
    g_pluginLog = savedLog;
}

void InstallManagedHostScoreValueStandIns() {
    InitVtables();
    ResetScoreMap();
    StubAddOverrideClass(kIdScoreValueMultVtable, g_multVtable);
    StubAddOverrideClass(kIdScoreValueAddVtable, g_addVtable);
    StubAddOverrideClass(kIdScoreValueVtable, g_scoreObjectVtable);
    StubAddOverrideClass(kIdScoreValueSingleton, reinterpret_cast<void*>(&FakeScoreSingleton));
    StubAddOverrideClass(kIdScoreValueFind, reinterpret_cast<void*>(&FakeScoreFind));
    StubAddOverrideClass(kIdScoreValueInsert, reinterpret_cast<void*>(&FakeScoreInsert));
    StubAddOverrideClass(26477, reinterpret_cast<void*>(&CountingScoreAlloc));
    StubAddOverrideClass(26486, reinterpret_cast<void*>(&CountingScoreFree));
}

}  // namespace ck2net_test
