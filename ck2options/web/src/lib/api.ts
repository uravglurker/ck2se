import { createMockBackend } from "../mock/mockBackend"
import type {
    IKoAction,
    IKoActionKind,
    IKoActionReply,
    IKoActionsReply,
    IKoActionsResponse,
    IKoBackend,
    IKoConflict,
    IKoDeclaration,
    IKoLabelEntry,
    IKoLabelsResponse,
    IKoPreset,
} from "../types/keybind"
import { isRecord, readBoolean, readNumber, readString, readStringArray, readStringRecord } from "./guards"

const parseDeclaration = (raw: unknown): IKoDeclaration | null => {
    if (!isRecord(raw)) return null
    return {
        file: readString(raw.file),
        windowPath: readString(raw.windowPath),
        window: readString(raw.window),
        container: readString(raw.container),
        element: readString(raw.element),
        property: readString(raw.property),
        key: readString(raw.key),
        bound: readBoolean(raw.bound, true),
        line: readNumber(raw.line),
    }
}

const normalizeKind = (value: unknown): IKoActionKind => {
    if (value === "gui" || value === "engine_hold" || value === "engine_tap" || value === "mod") return value
    return "gui"
}

export const parseAction = (raw: unknown): IKoAction | null => {
    if (!isRecord(raw)) return null
    const id = readString(raw.id)
    if (id === "") return null
    const group = readString(raw.group, "multiple")
    const groups = readStringArray(raw.groups)
    const defaultChord = readString(raw.defaultChord)
    const currentChord = readString(raw.currentChord, defaultChord)
    const declarations = Array.isArray(raw.declarations)
        ? raw.declarations.map(parseDeclaration).filter((item): item is IKoDeclaration => item !== null)
        : []
    return {
        id,
        group,
        groups: groups.length > 0 ? groups : [group],
        label: readString(raw.label, id),
        description: readString(raw.description),
        kind: normalizeKind(raw.kind),
        source: readString(raw.source, "vanilla"),
        property: readString(raw.property),
        defaultChord,
        currentChord,
        isOverride: readBoolean(raw.isOverride),
        divergent: readBoolean(raw.divergent),
        declarationCount: readNumber(raw.declarationCount, declarations.length),
        declarations,
    }
}

const parseConflicts = (value: unknown): IKoConflict[] => {
    if (!Array.isArray(value)) return []
    const conflicts: IKoConflict[] = []
    for (const item of value) {
        if (!isRecord(item)) continue
        const chord = readString(item.chord)
        const actionIds = readStringArray(item.actionIds)
        if (chord === "" || actionIds.length === 0) continue
        conflicts.push({ chord, actionIds })
    }
    return conflicts
}

export const parseActionsResponse = (raw: unknown): IKoActionsResponse | null => {
    if (!isRecord(raw) || !Array.isArray(raw.actions)) return null
    const actions = raw.actions.map(parseAction).filter((action): action is IKoAction => action !== null)
    return {
        version: readNumber(raw.version, 1),
        available: readBoolean(raw.available, true),
        lastError: typeof raw.lastError === "string" ? raw.lastError : null,
        menuOpen: readBoolean(raw.menuOpen),
        toggle: readString(raw.toggle),
        actions,
        conflicts: parseConflicts(raw.conflicts),
    }
}

export const parsePreset = (raw: unknown): IKoPreset | null => {
    if (!isRecord(raw)) return null
    const id = readString(raw.id)
    if (id === "") return null
    return {
        id,
        name: readString(raw.name, id),
        description: readString(raw.description),
        bindings: readStringRecord(raw.bindings),
    }
}

export const parsePresetsResponse = (raw: unknown): IKoPreset[] => {
    const list = Array.isArray(raw) ? raw : isRecord(raw) && Array.isArray(raw.presets) ? raw.presets : []
    return list.map(parsePreset).filter((preset): preset is IKoPreset => preset !== null)
}

export const parseLabelsResponse = (raw: unknown): IKoLabelsResponse => {
    if (!isRecord(raw)) return { labels: {}, groups: {} }
    const labels: Record<string, string | IKoLabelEntry> = {}
    if (isRecord(raw.labels)) {
        for (const [key, value] of Object.entries(raw.labels)) {
            if (typeof value === "string") {
                labels[key] = value
            } else if (isRecord(value)) {
                labels[key] = {
                    label: typeof value.label === "string" ? value.label : undefined,
                    description: typeof value.description === "string" ? value.description : undefined,
                    group: typeof value.group === "string" ? value.group : undefined,
                }
            }
        }
    }
    return { labels, groups: readStringRecord(raw.groups) }
}

