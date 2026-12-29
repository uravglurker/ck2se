import type { IKoBridgeMessage, IKoCk2UiBridge } from "../types/keybind"
import { isRecord, readString } from "./guards"

declare global {
    interface Window {
        ck2ui?: IKoCk2UiBridge
    }
}

export const getBridge = (): IKoCk2UiBridge | null => {
    if (typeof window === "undefined") return null
    const bridge = window.ck2ui
    return typeof bridge === "object" && bridge !== null ? bridge : null
}

export const bridgeReady = (): boolean => {
    const bridge = getBridge()
    if (!bridge || typeof bridge.ready !== "function") return false
    try {
        bridge.ready()
        return true
    } catch {
        return false
    }
}

export const bridgeHide = (): boolean => {
    const bridge = getBridge()
    if (!bridge || typeof bridge.hide !== "function") return false
    try {
        bridge.hide()
        return true
    } catch {
        return false
    }
}

export const MENU_HIDE_MESSAGE_TYPE = "hide"

// CK2UI raises no C# event on hide; the mod clears MenuOpen only when it receives the hide message.
export const bridgeHideMenu = (): boolean => {
    const bridge = getBridge()
    if (!bridge || typeof bridge.hide !== "function") return false
    bridgeSend(MENU_HIDE_MESSAGE_TYPE, {})
    return bridgeHide()
}

export const bridgeSend = (type: string, data?: unknown): boolean => {
    const bridge = getBridge()
    if (!bridge || typeof bridge.send !== "function") return false
    try {
        bridge.send(type, data)
        return true
    } catch {
        return false
    }
}

export const bridgeOn = (event: string, handler: (payload: unknown) => void): (() => void) => {
    const bridge = getBridge()
    if (!bridge || typeof bridge.on !== "function") return () => undefined
    try {
        const result = bridge.on(event, handler)
        if (typeof result === "function") return result as () => void
        return () => {
            if (typeof bridge.off === "function") {
                try {
                    bridge.off(event, handler)
                } catch {
                    // The bridge is optional in browser previews.
                }
            }
        }
    } catch {
        return () => undefined
    }
}

export const bridgeOnMessage = (handler: (message: IKoBridgeMessage) => void): (() => void) =>
    bridgeOn("message", payload => {
        if (!isRecord(payload)) return
        const type = readString(payload.type)
        if (type === "") return
        handler({ type, data: payload.data })
    })

const RELOAD_MESSAGE_TYPES: ReadonlySet<string> = new Set([
    "bootstrap",
    "ready",
    "reload",
    "refresh",
    "keybind-bootstrap",
    "keybind-reload",
    "keybind-refresh",
])

export const isReloadMessageType = (type: string): boolean => {
    const normalized = type.toLowerCase()
    if (RELOAD_MESSAGE_TYPES.has(normalized)) return true
    return (
        normalized.includes("bootstrap") ||
        normalized.includes("reload") ||
        normalized.includes("refresh") ||
        normalized.endsWith("-ready")
    )
}

export const loadDevShim = async (): Promise<void> => {
    if (typeof window === "undefined" || typeof document === "undefined") return
    if (getBridge() !== null) return
    if (!window.location.pathname.startsWith("/ui/")) return
    await new Promise<void>(resolve => {
        const script = document.createElement("script")
        script.src = "/game/ui-dev-shim.js"
        script.async = false
        script.onload = () => resolve()
        script.onerror = () => resolve()
        document.head.appendChild(script)
    })
}
