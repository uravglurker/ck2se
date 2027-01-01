using System;
using System.Collections;
using System.Collections.Generic;
using System.IO;
using System.Reflection;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using Ck2Net.Api;
using Ck2Net.Api.Content;
using Ck2Net.Host;

namespace Ck2Net.Surface;

/// <summary>The registration failure path.</summary>
internal static unsafe class RegistrationSelfTest
{
    private static int _failures;

    // The stand-in's answer, and what the Api handed it: the pair the checks inspect.
    private static bool _accept = true;
    private static nint _body;
    private static nint _state;
    private static string _registeredName = string.Empty;
    private static string _decisionName = string.Empty;
    private static string _eventAtName = string.Empty;
    private static int _fireEventCalls;
    private static string _fireEventName = string.Empty;

    private static nint _decisionBody;
    private static nint _decisionState;
    private static int _decisionSection;
    private static nint _decisionFromPotential;
    private static int _decisionScopedCalls;
    private static string _decisionSpecFilter = string.Empty;
    private static int _decisionSpecThirdPartyFrom = -2;
    private static int _decisionSpecAcceptance = -1;
    private static string _decisionFieldName = string.Empty;
    private static string _decisionFieldFilter = string.Empty;
    private static string _decisionFieldAiTarget = string.Empty;
    private static string _decisionFieldButton = string.Empty;
    private static int _decisionFieldCalls;
    private static string _decisionHighPriorityName = string.Empty;
    private static int _decisionHighPriorityValue = -1;
    private static int _decisionHighPriorityCalls;
    private static nint _eventOptionBody;
    private static nint _eventOptionState;
    private static nint _eventSecondOptionBody;
    private static nint _eventSecondOptionState;

    // What SetEventTime was handed for the last event: the ABI entry the MTTH path uses.
    private static int _eventTimeKind;
    private static int _eventTimeDays;
    private static int _eventTimeCalls;
    // What SetEventTriggeredOnly was handed, whether it was called at all, and the entry that ran last.
    private static int _eventTriggeredOnlyValue = -1;
    private static int _eventTriggeredOnlyCalls;
    private static string _lastEventEntry = "";
    private static int _eventKind = -1;
    private static int _eventKindCalls;
    private static int _eventAtCalls;
    private static int _namespaceCalls;
    private static readonly List<string> _tableCalls = new();
    private static int _namespaceBase = 1000;
    private static string _eventPicture = string.Empty;
    private static string _eventBorder = string.Empty;
    private static int _eventTimeModifierCalls;
    private static int _eventTimeModifierCount;
    private static int _decisionExtraCalls;
    private static int _decisionExtraSlot;
    private static float _decisionExtraFactor;
    private static int _decisionExtraCount;
    private static float _aiWillDoFactor;
    private static int _aiWillDoCount;
    private static int _optionScoreCalls;
    private static int _optionScoreIndex;
    private static float _optionScoreFactor;
    private static int _optionScoreCount;

    // What AddActionEvent was handed: the action, the event, and how many times it ran.
    private static int _actionEventCalls;
    private static string _actionEventName = string.Empty;
    private static string _actionEventEventName = string.Empty;

    private static int _tooltipCalls;
    private static int _conditionTooltipCalls;
    private static string _conditionTooltipName = string.Empty;
    private static string? _conditionTooltipText;
    private static bool _rejectConditionTooltip;
    private static int _tooltipOptionIndex;
    private static int _tooltipShape;
    private static string? _tooltipText;
    private static nint _decisionEffectBody;
    private static nint _decisionEffectState;
    private static readonly List<StatementCallRecord> _statementCalls = new();
    private static readonly List<int> _eventTimeModifierFactors = new();
    private static readonly List<bool> _eventTimeModifierBodies = new();

    private sealed class StatementNodeRecord
    {
        public int Kind;
        public int Children;
        public bool HasBody;
        public string? TextKey;
    }

    private sealed class StatementCallRecord
    {
        public string Name = string.Empty;
        public int OptionIndex;
        public List<StatementNodeRecord> Nodes = new();
    }

    private static readonly nint FakeCharacter = (nint)0x1000;
    private const int FakeCharacterId = 42;

    // Every line the runtime wrote through the stand-in Log entry.
    private static readonly List<string> _logLines = new();

    // What the artifact registration handed DeclareContent, copied out during the call.
    private static string _declaredKind = "";
    private static string _declaredMod = "";
    private static string _declaredName = "";
    private static int _declaredOrder;
    private static int _declaredHasOrder;
    private static byte[] _contentReadBuffer = Array.Empty<byte>();
    private static int _contentReadCalls;
    private static string _contentReadKind = "";
    private static string _contentReadName = "";
    private static int _declaredCalls;
    private static readonly List<CapturedField> _declaredFields = new();
    private static int _definedTextV2Calls;
    private static string _definedTextV2Kind = "";
    private static string _definedTextV2Mod = "";
    private static string _definedTextV2Name = "";
    private static readonly List<(string? Text, nint TextBody, nint TextState, nint TriggerBody,
        nint TriggerState, int Weight)> _definedTextV2Entries = new();
    private static string _definedTextV2FallbackText = "";
    private static nint _definedTextV2FallbackBody;
    private static nint _definedTextV2FallbackState;
    private static int _definedTextV2Random = -1;
    private static int _definitionClauseCalls;
    private static string _definitionClauseKind = "";
    private static string _definitionClauseMod = "";
    private static string _definitionClauseName = "";
    private static string _definitionClauseField = "";
    private static int _definitionClauseMode = -1;
    private static int _lawClauseCalls;
    private static readonly List<int> _lawClauseSlots = new();
    private static int _votingBlockCalls;
    private static readonly List<int> _votingBlockSlots = new();
    private static readonly List<int> _votingBlockFactors = new();
    private static readonly List<int> _votingBlockMax = new();
    private static int _votingStanceCalls;
    private static int _votingStanceCount;
    private static int _contentBlockCalls;
    private static string _contentBlockKind = "";
    private static string _contentBlockMod = "";
    private static string _contentBlockName = "";
    private static string _contentBlockField = "";
    private static int _contentBlockFactor = -1;
    private static int _contentBlockFloatCalls;
    private static string _contentBlockFloatKind = "";
    private static string _contentBlockFloatMod = "";
    private static string _contentBlockFloatName = "";
    private static string _contentBlockFloatField = "";
    private static float _contentBlockFloatFactor = -1f;

    private static int _scoreValueCalls;
    private static int _scoreValueMode = -1;
    private static nint _scoreValueBody;
    private static nint _scoreValueState;
    private static string _scoreValueName = string.Empty;
    private static bool _scoreValueAccept = true;
    private static int _hasScoreValueCalls;
    private static string _hasScoreValueName = string.Empty;
    private static byte _hasScoreValueAnswer = 1;

    private static int _providerCalls;
    private static string _providerId = string.Empty;
    private static nint _providerBody;
    private static nint _providerState;
    private static bool _providerAccept = true;
    private static readonly List<(string Name, int[] Milli)> _delivered = new();

    private static nint _buildingPotentialBody;
    private static nint _minorTitleHoldBody;
    private static nint _minorTitleGrantBody;
    private static nint _minorTitleGainBody;
    private static nint _minorTitleLoseBody;
    private static nint _buildingPotentialState;
    private static nint _buildingTriggerBody;
    private static nint _buildingTriggerState;

    private static readonly TraitRef StaticTraitRef = new("static_ref_trait");
    private static readonly TraitRef StaticOppositeTraitRef = new("static_opposite_trait");
    private static readonly TraitRef ImmediateEventTraitRef = new("immediate_event_trait");

    private static int _contentLookupCalls;
    private static string _contentLookupKind = string.Empty;
    private static string _contentLookupName = string.Empty;
    private static byte _contentLookupStatus;
    private static int _contentLookupId = -1;
    private static int _hasTraitIdCalls;
    private static nint _hasTraitIdCharacter;
    private static int _hasTraitIdValue = -1;
    private static byte _hasTraitIdAnswer = 1;
    private static int _invalidateCalls;
    private static nint _invalidateCharacter;
    private static byte _invalidateAnswer = 1;

    private const int ValueTypeInt32 = 1;
    private const int ValueTypeInt64 = 2;
    private const int ValueTypeBool = 3;
    private const int ValueTypeFloat = 4;
    private const int ValueTypeString = 5;
    private const int ValueTypeStringList = 6;

    private static readonly FieldInfo BodiesField = typeof(Ck2NetRuntime).GetField(
        "Bodies", BindingFlags.NonPublic | BindingFlags.Static)!;

    internal static int Run()
    {
        Ck2NetRuntime.Table previous = default;
        bool hadPrevious = false;
        try
        {
            previous = Ck2NetRuntime.Host;
            hadPrevious = true;
        }
        catch (InvalidOperationException)
        {
        }

        try
        {
            var table = new Ck2NetRuntime.Table
            {
                Version = Ck2NetRuntime.Version,
                RegisterTrigger =
                    (delegate* unmanaged[Cdecl]<nint, int, nint, nint, byte>)&StandInRegisterTrigger,
                RegisterEffect =
                    (delegate* unmanaged[Cdecl]<nint, int, nint, nint, byte>)&StandInRegisterEffect,
                RegisterTriggerOverride =
                    (delegate* unmanaged[Cdecl]<nint, int, nint, nint, byte>)&StandInRegisterTriggerOverride,
                RegisterEffectOverride =
                    (delegate* unmanaged[Cdecl]<nint, int, nint, nint, byte>)&StandInRegisterEffectOverride,
                RegisterAction =
                    (delegate* unmanaged[Cdecl]<nint, nint, nint, byte>)&StandInRegisterAction,
                RegisterDecision =
                    (delegate* unmanaged[Cdecl]<nint, nint, nint, nint, nint, nint, nint, byte>)&StandInRegisterDecision,
                RegisterDecisionScoped =
                    (delegate* unmanaged[Cdecl]<nint, nint, nint, nint, nint, nint, nint, nint, byte>)&StandInRegisterDecisionScoped,
                RegisterEvent =
                    (delegate* unmanaged[Cdecl]<nint, nint, nint, nint, nint, int, nint, int, byte>)&StandInRegisterEvent,
                RegisterEventNamespace = (delegate* unmanaged[Cdecl]<nint, int>)&StandInRegisterEventNamespace,
                RegisterEventAt =
                    (delegate* unmanaged[Cdecl]<nint, nint, int, nint, nint, nint, nint, int, nint, int, byte>)&StandInRegisterEventAt,
                SetEventKind =
                    (delegate* unmanaged[Cdecl]<nint, int, byte>)&StandInSetEventKind,
                SetEventVisuals =
                    (delegate* unmanaged[Cdecl]<nint, nint, nint, byte>)&StandInSetEventVisuals,
                SetDecisionFields =
                    (delegate* unmanaged[Cdecl]<nint, nint, nint, nint, byte>)&StandInSetDecisionFields,
                SetDecisionHighPriority =
                    (delegate* unmanaged[Cdecl]<nint, int, byte>)&StandInSetDecisionHighPriority,
                SetEventTime =
                    (delegate* unmanaged[Cdecl]<nint, int, int, byte>)&StandInSetEventTime,
                SetEventTriggeredOnly =
                    (delegate* unmanaged[Cdecl]<nint, int, byte>)&StandInSetEventTriggeredOnly,
                SetEventTimeModifiers =
                    (delegate* unmanaged[Cdecl]<nint, nint, int, byte>)&StandInSetEventTimeModifiers,
                SetDecisionExtra =
                    (delegate* unmanaged[Cdecl]<nint, int, float, nint, nint, nint, int, byte>)&StandInSetDecisionExtra,
                SetEventOptionScore =
                    (delegate* unmanaged[Cdecl]<nint, int, float, nint, nint, nint, int, byte>)&StandInSetEventOptionScore,
                SetEffectTooltip =
                    (delegate* unmanaged[Cdecl]<nint, int, int, nint, byte>)&StandInSetEffectTooltip,
                SetDecisionConditionTooltip =
                    (delegate* unmanaged[Cdecl]<nint, nint, byte>)&StandInSetDecisionConditionTooltip,
                SetEffectStatements =
                    (delegate* unmanaged[Cdecl]<nint, int, nint, int, byte>)&StandInSetEffectStatements,
                DeclareContent =
                    (delegate* unmanaged[Cdecl]<nint, nint, nint, int, int, nint, int, int>)&StandInDeclareContent,
                ReadContentFields =
                    (delegate* unmanaged[Cdecl]<nint, nint, nint, int, int*, byte>)&StandInReadContentFields,
                SetDefinitionClause =
                    (delegate* unmanaged[Cdecl]<nint, nint, nint, nint, int, nint, nint, byte>)&StandInSetDefinitionClause,
                SetLawClause =
                    (delegate* unmanaged[Cdecl]<nint, nint, int, float, nint, nint, nint, int, int, int, byte>)&StandInSetLawClause,
                SetSuccessionVotingBlock =
                    (delegate* unmanaged[Cdecl]<nint, nint, int, int, int, int, nint, nint, nint, int, byte>)&StandInSetSuccessionVotingBlock,
                SetSuccessionVotingStances =
                    (delegate* unmanaged[Cdecl]<nint, nint, nint, int, byte>)&StandInSetSuccessionVotingStances,
                SetContentWeightedBlock =
                    (delegate* unmanaged[Cdecl]<nint, nint, nint, nint, int, nint, nint, nint, int, byte>)&StandInSetContentWeightedBlock,
                SetContentWeightedBlockFloat =
                    (delegate* unmanaged[Cdecl]<nint, nint, nint, nint, float, nint, nint, nint, int, byte>)&StandInSetContentWeightedBlockFloat,
                RegisterScoreValue =
                    (delegate* unmanaged[Cdecl]<nint, int, nint, nint, byte>)&StandInRegisterScoreValue,
                HasScoreValue =
                    (delegate* unmanaged[Cdecl]<nint, byte>)&StandInHasScoreValue,
                RegisterModifierProvider =
                    (delegate* unmanaged[Cdecl]<nint, nint, nint, byte>)&StandInRegisterModifierProvider,
                RegisterBuilding =
                    (delegate* unmanaged[Cdecl]<nint, nint, nint, int, int, nint, int, nint, nint, nint, nint, byte>)&StandInRegisterBuilding,
                RegisterMinorTitle =
                    (delegate* unmanaged[Cdecl]<nint, nint, nint, int, int, nint, int, nint, nint, nint, nint, nint, nint, nint, nint, byte>)&StandInRegisterMinorTitle,
                GetId = (delegate* unmanaged[Cdecl]<nint, int>)&StandInGetId,
                Log = (delegate* unmanaged[Cdecl]<int, byte*, int, void>)&StandInLog,
                AddActionEvent =
                    (delegate* unmanaged[Cdecl]<nint, nint, byte>)&StandInAddActionEvent,
                RegisterDefinedText =
                    (delegate* unmanaged[Cdecl]<nint, nint, nint, nint, int, nint, byte, byte>)&StandInRegisterDefinedText,
                RegisterDefinedTextV2 =
                    (delegate* unmanaged[Cdecl]<nint, nint, nint, nint, int, nint, nint, nint, byte, byte>)&StandInRegisterDefinedTextV2,
                FireEvent =
                    (delegate* unmanaged[Cdecl]<nint, nint, byte>)&StandInFireEvent,
                ContentLookup =
                    (delegate* unmanaged[Cdecl]<nint, nint, int*, byte>)&StandInContentLookup,
                HasTraitId =
                    (delegate* unmanaged[Cdecl]<nint, int, byte>)&StandInHasTraitId,
                InvalidateModifiers =
                    (delegate* unmanaged[Cdecl]<nint, byte>)&StandInInvalidateModifiers,
            };
            Ck2NetRuntime.FillUnsetTableWords(ref table);
            Check(Ck2NetRuntime.AllWordsFilled(table),
                "every word of the bound stand-in table is non-null");
            int bound = Ck2NetRuntime.Rebind((nint)(&table));
            Check(bound == Ck2NetRuntime.BindOk, $"the stand-in table binds (result {bound})");
            if (bound == Ck2NetRuntime.BindOk)
            {
                RunChecks();
                CheckTwoPhaseContract();
                CheckModPath();
            }
        }
        finally
        {
            // Later harnesses answer from the table they bound; this one hands it back.
            if (hadPrevious)
            {
                Ck2NetRuntime.Table restored = previous;
                Ck2NetRuntime.Rebind((nint)(&restored));
            }
        }

        Console.WriteLine(_failures == 0
            ? "registration self-test: ok"
            : "registration self-test: " + _failures + " failure(s)");
        return _failures == 0 ? 0 : 1;
    }

