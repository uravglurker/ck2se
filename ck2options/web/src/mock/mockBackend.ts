import { validateChord } from "../lib/chord"
import { computeConflicts } from "../lib/conflicts"
import type {
    IKoAction,
    IKoActionsResponse,
    IKoBackend,
    IKoConflict,
    IKoDeclaration,
    IKoLabelsResponse,
    IKoPreset,
} from "../types/keybind"

const makeAction = (input: Partial<IKoAction> & { id: string; group: string; label: string }): IKoAction => {
    const defaultChord = input.defaultChord ?? ""
    const currentChord = input.currentChord ?? defaultChord
    const declarations = input.declarations ?? []
    return {
        id: input.id,
        group: input.group,
        groups: input.groups ?? [input.group],
        label: input.label,
        description: input.description ?? "",
        kind: input.kind ?? "gui",
        source: input.source ?? "vanilla",
        property: input.property ?? "shortcut",
        defaultChord,
        currentChord,
        isOverride: input.isOverride ?? currentChord !== defaultChord,
        divergent: input.divergent ?? false,
        declarationCount: input.declarationCount ?? declarations.length,
        declarations,
    }
}

const declaration = (input: Partial<IKoDeclaration> & { element: string; key: string }): IKoDeclaration => ({
    file: input.file ?? "interface.gui",
    windowPath: input.windowPath ?? "",
    window: input.window ?? "",
    element: input.element,
    property: input.property ?? "shortcut",
    key: input.key,
    bound: input.bound ?? input.key !== "",
    line: input.line ?? 0,
})

