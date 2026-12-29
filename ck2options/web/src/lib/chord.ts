import type {
    IKoCaptureOutcome,
    IKoChordInput,
    IKoChordParts,
    IKoChordValidation,
    IKoKeyEventLike,
    IKoModifierState,
} from "../types/keybind"

export const MAX_CHORD_BYTES = 48

const NAMED_CODE_KEYS: Readonly<Record<string, string>> = {
    Escape: "ESCAPE",
    Enter: "ENTER",
    NumpadEnter: "KP_ENTER",
    Space: "SPACE",
    Tab: "TAB",
    Backspace: "BACKSPACE",
    Delete: "DEL",
    Insert: "INSERT",
    Home: "HOME",
    End: "END",
    PageUp: "PAGE_UP",
    PageDown: "PAGE_DOWN",
    ArrowLeft: "LEFT",
    ArrowRight: "RIGHT",
    ArrowUp: "UP",
    ArrowDown: "DOWN",
    Minus: "MINUS",
    Equal: "EQUALS",
    BracketLeft: "LEFT_BRACKET",
    BracketRight: "RIGHT_BRACKET",
    Backslash: "BACKSLASH",
    Semicolon: "SEMICOLON",
    Quote: "APOSTROPHE",
    Backquote: "GRAVE",
    Comma: "COMMA",
    Period: "PERIOD",
    Slash: "SLASH",
}

const PUNCTUATION_LABELS: Readonly<Record<string, string>> = {
    MINUS: "-",
    EQUALS: "=",
    LEFT_BRACKET: "[",
    RIGHT_BRACKET: "]",
    BACKSLASH: "\\",
    SEMICOLON: ";",
    APOSTROPHE: "'",
    GRAVE: "`",
    COMMA: ",",
    PERIOD: ".",
    SLASH: "/",
}

const MODIFIER_ORDER = ["CTRL", "ALT", "SHIFT"]
const LETTER_KEYS = "ABCDEFGHIJKLMNOPQRSTUVWXYZ".split("")
const DIGIT_KEYS = "0123456789".split("")
const FUNCTION_KEYS = Array.from({ length: 12 }, (_item, index) => `F${index + 1}`)
const NAMED_KEY_NAMES = [
    "ESCAPE",
    "ENTER",
    "SPACE",
    "TAB",
    "BACKSPACE",
    "DEL",
    "INSERT",
    "HOME",
    "END",
    "PAGE_UP",
    "PAGE_DOWN",
    "LEFT",
    "RIGHT",
    "UP",
    "DOWN",
    "KP_ENTER",
    "MINUS",
    "EQUALS",
    "LEFT_BRACKET",
    "RIGHT_BRACKET",
    "BACKSLASH",
    "SEMICOLON",
    "APOSTROPHE",
    "GRAVE",
    "COMMA",
    "PERIOD",
    "SLASH",
]

export const CHORD_KEY_NAMES: ReadonlySet<string> = new Set([
    ...LETTER_KEYS,
    ...DIGIT_KEYS,
    ...FUNCTION_KEYS,
    ...NAMED_KEY_NAMES,
])

const MODIFIER_CODES: ReadonlySet<string> = new Set([
    "ControlLeft",
    "ControlRight",
    "ShiftLeft",
    "ShiftRight",
    "AltLeft",
    "AltRight",
    "MetaLeft",
    "MetaRight",
    "OSLeft",
    "OSRight",
])

export const canonicalKeyFromCode = (code: string): string | null => {
    if (code.startsWith("Key") && code.length === 4) {
        const letter = code.slice(3)
        if (letter >= "A" && letter <= "Z") return letter
    }
    if (code.startsWith("Digit") && code.length === 6) {
        const digit = code.slice(5)
        if (digit >= "0" && digit <= "9") return digit
    }
    if (/^F([1-9]|1[0-2])$/.test(code)) return code
    const named = NAMED_CODE_KEYS[code]
    return named ?? null
}

export const buildChord = (input: IKoChordInput): string => {
    const parts: string[] = []
    if (input.ctrl) parts.push("CTRL")
    if (input.alt) parts.push("ALT")
    if (input.shift) parts.push("SHIFT")
    parts.push(input.key)
    return parts.join("+")
}

export const splitChordTokens = (chord: string): string[] => {
    if (chord === "") return []
    return chord.split("+")
}

export const splitChord = (chord: string): IKoChordParts => {
    const tokens = splitChordTokens(chord)
    if (tokens.length === 0) return { modifiers: [], key: "" }
    return { modifiers: tokens.slice(0, -1), key: tokens[tokens.length - 1] }
}

export const formatKeyCapLabel = (token: string): string => {
    const punctuation = PUNCTUATION_LABELS[token]
    if (punctuation !== undefined) return punctuation
    return token.replace(/_/g, " ")
}