    private static void RunChecks()
    {
        Ck2NetRuntime.BeginMod("regtest");
        try
        {
            ICk2Net net = Ck2NetRuntime.Registry;
            int bodiesBefore = Bodies().Count;

            // Taken: the state stays alive and is recorded under the mod and script key.
            _accept = true;
            string keptKey = net.Trigger("kept", (Character me) => true);
            Ck2NetRuntime.ApplyPending();
            nint kept = _state;
            Check(keptKey == "regtest_kept", "net.Trigger answers the script key regtest_kept (got '" + keptKey + "')");
            Check(kept != 0 && Alive(kept), "the accepted trigger's state handle is alive");
            Check(Bodies().Count == bodiesBefore + 1 && Bodies().Contains(kept),
                "the accepted trigger is recorded against its state");

            // Refused: the Api drops the handle it just made and records nothing.
            _accept = false;
            net.Trigger("kept", (Character me) => true);
            Ck2NetRuntime.ApplyPending();
            nint refused = _state;
            Check(refused != 0 && refused != kept,
                "the refused registration made its own state before the host answered");
            Check(!Alive(refused), "the refused registration's state handle is released");
            Check(Bodies().Count == bodiesBefore + 1 && !Bodies().Contains(refused),
                "the refused registration leaves no body record and leaks nothing");

            _accept = true;
            net.Trigger("kept", (Character me) => true);
            Ck2NetRuntime.ApplyPending();
            nint retried = _state;
            Check(retried != 0, "the retry makes a state before the host answers");
            Check(Alive(retried) && Bodies().Contains(retried),
                "the retry's state is alive and recorded as its own body");
            Check(Bodies().Count == bodiesBefore + 2,
                "the retry adds one record: the refusal left nothing behind");

            // An effect goes through the same release.
            int beforeEffect = Bodies().Count;
            _accept = false;
            string goneKey = net.Effect("gone", (Character me) => { });
            Ck2NetRuntime.ApplyPending();
            Check(goneKey == "regtest_gone", "net.Effect answers the script key regtest_gone (got '" + goneKey + "')");
            Check(!Alive(_state) && Bodies().Count == beforeEffect,
                "a refused effect releases its state and records nothing");
            _accept = true;

            // Scripted score values: the ScoreValue builder maps Multiply/Add/Set/Wrap/AddAfter
            // and a neutral define onto the mode bytes 0-5, Exists is prefilled from
            // HasScoreValue, a neutral existing name registers nothing, two members throw
            // ArgumentException, and a refusal releases the state.
            _scoreValueAccept = true;
            _scoreValueCalls = 0;
            _hasScoreValueCalls = 0;
            _hasScoreValueAnswer = 1;
            int beforeScore = Bodies().Count;
            ScoreValue? builtScore = null;
            string scoreName = net.ScoreValue("probe_score", v =>
            {
                builtScore = v;
                v.Multiply = me => 2.0;
            });
            Ck2NetRuntime.ApplyPending();
            Check(scoreName == "probe_score" && builtScore is { Exists: true },
                "net.ScoreValue answers the name and prefills Exists from HasScoreValue");
            Check(_scoreValueCalls == 1 && _scoreValueMode == 0 && _scoreValueBody != 0 &&
                      _scoreValueState != 0,
                "ScoreValue.Multiply on an existing name hands mode 0, a body and a state to RegisterScoreValue");
            Check(Bodies().Contains(_scoreValueState) && Bodies().Count == beforeScore + 1,
                "an accepted score-value registration records its state");
            _hasScoreValueAnswer = 1;
            net.ScoreValue("probe_score", v => v.Add = me => 1.0);
            Ck2NetRuntime.ApplyPending();
            Check(_scoreValueMode == 1, "ScoreValue.Add hands mode 1");
            net.ScoreValue("probe_score", v => v.Set = me => 5.0);
            Ck2NetRuntime.ApplyPending();
            Check(_scoreValueMode == 2, "ScoreValue.Set hands mode 2");
            net.ScoreValue("probe_score", v => v.Wrap = (Character me, double original) => original + 1.0);
            Ck2NetRuntime.ApplyPending();
            Check(_scoreValueMode == 3 && _scoreValueBody == Ck2NetRuntime.ScoreValueWrapBody(),
                "ScoreValue.Wrap hands mode 3 and the wrap body thunk");
            net.ScoreValue("probe_score", v => v.AddAfter = me => 0.5);
            Ck2NetRuntime.ApplyPending();
            Check(_scoreValueMode == 4, "ScoreValue.AddAfter hands mode 4");

            _hasScoreValueAnswer = 0;
            bool newExists = true;
            net.ScoreValue("probe_score_new", v =>
            {
                newExists = v.Exists;
                v.Multiply = me => 1.5;
            });
            Ck2NetRuntime.ApplyPending();
            Check(!newExists && _scoreValueMode == 5,
                "ScoreValue.Multiply on a new name hands mode 5 (define) and Exists prefilled false");

            int neutralCalls = _scoreValueCalls;
            _hasScoreValueAnswer = 0;
            net.ScoreValue("probe_score_neutral", v => { });
            Ck2NetRuntime.ApplyPending();
            Check(_scoreValueCalls == neutralCalls + 1 && _scoreValueMode == 5 &&
                      _scoreValueBody != 0 && _scoreValueState != 0,
                "a neutral new name hands mode 5 with a neutral body");

            neutralCalls = _scoreValueCalls;
            _hasScoreValueAnswer = 1;
            int neutralBodies = Bodies().Count;
            net.ScoreValue("probe_score", v => { });
            Check(_scoreValueCalls == neutralCalls && Bodies().Count == neutralBodies,
                "a neutral existing name leaves the definition untouched (no RegisterScoreValue call)");

            neutralCalls = _scoreValueCalls;
            neutralBodies = Bodies().Count;
            bool twoThrew = false;
            try
            {
                net.ScoreValue("probe_score_two", v =>
                {
                    v.Multiply = me => 1.0;
                    v.Add = me => 1.0;
                });
            }
            catch (ArgumentException)
            {
                twoThrew = true;
            }
            Check(twoThrew && _scoreValueCalls == neutralCalls && Bodies().Count == neutralBodies,
                "a body setting two members throws ArgumentException and registers nothing");

            _hasScoreValueCalls = 0;
            _hasScoreValueAnswer = 1;
            bool present = net.HasScoreValue("probe_score");
            Check(present && _hasScoreValueCalls == 1 && _hasScoreValueName == "probe_score",
                "HasScoreValue asks the host for the exact name and returns its answer");
            _scoreValueAccept = false;
            int beforeRefusedScore = Bodies().Count;
            net.ScoreValue("probe_score_refused", v => v.Multiply = me => 1.0);
            Ck2NetRuntime.ApplyPending();
            nint refusedScoreState = _scoreValueState;
            Check(refusedScoreState != 0 && !Alive(refusedScoreState) &&
                      Bodies().Count == beforeRefusedScore,
                "a refused score-value registration releases its state and records nothing");
            _scoreValueAccept = true;

            CheckModifierProvider(net);

            _logLines.Clear();
            _eventTimeKind = 0;
            _eventTimeDays = 0;
            // The engine stores the namespace token verbatim and splits an event id on '.', so
            // the namespace name takes either case, digits and underscore (vanilla ships ADV,
            // LoR, RoI); a dot, space, leading digit and empty name still throw during Configure.
            _namespaceCalls = 0;
            _eventAtCalls = 0;
            EventNamespace mixedCase = net.Namespace("LF_Core_Genetics");
            Check(mixedCase.Name == "LF_Core_Genetics" && mixedCase.IsValid,
                "a mixed-case namespace name is accepted (got '" + mixedCase.Name + "')");
            string mixedEventId = mixedCase.Event(7, e =>
            {
                e.Title = "lf_event_title";
                e.Desc = "lf_event_desc";
                e.Option(o => o.Text = "lf_event_ok");
            });
            Check(mixedEventId == "LF_Core_Genetics.7",
                "an event under the mixed-case namespace is named LF_Core_Genetics.7 (got '" +
                mixedEventId + "')");
            foreach (string acceptedName in new[] { "ADV", "LoR", "RoI", "ns_2" })
            {
                EventNamespace accepted = net.Namespace(acceptedName);
                Check(accepted.Name == acceptedName && accepted.IsValid,
                    "the engine-style namespace name '" + acceptedName + "' is accepted");
            }
            Check(_namespaceCalls == 0 && _eventAtCalls == 0,
                "the accepted namespace names queue without calling the host during Configure");
            int refusedNames = 0;
            string[] refusedShapes = { "", "1ns", "-ns", "has.dot", "has space", "has-dash", "has/slash" };
            foreach (string refusedName in refusedShapes)
            {
                try
                {
                    net.Namespace(refusedName);
                }
                catch (ArgumentException)
                {
                    refusedNames += 1;
                }
            }
            Check(refusedNames == refusedShapes.Length && _namespaceCalls == 0 && _eventAtCalls == 0,
                "the refused namespace shapes throw ArgumentException and queue nothing");
            Ck2NetRuntime.ApplyPending();
            Check(_namespaceCalls == 5 && _eventAtCalls == 1,
                "the accepted namespace names reach the host at apply (namespaces " +
                _namespaceCalls + ", events " + _eventAtCalls + ")");

            // An event id is a namespace and an ordinal: one handle, one ordinal per fixture.
            _namespaceCalls = 0;
            _eventAtCalls = 0;
            EventNamespace events = net.Namespace("regtest");
            Check(events.Base == -1 && events.IsValid,
                "a pending namespace claim reports Base -1 and IsValid true during Configure");
            Check(_namespaceCalls == 0,
                "Namespace queues without calling the host during Configure");
            int timeCallsBefore = _eventTimeCalls;
            string firstEventId = events.Event(1, e =>
            {
                e.Title = "mtth_event_title";
                e.Desc = "mtth_event_desc";
                e.MeanTimeToHappen.Days = 30;
                e.Option(o => o.Text = "mtth_event_ok");
            });
            Check(firstEventId == "regtest.1",
                "EventNamespace.Event answers the event id regtest.1 (got '" + firstEventId + "')");
            Check(_namespaceCalls == 0 && _eventAtCalls == 0,
                "Namespace and Event queue without calling the host during Configure");
            Ck2NetRuntime.ApplyPending();
            Check(_namespaceCalls == 1 && _eventAtCalls == 1,
                "apply calls RegisterEventNamespace once and RegisterEventAt once");
            Check(events.IsValid && events.Base == 1000,
                "after apply the namespace handle carries the range base (got " + events.Base + ")");
            Check(_eventAtName == firstEventId,
                "the id EventNamespace.Event answers is the name RegisterEventAt filed (host saw '" + _eventAtName + "')");
            _fireEventCalls = 0;
            _fireEventName = string.Empty;
            var receiver = new Character(new Scope(FakeCharacter, ScopeKind.Character, FakeCharacterId));
            bool fired = receiver.FireEvent(firstEventId);
            Check(fired && _fireEventCalls == 1 && _fireEventName == firstEventId,
                "firing the returned value reaches FireEvent with the same id (saw '" + _fireEventName + "')");
            Check(_logLines.Count == 0, "an event that declares mean_time_to_happen is accepted");
            Check(_eventTimeCalls == timeCallsBefore + 1 && _eventTimeKind == 1 &&
                      _eventTimeDays == 30,
                "the host is handed mean_time_to_happen as kind 1 and the 30-day base");
            Check(_eventKind == 0, "an event that names no kind is handed kind 0, the ctor's own default");

            _eventKind = -1;
            events.Event(2, e =>
            {
                e.Title = "narrative_event_title";
                e.Desc = "narrative_event_desc";
                e.Kind = EventKind.Narrative;
                e.Option(o => o.Text = "narrative_event_ok");
            });
            Ck2NetRuntime.ApplyPending();
            Check(_eventKind == 2, "a declared EventKind.Narrative reaches the host as kind 2");

            _eventPicture = string.Empty;
            _eventBorder = string.Empty;
            events.Event(3, e =>
            {
                e.Title = "visual_event_title";
                e.Desc = "visual_event_desc";
                e.Picture = "GFX_evt_lovers";
                e.Border = "GFX_event_normal_frame_diplomacy";
                e.Option(o => o.Text = "visual_event_ok");
            });
            Ck2NetRuntime.ApplyPending();
            Check(_eventPicture == "GFX_evt_lovers" &&
                      _eventBorder == "GFX_event_normal_frame_diplomacy",
                "the picture and the border the definition recorded reach the host");

            _eventTimeKind = 0;
            _eventTimeDays = 0;
            events.Event(4, e =>
            {
                e.Title = "mtth_months_title";
                e.Desc = "mtth_months_desc";
                e.MeanTimeToHappen.Months = 4;
                e.MeanTimeToHappen.Days = 7;
                e.Option(o => o.Text = "mtth_months_ok");
            });
            Ck2NetRuntime.ApplyPending();
            Check(_eventTimeKind == 1 && _eventTimeDays == 7,
                "the last time scalar set is the base the host receives");
            events.Event(5, e =>
            {
                e.Title = "mtth_years_title";
                e.Desc = "mtth_years_desc";
                e.MeanTimeToHappen.Years = 2;
                e.Option(o => o.Text = "mtth_years_ok");
            });
            Ck2NetRuntime.ApplyPending();
            Check(_eventTimeKind == 1 && _eventTimeDays == 730,
                "years become n*365 days, the parser's own arithmetic");

            _logLines.Clear();
            _lastEventEntry = "";
            _eventTriggeredOnlyCalls = 0;
            _eventTriggeredOnlyValue = -1;
            events.Event(20, e =>
            {
                e.Title = "triggered_false_title";
                e.Desc = "triggered_false_desc";
                e.IsTriggeredOnly = false;
                e.Option(o => o.Text = "triggered_false_ok");
            });
            Ck2NetRuntime.ApplyPending();
            Check(_eventTriggeredOnlyCalls == 1 && _eventTriggeredOnlyValue == 0,
                "a definition that writes is_triggered_only = false reaches the host as 0");

            _lastEventEntry = "";
            _eventTriggeredOnlyCalls = 0;
            _eventTriggeredOnlyValue = -1;
            events.Event(21, e =>
            {
                e.Title = "triggered_true_title";
                e.Desc = "triggered_true_desc";
                e.IsTriggeredOnly = true;
                e.Option(o => o.Text = "triggered_true_ok");
            });
            Ck2NetRuntime.ApplyPending();
            Check(_eventTriggeredOnlyCalls == 1 && _eventTriggeredOnlyValue == 1,
                "a definition that writes is_triggered_only = true reaches the host as 1");

            _lastEventEntry = "";
            _eventTriggeredOnlyCalls = 0;
            _eventTriggeredOnlyValue = -1;
            events.Event(22, e =>
            {
                e.Title = "triggered_unset_title";
                e.Desc = "triggered_unset_desc";
                e.MeanTimeToHappen.Days = 30;
                e.Option(o => o.Text = "triggered_unset_ok");
            });
            Ck2NetRuntime.ApplyPending();
            Check(_eventTriggeredOnlyCalls == 0 && _eventTimeKind == 1 && _eventTimeDays == 30,
                "an MTTH event that never mentions is_triggered_only leaves the derivation to the time block");

            _lastEventEntry = "";
            _eventTriggeredOnlyCalls = 0;
            _eventTriggeredOnlyValue = -1;
            events.Event(23, e =>
            {
                e.Title = "triggered_mtth_title";
                e.Desc = "triggered_mtth_desc";
                e.MeanTimeToHappen.Days = 60;
                e.IsTriggeredOnly = true;
                e.Option(o => o.Text = "triggered_mtth_ok");
            });
            Ck2NetRuntime.ApplyPending();
            Check(_eventTriggeredOnlyCalls == 1 && _eventTriggeredOnlyValue == 1 &&
                      _eventTimeKind == 1 && _eventTimeDays == 60 &&
                      _lastEventEntry == "triggered-only",
                "is_triggered_only = true beside a mean_time_to_happen is the last entry: the time block is still set");
            Check(_logLines.Count == 0,
                "an honoured is_triggered_only writes no line: " + string.Join(" | ", _logLines));

            _logLines.Clear();
            _eventTimeModifierCalls = 0;
            _eventTimeModifierCount = 0;
            _eventTimeModifierFactors.Clear();
            _eventTimeModifierBodies.Clear();
            events.Event(6, e =>
            {
                e.Title = "mtth_modifier_title";
                e.Desc = "mtth_modifier_desc";
                e.MeanTimeToHappen.Days = 30;
                e.MeanTimeToHappenModifier.Add(new EventTimeModifier
                {
                    Factor = 950f,
                    Trigger = me => me.Wealth > 100,
                });
                e.MeanTimeToHappenModifier.Add(new EventTimeModifier { Factor = 2000f });
                e.Option(o => o.Text = "mtth_modifier_ok");
            });
            Ck2NetRuntime.ApplyPending();
            Check(_logLines.Count == 0 && _eventTimeModifierCalls == 1 &&
                      _eventTimeModifierCount == 2,
                "a mean_time_to_happen modifier list is handed to the host as two entries");
            Check(_eventTimeModifierFactors.Count == 2 && _eventTimeModifierFactors[0] == 950 &&
                      _eventTimeModifierFactors[1] == 2000,
                "the factors are the engine's thousandths store (950 = 0.95x)");
            Check(_eventTimeModifierBodies.Count == 2 && _eventTimeModifierBodies[0] &&
                      !_eventTimeModifierBodies[1],
                "the first entry carries its trigger body, the unconditional entry carries none");

            // The same refusal covers the other spelling.
            _logLines.Clear();
            events.Event(7, e =>
            {
                e.Title = "weight_event_title";
                e.Desc = "weight_event_desc";
                e.WeightMultiplier.Years = 1;
                e.Option(o => o.Text = "weight_event_ok");
            });
            Check(_logLines.Count == 1 && _logLines[0].Contains("weight_multiplier"),
                "an event that declares weight_multiplier is refused the same way");

            // The two refusals the namespace route still makes: a handle with no range, and
            // an ordinal outside the ids a block numbers. Neither reaches the host.
            _logLines.Clear();
            int eventCallsBefore = _eventAtCalls;
            _namespaceBase = -1;
            EventNamespace detached = net.Namespace("detached");
            Check(detached.Base == -1 && detached.IsValid,
                "a pending namespace claim reports Base -1 and IsValid true during Configure");
            detached.Event(1, e => e.Title = "detached_event_title");
            Ck2NetRuntime.ApplyPending();
            _namespaceBase = 1000;
            Check(!detached.IsValid && detached.Base == -1 && _logLines.Count == 1 &&
                  _logLines[0].Contains("has no id range"),
                "an event under a namespace whose range failed at apply is refused with one line: " +
                string.Join(" | ", _logLines));

            _logLines.Clear();
            events.Event(100000, e => e.Title = "wide_event_title");
            Check(_logLines.Count == 1 && _logLines[0].Contains("outside the 0..99999"),
                "an ordinal outside the namespace block is refused with one line: " +
                string.Join(" | ", _logLines));
            Check(_eventAtCalls == eventCallsBefore,
                "neither refused event reaches the host's registration entry");

            _accept = true;
            net.Trigger("throws", (Character me) => throw new InvalidOperationException("regtest"));
            Ck2NetRuntime.ApplyPending();
            nint triggerState = _state;
            nint triggerBody = _body;
            byte answered = ((delegate* unmanaged[Cdecl]<nint, nint, nint, byte>)triggerBody)(
                0, 0, triggerState);
            Check(answered == 0, "a throwing trigger answers false and its throw is logged");

            net.Effect("throws_too", (Character me) => throw new InvalidOperationException("regtest"));
            Ck2NetRuntime.ApplyPending();
            nint effectState = _state;
            nint effectBody = _body;
            ((delegate* unmanaged[Cdecl]<nint, nint, nint, void>)effectBody)(0, 0, effectState);
            Check(true, "a throwing effect returns through its thunk");

            _logLines.Clear();
            _accept = true;
            string attributedDecision = net.Decision("attributed_decision", d =>
            {
                d.Potential = me => throw new InvalidOperationException("decision");
            });
            Ck2NetRuntime.ApplyPending();
            Check(attributedDecision == "attributed_decision" && _decisionName == attributedDecision,
                "net.Decision answers the name applied at the host (returned '" + attributedDecision +
                "', host saw '" + _decisionName + "')");
            byte decisionAnswer = ((delegate* unmanaged[Cdecl]<nint, nint, nint, byte>)_decisionBody)(
                FakeCharacter, 0, _decisionState);
            Check(decisionAnswer == 0, "a throwing decision Potential answers false");
            Check(_logLines.Count == 1 &&
                  _logLines[0].Contains("mod 'regtest'") &&
                  _logLines[0].Contains("decision 'attributed_decision'") &&
                  _logLines[0].Contains("slot 'potential'") &&
                  _logLines[0].Contains($"threw at character {FakeCharacterId}"),
                "a decision Potential failure names the mod, the definition, the slot and the scope: " +
                string.Join(" | ", _logLines));

            _logLines.Clear();
            _decisionExtraCalls = 0;
            _decisionExtraSlot = 0;
            _decisionExtraFactor = 0;
            _decisionExtraCount = -1;
            _aiWillDoFactor = 0;
            _aiWillDoCount = -1;
            net.Decision("score_decision", d =>
            {
                d.Potential = me => true;
                d.AiWillDo.Factor = 1.5f;
                d.AiWillDo.Trigger = me => true;
                d.AiWillDo.Modifier.Add(new EventTimeModifier
                {
                    Factor = 750f,
                    Trigger = me => true,
                });
                d.RevokeAllowed = me => false;
            });
            Ck2NetRuntime.ApplyPending();
            Check(_logLines.Count == 0 && _decisionExtraCalls == 2,
                "a decision hands its ai_will_do and revoke_allowed to the host");
            Check(_aiWillDoFactor == 1.5f && _aiWillDoCount == 1,
                "the ai_will_do call carries the 1.5 base factor and one modifier entry");
            Check(_decisionExtraSlot == 2 && _decisionExtraFactor == 0 &&
                      _decisionExtraCount == 0,
                "the second call is the revoke_allowed slot");

            Check(_decisionHighPriorityCalls == 0,
                "decisions without is_high_prio never call SetDecisionHighPriority");
            _logLines.Clear();
            _decisionSection = 0;
            _decisionFromPotential = 0;
            _decisionScopedCalls = 0;
            _decisionFieldCalls = 0;
            _decisionFieldFilter = string.Empty;
            _decisionFieldAiTarget = string.Empty;
            _decisionFieldButton = string.Empty;
            net.Decision("scoped_decision", d =>
            {
                d.Section = DecisionSection.TargettedDecisions;
                d.Filter = "court";
                d.AiTargetFilter = "court";
                d.ButtonName = "study_button";
                d.IsHighPrio = true;
                d.FromPotential = me => me.IsLanded;
                d.ThirdPartyAllow = me => true;
                d.ThirdPartyScore = new DecisionScore { Factor = 2f };
                d.AiAcceptance = new AcceptanceScore { Factor = 3f, YesThreshold = 50 };
            });
            Ck2NetRuntime.ApplyPending();
            Check(_decisionScopedCalls == 1 && _decisionSection == (int)DecisionSection.TargettedDecisions,
                "a decision with a target section takes the scoped entry with that section token");
            Check(_decisionFromPotential != 0,
                "the scoped entry receives the from_potential body, not a bag value");
            Check(_decisionSpecFilter == string.Empty && _decisionSpecThirdPartyFrom == -1 &&
                      _decisionSpecAcceptance == 50,
                "the spec carries the ctor's third_party default and yes_threshold, not the plain filter");
            Check(_decisionFieldCalls == 1 && _decisionFieldName == "scoped_decision" &&
                      _decisionFieldFilter == "court" && _decisionFieldAiTarget == "court" &&
                      _decisionFieldButton == "study_button",
                "SetDecisionFields carries the filter, ai_target_filter and button_name after registration");
            Check(_decisionHighPriorityCalls == 1 && _decisionHighPriorityName == "scoped_decision" &&
                      _decisionHighPriorityValue == 1,
                "SetDecisionHighPriority carries IsHighPrio true after registration");

            net.Decision("plain_priority_off", d => { d.IsHighPrio = false; d.Effect = me => { }; });
            Ck2NetRuntime.ApplyPending();
            Check(_decisionHighPriorityCalls == 2 &&
                      _decisionHighPriorityName == "plain_priority_off" &&
                      _decisionHighPriorityValue == 0,
                "SetDecisionHighPriority carries an explicit IsHighPrio false as 0");

            _logLines.Clear();
            _optionScoreCalls = 0;
            _optionScoreIndex = -1;
            _optionScoreFactor = 0;
            _optionScoreCount = -1;
            events.Event(8, e =>
            {
                e.Title = "attributed_event_title";
                e.Desc = "attributed_event_desc";
                e.Option(o =>
                {
                    o.Text = "attributed_event_ok";
                    o.Effect = me => throw new InvalidOperationException("event");
                    o.AiChance.Factor = 1.5f;
                    o.AiChance.Modifier.Add(new EventTimeModifier { Factor = 500f });
                    o.AiChance.Modifier.Add(new EventTimeModifier { Factor = 2500f });
                });
                e.Option(o =>
                {
                    o.Text = "attributed_event_ok2";
                    o.Effect = me => throw new InvalidOperationException("event two");
                });
            });
            Ck2NetRuntime.ApplyPending();
            Check(_optionScoreCalls == 1 && _optionScoreIndex == 0 &&
                      _optionScoreFactor == 1.5f && _optionScoreCount == 2,
                "an event option's ai_chance reaches the host with its 1.5 base and two entries");
            ((delegate* unmanaged[Cdecl]<nint, nint, nint, void>)_eventOptionBody)(
                FakeCharacter, 0, _eventOptionState);
            Check(_logLines.Count == 1 &&
                  _logLines[0].Contains("mod 'regtest'") &&
                  _logLines[0].Contains("event 'regtest.8'") &&
                  _logLines[0].Contains("slot 'option 1 effect'") &&
                  _logLines[0].Contains($"threw at character {FakeCharacterId}"),
                "an event option failure names the mod, the event, the option slot and the scope: " +
                string.Join(" | ", _logLines));

            _logLines.Clear();
            ((delegate* unmanaged[Cdecl]<nint, nint, nint, void>)_eventSecondOptionBody)(
                FakeCharacter, 0, _eventSecondOptionState);
            Check(_logLines.Count == 1 &&
                  _logLines[0].Contains("event 'regtest.8'") &&
                  _logLines[0].Contains("slot 'option 2 effect'"),
                "the second option is slot 2, so the 1-based index is proved: " +
                string.Join(" | ", _logLines));

            _logLines.Clear();
            _accept = false;
            net.Decision("refused_decision", d =>
            {
                d.Potential = me => throw new InvalidOperationException("refused decision");
            });
            Ck2NetRuntime.ApplyPending();
            nint refusedDecisionState = _decisionState;
            Check(refusedDecisionState != 0 && !Alive(refusedDecisionState) &&
                  !Bodies().Contains(refusedDecisionState),
                "a refused decision releases its state and writes no slot record");
            byte refusedDecisionAnswer =
                ((delegate* unmanaged[Cdecl]<nint, nint, nint, byte>)_decisionBody)(
                    FakeCharacter, 0, refusedDecisionState);
            Check(refusedDecisionAnswer == 0, "the refused decision's thunk still answers false");
            Check(_logLines.Count == 1 &&
                  _logLines[0].StartsWith($"ck2net: body threw at character {FakeCharacterId}") &&
                  !_logLines[0].Contains("slot"),
                "a state with no record falls back to the unattributed line: " +
                string.Join(" | ", _logLines));

            _logLines.Clear();
            events.Event(9, e =>
            {
                e.Title = "refused_event_title";
                e.Desc = "refused_event_desc";
                e.Option(o =>
                {
                    o.Text = "refused_event_ok";
                    o.Effect = me => throw new InvalidOperationException("refused event");
                });
            });
            Ck2NetRuntime.ApplyPending();
            nint refusedEventState = _eventOptionState;
            Check(refusedEventState != 0 && !Alive(refusedEventState) &&
                  !Bodies().Contains(refusedEventState),
                "a refused event releases its state and writes no slot record");
            ((delegate* unmanaged[Cdecl]<nint, nint, nint, void>)_eventOptionBody)(
                FakeCharacter, 0, refusedEventState);
            Check(_logLines.Count == 1 &&
                  _logLines[0].StartsWith($"ck2net: body threw at character {FakeCharacterId}") &&
                  !_logLines[0].Contains("slot"),
                "a refused event's body falls back to the unattributed line: " +
                string.Join(" | ", _logLines));

            _accept = true;
            _logLines.Clear();
            _tooltipCalls = 0;
            _tooltipOptionIndex = -1;
            _tooltipShape = 0;
            _tooltipText = "sentinel";
            net.Decision("tooltip_decision", d =>
            {
                d.Effect = me => { };
                d.EffectTooltip = EffectTooltip.Custom("study_usage");
            });
            Ck2NetRuntime.ApplyPending();
            Check(_tooltipCalls == 1 && _tooltipOptionIndex == -1 && _tooltipShape == 1 &&
                      _tooltipText == "study_usage",
                "a decision's custom_tooltip reaches the host entry with the decision slot and its key: " +
                $"calls {_tooltipCalls}, slot {_tooltipOptionIndex}, shape {_tooltipShape}, key '{_tooltipText}'");
            Check(_logLines.Count == 0,
                "an accepted wrapper writes no line: " + string.Join(" | ", _logLines));

            _tooltipCalls = 0;
            _tooltipOptionIndex = -1;
            _tooltipShape = 0;
            _tooltipText = "sentinel";
            events.Event(10, e =>
            {
                e.Title = "tooltip_event_title";
                e.Desc = "tooltip_event_desc";
                e.Option(o =>
                {
                    o.Text = "tooltip_event_ok";
                    o.Effect = me => { };
                    o.EffectTooltip = EffectTooltip.Hidden;
                });
                e.Option(o =>
                {
                    o.Text = "tooltip_event_ok2";
                    o.Effect = me => { };
                });
            });
            Ck2NetRuntime.ApplyPending();
            Check(_tooltipCalls == 1 && _tooltipOptionIndex == 0 && _tooltipShape == 2 &&
                      _tooltipText == null,
                "an option's hidden_tooltip reaches the host entry with the option index and no key: " +
                $"calls {_tooltipCalls}, slot {_tooltipOptionIndex}, shape {_tooltipShape}, key '{_tooltipText}'");

            // A tooltip-only option is legal script: custom_tooltip = { text = key } with no
            // clause under it. The line is the whole body, so the wrapper must reach the entry.
            _logLines.Clear();
            _tooltipCalls = 0;
            _tooltipOptionIndex = -1;
            _tooltipShape = 0;
            _tooltipText = "sentinel";
            _eventOptionBody = -1;
            _eventOptionState = -1;
            events.Event(11, e =>
            {
                e.Title = "line_only_title";
                e.Desc = "line_only_desc";
                e.Option(o =>
                {
                    o.Text = "poem_no";
                    o.EffectTooltip = EffectTooltip.Custom("poem_no_reg");
                });
            });
            Ck2NetRuntime.ApplyPending();
            Check(_eventOptionBody == 0 && _eventOptionState == 0,
                "the tooltip-only option still registers with no effect body");
            Check(_tooltipCalls == 1 && _tooltipOptionIndex == 0 && _tooltipShape == 1 &&
                      _tooltipText == "poem_no_reg",
                "a custom_tooltip with no effect to wrap reaches the host entry with its key: " +
                $"calls {_tooltipCalls}, slot {_tooltipOptionIndex}, shape {_tooltipShape}, key '{_tooltipText}'");
            Check(_logLines.Count == 0,
                "a tooltip-only option is not dropped and writes no line: " +
                string.Join(" | ", _logLines));

            // A hidden tooltip with no effect is still the option's line: it reaches the entry
            // and the option registers.
            _logLines.Clear();
            _tooltipCalls = 0;
            _tooltipOptionIndex = -1;
            _tooltipShape = 0;
            _tooltipText = "sentinel";
            _eventAtCalls = 0;
            events.Event(12, e =>
            {
                e.Title = "hidden_only_title";
                e.Desc = "hidden_only_desc";
                e.Option(o =>
                {
                    o.Text = "hidden_only_ok";
                    o.EffectTooltip = EffectTooltip.Hidden;
                });
            });
            Ck2NetRuntime.ApplyPending();
            Check(_eventAtCalls == 1 && _tooltipCalls == 1 && _tooltipOptionIndex == 0 &&
                      _tooltipShape == 2 && _tooltipText == null,
                "a hidden tooltip with no effect reaches the host entry with the option index and " +
                $"no key: calls {_tooltipCalls}, slot {_tooltipOptionIndex}, shape {_tooltipShape}, key '{_tooltipText}'");
            Check(_logLines.Count == 0,
                "a hidden tooltip with no effect is not dropped and writes no line: " +
                string.Join(" | ", _logLines));

            // A decision's tooltip with no effect is still its line: it reaches the entry.
            _logLines.Clear();
            _tooltipCalls = 0;
            _tooltipOptionIndex = 1;
            _tooltipShape = 0;
            _tooltipText = "sentinel";
            net.Decision("tooltip_without_effect", d =>
            {
                d.EffectTooltip = EffectTooltip.Hidden;
            });
            Ck2NetRuntime.ApplyPending();
            Check(_tooltipCalls == 1 && _tooltipOptionIndex == -1 && _tooltipShape == 2 &&
                      _tooltipText == null,
                "a decision tooltip with no effect reaches the host entry with the decision slot " +
                $"and no key: calls {_tooltipCalls}, slot {_tooltipOptionIndex}, shape {_tooltipShape}, key '{_tooltipText}'");
            Check(_logLines.Count == 0,
                "a decision tooltip with no effect is not dropped and writes no line: " +
                string.Join(" | ", _logLines));

            _conditionTooltipCalls = 0;
            _conditionTooltipName = string.Empty;
            _conditionTooltipText = "sentinel";
            net.Decision("condition_tooltip_decision", d =>
            {
                d.Allow = me => true;
                d.AllowTooltip = "condition_line_key";
            });
            Ck2NetRuntime.ApplyPending();
            Check(_conditionTooltipCalls == 1 && _conditionTooltipName == "condition_tooltip_decision" &&
                      _conditionTooltipText == "condition_line_key",
                "a decision's AllowTooltip reaches SetDecisionConditionTooltip with its name and key: " +
                $"calls {_conditionTooltipCalls}, name '{_conditionTooltipName}', key '{_conditionTooltipText}'");
            Check(_logLines.Count == 0,
                "an accepted condition tooltip writes no line: " + string.Join(" | ", _logLines));

            _conditionTooltipCalls = 0;
            net.Decision("condition_without_tooltip", d => { d.Allow = me => true; });
            Ck2NetRuntime.ApplyPending();
            Check(_conditionTooltipCalls == 0,
                "a decision without AllowTooltip never calls SetDecisionConditionTooltip");

            _conditionTooltipCalls = 0;
            _logLines.Clear();
            _rejectConditionTooltip = true;
            net.Decision("condition_tooltip_refused", d =>
            {
                d.Allow = me => true;
                d.AllowTooltip = "condition_line_key";
            });
            Ck2NetRuntime.ApplyPending();
            _rejectConditionTooltip = false;
            Check(_conditionTooltipCalls == 1,
                "a refused condition tooltip still makes its one call before the refusal line");
            Check(_logLines.Count == 1 &&
                  _logLines[0].Contains("decision 'condition_tooltip_refused'") &&
                  _logLines[0].Contains("condition tooltip could not be set"),
                "a refused condition tooltip is one warning line naming the decision: " +
                string.Join(" | ", _logLines));

            bool emptyKeyRejected = false;
            try
            {
                _ = new Decision("ignored") { AllowTooltip = string.Empty };
            }
            catch (ArgumentException)
            {
                emptyKeyRejected = true;
            }
            Check(emptyKeyRejected, "an empty AllowTooltip string is refused like a custom tooltip key");
            _logLines.Clear();

            // A composed effect body: the statements reach the host in source order and each
            // wrapper keeps its own child count, so the nested source shape is not flattened.
            _logLines.Clear();
            _statementCalls.Clear();
            _decisionEffectBody = -1;
            _decisionEffectState = -1;
            net.Decision("statement_decision", d =>
            {
                d.EffectBody = body =>
                {
                    body.Do(me => { });
                    body.Custom("study_usage", tooltip =>
                        tooltip.Hidden(hidden => hidden.Do(me => { })));
                };
            });
            Ck2NetRuntime.ApplyPending();
            Check(_statementCalls.Count == 1 &&
                  _statementCalls[0].Name == "statement_decision" &&
                  _statementCalls[0].OptionIndex == -1 &&
                  _statementCalls[0].Nodes.Count == 4,
                "a composed decision body reaches SetEffectStatements with its four nodes in order: " +
                Calls());
            Check(_decisionEffectBody == 0 && _decisionEffectState == 0,
                "a composed decision body sends no single effect clause to RegisterDecision");
            {
                List<StatementNodeRecord> nodes = _statementCalls[0].Nodes;
                Check(nodes[0].Kind == 0 && nodes[0].Children == 0 && nodes[0].HasBody &&
                      nodes[0].TextKey == null,
                    "the first statement is a plain body (set_character_flag)");
                Check(nodes[1].Kind == 1 && nodes[1].Children == 1 && !nodes[1].HasBody &&
                      nodes[1].TextKey == "study_usage",
                    "the second statement is a custom_tooltip holding exactly one child: " + Calls());
                Check(nodes[2].Kind == 2 && nodes[2].Children == 1 && !nodes[2].HasBody &&
                      nodes[2].TextKey == null,
                    "the custom_tooltip's child is a hidden_tooltip holding exactly one child: " + Calls());
                Check(nodes[3].Kind == 0 && nodes[3].Children == 0 && nodes[3].HasBody &&
                      nodes[3].TextKey == null,
                    "the hidden_tooltip's child is the plain fire body");
            }
            Check(_logLines.Count == 0,
                "an accepted composed body writes no line: " + string.Join(" | ", _logLines));

            // Both nest orders on options: custom inside hidden and hidden inside custom.
            _logLines.Clear();
            _statementCalls.Clear();
            _eventAtCalls = 0;
            events.Event(13, e =>
            {
                e.Title = "statement_event_title";
                e.Desc = "statement_event_desc";
                e.Option(o =>
                {
                    o.Text = "custom_inside_hidden";
                    o.EffectBody = body =>
                        body.Hidden(tooltip =>
                            tooltip.Custom("custom_key", inner => inner.Do(me => { })));
                });
                e.Option(o =>
                {
                    o.Text = "hidden_inside_custom";
                    o.EffectBody = body =>
                        body.Custom("outer_key", tooltip =>
                            tooltip.Hidden(inner => inner.Do(me => { })));
                });
            });
            Ck2NetRuntime.ApplyPending();
            Check(_eventAtCalls == 1 && _statementCalls.Count == 2 &&
                  _statementCalls[0].OptionIndex == 0 && _statementCalls[1].OptionIndex == 1 &&
                  _statementCalls[0].Nodes.Count == 3 && _statementCalls[1].Nodes.Count == 3,
                "two composed options each reach SetEffectStatements with their own index and three nodes: " + Calls());
            if (_statementCalls.Count == 2 && _statementCalls[0].Nodes.Count == 3 &&
                _statementCalls[1].Nodes.Count == 3)
            {
                List<StatementNodeRecord> customInsideHidden = _statementCalls[0].Nodes;
                Check(customInsideHidden[0].Kind == 2 && customInsideHidden[0].Children == 1 &&
                      customInsideHidden[1].Kind == 1 && customInsideHidden[1].Children == 1 &&
                      customInsideHidden[1].TextKey == "custom_key" &&
                      customInsideHidden[2].Kind == 0 && customInsideHidden[2].HasBody,
                    "custom inside hidden keeps one child at each wrapper: " + Calls());
                List<StatementNodeRecord> hiddenInsideCustom = _statementCalls[1].Nodes;
                Check(hiddenInsideCustom[0].Kind == 1 && hiddenInsideCustom[0].Children == 1 &&
                      hiddenInsideCustom[0].TextKey == "outer_key" &&
                      hiddenInsideCustom[1].Kind == 2 && hiddenInsideCustom[1].Children == 1 &&
                      hiddenInsideCustom[2].Kind == 0 && hiddenInsideCustom[2].HasBody,
                    "hidden inside custom keeps one child at each wrapper: " + Calls());
            }
            Check(_eventOptionBody == 0 && _eventOptionState == 0,
                "a composed option sends no single effect clause to RegisterEvent");
            Check(_logLines.Count == 0,
                "accepted composed options write no line: " + string.Join(" | ", _logLines));

            // A wrapper over two statements is supported: the host sees a wrapper with two
            // children and both bodies, never a silently flattened statement list.
            _logLines.Clear();
            _statementCalls.Clear();
            net.Decision("two_statement_wrapper", d =>
            {
                d.EffectBody = body =>
                    body.Custom("line", tooltip =>
                    {
                        tooltip.Do(me => { });
                        tooltip.Do(me => { });
                    });
            });
            Ck2NetRuntime.ApplyPending();
            Check(_statementCalls.Count == 1 && _statementCalls[0].Nodes.Count == 3 &&
                  _statementCalls[0].Nodes[0].Kind == 1 &&
                  _statementCalls[0].Nodes[0].Children == 2 &&
                  _statementCalls[0].Nodes[0].TextKey == "line" &&
                  _statementCalls[0].Nodes[1].Kind == 0 && _statementCalls[0].Nodes[1].HasBody &&
                  _statementCalls[0].Nodes[2].Kind == 0 && _statementCalls[0].Nodes[2].HasBody,
                "a custom_tooltip over two statements reaches the host with two children: " + Calls());
            Check(_logLines.Count == 0,
                "a supported two-statement wrapper writes no line: " + string.Join(" | ", _logLines));

            // The whole-effect EffectTooltip property over a two-statement composed body is
            // refused with one line, not flattened onto the first statement.
            _logLines.Clear();
            _statementCalls.Clear();
            _tooltipCalls = 0;
            net.Decision("tooltip_over_two_statements", d =>
            {
                d.EffectBody = body =>
                {
                    body.Do(me => { });
                    body.Do(me => { });
                };
                d.EffectTooltip = EffectTooltip.Custom("line");
            });
            Ck2NetRuntime.ApplyPending();
            Check(_tooltipCalls == 0 && _logLines.Count == 1 &&
                  _logLines[0].Contains("effect tooltip refused") &&
                  _logLines[0].Contains("2 top-level statements"),
                "EffectTooltip over a two-statement composed body is refused with one line: " +
                string.Join(" | ", _logLines));

            // Empty bodies stay legal: no statements, or a line-only wrapper with no child.
            _logLines.Clear();
            _statementCalls.Clear();
            _decisionEffectBody = -1;
            net.Decision("empty_body_decision", d => d.EffectBody = _ => { });
            Ck2NetRuntime.ApplyPending();
            Check(_statementCalls.Count == 0 && _logLines.Count == 0 &&
                  _decisionEffectBody == 0,
                "an empty composed body registers with no statement call and no refusal line");

            _logLines.Clear();
            _statementCalls.Clear();
            net.Decision("line_only_statement", d =>
            {
                d.EffectBody = body => body.Custom("line_only_key", _ => { });
            });
            Ck2NetRuntime.ApplyPending();
            Check(_statementCalls.Count == 1 && _statementCalls[0].Nodes.Count == 1 &&
                  _statementCalls[0].Nodes[0].Kind == 1 &&
                  _statementCalls[0].Nodes[0].Children == 0 &&
                  _statementCalls[0].Nodes[0].TextKey == "line_only_key" &&
                  _logLines.Count == 0,
                "a custom wrapper with no child reaches the host as a line-only wrapper: " + Calls());

            _logLines.Clear();
            _statementCalls.Clear();
            _eventAtCalls = 0;
            events.Event(14, e =>
            {
                e.Title = "empty_option_title";
                e.Desc = "empty_option_desc";
                e.Option(o =>
                {
                    o.Text = "empty_option_ok";
                    o.EffectBody = _ => { };
                });
            });
            Ck2NetRuntime.ApplyPending();
            Check(_eventAtCalls == 1 && _statementCalls.Count == 0 && _logLines.Count == 0,
                "an empty composed option body still registers and writes no line");

            CheckArtifactRegistration(net);
            CheckCouncilVotingRegistration(net);
            CheckObjectiveExecutionRegistration(net);
            CheckTraitRegistration(net);
            CheckContentReference(net);
            CheckJobActionRegistration(net);
            CheckCouncilPositionRegistration(net);
            CheckCbTypeRegistration(net);
            CheckMercenaryRegistration(net);
            CheckGovernmentRegistration(net);
            CheckRetinueSubunitRegistration(net);
            CheckHoldingTypeRegistration(net);
            CheckLawRegistration(net);
            CheckSuccessionVotingRegistration(net);
            CheckBuildingRegistration(net);
            CheckContentPrefill(net);
            CheckContentNames(net);
            CheckDefinedTextRegistration(net);
            CheckActionEventRegistration(net);
        }
        finally
        {
            Ck2NetRuntime.EndMod();
        }
    }

