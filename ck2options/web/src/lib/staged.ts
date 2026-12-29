import type {
    IKoAction,
    IKoActionReply,
    IKoActionsReply,
    IKoActionsResponse,
    IKoDirtyEdit,
    IKoStagedEntry,
    IKoStagedMap,
} from "../types/keybind"

export const stageChord = (staged: IKoStagedMap, action: IKoAction, chord: string): IKoStagedMap => {
    const next: IKoStagedMap = { ...staged }
    if (chord === action.currentChord) {
        delete next[action.id]
    } else {
        next[action.id] = { chord, reset: false }
    }
    return next
}

export const stageReset = (staged: IKoStagedMap, action: IKoAction): IKoStagedMap => {
    const next: IKoStagedMap = { ...staged }
    if (action.isOverride) {
        next[action.id] = { chord: action.defaultChord, reset: true }
    } else {
        delete next[action.id]
    }
    return next
}

export const clearStagedAction = (staged: IKoStagedMap, actionId: string): IKoStagedMap => {
    if (!(actionId in staged)) return staged
    const next: IKoStagedMap = { ...staged }
    delete next[actionId]
    return next
}

export const effectiveChord = (action: IKoAction, staged: IKoStagedMap): string => {
    const entry = staged[action.id]
    if (!entry) return action.currentChord
    return entry.reset ? action.defaultChord : entry.chord
}

export const isDirtyEntry = (action: IKoAction, entry: IKoStagedEntry | undefined): boolean => {
    if (!entry) return false
    if (entry.reset) return action.isOverride
    return entry.chord !== action.currentChord
}

export const getDirtyEdits = (actions: readonly IKoAction[], staged: IKoStagedMap): IKoDirtyEdit[] => {
    const edits: IKoDirtyEdit[] = []
    for (const action of actions) {
        const entry = staged[action.id]
        if (!entry || !isDirtyEntry(action, entry)) continue
        if (entry.reset) {
            edits.push({ actionId: action.id, kind: "reset", chord: action.defaultChord })
        } else {
            edits.push({ actionId: action.id, kind: "chord", chord: entry.chord })
        }
    }
    return edits
}

const mergeActionFields = (existing: IKoAction, updated: IKoAction): IKoAction => ({
    ...existing,
    ...updated,
    declarations: updated.declarations.length > 0 ? updated.declarations : existing.declarations,
    declarationCount: updated.declarationCount > 0 ? updated.declarationCount : existing.declarationCount,
    description: updated.description !== "" ? updated.description : existing.description,
})

export const mergeAction = (actions: readonly IKoAction[], updated: IKoAction): IKoAction[] => {
    let found = false
    const next = actions.map(action => {
        if (action.id !== updated.id) return action
        found = true
        return mergeActionFields(action, updated)
    })
    if (!found) return [...actions, updated]
    return next
}

export const applyActionReply = (current: IKoActionsResponse, reply: IKoActionReply): IKoActionsResponse => {
    if (!reply.action) return current
    return {
        ...current,
        actions: mergeAction(current.actions, reply.action),
        conflicts: reply.conflicts,
    }
}

export const applyActionsReply = (current: IKoActionsResponse, reply: IKoActionsReply): IKoActionsResponse => {
    const previousById = new Map(current.actions.map(action => [action.id, action]))
    const merged = reply.actions.map(action => {
        const previous = previousById.get(action.id)
        return previous ? mergeActionFields(previous, action) : action
    })
    return {
        ...current,
        actions: merged,
        conflicts: reply.conflicts,
    }
}
