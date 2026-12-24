#include "ck2net_tier2_internal.h"

using namespace ck2nettier2_detail;

int Ck2NetTier2_ParseEffect(const char* text, const char* modId, int* accepted, int* keyId)
{
    if (accepted != nullptr)
        *accepted = 0;
    if (keyId != nullptr)
        *keyId = 0;
    if (g_engine == nullptr)
        return -2;
    if (text == nullptr || text[0] == '\0')
    {
        LogOnce(CK2NET_TIER2_LOG_ERROR, kSideDo, kFailEmptyText, modId, text,
                "ParseEffect: an empty script is not a block");
        return 0;
    }

    std::size_t length = 0;
    if (!TextLength(text, length))
        return 0;

    void* block = nullptr;
    if (!PrepareOwner(kOwnerSize, &block))
        return -2;

    switch (BuildEffectOwner(block, text, length))
    {
    case kBuildCtorFault:
        FreeBlock(block);
        return -2;
    case kBuildTextFault:
        DestroyOwner(block, g_engine->effectVtable);
        return -2;
    default:
        break;
    }

    if (!ParseEffect(block))
    {
        DestroyOwner(block, g_engine->effectVtable);
        return -2;
    }

    Children children;
    if (!ReadChildren(block, children))
    {
        DestroyOwner(block, g_engine->effectVtable);
        return -2;
    }
    if (children.begin == nullptr || children.end <= children.begin)
    {
        DestroyOwner(block, g_engine->effectVtable);
        return 0;
    }

    int status = 1;
    if (HasUnknownEffect(block, 0))
        status = -1;
    if (status == 1)
    {
        if (accepted != nullptr)
            *accepted = 1;
        if (keyId != nullptr)
        {
            std::uint32_t id = 0;
            if (ReadChildId(*children.begin, id))
                *keyId = static_cast<int>(id);
        }
        CollectKeys(block, 0, modId);
    }
    DestroyOwner(block, g_engine->effectVtable);
    return status;
}