    /// <summary>The modifier provider: validated and queued during Configure, registered at
    /// apply, listed once accepted, its body thunk delivering the block as a contribution; a
    /// refused registration releases its state; a bad id or a null body throws.</summary>
    private static void CheckModifierProvider(ICk2Net net)
    {
        _providerAccept = true;
        _providerCalls = 0;
        _providerId = string.Empty;
        _providerBody = 0;
        _providerState = 0;
        int beforeProvider = Bodies().Count;

        var returned = new ModifierBlock();
        returned["martial"] = 2f;
        returned["monthly_character_prestige"] = -0.05f;
        Character seenCharacter = default;
        bool seenCalled = false;
        string providerId = net.ModifierProvider("catalog", me =>
        {
            seenCharacter = me;
            seenCalled = true;
            return new[] { ("cf_arms_mastery", returned) };
        });
        Check(providerId == "catalog" && _providerCalls == 0 && _providerBody == 0,
            "net.ModifierProvider answers the id and makes no host call during Configure");
        Check(!ProviderListed("regtest", "catalog"),
            "a queued provider is not listed before apply");
        Ck2NetRuntime.ApplyPending();
        Check(_providerCalls == 1 && _providerId == "catalog" && _providerBody != 0 &&
              _providerState != 0,
            "apply hands the id, the body thunk and the state to RegisterModifierProvider");
        Check(Alive(_providerState) && Bodies().Contains(_providerState) &&
              Bodies().Count == beforeProvider + 1,
            "an accepted provider records its state against the mod");
        Check(ProviderListed("regtest", "catalog"),
            "the accepted provider is listed under its mod and id");

        int delivered = CallProviderBody(FakeCharacter);
        Check(delivered == 1 && _delivered.Count == 1,
            "the provider body delivers one contribution for the character (got " + delivered + ")");
        Check(_delivered.Count == 1 && _delivered[0].Name == "cf_arms_mastery",
            "the delivered contribution carries the modifier name");
        bool slotsMatch = _delivered.Count == 1;
        for (int slot = 0; slot < ModifierBlock.SlotCount && slotsMatch; slot += 1)
            slotsMatch = _delivered[0].Milli[slot] == returned.GetMilli(slot);
        Check(slotsMatch && _delivered.Count == 1 && _delivered[0].Milli[ModifierBlock.SlotCount / 2] ==
              returned.GetMilli(ModifierBlock.SlotCount / 2),
            "the delivered contribution carries every slot in slot order");
        Check(seenCalled && seenCharacter.RawPointer == FakeCharacter,
            "the provider body receives the character handle the host passed");

        // A refused registration releases its state and leaves nothing behind.
        _providerAccept = false;
        int beforeRefusedProvider = Bodies().Count;
        net.ModifierProvider("refused_provider", me => new[] { ("cf_other", new ModifierBlock()) });
        Ck2NetRuntime.ApplyPending();
        nint refusedProviderState = _providerState;
        Check(refusedProviderState != 0 && !Alive(refusedProviderState) &&
              Bodies().Count == beforeRefusedProvider,
            "a refused provider registration releases its state and records nothing");
        Check(!ProviderListed("regtest", "refused_provider"),
            "a refused provider is not listed");
        _providerAccept = true;

        // A bad id or a null body throws inside Configure and queues nothing.
        int callsBeforeBad = _providerCalls;
        bool idThrew = false;
        try
        {
            net.ModifierProvider("Catalog", me => new[] { ("cf_other", new ModifierBlock()) });
        }
        catch (ArgumentException)
        {
            idThrew = true;
        }
        Check(idThrew && _providerCalls == callsBeforeBad,
            "a provider id with an upper-case letter throws ArgumentException and queues nothing");
        bool bodyThrew = false;
        try
        {
            net.ModifierProvider("catalog", null!);
        }
        catch (ArgumentNullException)
        {
            bodyThrew = true;
        }
        Check(bodyThrew && _providerCalls == callsBeforeBad,
            "a null provider body throws ArgumentNullException and queues nothing");

        // Same-mod duplicate: the first stands, the second is refused at apply with one line.
        _logLines.Clear();
        _providerCalls = 0;
        int beforeDuplicate = Bodies().Count;
        net.ModifierProvider("catalog", me => new[] { ("cf_second", new ModifierBlock()) });
        Ck2NetRuntime.ApplyPending();
        Check(_providerCalls == 0 && Bodies().Count == beforeDuplicate &&
              _logLines.Count == 1 && _logLines[0].Contains("modifier provider 'catalog'") &&
              _logLines[0].Contains("already registered a provider under that id"),
            "a same-mod duplicate provider id is refused at apply without a host call: " +
            string.Join(" | ", _logLines));

        // A body that answers nothing, a null list and an entry with no block all deliver nothing.
        net.ModifierProvider("empty_provider", me => Array.Empty<(string Name, ModifierBlock Block)>());
        Ck2NetRuntime.ApplyPending();
        Check(_providerId == "empty_provider" && CallProviderBody(FakeCharacter) == 0,
            "a provider answering no contribution delivers none");
        net.ModifierProvider("null_provider", me => null!);
        Ck2NetRuntime.ApplyPending();
        Check(_providerId == "null_provider" && CallProviderBody(FakeCharacter) == 0 &&
              Bodies().Contains(_providerState),
            "a provider body answering a null list delivers nothing");
        _logLines.Clear();
        net.ModifierProvider("blank_provider", me => new (string Name, ModifierBlock Block)[]
        {
            ("", new ModifierBlock()),
            ("cf_kept", null!),
            ("cf_ok", new ModifierBlock()),
        });
        Ck2NetRuntime.ApplyPending();
        int kept = CallProviderBody(FakeCharacter);
        Check(kept == 1 && _delivered.Count == 1 && _delivered[0].Name == "cf_ok" &&
              _logLines.Count == 1 && _logLines[0].Contains("blank_provider"),
            "an entry with no name or no block is skipped with one line and the rest are delivered");
    }

    private static void InConfigure(string modId, Action<ICk2Net> body)
    {
        Ck2NetRuntime.BeginMod(modId);
        try
        {
            body(Ck2NetRuntime.Registry);
            Ck2NetRuntime.ApplyPending();
        }
        finally
        {
            Ck2NetRuntime.EndMod();
        }
    }

