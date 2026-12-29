import { createElement } from "react"
import { renderToStaticMarkup } from "react-dom/server"
import { describe, expect, it } from "vitest"
import { KoChordCapture } from "./KoChordCapture"
import type { IKoChordCaptureProps } from "./KoChordCapture"

const props = (overrides: Partial<IKoChordCaptureProps> = {}): IKoChordCaptureProps => ({
    actionId: "test_action",
    actionLabel: "Test action",
    toggleChord: "F10",
    failureMessage: null,
    onCaptured: () => undefined,
    onCancel: () => undefined,
    onFailure: () => undefined,
    ...overrides,
})

const render = (overrides: Partial<IKoChordCaptureProps> = {}): string =>
    renderToStaticMarkup(createElement(KoChordCapture, props(overrides)))

describe("KoChordCapture", () => {
    it("renders a focusable non-editable button control", () => {
        const html = render()
        expect(html).toContain('<button type="button" class="ko-capture-control"')
        expect(html).toContain('data-capture-action="test_action"')
        expect(html).toContain('aria-label="Capturing chord for Test action"')
        expect(html).toContain('<span class="ko-capture-label">Press keys...</span>')
        expect(html).not.toContain("<input")
        expect(html).not.toContain("<textarea")
        expect(html).not.toContain("<select")
        expect(html.toLowerCase()).not.toContain("contenteditable")
    })

    it("shows live modifier chips and the inline failure message", () => {
        const html = render({ failureMessage: "invalid chord: the Windows key cannot be used" })
        expect(html).toContain("CTRL")
        expect(html).toContain("ALT")
        expect(html).toContain("SHIFT")
        expect(html).toContain('role="alert"')
        expect(html).toContain("invalid chord: the Windows key cannot be used")
    })
})
