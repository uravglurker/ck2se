#include "ck2net_tier2_internal.h"

using namespace ck2nettier2_detail;

int Ck2NetTier2_Initialize(const Ck2NetTier2Engine* engine)
{
    if (engine == nullptr ||
        (engine->version != 1 && engine->version != CK2NET_TIER2_API_VERSION))
    {
        Log(CK2NET_TIER2_LOG_ERROR, "ck2net: tier 2 engine has the wrong version, refused");
        return CK2NET_TIER2_REFUSED;
    }
    if (engine->triggerVtable == nullptr || engine->effectVtable == nullptr ||
        engine->contextVtable == nullptr || engine->ctorTrigger == nullptr ||
        engine->ctorEffect == nullptr || engine->parseTrigger == nullptr ||
        engine->parseEffect == nullptr || engine->alloc == nullptr || engine->free == nullptr ||
        engine->assignString == nullptr || engine->cloneContext == nullptr ||
        engine->destroyContext == nullptr || engine->setCharacter == nullptr)
    {
        Log(CK2NET_TIER2_LOG_ERROR, "ck2net: tier 2 engine is incomplete, refused");
        return CK2NET_TIER2_REFUSED;
    }
    if (g_engine != nullptr && g_engine != engine)
    {
        Log(CK2NET_TIER2_LOG_ERROR, "ck2net: a second tier 2 engine was offered, refused");
        return CK2NET_TIER2_REFUSED;
    }

    if (!SlotsAgree(engine, engine->version))
    {
        Log(CK2NET_TIER2_LOG_ERROR,
            "ck2net: the tier 2 vtables do not hold the resolved parse entries, refused");
        return CK2NET_TIER2_REFUSED;
    }

    g_engine = engine;
    g_engine_version = engine->version;
    return CK2NET_TIER2_BOUND;
}

unsigned char Ck2NetTier2_Check(void* context, void* character, const char* text,
                                const char* modId)
{
    if (g_engine == nullptr)
        return 0;
    if (text == nullptr || text[0] == '\0')
    {
        LogOnce(CK2NET_TIER2_LOG_ERROR, kSideCheck, kFailEmptyText, modId, text,
                "Check: an empty script is not a clause - answering false");
        return 0;
    }

    char subject[120];
    TextForLog(text, subject, sizeof(subject));
    if (context == nullptr)
    {
        LogOnce(CK2NET_TIER2_LOG_ERROR, kSideCheck, kFailNoContext, modId, text,
                "Check(\"%s\"): no evaluation context - a Character handle is only valid "
                "inside a hook call; answering false",
                subject);
        return 0;
    }

    std::size_t length = 0;
    if (!TextLength(text, length))
    {
        LogOnce(CK2NET_TIER2_LOG_ERROR, kSideCheck, kFailUnreadableText, modId, text,
                "Check(\"%s\"): the text could not be read - answering false", subject);
        return 0;
    }

    if (IsBareName(text, length))
    {
        int fault = 0;
        void* definition = ResolveScriptedTrigger(text, length, fault);
        if (fault != 0)
        {
            LogOnce(CK2NET_TIER2_LOG_ERROR, kSideCheck, fault, modId, text,
                    "Check(\"%s\"): the scripted-trigger lookup faulted - answering false",
                    subject);
            return 0;
        }
        if (definition != nullptr)
        {
            void* evaluation =
                CreateContext(context, character, kSideCheck, modId, text, subject);
            if (evaluation == nullptr)
                return 0;
            unsigned char stored = 0;
            if (!EvaluateScriptedTrigger(definition, evaluation, stored))
            {
                LogOnce(CK2NET_TIER2_LOG_ERROR, kSideCheck, kFailScriptedEvaluateFault, modId,
                        text,
                        "Check(\"%s\"): evaluating the stored scripted trigger faulted - "
                        "answering false",
                        subject);
                stored = 0;
            }
            DestroyContext(evaluation);
            return stored == 1 ? 1 : 0;
        }
    }

    void* owner = nullptr;
    if (!PrepareOwner(kOwnerSize, &owner))
    {
        LogOnce(CK2NET_TIER2_LOG_ERROR, kSideCheck, kFailNoMemory, modId, text,
                "Check(\"%s\"): no memory for the clause - answering false", subject);
        return 0;
    }

    switch (BuildTriggerOwner(owner, text, length))
    {
    case kBuildCtorFault:
        FreeBlock(owner);
        LogOnce(CK2NET_TIER2_LOG_ERROR, kSideCheck, kFailCtorFault, modId, text,
                "Check(\"%s\"): the engine clause constructor faulted - answering false",
                subject);
        return 0;
    case kBuildTextFault:
        DestroyOwner(owner, g_engine->triggerVtable);
        LogOnce(CK2NET_TIER2_LOG_ERROR, kSideCheck, kFailTextFault, modId, text,
                "Check(\"%s\"): the script text could not be set - answering false", subject);
        return 0;
    default:
        break;
    }

    if (!ParseTrigger(owner))
    {
        DestroyOwner(owner, g_engine->triggerVtable);
        LogOnce(CK2NET_TIER2_LOG_ERROR, kSideCheck, kFailParseFault, modId, text,
                "Check(\"%s\"): the parse faulted - answering false", subject);
        return 0;
    }

    Children children;
    if (!ReadChildren(owner, children))
    {
        DestroyOwner(owner, g_engine->triggerVtable);
        LogOnce(CK2NET_TIER2_LOG_ERROR, kSideCheck, kFailUnreadableClause, modId, text,
                "Check(\"%s\"): the clause could not be read - answering false", subject);
        return 0;
    }
    if (children.begin == nullptr || children.end <= children.begin)
    {
        DestroyOwner(owner, g_engine->triggerVtable);
        LogOnce(CK2NET_TIER2_LOG_ERROR, kSideCheck, kFailNoTrigger, modId, text,
                "Check(\"%s\"): parsed no trigger - answering false (an unknown key or a "
                "syntax error)",
                subject);
        return 0;
    }

    CollectKeys(owner, 0, modId);

    void* evaluation = CreateContext(context, character, kSideCheck, modId, text, subject);
    if (evaluation == nullptr)
    {
        DestroyOwner(owner, g_engine->triggerVtable);
        return 0;
    }

    unsigned char result = 0;
    if (!EvaluateTrigger(owner, evaluation, result))
    {
        LogOnce(CK2NET_TIER2_LOG_ERROR, kSideCheck, kFailEvaluateFault, modId, text,
                "Check(\"%s\"): evaluation faulted - answering false", subject);
        result = 0;
    }

    DestroyContext(evaluation);
    DestroyOwner(owner, g_engine->triggerVtable);
    return result;
}