    /// <summary>The two-phase contract: Configure records without touching the host table and
    /// apply populates it; a rejected Configure leaves nothing behind; pending queries answer
    /// from the queue; FIFO ordering holds across kinds.</summary>
    private static void CheckTwoPhaseContract()
    {
        // A1: every deferred kind records during Configure and applies only after it returns.
        _accept = true;
        _hasScoreValueAnswer = 1;
        _scoreValueAccept = true;
        _tableCalls.Clear();
        _logLines.Clear();
        _namespaceBase = 1000;
        _namespaceCalls = 0;
        _eventAtCalls = 0;
        _decisionName = string.Empty;
        _eventAtName = string.Empty;
        _registeredName = string.Empty;
        _scoreValueName = string.Empty;
        _scoreValueCalls = 0;
        _providerId = string.Empty;
        _providerCalls = 0;
        _actionEventCalls = 0;
        _actionEventName = string.Empty;
        _actionEventEventName = string.Empty;
        int bodiesBefore = Bodies().Count;
        Ck2NetRuntime.BeginMod("regtest_phase");
        try
        {
            ICk2Net net = Ck2NetRuntime.Registry;
            net.Trigger("phase_trigger", (Character me) => true);
            net.Effect("phase_effect", (Character me) => { });
            net.OverrideTrigger("is_landed", (Character me) => false);
            net.WrapEffect("add_trait", (Character me, Action original) => original());
            net.ScoreValue("phase_score", v => v.Multiply = me => 2.0);
            net.ModifierProvider("phase_provider",
                me => Array.Empty<(string Name, ModifierBlock Block)>());
            net.OnAction(OnActionKind.OnBirth, (ActionContext ctx) => { });
            net.AddActionEvent("on_birth", "phase_ns.1");
            net.Decision("phase_decision", d => d.Potential = me => true);
            EventNamespace phaseNs = net.Namespace("phase_ns");
            phaseNs.Event(1, e => e.Title = "phase_event_title");
            Check(_tableCalls.Count == 0,
                "during Configure no host registration entry is called (saw " +
                string.Join(",", _tableCalls) + ")");
            Check(Bodies().Count == bodiesBefore,
                "during Configure Bodies holds no deferred body state");
            Check(phaseNs.Base == -1 && phaseNs.IsValid,
                "a pending namespace claim reports Base -1 and IsValid true during Configure");
            Check(_namespaceCalls == 0 && _eventAtCalls == 0 && _decisionName.Length == 0 &&
                  _registeredName.Length == 0 && _scoreValueName.Length == 0 &&
                  _providerCalls == 0 && _providerId.Length == 0,
                "during Configure the fake table saw no namespace, event, decision, action, score value or provider");
            Ck2NetRuntime.ApplyPending();
            string applied = string.Join(",", _tableCalls);
            Check(applied ==
                  "trigger,effect,override,override,score_value,modifier_provider,action,add_action_event,decision,namespace,event:phase_ns.1",
                "after Configure returns every deferred kind reached the host table in FIFO order: " +
                applied);
            Check(Bodies().Count > bodiesBefore,
                "after apply the accepted body states are recorded in Bodies");
            Check(phaseNs.Base == 1000 && phaseNs.IsValid,
                "after apply the namespace handle carries the range base (got " + phaseNs.Base + ")");
            Check(_decisionName == "phase_decision" && _eventAtName == "phase_ns.1" &&
                  _scoreValueName == "phase_score" && _actionEventEventName == "phase_ns.1" &&
                  _providerId == "phase_provider",
                "after apply the host saw the decision, the event, the score value, the provider and the action event");
        }
        finally
        {
            Ck2NetRuntime.EndMod();
        }

        // A2: a rejected Configure leaves nothing applied and frees everything it held.
        _accept = true;
        _hasScoreValueAnswer = 0;
        _tableCalls.Clear();
        _logLines.Clear();
        int bodiesBeforeReject = Bodies().Count;
        Ck2NetRuntime.BeginMod("regtest_reject");
        try
        {
            ICk2Net net = Ck2NetRuntime.Registry;
            net.Trigger("reject_trigger", (Character me) => true);
            net.Decision("reject_decision", d => d.EffectBody = body => body.Do(me => { }));
            EventNamespace rejectedNs = net.Namespace("reject_ns");
            net.Trait("reject_trait", t =>
            {
                t.Order = 1;
                t.Potential = me => true;
            });
            List<nint> pendingStates = PendingStates("regtest_reject");
            List<nint> ownedBodies = BodiesOwnedBy("regtest_reject");
            Check(pendingStates.Count >= 2 && pendingStates.TrueForAll(Alive),
                "the queued body and compiled statement states are alive before rejection (got " +
                pendingStates.Count + ")");
            Check(ownedBodies.Count >= 1 && ownedBodies.TrueForAll(Alive),
                "the content clause state is recorded in Bodies during Configure (got " +
                ownedBodies.Count + ")");
            Check(_tableCalls.Count == 0 && rejectedNs.Base == -1 && rejectedNs.IsValid,
                "the rejected Configure reached no host entry and its namespace claim is pending");
            Ck2NetRuntime.DiscardPending("regtest_reject");
            Check(_tableCalls.Count == 0,
                "DiscardPending leaves the host table untouched");
            Check(pendingStates.TrueForAll(state => !Alive(state)),
                "DiscardPending frees every GCHandle held by the pending operations");
            Check(ownedBodies.TrueForAll(state => !Alive(state)),
                "DiscardPending frees every content body state recorded in Bodies");
            Check(BodiesOwnedBy("regtest_reject").Count == 0 &&
                  Bodies().Count == bodiesBeforeReject,
                "DiscardPending removes the mod's Bodies entries");
            Check(rejectedNs.Base == -1 && !rejectedNs.IsValid,
                "DiscardPending invalidates the pending namespace handle");
            Check(PendingStates("regtest_reject").Count == 0,
                "DiscardPending drops the mod's queued operations");
        }
        finally
        {
            Ck2NetRuntime.EndMod();
        }

        _tableCalls.Clear();
        _logLines.Clear();
        _decisionName = string.Empty;
        _eventAtName = string.Empty;
        EventNamespace recovered = null!;
        InConfigure("regtest_recovered", net =>
        {
            net.Decision("reject_decision", d => d.Potential = me => true);
            recovered = net.Namespace("reject_ns");
            recovered.Event(1, e => e.Title = "recovered_event_title");
        });
        Check(_decisionName == "reject_decision" && _eventAtName == "reject_ns.1" &&
              recovered.Base == 1000 && recovered.IsValid && _logLines.Count == 0,
            "a later mod can register the decision and namespace a rejected Configure claimed");

        // A3: pending-aware queries and FIFO duplicate decisions.
        _accept = true;
        _scoreValueAccept = true;
        _hasScoreValueAnswer = 0;
        _hasScoreValueCalls = 0;
        _scoreValueCalls = 0;
        _namespaceCalls = 0;
        _eventAtCalls = 0;
        _logLines.Clear();
        _tableCalls.Clear();
        Ck2NetRuntime.BeginMod("regtest_pending");
        try
        {
            ICk2Net net = Ck2NetRuntime.Registry;
            net.ScoreValue("pending_define", v => v.Multiply = me => 1.0);
            Check(_scoreValueCalls == 0 && _hasScoreValueCalls == 1,
                "a queued mode-5 define has made no host registration call yet");
            int callsBeforeProbe = _hasScoreValueCalls;
            Check(net.HasScoreValue("pending_define") && _hasScoreValueCalls == callsBeforeProbe,
                "HasScoreValue answers a pending mode-5 define without a host call");
            net.ScoreValue("pending_absent", v => v.Add = me => 1.0);
            Check(!net.HasScoreValue("pending_absent") && _hasScoreValueAnswer == 0 &&
                  _hasScoreValueCalls > callsBeforeProbe,
                "a queued mode-1 Add on a missing name does not make HasScoreValue true");
            EventNamespace pendingNs = net.Namespace("pending_ns");
            EventNamespace pendingAgain = net.Namespace("pending_ns");
            Check(ReferenceEquals(pendingNs, pendingAgain) && pendingNs.Base == -1 &&
                  pendingNs.IsValid,
                "a second same-mod Namespace returns the same pending handle, Base -1 and IsValid true");
            Check(_tableCalls.Count == 0 && _namespaceCalls == 0,
                "the pending scan has called no host entry yet");
            net.Decision("pending_dup", d => d.Potential = me => true);
            net.Decision("pending_dup", d => d.Potential = me => true);
            Check(_logLines.Count == 0 && _tableCalls.Count == 0,
                "same-mod duplicate decisions queue FIFO without a record-time refusal");
            Ck2NetRuntime.ApplyPending();
            Check(_tableCalls.Count == 4 && _tableCalls[0] == "score_value" &&
                  _tableCalls[1] == "score_value" && _tableCalls[2] == "namespace" &&
                  _tableCalls[3] == "decision",
                "apply runs the pending defines, namespace and the first decision; the duplicate is refused before the host call: " +
                string.Join(",", _tableCalls));
            Check(pendingNs.Base == 1000 && pendingNs.IsValid,
                "after apply the pending namespace handle carries the range base");
            Check(_logLines.Count == 1 &&
                  _logLines[0].Contains("decision 'pending_dup'") &&
                  _logLines[0].Contains("already defined by mod 'regtest_pending'"),
                "the second same-mod decision is refused at apply naming the first mod: " +
                string.Join(" | ", _logLines));
            _hasScoreValueAnswer = 1;
            int probeCalls = _hasScoreValueCalls;
            Check(net.HasScoreValue("pending_define") && _hasScoreValueCalls == probeCalls + 1,
                "after apply pending score names are cleared and HasScoreValue asks the host");
        }
        finally
        {
            Ck2NetRuntime.EndMod();
        }

        EventNamespace owned = null!;
        InConfigure("regtest_owner", net => { owned = net.Namespace("owned_ns"); });
        Check(owned.Base == 1000 && owned.IsValid, "the owning mod's namespace applied");
        _tableCalls.Clear();
        _logLines.Clear();
        Ck2NetRuntime.BeginMod("regtest_foreign");
        try
        {
            ICk2Net net = Ck2NetRuntime.Registry;
            EventNamespace foreign = net.Namespace("owned_ns");
            Check(!foreign.IsValid && foreign.Base == -1 && _logLines.Count == 1 &&
                  _logLines[0].Contains("already declared by mod 'regtest_owner'"),
                "a second mod's Namespace on an owned name is refused naming the marker mod id: " +
                string.Join(" | ", _logLines));
            int eventsBefore = _eventAtCalls;
            _logLines.Clear();
            foreign.Event(1, e => e.Title = "foreign_event_title");
            Check(_logLines.Count == 1 && _logLines[0].Contains("has no id range") &&
                  _eventAtCalls == eventsBefore,
                "an event on a refused namespace handle is refused with the no-range line: " +
                string.Join(" | ", _logLines));
            Ck2NetRuntime.ApplyPending();
            Check(_tableCalls.Count == 0,
                "the refused namespace and its event queued nothing");
        }
        finally
        {
            Ck2NetRuntime.EndMod();
        }

        _logLines.Clear();
        int eventCallsBeforeForeign = _eventAtCalls;
        Ck2NetRuntime.BeginMod("regtest_foreign2");
        try
        {
            owned.Event(1, e => e.Title = "foreign_owned_event_title");
            Check(_logLines.Count == 1 &&
                  _logLines[0].Contains("event 'owned_ns.1' (mod 'regtest_foreign2') refused") &&
                  _logLines[0].Contains("was not declared by this mod"),
                "a foreign mod's Event on another mod's applied handle is refused with the owner line: " +
                string.Join(" | ", _logLines));
            Ck2NetRuntime.ApplyPending();
            Check(_eventAtCalls == eventCallsBeforeForeign,
                "the owned event is not queued from the foreign mod");
        }
        finally
        {
            Ck2NetRuntime.EndMod();
        }

        // A4: Namespace -> Event -> AddActionEvent apply in FIFO order.
        _tableCalls.Clear();
        _logLines.Clear();
        _actionEventCalls = 0;
        _actionEventName = string.Empty;
        _actionEventEventName = string.Empty;
        InConfigure("regtest_order", net =>
        {
            EventNamespace orderNs = net.Namespace("order_ns");
            orderNs.Event(1, e => e.Title = "order_event_title");
            net.AddActionEvent("on_birth", "order_ns.1");
        });
        Check(_tableCalls.Count == 3 && _tableCalls[0] == "namespace" &&
              _tableCalls[1] == "event:order_ns.1" && _tableCalls[2] == "add_action_event",
            "queued Namespace -> Event -> AddActionEvent applies in that FIFO order: " +
            string.Join(",", _tableCalls));
        Check(_actionEventCalls == 1 && _actionEventName == "on_birth" &&
              _actionEventEventName == "order_ns.1",
            "the AddActionEvent op resolves its names at apply");
    }

    private static readonly FieldInfo PendingField = typeof(Ck2NetRuntime).GetField(
        "Pending", BindingFlags.NonPublic | BindingFlags.Static)!;

    private static List<nint> PendingStates(string modId)
    {
        var states = new List<nint>();
        if (PendingField.GetValue(null) is not IEnumerable pending)
            return states;
        foreach (object? op in pending)
        {
            if (op == null)
                continue;
            Type type = op.GetType();
            PropertyInfo? modProperty = type.GetProperty("ModId",
                BindingFlags.NonPublic | BindingFlags.Public | BindingFlags.Instance);
            if (modProperty?.GetValue(op) is string owner && owner != modId)
                continue;
            PropertyInfo? stateProperty = type.GetProperty("State",
                BindingFlags.NonPublic | BindingFlags.Public | BindingFlags.Instance);
            if (stateProperty?.GetValue(op) is nint state && state != 0)
                states.Add(state);
            PropertyInfo? planProperty = type.GetProperty("StatementPlan",
                BindingFlags.NonPublic | BindingFlags.Public | BindingFlags.Instance);
            object? plan = planProperty?.GetValue(op);
            if (plan != null)
                AddPlanStates(plan, states);
            PropertyInfo? plansProperty = type.GetProperty("StatementPlans",
                BindingFlags.NonPublic | BindingFlags.Public | BindingFlags.Instance);
            if (plansProperty?.GetValue(op) is Array plans)
            {
                foreach (object? item in plans)
                {
                    if (item != null)
                        AddPlanStates(item, states);
                }
            }
        }
        return states;
    }

    private static void AddPlanStates(object plan, List<nint> states)
    {
        FieldInfo? statesField = plan.GetType().GetField("_states",
            BindingFlags.NonPublic | BindingFlags.Instance);
        if (statesField?.GetValue(plan) is not IEnumerable entries)
            return;
        foreach (object? entry in entries)
        {
            if (entry is nint state && state != 0)
                states.Add(state);
        }
    }

    private static List<nint> BodiesOwnedBy(string modId)
    {
        var owned = new List<nint>();
        foreach (DictionaryEntry entry in Bodies())
        {
            if (entry.Key is not nint state || entry.Value == null)
                continue;
            PropertyInfo? modProperty = entry.Value.GetType().GetProperty("ModId",
                BindingFlags.NonPublic | BindingFlags.Public | BindingFlags.Instance);
            if (modProperty?.GetValue(entry.Value) is string owner && owner == modId)
                owned.Add(state);
        }
        return owned;
    }

    /// <summary>ModPath inside Configure: the sample mod root holding descriptor.mod, a file
    /// under it reads, the root above ck2se\net resolves the same, and the root stays answered
    /// after Configure returns.</summary>
    private static void CheckModPath()
    {
        _accept = true;
        _logLines.Clear();
        string? sampleAssembly = FindHearthlightAssembly();
        if (sampleAssembly == null)
        {
            Check(false, "the Hearthlight sample assembly is built for the ModPath check");
            return;
        }

        string sampleRoot = Path.GetDirectoryName(sampleAssembly)!;
        string expectedRoot = Path.GetFullPath(sampleRoot);
        Check(File.Exists(Path.Combine(expectedRoot, "descriptor.mod")) &&
              File.Exists(Path.Combine(expectedRoot, "docs", "guide.md")),
            "the sample output is a mod root holding descriptor.mod and docs/guide.md");

        int result = ModLoader.LoadFolder(sampleRoot);
        Check(result == 0, $"the Hearthlight sample configures from its mod root (result {result})");

        string? line = null;
        foreach (string candidate in _logLines)
        {
            if (candidate.StartsWith("hearthlight: mod path ", StringComparison.Ordinal))
                line = candidate;
        }
        Check(line != null &&
              line.StartsWith("hearthlight: mod path " + expectedRoot + ";",
                  StringComparison.OrdinalIgnoreCase),
            "ModPath inside Configure is the mod root holding descriptor.mod: " +
            (line ?? string.Join(" | ", _logLines)));
        string expectedGuide = File.ReadAllText(Path.Combine(expectedRoot, "docs", "guide.md")).Trim();
        Check(line != null && line.EndsWith("; guide " + expectedGuide, StringComparison.Ordinal),
            "a file under ModPath reads during Configure: " + (line ?? "(no line)"));
        // By contract the shared registry answers the last-configured mod's root after Configure;
        // a second LoadFolder would replace this value, so this is not a per-mod guarantee.
        Check(Ck2NetRuntime.Registry.ModPath == expectedRoot,
            "ModPath still answers the mod root after Configure returns (got '" +
            Ck2NetRuntime.Registry.ModPath + "')");

        string stripped = Path.Combine(expectedRoot, "ck2se", "net");
        Check(string.Equals(ModLoader.ResolveRoot(stripped), expectedRoot,
                  StringComparison.OrdinalIgnoreCase) &&
              string.Equals(ModLoader.ResolveRoot(expectedRoot), expectedRoot,
                  StringComparison.OrdinalIgnoreCase),
            "ResolveRoot strips ck2se\\net and keeps a bare folder as its own root");
    }

    private static string? FindHearthlightAssembly()
    {
        string? repoRoot = null;
        for (DirectoryInfo? dir = new(AppContext.BaseDirectory); dir != null; dir = dir.Parent)
        {
            if (File.Exists(Path.Combine(dir.FullName, "samples", "Hearthlight", "Hearthlight.csproj")))
            {
                repoRoot = dir.FullName;
                break;
            }
        }
        if (repoRoot == null)
            return null;

        string config = new DirectoryInfo(Path.TrimEndingDirectorySeparator(AppContext.BaseDirectory))
            .Parent?.Name ?? "Release";
        foreach (string candidate in new[] { config, "Release", "Debug" })
        {
            string path = Path.Combine(repoRoot, "samples", "Hearthlight", "bin", candidate, "net10.0",
                "Hearthlight.dll");
            if (File.Exists(path))
                return path;
        }
        return null;
    }

    /// <summary>The trait content path: Order, enum/string/modifier fields reach DeclareContent and
    /// Potential goes to the definition clause seam in Attach mode; a refused declaration emits no
    /// clause call.</summary>
    private static void CheckTraitRegistration(ICk2Net net)
    {
        _accept = true;
        _declaredFields.Clear();
        _declaredCalls = 0;
        _definitionClauseCalls = 0;
        _definitionClauseKind = "";
        _definitionClauseMod = "";
        _definitionClauseName = "";
        _definitionClauseField = "";
        _definitionClauseMode = -1;
        string traitName = net.Trait("probe_trait", t =>
        {
            t.Order = 100;
            t.Personality = true;
            t.Attribute = TraitAttribute.Martial;
            t.Modifiers.Martial = 1f;
            t.Opposites = new[] { "craven" };
            t.Potential = me => me.IsLanded;
        });
        Check(traitName == "probe_trait" && _declaredCalls == 1 &&
              _declaredKind == "trait" && _declaredMod == "regtest" &&
              _declaredName == "probe_trait",
            "net.Trait answers the name and files the trait declaration with DeclareContent");
        Check(_declaredHasOrder == 1 && _declaredOrder == 100,
            "trait is saved by ordinal, so the required Order reaches the host");
        Check(CapturedInt("personality") == 1 &&
              CapturedFieldType("personality") == ValueTypeBool,
            "Trait.Personality reaches the host as a bool under personality");
        Check(CapturedInt("attribute") == (int)TraitAttribute.Martial,
            "Trait.Attribute reaches the host as the enum's integer");
        Check(CapturedFieldType("martial") == ValueTypeFloat &&
              BitConverter.Int32BitsToSingle((int)CapturedInt("martial")) == 1f,
            "Trait.Modifiers.Martial reaches the host as a Float under the script key martial");
        Check(CapturedFieldType("opposites") == ValueTypeStringList,
            "Trait.Opposites reaches the host as a StringList under opposites");
        Check(_definitionClauseCalls == 1 && _definitionClauseKind == "trait" &&
              _definitionClauseName == "probe_trait" &&
              _definitionClauseField == "potential" &&
              _definitionClauseMode == (int)ClauseInstall.Attach,
            "Trait.Potential goes to SetDefinitionClause for trait/potential in Attach mode");

        _declaredCalls = 0;
        _definitionClauseCalls = 0;
        _declaredFields.Clear();
        net.Trait("probe_trait_two", t => { t.Order = 101; });
        Check(_declaredCalls == 1 && _declaredFields.Count == 0 &&
              _definitionClauseCalls == 0,
            "a trait without Potential sends only DeclareContent");

        _accept = false;
        _declaredCalls = 0;
        _definitionClauseCalls = 0;
        _declaredFields.Clear();
        net.Trait("refused_trait", t =>
        {
            t.Order = 102;
            t.Potential = me => true;
        });
        Check(_declaredCalls == 1 && _definitionClauseCalls == 0,
            "a refused Trait declaration emits no SetDefinitionClause call");
        _accept = true;
        _logLines.Clear();
    }

