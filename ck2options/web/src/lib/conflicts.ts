import type { IKoAction, IKoConflict, IKoStagedMap } from "../types/keybind"
import { effectiveChord } from "./staged"

export interface IKoConflictMapEntry {
    chord: string
    otherActionIds: string[]
}

export const computeConflicts = (actions: readonly IKoAction[], staged: IKoStagedMap): IKoConflict[] => {
    const byChord = new Map<string, string[]>()
    for (const action of actions) {
        const chord = effectiveChord(action, staged)
        if (chord === "") continue
        const existing = byChord.get(chord)
        if (existing) {
            existing.push(action.id)
        } else {
            byChord.set(chord, [action.id])
        }
    }
    const conflicts: IKoConflict[] = []
    for (const [chord, actionIds] of byChord.entries()) {
        if (actionIds.length > 1) {
            conflicts.push({ chord, actionIds })
        }
    }
    return conflicts
}

export const buildConflictMap = (conflicts: readonly IKoConflict[]): Map<string, IKoConflictMapEntry> => {
    const map = new Map<string, IKoConflictMapEntry>()
    for (const conflict of conflicts) {
        if (conflict.actionIds.length < 2) continue
        for (const actionId of conflict.actionIds) {
            map.set(actionId, {
                chord: conflict.chord,
                otherActionIds: conflict.actionIds.filter(id => id !== actionId),
            })
        }
    }
    return map
}
