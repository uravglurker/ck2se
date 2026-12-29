import { describe, expect, it } from "vitest"
import {
    buildChord,
    canonicalKeyFromCode,
    formatKeyCapLabel,
    modifierStateFromEvent,
    resolveCaptureEvent,
    splitChord,
    splitChordTokens,
    validateChord,
} from "./chord"
import type { IKoKeyEventLike } from "../types/keybind"

const keyEvent = (input: Partial<IKoKeyEventLike> & { code: string }): IKoKeyEventLike => ({
    key: "",
    ctrlKey: false,
    altKey: false,
    shiftKey: false,
    metaKey: false,
    ...input,
})

describe("buildChord", () => {
    it("orders modifiers CTRL, ALT, SHIFT before the key", () => {
        expect(buildChord({ ctrl: true, alt: true, shift: true, key: "K" })).toBe("CTRL+ALT+SHIFT+K")
        expect(buildChord({ ctrl: true, alt: false, shift: true, key: "W" })).toBe("CTRL+SHIFT+W")
        expect(buildChord({ ctrl: false, alt: true, shift: false, key: "Q" })).toBe("ALT+Q")
        expect(buildChord({ ctrl: false, alt: false, shift: true, key: "V" })).toBe("SHIFT+V")
        expect(buildChord({ ctrl: false, alt: false, shift: false, key: "V" })).toBe("V")
    })

    it("keeps SHIFT+V distinct from V", () => {
        expect(buildChord({ ctrl: false, alt: false, shift: true, key: "V" })).not.toBe(
            buildChord({ ctrl: false, alt: false, shift: false, key: "V" })
        )
    })
})

describe("chord formatting", () => {
    it("splits tokens and parts", () => {
        expect(splitChordTokens("CTRL+ALT+SHIFT+K")).toEqual(["CTRL", "ALT", "SHIFT", "K"])
        expect(splitChordTokens("SHIFT+V")).toEqual(["SHIFT", "V"])
        expect(splitChordTokens("")).toEqual([])
        expect(splitChord("CTRL+SHIFT+W")).toEqual({ modifiers: ["CTRL", "SHIFT"], key: "W" })
        expect(splitChord("")).toEqual({ modifiers: [], key: "" })
    })

    it("formats keycap labels", () => {
        expect(formatKeyCapLabel("LEFT_BRACKET")).toBe("[")
        expect(formatKeyCapLabel("SLASH")).toBe("/")
        expect(formatKeyCapLabel("PAGE_UP")).toBe("PAGE UP")
        expect(formatKeyCapLabel("CTRL")).toBe("CTRL")
    })

    it("maps physical key codes to the chord vocabulary", () => {
        expect(canonicalKeyFromCode("KeyA")).toBe("A")
        expect(canonicalKeyFromCode("Digit7")).toBe("7")
        expect(canonicalKeyFromCode("F12")).toBe("F12")
        expect(canonicalKeyFromCode("F13")).toBeNull()
        expect(canonicalKeyFromCode("ArrowUp")).toBe("UP")
        expect(canonicalKeyFromCode("PageDown")).toBe("PAGE_DOWN")
        expect(canonicalKeyFromCode("NumpadEnter")).toBe("KP_ENTER")
        expect(canonicalKeyFromCode("Quote")).toBe("APOSTROPHE")
        expect(canonicalKeyFromCode("Slash")).toBe("SLASH")
        expect(canonicalKeyFromCode("CapsLock")).toBeNull()
        expect(canonicalKeyFromCode("Numpad1")).toBeNull()
    })
})

