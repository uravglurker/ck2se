// @vitest-environment jsdom
import { act, useState } from "react"
import type { ReactElement } from "react"
import { createElement } from "react"
import { createRoot } from "react-dom/client"
import { afterEach, describe, expect, it, vi } from "vitest"
import { KoSelect } from "./KoSelect"

const actGlobal = globalThis as { IS_REACT_ACT_ENVIRONMENT?: boolean }
actGlobal.IS_REACT_ACT_ENVIRONMENT = true

const options = [
    { value: "ck3-wasd", label: "CK3 style WASD" },
    { value: "traditional", label: "Traditional CK2" },
]

interface ISelectHarnessProps {
    onChange: (value: string) => void
    disabled?: boolean
}

const SelectHarness = ({ onChange, disabled = false }: ISelectHarnessProps) => {
    const [value, setValue] = useState("")
    return createElement(KoSelect, {
        value,
        options,
        ariaLabel: "Keybinding preset",
        placeholder: "Select a preset...",
        disabled,
        onChange: next => {
            onChange(next)
            setValue(next)
        },
    })
}

const mount = (element: ReactElement) => {
    const container = document.createElement("div")
    document.body.appendChild(container)
    const root = createRoot(container)
    act(() => {
        root.render(element)
    })
    return {
        container,
        unmount: () => {
            act(() => root.unmount())
            container.remove()
        },
    }
}

const click = (element: Element | null): void => {
    if (!(element instanceof HTMLElement)) throw new Error("missing element")
    act(() => {
        element.click()
    })
}

const trigger = (container: HTMLElement): HTMLButtonElement => {
    const element = container.querySelector(".ko-select-trigger")
    if (!(element instanceof HTMLButtonElement)) throw new Error("missing select trigger")
    return element
}

const optionButton = (container: HTMLElement, label: string): HTMLButtonElement => {
    const buttons = Array.from(container.querySelectorAll<HTMLButtonElement>(".ko-select-option"))
    const match = buttons.find(button => button.textContent === label)
    if (!match) throw new Error(`missing option '${label}'`)
    return match
}

let cleanup: (() => void) | null = null

afterEach(() => {
    cleanup?.()
    cleanup = null
})

describe("KoSelect", () => {
    it("renders a button trigger and no listbox until opened", () => {
        const onChange = vi.fn()
        const view = mount(createElement(SelectHarness, { onChange }))
        cleanup = view.unmount
        const button = trigger(view.container)
        expect(button.getAttribute("aria-label")).toBe("Keybinding preset")
        expect(button.getAttribute("aria-expanded")).toBe("false")
        expect(button.textContent).toContain("Select a preset...")
        expect(view.container.querySelector('[role="listbox"]')).toBeNull()
        expect(onChange).not.toHaveBeenCalled()
    })

    it("opens the in-page listbox, chooses an option and closes", () => {
        const onChange = vi.fn()
        const view = mount(createElement(SelectHarness, { onChange }))
        cleanup = view.unmount
        click(trigger(view.container))
        expect(trigger(view.container).getAttribute("aria-expanded")).toBe("true")
        const listbox = view.container.querySelector('[role="listbox"]')
        expect(listbox).not.toBeNull()
        expect(Array.from(view.container.querySelectorAll('[role="option"]')).map(node => node.textContent)).toEqual([
            "Select a preset...",
            "CK3 style WASD",
            "Traditional CK2",
        ])
        click(optionButton(view.container, "CK3 style WASD"))
        expect(onChange).toHaveBeenCalledWith("ck3-wasd")
        expect(trigger(view.container).textContent).toContain("CK3 style WASD")
        expect(trigger(view.container).getAttribute("aria-expanded")).toBe("false")
        expect(view.container.querySelector('[role="listbox"]')).toBeNull()
    })

    it("closes on the backdrop and on Escape without changing the value", () => {
        const onChange = vi.fn()
        const view = mount(createElement(SelectHarness, { onChange }))
        cleanup = view.unmount
        click(trigger(view.container))
        click(view.container.querySelector(".ko-select-backdrop"))
        expect(view.container.querySelector('[role="listbox"]')).toBeNull()

        click(trigger(view.container))
        act(() => {
            trigger(view.container).dispatchEvent(new KeyboardEvent("keydown", { key: "Escape", bubbles: true }))
        })
        expect(view.container.querySelector('[role="listbox"]')).toBeNull()
        expect(onChange).not.toHaveBeenCalled()
    })

    it("does not open while disabled", () => {
        const onChange = vi.fn()
        const view = mount(createElement(SelectHarness, { onChange, disabled: true }))
        cleanup = view.unmount
        expect(trigger(view.container).disabled).toBe(true)
        click(trigger(view.container))
        expect(view.container.querySelector('[role="listbox"]')).toBeNull()
        expect(onChange).not.toHaveBeenCalled()
    })
})