    /// <summary>A content reference exists before its declaration: Id -1 and IsValid false through
    /// Configure, the engine id after the content window; it works in Character.HasTrait and
    /// inside an immediately-run event builder, and a refused declaration leaves it unresolved.</summary>
    private static void CheckContentReference(ICk2Net net)
    {
        _accept = true;
        _declaredFields.Clear();
        _declaredCalls = 0;
        _declaredKind = string.Empty;
        _declaredName = string.Empty;
        _declaredOrder = 0;
        _declaredHasOrder = 0;
        _contentLookupCalls = 0;
        _contentLookupKind = string.Empty;
        _contentLookupName = string.Empty;
        _contentLookupStatus = 0;
        _contentLookupId = -1;
        _logLines.Clear();

        Check(StaticTraitRef.Kind == "trait" && StaticTraitRef.Name == "static_ref_trait" &&
              (string)StaticTraitRef == "static_ref_trait" &&
              StaticTraitRef.ToString() == "static_ref_trait",
            "a static readonly TraitRef exists before Configure with its kind and name");
        _contentLookupCalls = 0;
        int beforeId = StaticTraitRef.Id;
        bool beforeValid = StaticTraitRef.IsValid;
        Check(beforeId == -1 && !beforeValid && _contentLookupCalls >= 2 &&
              _contentLookupKind == "trait" && _contentLookupName == "static_ref_trait",
            "during Configure a content reference answers Id -1 and IsValid false");

        string declared = net.Trait(StaticTraitRef, t =>
        {
            t.Order = 120;
            t.Opposites!.Add(StaticOppositeTraitRef);
        });
        Check(declared == "static_ref_trait" && _declaredCalls == 1 &&
              _declaredKind == "trait" && _declaredName == "static_ref_trait" &&
              _declaredHasOrder == 1 && _declaredOrder == 120,
            "net.Trait accepts a TraitRef and files its name as the declaration");
        CapturedField opposites = CapturedFieldNamed("opposites");
        Check(opposites.Type == ValueTypeStringList &&
              opposites.Items is { Length: 1 } oppositeItems &&
              oppositeItems[0] == "static_opposite_trait",
            "Trait.Opposites.Add accepts a TraitRef and records its name");

        net.Trait(StaticOppositeTraitRef, t => { t.Order = 121; });
        Check(_declaredCalls == 2 && _declaredKind == "trait" &&
              _declaredName == "static_opposite_trait",
            "the trait an objective lists is declared through its own TraitRef in the same Configure");

        _declaredFields.Clear();
        _declaredCalls = 0;
        _declaredName = string.Empty;
        string objectiveDeclared = net.Objective("reference_objective", o =>
        {
            o.Order = 130;
            o.PotentialTraits.Add(StaticTraitRef);
            o.GoodTraits.Add(StaticOppositeTraitRef);
            o.BadTraits.Add(ImmediateEventTraitRef);
        });
        CapturedField potential = CapturedFieldNamed("potential_traits");
        CapturedField good = CapturedFieldNamed("good_traits");
        CapturedField bad = CapturedFieldNamed("bad_traits");
        Check(objectiveDeclared == "reference_objective" && _declaredCalls == 1 &&
              potential.Items is { Length: 1 } potentialItems &&
              potentialItems[0] == "static_ref_trait" &&
              good.Items is { Length: 1 } goodItems &&
              goodItems[0] == "static_opposite_trait" &&
              bad.Items is { Length: 1 } badItems &&
              badItems[0] == "immediate_event_trait",
            "Objective.PotentialTraits, GoodTraits and BadTraits accept TraitRefs and record their names");

        _contentLookupStatus = 1;
        _contentLookupId = 7;
        Check(StaticTraitRef.Id == 7 && StaticTraitRef.IsValid,
            "after the content window the reference answers the trait's ordinal and IsValid true");

        _hasTraitIdCalls = 0;
        _hasTraitIdValue = -1;
        _hasTraitIdCharacter = 0;
        _hasTraitIdAnswer = 1;
        var character = new Character(new Scope(FakeCharacter, ScopeKind.Character, FakeCharacterId));
        Check(character.HasTrait(StaticTraitRef) && _hasTraitIdCalls == 1 &&
              _hasTraitIdValue == 7 && _hasTraitIdCharacter == FakeCharacter,
            "Character.HasTrait(ContentRef) scans the trait vector by the reference's resolved id");
        _hasTraitIdAnswer = 0;
        Check(!character.HasTrait(StaticTraitRef) && _hasTraitIdCalls == 2 &&
              _hasTraitIdValue == 7,
            "Character.HasTrait(ContentRef) answers the trait vector scan result");
        _hasTraitIdAnswer = 1;

        _invalidateCalls = 0;
        _invalidateCharacter = 0;
        _invalidateAnswer = 1;
        Check(character.InvalidateModifiers() && _invalidateCalls == 1 &&
              _invalidateCharacter == FakeCharacter,
            "Character.InvalidateModifiers hands the handle to the host entry and answers its byte");
        _invalidateAnswer = 0;
        Check(!character.InvalidateModifiers() && _invalidateCalls == 2 &&
              _invalidateCharacter == FakeCharacter,
            "Character.InvalidateModifiers answers false when the host refuses the request");
        _invalidateAnswer = 1;

        _contentLookupStatus = 0;
        _contentLookupId = -1;
        bool capturedBeforeWindow = false;
        TraitRef? captured = null;
        string capturedTitle = string.Empty;
        EventNamespace referenceEvents = net.Namespace("refns");
        referenceEvents.Event(3, e =>
        {
            captured = ImmediateEventTraitRef;
            capturedTitle = ImmediateEventTraitRef;
            capturedBeforeWindow = ImmediateEventTraitRef.Id == -1 &&
                !ImmediateEventTraitRef.IsValid;
        });
        Ck2NetRuntime.ApplyPending();
        Check(captured == ImmediateEventTraitRef && capturedTitle == "immediate_event_trait" &&
              capturedBeforeWindow,
            "an immediately-run event builder lambda uses a content reference before its " +
            "declaration: not null, name known, id still -1");
        _declaredCalls = 0;
        _declaredName = string.Empty;
        string immediateDeclared = net.Trait(ImmediateEventTraitRef, t => { t.Order = 121; });
        Check(immediateDeclared == "immediate_event_trait" && _declaredCalls == 1 &&
              _declaredName == "immediate_event_trait",
            "the trait is declared after the immediate event builder ran");
        _contentLookupStatus = 1;
        _contentLookupId = 9;
        Check(captured != null && captured.IsValid && captured.Id == 9,
            "the trait declared after the immediate builder resolves its reference after the window");

        var refusedRef = new TraitRef("refused_ref_trait");
        _accept = false;
        _declaredCalls = 0;
        _contentLookupCalls = 0;
        _logLines.Clear();
        net.Trait(refusedRef, t => { t.Order = 122; });
        _accept = true;
        Check(_declaredCalls == 1 && _contentLookupCalls == 0,
            "a refused declaration reaches DeclareContent without resolving the reference during Configure");
        _contentLookupStatus = 2;
        _contentLookupId = -1;
        int first = refusedRef.Id;
        bool valid = refusedRef.IsValid;
        int second = refusedRef.Id;
        Check(first == -1 && !valid && second == -1 && _logLines.Count == 1 &&
              _logLines[0].Contains("refused_ref_trait") && _logLines[0].Contains("trait"),
            "a refused declaration leaves the reference unresolved with one log line: " +
            string.Join(" | ", _logLines));

        _contentLookupStatus = 0;
        _contentLookupId = -1;
        _logLines.Clear();
    }

    /// <summary>The job_action content path: enum/scalar/string fields, the embedded modifier
    /// block, the event list, and Trigger/Potential through DefinitionClause in Replace mode;
    /// a refused declaration emits no clause call.</summary>
    private static void CheckJobActionRegistration(ICk2Net net)
    {
        _accept = true;
        _declaredFields.Clear();
        _declaredCalls = 0;
        _definitionClauseCalls = 0;
        _definitionClauseKind = "";
        _definitionClauseMod = "";
        _definitionClauseName = "";
        _definitionClauseField = "";
        _definitionClauseMode = -1;
        string actionName = net.JobAction("probe_action", a =>
        {
            a.Attribute = JobAttribute.Martial;
            a.AttributeCap = 99;
            a.Offmap = true;
            a.LiegeModifier = "probe_event_modifier";
            a.Events.Add("910.1");
            a.Modifiers.Martial = 1f;
            a.Trigger = me => me.IsLanded;
        });
        Check(actionName == "probe_action" && _declaredCalls == 1 &&
              _declaredKind == "job_action" && _declaredMod == "regtest" &&
              _declaredName == "probe_action",
            "net.JobAction answers the name and files the job_action declaration with DeclareContent");
        Check(CapturedInt("attribute") == (int)JobAttribute.Martial &&
              CapturedFieldType("attribute") == ValueTypeInt32,
            "JobAction.Attribute reaches the host as the enum's integer");
        Check(CapturedInt("attribute_cap") == 99 && CapturedInt("offmap") == 1 &&
              CapturedFieldType("offmap") == ValueTypeBool,
            "JobAction.AttributeCap and Offmap reach the host as their scalar types");
        Check(CapturedFieldNamed("liege_modifier").Type == ValueTypeString &&
              CapturedFieldNamed("liege_modifier").Text == "probe_event_modifier",
            "JobAction.LiegeModifier reaches the host as the event-modifier name string");
        Check(CapturedFieldNamed("events").Type == ValueTypeStringList &&
              CapturedFieldNamed("events").Items is { Length: 1 } events && events[0] == "910.1",
            "JobAction.Events reaches the host as a StringList under events");
        Check(CapturedFieldType("martial") == ValueTypeFloat &&
              BitConverter.Int32BitsToSingle((int)CapturedInt("martial")) == 1f,
            "JobAction.Modifiers.Martial reaches the host as a Float under martial");
        Check(_definitionClauseCalls == 1 && _definitionClauseKind == "job_action" &&
              _definitionClauseName == "probe_action" &&
              _definitionClauseField == "trigger" &&
              _definitionClauseMode == (int)ClauseInstall.Replace,
            "JobAction.Trigger goes to SetDefinitionClause for job_action/trigger in Replace mode");

        _declaredCalls = 0;
        _definitionClauseCalls = 0;
        _declaredFields.Clear();
        net.JobAction("probe_action_potential", a => { a.Potential = me => me.IsLanded; });
        Check(_declaredCalls == 1 && _definitionClauseCalls == 1 &&
              _definitionClauseField == "potential" &&
              _definitionClauseMode == (int)ClauseInstall.Replace,
            "JobAction.Potential goes to SetDefinitionClause for job_action/potential in Replace mode");

        _declaredCalls = 0;
        _definitionClauseCalls = 0;
        _declaredFields.Clear();
        net.JobAction("probe_action_plain", a => { a.Offmap = false; });
        Check(_declaredCalls == 1 && _definitionClauseCalls == 0,
            "a job_action without clause delegates sends only DeclareContent");

        _accept = false;
        _declaredCalls = 0;
        _definitionClauseCalls = 0;
        _declaredFields.Clear();
        net.JobAction("refused_action", a => { a.Trigger = me => true; });
        Check(_declaredCalls == 1 && _definitionClauseCalls == 0,
            "a refused JobAction declaration emits no SetDefinitionClause call");
        _accept = true;
        _logLines.Clear();
    }

    /// <summary>The council_position content path: scalar fields reach DeclareContent, the two
    /// pointer clauses go to the definition clause seam in Replace mode, the two weighted blocks
    /// go to the descriptor-driven block entry, omitted members send nothing, and a refused
    /// declaration emits none of the follow-up calls.</summary>
    private static void CheckCouncilPositionRegistration(ICk2Net net)
    {
        _accept = true;
        _declaredFields.Clear();
        _declaredCalls = 0;
        _definitionClauseCalls = 0;
        _definitionClauseKind = "";
        _definitionClauseMod = "";
        _definitionClauseName = "";
        _definitionClauseField = "";
        _definitionClauseMode = -1;
        _contentBlockCalls = 0;
        _contentBlockKind = "";
        _contentBlockMod = "";
        _contentBlockName = "";
        _contentBlockField = "";
        _contentBlockFactor = -1;
        string positionName = net.CouncilPosition("probe_position", p =>
        {
            p.Icon = 3;
            p.MayRequestLawChange = false;
            p.Potential = me => me.IsLanded;
            p.WarTarget = me => me.IsLanded;
            p.Selection = new ScoreBlock { Factor = 2 };
            p.DefaultSelection = new ScoreBlock { Factor = 4 };
        });
        Check(positionName == "probe_position" && _declaredCalls == 1 &&
              _declaredKind == "council_position" && _declaredMod == "regtest" &&
              _declaredName == "probe_position",
            "net.CouncilPosition answers the name and files the council_position declaration with DeclareContent");
        Check(CapturedInt("icon") == 3 &&
              CapturedFieldType("icon") == ValueTypeInt32 &&
              CapturedInt("may_request_law_change") == 0 &&
              CapturedFieldType("may_request_law_change") == ValueTypeBool,
            "CouncilPosition.Icon and MayRequestLawChange reach the host as Int32 and Bool");
        Check(_definitionClauseCalls == 2 && _definitionClauseKind == "council_position" &&
              _definitionClauseName == "probe_position" &&
              _definitionClauseField == "war_target" &&
              _definitionClauseMode == (int)ClauseInstall.Replace,
            "CouncilPosition.Potential and WarTarget go to SetDefinitionClause in Replace mode");
        Check(_contentBlockCalls == 2 && _contentBlockKind == "council_position" &&
              _contentBlockMod == "regtest" && _contentBlockName == "probe_position" &&
              _contentBlockField == "default_selection" && _contentBlockFactor == 4,
            "CouncilPosition.Selection and DefaultSelection go to SetContentWeightedBlock");

        _declaredCalls = 0;
        _definitionClauseCalls = 0;
        _contentBlockCalls = 0;
        _declaredFields.Clear();
        net.CouncilPosition("probe_position_plain", p => { p.Icon = 2; });
        Check(_declaredCalls == 1 && _definitionClauseCalls == 0 && _contentBlockCalls == 0,
            "a council_position without clauses or blocks sends only DeclareContent");

        _accept = false;
        _declaredCalls = 0;
        _definitionClauseCalls = 0;
        _contentBlockCalls = 0;
        _declaredFields.Clear();
        net.CouncilPosition("refused_position", p =>
        {
            p.Potential = me => true;
            p.Selection = new ScoreBlock { Factor = 1 };
        });
        Check(_declaredCalls == 1 && _definitionClauseCalls == 0 && _contentBlockCalls == 0,
            "a refused CouncilPosition declaration emits no clause or block call");
        _accept = true;
        _logLines.Clear();
    }

    /// <summary>The cb_type content path: scalar fields reach DeclareContent, every supplied clause
    /// goes to SetDefinitionClause in Replace mode, every supplied float-factor weighted block goes
    /// to SetContentWeightedBlockFloat, omitted members send nothing, and a refused declaration
    /// emits none of the follow-up calls.</summary>
    private static void CheckCbTypeRegistration(ICk2Net net)
    {
        _accept = true;
        _declaredFields.Clear();
        _declaredCalls = 0;
        _definitionClauseCalls = 0;
        _definitionClauseKind = "";
        _definitionClauseMod = "";
        _definitionClauseName = "";
        _definitionClauseField = "";
        _definitionClauseMode = -1;
        _contentBlockFloatCalls = 0;
        _contentBlockFloatKind = "";
        _contentBlockFloatMod = "";
        _contentBlockFloatName = "";
        _contentBlockFloatField = "";
        _contentBlockFloatFactor = -1f;
        string cbName = net.CbType("probe_cb", cb =>
        {
            cb.TitleKey = "CB_NAME_PROBE";
            cb.Sprite = 2;
            cb.TruceDays = 365;
            cb.IsPermanent = true;
            cb.CheckDeJureTier = CbDeJureTier.Duke;
            cb.IsValid = me => me.IsLanded;
            cb.CanUse = me => me.IsLanded;
            cb.OnAdd = me => me.SetFlag("probe_cb_added");
            cb.AttackerAiVictoryWorth = new FloatScoreBlock { Factor = 1.5f };
            cb.AiWillDo = new FloatScoreBlock { Factor = 0.5f };
        });
        Check(cbName == "probe_cb" && _declaredCalls == 1 &&
              _declaredKind == "cb_type" && _declaredMod == "regtest" &&
              _declaredName == "probe_cb",
            "net.CbType answers the name and files the cb_type declaration with DeclareContent");
        Check(CapturedFieldType("name") == ValueTypeString &&
              CapturedFieldNamed("name").Text == "CB_NAME_PROBE" &&
              CapturedFieldType("sprite") == ValueTypeInt32 &&
              CapturedInt("sprite") == 2 &&
              CapturedInt("truce_days") == 365 &&
              CapturedFieldType("is_permanent") == ValueTypeBool &&
              CapturedInt("is_permanent") == 1 &&
              CapturedInt("check_de_jure_tier") == 3,
            "CbType.TitleKey, Sprite, TruceDays, IsPermanent and CheckDeJureTier reach the host");
        Check(_definitionClauseCalls == 3 && _definitionClauseKind == "cb_type" &&
              _definitionClauseName == "probe_cb" &&
              _definitionClauseMode == (int)ClauseInstall.Replace,
            "CbType.IsValid, CanUse and OnAdd go to SetDefinitionClause in Replace mode");
        Check(_contentBlockFloatCalls == 2 && _contentBlockFloatKind == "cb_type" &&
              _contentBlockFloatMod == "regtest" && _contentBlockFloatName == "probe_cb" &&
              _contentBlockFloatField == "ai_will_do" && _contentBlockFloatFactor == 0.5f,
            "CbType.AttackerAiVictoryWorth and AiWillDo go to SetContentWeightedBlockFloat");

        _declaredCalls = 0;
        _definitionClauseCalls = 0;
        _contentBlockFloatCalls = 0;
        _declaredFields.Clear();
        net.CbType("probe_cb_plain", cb => { cb.Sprite = 4; });
        Check(_declaredCalls == 1 && _definitionClauseCalls == 0 && _contentBlockFloatCalls == 0,
            "a cb_type without clauses or blocks sends only DeclareContent");

        _accept = false;
        _declaredCalls = 0;
        _definitionClauseCalls = 0;
        _contentBlockFloatCalls = 0;
        _declaredFields.Clear();
        net.CbType("refused_cb", cb =>
        {
            cb.IsValid = me => true;
            cb.AiWillDo = new FloatScoreBlock { Factor = 1f };
        });
        Check(_declaredCalls == 1 && _definitionClauseCalls == 0 && _contentBlockFloatCalls == 0,
            "a refused CbType declaration emits no clause or block call");
        _accept = true;
        _logLines.Clear();
    }

    /// <summary>The mercenary content path: the x1000 composition fields, the raw num_subunits
    /// int, the special-troop name and count reach DeclareContent, and a refused declaration
    /// stops there.</summary>
    private static void CheckMercenaryRegistration(ICk2Net net)
    {
        _accept = true;
        _declaredFields.Clear();
        _declaredCalls = 0;
        string mercName = net.Mercenary("probe_merc", m =>
        {
            m.LevySize = 3;
            m.Pikemen = 500;
            m.Archers = 0.25;
            m.Galleys = 50;
            m.NumSubunits = 4;
            m.SpecialTroop = "horse_archers";
            m.SpecialTroopCount = 2;
        });
        Check(mercName == "probe_merc" && _declaredCalls == 1 &&
              _declaredKind == "mercenary" && _declaredMod == "regtest" &&
              _declaredName == "probe_merc",
            "net.Mercenary answers the name and files the mercenary declaration with DeclareContent");
        Check(CapturedFieldType("levy_size") == ValueTypeInt32 &&
              CapturedInt("levy_size") == 3000 &&
              CapturedInt("pikemen") == 500000 &&
              CapturedInt("archers") == 250 &&
              CapturedInt("galleys") == 50000 &&
              CapturedFieldType("num_subunits") == ValueTypeInt32 &&
              CapturedInt("num_subunits") == 4 &&
              CapturedFieldType("special_troop") == ValueTypeString &&
              CapturedFieldNamed("special_troop").Text == "horse_archers" &&
              CapturedInt("special_troop_count") == 2000,
            "Mercenary composition counts, num_subunits, the special-troop name and count reach the host");

        _declaredCalls = 0;
        _declaredFields.Clear();
        net.Mercenary("probe_merc_plain", m => { m.NumSubunits = 3; });
        Check(_declaredCalls == 1 && CapturedInt("num_subunits") == 3 &&
              _declaredFields.Count == 1,
            "a mercenary declaration sends only the fields the builder sets");

        _accept = false;
        _declaredCalls = 0;
        _declaredFields.Clear();
        net.Mercenary("refused_merc", m => { m.LevySize = 1; });
        Check(_declaredCalls == 1 && _declaredFields.Count == 1,
            "a refused Mercenary declaration still files once and stops at DeclareContent");
        _accept = true;
        _logLines.Clear();
    }

    /// <summary>The government content path: the five section flags, a bit-packed bool, a
    /// holding-name list and a prefixed modifier block key reach DeclareContent, and a refused
    /// declaration stops there.</summary>
    private static void CheckGovernmentRegistration(ICk2Net net)
    {
        _accept = true;
        _declaredFields.Clear();
        _declaredCalls = 0;
        string govName = net.Government("probe_gov", GovernmentSection.Tribal, g =>
        {
            g.Aggression = 1.5;
            g.AllowLooting = true;
            g.PreferredHoldings.Add("castle");
            g.UnitModifier.Martial = 0.5f;
        });
        Check(govName == "probe_gov" && _declaredCalls == 1 &&
              _declaredKind == "government" && _declaredMod == "regtest" &&
              _declaredName == "probe_gov",
            "net.Government answers the name and files the government declaration with DeclareContent");
        Check(CapturedFieldType("feudal") == ValueTypeBool &&
              CapturedInt("feudal") == 0 &&
              CapturedFieldType("tribal") == ValueTypeBool &&
              CapturedInt("tribal") == 1 &&
              CapturedFieldType("aggression") == ValueTypeInt32 &&
              CapturedInt("aggression") == 1500 &&
              CapturedFieldType("allow_looting") == ValueTypeBool &&
              CapturedInt("allow_looting") == 1 &&
              CapturedFieldType("preferred_holdings") == ValueTypeStringList &&
              CapturedFieldNamed("preferred_holdings").Items is { Length: 1 } preferredHoldings &&
              preferredHoldings[0] == "castle" &&
              CapturedFieldType("unit_modifier.martial") == ValueTypeFloat,
            "Government section flags, the x1000 aggression, the bit flag, the holding list and the prefixed modifier key reach the host");

        _declaredCalls = 0;
        _declaredFields.Clear();
        net.Government("probe_gov_plain", g => { g.AllowLooting = true; });
        Check(_declaredCalls == 1 && _declaredFields.Count == 1 &&
              CapturedInt("allow_looting") == 1,
            "a government declaration sends only the fields the builder sets (no section flags when none is chosen)");

        _accept = false;
        _declaredCalls = 0;
        _declaredFields.Clear();
        net.Government("refused_gov", g => { g.Aggression = 2; });
        Check(_declaredCalls == 1 && _declaredFields.Count == 1,
            "a refused Government declaration still files once and stops at DeclareContent");
        _accept = true;
        _logLines.Clear();
    }

    /// <summary>The retinue_subunit content path: the enum types, Q15 costs, shared cost flag,
    /// special-troop name, modifier block key and the potential clause reach DeclareContent and
    /// SetDefinitionClause; a refused declaration stops there.</summary>
    private static void CheckRetinueSubunitRegistration(ICk2Net net)
    {
        _accept = true;
        _declaredFields.Clear();
        _declaredCalls = 0;
        _definitionClauseCalls = 0;
        _definitionClauseKind = "";
        _definitionClauseMod = "";
        _definitionClauseName = "";
        _definitionClauseField = "";
        _definitionClauseMode = -1;
        string retinueName = net.RetinueSubunit("probe_ret", r =>
        {
            r.FirstType = RetinueUnitType.HeavyInfantry;
            r.FirstAmount = 150;
            r.SecondType = RetinueUnitType.Archers;
            r.SecondAmount = 50;
            r.HireCost = 75;
            r.MaintenanceMultiplier = 0.75;
            r.CostsPrestige = true;
            r.SpecialTroops = "horse_archers";
            r.Modifiers.Martial = 0.2f;
            r.Potential = me => true;
        });
        Check(retinueName == "probe_ret" && _declaredCalls == 1 &&
              _declaredKind == "retinue_subunit" && _declaredMod == "regtest" &&
              _declaredName == "probe_ret",
            "net.RetinueSubunit answers the name and files the retinue declaration with DeclareContent");
        Check(CapturedFieldType("first_type") == ValueTypeInt32 &&
              CapturedInt("first_type") == (int)RetinueUnitType.HeavyInfantry &&
              CapturedFieldType("second_type") == ValueTypeInt32 &&
              CapturedInt("second_type") == (int)RetinueUnitType.Archers &&
              CapturedInt("first_amount") == 150 && CapturedInt("second_amount") == 50 &&
              CapturedFieldType("hire_cost") == ValueTypeInt64 &&
              CapturedInt("hire_cost") == 75L * 0x8000 &&
              CapturedFieldType("maintenance_multiplier") == ValueTypeInt64 &&
              CapturedInt("maintenance_multiplier") == 0x8000L * 3 / 4 &&
              CapturedFieldType("costs_prestige") == ValueTypeBool &&
              CapturedInt("costs_prestige") == 1 &&
              CapturedFieldNamed("special_troops").Type == ValueTypeString &&
              CapturedFieldNamed("special_troops").Text == "horse_archers" &&
              CapturedFieldType("martial") == ValueTypeFloat,
            "RetinueSubunit types, amounts, Q15 costs, cost flag, special-troop name and modifier key reach the host");
        Check(_definitionClauseCalls == 1 && _definitionClauseKind == "retinue_subunit" &&
              _definitionClauseName == "probe_ret" &&
              _definitionClauseField == "potential" &&
              _definitionClauseMode == (int)ClauseInstall.Replace,
            "RetinueSubunit.Potential goes to the definition clause seam in Replace mode");

        _declaredCalls = 0;
        _declaredFields.Clear();
        _definitionClauseCalls = 0;
        net.RetinueSubunit("probe_ret_plain", r => { r.FirstAmount = 10; });
        Check(_declaredCalls == 1 && _declaredFields.Count == 1 &&
              CapturedInt("first_amount") == 10 && _definitionClauseCalls == 0,
            "a retinue declaration sends only the fields the builder sets and no clause when Potential is null");

        _accept = false;
        _declaredCalls = 0;
        _declaredFields.Clear();
        _definitionClauseCalls = 0;
        net.RetinueSubunit("refused_ret", r => { r.FirstAmount = 1; r.Potential = me => true; });
        Check(_declaredCalls == 1 && _declaredFields.Count == 1 && _definitionClauseCalls == 0,
            "a refused RetinueSubunit declaration emits no clause call");
        _accept = true;
        _logLines.Clear();
    }

