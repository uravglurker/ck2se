// the effect detour, the values, a late word, random and the teardown.
#include "ck2net_plugin_test_managed_host.h"

namespace ck2net_test {

void ManagedHost::EffectPath() {
    std::printf("\n[effect detour: matched key appended and walked, everything else falls through]\n");

    FillLiveCharacter();
    void* character = g_character;

    {
        FakeEffectContext effectContext{};
        SetEffectToken(effectContext, ck2net::kUnknownWordKind, "boredom_good_bore", 0, "");
        std::memcpy(effectContext.bytes + 0x48, &character, sizeof(character));
        ResetEffectBlock();
        g_effectTrampolineCalls = 0;
        g_effectValueCalls = 0;
        g_effectArmStamp = 0;
        g_pluginLog.clear();
        effectDetour(g_effectBlock, effectContext.bytes, ck2net::kUnknownWordKind);
        Check(EffectBlockChildren() == 1, "the effect detour appends our clause to the block");
        Check(g_effectTrampolineCalls == 0,
              "the engine's effect factory is not entered for a matched key");
        Check(PluginLogged("effect factory: key \"boredom_good_bore\" matched"),
              "the effect match is logged");
        Check(g_effectValueCalls == 1,
              "the scalar tail (slot 7) ran before the clause was put in the parent");
        Check(g_effectArmSawParentPush == 0,
              "the parent vector had not been written when the tail ran");

        const int walked = WalkEffectBlock(effectContext.bytes);
        Check(walked == 1, "the engine's slot-12 walker executes the appended child");
        Check(g_variableSetCalls == 1 && FindStandInVariable("boredom") != nullptr &&
                  FindStandInVariable("boredom")->value == 1000,
              "the C# effect body ran and AddVariable wrote 1 script point as 1000 thousandths");
        if (EffectBlockChildren() == 1) {
            const std::uint32_t stamp = *reinterpret_cast<std::uint32_t*>(
                static_cast<unsigned char*>(g_effectBlockChildren[0]) + 0x28);
            Check(stamp == static_cast<std::uint32_t>(ck2net::kUnknownWordKind),
                  "the clause stamps the key token id after the arm, not before it");
        }
        DestroyEffectChildren();
    }

    {
        FakeEffectContext interned{};
        SetEffectToken(interned, 0x3039, "boredom_good_bore", 2, "yes");
        ResetEffectBlock();
        g_effectTrampolineCalls = 0;
        effectDetour(g_effectBlock, interned.bytes, 0x3039);
        Check(EffectBlockChildren() == 1 && g_effectTrampolineCalls == 0,
              "an interned key id still matches on the text alone");
        DestroyEffectChildren();
    }

    {
        FakeEffectContext unmatched{};
        SetEffectToken(unmatched, ck2net::kUnknownWordKind, "boredom_not_a_key", 0, "");
        ResetEffectBlock();
        g_effectTrampolineCalls = 0;
        effectDetour(g_effectBlock, unmatched.bytes, ck2net::kUnknownWordKind);
        Check(g_effectTrampolineCalls == 1,
              "an unregistered effect word falls through to the engine's factory");
        Check(EffectBlockChildren() == 1 && g_effectBlockChildren[0] == &g_engineClauseMarker,
              "the engine's own clause reached the block instead of ours");
    }

    {
        FakeEffectContext known{};
        SetEffectToken(known, 0x2DD9, "excommunicate", 0, "");
        ResetEffectBlock();
        g_effectTrampolineCalls = 0;
        effectDetour(g_effectBlock, known.bytes, 0x2DD9);
        Check(g_effectTrampolineCalls == 1,
              "the engine's own effect id falls through untouched");
        Check(EffectBlockChildren() == 1 && g_effectBlockChildren[0] == &g_engineClauseMarker,
              "a known engine id builds the engine's clause, nothing of ours");
    }

    {
        const int callsBefore = effectBodyCalls();
        Check(registerEffect("boredom", "counted_bore", 0, 0) == 1,
              "a no-value native effect registers");
        FakeEffectContext counted{};
        SetEffectToken(counted, ck2net::kUnknownWordKind, "boredom_counted_bore", 0, "");
        ResetEffectBlock();
        effectDetour(g_effectBlock, counted.bytes, ck2net::kUnknownWordKind);
        Check(EffectBlockChildren() == 1 && WalkEffectBlock(counted.bytes) == 1,
              "the registered effect is appended and walked");
        Check(effectBodyCalls() == callsBefore + 1,
              "the walker's slot 12 ran the registered native body once");
        DestroyEffectChildren();
    }

    {
        Check(registerEffect("boredom", "faulted_bore", 0, 1) == 1,
              "a faulting native effect registers");
        FakeEffectContext faulted{};
        SetEffectToken(faulted, ck2net::kUnknownWordKind, "boredom_faulted_bore", 0, "");
        ResetEffectBlock();
        effectDetour(g_effectBlock, faulted.bytes, ck2net::kUnknownWordKind);
        Check(EffectBlockChildren() == 1, "the faulting effect is appended");
        g_pluginLog.clear();
        const int walked = WalkEffectBlock(faulted.bytes);
        Check(walked == 1, "the walker reached the faulting child");
        Check(PluginLogged("effect body failed: mod=boredom key=boredom_faulted_bore"),
              "the fault is logged with the mod id and the key");
        const int again = WalkEffectBlock(faulted.bytes);
        Check(again == 1, "the clause and the process survived the fault");
        DestroyEffectChildren();
    }

    {
        Check(registerEffect("boredom", "block_bore", 0, 0) == 1,
              "a native block effect registers");
        FakeEffectContext block{};
        SetEffectToken(block, ck2net::kUnknownWordKind, "boredom_block_bore", 3, "");
        ResetEffectBlock();
        g_effectCursor = 1;  // the cursor sits on the '{' (the RHS)
        g_effectCursorCalls = 0;
        g_effectValueCalls = 0;
        g_effectParsedChildren = 0;
        g_effectParsedChildRuns = 0;
        g_effectBaseWalkCalls = 0;
        g_effectArmStamp = 0;
        effectDetour(g_effectBlock, block.bytes, 0x3039);
        Check(EffectBlockChildren() == 1, "the block-form effect is appended");
        Check(g_effectCursorCalls == 1, "the detour ran the clause's slot 3 for a block RHS");
        Check(g_effectCursor == 4,
              "the modelled cursor advanced past the block body (no token left pending)");
        Check(g_effectValueCalls == 0, "the block RHS was not mistaken for a scalar value");
        void* blockClause = g_effectBlockChildren[0];
        Check(g_effectParsedChildren == 1 && ClauseChildren(blockClause) == 1,
              "the clause's children reflect what the block parsed");
        Check(g_effectCursor != 2, "the block body was not left for the parent to step into");
        Check(g_effectArmSawParentPush == 0,
              "the block cursor ran before the clause was pushed into the parent");
        const std::uint32_t stamp = *reinterpret_cast<std::uint32_t*>(
            static_cast<unsigned char*>(blockClause) + 0x28);
        Check(stamp == 0x3039, "the key token id is stamped after the block arm");

        const int bodyBefore = effectBodyCalls();
        auto execute = reinterpret_cast<void(__cdecl*)(void*, void*)>(
            (*static_cast<void***>(blockClause))[12]);
        execute(blockClause, block.bytes);
        Check(effectBodyCalls() == bodyBefore + 1, "the block effect's managed body ran");
        Check(g_effectBaseWalkCalls == 1,
              "SlotExecute called the engine's base walker for the parsed children");
        Check(g_effectParsedChildRuns == 1, "the parsed child effect ran");
        DestroyEffectChildren();
    }

    {
        FakeEffectContext scalar{};
        SetEffectToken(scalar, ck2net::kUnknownWordKind, "boredom_good_bore", 2, "yes");
        ResetEffectBlock();
        g_effectCursor = 1;  // the cursor sits on the value 'yes'
        g_effectCursorCalls = 0;
        g_effectValueCalls = 0;
        g_effectParsedChildren = 0;
        g_effectArmStamp = 0x363F;
        effectDetour(g_effectBlock, scalar.bytes, 0x3039);
        Check(EffectBlockChildren() == 1, "the scalar effect is appended");
        Check(g_effectValueCalls == 1, "the value token reached the clause's slot 7");
        Check(g_effectCursorCalls == 0,
              "a scalar RHS does not run the block cursor (it would eat the next statement)");
        Check(g_effectCursor == 2,
              "the value was consumed and the next statement was left at index 2");
        Check(ClauseChildren(g_effectBlockChildren[0]) == 0,
              "a scalar effect parses no block children");
        const std::uint32_t stamp = *reinterpret_cast<std::uint32_t*>(
            static_cast<unsigned char*>(g_effectBlockChildren[0]) + 0x28);
        Check(stamp == 0x363F,
              "the conditional stamp leaves an existing 0x363f (validation_effect) alone");
        g_effectArmStamp = 0;
        DestroyEffectChildren();
    }

    {
        Check(registerTrigger("boredom", "shared_name", 0) == 1,
              "a trigger under a fresh name registers");
        g_pluginLog.clear();
        Check(registerEffect("boredom", "shared_name", 0, 0) == 0,
              "an effect cannot take a trigger's name");
        Check(PluginLogged("effect 'boredom_shared_name' is already registered as a trigger"),
              "the collision is an error that names the kind already holding the name");
        Check(registerTrigger("boredom", "shared_name", 0) == 0,
              "the trigger table refuses the duplicate too");
    }

    const int beforeValues = keyCount();
    Check(registerTrigger("boredom", "bored_at_least", kValueInt) == 1,
          "a trigger with an int value registers");
    Check(registerTrigger("boredom", "is_calm", kValueBool) == 1,
          "a trigger with a bool value registers");
    Check(registerTrigger("boredom", "named_trait", kValueString) == 1,
          "a trigger with a string value registers");
    Check(registerTrigger("boredom", "neglected_by", kValueScope) == 1,
          "a trigger with a scope value registers");
    Check(keyCount() == beforeValues + 4, "the four valued triggers added four keys");

    {
        const int beforeText = keyCount();
        g_pluginLog.clear();
        Check(registerTrigger("boredom", "Not_A_Key", kValueNone) == 0,
              "a name with an upper-case letter is refused");
        Check(PluginLogged("is not a usable script key"),
              "the illegal-text refusal names the script key");
        Check(keyCount() == beforeText, "the refused illegal text added no key");
    }

    std::printf("\n[values: the script's right-hand side reaches the body]\n");

    auto evaluateStatement = [&](const char* key, std::int32_t operatorKind,
                                 std::int32_t valueKind, const char* value) -> int {
        FakeStatement statement{};
        SetStatement(statement, key, operatorKind, valueKind, value);
        void* clause = detour(statement.bytes, 1, nullptr, nullptr);
        if (clause == nullptr) return -1;
        auto evaluate = reinterpret_cast<unsigned char (*)(void*, void*)>(
            (*static_cast<void***>(clause))[6]);
        const unsigned char answer = evaluate(clause, statement.bytes);
        auto destroy =
            reinterpret_cast<void* (*)(void*, int)>((*static_cast<void***>(clause))[0]);
        destroy(clause, 1);
        return answer;
    };

    auto evaluateScopeStatement = [&](const char* key, std::int32_t valueId,
                                      const char* value, int repeat = 1) -> int {
        FakeStatement statement{};
        SetStatement(statement, key, kEqualsKind, valueId, value);
        if (setScopeContext != nullptr) setScopeContext(g_scopeLive);
        void* clause = detour(statement.bytes, 1, nullptr, nullptr);
        if (clause == nullptr) return -1;
        alignas(16) unsigned char evaluation[0x100] = {};
        *reinterpret_cast<void**>(evaluation + 0x48) = &g_scopeScopeCharacter;
        auto evaluate = reinterpret_cast<unsigned char (*)(void*, void*)>(
            (*static_cast<void***>(clause))[6]);
        unsigned char answer = 0;
        for (int pass = 0; pass < repeat; ++pass)
            answer = evaluate(clause, evaluation);
        auto destroy =
            reinterpret_cast<void* (*)(void*, int)>((*static_cast<void***>(clause))[0]);
        destroy(clause, 1);
        return answer;
    };

    const auto countLogged = [](const char* needle) {
        int count = 0;
        for (const std::string& line : g_pluginLog)
            if (line.find(needle) != std::string::npos) ++count;
        return count;
    };

    {
        int calls = triggerCalls();
        Check(evaluateStatement("boredom_bored_at_least", kEqualsKind, kNumberKind, "10") == 1,
              "int: the trigger answers what its body answers");
        Check(triggerCalls() == calls + 1, "int: the body ran once");
        Check(triggerValue() == 10, "int: the body received the 10 the script wrote");
        Check(evaluateStatement("boredom_bored_at_least", kEqualsKind, kNumberKind, "-7") == 1 &&
                  triggerValue() == -7,
              "int: a negative number keeps its sign");
    }

    {
        Check(evaluateStatement("boredom_is_calm", kEqualsKind, kYesKind, "yes") == 1,
              "bool: '= yes' runs the body");
        Check(triggerValue() == 1, "bool: yes arrives as true");
        Check(evaluateStatement("boredom_is_calm", kEqualsKind, kNoKind, "no") == 1,
              "bool: '= no' runs the body too (this is not the engine's inversion)");
        Check(triggerValue() == 0, "bool: no arrives as false");
    }

    {
        Check(evaluateStatement("boredom_named_trait", kEqualsKind, ck2net::kUnknownWordKind,
                                "brave") == 1,
              "string: a bare word runs the body");
        Check(std::strcmp(triggerText(), "brave") == 0,
              "string: the body received the word the script wrote");
    }

    {
        int calls = triggerCalls();
        g_pluginLog.clear();
        Check(evaluateScopeStatement("boredom_neglected_by", 10994, "liege") == 1,
              "scope: '= liege' runs the body and answers true");
        Check(triggerCalls() == calls + 1, "scope: the body ran once");
        Check(triggerPointer() == &g_scopeTargetCharacter,
              "scope: the body received the stand-in engine's +0x48 character");
        Check(PluginLogged("boredom_neglected_by") == false,
              "scope: a resolved value writes no line");

        calls = triggerCalls();
        g_pluginLog.clear();
        Check(evaluateScopeStatement("boredom_neglected_by", ck2net::kUnknownWordKind,
                                     "not_a_scope_word", 2) == 0,
              "scope: a word with no navigation arm answers false twice");
        Check(triggerCalls() == calls, "scope: its body did not run");
        Check(countLogged("ScopeLink value 'not_a_scope_word'") == 1 &&
                  countLogged("not a navigation key") == 1,
              "scope: one line names the word and says it is not a navigation key");

        calls = triggerCalls();
        g_pluginLog.clear();
        Check(evaluateScopeStatement("boredom_neglected_by", 10736, "father_even_if_dead", 2) == 0,
              "scope: a navigation key whose link is empty answers false twice");
        Check(triggerCalls() == calls, "scope: its body did not run");
        Check(countLogged("father_even_if_dead") == 1 && countLogged("did not resolve") == 1,
              "scope: one line says the link did not resolve");

        calls = triggerCalls();
        g_pluginLog.clear();
        Check(evaluateScopeStatement("boredom_neglected_by", 11179, "primary_title", 2) == 0,
              "scope: a title where a character is declared answers false twice");
        Check(triggerCalls() == calls, "scope: its body did not run");
        Check(countLogged("primary_title") == 1 &&
                  countLogged("not the character the value parameter declares") == 1,
              "scope: one line names the wrong kind and the declared character");

        calls = triggerCalls();
        g_pluginLog.clear();
        Check(evaluateScopeStatement("boredom_neglected_by", 10425, "this", 2) == 0,
              "scope: the context token 'this' answers false");
        Check(triggerCalls() == calls, "scope: its body did not run");
        Check(countLogged("this (a context token)") == 1 &&
                  countLogged("rebuilt from the id alone") == 1,
              "scope: one line names the context token and the reason");

        g_pluginLog.clear();
        Check(evaluateScopeStatement("boredom_neglected_by", ck2net::kUnknownWordKind,
                                     "c_12345", 2) == 0,
              "scope: a c_<id> county title answers false");
        Check(countLogged("c_<id> (a county title)") == 1 &&
                  countLogged("rebuilt from the id alone") == 1,
              "scope: one line names c_<id> and the reason");

        if (setScopeContext != nullptr) setScopeContext(nullptr);
    }

    {
        int calls = triggerCalls();
        g_pluginLog.clear();
        Check(evaluateStatement("boredom_bored_at_least", kEqualsKind, kYesKind, "yes") == 0,
              "an int trigger written 'yes' answers false instead of reading a number");
        Check(triggerCalls() == calls, "and its body did not run");
        Check(PluginLogged("ck2net: trigger mod=boredom key=boredom_bored_at_least declares "
                           "value kind 1 and the script wrote yes"),
              "the refusal names the mod, the key, the declared kind and the token");

        FakeStatement repeated{};
        SetStatement(repeated, "boredom_bored_at_least", kEqualsKind, kYesKind, "yes");
        void* repeatedClause = detour(repeated.bytes, 1, nullptr, nullptr);
        Check(repeatedClause != nullptr, "the mismatched trigger's clause is built");
        if (repeatedClause != nullptr) {
            auto evaluate = reinterpret_cast<unsigned char (*)(void*, void*)>(
                (*static_cast<void***>(repeatedClause))[6]);
            g_pluginLog.clear();
            Check(evaluate(repeatedClause, repeated.bytes) == 0 &&
                      evaluate(repeatedClause, repeated.bytes) == 0,
                  "both evaluations answer false");
            int lines = 0;
            for (const std::string& line : g_pluginLog)
                if (line.find("boredom_bored_at_least") != std::string::npos) ++lines;
            Check(lines == 1, "the refusal is one line, however often the trigger is checked");
            auto destroy = reinterpret_cast<void* (*)(void*, int)>(
                (*static_cast<void***>(repeatedClause))[0]);
            destroy(repeatedClause, 1);
        }

        calls = triggerCalls();
        g_pluginLog.clear();
        Check(evaluateStatement("boredom_is_calm", kEqualsKind, kNumberKind, "1") == 0 &&
                  triggerCalls() == calls,
              "a bool trigger written '1' answers false without running the body");
        Check(PluginLogged("declares value kind 2 and the script wrote a number"),
              "the bool refusal names the number it would not read");

        calls = triggerCalls();
        g_pluginLog.clear();
        Check(evaluateStatement("boredom_named_trait", kEqualsKind, kBlockKind, "") == 0 &&
                  triggerCalls() == calls,
              "a string trigger written a block answers false: a block is its children, not a value");
        Check(PluginLogged("declares value kind 3 and the script wrote a block"),
              "the string refusal names the block");

        calls = triggerCalls();
        g_pluginLog.clear();
        Check(evaluateStatement("boredom_bored_at_least", kNumberKind, kNumberKind, "0") == 0 &&
                  triggerCalls() == calls,
              "a valued key written without '=' answers false, not the stepper's 0");
        Check(PluginLogged("wrote no '= <value>'"),
              "the refusal says the statement had no '=' and so no value");
    }

    {
        Check(registerEffect("boredom", "drift", kValueInt, 0) == 1,
              "an effect with an int value registers");
        FakeEffectContext valued{};
        SetEffectToken(valued, ck2net::kUnknownWordKind, "boredom_drift", kNumberKind, "4");
        SetRecord(valued.bytes + kOperatorOffset, kEqualsKind, "=");
        ResetEffectBlock();
        g_effectTrampolineCalls = 0;
        effectDetour(g_effectBlock, valued.bytes, ck2net::kUnknownWordKind);
        Check(EffectBlockChildren() == 1 && g_effectTrampolineCalls == 0,
              "the valued effect is built by the detour and appended");
        const int before = effectBodyCalls();
        Check(WalkEffectBlock(valued.bytes) == 1, "the walker reaches the valued effect");
        Check(effectBodyCalls() == before + 1, "the effect body ran");
        Check(effectValue() == 4, "the effect body received the 4 the script wrote");
        DestroyEffectChildren();

        Check(registerEffect("boredom", "flag_drift", kValueBool, 0) == 1,
              "an effect with a bool value registers");
        FakeEffectContext flag{};
        SetEffectToken(flag, ck2net::kUnknownWordKind, "boredom_flag_drift", kYesKind, "yes");
        SetRecord(flag.bytes + kOperatorOffset, kEqualsKind, "=");
        ResetEffectBlock();
        effectDetour(g_effectBlock, flag.bytes, ck2net::kUnknownWordKind);
        Check(WalkEffectBlock(flag.bytes) == 1 && effectValue() == 1,
              "the effect body received yes as true");
        DestroyEffectChildren();

        Check(registerEffect("boredom", "scope_drift", kValueScope, 0) == 1,
              "an effect with a scope value registers");
        FakeEffectContext scoped{};
        SetEffectToken(scoped, ck2net::kUnknownWordKind, "boredom_scope_drift", 10994, "liege");
        SetRecord(scoped.bytes + kOperatorOffset, kEqualsKind, "=");
        ResetEffectBlock();
        if (setScopeContext != nullptr) setScopeContext(g_scopeLive);
        effectDetour(g_effectBlock, scoped.bytes, ck2net::kUnknownWordKind);
        *reinterpret_cast<void**>(scoped.bytes + 0x48) = &g_scopeScopeCharacter;
        const int scopeCalls = effectBodyCalls();
        Check(WalkEffectBlock(scoped.bytes) == 1, "the scope effect is walked");
        Check(effectBodyCalls() == scopeCalls + 1, "the scope effect's body ran");
        Check(effectPointer() == &g_scopeTargetCharacter,
              "the scope effect's body received the stand-in engine's +0x48 character");
        DestroyEffectChildren();

        FakeEffectContext badScope{};
        SetEffectToken(badScope, ck2net::kUnknownWordKind, "boredom_scope_drift",
                       ck2net::kUnknownWordKind, "not_a_scope_word");
        SetRecord(badScope.bytes + kOperatorOffset, kEqualsKind, "=");
        ResetEffectBlock();
        effectDetour(g_effectBlock, badScope.bytes, ck2net::kUnknownWordKind);
        *reinterpret_cast<void**>(badScope.bytes + 0x48) = &g_scopeScopeCharacter;
        g_pluginLog.clear();
        const int badScopeCalls = effectBodyCalls();
        Check(WalkEffectBlock(badScope.bytes) == 1, "the unresolved scope effect is walked");
        Check(WalkEffectBlock(badScope.bytes) == 1, "and walked a second time");
        Check(effectBodyCalls() == badScopeCalls,
              "its body was skipped on both walks");
        Check(countLogged("not_a_scope_word") == 1,
              "the refusal is one line over two walks");
        DestroyEffectChildren();
        if (setScopeContext != nullptr) setScopeContext(nullptr);

        FakeEffectContext mismatch{};
        SetEffectToken(mismatch, ck2net::kUnknownWordKind, "boredom_drift", kYesKind, "yes");
        SetRecord(mismatch.bytes + kOperatorOffset, kEqualsKind, "=");
        ResetEffectBlock();
        effectDetour(g_effectBlock, mismatch.bytes, ck2net::kUnknownWordKind);
        g_pluginLog.clear();
        const int callsBefore = effectBodyCalls();
        const int childrenBefore = EffectBlockChildren();
        Check(childrenBefore == 1, "the mismatched effect is still appended by the detour");
        WalkEffectBlock(mismatch.bytes);
        Check(effectBodyCalls() == callsBefore, "a mismatched effect value runs no body");
        Check(PluginLogged("ck2net: effect mod=boredom key=boredom_drift declares value kind 1 "
                           "and the script wrote yes"),
              "the effect refusal names the mod, the key and the token");
        Check(PluginLogged("skipped"), "and says the effect was skipped");
        DestroyEffectChildren();
    }

    {
        FakeStatement source{};
        SetStatement(source, "boredom_named_trait", kEqualsKind, ck2net::kUnknownWordKind,
                     "brave");
        void* copiedClause = detour(source.bytes, 1, nullptr, nullptr);
        Check(copiedClause != nullptr, "the string clause is built");
        if (copiedClause != nullptr) {
            std::memset(source.bytes, 0xA5, sizeof(source.bytes));
            auto evaluate = reinterpret_cast<unsigned char (*)(void*, void*)>(
                (*static_cast<void***>(copiedClause))[6]);
            g_pluginLog.clear();
            Check(evaluate(copiedClause, source.bytes) == 1,
                  "the string trigger runs after its token is gone");
            Check(std::strcmp(triggerText(), "brave") == 0,
                  "the text came out of the clause, not the parser's record");
            auto destroy = reinterpret_cast<void* (*)(void*, int)>(
                (*static_cast<void***>(copiedClause))[0]);
            destroy(copiedClause, 1);
        }

        Check(evaluateStatement("boredom_named_trait", kEqualsKind, ck2net::kUnknownWordKind,
                                "the brave man") == 1,
              "string: a quoted string runs the body");
        Check(std::strcmp(triggerText(), "the brave man") == 0,
              "string: the spaces inside the quotes survive");
    }

    Check(registerTrigger("boredom", "is_bored", kValueNone) == 1,
          "a no-value trigger still registers");
    {
        int calls = triggerCalls();
        Check(evaluateStatement("boredom_is_bored", kEqualsKind, kYesKind, "yes") == 1,
              "no value, '= yes': the body's true is returned");
        Check(triggerCalls() == calls + 1, "and the body ran");
        Check(evaluateStatement("boredom_is_bored", kEqualsKind, kNoKind, "no") == 0,
              "no value, '= no': the body's true is inverted to false");
        Check(triggerCalls() == calls + 2, "the body still ran for '= no'");
        Check(evaluateStatement("boredom_is_bored", kEqualsKind, kBlockKind, "") == 1,
              "a block right-hand side is children, not an inversion");

        calls = triggerCalls();
        Check(evaluateStatement("boredom_is_bored", kNumberKind, kNoKind, "no") == 1,
              "no RHS at all: no inversion, even with a 'no' in the value slot");
        Check(triggerCalls() == calls + 1, "and the body ran and answered");
        Check(evaluateStatement("boredom_is_bored", kNumberKind, kNumberKind, "0") == 1,
              "no RHS at all: the stepper's synthesized 0 does not invert either");

        Check(evaluateStatement("boredom_is_calm", kEqualsKind, kNoKind, "no") == 1,
              "a bool trigger written '= no' answers what its body answers, not the negation");
        Check(triggerValue() == 0, "and its body received false");
    }

    std::printf("\n[unknown word: a key registered after the clause exists runs at evaluation]\n");
    Check(textClauseWired != nullptr && makeTextClause != nullptr && freeTextClause != nullptr &&
              evaluateTextClause != nullptr && textCounter != nullptr &&
              resetTextCounters != nullptr,
          "the by-name seams are exported");
    if (textClauseWired != nullptr && makeTextClause != nullptr && freeTextClause != nullptr &&
        evaluateTextClause != nullptr && textCounter != nullptr && resetTextCounters != nullptr) {
        Check(textClauseWired() == 1, "the by-name path is wired in this load");

        FakeStatement late{};
        SetStatement(late, "late_late_key", kEqualsKind, kNumberKind, "7");
        *reinterpret_cast<void**>(late.bytes + 0x48) = g_character;

        void* lateClause = makeTextClause("late_late_key = 7", 1);
        Check(lateClause != nullptr, "the unknown-word trigger clause is built before any key");
        resetTextCounters();
        int calls = triggerCalls();
        g_pluginLog.clear();
        Check(evaluateTextClause(lateClause, late.bytes, 1) == 0,
              "before registration the engine's own slot answers false");
        Check(triggerCalls() == calls, "and no body ran");
        Check(textCounter(0, 2) == 1, "the evaluation fell through to the engine");
        Check(g_pluginLog.empty(), "an unregistered word writes no line at evaluation");

        Check(registerTrigger("late", "late_key", kValueInt) == 1,
              "the trigger registers after its clause was already built");
        calls = triggerCalls();
        Check(evaluateTextClause(lateClause, late.bytes, 1) == 1,
              "the existing clause runs the newly registered body");
        Check(triggerCalls() == calls + 1, "the body ran once");
        Check(triggerValue() == 7, "with the int the captured statement wrote");
        Check(textCounter(0, 1) == 1, "the evaluation matched the word by name");
        freeTextClause(lateClause);

        void* lateEffect = makeTextClause("late_late_effect = hello world", 2);
        Check(lateEffect != nullptr, "the unknown-word effect clause is built before any key");
        FakeEffectContext effectLate{};
        effectLate.bytes[0x48] = 0;
        calls = effectBodyCalls();
        Check(evaluateTextClause(lateEffect, effectLate.bytes, 2) == 0,
              "before registration the effect's own slot runs (nothing)");
        Check(effectBodyCalls() == calls, "and no effect body ran");
        Check(registerEffect("late", "late_effect", kValueString, 0) == 1,
              "the effect registers after its clause was already built");
        Check(evaluateTextClause(lateEffect, effectLate.bytes, 2) == 0,
              "the effect slot returns void as the engine's does");
        Check(effectBodyCalls() == calls + 1, "the newly registered effect body ran");
        Check(std::strcmp(effectText(), "hello world") == 0,
              "the string value survived the captured text, spaces included");
        freeTextClause(lateEffect);

        void* crossed = makeTextClause("late_late_key = 7", 2);
        calls = effectBodyCalls();
        Check(evaluateTextClause(crossed, effectLate.bytes, 2) == 0 &&
                  effectBodyCalls() == calls,
              "a trigger's word in an effect clause does not run the trigger body");
        freeTextClause(crossed);

        Check(registerTrigger("late", "late_bored", kValueNone) == 1,
              "a no-value trigger registers after the clause");
        void* lateNo = makeTextClause("late_late_bored = no", 1);
        calls = triggerCalls();
        Check(evaluateTextClause(lateNo, late.bytes, 1) == 0,
              "the body's true is inverted by '= no'");
        Check(triggerCalls() == calls + 1, "the no-value body ran");
        freeTextClause(lateNo);

        Check(registerTrigger("late", "late_scope", kValueScope) == 1,
              "a scope trigger registers after the clause");
        if (setScopeContext != nullptr) setScopeContext(g_scopeLive);
        void* lateScope = makeTextClause("late_late_scope = root", 1);
        calls = triggerCalls();
        g_pluginLog.clear();
        Check(evaluateTextClause(lateScope, late.bytes, 1) == 1,
              "the scope word in the captured text resolves and the body runs");
        Check(triggerPointer() == &g_scopeTargetCharacter,
              "the body received the character the same scope-link core produced");
        Check(countLogged("late_late_scope") == 0, "a resolved scope value writes no line");
        freeTextClause(lateScope);

        void* badScope = makeTextClause("late_late_scope = not_a_scope_word", 1);
        g_pluginLog.clear();
        calls = triggerCalls();
        Check(evaluateTextClause(badScope, late.bytes, 1) == 0,
              "a scope word with no navigation arm answers false");
        Check(triggerCalls() == calls, "and its body did not run");
        Check(countLogged("not_a_scope_word") == 1 &&
                  countLogged("declares value kind 4") == 0,
              "one line from the resolver, not a second value-kind line");
        freeTextClause(badScope);
        if (setScopeContext != nullptr) setScopeContext(nullptr);

        Check(makeEngineTextClause != nullptr && adoptUnknownClause != nullptr &&
                  textClauseAdopted != nullptr,
              "the adoption seams are exported");
        if (makeEngineTextClause != nullptr && adoptUnknownClause != nullptr &&
            textClauseAdopted != nullptr) {
            void* raw = makeEngineTextClause("late_late_key = 3", 1);
            Check(raw != nullptr && textClauseAdopted(raw, 1) == 0,
                  "the parser's clause starts on the engine's own vtable");
            adoptUnknownClause(1, raw);
            Check(textClauseAdopted(raw, 1) == 1,
                  "adoption swaps that one object to the patched vtable copy");
            calls = triggerCalls();
            Check(evaluateTextClause(raw, late.bytes, 1) == 1 && triggerValue() == 3 &&
                      triggerCalls() == calls + 1,
                  "the adopted object then resolves the registered word");
            freeTextClause(raw);

            void* owner = makeEngineTextClause("late_late_effect = from block", 2);
            void* children[2] = {reinterpret_cast<void*>(0x1), owner};
            unsigned char block[0x60] = {};
            *reinterpret_cast<void***>(block + 0x10) = children;
            *reinterpret_cast<void***>(block + 0x18) = children + 2;
            adoptUnknownClause(2, block);
            Check(textClauseAdopted(owner, 2) == 1,
                  "adoption takes the effect owner from the block's last child");
            calls = effectBodyCalls();
            Check(evaluateTextClause(owner, effectLate.bytes, 2) == 0 &&
                      effectBodyCalls() == calls + 1 &&
                      std::strcmp(effectText(), "from block") == 0,
                  "the adopted effect owner runs the registered body at Execute");
            freeTextClause(owner);
        }

        void* typo = makeTextClause("not_a_key_anywhere = 1", 1);
        calls = triggerCalls();
        g_pluginLog.clear();
        Check(evaluateTextClause(typo, late.bytes, 1) == 0,
              "an unregistered word answers through the engine's slot");
        Check(triggerCalls() == calls && g_pluginLog.empty(),
              "no body ran and the by-name path wrote nothing");
        freeTextClause(typo);

        Check(registerTrigger("late", "late_needs_int", kValueInt) == 1,
              "an int trigger registers after the clause");
        void* wrong = makeTextClause("late_late_needs_int = root", 1);
        calls = triggerCalls();
        g_pluginLog.clear();
        Check(evaluateTextClause(wrong, late.bytes, 1) == 0,
              "an int trigger written a word answers false");
        Check(evaluateTextClause(wrong, late.bytes, 1) == 0,
              "and answers false again");
        Check(triggerCalls() == calls, "its body never ran");
        Check(countLogged("late_late_needs_int") == 1,
              "the mismatch is one line over two evaluations");
        freeTextClause(wrong);

        void* wrongSecond = makeTextClause("late_late_needs_int = root", 1);
        g_pluginLog.clear();
        Check(evaluateTextClause(wrongSecond, late.bytes, 1) == 0,
              "a second clause with the same bad key answers false");
        Check(triggerCalls() == calls, "and its body did not run");
        Check(countLogged("late_late_needs_int") == 0,
              "and writes no second line for the same key and form");
        freeTextClause(wrongSecond);

        void* comparison = makeTextClause("late_late_needs_int >= 5", 1);
        g_pluginLog.clear();
        Check(evaluateTextClause(comparison, late.bytes, 1) == 0,
              "an int trigger written '>=' answers false");
        Check(triggerCalls() == calls, "and its body did not run");
        Check(countLogged("wrote the operator '>='") == 1 &&
                  countLogged("only '=' is accepted") == 1,
              "one line names the operator and the rule");
        Check(evaluateTextClause(comparison, late.bytes, 1) == 0,
              "the comparison clause answers false again");
        Check(countLogged("wrote the operator '>='") == 1,
              "and the operator refusal is one line, not one per evaluation");
        freeTextClause(comparison);

        void* comparisonNone = makeTextClause("late_late_bored >= 5", 1);
        calls = triggerCalls();
        Check(evaluateTextClause(comparisonNone, late.bytes, 1) == 1 &&
                  triggerCalls() == calls + 1,
              "a no-value trigger written '>=' runs its body, with no inversion");
        freeTextClause(comparisonNone);

        Check(registerEffect("late", "late_padded", kValueString, 0) == 1,
              "a padded string effect registers after the clause");
        void* padded = makeTextClause("late_late_padded =   padded  text   ", 2);
        calls = effectBodyCalls();
        Check(evaluateTextClause(padded, effectLate.bytes, 2) == 0 &&
                  effectBodyCalls() == calls + 1,
              "the padded string effect body runs");
        Check(std::strcmp(effectText(), "padded  text") == 0,
              "the outer spaces are trimmed and the interior ones kept");
        freeTextClause(padded);

        Check(registerEffect("late", "late_fault", kValueNone, 1) == 1,
              "a faulting effect registers after the clause");
        void* fault = makeTextClause("late_late_fault = yes", 2);
        g_pluginLog.clear();
        Check(evaluateTextClause(fault, effectLate.bytes, 2) == 0,
              "the faulting body does not take the process down");
        Check(PluginLogged("effect body failed: mod=late key=late_late_fault") &&
                  PluginLogged("contained"),
              "the fault is one line naming the mod and key");
        freeTextClause(fault);

        void* garbage = makeTextClause("late_late_key = 7", 1);
        if (garbage != nullptr) {
            *reinterpret_cast<std::size_t*>(static_cast<unsigned char*>(garbage) + 0x70) =
                static_cast<std::size_t>(-1);
            calls = triggerCalls();
            Check(evaluateTextClause(garbage, late.bytes, 1) == 0,
                  "an unreadable captured text answers through the engine's slot");
            Check(triggerCalls() == calls, "and no body ran");
            freeTextClause(garbage);
        }

        const int allocationsBefore = clauseAllocations();
        void* steady = makeTextClause("late_late_key = 1", 1);
        for (int index = 0; index < 64; ++index) {
            evaluateTextClause(steady, late.bytes, 1);
        }
        Check(clauseAllocations() == allocationsBefore,
              "64 evaluations of an unknown-word clause allocate no clause");
        freeTextClause(steady);
    }

    g_pluginLog.clear();
    Check(stubAge() == INT_MIN, "the GetAge stub answers INT_MIN, never 0");
    Check(PluginLogged("[2] table entry GetAge is not wired"), "the GetAge stub logs at level 2");
    Check(stubIsValid() == 0, "the IsValid stub answers false");
    Check(PluginLogged("[2] table entry IsValid is not wired"), "the IsValid stub logs at level 2");
    Check(stubRoot() == 0,
          "Root outside a body answers an empty handle: there is no context to read");
    Check(invoke(ck2net::kSlotHasFlag, nullptr, "a_flag", 0) == 0,
          "the shipped table's HasFlag answers false for an empty character");
    Check(!PluginLogged("table entry HasFlag is not wired"),
          "HasFlag is wired, so it never takes the stub path");
    stubAge();
    int ageLines = 0;
    for (const std::string& line : g_pluginLog) {
        if (line.find("table entry GetAge is not wired") != std::string::npos) ++ageLines;
    }
    Check(ageLines == 1, "the stub says so once, not on every call");

    std::printf("\n[random: range, replay, and a different seed]\n");

    constexpr int kRandomCalls = 1000;
    constexpr unsigned long long kSeed = 0x0123456789ABCDEFull;
    int first[kRandomCalls] = {};
    seedRandom(kSeed);
    bool inRange = true;
    for (int index = 0; index < kRandomCalls; ++index) {
        first[index] = randomValue(-5, 11);
        if (first[index] < -5 || first[index] >= 11) inRange = false;
    }
    Check(inRange, "1000 Random(-5, 11) values are all in [-5, 11)");

    seedRandom(kSeed);
    bool replay = true;
    for (int index = 0; index < kRandomCalls; ++index) {
        if (randomValue(-5, 11) != first[index]) replay = false;
    }
    Check(replay, "the same seed and call count replay the same 1000 values");
    Check(randomState() != 0, "the state advanced per call");

    seedRandom(kSeed + 1);
    bool differs = false;
    for (int index = 0; index < 8; ++index) {
        if (randomValue(-5, 11) != first[index]) differs = true;
    }
    Check(differs, "a different seed produces a different sequence");

    g_pluginLog.clear();
    Check(randomValue(7, 7) == 7, "Random(7, 7) answers min for an empty range");
    Check(PluginLogged("Random(7, 7) has an empty range"),
          "the empty range is logged once, by its arguments");

    std::printf("\n[event teardown: the event, its option and our clause freed exactly once]\n");

    g_eventDestroys = 0;
    g_eventFrees = 0;
    g_eventOptionDestroys = 0;
    g_eventTextDestroys = 0;
    g_eventPickerDestroys = 0;

    // The decision suite leaves four records: its titled event, the title-less event that proves an
    // absent title is legal, the windowless desc-less event that proves an absent desc is legal
    // when the window does not open, and the windowless no-option event that proves an absent
    // option is legal there. The title-less one has one option and a description, no title picker
    // and no clauses; the windowless ones have one option and a text entry, or no option at all,
    // and no pickers.
    const int liveBeforeEventShutdown = clauseLive();
    const int freesBeforeEventShutdown = clauseFrees();
    Check(eventShutdown() == 4, "the shutdown seam destroyed the four events");
    Check(g_eventDestroys == 4, "each event's deleting destructor ran exactly once");
    Check(g_eventFrees == 4, "each event's storage was freed exactly once");
    Check(g_eventOptionDestroys == 4,
          "the option and immediate containers were destroyed exactly once each - the no-option "
          "record had none to free, so the count did not move");
    Check(g_eventTextDestroys == 3, "each option text entry was destroyed exactly once");
    Check(g_eventPickerDestroys == 3,
          "the one title and two description pickers were destroyed exactly once each");
    Check(clauseLive() == liveBeforeEventShutdown - 6,
          "the event trigger, the option effect, the option trigger, the two ai_chance clauses and the immediate are gone");
    Check(clauseFrees() == freesBeforeEventShutdown + 6,
          "and those six clauses were freed exactly once");
    Check(eventCount() == 0, "the event record list is empty");
    Check(eventShutdown() == 0, "a second shutdown destroys nothing");
    Check(g_eventDestroys == 4 && g_eventFrees == 4,
          "the second call did not free an event again");

    std::printf("\n[event: the immediate at +0xE0, through SetEventImmediate]\n");

    const int beforeImmediateEvent = eventCount();
    g_pluginLog.clear();
    Check(registerEventWithImmediate("immediatemod", "immediate_event",
                                     "immediate_title", "immediate_desc", "immediate_ok",
                                     1) == 1,
          "an event and its immediate body are both accepted");
    Check(PluginLogged("immediate body attached at event+0xE0"),
          "the attach is logged with its slot");
    Check(eventCount() == beforeImmediateEvent + 1, "one event record was added");
    {
        const int index = eventCount() - 1;
        auto* bytes = static_cast<unsigned char*>(eventObject(index));
        auto* container = *reinterpret_cast<unsigned char**>(bytes + 0xE0);
        Check(container != nullptr, "the container is stored at event+0xE0");
        Check(container != nullptr &&
                  *reinterpret_cast<void**>(container) == g_eventOptionVtableStandIn,
              "the container is the engine's 0x1B8 CEventOption class");
        Check(container != nullptr && VectorCountAt(container + 0x100, 0x10) == 1,
              "its own effect block at +0x100 owns exactly one clause");
        Check(VectorCountAt(bytes, 0x150) == 1,
              "the option vector at +0x150 still holds only the declared option");
        Check(container != nullptr && eventOptionAt(index, 0) != container,
              "the immediate is a second object, not the option: the parser keeps them apart");

        const int callsBefore = immediateCalls();
        auto* block = container + 0x100;
        auto walk = reinterpret_cast<void(__cdecl*)(void*, void*)>(
            (*reinterpret_cast<void***>(block))[12]);
        unsigned char immediateContext[0x108] = {};
        void* scope = g_character;
        std::memcpy(immediateContext + 0x48, &scope, sizeof(scope));
        walk(block, immediateContext);
        Check(immediateCalls() == callsBefore + 1,
              "the immediate body ran through the container's effect slot");
        Check(immediateScope() == scope, "and was handed the call's character");
    }

    g_pluginLog.clear();
    const int beforeNoBody = eventCount();
    Check(registerEventWithImmediate("immediatemod", "immediate_nobody_event",
                                     "immediate_nobody_title", "immediate_nobody_desc",
                                     "immediate_nobody_ok", 0) == 0,
          "a bodyless immediate is refused");
    Check(PluginLogged("an immediate needs a body and its state"),
          "the bodyless refusal says what is missing");
    Check(eventCount() == beforeNoBody + 1,
          "the event itself is still registered: only the body was refused");

    g_pluginLog.clear();
    Check(registerEventWithImmediate("immediatemod", "immediate_twice_event",
                                     "immediate_twice_title", "immediate_twice_desc",
                                     "immediate_twice_ok", 2) == 0,
          "a second immediate on one event is refused");
    Check(PluginLogged("already has an immediate"), "the duplicate refusal says why");
    {
        const int index = eventCount() - 1;
        auto* bytes = static_cast<unsigned char*>(eventObject(index));
        auto* container = *reinterpret_cast<unsigned char**>(bytes + 0xE0);
        Check(container != nullptr && VectorCountAt(container + 0x100, 0x10) == 1,
              "the refused second body left the first container and its one clause intact");
    }

    Check(eventShutdown() == 3, "the immediate fixtures are torn down");
    Check(eventCount() == 0, "and no event record is left behind");

    std::printf("\n[fire: a receiver that is not the body's own scope]\n");
    {
        BuildScopeStandIn();
        setScopeContext(g_scopeLive);
        BuildStandInCharacters();
        FillProvinceFixtures();
        FillLiveCharacter();
        *reinterpret_cast<void**>(g_scopeLive + 0x48) = g_character;

        // A second live character: the one a courtier-fired event runs in.
        alignas(16) unsigned char courtier[0x1F0] = {};
        courtier[ck2net::kCharacterValidityFlagsOffset] = ck2net::kCharacterValidBit;

        g_pluginLog.clear();
        Check(saveEventTarget(g_character, "picked_keeper", 1) == 1,
              "the calling body saves its own character as event target 'picked_keeper'");
        Check(saveEventTarget(g_title, "picked_title", 2) == 1,
              "and saves a title as event target 'picked_title'");
        Check(saveEventTarget(reinterpret_cast<void*>(2), "picked_province", 3) == 1,
              "and a province id as event target 'picked_province'");
        Check(registerEventWithTargetRead("pickmod", "picked_event", "picked_title",
                                          "picked_desc", "picked_ok", "picked_keeper") == 1,
              "an event whose immediate reads that name back is registered");
        Check(registerEventWithTargetRead("pickmod", "picked_title_event", "picked_title",
                                          "picked_desc", "picked_title_ok", "picked_title") == 1,
              "and one that reads the title back");
        Check(registerEventWithTargetRead("pickmod", "picked_province_event", "picked_title",
                                          "picked_desc", "picked_province_ok",
                                          "picked_province") == 1,
              "and one that reads the province back");

        {
            // A context of another class: the call's carry is built for the scope vtable and must
            // refuse before any clone or engine fire.
            alignas(16) unsigned char foreignContext[kScopeContextBytes] = {};
            *reinterpret_cast<void**>(foreignContext) = &g_scopeMarker;
            setScopeContext(foreignContext);
            const int firesBeforeForeign = g_eventFireCalls;
            const int carriesBeforeForeign = scopeCarryCount();
            g_pluginLog.clear();
            Check(fireEvent("picked_event", courtier) == 0 &&
                      g_eventFireCalls == firesBeforeForeign,
                  "a foreign-class context is refused before any carry or engine fire");
            int foreignLines = 0;
            for (const std::string& line : g_pluginLog)
                if (line.find("not the class a fire's carry is built for") != std::string::npos)
                    ++foreignLines;
            Check(foreignLines == 1, "with one line naming the context class");
            Check(scopeCarryCount() == carriesBeforeForeign,
                  "and the refusal counts no scope carry");
            setScopeContext(g_scopeLive);
        }

        const int firesBefore = g_eventFireCalls;
        const int callsBefore = immediateCalls();
        const int carriesBefore = scopeCarryCount();
        g_pluginLog.clear();
        Check(fireEvent("picked_event", courtier) == 1,
              "FireEvent on a live character that is not the body's own scope fires");
        Check(g_eventFireCalls == firesBefore + 1, "the engine's fire path ran once");
        Check(g_firedScope == courtier,
              "the context handed to the fire carries the named character at +0x48");
        Check(g_firedContext != g_scopeLive,
              "and it is not the body's own context: the fire carries a shallow clone");
        Check(scopeCarryCount() == carriesBefore + 1,
              "the fire carried exactly one clone of the calling context");
        Check(immediateCalls() == callsBefore + 1 && immediateScope() == courtier,
              "the event's immediate body was handed the courtier as its scope");
        Check(immediateTargetCharacter() == g_character,
              "and the name saved before the fire read back the same character inside that body");
        Check(immediateTargetKind() == 1, "with the character kind the entry's slot names");

        Check(g_firedRoot == g_firedContext,
              "the fire handed the arm a fresh event chain: its ROOT is the fired context");
        Check(g_firedPrev == g_firedContext,
              "and its PREV is the fired context itself: the outermost prev is THIS (0x1406E3B60)");
        Check(g_firedFrom != nullptr && g_firedFrom != g_firedContext &&
                  g_firedFromCharacter == g_character,
              "its FROM is the firing body's base scope, not the caller's own FROM (0x1405A0970)");

        // An explicit FROM: the callback names the sender, and the chain is otherwise the default.
        alignas(16) unsigned char sender[0x1F0] = {};
        sender[ck2net::kCharacterValidityFlagsOffset] = ck2net::kCharacterValidBit;
        Check(fireEventFrom("picked_event", courtier, sender) == 1,
              "a fire with the callback's named FROM fires");
        Check(g_firedScope == courtier,
              "in the receiving character's scope, unchanged by the FROM override");
        Check(g_firedRoot == g_firedContext && g_firedPrev == g_firedContext,
              "with the same fresh chain the default fire builds");
        Check(g_firedFromCharacter == sender,
              "and FROM naming the sender the callback set");
        Check(g_firedFromCharacter != g_character,
              "not the firing body's default FROM");

        Check(fireEvent("picked_event", g_character) == 1,
              "a fire on the body's own scope fires");
        Check(g_firedScope == g_character,
              "in the body's own character");
        Check(g_firedRoot == g_firedContext && g_firedPrev == g_firedContext,
              "with the same fresh chain");
        Check(g_firedFromCharacter == g_character,
              "and FROM the body's base scope, which here is the same character as THIS");

        // The base scope's target table rides the FROM node: the engine copies it onto the context
        // that ends the chain (0x1406D3F90#L61-L90), while the carry's own shallow clone dropped it
        // (0x1406D5510#L111-L112).
        alignas(8) unsigned char baseTable[0x40] = {};
        *reinterpret_cast<int*>(baseTable) = 0x5eed;
        *reinterpret_cast<void**>(g_scopeLive + 0xe8) = baseTable;
        Check(fireEvent("picked_event", courtier) == 1,
              "a fire whose base scope carries a target table fires");
        Check(g_firedFromTable != nullptr && g_firedFromTable != static_cast<void*>(baseTable) &&
                  *reinterpret_cast<int*>(g_firedFromTable) == 0x5eed,
              "and the FROM node carries a copy of that table, not the body's own block");
        Check(g_firedContextTable == nullptr,
              "while the carry itself has none: the shallow clone dropped it");
        *reinterpret_cast<void**>(g_scopeLive + 0xe8) = nullptr;

        // A base scope that itself sits in a chain, as `FROM = { character_event = ... }` fired again
        // leaves it: the copy rebuilds every node and the retarget walk roots each one at the fired
        // event (0x1405A0970#L143-L150).
        alignas(16) unsigned char chainedCharacter[0x1F0] = {};
        chainedCharacter[ck2net::kCharacterValidityFlagsOffset] = ck2net::kCharacterValidBit;
        alignas(16) unsigned char outer[kScopeContextBytes] = {};
        *reinterpret_cast<void**>(outer) = g_scopeVtable;
        *reinterpret_cast<void**>(outer + 0x48) = &chainedCharacter;
        *reinterpret_cast<void**>(outer + 0xb0) = outer;
        *reinterpret_cast<void**>(outer + 0xb8) = outer;
        *reinterpret_cast<void**>(outer + 0xc0) = outer;
        *reinterpret_cast<void**>(g_scopeLive + 0xb8) = outer;
        Check(fireEvent("picked_event", courtier) == 1,
              "a fire whose base scope sits in a chain of its own fires");
        int nodes = 0;
        bool rooted = g_firedFrom != nullptr;
        for (auto* node = static_cast<unsigned char*>(g_firedFrom);
             node != nullptr && nodes < 8;) {
            ++nodes;
            if (*reinterpret_cast<void**>(node + 0xb0) != g_firedContext) rooted = false;
            auto* next = static_cast<unsigned char*>(*reinterpret_cast<void**>(node + 0xb8));
            if (next == node) break;
            node = next;
        }
        Check(nodes == 2 && rooted,
              "the copied FROM chain keeps both nodes and every one roots at the fired event");
        *reinterpret_cast<void**>(g_scopeLive + 0xb8) = g_scopeLive;

        const int firesBeforeDeadFrom = g_eventFireCalls;
        g_pluginLog.clear();
        sender[ck2net::kCharacterValidityFlagsOffset] = 0;
        Check(fireEventFrom("picked_event", courtier, sender) == 0 &&
                  g_eventFireCalls == firesBeforeDeadFrom,
              "a FROM handle without the validity bit is refused, not fired");
        Check(PluginLogged("FROM slot was set to a handle that is not a live character"),
              "with one line naming the FROM slot");
        sender[ck2net::kCharacterValidityFlagsOffset] = ck2net::kCharacterValidBit;

        Check(fireEvent("picked_title_event", courtier) == 1,
              "a fire after a title save runs its event");
        Check(immediateTargetCharacter() == static_cast<void*>(g_title) &&
                  immediateTargetKind() == 2,
              "the title saved before the fire reads back as the same CTitle and kind 2 in its body");
        Check(fireEvent("picked_province_event", courtier) == 1,
              "a fire after a province save runs its event");
        Check(reinterpret_cast<std::uintptr_t>(immediateTargetCharacter()) == 2 &&
                  immediateTargetKind() == 3,
              "the province id saved before the fire reads back with kind 3 in its body");

        const int firesBeforeDead = g_eventFireCalls;
        g_pluginLog.clear();
        courtier[ck2net::kCharacterValidityFlagsOffset] = 0;
        Check(fireEvent("picked_event", courtier) == 0 && g_eventFireCalls == firesBeforeDead,
              "a handle without the engine's validity bit is refused, not carried");
        Check(PluginLogged("not a live character"), "with one line naming the handle");
        courtier[ck2net::kCharacterValidityFlagsOffset] = ck2net::kCharacterValidBit;

        g_pluginLog.clear();
        Check(fireEvent("picked_nowhere", courtier) == 0,
              "a name nothing answers is refused");
        Check(PluginLogged("no event answers that name"),
              "with one line naming both places it looked");

        g_scopeFaultClone = true;
        g_pluginLog.clear();
        const int firesBeforeFault = g_eventFireCalls;
        Check(fireEvent("picked_event", courtier) == 0 && g_eventFireCalls == firesBeforeFault,
              "a faulting context clone refuses the fire rather than fire without a scope");
        Check(PluginLogged("could not be carried into"), "with one line naming the carry");

        {
            // A refused delayed carry records no scheduled fire and reaches no queue.
            const int scheduledBeforeFaultDelayed = scheduledFireCount();
            const int scheduledCallsBefore = g_scheduledCalls;
            g_scopeFaultClone = true;
            g_pluginLog.clear();
            Check(fireEventDelayed("picked_event", courtier, 5, 0) == 0,
                  "a delayed fire whose context clone faults is refused");
            Check(scheduledFireCount() == scheduledBeforeFaultDelayed &&
                      g_scheduledCalls == scheduledCallsBefore,
                  "a refused delayed carry records no scheduled fire and never reaches the queue");
            int delayedRefusalLines = 0;
            for (const std::string& line : g_pluginLog)
                if (line.find("could not be carried into") != std::string::npos)
                    ++delayedRefusalLines;
            Check(delayedRefusalLines == 1, "and the refusal is one line naming the carry");
        }

        // The clone has landed and only the chain build fails: the carry is still dropped, which is
        // what keeps a refused fire from leaking its clone.
        const int clonesBeforeChainFault = g_scopeClones;
        const int destroysBeforeChainFault = g_scopeDestroys;
        const int firesBeforeChainFault = g_eventFireCalls;
        g_scopeFaultChainCopy = true;
        g_pluginLog.clear();
        Check(fireEvent("picked_event", courtier) == 0 &&
                  g_eventFireCalls == firesBeforeChainFault,
              "a chain build that faults after the clone refuses the fire");
        Check(PluginLogged("scope chain could not be built"), "with one line naming the chain");
        Check(g_scopeDestroys - destroysBeforeChainFault ==
                  g_scopeClones - clonesBeforeChainFault,
              "and drops the clone it had already carried: the refused fire leaves no context behind");

        // The delayed fire's window draws from the context's own LCG, like a script fire: two
        // MSVC steps at entry for every execute (0x1405A0970#L93-L95) and two more for the
        // window draw (#L193-L199). The stand-in context is enough to prove the arithmetic and
        // the sequence; a game run settles the live context value at the same offset.
        auto lcgStep = [](int state) {
            return static_cast<int>(static_cast<std::uint32_t>(state) * 0x343fdu + 0x269ec3u);
        };
        auto draw30 = [](int first, int second) {
            return static_cast<int>(
                ((static_cast<std::uint32_t>(second) >> 16) & 0x7fffu) * 0x8000u +
                ((static_cast<std::uint32_t>(first) >> 16) & 0x7fffu));
        };
        auto contextSeed = [&]() {
            return *reinterpret_cast<int*>(g_scopeLive + ck2net::kEffectContextRandomOffset);
        };
        auto setContextSeed = [&](int seed) {
            *reinterpret_cast<int*>(g_scopeLive + ck2net::kEffectContextRandomOffset) = seed;
        };

        {
            const int start = 12345;
            setContextSeed(start);
            const int scheduledBefore = scheduledFireCount();
            Check(fireEventDelayed("picked_event", courtier, 1, 3) == 1,
                  "a delayed fire with a window queues through the engine's scheduler");
            const int s1 = lcgStep(start);
            const int s2 = lcgStep(s1);
            const int s3 = lcgStep(s2);
            const int s4 = lcgStep(s3);
            Check(contextSeed() == s4,
                  "the windowed fire leaves ctx+0xC8 advanced by four steps: the entry pair "
                  "(0x1405A0970#L93-L95) and the window pair (#L193-L199)");
            Check(scheduledFireCount() == scheduledBefore + 1 &&
                      scheduledFireDelay(scheduledBefore) == 1 + draw30(s3, s4) % 3,
                  "and it lands days + draw % window from the window's two-step pair");

            const int secondStart = contextSeed();
            Check(fireEventDelayed("picked_event", courtier, 2, 5) == 1,
                  "a second windowed fire queues from the advanced state");
            const int t1 = lcgStep(secondStart);
            const int t2 = lcgStep(t1);
            const int t3 = lcgStep(t2);
            const int t4 = lcgStep(t3);
            Check(contextSeed() == t4,
                  "the second fire takes its own entry and window pairs from the state the "
                  "first left");
            Check(scheduledFireCount() == scheduledBefore + 2 &&
                      scheduledFireDelay(scheduledBefore + 1) == 2 + draw30(t3, t4) % 5,
                  "a second fire's landing comes from the advanced stream");

            const int beforeImmediate = contextSeed();
            Check(fireEventDelayed("picked_event", courtier, 0, 0) == 1,
                  "a days: 0 fire goes through the immediate entry");
            Check(contextSeed() == lcgStep(lcgStep(beforeImmediate)),
                  "the days: 0 immediate fire also advances ctx+0xC8 by the entry pair");
            Check(scheduledFireCount() == scheduledBefore + 2,
                  "the immediate fire queued nothing in the scheduler");

            const int beforePlain = contextSeed();
            Check(fireEvent("picked_event", courtier) == 1,
                  "a plain FireEvent reaches the same immediate entry");
            Check(contextSeed() == lcgStep(lcgStep(beforePlain)),
                  "and advances ctx+0xC8 by the same entry pair");

            // me.Random is the host's splitmix64 stream and no fire touches it.
            const unsigned long long kSeed = 0x0123456789ABCDEFull;
            seedRandom(kSeed);
            const unsigned long long stateBefore = randomState();
            const int nextBefore = randomValue(0, 1000);
            seedRandom(kSeed);
            setContextSeed(777);
            const int scheduledRandom = scheduledFireCount();
            Check(fireEventDelayed("picked_event", courtier, 1, 4) == 1 &&
                      scheduledFireCount() == scheduledRandom + 1,
                  "a windowed fire runs while the splitmix stream is seeded");
            Check(randomState() == stateBefore,
                  "the window draw did not advance the splitmix64 state");
            Check(randomValue(0, 1000) == nextBefore,
                  "and me.Random answers the same next value as before the fire");
        }

        Check(eventShutdown() == 3, "the picked-scope events are torn down");
        Check(eventCount() == 0, "and no event record is left behind");
        setScopeContext(nullptr);
    }

    std::printf("\n[event route: the console fire path on the game thread for the player]\n");
    if (fireEventForPlayer != nullptr && registerEventAtWithImmediate != nullptr &&
        sessionFireContexts != nullptr && eventNamespace != nullptr) {
        void* savedWorld = g_worldCell;
        void* savedIdler = g_idlerCell;
        void* savedRecordAnswer = g_consoleRecordAnswer;
        const int savedCounter = g_testEventCounter;
        alignas(16) unsigned char routeHumanRecord[0x60] = {};
        g_consoleRecordAnswer = routeHumanRecord;
        auto namespaceFields = reinterpret_cast<void***>(g_eventManagerStorage + 0x10);
        void** savedNamespaceBegin = namespaceFields[0];
        void** savedNamespaceEnd = namespaceFields[1];
        void** savedNamespaceCap = namespaceFields[2];
        alignas(16) unsigned char routeWorld[0x700] = {};
        alignas(16) unsigned char routeIdler[0x40] = {};
        alignas(16) unsigned char routePlayer[0x1F0] = {};
        Place(routeWorld, ck2net::kWorldDateOffset, static_cast<std::uint32_t>(52316376u));
        Place(routeWorld, ck2net::kWorldPlayerOffset, static_cast<void*>(routePlayer));
        Place(routePlayer, ck2net::kCharacterValidityFlagsOffset, ck2net::kCharacterValidBit);
        Place(routePlayer, ck2net::kCharacterIdOffset, 4242);
        g_testEventCounter = 5000000;
        const int routeBase = eventNamespace("sessionroute", "firetest");
        Check(routeBase == 5000000, "the route fixture's firetest namespace takes the next block");
        Check(registerEventAtWithImmediate("sessionroute", "firetest", 2, "firetest.2",
                                           "firetest.2_title", "firetest.2_desc",
                                           "firetest.2_ok") == 1,
              "firetest.2 is registered with an immediate body");
        const int routeIndex = eventCount() - 1;
        void* routeEvent = eventObject(routeIndex);
        Check(eventId(routeIndex) == 5000002, "firetest.2 is filed at base + 2");

        int eventIdOut = -1;
        int characterOut = -1;
        g_worldCell = nullptr;
        g_idlerCell = nullptr;
        const int firesBefore = g_eventFireCalls;
        Check(fireEventForPlayer("firetest.2", &eventIdOut, &characterOut) == 1,
              "the route fire refuses outside a loaded session: launcher");
        g_worldCell = routeWorld;
        g_idlerCell = nullptr;
        Check(fireEventForPlayer("firetest.2", &eventIdOut, &characterOut) == 2,
              "a world with no session idler is the main menu and refuses");
        g_idlerCell = routeIdler;
        routePlayer[ck2net::kCharacterValidityFlagsOffset] = 0;
        Check(fireEventForPlayer("firetest.2", &eventIdOut, &characterOut) == 5,
              "an inGame session with no valid player character refuses");
        Check(g_eventFireCalls == firesBefore, "none of the refused phases reached CEvent::Fire");
        routePlayer[ck2net::kCharacterValidityFlagsOffset] = ck2net::kCharacterValidBit;

        g_pluginLog.clear();
        Check(fireEventForPlayer("firetest.99", &eventIdOut, &characterOut) == 4 &&
                  g_eventFireCalls == firesBefore,
              "an id the namespace does not hold answers no such event, with no fire");
        int missLines = 0;
        for (const std::string& line : g_pluginLog) {
            if (line.find("no event answers that namespace and id") != std::string::npos)
                ++missLines;
        }
        Check(missLines == 1, "the unknown id logs exactly one line");
        Check(fireEventForPlayer("nosuchnamespace.2", &eventIdOut, &characterOut) == 4 &&
                  g_eventFireCalls == firesBefore,
              "an unknown namespace answers no such event, with no fire");

        const int callsBefore = immediateCalls();
        g_pluginLog.clear();
        g_consoleRecordCalls = 0;
        g_consoleRecordWorld = nullptr;
        eventIdOut = -1;
        characterOut = -1;
        Check(fireEventForPlayer("firetest.2", &eventIdOut, &characterOut) == 0,
              "firetest.2 in the loaded session fires");
        Check(eventIdOut == 5000002 && characterOut == 4242,
              "it answers the event id and the player character id");
        Check(g_eventFireCalls == firesBefore + 1, "CEvent::Fire ran once, synchronously");
        Check(g_firedEvent == routeEvent && g_firedId == 5000002,
              "the engine fire path was handed the event object the lookup answers");
        Check(g_firedScope == routePlayer && g_firedContextCharacter == routePlayer,
              "the context's scope at +0x48 is the active player character from world+0x3f0");
        Check(g_firedHumanRecord == nullptr && g_consoleRecordCalls == 0,
              "the untargeted active-player fire keeps the null 5th argument and reads no human "
              "record");
        Check(g_firedRoot == g_firedContext && g_firedPrev == g_firedContext &&
                  g_firedFrom == g_firedContext,
              "ROOT, FROM and PREV point at the fired context itself, the console's fresh chain");
        Check(g_firedContextTable == nullptr, "the fresh context carries no target table");
        Check(g_firedContextWordD4 == 1 && g_firedContextSeed != 0,
              "the console context carries the +0xd4 flag word and a non-zero LCG seed");
        Check(g_firedContextField20 == g_contextField20Cell &&
                  g_firedContextField28 == g_contextField28Cell &&
                  g_firedContextField58 == g_contextField58Cell &&
                  g_firedContextFieldA0 == g_contextFieldA0Cell,
              "the default slots come from the engine's five context cells");
        Check(immediateCalls() == callsBefore + 1 && immediateScope() == routePlayer,
              "the event's immediate body ran with the player character as its scope");
        Check(PluginLogged("fired CEvent::Fire synchronously for player character 4242"),
              "the fire is logged with the character");

        const int seedBefore = g_firedContextSeed;
        Check(fireEventForPlayer("firetest.2", &eventIdOut, &characterOut) == 0,
              "a second fire fires again");
        Check(g_firedContextSeed != seedBefore,
              "the LCG seed differs per fire, as the console's fresh seed does");

        const int contextsBefore = sessionFireContexts();
        Check(fireEventForPlayer("firetest.2", &eventIdOut, &characterOut) == 0 &&
                  sessionFireContexts() == contextsBefore + 1,
              "each fire builds and drops one fresh context");

        if (fireEventForCharacter != nullptr) {
            // The by-id stand-in answers ids 11..14 with g_worldCharacters[0..3]; pin the two
            // characters this block reads so earlier fixtures cannot move their ids or life bits.
            std::uint32_t savedTargetId = 0;
            std::uint32_t savedDeadId = 0;
            const unsigned char savedTargetFlags =
                g_worldCharacters[1][ck2net::kCharacterValidityFlagsOffset];
            const unsigned char savedDeadFlags =
                g_worldCharacters[2][ck2net::kCharacterValidityFlagsOffset];
            std::memcpy(&savedTargetId, g_worldCharacters[1] + ck2net::kCharacterIdOffset,
                        sizeof(savedTargetId));
            std::memcpy(&savedDeadId, g_worldCharacters[2] + ck2net::kCharacterIdOffset,
                        sizeof(savedDeadId));
            Place(g_worldCharacters[1], ck2net::kCharacterIdOffset, 12);
            Place(g_worldCharacters[1], ck2net::kCharacterValidityFlagsOffset,
                  static_cast<unsigned char>(ck2net::kCharacterValidBit));
            Place(g_worldCharacters[2], ck2net::kCharacterIdOffset, 13);
            Place(g_worldCharacters[2], ck2net::kCharacterValidityFlagsOffset,
                  static_cast<unsigned char>(0));
            void* target = g_worldCharacters[1];
            const int firesBeforeTarget = g_eventFireCalls;
            Check(fireEventForCharacter("firetest.2", -1, &eventIdOut, &characterOut) == 10 &&
                      g_eventFireCalls == firesBeforeTarget,
                  "a negative target character id answers invalid request with no fire");
            g_pluginLog.clear();
            Check(fireEventForCharacter("firetest.2", 99, &eventIdOut, &characterOut) == 9 &&
                      g_eventFireCalls == firesBeforeTarget,
                  "an unknown target character id answers not found with no fire");
            int missCharacterLines = 0;
            for (const std::string& line : g_pluginLog) {
                if (line.find("no live character with id 99 - 404") != std::string::npos)
                    ++missCharacterLines;
            }
            Check(missCharacterLines == 1, "the unknown target character logs exactly one line");
            Check(fireEventForCharacter("firetest.2", 13, &eventIdOut, &characterOut) == 9 &&
                      g_eventFireCalls == firesBeforeTarget,
                  "a dead target character answers not found with no fire");

            const int targetCallsBefore = immediateCalls();
            const int targetContextsBefore = sessionFireContexts();
            eventIdOut = -1;
            characterOut = -1;
            g_pluginLog.clear();
            g_consoleRecordCalls = 0;
            g_consoleRecordWorld = nullptr;
            Check(fireEventForCharacter("firetest.2", 12, &eventIdOut, &characterOut) == 0,
                  "a live target character fires");
            Check(eventIdOut == 5000002 && characterOut == 12,
                  "it answers the event id and the target character id");
            Check(g_eventFireCalls == firesBeforeTarget + 1,
                  "CEvent::Fire ran once for the target, synchronously");
            Check(g_firedEvent == routeEvent && g_firedScope == target &&
                      g_firedContextCharacter == target,
                  "the context's scope at +0x48 is the target character resolved by id");
            Check(g_firedRoot == g_firedContext && g_firedPrev == g_firedContext &&
                      g_firedFrom == g_firedContext,
                  "ROOT, FROM and PREV point at the target context itself, the console's fresh "
                  "chain");
            Check(g_firedRootCharacter == target && g_firedFromCharacter == target &&
                      g_firedPrevCharacter == target,
                  "the chain nodes carry the target character as their scope");
            Check(immediateCalls() == targetCallsBefore + 1 && immediateScope() == target,
                  "the event's immediate body ran with the target character as its scope");
            Check(sessionFireContexts() == targetContextsBefore + 1,
                  "the targeted fire builds and drops one fresh context");
            Check(PluginLogged("fired CEvent::Fire synchronously for character 12"),
                  "the targeted fire is logged with the target character");
            Check(g_firedHumanRecord == routeHumanRecord,
                  "the targeted fire passes the local human record as CEvent::Fire's 5th "
                  "argument");
            Check(g_consoleRecordWorld == routeWorld && g_consoleRecordCalls == 1,
                  "the local human record is resolved from the session world through 0x14078E890");

            g_consoleRecordAnswer = nullptr;
            const int firesBeforeNoRecord = g_eventFireCalls;
            g_pluginLog.clear();
            Check(fireEventForCharacter("firetest.2", 12, &eventIdOut, &characterOut) == 6 &&
                      g_eventFireCalls == firesBeforeNoRecord,
                  "an unresolved local human record fails closed as engine unavailable with no "
                  "fire");
            int missingRecordLines = 0;
            for (const std::string& line : g_pluginLog) {
                if (line.find("local human record is unavailable - 503") != std::string::npos)
                    ++missingRecordLines;
            }
            Check(missingRecordLines == 1, "the missing human record logs exactly one line");
            g_consoleRecordAnswer = routeHumanRecord;

            g_consoleRecordCalls = 0;
            Check(fireEventForCharacter("firetest.2", 0, &eventIdOut, &characterOut) == 0 &&
                      characterOut == 4242 && g_firedScope == routePlayer &&
                      g_firedHumanRecord == nullptr && g_consoleRecordCalls == 0,
                  "characterId 0 keeps the active player path with the null 5th argument");

            Check(registerEventAtNoOptions("sessionroute", "firetest", 3, "firetest.3", "", "",
                                           1) == 1,
                  "the route fixture's hidden event registers");
            const int hiddenIndex = eventCount() - 1;
            void* hiddenEvent = eventObject(hiddenIndex);
            Check(eventId(hiddenIndex) == 5000003 && eventHideWindow(hiddenIndex) == 1,
                  "firetest.3 is filed at base + 3 with hide_window at +0x2C0");
            const int firesBeforeHidden = g_eventFireCalls;
            Check(fireEventForCharacter("firetest.3", 12, &eventIdOut, &characterOut) == 0 &&
                      characterOut == 12 && g_firedEvent == hiddenEvent &&
                      g_firedHumanRecord == routeHumanRecord &&
                      g_eventFireCalls == firesBeforeHidden + 1,
                  "a hidden targeted event still reaches CEvent::Fire with the local human "
                  "record: the engine's hidden gate (0x1406CE130#L166-L169) keeps the AI arm");

            if (fireEventWithController != nullptr) {
                const int autoCallsBefore = immediateCalls();
                g_consoleRecordCalls = 0;
                g_consoleRecordWorld = nullptr;
                Check(fireEventWithController("firetest.2", 12, 0, &eventIdOut, &characterOut) ==
                              0,
                      "controller auto fires a targeted event");
                Check(eventIdOut == 5000002 && characterOut == 12 && g_firedScope == target &&
                          g_firedContextCharacter == target,
                      "controller auto keeps the target scope and ids");
                Check(g_firedHumanRecord == nullptr && g_consoleRecordCalls == 0,
                      "controller auto passes the null 5th argument and reads no human record");
                Check(immediateCalls() == autoCallsBefore + 1 && immediateScope() == target,
                      "controller auto runs the immediate body in the target scope");

                g_consoleRecordCalls = 0;
                g_consoleRecordWorld = nullptr;
                Check(fireEventWithController("firetest.2", 12, 1, &eventIdOut, &characterOut) ==
                              0 &&
                          characterOut == 12 && g_firedHumanRecord == routeHumanRecord &&
                          g_consoleRecordCalls == 1 && g_consoleRecordWorld == routeWorld,
                      "controller player passes the local human record as the 5th argument");

                g_consoleRecordAnswer = nullptr;
                const int playerNoRecordFires = g_eventFireCalls;
                g_pluginLog.clear();
                Check(fireEventWithController("firetest.2", 12, 1, &eventIdOut, &characterOut) ==
                              6 &&
                          g_eventFireCalls == playerNoRecordFires,
                      "controller player fails closed as engine unavailable when the local human "
                      "record is unresolved");
                int controllerMissingLines = 0;
                for (const std::string& line : g_pluginLog) {
                    if (line.find("local human record is unavailable - 503") != std::string::npos)
                        ++controllerMissingLines;
                }
                Check(controllerMissingLines == 1,
                      "the missing human record on a player fire logs exactly one line");
                g_consoleRecordAnswer = routeHumanRecord;

                g_consoleRecordCalls = 0;
                g_consoleRecordWorld = nullptr;
                Check(fireEventWithController("firetest.2", 12, 2, &eventIdOut, &characterOut) ==
                              0 &&
                          characterOut == 12 && g_firedScope == target &&
                          g_firedHumanRecord == nullptr && g_consoleRecordCalls == 0,
                      "controller ai passes the null 5th argument and reads no human record: the "
                      "engine human-control gate (0x1406CE130#L166-L169) decides window or AI");

                g_consoleRecordCalls = 0;
                g_consoleRecordWorld = nullptr;
                Check(fireEventWithController("firetest.2", 0, 0, &eventIdOut, &characterOut) ==
                              0 &&
                          characterOut == 4242 && g_firedScope == routePlayer &&
                          g_firedHumanRecord == nullptr && g_consoleRecordCalls == 0,
                      "controller auto with characterId 0 keeps the active player path with the "
                      "null 5th argument");
                g_consoleRecordCalls = 0;
                g_consoleRecordWorld = nullptr;
                Check(fireEventWithController("firetest.2", 0, 1, &eventIdOut, &characterOut) ==
                              0 &&
                          characterOut == 4242 && g_firedScope == routePlayer &&
                          g_firedHumanRecord == routeHumanRecord && g_consoleRecordCalls == 1,
                      "controller player with characterId 0 passes the local human record (the "
                      "console active-player shape)");
                g_consoleRecordCalls = 0;
                g_consoleRecordWorld = nullptr;
                Check(fireEventWithController("firetest.2", 0, 2, &eventIdOut, &characterOut) ==
                              0 &&
                          characterOut == 4242 && g_firedScope == routePlayer &&
                          g_firedHumanRecord == nullptr && g_consoleRecordCalls == 0,
                      "controller ai with characterId 0 passes the null 5th argument");

                const int invalidFires = g_eventFireCalls;
                g_pluginLog.clear();
                Check(fireEventWithController("firetest.2", 12, 3, &eventIdOut, &characterOut) ==
                              10 &&
                          g_eventFireCalls == invalidFires,
                      "a controller code above 2 answers invalid request with no fire");
                Check(fireEventWithController("firetest.2", 12, -1, &eventIdOut, &characterOut) ==
                              10 &&
                          g_eventFireCalls == invalidFires,
                      "a negative controller code answers invalid request with no fire");
                int controllerInvalidLines = 0;
                for (const std::string& line : g_pluginLog) {
                    if (line.find("is not auto/player/ai - 400") != std::string::npos)
                        ++controllerInvalidLines;
                }
                Check(controllerInvalidLines == 2,
                      "each refused controller code logs exactly one line");
            } else {
                Check(false, "the controller fire seam is exported by the harness build");
            }

            std::memcpy(g_worldCharacters[1] + ck2net::kCharacterIdOffset, &savedTargetId,
                        sizeof(savedTargetId));
            g_worldCharacters[1][ck2net::kCharacterValidityFlagsOffset] = savedTargetFlags;
            std::memcpy(g_worldCharacters[2] + ck2net::kCharacterIdOffset, &savedDeadId,
                        sizeof(savedDeadId));
            g_worldCharacters[2][ck2net::kCharacterValidityFlagsOffset] = savedDeadFlags;
        } else {
            Check(false, "the targeted fire seam is exported by the harness build");
        }

        g_pluginLog.clear();
        Check(eventShutdown() == 2 && eventCount() == 0,
              "the route fixture events are torn down");
        g_consoleRecordAnswer = savedRecordAnswer;
        g_worldCell = savedWorld;
        g_idlerCell = savedIdler;
        g_testEventCounter = savedCounter;
        namespaceFields[0] = savedNamespaceBegin;
        namespaceFields[1] = savedNamespaceEnd;
        namespaceFields[2] = savedNamespaceCap;
    } else {
        Check(false, "the route fire seams are exported by the harness build");
    }
}

}  // namespace ck2net_test
