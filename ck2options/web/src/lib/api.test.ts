import { describe, expect, it } from "vitest"
import {
    extractApiError,
    interpretProbe,
    parseActionReply,
    parseActionsReply,
    parseActionsResponse,
    parseLabelsResponse,
    parsePresetsResponse,
} from "./api"

const actionJson = {
    id: "mapmode_realms.shortcut",
    group: "multiple",
    groups: ["country_selection_panel > lobby > top_window", "main > minimap > mapmodes"],
    label: "Mapmode realms",
    description: "Open the realms map mode.",
    kind: "gui",
    source: "vanilla",
    property: "shortcut",
    defaultChord: "W",
    currentChord: "W",
    isOverride: false,
    divergent: false,
    declarationCount: 2,
    declarations: [
        {
            file: "frontend.gui",
            windowPath: "country_selection_panel > lobby > top_window",
            window: "top_window",
            element: "mapmode_realms",
            property: "shortcut",
            key: "w",
            bound: true,
            line: 5248,
        },
    ],
}

describe("parseActionsResponse", () => {
    it("parses the section 8.1 contract shape", () => {
        const parsed = parseActionsResponse({
            version: 1,
            available: true,
            lastError: null,
            menuOpen: false,
            toggle: "F10",
            actions: [
                actionJson,
                {
                    id: "mymod_open_panel",
                    group: "mymod",
                    groups: ["mymod"],
                    label: "Open my panel",
                    kind: "mod",
                    source: "mymod",
                    property: "custom",
                    defaultChord: "CTRL+ALT+P",
                    currentChord: "CTRL+ALT+P",
                    isOverride: false,
                    divergent: false,
                    declarationCount: 0,
                    declarations: [],
                },
            ],
            conflicts: [{ chord: "ESCAPE", actionIds: ["a.shortcut", "b.shortcut"] }],
        })
        expect(parsed).not.toBeNull()
        expect(parsed?.toggle).toBe("F10")
        expect(parsed?.actions).toHaveLength(2)
        expect(parsed?.actions[0].declarations[0].key).toBe("w")
        expect(parsed?.actions[1].kind).toBe("mod")
        expect(parsed?.conflicts).toEqual([{ chord: "ESCAPE", actionIds: ["a.shortcut", "b.shortcut"] }])
    })

    it("accepts the unavailable shape and tolerates missing optional fields", () => {
        const parsed = parseActionsResponse({ available: false, lastError: "CK2KEYBIND is not available", actions: [] })
        expect(parsed?.available).toBe(false)
        expect(parsed?.lastError).toBe("CK2KEYBIND is not available")
        expect(parsed?.actions).toEqual([])
        const minimal = parseActionsResponse({ actions: [{ id: "x.shortcut" }] })
        expect(minimal?.actions[0].group).toBe("multiple")
        expect(minimal?.actions[0].kind).toBe("gui")
        expect(minimal?.actions[0].label).toBe("x.shortcut")
    })

    it("rejects payloads without an actions array", () => {
        expect(parseActionsResponse({})).toBeNull()
        expect(parseActionsResponse("<html>")).toBeNull()
        expect(parseActionsResponse(null)).toBeNull()
    })
})

describe("interpretProbe", () => {
    it("treats a contract actions payload as live", () => {
        const result = interpretProbe(true, { available: true, toggle: "F10", actions: [], conflicts: [] })
        expect(result.kind).toBe("live")
    })

    it("treats an HTML or malformed 200 as unreachable (mock fallback)", () => {
        expect(interpretProbe(true, null).kind).toBe("unreachable")
        expect(interpretProbe(true, { nope: true }).kind).toBe("unreachable")
        expect(interpretProbe(false, null).kind).toBe("unreachable")
    })

    it("surfaces a host JSON error as unavailable instead of mock data", () => {
        const result = interpretProbe(false, { status: 503, error: "CK2KEYBIND is not available" })
        expect(result.kind).toBe("unavailable")
        if (result.kind === "unavailable") {
            expect(result.initial.available).toBe(false)
            expect(result.initial.lastError).toBe("CK2KEYBIND is not available")
            expect(result.initial.actions).toEqual([])
        }
    })
})

describe("parsePresetsResponse and parseLabelsResponse", () => {
    it("parses presets with bindings", () => {
        const presets = parsePresetsResponse({
            presets: [
                {
                    id: "ck3-wasd",
                    name: "CK3 style WASD",
                    description: "Camera on WASD.",
                    bindings: { "engine.camera.up": "W", "mapmode_realms.shortcut": "" },
                },
            ],
        })
        expect(presets).toHaveLength(1)
        expect(presets[0].bindings["engine.camera.up"]).toBe("W")
        expect(presets[0].bindings["mapmode_realms.shortcut"]).toBe("")
    })

    it("tolerates empty or malformed preset responses", () => {
        expect(parsePresetsResponse({})).toEqual([])
        expect(parsePresetsResponse({ presets: [{ name: "missing id" }] })).toEqual([])
    })

    it("parses label overlays in string and object form", () => {
        const labels = parseLabelsResponse({
            labels: {
                "engine.camera.up": "Pan camera up",
                "mapmode_realms.shortcut": { label: "Realms", description: "Open realms" },
            },
            groups: { "main > minimap > mapmodes": "Minimap map modes" },
        })
        expect(labels.labels["engine.camera.up"]).toBe("Pan camera up")
        expect(labels.labels["mapmode_realms.shortcut"]).toEqual({
            label: "Realms",
            description: "Open realms",
            group: undefined,
        })
        expect(labels.groups["main > minimap > mapmodes"]).toBe("Minimap map modes")
    })

    it("returns empty overlays for missing data", () => {
        expect(parseLabelsResponse(null)).toEqual({ labels: {}, groups: {} })
    })
})

describe("reply parsing and errors", () => {
    it("parses action and actions replies", () => {
        const reply = parseActionReply({ action: actionJson, conflicts: [] })
        expect(reply.action?.id).toBe("mapmode_realms.shortcut")
        expect(parseActionReply(null).action).toBeNull()
        const listReply = parseActionsReply({ actions: [actionJson], conflicts: [] })
        expect(listReply.actions).toHaveLength(1)
        expect(() => parseActionsReply({})).toThrow()
    })

    it("extracts the API error text and falls back to the HTTP status", () => {
        expect(extractApiError({ status: 400, error: "unknown action 'foo'" }, 400)).toBe("unknown action 'foo'")
        expect(extractApiError({ message: "bad body" }, 400)).toBe("bad body")
        expect(extractApiError({}, 503)).toBe("HTTP 503")
        expect(extractApiError(null, 404)).toBe("HTTP 404")
    })
})
