// @vitest-environment jsdom
import { act } from "react"
import type { ReactElement } from "react"
import { createElement } from "react"
import { createRoot } from "react-dom/client"
import { afterEach, describe, expect, it, vi } from "vitest"
import type { IKoAction } from "../types/keybind"
import { KoKeybindingsPanel } from "./KoKeybindingsPanel"

const actGlobal = globalThis as { IS_REACT_ACT_ENVIRONMENT?: boolean }
actGlobal.IS_REACT_ACT_ENVIRONMENT = true

interface IActionInput {
    id: string
    label: string
    group?: string
    kind?: IKoAction["kind"]
    source?: string
    property?: string
    defaultChord?: string
    currentChord?: string
    isOverride?: boolean
}

const action = (input: IActionInput): IKoAction => ({
    id: input.id,
    group: input.group ?? "main",
    groups: [input.group ?? "main"],
    label: input.label,
    description: "",
    kind: input.kind ?? "gui",
    source: input.source ?? "vanilla",
    property: input.property ?? "shortcut",
    defaultChord: input.defaultChord ?? "W",
    currentChord: input.currentChord ?? input.defaultChord ?? "W",
    isOverride:
        input.isOverride ?? (input.currentChord !== undefined && input.currentChord !== (input.defaultChord ?? "W")),
    divergent: false,
    declarationCount: 0,
    declarations: [],
})

const initialActions: IKoAction[] = [
    action({ id: "mapmode_realms.shortcut", label: "Realms map mode", defaultChord: "W" }),
    action({
        id: "engine.camera.up",
        label: "Camera up",
        group: "Engine",
        kind: "engine_hold",
        source: "ck2keybind",
        property: "",
        defaultChord: "",
    }),
]

const appliedActions: IKoAction[] = [
    action({ id: "mapmode_realms.shortcut", label: "Realms map mode", defaultChord: "W", currentChord: "E" }),
    action({
        id: "engine.camera.up",
        label: "Camera up",
        group: "Engine",
        kind: "engine_hold",
        source: "ck2keybind",
        property: "",
        defaultChord: "",
        currentChord: "W",
    }),
]

const presetsBody = {
    presets: [
        {
            id: "ck3-wasd",
            name: "CK3 style WASD",
            description: "Camera on WASD.",
            bindings: { "mapmode_realms.shortcut": "E", "engine.camera.up": "W" },
        },
        {
            id: "traditional",
            name: "Traditional CK2",
            description: "Everything at default.",
            bindings: {},
        },
    ],
}

interface IRecordedRequest {
    url: string
    method: string
    headers: Record<string, string>
    body: string
}

interface IFetchOptions {
    applyStatus?: number
    applyError?: string
}

const jsonResponse = (payload: unknown, status = 200) => ({
    ok: status >= 200 && status < 300,
    status,
    text: async () => JSON.stringify(payload),
})

const actionsResponse = (actions: IKoAction[]) => ({
    version: 1,
    available: true,
    lastError: null,
    menuOpen: true,
    toggle: "F10",
    actions,
    conflicts: [],
})

const createLiveFetch = (options: IFetchOptions = {}) => {
    const recorded: IRecordedRequest[] = []
    const fetchMock = vi.fn(async (input: string | URL | Request, init?: RequestInit) => {
        const url = typeof input === "string" ? input : input instanceof URL ? input.toString() : input.url
        const method = init?.method ?? "GET"
        const headers: Record<string, string> = {}
        if (init?.headers && !Array.isArray(init.headers)) {
            for (const [key, value] of Object.entries(init.headers)) headers[key] = String(value)
        }
        recorded.push({ url, method, headers, body: typeof init?.body === "string" ? init.body : "" })
        if (method === "GET" && url === "/ck2options/actions") return jsonResponse(actionsResponse(initialActions))
        if (method === "GET" && url === "/ck2options/presets") return jsonResponse(presetsBody)
        if (method === "GET" && url === "/ck2options/labels") return jsonResponse({ labels: {}, groups: {} })
        if (method === "POST" && url === "/ck2options/presets/ck3-wasd/apply") {
            if (options.applyStatus !== undefined && options.applyStatus >= 400) {
                return jsonResponse(
                    { status: options.applyStatus, error: options.applyError ?? "failed" },
                    options.applyStatus
                )
            }
            return jsonResponse(actionsResponse(appliedActions))
        }
        return jsonResponse({ status: 404, error: "not found" }, 404)
    })
    return { fetchMock, recorded }
}

const flush = async (): Promise<void> => {
    await act(async () => {
        await new Promise(resolve => setTimeout(resolve, 0))
    })
}

const waitFor = async (check: () => boolean): Promise<void> => {
    for (let attempt = 0; attempt < 100; attempt += 1) {
        if (check()) return
        await flush()
    }
    throw new Error("timed out waiting for the expected page state")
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
    if (!(element instanceof HTMLButtonElement)) throw new Error("missing preset selector trigger")
    return element
}