    /// <summary>The modify-only holding_type path: Trigger goes to the definition clause seam
    /// (Replace by default, Attach on request), no content declaration is filed, and a body with
    /// no Trigger sends nothing.</summary>
    private static void CheckHoldingTypeRegistration(ICk2Net net)
    {
        _accept = true;
        _declaredFields.Clear();
        _declaredCalls = 0;
        _definitionClauseCalls = 0;
        _definitionClauseKind = "";
        _definitionClauseMod = "";
        _definitionClauseName = "";
        _definitionClauseField = "";
        _definitionClauseMode = -1;
        string name = net.HoldingType("tribal", h => { h.Trigger = me => true; });
        Check(name == "tribal" && _declaredCalls == 0,
            "net.HoldingType answers the name and files no content declaration (modify-only)");
        Check(_definitionClauseCalls == 1 && _definitionClauseKind == "holding_type" &&
              _definitionClauseName == "tribal" &&
              _definitionClauseField == "trigger" &&
              _definitionClauseMode == (int)ClauseInstall.Replace,
            "HoldingType.Trigger goes to SetDefinitionClause for holding_type/trigger in Replace mode");

        _definitionClauseCalls = 0;
        _definitionClauseKind = "";
        _definitionClauseName = "";
        _definitionClauseField = "";
        _definitionClauseMode = -1;
        net.HoldingType("fort", h =>
        {
            h.TriggerInstall = ClauseInstall.Attach;
            h.Trigger = me => true;
        });
        Check(_definitionClauseCalls == 1 && _definitionClauseName == "fort" &&
              _definitionClauseField == "trigger" &&
              _definitionClauseMode == (int)ClauseInstall.Attach,
            "HoldingType.TriggerInstall.Attach reaches SetDefinitionClause in Attach mode");

        _definitionClauseCalls = 0;
        _declaredCalls = 0;
        net.HoldingType("hospital", h => { });
        Check(_definitionClauseCalls == 0 && _declaredCalls == 0,
            "a HoldingType body with no Trigger sends nothing");
    }

    /// <summary>The content registration path.</summary>
    private static void CheckArtifactRegistration(ICk2Net net)
    {
        _declaredFields.Clear();
        _declaredCalls = 0;
        _definitionClauseCalls = 0;
        _definitionClauseKind = "";
        _definitionClauseName = "";
        _definitionClauseField = "";
        _definitionClauseMode = -1;
        Artifact? built = null;
        string artifactName = net.Artifact("loot_axe", artifact =>
        {
            built = artifact;
            artifact.Quality = 3;
            artifact.Flags.Add("unique");
            artifact.IsVisible = me => me.IsLanded;
            artifact.Modifiers.Martial = 2f;
        });

        Check(artifactName == "loot_axe" && _declaredName == artifactName,
            "net.Artifact answers the name DeclareContent filed (returned '" + artifactName +
            "', host saw '" + _declaredName + "')");
        Check(_declaredCalls == 1, "the host's DeclareContent ran exactly once");
        Check(_declaredKind == "artifact", "net.Artifact declares the kind 'artifact' (got '" + _declaredKind + "')");
        Check(_declaredMod == "regtest" && _declaredName == "loot_axe",
            "net.Artifact hands the host the mod id and the registry name");

        Check(built is not null && built.Name == "loot_axe",
            "the artifact's identity is the registry name it was registered under");
        Check(built is not null && built.Title == "loot_axe" && built.Description == "loot_axe_desc",
            "the title and description are the loc keys derived from the name");
        Check(built is not null && built.Quality == 3,
            "the field reads back through the generated bag");
        Check(built is not null && built.Modifiers.Martial == 2f,
            "the modifier reads back through the modifier block");

        Check(_declaredHasOrder == 0,
            "artifact is saved by name, so no append index reaches the host");

        bool quality = false;
        bool martial = false;
        bool flags = false;
        foreach (CapturedField field in _declaredFields)
        {
            if (field.Name == "quality")
                quality = field.Type == ValueTypeInt32 && field.Integer == 3;
            else if (field.Name == "martial")
                martial = field.Type == ValueTypeFloat &&
                    BitConverter.Int32BitsToSingle((int)field.Integer) == 2f;
            else if (field.Name == "flags")
                flags = field.Type == ValueTypeStringList &&
                    field.Items is { Length: 1 } items && items[0] == "unique";
        }
        Check(_declaredFields.Count == 3 && quality,
            "the int field reaches the host as Int32 under its script key");
        Check(martial, "the modifier reaches the host as Float under its script key, in script units");
        Check(flags, "Artifact.Flags reaches the host as a StringList under flags");
        Check(_definitionClauseCalls == 1 && _definitionClauseKind == "artifact" &&
              _definitionClauseField == "is_visible" &&
              _definitionClauseMode == (int)ClauseInstall.Replace,
            "Artifact.IsVisible goes to SetDefinitionClause for artifact/is_visible in Replace mode");

        _accept = true;
        _declaredFields.Clear();
        _declaredCalls = 0;
        _definitionClauseCalls = 0;
        _definitionClauseKind = "";
        _definitionClauseName = "";
        _definitionClauseField = "";
        _definitionClauseMode = -1;
        Bloodline? builtBloodline = null;
        string bloodlineName = net.Bloodline("probe_bloodline", bloodline =>
        {
            builtBloodline = bloodline;
            bloodline.AllowBastards = true;
            bloodline.Inheritance = BloodlineInheritance.Patrilineal;
            bloodline.Flags.Add("historical_bloodline");
            bloodline.Active = me => me.IsLanded;
        });
        Check(bloodlineName == "probe_bloodline" && _declaredCalls == 1 &&
              _declaredKind == "bloodline" && _declaredName == "probe_bloodline" &&
              _declaredHasOrder == 0,
            "net.Bloodline answers the name and files the name-saved kind 'bloodline'");
        Check(builtBloodline is not null && builtBloodline.Name == "probe_bloodline" &&
              builtBloodline.Title == "probe_bloodline" &&
              builtBloodline.Description == "probe_bloodline_desc" &&
              builtBloodline.Inheritance == BloodlineInheritance.Patrilineal,
            "the bloodline's identity and inheritance enum read back through the generated members");
        Check(_definitionClauseCalls == 1 && _definitionClauseKind == "bloodline" &&
              _definitionClauseField == "active" &&
              _definitionClauseMode == (int)ClauseInstall.Replace,
            "Bloodline.Active goes to SetDefinitionClause for bloodline/active in Replace mode");
    }

    /// <summary>The objective and execution_method registration path: objective fields, Order,
    /// clauses and int-factor weighted blocks reach their seams; execution_method appends a
    /// nameless vector entry with its clause and weighted block and sends no name.</summary>
    private static void CheckObjectiveExecutionRegistration(ICk2Net net)
    {
        _accept = true;
        _declaredFields.Clear();
        _declaredCalls = 0;
        _declaredHasOrder = 0;
        _declaredOrder = 0;
        _definitionClauseCalls = 0;
        _definitionClauseKind = "";
        _definitionClauseMod = "";
        _definitionClauseName = "";
        _definitionClauseField = "";
        _definitionClauseMode = -1;
        _contentBlockCalls = 0;
        _contentBlockKind = "";
        _contentBlockMod = "";
        _contentBlockName = "";
        _contentBlockField = "";
        _contentBlockFactor = -1;
        string objectiveName = net.Objective("plot_probe", o =>
        {
            o.Order = 7;
            o.Type = ObjectiveType.LiegeTitles;
            o.WarningLevel = 0.7;
            o.PotentialTraits.Add("brave");
            o.Allow = me => me.IsLanded;
            o.Effect = me => { };
            o.Chance = new ScoreBlock { Factor = 2 };
            o.Membership = new ScoreBlock { Factor = 3 };
        });
        Check(objectiveName == "plot_probe" && _declaredCalls == 1 &&
              _declaredKind == "objective" && _declaredName == "plot_probe" &&
              _declaredHasOrder == 1 && _declaredOrder == 7,
            "net.Objective answers the name and files the ordinal-saved objective with its Order");
        Check(CapturedInt("type") == (int)ObjectiveType.LiegeTitles &&
              CapturedInt("warning_level") == 700 &&
              CapturedFieldType("potential_traits") == ValueTypeStringList,
            "Objective type, milli warning_level and trait list reach the host under their script keys");
        Check(_definitionClauseCalls == 2 && _definitionClauseKind == "objective" &&
              _definitionClauseName == "plot_probe" &&
              _definitionClauseField == "effect" &&
              _definitionClauseMode == (int)ClauseInstall.Replace,
            "Objective.Allow and Effect go to SetDefinitionClause in Replace mode");
        Check(_contentBlockCalls == 2 && _contentBlockKind == "objective" &&
              _contentBlockMod == "regtest" && _contentBlockName == "plot_probe" &&
              _contentBlockField == "membership" && _contentBlockFactor == 3,
            "Objective.Chance and Membership go to SetContentWeightedBlock (int factor)");

        _accept = true;
        _declaredFields.Clear();
        _declaredCalls = 0;
        _declaredHasOrder = 0;
        _definitionClauseCalls = 0;
        _contentBlockCalls = 0;
        string methodName = net.ExecutionMethod("probe_method", m =>
        {
            m.Death = "death_execution_crushing";
            m.Trigger = me => me.IsLanded;
            m.ExtraEffect = me => { };
            m.WeightMultiplier = new ScoreBlock { Factor = 4 };
        });
        Check(methodName == "probe_method" && _declaredCalls == 1 &&
              _declaredKind == "execution_method" && _declaredName == "probe_method" &&
              _declaredHasOrder == 0,
            "net.ExecutionMethod answers the declaration key and files execution_method with no Order");
        Check(CapturedFieldType("death") == ValueTypeString &&
              CapturedFieldNamed("death").Text == "death_execution_crushing",
            "ExecutionMethod.Death reaches the host as a String token name");
        Check(_definitionClauseCalls == 2 && _definitionClauseKind == "execution_method" &&
              _definitionClauseName == "probe_method" &&
              _definitionClauseField == "extra_effect" &&
              _definitionClauseMode == (int)ClauseInstall.Replace,
            "ExecutionMethod.Trigger and ExtraEffect go to SetDefinitionClause in Replace mode");
        Check(_contentBlockCalls == 1 && _contentBlockKind == "execution_method" &&
              _contentBlockMod == "regtest" && _contentBlockName == "probe_method" &&
              _contentBlockField == "weight_multiplier" && _contentBlockFactor == 4,
            "ExecutionMethod.WeightMultiplier goes to SetContentWeightedBlock (int factor)");
    }

    /// <summary>The council_voting path: icon and pattern_type reach DeclareContent, each
    /// Triggers entry goes to the definition clause seam as triggers.<key> in Replace mode, an
    /// empty list sends no clause, and a refused declaration emits none of the follow-up calls.</summary>
    private static void CheckCouncilVotingRegistration(ICk2Net net)
    {
        _accept = true;
        _declaredFields.Clear();
        _declaredCalls = 0;
        _definitionClauseCalls = 0;
        _definitionClauseKind = "";
        _definitionClauseMod = "";
        _definitionClauseName = "";
        _definitionClauseField = "";
        _definitionClauseMode = -1;
        string votingName = net.CouncilVoting("loyalist_pattern_for", v =>
        {
            v.Icon = 4;
            v.PatternType = PatternType.Against;
            v.Triggers.Add(new CouncilVotingTrigger { Name = "default", Trigger = me => me.IsLanded });
            v.Triggers.Add(new CouncilVotingTrigger { Name = "declare_war_interaction", Trigger = me => me.IsLanded });
        });
        Check(votingName == "loyalist_pattern_for" && _declaredCalls == 1 &&
              _declaredKind == "council_voting" && _declaredName == "loyalist_pattern_for" &&
              _declaredHasOrder == 0,
            "net.CouncilVoting answers the name and files the council_voting declaration");
        Check(CapturedInt("icon") == 4 && CapturedFieldType("icon") == ValueTypeInt32 &&
              CapturedInt("pattern_type") == (int)PatternType.Against &&
              CapturedFieldType("pattern_type") == ValueTypeInt32,
            "CouncilVoting.Icon and PatternType reach the host as Int32 values");
        Check(_definitionClauseCalls == 2 && _definitionClauseKind == "council_voting" &&
              _definitionClauseName == "loyalist_pattern_for" &&
              _definitionClauseField == "triggers.declare_war_interaction" &&
              _definitionClauseMode == (int)ClauseInstall.Replace,
            "CouncilVoting.Triggers entries go to SetDefinitionClause as triggers.<key> in Replace mode");

        _declaredCalls = 0;
        _definitionClauseCalls = 0;
        _declaredFields.Clear();
        net.CouncilVoting("plain_pattern", v => { v.Icon = 2; });
        Check(_declaredCalls == 1 && _definitionClauseCalls == 0,
            "a council_voting body with no Triggers sends only DeclareContent");

        _accept = false;
        _declaredCalls = 0;
        _definitionClauseCalls = 0;
        _declaredFields.Clear();
        net.CouncilVoting("refused_pattern", v =>
        {
            v.Icon = 1;
            v.Triggers.Add(new CouncilVotingTrigger { Name = "default", Trigger = me => true });
        });
        Check(_declaredCalls == 1 && _definitionClauseCalls == 0,
            "a refused CouncilVoting declaration emits no clause call");
        _accept = true;
        _logLines.Clear();
    }

    /// <summary>The succession_voting content path: hand members reach their block, stance and
    /// clause entries, a zero-member declaration sends only DeclareContent, and a refused
    /// declaration emits none of the follow-up calls.</summary>
    private static void CheckSuccessionVotingRegistration(ICk2Net net)
    {
        _declaredFields.Clear();
        _declaredCalls = 0;
        _definitionClauseCalls = 0;
        _votingBlockCalls = 0;
        _votingBlockSlots.Clear();
        _votingBlockFactors.Clear();
        _votingBlockMax.Clear();
        _votingStanceCalls = 0;
        _votingStanceCount = 0;
        string votingName = net.SuccessionVoting("probe_vote", v =>
        {
            v.CandidateVoteScore = new ScoreBlock { Factor = 2 };
            v.ElectorSelection = new ElectorSelection { Factor = 3, MaxAmount = 7 };
            v.ElectorVoteStrength = new ScoreBlock { Factor = 4 };
            var stance = new ElectorStance { Name = "elder", Icon = 2, Factor = 5 };
            stance.Modifier.Add(new EventTimeModifier { Factor = 1000 });
            v.ElectorStances.Add(stance);
            v.CandidateTrigger = me => me.IsLanded;
        });
        Check(votingName == "probe_vote" && _declaredCalls == 1 &&
              _declaredKind == "succession_voting" && _declaredMod == "regtest" &&
              _declaredName == "probe_vote" && _declaredFields.Count == 0,
            "net.SuccessionVoting hands its name to DeclareContent with no bag fields");
        Check(_votingBlockCalls == 3 && _votingBlockSlots.Count == 3 &&
              _votingBlockSlots[0] == 0 && _votingBlockSlots[1] == 1 &&
              _votingBlockSlots[2] == 2 && _votingBlockFactors[0] == 2 &&
              _votingBlockFactors[1] == 3 && _votingBlockFactors[2] == 4 &&
              _votingBlockMax[1] == 7,
            "the three supplied weighted blocks go to SetSuccessionVotingBlock slots 0, 1 and 2 "
            + "with their int factors and max_amount");
        Check(_votingStanceCalls == 1 && _votingStanceCount == 1,
            "the non-empty stance list goes to SetSuccessionVotingStances");
        Check(_definitionClauseCalls == 1 && _definitionClauseKind == "succession_voting" &&
              _definitionClauseName == "probe_vote" &&
              _definitionClauseField == "candidate_trigger" &&
              _definitionClauseMode == (int)ClauseInstall.Replace,
            "CandidateTrigger goes to SetDefinitionClause in Replace mode");

        _declaredCalls = 0;
        _votingBlockCalls = 0;
        _votingStanceCalls = 0;
        _definitionClauseCalls = 0;
        net.SuccessionVoting("feudal_elective", v => { });
        Check(_declaredCalls == 1 && _votingBlockCalls == 0 && _votingStanceCalls == 0 &&
              _definitionClauseCalls == 0,
            "a zero-member net.SuccessionVoting sends only DeclareContent and leaves the parsed "
            + "blocks alone");

        _accept = false;
        _declaredCalls = 0;
        _votingBlockCalls = 0;
        _votingStanceCalls = 0;
        _definitionClauseCalls = 0;
        net.SuccessionVoting("refused_voting", v =>
        {
            v.CandidateVoteScore = new ScoreBlock { Factor = 2 };
            v.CandidateTrigger = me => true;
        });
        Check(_declaredCalls == 1 && _votingBlockCalls == 0 && _votingStanceCalls == 0 &&
              _definitionClauseCalls == 0,
            "a refused SuccessionVoting declaration emits no block, stance or clause call");
        _accept = true;
        _logLines.Clear();
    }

    /// <summary>The law content path: supplied clauses only, refused declaration emits none, and
    /// a zero-scalar-field declaration still sends its clause.</summary>
    private static void CheckLawRegistration(ICk2Net net)
    {
        _accept = true;
        _declaredFields.Clear();
        _declaredCalls = 0;
        _definitionClauseCalls = 0;
        _lawClauseCalls = 0;
        _lawClauseSlots.Clear();
        _definitionClauseKind = "";
        _definitionClauseMod = "";
        _definitionClauseName = "";
        _definitionClauseField = "";
        _definitionClauseMode = -1;
        string lawName = net.Law("probe_law", l =>
        {
            l.Section = LawSection.Laws;
            l.Group = "probe_group";
            l.Allow = me => me.IsLanded;
        });
        Check(lawName == "probe_law" && _declaredName == lawName &&
              _declaredKind == "law" && _declaredMod == "regtest",
            "net.Law hands its fields to DeclareContent under the mod and law name");
        Check(_declaredFields.Count == 2 && CapturedFieldType("section") == ValueTypeInt32 &&
              CapturedFieldType("group") == ValueTypeString,
            "net.Law reaches DeclareContent with the scalar section and group fields");
        Check(_definitionClauseCalls == 1 && _definitionClauseKind == "law" &&
              _definitionClauseMod == "regtest" && _definitionClauseName == "probe_law" &&
              _definitionClauseField == "allow" &&
              _definitionClauseMode == (int)ClauseInstall.Replace,
            "a supplied inline law clause goes to SetDefinitionClause in Replace mode");
        Check(_lawClauseCalls == 0,
            "omitted pointer/weighted law members send no SetLawClause call");

        _declaredFields.Clear();
        _declaredCalls = 0;
        _definitionClauseCalls = 0;
        _lawClauseCalls = 0;
        _definitionClauseField = "";
        _definitionClauseMode = -1;
        net.Law("crown_authority_2", l => { l.Allow = me => true; });
        Check(_declaredCalls == 1 && _declaredFields.Count == 0 && _declaredHasOrder == 0 &&
              _declaredKind == "law",
            "a zero-scalar-field net.Law declaration still reaches DeclareContent with no fields");
        Check(_definitionClauseCalls == 1 && _definitionClauseName == "crown_authority_2" &&
              _definitionClauseField == "allow" &&
              _definitionClauseMode == (int)ClauseInstall.Replace,
            "the zero-scalar-field declaration sends its one supplied inline clause");

        _definitionClauseCalls = 0;
        _lawClauseCalls = 0;
        _lawClauseSlots.Clear();
        _definitionClauseField = "";
        _definitionClauseMode = -1;
        net.Law("clause_law", l =>
        {
            l.Potential = me => true;
            l.Effect = me => { };
            l.DefaultSelection = new DecisionScore { Factor = 3f };
            l.AiAcceptance = new AcceptanceScore
            {
                Factor = 5f,
                YesThreshold = 12,
                ShowMaybeForHuman = true,
            };
        });
        Check(_definitionClauseCalls == 1 && _definitionClauseField == "effect" &&
              _definitionClauseMode == (int)ClauseInstall.Replace,
            "only the supplied inline effect goes through SetDefinitionClause");
        Check(_lawClauseCalls == 3 && _lawClauseSlots.Count == 3 &&
              _lawClauseSlots.Contains(0) && _lawClauseSlots.Contains(4) &&
              _lawClauseSlots.Contains(6),
            "the supplied pointer/weighted law members go to SetLawClause slots 0, 4 and 6: " +
            string.Join(",", _lawClauseSlots));

        _accept = false;
        _declaredFields.Clear();
        _declaredCalls = 0;
        _definitionClauseCalls = 0;
        _lawClauseCalls = 0;
        _lawClauseSlots.Clear();
        net.Law("refused_law", l =>
        {
            l.Section = LawSection.Laws;
            l.Allow = me => true;
            l.Potential = me => true;
            l.AiWillDo = new DecisionScore { Factor = 2f };
        });
        Check(_declaredCalls == 1 && _declaredName == "refused_law",
            "a refused Law declaration still calls DeclareContent once");
        Check(_definitionClauseCalls == 0 && _lawClauseCalls == 0,
            "a refused DeclareContent emits no SetDefinitionClause or SetLawClause call");
        _accept = true;

        _definitionClauseCalls = 0;
        _definitionClauseKind = "";
        _definitionClauseField = "";
        _definitionClauseMode = -1;
        string explicitName = net.DefinitionClause("law", "crown_authority_2", "allow",
            ClauseInstall.Attach, me => true);
        Check(explicitName == "crown_authority_2" && _definitionClauseCalls == 1 &&
              _definitionClauseKind == "law" && _definitionClauseField == "allow" &&
              _definitionClauseMode == (int)ClauseInstall.Attach,
            "an explicit net.DefinitionClause on a law still installs independently");
        _logLines.Clear();
    }