describe("resolveCaptureEvent", () => {
    it("captures modifier combinations in canonical order", () => {
        expect(resolveCaptureEvent(keyEvent({ code: "KeyW", ctrlKey: true, shiftKey: true }), "F10")).toEqual({
            kind: "chord",
            chord: "CTRL+SHIFT+W",
        })
        expect(resolveCaptureEvent(keyEvent({ code: "KeyV", shiftKey: true }), "F10")).toEqual({
            kind: "chord",
            chord: "SHIFT+V",
        })
        expect(resolveCaptureEvent(keyEvent({ code: "KeyV" }), "F10")).toEqual({ kind: "chord", chord: "V" })
        expect(resolveCaptureEvent(keyEvent({ code: "Digit1", altKey: true }), "F10")).toEqual({
            kind: "chord",
            chord: "ALT+1",
        })
    })

    it("rejects modifier-only presses without an error", () => {
        expect(resolveCaptureEvent(keyEvent({ code: "ControlLeft", ctrlKey: true }), "F10")).toEqual({
            kind: "modifier",
        })
        expect(resolveCaptureEvent(keyEvent({ code: "ShiftRight", shiftKey: true }), "F10")).toEqual({
            kind: "modifier",
        })
    })

    it("keeps a lone Windows key press armed and rejects it only in a chord", () => {
        expect(resolveCaptureEvent(keyEvent({ code: "MetaLeft", metaKey: true }), "F10")).toEqual({
            kind: "modifier",
        })
        expect(resolveCaptureEvent(keyEvent({ code: "KeyV", metaKey: true }), "F10")).toEqual({
            kind: "error",
            message: "invalid chord: the Windows key cannot be used",
        })
    })

    it("cancels on Escape", () => {
        expect(resolveCaptureEvent(keyEvent({ code: "Escape", key: "Escape" }), "F10")).toEqual({ kind: "cancel" })
    })

    it("rejects the Windows key", () => {
        expect(resolveCaptureEvent(keyEvent({ code: "KeyV", metaKey: true }), "F10")).toEqual({
            kind: "error",
            message: "invalid chord: the Windows key cannot be used",
        })
    })

    it("rejects unsupported keys with a clear message", () => {
        expect(resolveCaptureEvent(keyEvent({ code: "CapsLock" }), "F10")).toEqual({
            kind: "error",
            message: "invalid chord: key 'CAPS_LOCK' is not supported in a chord",
        })
        expect(resolveCaptureEvent(keyEvent({ code: "Numpad1" }), "F10")).toEqual({
            kind: "error",
            message: "invalid chord: key 'NUMPAD1' is not supported in a chord",
        })
    })

    it("rejects the configured toggle chord", () => {
        expect(resolveCaptureEvent(keyEvent({ code: "F10" }), "F10")).toEqual({
            kind: "error",
            message: "reserved: 'F10' is the menu toggle",
        })
        expect(resolveCaptureEvent(keyEvent({ code: "F11" }), "F10")).toEqual({ kind: "chord", chord: "F11" })
    })
})

describe("modifierStateFromEvent", () => {
    it("tracks modifier keys down and up", () => {
        expect(modifierStateFromEvent(keyEvent({ code: "ControlLeft", ctrlKey: true }), "down")).toEqual({
            ctrl: true,
            alt: false,
            shift: false,
            meta: false,
        })
        expect(modifierStateFromEvent(keyEvent({ code: "ControlLeft", ctrlKey: false }), "up")).toEqual({
            ctrl: false,
            alt: false,
            shift: false,
            meta: false,
        })
        expect(
            modifierStateFromEvent(keyEvent({ code: "KeyA", ctrlKey: true, altKey: true, shiftKey: true }), "down")
        ).toEqual({ ctrl: true, alt: true, shift: true, meta: false })
        expect(modifierStateFromEvent(keyEvent({ code: "KeyA", ctrlKey: true }), "up")).toEqual({
            ctrl: true,
            alt: false,
            shift: false,
            meta: false,
        })
    })
})

describe("validateChord", () => {
    it("accepts canonical chords and the unbound form", () => {
        expect(validateChord("CTRL+ALT+SHIFT+K")).toEqual({ ok: true, chord: "CTRL+ALT+SHIFT+K" })
        expect(validateChord("SHIFT+V")).toEqual({ ok: true, chord: "SHIFT+V" })
        expect(validateChord("ESCAPE")).toEqual({ ok: true, chord: "ESCAPE" })
        expect(validateChord("PAGE_UP")).toEqual({ ok: true, chord: "PAGE_UP" })
        expect(validateChord("SHIFT+SLASH")).toEqual({ ok: true, chord: "SHIFT+SLASH" })
        expect(validateChord("")).toEqual({ ok: true, chord: "" })
        expect(validateChord("KP_ENTER")).toEqual({ ok: true, chord: "KP_ENTER" })
    })

    it("returns the exact error strings from the design", () => {
        expect(validateChord("CTRL+CTRL+V")).toEqual({
            ok: false,
            error: "invalid chord: modifier 'CTRL' repeated",
        })
        expect(validateChord("SHIFT+CTRL+V")).toEqual({
            ok: false,
            error: "invalid chord: expected order CTRL+ALT+SHIFT+KEY",
        })
        expect(validateChord("WIN+V")).toEqual({ ok: false, error: "invalid chord: unknown modifier 'WIN'" })
        expect(validateChord("CTRL+")).toEqual({
            ok: false,
            error: "invalid chord: a key is required after the modifiers",
        })
        expect(validateChord("CTRL+SHIFT")).toEqual({
            ok: false,
            error: "invalid chord: a key is required after the modifiers",
        })
        expect(validateChord("CTRL+CTRL")).toEqual({
            ok: false,
            error: "invalid chord: modifier 'CTRL' repeated",
        })
        expect(validateChord("FOO")).toEqual({ ok: false, error: "invalid chord: unknown key 'FOO'" })
        expect(validateChord("v")).toEqual({
            ok: false,
            error: "invalid chord: unknown key 'v' (key names are uppercase; SHIFT+V is a chord)",
        })
        expect(validateChord("CTRL+AAAA")).toEqual({ ok: false, error: "invalid chord: unknown key 'AAAA'" })
        expect(validateChord("F10", "F10")).toEqual({ ok: false, error: "reserved: 'F10' is the menu toggle" })
        expect(validateChord(`CTRL+${"A".repeat(50)}`)).toEqual({
            ok: false,
            error: "invalid chord: too long (max 48 bytes)",
        })
    })
})