export const formatCodeName = (code: string, fallbackKey: string): string => {
    const source = code !== "" ? code : fallbackKey
    const spaced = source
        .replace(/([a-z0-9])([A-Z])/g, "$1_$2")
        .replace(/[^A-Za-z0-9]+/g, "_")
        .replace(/^_+|_+$/g, "")
        .toUpperCase()
    return spaced !== "" ? spaced : "UNKNOWN"
}

export const byteLength = (value: string): number => new TextEncoder().encode(value).length

export const validateChord = (input: string, toggleChord?: string): IKoChordValidation => {
    if (byteLength(input) > MAX_CHORD_BYTES) {
        return { ok: false, error: "invalid chord: too long (max 48 bytes)" }
    }
    if (input === "") {
        return { ok: true, chord: "" }
    }
    const tokens = input.split("+")
    const keyToken = tokens[tokens.length - 1]
    if (keyToken === "") {
        return { ok: false, error: "invalid chord: a key is required after the modifiers" }
    }
    const seen = new Set<string>()
    let lastPosition = -1
    for (let index = 0; index < tokens.length - 1; index += 1) {
        const token = tokens[index]
        if (token === "") {
            return { ok: false, error: "invalid chord: a key is required after the modifiers" }
        }
        if (!MODIFIER_ORDER.includes(token)) {
            return { ok: false, error: `invalid chord: unknown modifier '${token}'` }
        }
        if (seen.has(token)) {
            return { ok: false, error: `invalid chord: modifier '${token}' repeated` }
        }
        const position = MODIFIER_ORDER.indexOf(token)
        if (position < lastPosition) {
            return { ok: false, error: "invalid chord: expected order CTRL+ALT+SHIFT+KEY" }
        }
        seen.add(token)
        lastPosition = position
    }
    if (MODIFIER_ORDER.includes(keyToken)) {
        if (seen.has(keyToken)) {
            return { ok: false, error: `invalid chord: modifier '${keyToken}' repeated` }
        }
        return { ok: false, error: "invalid chord: a key is required after the modifiers" }
    }
    if (!CHORD_KEY_NAMES.has(keyToken)) {
        if (/^[a-z]$/.test(keyToken)) {
            return {
                ok: false,
                error: `invalid chord: unknown key '${keyToken}' (key names are uppercase; SHIFT+${keyToken.toUpperCase()} is a chord)`,
            }
        }
        return { ok: false, error: `invalid chord: unknown key '${keyToken}'` }
    }
    const toggle = toggleChord !== undefined ? toggleChord.trim() : ""
    if (toggle !== "" && input === toggle) {
        return { ok: false, error: `reserved: '${toggle}' is the menu toggle` }
    }
    return { ok: true, chord: input }
}

const resolveModifierFlag = (phase: "down" | "up", isModifierCode: boolean, eventFlag: boolean): boolean => {
    if (isModifierCode) return phase === "down"
    return eventFlag
}

export const modifierStateFromEvent = (event: IKoKeyEventLike, phase: "down" | "up"): IKoModifierState => ({
    ctrl: resolveModifierFlag(phase, event.code === "ControlLeft" || event.code === "ControlRight", event.ctrlKey),
    alt: resolveModifierFlag(phase, event.code === "AltLeft" || event.code === "AltRight", event.altKey),
    shift: resolveModifierFlag(phase, event.code === "ShiftLeft" || event.code === "ShiftRight", event.shiftKey),
    meta: resolveModifierFlag(
        phase,
        event.code === "MetaLeft" || event.code === "MetaRight" || event.code === "OSLeft" || event.code === "OSRight",
        event.metaKey
    ),
})

export const resolveCaptureEvent = (event: IKoKeyEventLike, toggleChord: string): IKoCaptureOutcome => {
    if (event.key === "Escape" || event.code === "Escape") {
        return { kind: "cancel" }
    }
    if (MODIFIER_CODES.has(event.code)) {
        return { kind: "modifier" }
    }
    if (event.metaKey) {
        return { kind: "error", message: "invalid chord: the Windows key cannot be used" }
    }
    const key = canonicalKeyFromCode(event.code)
    if (key === null) {
        const name = formatCodeName(event.code, event.key)
        return { kind: "error", message: `invalid chord: key '${name}' is not supported in a chord` }
    }
    const chord = buildChord({ ctrl: event.ctrlKey, alt: event.altKey, shift: event.shiftKey, key })
    const toggle = toggleChord.trim()
    if (toggle !== "" && chord === toggle) {
        return { kind: "error", message: `reserved: '${toggle}' is the menu toggle` }
    }
    return { kind: "chord", chord }
}
