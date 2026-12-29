import { describe, expect, it } from "vitest"
import { createMockBackend } from "./mockBackend"

describe("createMockBackend", () => {
    it("serves actions, presets and labels with conflicts computed", async () => {
        const backend = createMockBackend(false)
        const response = await backend.fetchActions()
        expect(response.available).toBe(true)
        expect(response.toggle).toBe("F10")
        expect(response.actions.length).toBeGreaterThan(15)
        expect(response.actions.some(action => action.kind === "mod")).toBe(true)
        const escapeConflict = response.conflicts.find(conflict => conflict.chord === "ESCAPE")
        expect(escapeConflict?.actionIds.length).toBeGreaterThan(1)
        const presets = await backend.fetchPresets()
        expect(presets.map(preset => preset.id)).toContain("ck3-wasd")
        const labels = await backend.fetchLabels()
        expect(labels.groups["main > minimap > mapmodes"]).toBe("Minimap map modes")
    })

    it("supports a large fixture list for list performance checks", async () => {
        const backend = createMockBackend(true)
        const response = await backend.fetchActions()
        expect(response.actions.length).toBeGreaterThan(140)
    })

    it("stages and resets chords", async () => {
        const backend = createMockBackend(false)
        const reply = await backend.setChord("mapmode_realms.shortcut", "Y")
        expect(reply.action?.currentChord).toBe("Y")
        expect(reply.action?.isOverride).toBe(true)
        const reset = await backend.resetAction("mapmode_realms.shortcut")
        expect(reset.action?.currentChord).toBe("W")
        expect(reset.action?.isOverride).toBe(false)
    })

    it("rejects invalid chords and unknown actions with the design error text", async () => {
        const backend = createMockBackend(false)
        await expect(backend.setChord("mapmode_realms.shortcut", "F10")).rejects.toThrow(
            "reserved: 'F10' is the menu toggle"
        )
        await expect(backend.setChord("nope.shortcut", "Y")).rejects.toThrow("unknown action 'nope.shortcut'")
    })

    it("applies presets all-or-nothing", async () => {
        const backend = createMockBackend(false)
        const reply = await backend.applyPreset("ck3-wasd")
        const cameraUp = reply.actions.find(action => action.id === "engine.camera.up")
        const realms = reply.actions.find(action => action.id === "mapmode_realms.shortcut")
        expect(cameraUp?.currentChord).toBe("W")
        expect(realms?.currentChord).toBe("")
        expect(realms?.isOverride).toBe(true)
        await expect(backend.applyPreset("missing")).rejects.toThrow("unknown preset 'missing'")
    })

    it("reset all restores every action default", async () => {
        const backend = createMockBackend(false)
        await backend.applyPreset("ck3-wasd")
        const reply = await backend.resetAll()
        expect(reply.actions.every(action => action.currentChord === action.defaultChord)).toBe(true)
        expect(reply.actions.every(action => !action.isOverride)).toBe(true)
    })
})
