export type IKoActionKind = "gui" | "engine_hold" | "engine_tap" | "mod"

export interface IKoDeclaration {
    file: string
    windowPath: string
    window: string
    container?: string
    element: string
    property: string
    key: string
    bound: boolean
    line: number
}

export interface IKoAction {
    id: string
    group: string
    groups: string[]
    label: string
    description: string
    kind: IKoActionKind
    source: string
    property: string
    defaultChord: string
    currentChord: string
    isOverride: boolean
    divergent: boolean
    declarationCount: number
    declarations: IKoDeclaration[]
}

export interface IKoConflict {
    chord: string
    actionIds: string[]
}

export interface IKoConflictView {
    chord: string
    otherActionIds: string[]
    otherLabels: string[]
    text: string
}

export interface IKoActionsResponse {
    version: number
    available: boolean
    lastError: string | null
    menuOpen: boolean
    toggle: string
    actions: IKoAction[]
    conflicts: IKoConflict[]
}

export interface IKoPreset {
    id: string
    name: string
    description: string
    bindings: Record<string, string>
}

export interface IKoLabelEntry {
    label?: string
    description?: string
    group?: string
}

export interface IKoLabelsResponse {
    labels: Record<string, string | IKoLabelEntry>
    groups: Record<string, string>
}

export interface IKoActionReply {
    action: IKoAction | null
    conflicts: IKoConflict[]
}

export interface IKoActionsReply {
    actions: IKoAction[]
    conflicts: IKoConflict[]
}

export interface IKoStagedEntry {
    chord: string
    reset: boolean
}

export type IKoStagedMap = Record<string, IKoStagedEntry>

export interface IKoDirtyEdit {
    actionId: string
    kind: "chord" | "reset"
    chord: string
}

export interface IKoFeedback {
    tone: "ok" | "error" | "info"
    text: string
}

export interface IKoCaptureFailure {
    actionId: string
    message: string
}

export interface IKoModifierState {
    ctrl: boolean
    alt: boolean
    shift: boolean
    meta: boolean
}

export interface IKoKeyEventLike {
    code: string
    key: string
    ctrlKey: boolean
    altKey: boolean
    shiftKey: boolean
    metaKey: boolean
}

export interface IKoChordInput {
    ctrl: boolean
    alt: boolean
    shift: boolean
    key: string
}

export interface IKoChordParts {
    modifiers: string[]
    key: string
}

export type IKoChordValidation = { ok: true; chord: string } | { ok: false; error: string }

export type IKoCaptureOutcome =
    { kind: "chord"; chord: string } | { kind: "modifier" } | { kind: "cancel" } | { kind: "error"; message: string }

export type IKoBackendMode = "live" | "mock"

export interface IKoBackend {
    mode: IKoBackendMode
    fetchActions: () => Promise<IKoActionsResponse>
    fetchPresets: () => Promise<IKoPreset[]>
    fetchLabels: () => Promise<IKoLabelsResponse>
    setChord: (actionId: string, chord: string) => Promise<IKoActionReply>
    resetAction: (actionId: string) => Promise<IKoActionReply>
    resetAll: () => Promise<IKoActionsReply>
    applyPreset: (presetId: string) => Promise<IKoActionsReply>
}

export interface IKoBridgeMessage {
    type: string
    data: unknown
}

export interface IKoCk2UiBridge {
    apiVersion?: number
    mod?: string
    id?: string
    ready?: () => unknown
    hide?: () => unknown
    close?: () => unknown
    focus?: () => unknown
    send?: (type: string, data?: unknown) => unknown
    on?: (event: string, handler: (payload: unknown) => void) => unknown
    off?: (event: string, handler: (payload: unknown) => void) => unknown
}