const createCuratedActions = (): IKoAction[] => [
    makeAction({
        id: "mapmode_realms.shortcut",
        group: "multiple",
        groups: ["country_selection_panel > lobby > top_window", "main > minimap > mapmodes"],
        label: "Mapmode realms",
        description: "Open the realms map mode.",
        defaultChord: "W",
        currentChord: "W",
        declarationCount: 2,
        declarations: [
            declaration({
                file: "frontend.gui",
                windowPath: "country_selection_panel > lobby > top_window",
                window: "top_window",
                element: "mapmode_realms",
                key: "w",
                line: 5248,
            }),
            declaration({
                file: "main.gui",
                windowPath: "main > minimap > mapmodes",
                window: "mapmodes",
                element: "mapmode_realms",
                key: "w",
                line: 871,
            }),
        ],
    }),
    makeAction({
        id: "mapmode_revoltrisk.shortcut",
        group: "main > minimap > mapmodes",
        label: "Mapmode revolt risk",
        description: "Open the revolt risk map mode.",
        defaultChord: "A",
        currentChord: "A",
        declarations: [
            declaration({ file: "main.gui", window: "mapmodes", element: "mapmode_revoltrisk", key: "a", line: 877 }),
        ],
    }),
    makeAction({
        id: "mapmode_dynasties.shortcut",
        group: "main > minimap > mapmodes",
        label: "Mapmode dynasties",
        description: "Open the dynasties map mode.",
        defaultChord: "S",
        currentChord: "S",
        declarations: [
            declaration({ file: "main.gui", window: "mapmodes", element: "mapmode_dynasties", key: "s", line: 883 }),
        ],
    }),
    makeAction({
        id: "mapmode_opinions.shortcut",
        group: "main > minimap > mapmodes",
        label: "Mapmode opinions",
        description: "Open the opinions map mode.",
        defaultChord: "D",
        currentChord: "D",
        declarations: [
            declaration({ file: "main.gui", window: "mapmodes", element: "mapmode_opinions", key: "d", line: 889 }),
        ],
    }),
    makeAction({
        id: "find_title.shortcut",
        group: "main",
        label: "Find title",
        description: "Find a character or title by name.",
        defaultChord: "F",
        currentChord: "CTRL+F",
        declarations: [declaration({ file: "main.gui", window: "main", element: "find_title", key: "f", line: 120 })],
    }),
    makeAction({
        id: "ledger_open.shortcut",
        group: "main > ledger",
        label: "Open ledger",
        description: "Open the realm ledger.",
        defaultChord: "L",
        currentChord: "L",
        declarations: [
            declaration({ file: "ledger.gui", window: "ledger", element: "ledger_open", key: "l", line: 42 }),
        ],
    }),
    makeAction({
        id: "next.shortcut",
        group: "multiple",
        groups: ["EU3_nudge", "ledger"],
        label: "Next",
        description: "Select the next item.",
        defaultChord: "2",
        currentChord: "2",
        divergent: true,
        declarationCount: 2,
        declarations: [
            declaration({ file: "EU3_nudge.gui", window: "EU3_nudge", element: "next", key: "2", line: 215 }),
            declaration({ file: "ledger.gui", window: "ledger", element: "next", key: "RIGHT", line: 182 }),
        ],
    }),
    makeAction({
        id: "prev.shortcut",
        group: "multiple",
        groups: ["EU3_nudge", "ledger"],
        label: "Prev",
        description: "Select the previous item.",
        defaultChord: "1",
        currentChord: "1",
        divergent: true,
        declarationCount: 2,
        declarations: [
            declaration({ file: "EU3_nudge.gui", window: "EU3_nudge", element: "prev", key: "1", line: 228 }),
            declaration({ file: "ledger.gui", window: "ledger", element: "prev", key: "LEFT", line: 172 }),
        ],
    }),
    makeAction({
        id: "cycle_unit.shortcut",
        group: "main > unitpanel",
        label: "Cycle unit",
        description: "Cycle to the next unit.",
        defaultChord: "1",
        currentChord: "1",
        declarations: [
            declaration({ file: "unitpanel.gui", window: "unitpanel", element: "cycle_unit", key: "1", line: 96 }),
        ],
    }),
    makeAction({
        id: "AgreeButton.shortcut",
        group: "multiple",
        groups: ["DefaultDialog", "ChronicleDialog", "DefaultInfoDialog", "InteractionWindow"],
        label: "Agree button",
        description: "Confirm the current dialog.",
        defaultChord: "ENTER",
        currentChord: "ENTER",
        divergent: true,
        declarationCount: 18,
        declarations: [
            declaration({
                file: "DefaultDialog.gui",
                window: "DefaultDialog",
                element: "AgreeButton",
                key: "ENTER",
                line: 787,
            }),
            declaration({
                file: "DefaultDialog.gui",
                window: "DefaultDialog",
                element: "AgreeButton",
                key: "ESCAPE",
                line: 1118,
            }),
            declaration({
                file: "ChronicleDialog.gui",
                window: "ChronicleDialog",
                element: "AgreeButton",
                key: "ESCAPE",
                line: 99,
            }),
        ],
    }),
    makeAction({
        id: "close_button.shortcut",
        group: "multiple",
        groups: ["domestic_diplomacy", "main > dialog"],
        label: "Close button",
        description: "Close the current window.",
        defaultChord: "ESCAPE",
        currentChord: "ESCAPE",
        divergent: true,
        declarationCount: 4,
        declarations: [
            declaration({
                file: "domestic_diplomacy.gui",
                window: "domestic_diplomacy",
                element: "close_button",
                key: "ESCAPE",
                line: 40,
            }),
            declaration({
                file: "domestic_diplomacy.gui",
                window: "domestic_diplomacy",
                element: "close_button",
                key: "z",
                line: 69,
            }),
            declaration({ file: "main.gui", window: "dialog", element: "close_button", key: "ESCAPE", line: 88 }),
        ],
    }),
    makeAction({
        id: "button_close.shortcut",
        group: "multiple",
        groups: ["main > dialog", "main > character"],
        label: "Button close",
        description: "Close the current panel.",
        defaultChord: "ESCAPE",
        currentChord: "ESCAPE",
        declarations: [
            declaration({ file: "main.gui", window: "dialog", element: "button_close", key: "ESCAPE", line: 240 }),
        ],
    }),
    makeAction({
        id: "DeclineButton.shortcut",
        group: "DefaultDialog",
        label: "Decline button",
        description: "Decline the current dialog.",
        defaultChord: "ESCAPE",
        currentChord: "ESCAPE",
        declarations: [
            declaration({
                file: "DefaultDialog.gui",
                window: "DefaultDialog",
                element: "DeclineButton",
                key: "ESCAPE",
                line: 801,
            }),
        ],
    }),
    makeAction({
        id: "Exit.shortcut",
        group: "multiple",
        groups: ["main > menu", "tutorial"],
        label: "Exit",
        description: "Leave the current screen or tutorial.",
        defaultChord: "ESCAPE",
        currentChord: "ESCAPE",
        divergent: true,
        declarationCount: 7,
        declarations: [
            declaration({ file: "main.gui", window: "menu", element: "Exit", key: "ESCAPE", line: 35 }),
            declaration({ file: "tutorial.gui", window: "tutorial", element: "Exit", key: "", bound: false, line: 12 }),
        ],
    }),
    makeAction({
        id: "splitinhalfbutton.priority_shortcut",
        group: "main > unitpanel",
        label: "Split in half (priority)",
        description: "Split the selected unit in half before plain shortcuts.",
        property: "priority_shortcut",
        defaultChord: "S",
        currentChord: "S",
        declarations: [
            declaration({
                file: "unitpanel.gui",
                window: "unitpanel",
                element: "splitinhalfbutton",
                property: "priority_shortcut",
                key: "s",
                line: 218,
            }),
        ],
    }),
    makeAction({
        id: "splitinhalfbutton.shortcut",
        group: "main > unitpanel",
        label: "Split in half",
        description: "Split the selected unit in half.",
        defaultChord: "N",
        currentChord: "N",
        declarations: [
            declaration({
                file: "unitpanel.gui",
                window: "unitpanel",
                element: "splitinhalfbutton",
                key: "n",
                line: 432,
            }),
        ],
    }),
    makeAction({
        id: "loadtoshipbutton.shortcut",
        group: "main > unitpanel",
        label: "Load to ship",
        description: "Load the selected unit onto a ship.",
        defaultChord: "V",
        currentChord: "V",
        divergent: true,
        declarationCount: 3,
        declarations: [
            declaration({
                file: "unitpanel.gui",
                window: "unitpanel",
                element: "loadtoshipbutton",
                key: "v",
                line: 226,
            }),
            declaration({
                file: "unitpanel.gui",
                window: "unitpanel",
                element: "loadtoshipbutton",
                key: "v",
                line: 439,
            }),
            declaration({
                file: "multi_unitpanel.gui",
                window: "multi_unitpanel",
                element: "loadtoshipbutton",
                key: "V",
                line: 516,
            }),
        ],
    }),
    makeAction({
        id: "tutorial_exit.shortcut",
        group: "tutorial",
        label: "Exit tutorial",
        description: "Leave the tutorial (unbound by default).",
        defaultChord: "",
        currentChord: "",
        declarations: [
            declaration({ file: "tutorial.gui", window: "tutorial", element: "Exit", key: "", bound: false, line: 20 }),
        ],
    }),
    makeAction({
        id: "engine.camera.up",
        group: "Engine",
        kind: "engine_hold",
        source: "ck2keybind",
        property: "",
        label: "Camera up",
        description: "Hold to pan the camera up.",
        defaultChord: "",
        currentChord: "",
    }),
    makeAction({
        id: "engine.camera.down",
        group: "Engine",
        kind: "engine_hold",
        source: "ck2keybind",
        property: "",
        label: "Camera down",
        description: "Hold to pan the camera down.",
        defaultChord: "",
        currentChord: "",
    }),
    makeAction({
        id: "engine.camera.left",
        group: "Engine",
        kind: "engine_hold",
        source: "ck2keybind",
        property: "",
        label: "Camera left",
        description: "Hold to pan the camera left.",
        defaultChord: "",
        currentChord: "",
    }),
    makeAction({
        id: "engine.camera.right",
        group: "Engine",
        kind: "engine_hold",
        source: "ck2keybind",
        property: "",
        label: "Camera right",
        description: "Hold to pan the camera right.",
        defaultChord: "",
        currentChord: "",
    }),
    makeAction({
        id: "engine.screenshot",
        group: "Engine",
        kind: "engine_tap",
        source: "ck2keybind",
        property: "",
        label: "Screenshot",
        description: "Save a PNG screenshot to the Screenshots folder.",
        defaultChord: "F11",
        currentChord: "F11",
    }),
    makeAction({
        id: "engine.map_export",
        group: "Engine",
        kind: "engine_tap",
        source: "ck2keybind",
        property: "",
        label: "Map export",
        description: "Export the map to a BMP file. F10 is the menu toggle.",
        defaultChord: "",
        currentChord: "",
    }),
    makeAction({
        id: "mymod_open_panel",
        group: "mymod",
        kind: "mod",
        source: "mymod",
        property: "custom",
        label: "Open my panel",
        description: "Open the demo mod panel.",
        defaultChord: "CTRL+ALT+P",
        currentChord: "CTRL+ALT+P",
    }),
    makeAction({
        id: "mymod_show_alerts",
        group: "mymod",
        kind: "mod",
        source: "mymod",
        property: "custom",
        label: "Show mod alerts",
        description: "Open the demo mod alerts panel.",
        defaultChord: "",
        currentChord: "",
    }),
]

