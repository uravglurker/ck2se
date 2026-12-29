import { useCallback, useEffect, useMemo, useRef, useState } from "react"
import { createBackend } from "../lib/api"
import { bridgeOn, bridgeOnMessage, bridgeReady, bridgeSend, isReloadMessageType } from "../lib/bridge"
import { buildConflictMap, computeConflicts } from "../lib/conflicts"
import { blurEditableFocus } from "../lib/focus"
import { isRecord, readString } from "../lib/guards"
import { errorMessage, resolveActionLabel } from "../lib/presentation"
import { applyActionsReply, clearStagedAction, getDirtyEdits, mergeAction, stageChord, stageReset } from "../lib/staged"
import type {
    IKoAction,
    IKoActionsResponse,
    IKoBackend,
    IKoBridgeMessage,
    IKoCaptureFailure,
    IKoConflictView,
    IKoFeedback,
    IKoLabelsResponse,
    IKoPreset,
    IKoStagedMap,
} from "../types/keybind"

export interface IKoKeybindingsController {
    loading: boolean
    loadError: string | null
    mock: boolean
    available: boolean
    apiLastError: string | null
    toggle: string
    actions: IKoAction[]
    presets: IKoPreset[]
    labels: IKoLabelsResponse
    staged: IKoStagedMap
    conflictViews: Map<string, IKoConflictView>
    dirtyCount: number
    feedback: IKoFeedback | null
    busy: boolean
    armedActionId: string | null
    captureFailure: IKoCaptureFailure | null
    armCapture: (actionId: string) => void
    cancelCapture: () => void
    completeCapture: (actionId: string, chord: string) => void
    reportCaptureFailure: (actionId: string, message: string | null) => void
    resetRow: (actionId: string) => void
    resetAll: () => Promise<void>
    applyPreset: (presetId: string) => Promise<void>
    save: () => Promise<void>
    discard: () => void
    dismissFeedback: () => void
}

const EMPTY_LABELS: IKoLabelsResponse = { labels: {}, groups: {} }