    /// <summary>The building kind's own registration.</summary>
    private static void CheckBuildingRegistration(ICk2Net net)
    {
        _declaredFields.Clear();
        _declaredCalls = 0;
        _buildingPotentialBody = 0;
        _buildingPotentialState = 0;
        _buildingTriggerBody = 0;
        _buildingTriggerState = 0;
        Building? built = null;
        string buildingName = net.Building("ca_library", building =>
        {
            built = building;
            building.GoldCost = 300;
            building.BuildTime = 730;
            building.Holding = HoldingCategory.City;
            building.Order = 100;
            building.Potential = me => me.From.IsLanded;
            building.Trigger = me => !me.IsValid;
        });

        Check(buildingName == "ca_library" && _declaredName == buildingName,
            "net.Building answers the name RegisterBuilding filed (returned '" + buildingName +
            "', host saw '" + _declaredName + "')");
        Check(_declaredCalls == 1, "a building reaches its own registration entry exactly once");
        Check(_declaredKind == "building",
            "net.Building declares the kind 'building' (got '" + _declaredKind + "')");
        Check(_declaredMod == "regtest" && _declaredName == "ca_library",
            "net.Building hands the host the mod id and the registry name");
        Check(_declaredHasOrder == 1 && _declaredOrder == 100,
            "a building is saved by ordinal, so the append index reaches the host");

        Check(built is not null && built.Name == "ca_library",
            "the building's identity is the registry name it was registered under");
        Check(built is not null && built.GoldCost == 300 && CapturedInt("gold_cost") == 300000,
            "GoldCost = 300: written 300, stored 300000, read back 300 - one unit at the member, " +
            "the engine's int in the bag");
        Check(built is not null && built.BuildTime == 730 && CapturedInt("build_time") == 730,
            "BuildTime = 730 is 730 days at both ends: build_time is not a thousandth key");
        Check(built is not null && built.Holding == HoldingCategory.City,
            "the ctor argument reads back through the generated bag");
        Check(_buildingPotentialBody != 0 && _buildingPotentialState != 0 &&
                  _buildingTriggerBody != 0 && _buildingTriggerState != 0,
            "both clause bodies reach the entry with a state");
        Check(_buildingPotentialState != _buildingTriggerState,
            "the two bodies keep their own state, not one shared handle");

        bool holding = false;
        foreach (CapturedField field in _declaredFields)
        {
            if (field.Name == "holding_type")
                holding = field.Type == ValueTypeInt32 && field.Integer == (int)HoldingCategory.City;
        }
        Check(CapturedFieldType("gold_cost") == ValueTypeInt32 &&
                  CapturedFieldType("build_time") == ValueTypeInt32 && holding,
            "the bag reaches the entry as Int32 under each script key, the ctor argument included");
    }

    /// <summary>A net.Thing(name, builder) declaration whose name already resolves reads the live
    /// object's readable fields into the bag before the builder runs; only what the builder sets
    /// after the prefill is sent back, and an unresolved name still starts from defaults.</summary>
    private static void CheckContentPrefill(ICk2Net net)
    {
        _contentReadBuffer = BuildContentReadBuffer(
            ("gold_cost", 1, 1234, null, null),
            ("build_time", 1, 42, null, null),
            ("desc", 10, 0, "ca_desc_key", null),
            ("prerequisites", 6, 0, null, new[] { "ca_wall_1", "ca_wall_2" }),
            ("add_number_to_name", 3, 1, null, null));
        _declaredFields.Clear();
        _declaredCalls = 0;
        _contentReadCalls = 0;
        double seenGold = -1;
        int seenBuild = -1;
        string? seenDesc = null;
        int seenPrerequisites = -1;
        string? seenFirstPrerequisite = null;
        net.Building("ca_wall_1", b =>
        {
            seenGold = b.GoldCost;
            seenBuild = b.BuildTime;
            seenDesc = b.Desc;
            seenPrerequisites = b.Prerequisites.Count;
            if (b.Prerequisites.Count > 0)
                seenFirstPrerequisite = b.Prerequisites[0];
            b.GoldCost = b.GoldCost + 50;
        });
        Check(_contentReadCalls == 2 && _contentReadKind == "building" &&
              _contentReadName == "ca_wall_1",
            "the prefill reads kind 'building' name 'ca_wall_1' before the builder runs");
        Check(Math.Abs(seenGold - 1.234) < 1e-9 && seenBuild == 42 && seenDesc == "ca_desc_key" &&
              seenPrerequisites == 2 && seenFirstPrerequisite == "ca_wall_1",
            "the builder sees the existing building's scalar, string and list values: gold " +
            seenGold + ", build_time " + seenBuild + ", desc " + seenDesc + ", prerequisites " +
            seenPrerequisites);
        Check(_declaredFields.Count == 1 && CapturedInt("gold_cost") >= 51233 &&
              CapturedInt("gold_cost") <= 51235 &&
              CapturedFieldType("gold_cost") == ValueTypeInt32,
            "only the field the builder changed is sent back: gold_cost = current + 50 " +
            "(got " + CapturedInt("gold_cost") + ", fields " + _declaredFields.Count + ")");

        _declaredFields.Clear();
        net.Building("ca_wall_1", b => b.Prerequisites.Add("ca_wall_3"));
        CapturedField prerequisites = CapturedFieldNamed("prerequisites");
        Check(_declaredFields.Count == 1 && prerequisites.Name == "prerequisites" &&
              prerequisites.Type == ValueTypeStringList && prerequisites.Items is { Length: 3 } &&
              prerequisites.Items[0] == "ca_wall_1" && prerequisites.Items[1] == "ca_wall_2" &&
              prerequisites.Items[2] == "ca_wall_3",
            "a prefilled list changed in place sends the whole list back, untouched fields stay out" +
            " (fields " + _declaredFields.Count + ", name '" + prerequisites.Name + "', type " +
            prerequisites.Type + ", items " +
            (prerequisites.Items == null ? "null" : string.Join(",", prerequisites.Items)) + ")");

        _contentReadBuffer = BuildContentReadBuffer(
            ("ai_honor", 1, 10, null, null),
            ("personality", 3, 1, null, null),
            ("attribute", 7, 1, null, null),
            ("random", 0, 1, null, null),
            ("hidden", 7, 3, null, null),
            ("male_insult", 10, 0, "M_KEY", null));
        _declaredFields.Clear();
        int seenHonor = -1;
        bool seenPersonality = false;
        TraitAttribute seenAttribute = TraitAttribute.Diplomacy;
        byte seenRandom = 0;
        TraitVisibility seenHidden = TraitVisibility.Visible;
        string? seenInsult = null;
        net.Trait("brave", t =>
        {
            t.Order = 100;
            seenHonor = t.AiHonor;
            seenPersonality = t.Personality;
            seenAttribute = t.Attribute;
            seenRandom = t.Random;
            seenHidden = t.Hidden;
            seenInsult = t.MaleInsult;
            t.AiHonor = t.AiHonor + 5;
        });
        Check(seenHonor == 10 && seenPersonality && seenAttribute == TraitAttribute.Martial &&
              seenRandom == 1 && seenHidden == TraitVisibility.Hidden &&
              seenInsult == "M_KEY",
            "the trait builder reads the prefilled scalar, flag, enum, int8 and string fields" +
            $" (honor {seenHonor}, personality {seenPersonality}, attribute {seenAttribute}, " +
            $"random {seenRandom}, hidden {seenHidden}, insult {seenInsult})");
        Check(_declaredFields.Count == 1 && CapturedInt("ai_honor") == 15 &&
              CapturedInt("personality") == long.MinValue &&
              CapturedInt("attribute") == long.MinValue &&
              CapturedInt("random") == long.MinValue &&
              CapturedFieldType("male_insult") == -1,
            "untouched prefilled create-only fields are dropped, so reading them does not refuse " +
            "the declaration: fields " + _declaredFields.Count);

        _declaredFields.Clear();
        net.Trait("brave", t =>
        {
            t.Order = 101;
            t.Attribute = TraitAttribute.Intrigue;
        });
        Check(CapturedInt("attribute") == (int)TraitAttribute.Intrigue &&
              CapturedFieldType("attribute") == ValueTypeInt32,
            "setting a prefilled create-only field after the prefill sends it, so the host's " +
            "create-only refusal still fires");

        _contentReadBuffer = BuildContentReadBuffer(
            ("name", 10, 0, "offmap_china", null),
            ("tier", 1, 4, null, null));
        _declaredFields.Clear();
        _declaredCalls = 0;
        _contentReadCalls = 0;
        uint seenTier = 0;
        net.OffmapPower("offmap_china", p => { seenTier = p.Tier; });
        Check(_contentReadCalls == 2 && seenTier == 4u,
            "the offmap_power tier prefill reads the boxed Int32 as uint (got " + seenTier + ")");
        _contentReadBuffer = BuildContentReadBuffer(
            ("name", 10, 0, "offmap_high_tier", null),
            ("tier", 1, 0xFFFFFFFFL, null, null));
        uint seenHighTier = 0;
        net.OffmapPower("offmap_high_tier", p => { seenHighTier = p.Tier; });
        Check(seenHighTier == 0xFFFFFFFFu,
            "a tier above int.MaxValue survives the Int32 prefill as the same u32 bits (got " + seenHighTier + ")");

        _contentReadBuffer = Array.Empty<byte>();
        _declaredFields.Clear();
        _contentReadCalls = 0;
        double freshGold = -1;
        net.Building("ca_new_wall", b =>
        {
            freshGold = b.GoldCost;
            b.GoldCost = 7;
        });
        Check(_contentReadCalls == 1 && freshGold == 0 &&
              _declaredFields.Count == 1 && CapturedInt("gold_cost") == 7000,
            "a name with no existing definition starts from defaults and sends only what the " +
            "builder set (gold_cost 7000)");
        _declaredFields.Clear();
        _contentReadCalls = 0;
        int unsetCount = -1;
        net.Building("ca_list_wall", b =>
        {
            unsetCount = b.Prerequisites.Count;
            b.Prerequisites.Add("ca_wall_1");
            b.NotIfXExists.Add("ca_wall_2");
        });
        CapturedField freshPrerequisites = CapturedFieldNamed("prerequisites");
        CapturedField freshNotIf = CapturedFieldNamed("not_if_x_exists");
        Check(unsetCount == 0 && _declaredFields.Count == 2 &&
              freshPrerequisites.Type == ValueTypeStringList &&
              freshPrerequisites.Items is { Length: 1 } && freshPrerequisites.Items[0] == "ca_wall_1" &&
              freshNotIf.Type == ValueTypeStringList &&
              freshNotIf.Items is { Length: 1 } && freshNotIf.Items[0] == "ca_wall_2",
            "Add on unset list members reaches the host as string-list fields with their items " +
            "(unset count " + unsetCount + ", fields " + _declaredFields.Count + ")");
        _contentReadBuffer = Array.Empty<byte>();
    }

    private static CapturedField CapturedFieldNamed(string name)
    {
        foreach (CapturedField field in _declaredFields)
        {
            if (field.Name == name)
                return field;
        }
        return default;
    }

    private static byte[] BuildContentReadBuffer(
        params (string Name, int Type, long Integer, string? Text, string[]? Items)[] fields)
    {
        var bytes = new List<byte>();
        void Put32(int value)
        {
            bytes.Add((byte)value);
            bytes.Add((byte)(value >> 8));
            bytes.Add((byte)(value >> 16));
            bytes.Add((byte)(value >> 24));
        }
        void Patch32(int at, int value)
        {
            bytes[at] = (byte)value;
            bytes[at + 1] = (byte)(value >> 8);
            bytes[at + 2] = (byte)(value >> 16);
            bytes[at + 3] = (byte)(value >> 24);
        }
        int AppendText(string text)
        {
            int at = bytes.Count;
            foreach (char ch in text)
                bytes.Add((byte)ch);
            bytes.Add(0);
            return at;
        }
        for (int index = 0; index < 16 + fields.Length * 32; ++index)
            bytes.Add(0);
        Patch32(0, 1);
        Patch32(4, 16);
        Patch32(8, fields.Length);
        Patch32(12, 0);
        for (int index = 0; index < fields.Length; ++index)
        {
            int record = 16 + index * 32;
            Patch32(record, AppendText(fields[index].Name));
            Patch32(record + 4, fields[index].Type);
            Patch32(record + 8, (int)fields[index].Integer);
            Patch32(record + 12, (int)(fields[index].Integer >> 32));
            Patch32(record + 16, fields[index].Text != null ? AppendText(fields[index].Text!) : -1);
            string[]? items = fields[index].Items;
            if (items != null && items.Length > 0)
            {
                var offsets = new int[items.Length];
                for (int item = 0; item < items.Length; ++item)
                    offsets[item] = AppendText(items[item]);
                int arrayAt = bytes.Count;
                foreach (int offset in offsets)
                    Put32(offset);
                Patch32(record + 20, arrayAt);
                Patch32(record + 24, items.Length);
            }
            else
            {
                Patch32(record + 20, -1);
                Patch32(record + 24, 0);
            }
        }
        return bytes.ToArray();
    }

    /// <summary>The on_action seam: an enum member reaches the ABI entry as the game's own spelling.</summary>
    private static void CheckActionEventRegistration(ICk2Net net)
    {
        _logLines.Clear();
        _registeredName = string.Empty;
        string actionName = net.OnAction(OnActionKind.OnBiYearlyPulse, (ActionContext ctx) => { });
        Ck2NetRuntime.ApplyPending();
        Check(actionName == "on_bi_yearly_pulse" && _registeredName == actionName,
            "OnActionKind.OnBiYearlyPulse reaches the action entry at apply as exactly 'on_bi_yearly_pulse': " +
            $"got '{_registeredName}', returned '{actionName}'");

        _logLines.Clear();
        _actionEventCalls = 0;
        _actionEventName = string.Empty;
        _actionEventEventName = string.Empty;
        string appended = net.AddActionEvent("on_bi_yearly_pulse", "puer.1000");
        Ck2NetRuntime.ApplyPending();
        Check(appended == "puer.1000" && _actionEventCalls == 1 &&
              _actionEventName == "on_bi_yearly_pulse" &&
              _actionEventEventName == "puer.1000",
            "net.AddActionEvent answers the event it appended and reaches the append entry with both names: " +
            $"returned '{appended}', calls {_actionEventCalls}, action '{_actionEventName}', event '{_actionEventEventName}'");
        Check(_logLines.Count == 0,
            "an accepted append writes no line: " + string.Join(" | ", _logLines));

        _actionEventCalls = 0;
        _actionEventName = string.Empty;
        _actionEventEventName = string.Empty;
        net.AddActionEvent(OnActionKind.OnAdulthood, "puer.1055");
        Ck2NetRuntime.ApplyPending();
        Check(_actionEventCalls == 1 &&
              _actionEventName == "on_adulthood" &&
              _actionEventEventName == "puer.1055",
            "AddActionEvent(OnActionKind.OnAdulthood, \"puer.1055\") reaches the append entry as that pair: " +
            $"calls {_actionEventCalls}, action '{_actionEventName}', event '{_actionEventEventName}'");
    }

    /// <summary>Each remaining content member answers the name it declared and the host received it.</summary>
    private static void CheckContentNames(ICk2Net net)
    {
        _declaredCalls = 0;
        string minorTitle = net.MinorTitle("title_test", t => { });
        CheckContentName(minorTitle, "title_test", "net.MinorTitle");
        string opinionModifier = net.OpinionModifier("opinion_test", m => { });
        CheckContentName(opinionModifier, "opinion_test", "net.OpinionModifier");
        string eventModifier = net.EventModifier("modifier_test", m => { });
        CheckContentName(eventModifier, "modifier_test", "net.EventModifier");
        string nickname = net.Nickname("nick_test", n => { });
        CheckContentName(nickname, "nick_test", "net.Nickname");
        string gameRule = net.GameRule("rule_test", r => { });
        CheckContentName(gameRule, "rule_test", "net.GameRule");
        string definedText = net.DefinedText("text_test", t => { });
        CheckContentName(definedText, "text_test", "net.DefinedText");
    }

    /// <summary>The defined_text forms: static text (literal or CSV key) and a scope-to-string
    /// callback per entry and fallback, with the named when trigger and weight, plus the
    /// callback thunk's answer and its throwing path.</summary>
    private static unsafe void CheckDefinedTextRegistration(ICk2Net net)
    {
        _accept = true;
        _definedTextV2Calls = 0;
        _definedTextV2Entries.Clear();
        string name = net.DefinedText("dt_forms", d =>
        {
            d.Entry("A kind guest.", when: me => me.HasTrait("kind"), weight: 2);
            d.Entry(me => "guest", when: me => !me.IsAi, weight: 3);
            d.Entry("hearthlight_loc_key");
            d.Fallback("A stranger.");
            d.Random = false;
        });
        Check(name == "dt_forms" && _definedTextV2Calls == 1 &&
              _definedTextV2Kind == "defined_text" && _definedTextV2Mod == "regtest" &&
              _definedTextV2Name == "dt_forms",
            "net.DefinedText hands the provider name, kind and mod to RegisterDefinedTextV2");
        Check(_definedTextV2Entries.Count == 3 &&
              _definedTextV2Entries[0].Text == "A kind guest." &&
              _definedTextV2Entries[0].TextBody == 0 &&
              _definedTextV2Entries[0].TriggerBody != 0 &&
              _definedTextV2Entries[0].TriggerState != 0 &&
              _definedTextV2Entries[0].Weight == 2,
            "a literal string entry carries its text, when predicate and weight to the host");
        Check(_definedTextV2Entries[1].Text is null &&
              _definedTextV2Entries[1].TextBody != 0 &&
              _definedTextV2Entries[1].TextState != 0 &&
              _definedTextV2Entries[1].Weight == 3,
            "a Func<Character,string> entry carries a text callback body and state, not a text key");
        Check(_definedTextV2Entries[2].Text == "hearthlight_loc_key" &&
              _definedTextV2Entries[2].TextBody == 0 &&
              _definedTextV2Entries[2].TriggerBody == 0,
            "a localisation-key entry stays a static key with an unconditional trigger");
        Check(_definedTextV2FallbackText == "A stranger." &&
              _definedTextV2FallbackBody == 0 && _definedTextV2Random == 0,
            "Fallback(string) is carried as static fallback text and Random = false as 0");

        var textCallback = (delegate* unmanaged[Cdecl]<nint, nint, nint>)
            _definedTextV2Entries[1].TextBody;
        nint answer = textCallback(FakeCharacter, _definedTextV2Entries[1].TextState);
        Check(answer != 0 && Marshal.PtrToStringUTF8(answer) == "guest",
            "the text callback thunk answers the scope's string, pinned as UTF-8");

        _logLines.Clear();
        net.DefinedText("dt_throw", d => d.Entry(me => throw new InvalidOperationException(
            "dt boom")));
        nint throwBody = _definedTextV2Entries[0].TextBody;
        nint throwState = _definedTextV2Entries[0].TextState;
        var throwCallback = (delegate* unmanaged[Cdecl]<nint, nint, nint>)throwBody;
        nint first = throwCallback(FakeCharacter, throwState);
        nint second = throwCallback(FakeCharacter, throwState);
        Check(first == 0 && second == 0,
            "a throwing text callback answers no string and does not escape the thunk");
        int logged = _logLines.FindAll(line =>
            line.Contains("defined_text 'dt_throw' slot 'entry 1 text' threw",
                StringComparison.Ordinal)).Count;
        Check(logged == 1,
            "a throwing text callback logs once for its provider entry, not once per render (got " +
            logged + ")");

        net.DefinedText("dt_callback_fallback", d =>
        {
            d.Entry("only_entry");
            d.Fallback(me => "fallback");
        });
        Check(_definedTextV2FallbackBody != 0 && _definedTextV2FallbackState != 0 &&
              _definedTextV2FallbackText.Length == 0,
            "Fallback(Func<Character,string>) is carried as a callback body and state");
        var fallbackCallback = (delegate* unmanaged[Cdecl]<nint, nint, nint>)
            _definedTextV2FallbackBody;
        nint fallbackAnswer =
            fallbackCallback(FakeCharacter, _definedTextV2FallbackState);
        Check(Marshal.PtrToStringUTF8(fallbackAnswer) == "fallback",
            "the fallback callback thunk answers the scope's string");

        _accept = false;
        int bodiesBefore = Bodies().Count;
        net.DefinedText("dt_refused", d => d.Entry(me => "refused"));
        nint refusedState = _definedTextV2Entries[0].TextState;
        Check(refusedState != 0 && !Alive(refusedState) && Bodies().Count == bodiesBefore,
            "a refused defined_text registration releases its text callback state");
        _accept = true;
        _logLines.Clear();
    }

    private static void CheckContentName(string returned, string expected, string what)
    {
        Check(returned == expected, what + " answers the name it was declared with (got '" + returned + "')");
        Check(_declaredName == returned,
            what + " filed the returned name with the host (returned '" + returned +
            "', host saw '" + _declaredName + "')");
    }

    /// <summary>The integer a captured declaration carried for one script key, or long.MinValue.</summary>
    private static long CapturedInt(string name)
    {
        foreach (CapturedField field in _declaredFields)
        {
            if (field.Name == name)
                return field.Integer;
        }
        return long.MinValue;
    }

    /// <summary>The wire type a captured declaration carried for one script key, or -1.</summary>
    private static int CapturedFieldType(string name)
    {
        foreach (CapturedField field in _declaredFields)
        {
            if (field.Name == name)
                return field.Type;
        }
        return -1;
    }

    /// <summary>One DeclaredField decoded while the call is live.</summary>
    private readonly struct CapturedField
    {
        internal CapturedField(string name, int type, long integer, string? text,
            string[]? items)
        {
            Name = name;
            Type = type;
            Integer = integer;
            Text = text;
            Items = items;
        }

        internal string Name { get; }

        internal int Type { get; }

        internal long Integer { get; }

        internal string? Text { get; }

        internal string[]? Items { get; }
    }