int Ck2NetTier2_IsScriptedKey(const char* name, int side)
{
    if (g_engine == nullptr || name == nullptr || name[0] == '\0')
        return -1;
    if (side != 0 && side != 1)
        return -1;

    std::size_t length = 0;
    if (!TextLength(name, length))
        return -1;
    if (!IsBareName(name, length))
        return 0;

    int fault = 0;
    void* definition = side == 0 ? ResolveScriptedTrigger(name, length, fault)
                                 : ResolveScriptedEffect(name, length, fault);
    if (fault != 0)
        return -1;
    return definition != nullptr ? 1 : 0;
}

unsigned char Ck2NetTier2_CheckOut(void* context, void* character, const char* text,
                                   const char* modId, int* accepted, int* keyId, int* status)
{
    if (accepted != nullptr)
        *accepted = 0;
    if (keyId != nullptr)
        *keyId = 0;
    if (status != nullptr)
        *status = CK2NET_TIER2_STATUS_NONE;
    if (g_engine == nullptr)
        return 0;
    if (text == nullptr || text[0] == '\0')
    {
        LogOnce(CK2NET_TIER2_LOG_ERROR, kSideCheck, kFailEmptyText, modId, text,
                "Check: an empty script is not a clause - answering false");
        return 0;
    }

    char subject[120];
    TextForLog(text, subject, sizeof(subject));
    if (context == nullptr)
    {
        LogOnce(CK2NET_TIER2_LOG_ERROR, kSideCheck, kFailNoContext, modId, text,
                "Check(\"%s\"): no evaluation context - a Character handle is only valid "
                "inside a hook call; answering false",
                subject);
        return 0;
    }

    std::size_t length = 0;
    if (!TextLength(text, length))
    {
        LogOnce(CK2NET_TIER2_LOG_ERROR, kSideCheck, kFailUnreadableText, modId, text,
                "Check(\"%s\"): the text could not be read - answering false", subject);
        return 0;
    }

    if (IsBareName(text, length))
    {
        int fault = 0;
        void* definition = ResolveScriptedTrigger(text, length, fault);
        if (fault != 0)
        {
            LogOnce(CK2NET_TIER2_LOG_ERROR, kSideCheck, fault, modId, text,
                    "Check(\"%s\"): the scripted-trigger lookup faulted - answering false",
                    subject);
            if (status != nullptr)
                *status = CK2NET_TIER2_STATUS_FAULT;
            return 0;
        }
        if (definition != nullptr)
        {
            void* evaluation =
                CreateContext(context, character, kSideCheck, modId, text, subject);
            if (evaluation == nullptr)
            {
                if (status != nullptr)
                    *status = CK2NET_TIER2_STATUS_FAULT;
                return 0;
            }
            unsigned char stored = 0;
            const bool evaluated = EvaluateScriptedTrigger(definition, evaluation, stored);
            DestroyContext(evaluation);
            if (accepted != nullptr)
                *accepted = 1;
            if (!evaluated)
            {
                LogOnce(CK2NET_TIER2_LOG_ERROR, kSideCheck, kFailScriptedEvaluateFault, modId,
                        text,
                        "Check(\"%s\"): evaluating the stored scripted trigger faulted - "
                        "answering false",
                        subject);
                if (status != nullptr)
                    *status = CK2NET_TIER2_STATUS_FAULT;
                return 0;
            }
            if (status != nullptr)
                *status = CK2NET_TIER2_STATUS_OK;
            return stored == 1 ? 1 : 0;
        }
    }

    void* owner = nullptr;
    if (!PrepareOwner(kOwnerSize, &owner))
    {
        LogOnce(CK2NET_TIER2_LOG_ERROR, kSideCheck, kFailNoMemory, modId, text,
                "Check(\"%s\"): no memory for the clause - answering false", subject);
        if (status != nullptr)
            *status = CK2NET_TIER2_STATUS_FAULT;
        return 0;
    }

    switch (BuildTriggerOwner(owner, text, length))
    {
    case kBuildCtorFault:
        FreeBlock(owner);
        LogOnce(CK2NET_TIER2_LOG_ERROR, kSideCheck, kFailCtorFault, modId, text,
                "Check(\"%s\"): the engine clause constructor faulted - answering false",
                subject);
        if (status != nullptr)
            *status = CK2NET_TIER2_STATUS_FAULT;
        return 0;
    case kBuildTextFault:
        DestroyOwner(owner, g_engine->triggerVtable);
        LogOnce(CK2NET_TIER2_LOG_ERROR, kSideCheck, kFailTextFault, modId, text,
                "Check(\"%s\"): the script text could not be set - answering false", subject);
        if (status != nullptr)
            *status = CK2NET_TIER2_STATUS_FAULT;
        return 0;
    default:
        break;
    }

    if (!ParseTrigger(owner))
    {
        DestroyOwner(owner, g_engine->triggerVtable);
        LogOnce(CK2NET_TIER2_LOG_ERROR, kSideCheck, kFailParseFault, modId, text,
                "Check(\"%s\"): the parse faulted - answering false", subject);
        if (status != nullptr)
            *status = CK2NET_TIER2_STATUS_FAULT;
        return 0;
    }

    Children children;
    if (!ReadChildren(owner, children))
    {
        DestroyOwner(owner, g_engine->triggerVtable);
        LogOnce(CK2NET_TIER2_LOG_ERROR, kSideCheck, kFailUnreadableClause, modId, text,
                "Check(\"%s\"): the clause could not be read - answering false", subject);
        if (status != nullptr)
            *status = CK2NET_TIER2_STATUS_FAULT;
        return 0;
    }
    if (children.begin == nullptr || children.end <= children.begin)
    {
        DestroyOwner(owner, g_engine->triggerVtable);
        LogOnce(CK2NET_TIER2_LOG_ERROR, kSideCheck, kFailNoTrigger, modId, text,
                "Check(\"%s\"): parsed no trigger - answering false (an unknown key or a "
                "syntax error)",
                subject);
        return 0;
    }

    if (accepted != nullptr)
        *accepted = 1;
    if (status != nullptr)
        *status = CK2NET_TIER2_STATUS_OK;
    if (keyId != nullptr)
    {
        std::uint32_t id = 0;
        if (ReadChildId(*children.begin, id))
            *keyId = static_cast<int>(id);
    }

    CollectKeys(owner, 0, modId);

    void* evaluation = CreateContext(context, character, kSideCheck, modId, text, subject);
    if (evaluation == nullptr)
    {
        DestroyOwner(owner, g_engine->triggerVtable);
        if (status != nullptr)
            *status = CK2NET_TIER2_STATUS_FAULT;
        return 0;
    }

    unsigned char result = 0;
    if (!EvaluateTrigger(owner, evaluation, result))
    {
        LogOnce(CK2NET_TIER2_LOG_ERROR, kSideCheck, kFailEvaluateFault, modId, text,
                "Check(\"%s\"): evaluation faulted - no answer", subject);
        result = 0;
        if (status != nullptr)
            *status = CK2NET_TIER2_STATUS_FAULT;
    }

    DestroyContext(evaluation);
    DestroyOwner(owner, g_engine->triggerVtable);
    return result;
}