const LARGE_GROUPS = [
    "main > mapmodes",
    "main > ledger",
    "main > intrigue",
    "main > council",
    "main > military",
    "main > religion",
    "main > technology",
    "unitpanel",
]

const createLargeActions = (): IKoAction[] => {
    const actions: IKoAction[] = []
    const keyPool = ["Q", "E", "R", "T", "Y", "U", "I", "O", "P", "G", "H", "J", "K"]
    for (let index = 0; index < 126; index += 1) {
        const key = keyPool[index % keyPool.length]
        const chord = index % 17 === 0 ? "" : index % 5 === 0 ? `CTRL+${key}` : key
        actions.push(
            makeAction({
                id: `mock_command_${index + 1}.shortcut`,
                group: LARGE_GROUPS[index % LARGE_GROUPS.length],
                label: `Mock command ${index + 1}`,
                description: "Generated mock action for list and search checks.",
                defaultChord: chord,
                currentChord: chord,
            })
        )
    }
    return actions
}

const createMockActions = (large: boolean): IKoAction[] => {
    const curated = createCuratedActions()
    return large ? [...curated, ...createLargeActions()] : curated
}

const MOCK_PRESETS: IKoPreset[] = [
    {
        id: "ck3-wasd",
        name: "CK3 style WASD",
        description: "Camera on WASD; the four map modes that borrow W/A/S/D are unbound.",
        bindings: {
            "engine.camera.up": "W",
            "engine.camera.left": "A",
            "engine.camera.down": "S",
            "engine.camera.right": "D",
            "mapmode_realms.shortcut": "",
            "mapmode_revoltrisk.shortcut": "",
            "mapmode_dynasties.shortcut": "",
            "mapmode_opinions.shortcut": "",
        },
    },
    {
        id: "traditional",
        name: "Traditional CK2",
        description: "Every action at its shipped default.",
        bindings: {},
    },
    {
        id: "command-combos",
        name: "Command combos",
        description: "Ctrl+Alt shortcuts for the screenshot and the demo mod action.",
        bindings: {
            "engine.screenshot": "CTRL+ALT+S",
            mymod_open_panel: "CTRL+ALT+P",
        },
    },
]

