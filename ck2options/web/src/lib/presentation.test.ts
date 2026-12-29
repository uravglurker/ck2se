import { describe, expect, it } from "vitest"
import {
    actionKindBadge,
    actionUsesEscape,
    conflictTitleText,
    errorMessage,
    filterActions,
    groupActions,
    resolveActionDescription,
    resolveActionLabel,
    summariseDeclarations,
} from "./presentation"
import type { IKoAction, IKoLabelsResponse } from "../types/keybind"

const makeAction = (input: Partial<IKoAction> & { id: string }): IKoAction => ({
    group: "main",
    groups: ["main"],
    label: input.id,
    description: "",
    kind: "gui",
    source: "vanilla",
    property: "shortcut",
    defaultChord: "W",
    currentChord: "W",
    isOverride: false,
    divergent: false,
    declarationCount: 0,
    declarations: [],
    ...input,
})

const noLabels: IKoLabelsResponse = { labels: {}, groups: {} }

describe("labels and descriptions", () => {
    const action = makeAction({
        id: "mapmode_realms.shortcut",
        label: "Mapmode realms",
        description: "Open the realms map mode.",
    })

    it("prefers the labels overlay and falls back to the action label then the id", () => {
        expect(resolveActionLabel(action, noLabels)).toBe("Mapmode realms")
        expect(resolveActionLabel(action, { labels: { [action.id]: "Realms map mode" }, groups: {} })).toBe(
            "Realms map mode"
        )
        expect(resolveActionLabel(action, { labels: { [action.id]: { label: "Overlay label" } }, groups: {} })).toBe(
            "Overlay label"
        )
        expect(resolveActionLabel({ ...action, label: "" }, noLabels)).toBe("mapmode_realms.shortcut")
    })

    it("uses the action description, then an overlay description, then empty string", () => {
        expect(resolveActionDescription(action, noLabels)).toBe("Open the realms map mode.")
        expect(
            resolveActionDescription(
                { ...action, description: "" },
                {
                    labels: { [action.id]: { description: "Overlay description" } },
                    groups: {},
                }
            )
        ).toBe("Overlay description")
        expect(resolveActionDescription({ ...action, description: "" }, noLabels)).toBe("")
    })
})

describe("filtering and grouping", () => {
    const actions = [
        makeAction({ id: "a.shortcut", group: "main > minimap", label: "Mapmode realms", description: "Realms map" }),
        makeAction({
            id: "b.shortcut",
            group: "Engine",
            label: "Camera up",
            kind: "engine_hold",
            source: "ck2keybind",
        }),
        makeAction({ id: "c.shortcut", group: "mymod", label: "Open panel", kind: "mod", source: "mymod" }),
    ]
    const labels: IKoLabelsResponse = {
        labels: { "a.shortcut": "Realms map mode" },
        groups: { "main > minimap": "Minimap map modes" },
    }

    it("matches search terms across label, description, group, id and chord", () => {
        expect(filterActions(actions, "", action => action.currentChord, labels)).toHaveLength(3)
        expect(filterActions(actions, "realms", action => action.currentChord, labels).map(a => a.id)).toEqual([
            "a.shortcut",
        ])
        expect(filterActions(actions, "engine", action => action.currentChord, labels).map(a => a.id)).toEqual([
            "b.shortcut",
        ])
        expect(filterActions(actions, "CTRL+", action => action.currentChord, labels)).toHaveLength(0)
        const withChord = [makeAction({ id: "d.shortcut", label: "Other", currentChord: "CTRL+ALT+P" })]
        expect(filterActions(withChord, "ctrl+alt", action => action.currentChord, noLabels).map(a => a.id)).toEqual([
            "d.shortcut",
        ])
    })

    it("groups by the action group in first-seen order and uses group heading labels", () => {
        const groups = groupActions(actions, labels)
        expect(groups.map(group => group.group)).toEqual(["main > minimap", "Engine", "mymod"])
        expect(groups[0].heading).toBe("Minimap map modes")
        expect(groups[1].heading).toBe("Engine")
    })
})

describe("row presentation helpers", () => {
    it("summarises divergent declarations and counts unbound rows", () => {
        const action = makeAction({
            id: "close_button.shortcut",
            divergent: true,
            declarations: [
                {
                    file: "a.gui",
                    windowPath: "",
                    window: "",
                    element: "close_button",
                    property: "shortcut",
                    key: "ESCAPE",
                    bound: true,
                    line: 1,
                },
                {
                    file: "a.gui",
                    windowPath: "",
                    window: "",
                    element: "close_button",
                    property: "shortcut",
                    key: "z",
                    bound: true,
                    line: 2,
                },
                {
                    file: "a.gui",
                    windowPath: "",
                    window: "",
                    element: "close_button",
                    property: "shortcut",
                    key: "",
                    bound: false,
                    line: 3,
                },
            ],
        })
        expect(summariseDeclarations(action.declarations)).toBe("ESCAPE x1, z x1, Unbound x1")
    })

    it("detects Escape-bound actions", () => {
        expect(actionUsesEscape(makeAction({ id: "a", defaultChord: "ESCAPE" }))).toBe(true)
        const withEscapeDeclaration = makeAction({
            id: "b",
            declarations: [
                {
                    file: "a.gui",
                    windowPath: "",
                    window: "",
                    element: "AgreeButton",
                    property: "shortcut",
                    key: "ESCAPE",
                    bound: true,
                    line: 1,
                },
            ],
        })
        expect(actionUsesEscape(withEscapeDeclaration)).toBe(true)
        expect(actionUsesEscape(makeAction({ id: "c", defaultChord: "ENTER" }))).toBe(false)
    })

    it("produces kind badges and conflict titles", () => {
        expect(actionKindBadge(makeAction({ id: "a", kind: "mod" }))).toBe("Mod")
        expect(actionKindBadge(makeAction({ id: "b", kind: "engine_tap" }))).toBe("Engine")
        expect(actionKindBadge(makeAction({ id: "c", property: "priority_shortcut" }))).toBe("Priority")
        expect(actionKindBadge(makeAction({ id: "d" }))).toBe("")
        expect(conflictTitleText(["A", "B"])).toBe("A, B")
        expect(conflictTitleText(["1", "2", "3", "4", "5", "6", "7"])).toBe("1, 2, 3, 4, 5, 6, ...")
    })

    it("extracts error messages", () => {
        expect(errorMessage(new Error("boom"))).toBe("boom")
        expect(errorMessage("plain")).toBe("plain")
        expect(errorMessage(null)).toBe("Unknown error")
    })
})
