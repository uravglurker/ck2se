import { afterEach, describe, expect, it } from "vitest"
import { bridgeHideMenu, MENU_HIDE_MESSAGE_TYPE } from "./bridge"
import type { IKoCk2UiBridge } from "../types/keybind"

describe("bridgeHideMenu", () => {
    const originalWindow = Object.getOwnPropertyDescriptor(globalThis, "window")

    const setBridge = (ck2ui: IKoCk2UiBridge | undefined): void => {
        Object.defineProperty(globalThis, "window", {
            value: ck2ui === undefined ? {} : { ck2ui },
            configurable: true,
        })
    }

    afterEach(() => {
        if (originalWindow === undefined) {
            Reflect.deleteProperty(globalThis, "window")
        } else {
            Object.defineProperty(globalThis, "window", originalWindow)
        }
    })

    it("sends the hide message before calling hide", () => {
        const calls: string[] = []
        setBridge({
            send: (type, data) => {
                calls.push(`send:${type}:${JSON.stringify(data)}`)
            },
            hide: () => {
                calls.push("hide")
            },
        })
        expect(bridgeHideMenu()).toBe(true)
        expect(MENU_HIDE_MESSAGE_TYPE).toBe("hide")
        expect(calls).toEqual(["send:hide:{}", "hide"])
    })

    it("hides even when the bridge has no send function", () => {
        let hidden = false
        setBridge({
            hide: () => {
                hidden = true
            },
        })
        expect(bridgeHideMenu()).toBe(true)
        expect(hidden).toBe(true)
    })

    it("still hides when send throws", () => {
        let hidden = false
        setBridge({
            send: () => {
                throw new Error("send failed")
            },
            hide: () => {
                hidden = true
            },
        })
        expect(bridgeHideMenu()).toBe(true)
        expect(hidden).toBe(true)
    })

    it("is a no-op in mock/dev mode where window.ck2ui is absent", () => {
        Object.defineProperty(globalThis, "window", { value: {}, configurable: true })
        expect(bridgeHideMenu()).toBe(false)
    })
})