const optionButton = (container: HTMLElement, label: string): HTMLElement => {
    const buttons = Array.from(container.querySelectorAll<HTMLElement>('[role="option"]'))
    const match = buttons.find(button => button.textContent === label)
    if (!match) throw new Error(`missing option '${label}'`)
    return match
}

const buttonByText = (container: HTMLElement, text: string): HTMLButtonElement => {
    const buttons = Array.from(container.querySelectorAll("button"))
    const match = buttons.find(button => button.textContent === text)
    if (!match) throw new Error(`missing button '${text}'`)
    return match
}

const rowText = (container: HTMLElement, actionId: string): string => {
    const row = container.querySelector(`[data-action-id="${actionId}"]`)
    if (!row) throw new Error(`missing row '${actionId}'`)
    return row.textContent ?? ""
}

const selectPreset = (container: HTMLElement, label: string): void => {
    click(trigger(container))
    click(optionButton(container, label))
}

let cleanup: (() => void) | null = null

afterEach(() => {
    cleanup?.()
    cleanup = null
    vi.unstubAllGlobals()
})

describe("KoKeybindingsPanel preset selector", () => {
    it("selects a preset, posts the apply route, refreshes the list and shows feedback", async () => {
        const { fetchMock, recorded } = createLiveFetch()
        vi.stubGlobal("fetch", fetchMock)
        const view = mount(createElement(KoKeybindingsPanel))
        cleanup = view.unmount

        await waitFor(() => !trigger(view.container).disabled)
        expect(rowText(view.container, "mapmode_realms.shortcut")).toContain("W")

        selectPreset(view.container, "CK3 style WASD")
        expect(trigger(view.container).textContent).toContain("CK3 style WASD")
        expect(buttonByText(view.container, "Apply preset").disabled).toBe(false)
        expect(recorded.some(request => request.method === "POST")).toBe(false)

        click(buttonByText(view.container, "Apply preset"))
        await waitFor(() => recorded.some(request => request.method === "POST"))
        await waitFor(() =>
            (view.container.querySelector(".ko-notice-ok")?.textContent ?? "").includes("Preset applied")
        )

        const post = recorded.find(request => request.method === "POST")
        expect(post?.url).toBe("/ck2options/presets/ck3-wasd/apply")
        expect(post?.headers["Content-Type"]).toBe("application/json")
        expect(post?.body).toBe("{}")
        expect(view.container.querySelector(".ko-notice-ok")?.textContent).toContain("Preset applied: CK3 style WASD.")
        expect(rowText(view.container, "mapmode_realms.shortcut")).toContain("E")
        expect(rowText(view.container, "engine.camera.up")).toContain("W")
        expect(view.container.textContent).toContain("No unsaved changes")
    })

    it("shows the apply error and keeps the previous bindings", async () => {
        const { fetchMock, recorded } = createLiveFetch({ applyStatus: 404, applyError: "unknown preset 'ck3-wasd'" })
        vi.stubGlobal("fetch", fetchMock)
        const view = mount(createElement(KoKeybindingsPanel))
        cleanup = view.unmount

        await waitFor(() => !trigger(view.container).disabled)
        selectPreset(view.container, "CK3 style WASD")
        click(buttonByText(view.container, "Apply preset"))
        await waitFor(() => recorded.some(request => request.method === "POST"))
        await waitFor(() => view.container.querySelector(".ko-notice-error") !== null)

        expect(view.container.querySelector(".ko-notice-error")?.textContent).toContain(
            "Preset failed: unknown preset 'ck3-wasd'"
        )
        expect(rowText(view.container, "mapmode_realms.shortcut")).toContain("W")
        expect(rowText(view.container, "mapmode_realms.shortcut")).not.toContain("E")
    })

    it("applies presets through the mock backend when the routes are unreachable", async () => {
        const fetchMock = vi.fn(async () => {
            throw new Error("offline")
        })
        vi.stubGlobal("fetch", fetchMock)
        const view = mount(createElement(KoKeybindingsPanel))
        cleanup = view.unmount

        await waitFor(() => view.container.querySelector(".ko-mock-pill") !== null)
        await waitFor(() => !trigger(view.container).disabled)
        expect(view.container.querySelector(".ko-mock-pill")?.textContent).toContain("Mock data")

        selectPreset(view.container, "CK3 style WASD")
        click(buttonByText(view.container, "Apply preset"))
        await waitFor(() => view.container.querySelector(".ko-notice-ok") !== null)

        expect(view.container.querySelector(".ko-notice-ok")?.textContent).toContain("Preset applied: CK3 style WASD.")
        expect(rowText(view.container, "mapmode_realms.shortcut")).toContain("Unbound")
        expect(rowText(view.container, "engine.camera.up")).toContain("W")
    })
})