export const useKeybindings = (): IKoKeybindingsController => {
    const backendRef = useRef<IKoBackend | null>(null)
    const [mock, setMock] = useState(false)
    const [loading, setLoading] = useState(true)
    const [loadError, setLoadError] = useState<string | null>(null)
    const [actionsState, setActionsState] = useState<IKoActionsResponse | null>(null)
    const [presets, setPresets] = useState<IKoPreset[]>([])
    const [labels, setLabels] = useState<IKoLabelsResponse>(EMPTY_LABELS)
    const [staged, setStaged] = useState<IKoStagedMap>({})
    const [armedActionId, setArmedActionId] = useState<string | null>(null)
    const [captureFailure, setCaptureFailure] = useState<IKoCaptureFailure | null>(null)
    const [busy, setBusy] = useState(false)
    const [feedback, setFeedback] = useState<IKoFeedback | null>(null)

    const actions = useMemo(() => actionsState?.actions ?? [], [actionsState])
    const toggle = actionsState?.toggle ?? ""
    const available = actionsState?.available ?? false
    const apiLastError = actionsState?.lastError ?? null

    const actionsRef = useRef<IKoAction[]>([])
    const armedRef = useRef<string | null>(null)
    const busyRef = useRef(false)
    const stagedRef = useRef<IKoStagedMap>({})

    useEffect(() => {
        actionsRef.current = actions
    }, [actions])

    useEffect(() => {
        armedRef.current = armedActionId
    }, [armedActionId])

    useEffect(() => {
        busyRef.current = busy
    }, [busy])

    useEffect(() => {
        stagedRef.current = staged
    }, [staged])

    useEffect(() => {
        let cancelled = false
        const load = async (): Promise<void> => {
            setLoading(true)
            try {
                const result = await createBackend()
                if (cancelled) return
                backendRef.current = result.backend
                setMock(result.backend.mode === "mock")
                const [presetList, labelsResponse] = await Promise.all([
                    result.backend.fetchPresets().catch((): IKoPreset[] => []),
                    result.backend.fetchLabels().catch((): IKoLabelsResponse => EMPTY_LABELS),
                ])
                if (cancelled) return
                setActionsState(result.initialActions)
                setPresets(presetList)
                setLabels(labelsResponse)
                setLoadError(null)
            } catch (error) {
                if (!cancelled) setLoadError(errorMessage(error))
            } finally {
                if (!cancelled) setLoading(false)
            }
        }
        void load()
        return () => {
            cancelled = true
        }
    }, [])

    const refresh = useCallback(async (clearEdits: boolean, showError: boolean): Promise<void> => {
        const current = backendRef.current
        if (!current) return
        try {
            const [actionsResponse, presetList, labelsResponse] = await Promise.all([
                current.fetchActions(),
                current.fetchPresets().catch((): IKoPreset[] => []),
                current.fetchLabels().catch((): IKoLabelsResponse => EMPTY_LABELS),
            ])
            setActionsState(actionsResponse)
            setPresets(presetList)
            setLabels(labelsResponse)
            setLoadError(null)
            if (clearEdits) setStaged({})
        } catch (error) {
            if (showError) setFeedback({ tone: "error", text: `Reload failed: ${errorMessage(error)}` })
        }
    }, [])

    const completeCapture = useCallback((actionId: string, chord: string): void => {
        const action = actionsRef.current.find(item => item.id === actionId)
        if (!action) return
        setStaged(current => stageChord(current, action, chord))
        setArmedActionId(current => (current === actionId ? null : current))
        setCaptureFailure(null)
        setFeedback(null)
    }, [])

    const armCapture = useCallback((actionId: string): void => {
        if (busyRef.current) return
        const action = actionsRef.current.find(item => item.id === actionId)
        if (!action) return
        setCaptureFailure(null)
        if (armedRef.current !== actionId) {
            blurEditableFocus()
            bridgeSend("keybind-capture", { actionId })
        }
        setArmedActionId(actionId)
    }, [])

    const cancelCapture = useCallback((): void => {
        setArmedActionId(null)
        setCaptureFailure(null)
    }, [])

    const reportCaptureFailure = useCallback((actionId: string, message: string | null): void => {
        setCaptureFailure(message === null ? null : { actionId, message })
    }, [])

    const resetRow = useCallback((actionId: string): void => {
        if (busyRef.current) return
        const action = actionsRef.current.find(item => item.id === actionId)
        if (!action) return
        setArmedActionId(null)
        setCaptureFailure(null)
        setStaged(current => stageReset(current, action))
    }, [])

    const resetAll = useCallback(async (): Promise<void> => {
        const current = backendRef.current
        if (!current || busyRef.current) return
        setArmedActionId(null)
        setCaptureFailure(null)
        busyRef.current = true
        setBusy(true)
        try {
            const reply = await current.resetAll()
            setActionsState(state => (state ? applyActionsReply(state, reply) : state))
            setStaged({})
            setFeedback({ tone: "ok", text: "All keybindings reset to their defaults." })
        } catch (error) {
            setFeedback({ tone: "error", text: `Reset failed: ${errorMessage(error)}` })
        } finally {
            busyRef.current = false
            setBusy(false)
        }
    }, [])

    const applyPreset = useCallback(
        async (presetId: string): Promise<void> => {
            const current = backendRef.current
            if (!current || busyRef.current) return
            const preset = presets.find(item => item.id === presetId)
            if (!preset) return
            setArmedActionId(null)
            setCaptureFailure(null)
            busyRef.current = true
            setBusy(true)
            try {
                const reply = await current.applyPreset(presetId)
                setActionsState(state => (state ? applyActionsReply(state, reply) : state))
                setStaged({})
                setFeedback({ tone: "ok", text: `Preset applied: ${preset.name}.` })
            } catch (error) {
                setFeedback({ tone: "error", text: `Preset failed: ${errorMessage(error)}` })
            } finally {
                busyRef.current = false
                setBusy(false)
            }
        },
        [presets]
    )

    const save = useCallback(async (): Promise<void> => {
        const current = backendRef.current
        if (!current || busyRef.current) return
        const edits = getDirtyEdits(actionsRef.current, stagedRef.current)
        if (edits.length === 0) return
        setArmedActionId(null)
        setCaptureFailure(null)
        busyRef.current = true
        setBusy(true)
        let applied = 0
        let needsRefetch = false
        try {
            for (const edit of edits) {
                const reply =
                    edit.kind === "reset"
                        ? await current.resetAction(edit.actionId)
                        : await current.setChord(edit.actionId, edit.chord)
                const updated = reply.action
                if (updated) {
                    setActionsState(state =>
                        state
                            ? { ...state, actions: mergeAction(state.actions, updated), conflicts: reply.conflicts }
                            : state
                    )
                } else {
                    needsRefetch = true
                }
                applied += 1
                setStaged(state => clearStagedAction(state, edit.actionId))
            }
            if (needsRefetch) {
                const fresh = await current.fetchActions()
                setActionsState(state =>
                    state ? { ...state, actions: fresh.actions, conflicts: fresh.conflicts } : state
                )
            }
            setFeedback({ tone: "ok", text: `Saved ${applied} ${applied === 1 ? "change" : "changes"}.` })
        } catch (error) {
            setFeedback({ tone: "error", text: `Save failed: ${errorMessage(error)}` })
        } finally {
            busyRef.current = false
            setBusy(false)
        }
    }, [])

    const discard = useCallback((): void => {
        setArmedActionId(null)
        setCaptureFailure(null)
        setStaged({})
        setFeedback(null)
    }, [])

    const dismissFeedback = useCallback((): void => {
        setFeedback(null)
    }, [])

    const handleMessage = useCallback(
        (message: IKoBridgeMessage): void => {
            if (message.type === "keybind-capture") {
                if (!isRecord(message.data)) return
                const armed = armedRef.current
                if (armed === null) return
                const actionId = readString(message.data.actionId)
                if (actionId !== "" && actionId !== armed) return
                const status = readString(message.data.status)
                if (status === "captured") {
                    const chord = readString(message.data.chord)
                    completeCapture(armed, chord)
                } else if (status === "cancelled") {
                    setArmedActionId(null)
                    setCaptureFailure(null)
                } else if (status === "invalid") {
                    const error = readString(message.data.error, "invalid chord")
                    setCaptureFailure({ actionId: armed, message: error })
                }
                return
            }
            if (isReloadMessageType(message.type)) {
                void refresh(true, false)
            }
        },
        [completeCapture, refresh]
    )

    useEffect(() => {
        const unsubscribe = bridgeOnMessage(handleMessage)
        return unsubscribe
    }, [handleMessage])

    const handleShown = useCallback((): void => {
        setArmedActionId(null)
        setCaptureFailure(null)
        void refresh(true, false)
    }, [refresh])

    useEffect(() => {
        const unsubscribe = bridgeOn("shown", handleShown)
        return unsubscribe
    }, [handleShown])

    useEffect(() => {
        bridgeReady()
    }, [])

    const conflictViews = useMemo(() => {
        const conflicts = computeConflicts(actions, staged)
        const map = buildConflictMap(conflicts)
        const labelsById = new Map(actions.map(action => [action.id, resolveActionLabel(action, labels)]))
        const views = new Map<string, IKoConflictView>()
        for (const [actionId, entry] of map.entries()) {
            const otherLabels = entry.otherActionIds.map(id => labelsById.get(id) ?? id)
            views.set(actionId, {
                chord: entry.chord,
                otherActionIds: entry.otherActionIds,
                otherLabels,
                text:
                    otherLabels.length === 1
                        ? `Shares chord with ${otherLabels[0]}`
                        : `Shares ${entry.chord} with ${otherLabels.length} other actions`,
            })
        }
        return views
    }, [actions, staged, labels])

    const dirtyCount = useMemo(() => getDirtyEdits(actions, staged).length, [actions, staged])

    return {
        loading,
        loadError,
        mock,
        available,
        apiLastError,
        toggle,
        actions,
        presets,
        labels,
        staged,
        conflictViews,
        dirtyCount,
        feedback,
        busy,
        armedActionId,
        captureFailure,
        armCapture,
        cancelCapture,
        completeCapture,
        reportCaptureFailure,
        resetRow,
        resetAll,
        applyPreset,
        save,
        discard,
        dismissFeedback,
    }
}