const MOCK_LABELS: IKoLabelsResponse = {
    labels: {
        "mapmode_realms.shortcut": "Realms map mode",
        "find_title.shortcut": "Find title or character",
    },
    groups: {
        "main > minimap > mapmodes": "Minimap map modes",
        "main > unitpanel": "Unit panel",
        "main > ledger": "Ledger",
    },
}

const cloneAction = (action: IKoAction): IKoAction => ({
    ...action,
    groups: [...action.groups],
    declarations: action.declarations.map(item => ({ ...item })),
})

const clonePreset = (preset: IKoPreset): IKoPreset => ({
    ...preset,
    bindings: { ...preset.bindings },
})

export const createMockBackend = (large = false): IKoBackend => {
    const toggle = "F10"
    let actions = createMockActions(large)
    const presets = MOCK_PRESETS.map(clonePreset)
    const labels: IKoLabelsResponse = {
        labels: { ...MOCK_LABELS.labels },
        groups: { ...MOCK_LABELS.groups },
    }

    const conflicts = (): IKoConflict[] => computeConflicts(actions, {})

    const snapshot = (): IKoActionsResponse => ({
        version: 1,
        available: true,
        lastError: null,
        menuOpen: true,
        toggle,
        actions: actions.map(cloneAction),
        conflicts: conflicts(),
    })

    const findAction = (actionId: string): IKoAction => {
        const action = actions.find(item => item.id === actionId)
        if (!action) throw new Error(`unknown action '${actionId}'`)
        return action
    }

    const validateForApply = (chord: string): string => {
        const validation = validateChord(chord, toggle)
        if (!validation.ok) throw new Error(validation.error)
        return validation.chord
    }

    return {
        mode: "mock",
        fetchActions: async () => snapshot(),
        fetchPresets: async () => presets.map(clonePreset),
        fetchLabels: async () => ({ labels: { ...labels.labels }, groups: { ...labels.groups } }),
        setChord: async (actionId: string, chord: string) => {
            const action = findAction(actionId)
            const validated = validateForApply(chord)
            const updated: IKoAction = {
                ...action,
                currentChord: validated,
                isOverride: validated !== action.defaultChord,
            }
            actions = actions.map(item => (item.id === actionId ? updated : item))
            return { action: cloneAction(updated), conflicts: conflicts() }
        },
        resetAction: async (actionId: string) => {
            const action = findAction(actionId)
            const updated: IKoAction = {
                ...action,
                currentChord: action.defaultChord,
                isOverride: false,
            }
            actions = actions.map(item => (item.id === actionId ? updated : item))
            return { action: cloneAction(updated), conflicts: conflicts() }
        },
        resetAll: async () => {
            actions = actions.map(action => ({ ...action, currentChord: action.defaultChord, isOverride: false }))
            return { actions: actions.map(cloneAction), conflicts: conflicts() }
        },
        applyPreset: async (presetId: string) => {
            const preset = presets.find(item => item.id === presetId)
            if (!preset) throw new Error(`unknown preset '${presetId}'`)
            for (const [actionId, chord] of Object.entries(preset.bindings)) {
                findAction(actionId)
                validateForApply(chord)
            }
            actions = actions.map(action => {
                if (Object.prototype.hasOwnProperty.call(preset.bindings, action.id)) {
                    const chord = preset.bindings[action.id]
                    return { ...action, currentChord: chord, isOverride: chord !== action.defaultChord }
                }
                return { ...action, currentChord: action.defaultChord, isOverride: false }
            })
            return { actions: actions.map(cloneAction), conflicts: conflicts() }
        },
    }
}
