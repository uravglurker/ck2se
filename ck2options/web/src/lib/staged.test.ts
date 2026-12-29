import { describe, expect, it } from "vitest"
import {
    applyActionReply,
    applyActionsReply,
    clearStagedAction,
    effectiveChord,
    getDirtyEdits,
    mergeAction,
    stageChord,
    stageReset,
} from "./staged"
import type { IKoAction, IKoActionsResponse, IKoStagedMap } from "../types/keybind"

const makeAction = (id: string, currentChord: string, defaultChord: string, isOverride: boolean): IKoAction => ({
    id,
    group: "group",
    groups: ["group"],
    label: id,
    description: "description of " + id,
    kind: "gui",
    source: "vanilla",
    property: "shortcut",
    defaultChord,
    currentChord,
    isOverride,
    divergent: false,
    declarationCount: 0,
    declarations: [],
})

const baseState = (actions: IKoAction[]): IKoActionsResponse => ({
    version: 1,
    available: true,
    lastError: null,
    menuOpen: false,
    toggle: "F10",
    actions,
    conflicts: [],
})

describe("staged edits", () => {
    const action = makeAction("a.shortcut", "W", "W", false)

    it("stages a chord when it differs from the current chord", () => {
        const staged = stageChord({}, action, "CTRL+W")
        expect(staged["a.shortcut"]).toEqual({ chord: "CTRL+W", reset: false })
        expect(effectiveChord(action, staged)).toBe("CTRL+W")
        expect(getDirtyEdits([action], staged)).toEqual([{ actionId: "a.shortcut", kind: "chord", chord: "CTRL+W" }])
    })

    it("clears the staged entry when the chord returns to the current chord", () => {
        const staged = stageChord({ "a.shortcut": { chord: "CTRL+W", reset: false } }, action, "W")
        expect(staged).toEqual({})
        expect(getDirtyEdits([action], staged)).toEqual([])
    })

    it("stages reset only when the action has an override", () => {
        const overridden = makeAction("b.shortcut", "Y", "W", true)
        const staged = stageReset({}, overridden)
        expect(staged["b.shortcut"]).toEqual({ chord: "W", reset: true })
        expect(effectiveChord(overridden, staged)).toBe("W")
        expect(getDirtyEdits([overridden], staged)).toEqual([{ actionId: "b.shortcut", kind: "reset", chord: "W" }])
        expect(stageReset({}, action)).toEqual({})
    })

    it("clears staged edits for one action", () => {
        const staged: IKoStagedMap = {
            "a.shortcut": { chord: "X", reset: false },
            "b.shortcut": { chord: "Y", reset: false },
        }
        expect(clearStagedAction(staged, "a.shortcut")).toEqual({
            "b.shortcut": { chord: "Y", reset: false },
        })
        expect(clearStagedAction(staged, "missing")).toBe(staged)
    })

    it("handles unbound staged chords and unbound defaults", () => {
        const unbound = makeAction("engine.camera.up", "", "", false)
        const staged = stageChord({}, unbound, "W")
        expect(effectiveChord(unbound, staged)).toBe("W")
        const cleared = stageChord(staged, unbound, "")
        expect(cleared).toEqual({})
        const clearedToUnbound = stageChord({}, makeAction("c.shortcut", "C", "C", false), "")
        expect(effectiveChord(makeAction("c.shortcut", "C", "C", false), clearedToUnbound)).toBe("")
        expect(getDirtyEdits([makeAction("c.shortcut", "C", "C", false)], clearedToUnbound)).toEqual([
            { actionId: "c.shortcut", kind: "chord", chord: "" },
        ])
    })
})

describe("server response merging", () => {
    it("merges an updated action into the list", () => {
        const first = makeAction("a.shortcut", "W", "W", false)
        const second = makeAction("b.shortcut", "X", "X", false)
        const updated: IKoAction = { ...first, currentChord: "CTRL+W", isOverride: true }
        const merged = mergeAction([first, second], updated)
        expect(merged.map(item => item.id)).toEqual(["a.shortcut", "b.shortcut"])
        expect(merged[0].currentChord).toBe("CTRL+W")
        expect(merged[0].isOverride).toBe(true)
    })

    it("applies a single action reply", () => {
        const first = makeAction("a.shortcut", "W", "W", false)
        const state = baseState([first])
        const reply = { action: { ...first, currentChord: "CTRL+W", isOverride: true }, conflicts: [] }
        const next = applyActionReply(state, reply)
        expect(next.actions[0].currentChord).toBe("CTRL+W")
        expect(applyActionReply(state, { action: null, conflicts: [] })).toBe(state)
    })

    it("replaces the action list on reset all and preset apply, keeping descriptions", () => {
        const first = makeAction("a.shortcut", "CTRL+W", "W", true)
        const state = baseState([first])
        const reply = {
            actions: [{ ...first, description: "", currentChord: "W", isOverride: false }],
            conflicts: [],
        }
        const next = applyActionsReply(state, reply)
        expect(next.actions[0].currentChord).toBe("W")
        expect(next.actions[0].isOverride).toBe(false)
        expect(next.actions[0].description).toBe("description of a.shortcut")
    })
})