    /// <summary>The DeclaredField wire record (48 bytes, standard-layout) the host receives.</summary>
    [StructLayout(LayoutKind.Sequential)]
    private struct DeclaredFieldWire
    {
        public nint Field;
        public int Type;
        public int Reserved;
        public long Integer;
        public nint Text;
        public nint Items;
        public int ItemCount;
        public int ItemsReserved;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInDeclareContent(nint kind, nint modId, nint name, int order,
        int hasOrder, nint fields, int fieldCount)
    {
        _declaredKind = Marshal.PtrToStringUTF8(kind) ?? "";
        _declaredMod = Marshal.PtrToStringUTF8(modId) ?? "";
        _declaredName = Marshal.PtrToStringUTF8(name) ?? "";
        _declaredOrder = order;
        _declaredHasOrder = hasOrder;
        _declaredCalls += 1;

        _declaredFields.Clear();
        for (int index = 0; index < fieldCount; ++index)
        {
            DeclaredFieldWire wire = ((DeclaredFieldWire*)fields)[index];
            string fieldName = Marshal.PtrToStringUTF8(wire.Field) ?? "";
            string? text = wire.Text != 0 ? Marshal.PtrToStringUTF8(wire.Text) : null;
            string[]? items = null;
            if (wire.Items != 0 && wire.ItemCount > 0)
            {
                items = new string[wire.ItemCount];
                for (int item = 0; item < wire.ItemCount; ++item)
                {
                    nint pointer = ((nint*)wire.Items)[item];
                    items[item] = Marshal.PtrToStringUTF8(pointer) ?? "";
                }
            }
            _declaredFields.Add(new CapturedField(fieldName, wire.Type, wire.Integer, text, items));
        }
        return _accept ? 1 : 0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInReadContentFields(nint kindUtf8, nint nameUtf8, nint outBuffer,
        int outCapacity, int* outWrittenBytes)
    {
        _contentReadCalls += 1;
        _contentReadKind = Marshal.PtrToStringUTF8(kindUtf8) ?? "";
        _contentReadName = Marshal.PtrToStringUTF8(nameUtf8) ?? "";
        byte[] data = _contentReadBuffer;
        if (outWrittenBytes != null) *outWrittenBytes = data.Length;
        if (data.Length == 0)
            return 1;
        if (outBuffer == 0 || outCapacity < data.Length)
            return 4;
        Marshal.Copy(data, 0, outBuffer, data.Length);
        return 0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInSetSuccessionVotingBlock(nint modId, nint name, int slot, int factor,
        int hasMaxAmount, int maxAmount, nint body, nint state, nint specs, int count)
    {
        _votingBlockCalls += 1;
        _votingBlockSlots.Add(slot);
        _votingBlockFactors.Add(factor);
        _votingBlockMax.Add(hasMaxAmount != 0 ? maxAmount : -1);
        return slot >= 0 && slot <= 2 && count >= 0 && (count == 0 || specs != 0) &&
               (body == 0) == (state == 0)
            ? (byte)1
            : (byte)0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInSetContentWeightedBlock(nint kind, nint modId, nint name,
        nint field, int factor, nint body, nint state, nint specs, int count)
    {
        _contentBlockCalls += 1;
        _contentBlockKind = Marshal.PtrToStringUTF8(kind) ?? "";
        _contentBlockMod = Marshal.PtrToStringUTF8(modId) ?? "";
        _contentBlockName = Marshal.PtrToStringUTF8(name) ?? "";
        _contentBlockField = Marshal.PtrToStringUTF8(field) ?? "";
        _contentBlockFactor = factor;
        return count >= 0 && (count == 0 || specs != 0) && (body == 0) == (state == 0)
            ? (byte)1
            : (byte)0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInSetContentWeightedBlockFloat(nint kind, nint modId, nint name,
        nint field, float factor, nint body, nint state, nint specs, int count)
    {
        _contentBlockFloatCalls += 1;
        _contentBlockFloatKind = Marshal.PtrToStringUTF8(kind) ?? "";
        _contentBlockFloatMod = Marshal.PtrToStringUTF8(modId) ?? "";
        _contentBlockFloatName = Marshal.PtrToStringUTF8(name) ?? "";
        _contentBlockFloatField = Marshal.PtrToStringUTF8(field) ?? "";
        _contentBlockFloatFactor = factor;
        return count >= 0 && (count == 0 || specs != 0) && (body == 0) == (state == 0)
            ? (byte)1
            : (byte)0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInRegisterScoreValue(nint name, int mode, nint body, nint state)
    {
        ++_scoreValueCalls;
        _tableCalls.Add("score_value");
        _scoreValueName = Marshal.PtrToStringUTF8(name) ?? string.Empty;
        _scoreValueMode = mode;
        _scoreValueBody = body;
        _scoreValueState = state;
        return _scoreValueAccept ? (byte)1 : (byte)0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInHasScoreValue(nint name)
    {
        ++_hasScoreValueCalls;
        _hasScoreValueName = Marshal.PtrToStringUTF8(name) ?? string.Empty;
        return _hasScoreValueAnswer;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInRegisterModifierProvider(nint id, nint body, nint state)
    {
        ++_providerCalls;
        _tableCalls.Add("modifier_provider");
        _providerId = Marshal.PtrToStringUTF8(id) ?? string.Empty;
        _providerBody = body;
        _providerState = state;
        return _providerAccept ? (byte)1 : (byte)0;
    }

    // The host's contribution sink: copies the name and the 191 slots before the next call.
    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void StandInProviderSink(nint sinkState, nint name, nint milli)
    {
        var slots = new int[ModifierBlock.SlotCount];
        Marshal.Copy(milli, slots, 0, ModifierBlock.SlotCount);
        _delivered.Add((Marshal.PtrToStringUTF8(name) ?? string.Empty, slots));
    }

    // Calls the provider body the stand-in was handed, the way the character recalculation
    // will: one character, the sink above, and the delivered count back.
    private static int CallProviderBody(nint character)
    {
        _delivered.Clear();
        if (_providerBody == 0)
            return 0;
        var body = (delegate* unmanaged[Cdecl]<nint, nint, nint, nint, int>)_providerBody;
        return body(character, _providerState, (nint)(delegate* unmanaged[Cdecl]<nint, nint, nint, void>)&StandInProviderSink, 0);
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInSetSuccessionVotingStances(nint modId, nint name, nint stances,
        int count)
    {
        _votingStanceCalls += 1;
        _votingStanceCount = count;
        return count >= 0 && (count == 0 || stances != 0) ? (byte)1 : (byte)0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInSetDefinitionClause(nint kind, nint modId, nint name, nint field,
        int mode, nint body, nint state)
    {
        _definitionClauseCalls += 1;
        _definitionClauseKind = Marshal.PtrToStringUTF8(kind) ?? "";
        _definitionClauseMod = Marshal.PtrToStringUTF8(modId) ?? "";
        _definitionClauseName = Marshal.PtrToStringUTF8(name) ?? "";
        _definitionClauseField = Marshal.PtrToStringUTF8(field) ?? "";
        _definitionClauseMode = mode;
        return body != 0 && state != 0 && (mode == 0 || mode == 1) ? (byte)1 : (byte)0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInSetLawClause(nint modId, nint name, int slot, float factor,
        nint body, nint state, nint specs, int count, int yesThreshold, int showMaybe)
    {
        _lawClauseCalls += 1;
        _lawClauseSlots.Add(slot);
        return slot >= 0 && slot <= 6 && count >= 0 && (count == 0 || specs != 0) &&
               showMaybe >= -1 && showMaybe <= 1 ? (byte)1 : (byte)0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInRegisterAction(nint name, nint body, nint state)
    {
        _tableCalls.Add("action");
        _registeredName = Marshal.PtrToStringUTF8(name) ?? string.Empty;
        _body = body;
        _state = state;
        return _accept ? (byte)1 : (byte)0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInRegisterTrigger(nint name, int kind, nint body, nint state) =>
        StandInRegisterKind("trigger", name, kind, body, state);

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInRegisterEffect(nint name, int kind, nint body, nint state) =>
        StandInRegisterKind("effect", name, kind, body, state);

    private static byte StandInRegisterKind(string label, nint name, int kind, nint body, nint state)
    {
        _tableCalls.Add(label);
        _registeredName = Marshal.PtrToStringUTF8(name) ?? string.Empty;
        _body = body;
        _state = state;
        return _accept ? (byte)1 : (byte)0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInRegisterTriggerOverride(nint name, int wrap, nint body, nint state) =>
        StandInRegisterOverrideKind(name, wrap, body, state);

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInRegisterEffectOverride(nint name, int wrap, nint body, nint state) =>
        StandInRegisterOverrideKind(name, wrap, body, state);

    private static byte StandInRegisterOverrideKind(nint name, int wrap, nint body, nint state)
    {
        _tableCalls.Add("override");
        _registeredName = Marshal.PtrToStringUTF8(name) ?? string.Empty;
        _body = body;
        _state = state;
        return _accept ? (byte)1 : (byte)0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInRegisterBuilding(nint kind, nint modId, nint name, int order,
        int hasOrder, nint fields, int fieldCount, nint potentialBody, nint potentialState,
        nint triggerBody, nint triggerState)
    {
        _declaredKind = Marshal.PtrToStringUTF8(kind) ?? "";
        _declaredMod = Marshal.PtrToStringUTF8(modId) ?? "";
        _declaredName = Marshal.PtrToStringUTF8(name) ?? "";
        _declaredOrder = order;
        _declaredHasOrder = hasOrder;
        _declaredCalls += 1;
        _buildingPotentialBody = potentialBody;
        _buildingPotentialState = potentialState;
        _buildingTriggerBody = triggerBody;
        _buildingTriggerState = triggerState;

        _declaredFields.Clear();
        for (int index = 0; index < fieldCount; ++index)
        {
            DeclaredFieldWire wire = ((DeclaredFieldWire*)fields)[index];
            string fieldName = Marshal.PtrToStringUTF8(wire.Field) ?? "";
            string? text = wire.Text != 0 ? Marshal.PtrToStringUTF8(wire.Text) : null;
            string[]? items = null;
            if (wire.Items != 0 && wire.ItemCount > 0)
            {
                items = new string[wire.ItemCount];
                for (int item = 0; item < wire.ItemCount; ++item)
                {
                    nint pointer = ((nint*)wire.Items)[item];
                    items[item] = Marshal.PtrToStringUTF8(pointer) ?? "";
                }
            }
            _declaredFields.Add(new CapturedField(fieldName, wire.Type, wire.Integer, text, items));
        }
        return 1;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInRegisterMinorTitle(nint kind, nint modId, nint name, int order,
        int hasOrder, nint fields, int fieldCount, nint holdBody, nint holdState, nint grantBody,
        nint grantState, nint gainBody, nint gainState, nint loseBody, nint loseState)
    {
        _declaredKind = Marshal.PtrToStringUTF8(kind) ?? "";
        _declaredMod = Marshal.PtrToStringUTF8(modId) ?? "";
        _declaredName = Marshal.PtrToStringUTF8(name) ?? "";
        _declaredOrder = order;
        _declaredHasOrder = hasOrder;
        _declaredCalls += 1;
        _minorTitleHoldBody = holdBody;
        _minorTitleGrantBody = grantBody;
        _minorTitleGainBody = gainBody;
        _minorTitleLoseBody = loseBody;
        _declaredFields.Clear();
        for (int index = 0; index < fieldCount; ++index)
        {
            DeclaredFieldWire wire = ((DeclaredFieldWire*)fields)[index];
            string fieldName = Marshal.PtrToStringUTF8(wire.Field) ?? "";
            _declaredFields.Add(new CapturedField(fieldName, wire.Type, wire.Integer, null, null));
        }
        return 1;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInRegisterDecision(nint name, nint potentialBody, nint potentialState,
        nint allowBody, nint allowState, nint effectBody, nint effectState)
    {
        _tableCalls.Add("decision");
        _decisionName = Marshal.PtrToStringUTF8(name) ?? string.Empty;
        _decisionBody = potentialBody;
        _decisionState = potentialState;
        _decisionEffectBody = effectBody;
        _decisionEffectState = effectState;
        return _accept ? (byte)1 : (byte)0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInRegisterDecisionScoped(nint name, nint potentialBody,
        nint potentialState, nint allowBody, nint allowState, nint effectBody, nint effectState,
        nint spec)
    {
        _tableCalls.Add("decision");
        _decisionName = Marshal.PtrToStringUTF8(name) ?? string.Empty;
        _decisionBody = potentialBody;
        _decisionState = potentialState;
        _decisionEffectBody = effectBody;
        _decisionEffectState = effectState;
        if (spec != 0)
        {
            Ck2NetRuntime.DecisionScopeSpecNative scope =
                *(Ck2NetRuntime.DecisionScopeSpecNative*)spec;
            ++_decisionScopedCalls;
            _decisionSection = scope.SectionToken;
            _decisionFromPotential = scope.FromPotentialBody;
            _decisionSpecFilter = scope.Filter == 0 ? string.Empty : Marshal.PtrToStringUTF8(scope.Filter) ?? string.Empty;
            _decisionSpecThirdPartyFrom = scope.ThirdPartyFrom;
            _decisionSpecAcceptance = scope.AcceptanceThreshold;
        }
        return _accept ? (byte)1 : (byte)0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInSetDecisionFields(nint name, nint filter, nint aiTargetFilter,
        nint buttonName)
    {
        _decisionFieldName = name == 0 ? string.Empty : Marshal.PtrToStringUTF8(name) ?? string.Empty;
        _decisionFieldFilter = filter == 0 ? string.Empty : Marshal.PtrToStringUTF8(filter) ?? string.Empty;
        _decisionFieldAiTarget = aiTargetFilter == 0 ? string.Empty : Marshal.PtrToStringUTF8(aiTargetFilter) ?? string.Empty;
        _decisionFieldButton = buttonName == 0 ? string.Empty : Marshal.PtrToStringUTF8(buttonName) ?? string.Empty;
        ++_decisionFieldCalls;
        return _accept ? (byte)1 : (byte)0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInSetDecisionHighPriority(nint name, int highPriority)
    {
        _decisionHighPriorityName = name == 0 ? string.Empty : Marshal.PtrToStringUTF8(name) ?? string.Empty;
        _decisionHighPriorityValue = highPriority;
        ++_decisionHighPriorityCalls;
        return _accept ? (byte)1 : (byte)0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInSetEffectTooltip(nint name, int optionIndex, int shape, nint textKey)
    {
        ++_tooltipCalls;
        _tooltipOptionIndex = optionIndex;
        _tooltipShape = shape;
        _tooltipText = textKey == 0 ? null : Marshal.PtrToStringUTF8(textKey);
        return (byte)1;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInSetDecisionConditionTooltip(nint name, nint textKey)
    {
        ++_conditionTooltipCalls;
        _conditionTooltipName = name == 0 ? string.Empty : Marshal.PtrToStringUTF8(name) ?? string.Empty;
        _conditionTooltipText = textKey == 0 ? null : Marshal.PtrToStringUTF8(textKey);
        return _accept && !_rejectConditionTooltip ? (byte)1 : (byte)0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInSetEffectStatements(nint name, int optionIndex, nint statements,
        int count)
    {
        var call = new StatementCallRecord
        {
            Name = Marshal.PtrToStringUTF8(name) ?? string.Empty,
            OptionIndex = optionIndex,
        };
        for (int index = 0; index < count; ++index)
        {
            Ck2NetRuntime.EffectStatementSpecNative spec =
                ((Ck2NetRuntime.EffectStatementSpecNative*)statements)[index];
            call.Nodes.Add(new StatementNodeRecord
            {
                Kind = spec.Kind,
                Children = spec.Children,
                HasBody = spec.Body != 0,
                TextKey = spec.TextKey == 0 ? null : Marshal.PtrToStringUTF8(spec.TextKey),
            });
        }
        _statementCalls.Add(call);
        return _accept ? (byte)1 : (byte)0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInRegisterEvent(nint name, nint titleKey, nint descKey, nint triggerBody,
        nint triggerState, int hideWindow, nint specs, int count)
    {
        CaptureOptions(specs, count);
        return _accept ? (byte)1 : (byte)0;
    }

    // The option array is valid only for the call, so the body/state pairs are copied now.
    private static void CaptureOptions(nint specs, int count)
    {
        if (count > 0)
        {
            EventOptionSpec option = ((EventOptionSpec*)specs)[0];
            _eventOptionBody = option.Body;
            _eventOptionState = option.State;
        }
        if (count > 1)
        {
            EventOptionSpec option = ((EventOptionSpec*)specs)[1];
            _eventSecondOptionBody = option.Body;
            _eventSecondOptionState = option.State;
        }
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInRegisterEventNamespace(nint name)
    {
        ++_namespaceCalls;
        _tableCalls.Add("namespace");
        return _namespaceBase;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInRegisterEventAt(nint name, nint namespaceName, int ordinal, nint titleKey,
        nint descKey, nint triggerBody, nint triggerState, int hideWindow, nint specs, int count)
    {
        _eventAtName = Marshal.PtrToStringUTF8(name) ?? string.Empty;
        _tableCalls.Add("event:" + _eventAtName);
        ++_eventAtCalls;
        CaptureOptions(specs, count);
        return _accept ? (byte)1 : (byte)0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInSetEventVisuals(nint name, nint picture, nint border)
    {
        _eventPicture = picture != 0 ? Marshal.PtrToStringUTF8(picture) ?? "" : string.Empty;
        _eventBorder = border != 0 ? Marshal.PtrToStringUTF8(border) ?? "" : string.Empty;
        return _accept ? (byte)1 : (byte)0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInSetEventKind(nint name, int kind)
    {
        ++_eventKindCalls;
        _eventKind = kind;
        return _accept ? (byte)1 : (byte)0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInSetEventTriggeredOnly(nint name, int triggeredOnly)
    {
        _lastEventEntry = "triggered-only";
        ++_eventTriggeredOnlyCalls;
        _eventTriggeredOnlyValue = triggeredOnly;
        return _accept ? (byte)1 : (byte)0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInSetEventTime(nint name, int timeKind, int timeDays)
    {
        _lastEventEntry = "time";
        ++_eventTimeCalls;
        _eventTimeKind = timeKind;
        _eventTimeDays = timeDays;
        return _accept ? (byte)1 : (byte)0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInSetEventTimeModifiers(nint name, nint specs, int count)
    {
        ++_eventTimeModifierCalls;
        _eventTimeModifierCount = count;
        _eventTimeModifierFactors.Clear();
        _eventTimeModifierBodies.Clear();
        for (int index = 0; index < count; index += 1)
        {
            EventTimeModifierSpec spec = ((EventTimeModifierSpec*)specs)[index];
            _eventTimeModifierFactors.Add(spec.Factor);
            _eventTimeModifierBodies.Add(spec.Body != 0);
        }
        return _accept ? (byte)1 : (byte)0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInSetDecisionExtra(nint name, int slotKind, float factor, nint body,
        nint state, nint specs, int count)
    {
        ++_decisionExtraCalls;
        _decisionExtraSlot = slotKind;
        _decisionExtraFactor = factor;
        _decisionExtraCount = count;
        if (slotKind == 1)
        {
            _aiWillDoFactor = factor;
            _aiWillDoCount = count;
        }
        return _accept ? (byte)1 : (byte)0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInSetEventOptionScore(nint name, int optionIndex, float factor,
        nint body, nint state, nint specs, int count)
    {
        ++_optionScoreCalls;
        _optionScoreIndex = optionIndex;
        _optionScoreFactor = factor;
        _optionScoreCount = count;
        return _accept ? (byte)1 : (byte)0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInRegisterDefinedText(nint kind, nint modId, nint name, nint entries,
        int entryCount, nint fallback, byte random)
    {
        _declaredKind = Marshal.PtrToStringUTF8(kind) ?? "";
        _declaredMod = Marshal.PtrToStringUTF8(modId) ?? "";
        _declaredName = Marshal.PtrToStringUTF8(name) ?? "";
        _declaredCalls += 1;
        return 1;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static unsafe byte StandInRegisterDefinedTextV2(nint kind, nint modId, nint name,
        nint entries, int entryCount, nint fallbackText, nint fallbackBody, nint fallbackState,
        byte random)
    {
        _definedTextV2Calls += 1;
        _definedTextV2Kind = Marshal.PtrToStringUTF8(kind) ?? "";
        _definedTextV2Mod = Marshal.PtrToStringUTF8(modId) ?? "";
        _definedTextV2Name = Marshal.PtrToStringUTF8(name) ?? "";
        _declaredKind = _definedTextV2Kind;
        _declaredMod = _definedTextV2Mod;
        _declaredName = _definedTextV2Name;
        _declaredCalls += 1;
        _definedTextV2Entries.Clear();
        var pointer = (Ck2NetRuntime.DefinedTextEntrySpecV2Native*)entries;
        for (int index = 0; index < entryCount; ++index)
        {
            Ck2NetRuntime.DefinedTextEntrySpecV2Native entry = pointer[index];
            _definedTextV2Entries.Add((
                entry.Text != 0 ? Marshal.PtrToStringUTF8(entry.Text) : null,
                entry.TextBody, entry.TextState, entry.TriggerBody, entry.TriggerState,
                entry.Weight));
        }
        _definedTextV2FallbackText =
            fallbackText != 0 ? Marshal.PtrToStringUTF8(fallbackText) ?? "" : "";
        _definedTextV2FallbackBody = fallbackBody;
        _definedTextV2FallbackState = fallbackState;
        _definedTextV2Random = random;
        return _accept ? (byte)1 : (byte)0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInFireEvent(nint name, nint character)
    {
        ++_fireEventCalls;
        _fireEventName = Marshal.PtrToStringUTF8(name) ?? string.Empty;
        return _accept ? (byte)1 : (byte)0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInAddActionEvent(nint actionName, nint eventName)
    {
        ++_actionEventCalls;
        _tableCalls.Add("add_action_event");
        _actionEventName = Marshal.PtrToStringUTF8(actionName) ?? string.Empty;
        _actionEventEventName = Marshal.PtrToStringUTF8(eventName) ?? string.Empty;
        return _accept ? (byte)1 : (byte)0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInGetId(nint character) => FakeCharacterId;

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInContentLookup(nint kind, nint name, int* outId)
    {
        ++_contentLookupCalls;
        _contentLookupKind = Marshal.PtrToStringUTF8(kind) ?? string.Empty;
        _contentLookupName = Marshal.PtrToStringUTF8(name) ?? string.Empty;
        if (outId != null)
            *outId = _contentLookupStatus == 1 ? _contentLookupId : -1;
        return _contentLookupStatus;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInHasTraitId(nint character, int id)
    {
        ++_hasTraitIdCalls;
        _hasTraitIdCharacter = character;
        _hasTraitIdValue = id;
        return _hasTraitIdAnswer;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInInvalidateModifiers(nint character)
    {
        ++_invalidateCalls;
        _invalidateCharacter = character;
        return _invalidateAnswer;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void StandInLog(int level, byte* text, int length)
    {
        _logLines.Add(text != null && length > 0
            ? Marshal.PtrToStringUTF8((nint)text, length) ?? ""
            : "");
    }

    private static string Calls()
    {
        if (_statementCalls.Count == 0)
            return "(no statement calls)";
        var lines = new List<string>();
        foreach (StatementCallRecord call in _statementCalls)
        {
            var nodes = new List<string>();
            foreach (StatementNodeRecord node in call.Nodes)
            {
                nodes.Add($"{node.Kind}:{node.Children}:{(node.HasBody ? "body" : "-")}:" +
                          (node.TextKey ?? "-"));
            }
            lines.Add($"{call.Name}@{call.OptionIndex}[{string.Join(",", nodes)}]");
        }
        return string.Join(" ", lines);
    }

    /// <summary>Whether a state handle is still a live GCHandle: a released one throws.</summary>
    private static bool Alive(nint state)
    {
        if (state == 0)
            return false;
        try
        {
            return GCHandle.FromIntPtr(state).Target is not null;
        }
        catch (InvalidOperationException)
        {
            return false;
        }
    }

    private static IDictionary Bodies() =>
        (IDictionary)BodiesField.GetValue(null)!;

    private static IReadOnlyList<(string ModId, string Id)> ModifierProviders() =>
        Ck2NetRuntime.ModifierProviders;

    private static bool ProviderListed(string modId, string id)
    {
        foreach ((string ModId, string Id) pair in ModifierProviders())
            if (pair.ModId == modId && pair.Id == id)
                return true;
        return false;
    }

    private static void Check(bool ok, string what)
    {
        Console.WriteLine("  " + (ok ? "ok   " : "FAIL ") + " " + what);
        if (!ok)
            _failures++;
    }
}
