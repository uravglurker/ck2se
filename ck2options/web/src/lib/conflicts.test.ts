import { describe, expect, it } from "vitest"
import { buildConflictMap, computeConflicts } from "./conflicts"
import type { IKoAction, IKoStagedMap } from "../types/keybind"

const makeAction = (id: string, currentChord: string, defaultChord = currentChord): IKoAction => ({
    id,
    group: "test",
    groups: ["test"],
    label: id,
    description: "",
    kind: "gui",
    source: "vanilla",
    property: "shortcut",
    defaultChord,
    currentChord,
    isOverride: currentChord !== defaultChord,
    divergent: false,
    declarationCount: 0,
    declarations: [],
})

describe("computeConflicts", () => {
    it("groups actions sharing a non-empty chord and ignores unbound actions", () => {
        const actions = [
            makeAction("a.shortcut", "ESCAPE"),
            makeAction("b.shortcut", "ESCAPE"),
            makeAction("c.shortcut", "W"),
            makeAction("d.shortcut", ""),
            makeAction("e.shortcut", ""),
            makeAction("f.shortcut", "ESCAPE"),
        ]
        expect(computeConflicts(actions, {})).toEqual([
            { chord: "ESCAPE", actionIds: ["a.shortcut", "b.shortcut", "f.shortcut"] },
        ])
    })

    it("compares chords case-sensitively", () => {
        const actions = [makeAction("a.shortcut", "V"), makeAction("b.shortcut", "v")]
        expect(computeConflicts(actions, {})).toEqual([])
    })

    it("uses staged chords and staged resets for effective conflicts", () => {
        const actions = [makeAction("a.shortcut", "W"), makeAction("b.shortcut", "X", "X")]
        expect(computeConflicts(actions, {})).toEqual([])
        const stagedChord: IKoStagedMap = { "a.shortcut": { chord: "X", reset: false } }
        expect(computeConflicts(actions, stagedChord)).toEqual([
            { chord: "X", actionIds: ["a.shortcut", "b.shortcut"] },
        ])
        const overrideActions = [
            makeAction("a.shortcut", "W"),
            makeAction("b.shortcut", "Y", "X"),
            makeAction("c.shortcut", "X"),
        ]
        const stagedReset: IKoStagedMap = { "b.shortcut": { chord: "X", reset: true } }
        expect(computeConflicts(overrideActions, stagedReset)).toEqual([
            { chord: "X", actionIds: ["b.shortcut", "c.shortcut"] },
        ])
    })
})

describe("buildConflictMap", () => {
    it("maps each action to the other actions sharing its chord", () => {
        const map = buildConflictMap([{ chord: "ESCAPE", actionIds: ["a", "b", "c"] }])
        expect(map.get("a")).toEqual({ chord: "ESCAPE", otherActionIds: ["b", "c"] })
        expect(map.get("b")).toEqual({ chord: "ESCAPE", otherActionIds: ["a", "c"] })
        expect(map.get("c")).toEqual({ chord: "ESCAPE", otherActionIds: ["a", "b"] })
        expect(map.get("d")).toBeUndefined()
    })

    it("ignores singletons", () => {
        const map = buildConflictMap([{ chord: "W", actionIds: ["a"] }])
        expect(map.size).toBe(0)
    })
})