export const parseActionReply = (raw: unknown): IKoActionReply => {
    if (!isRecord(raw)) return { action: null, conflicts: [] }
    return {
        action: parseAction(raw.action),
        conflicts: parseConflicts(raw.conflicts),
    }
}

export const parseActionsReply = (raw: unknown): IKoActionsReply => {
    if (!isRecord(raw) || !Array.isArray(raw.actions)) {
        throw new Error("The route returned an unexpected response.")
    }
    const actions = raw.actions.map(parseAction).filter((action): action is IKoAction => action !== null)
    return { actions, conflicts: parseConflicts(raw.conflicts) }
}

export const extractApiError = (data: unknown, status: number): string => {
    if (isRecord(data)) {
        if (typeof data.error === "string" && data.error !== "") return data.error
        if (typeof data.message === "string" && data.message !== "") return data.message
    }
    return `HTTP ${status}`
}

const requestJson = async (url: string, init?: RequestInit): Promise<unknown> => {
    const response = await fetch(url, { cache: "no-store", ...init })
    const text = await response.text()
    let data: unknown = null
    if (text !== "") {
        try {
            const parsed: unknown = JSON.parse(text)
            data = parsed
        } catch {
            data = null
        }
    }
    if (!response.ok) {
        throw new Error(extractApiError(data, response.status))
    }
    return data
}

const postJson = (url: string, body: unknown): Promise<unknown> =>
    requestJson(url, {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify(body),
    })

export type IKoProbeResult =
    | { kind: "live"; initial: IKoActionsResponse }
    | { kind: "unavailable"; initial: IKoActionsResponse }
    | { kind: "unreachable" }

export const interpretProbe = (responseOk: boolean, data: unknown): IKoProbeResult => {
    if (responseOk) {
        const parsed = parseActionsResponse(data)
        if (parsed) return { kind: "live", initial: parsed }
        return { kind: "unreachable" }
    }
    if (isRecord(data) && typeof data.error === "string" && data.error !== "") {
        return {
            kind: "unavailable",
            initial: {
                version: 1,
                available: false,
                lastError: data.error,
                menuOpen: false,
                toggle: "",
                actions: [],
                conflicts: [],
            },
        }
    }
    return { kind: "unreachable" }
}

export const createLiveBackend = (): IKoBackend => ({
    mode: "live",
    fetchActions: async () => {
        const raw = await requestJson("/ck2options/actions")
        const parsed = parseActionsResponse(raw)
        if (!parsed) throw new Error("The /ck2options/actions route returned an unexpected response.")
        return parsed
    },
    fetchPresets: async () => parsePresetsResponse(await requestJson("/ck2options/presets")),
    fetchLabels: async () => parseLabelsResponse(await requestJson("/ck2options/labels")),
    setChord: async (actionId: string, chord: string) =>
        parseActionReply(await postJson(`/ck2options/actions/${encodeURIComponent(actionId)}/chord`, { chord })),
    resetAction: async (actionId: string) =>
        parseActionReply(await postJson(`/ck2options/actions/${encodeURIComponent(actionId)}/reset`, {})),
    resetAll: async () => parseActionsReply(await postJson("/ck2options/reset", {})),
    applyPreset: async (presetId: string) =>
        parseActionsReply(await postJson(`/ck2options/presets/${encodeURIComponent(presetId)}/apply`, {})),
})

export interface IKoBackendStart {
    backend: IKoBackend
    initialActions: IKoActionsResponse
}

const readMockOption = (): { forceMock: boolean; large: boolean } => {
    if (typeof window === "undefined") return { forceMock: false, large: false }
    const params = new URLSearchParams(window.location.search)
    const mockParam = params.get("mock")
    const forceMock = mockParam !== null && mockParam !== "0" && mockParam !== "false"
    const large = mockParam === "large" || params.get("mockActions") === "large"
    return { forceMock, large }
}

const probeLiveBackend = async (): Promise<IKoBackendStart | null> => {
    try {
        const response = await fetch("/ck2options/actions", { cache: "no-store" })
        const text = await response.text()
        let data: unknown = null
        if (text !== "") {
            try {
                const parsed: unknown = JSON.parse(text)
                data = parsed
            } catch {
                data = null
            }
        }
        const result = interpretProbe(response.ok, data)
        if (result.kind === "unreachable") return null
        return { backend: createLiveBackend(), initialActions: result.initial }
    } catch {
        return null
    }
}

export const createBackend = async (): Promise<IKoBackendStart> => {
    const options = readMockOption()
    if (!options.forceMock) {
        const live = await probeLiveBackend()
        if (live) return live
    }
    const mock = createMockBackend(options.large)
    const initialActions = await mock.fetchActions()
    return { backend: mock, initialActions }
}
