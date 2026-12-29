import type { IKoAction, IKoDeclaration, IKoLabelEntry, IKoLabelsResponse } from "../types/keybind"
import { isRecord } from "./guards"

export interface IKoActionGroupView {
    group: string
    heading: string
    actions: IKoAction[]
}

const isLabelEntry = (value: unknown): value is IKoLabelEntry => isRecord(value)

export const resolveActionLabel = (action: IKoAction, labels: IKoLabelsResponse): string => {
    const overlay = labels.labels[action.id]
    if (typeof overlay === "string" && overlay.trim() !== "") return overlay
    if (isLabelEntry(overlay) && typeof overlay.label === "string" && overlay.label.trim() !== "") return overlay.label
    if (action.label.trim() !== "") return action.label
    return action.id
}

export const resolveActionDescription = (action: IKoAction, labels: IKoLabelsResponse): string => {
    if (action.description.trim() !== "") return action.description
    const overlay = labels.labels[action.id]
    if (isLabelEntry(overlay) && typeof overlay.description === "string") return overlay.description
    return ""
}

export const resolveGroupHeading = (group: string, labels: IKoLabelsResponse): string => {
    const heading = labels.groups[group]
    if (typeof heading === "string" && heading.trim() !== "") return heading
    return group
}

export const actionKindBadge = (action: IKoAction): string => {
    if (action.kind === "mod") return "Mod"
    if (action.kind === "engine_hold" || action.kind === "engine_tap") return "Engine"
    if (action.property === "priority_shortcut") return "Priority"
    return ""
}

export const summariseDeclarations = (declarations: readonly IKoDeclaration[]): string => {
    const counts = new Map<string, number>()
    for (const declaration of declarations) {
        const key = declaration.key
        const label = declaration.bound === false || key === "" ? "Unbound" : key
        counts.set(label, (counts.get(label) ?? 0) + 1)
    }
    return [...counts.entries()].map(([key, count]) => `${key} x${count}`).join(", ")
}

export const actionUsesEscape = (action: IKoAction): boolean => {
    if (action.defaultChord === "ESCAPE") return true
    return action.declarations.some(declaration => declaration.key.toUpperCase() === "ESCAPE")
}

export const filterActions = (
    actions: readonly IKoAction[],
    query: string,
    chordFor: (action: IKoAction) => string,
    labels: IKoLabelsResponse
): IKoAction[] => {
    const needle = query.trim().toLowerCase()
    if (needle === "") return [...actions]
    const terms = needle.split(/\s+/)
    return actions.filter(action => {
        const haystack = [
            resolveActionLabel(action, labels),
            resolveActionDescription(action, labels),
            resolveGroupHeading(action.group, labels),
            action.group,
            action.id,
            action.source,
            action.kind,
            action.property,
            chordFor(action),
        ]
            .join(" ")
            .toLowerCase()
        return terms.every(term => haystack.includes(term))
    })
}

export const groupActions = (actions: readonly IKoAction[], labels: IKoLabelsResponse): IKoActionGroupView[] => {
    const groups = new Map<string, IKoAction[]>()
    for (const action of actions) {
        const groupKey = action.group !== "" ? action.group : "Other"
        const existing = groups.get(groupKey)
        if (existing) {
            existing.push(action)
        } else {
            groups.set(groupKey, [action])
        }
    }
    return [...groups.entries()].map(([group, groupActionList]) => ({
        group,
        heading: resolveGroupHeading(group, labels),
        actions: groupActionList,
    }))
}

export const conflictTitleText = (otherLabels: readonly string[]): string => {
    const shown = otherLabels.slice(0, 6).join(", ")
    if (otherLabels.length > 6) return `${shown}, ...`
    return shown
}

export const errorMessage = (error: unknown): string => {
    if (error instanceof Error && error.message !== "") return error.message
    if (typeof error === "string" && error !== "") return error
    return "Unknown error"
}