static int DoEffect(void* context, void* character, const char* text, const char* modId)
{
    if (g_engine == nullptr)
        return 0;
    if (text == nullptr || text[0] == '\0')
    {
        LogOnce(CK2NET_TIER2_LOG_ERROR, kSideDo, kFailEmptyText, modId, text,
                "Do: an empty script is not a block - nothing ran");
        return 0;
    }

    char subject[120];
    TextForLog(text, subject, sizeof(subject));
    if (context == nullptr)
    {
        LogOnce(CK2NET_TIER2_LOG_ERROR, kSideDo, kFailNoContext, modId, text,
                "Do(\"%s\"): no evaluation context - a Character handle is only valid inside "
                "a hook call; nothing ran",
                subject);
        return 0;
    }

    std::size_t length = 0;
    if (!TextLength(text, length))
    {
        LogOnce(CK2NET_TIER2_LOG_ERROR, kSideDo, kFailUnreadableText, modId, text,
                "Do(\"%s\"): the text could not be read - nothing ran", subject);
        return 0;
    }

    // A stored block carrying the unknown-effect sentinel runs none of itself.
    if (IsBareName(text, length))
    {
        int fault = 0;
        void* definition = ResolveScriptedEffect(text, length, fault);
        if (fault != 0)
        {
            LogOnce(CK2NET_TIER2_LOG_ERROR, kSideDo, fault, modId, text,
                    "Do(\"%s\"): the scripted-effect lookup faulted - nothing ran", subject);
            return 0;
        }
        if (definition != nullptr)
        {
            if (HasUnknownEffect(definition, 0))
            {
                LogOnce(CK2NET_TIER2_LOG_ERROR, kSideDo, kFailScriptedUnknownEffect, modId,
                        text,
                        "Do(\"%s\"): the stored scripted effect names an effect the engine "
                        "does not know - nothing ran",
                        subject);
                return 0;
            }
            void* evaluation = CreateContext(context, character, kSideDo, modId, text, subject);
            if (evaluation == nullptr)
                return 0;
            const bool executed = ExecuteScriptedEffect(definition, evaluation);
            if (!executed)
            {
                LogOnce(CK2NET_TIER2_LOG_ERROR, kSideDo, kFailScriptedExecuteFault, modId,
                        text,
                        "Do(\"%s\"): executing the stored scripted effect faulted - it "
                        "stopped there",
                        subject);
            }
            DestroyContext(evaluation);
            return executed ? 1 : 0;
        }
    }

    void* block = nullptr;
    if (!PrepareOwner(kOwnerSize, &block))
    {
        LogOnce(CK2NET_TIER2_LOG_ERROR, kSideDo, kFailNoMemory, modId, text,
                "Do(\"%s\"): no memory for the block - nothing ran", subject);
        return 0;
    }

    switch (BuildEffectOwner(block, text, length))
    {
    case kBuildCtorFault:
        FreeBlock(block);
        LogOnce(CK2NET_TIER2_LOG_ERROR, kSideDo, kFailCtorFault, modId, text,
                "Do(\"%s\"): the engine block constructor faulted - nothing ran", subject);
        return 0;
    case kBuildTextFault:
        DestroyOwner(block, g_engine->effectVtable);
        LogOnce(CK2NET_TIER2_LOG_ERROR, kSideDo, kFailTextFault, modId, text,
                "Do(\"%s\"): the script text could not be set - nothing ran", subject);
        return 0;
    default:
        break;
    }

    if (!ParseEffect(block))
    {
        DestroyOwner(block, g_engine->effectVtable);
        LogOnce(CK2NET_TIER2_LOG_ERROR, kSideDo, kFailParseFault, modId, text,
                "Do(\"%s\"): the parse faulted - nothing ran", subject);
        return 0;
    }

    Children children;
    if (!ReadChildren(block, children))
    {
        DestroyOwner(block, g_engine->effectVtable);
        LogOnce(CK2NET_TIER2_LOG_ERROR, kSideDo, kFailUnreadableClause, modId, text,
                "Do(\"%s\"): the block could not be read - nothing ran", subject);
        return 0;
    }
    if (children.begin == nullptr || children.end <= children.begin)
    {
        DestroyOwner(block, g_engine->effectVtable);
        LogOnce(CK2NET_TIER2_LOG_ERROR, kSideDo, kFailNoEffect, modId, text,
                "Do(\"%s\"): parsed no effect - nothing ran (a syntax error)", subject);
        return 0;
    }

    if (HasUnknownEffect(block, 0))
    {
        DestroyOwner(block, g_engine->effectVtable);
        LogOnce(CK2NET_TIER2_LOG_ERROR, kSideDo, kFailUnknownEffect, modId, text,
                "Do(\"%s\"): names an effect the engine does not know - nothing ran (a typo "
                "refuses the whole text)",
                subject);
        return 0;
    }

    CollectKeys(block, 0, modId);

    void* evaluation = CreateContext(context, character, kSideDo, modId, text, subject);
    if (evaluation == nullptr)
    {
        DestroyOwner(block, g_engine->effectVtable);
        return 0;
    }

    const bool executed = ExecuteEffect(block, evaluation);
    if (!executed)
    {
        LogOnce(CK2NET_TIER2_LOG_ERROR, kSideDo, kFailExecuteFault, modId, text,
                "Do(\"%s\"): execution faulted - it stopped there", subject);
    }

    DestroyContext(evaluation);
    DestroyOwner(block, g_engine->effectVtable);
    return executed ? 1 : 0;
}

void Ck2NetTier2_Do(void* context, void* character, const char* text, const char* modId)
{
    (void)DoEffect(context, character, text, modId);
}

int Ck2NetTier2_Effect(void* context, void* character, const char* text, const char* modId)
{
    return DoEffect(context, character, text, modId);
}
