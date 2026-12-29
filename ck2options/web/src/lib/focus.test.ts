import { afterEach, describe, expect, it } from "vitest"
import { blurEditableFocus, isEditableElement } from "./focus"

describe("isEditableElement", () => {
    it("matches the CK2UI editable gate inputs, textareas, selects and contentEditable", () => {
        expect(isEditableElement({ tagName: "INPUT" })).toBe(true)
        expect(isEditableElement({ tagName: "textarea" })).toBe(true)
        expect(isEditableElement({ tagName: "SELECT" })).toBe(true)
        expect(isEditableElement({ tagName: "DIV", isContentEditable: true })).toBe(true)
    })

    it("does not match non-editable controls", () => {
        expect(isEditableElement({ tagName: "BUTTON" })).toBe(false)
        expect(isEditableElement({ tagName: "DIV" })).toBe(false)
        expect(isEditableElement({ tagName: "DIV", isContentEditable: false })).toBe(false)
        expect(isEditableElement(null)).toBe(false)
        expect(isEditableElement(undefined)).toBe(false)
    })
})

describe("blurEditableFocus", () => {
    const originalDocument = Object.getOwnPropertyDescriptor(globalThis, "document")

    afterEach(() => {
        if (originalDocument === undefined) {
            Reflect.deleteProperty(globalThis, "document")
        } else {
            Object.defineProperty(globalThis, "document", originalDocument)
        }
    })

    it("blurs a focused editable element", () => {
        let blurred = false
        const activeElement = {
            tagName: "INPUT",
            blur: () => {
                blurred = true
            },
        }
        Object.defineProperty(globalThis, "document", { value: { activeElement }, configurable: true })
        expect(blurEditableFocus()).toBe(true)
        expect(blurred).toBe(true)
    })

    it("leaves a focused non-editable control alone", () => {
        let blurred = false
        const activeElement = {
            tagName: "BUTTON",
            blur: () => {
                blurred = true
            },
        }
        Object.defineProperty(globalThis, "document", { value: { activeElement }, configurable: true })
        expect(blurEditableFocus()).toBe(false)
        expect(blurred).toBe(false)
    })
})
