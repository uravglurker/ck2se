export const isRecord = (value: unknown): value is Record<string, unknown> =>
    typeof value === "object" && value !== null && !Array.isArray(value)

export const readString = (value: unknown, fallback = ""): string => (typeof value === "string" ? value : fallback)

export const readBoolean = (value: unknown, fallback = false): boolean =>
    typeof value === "boolean" ? value : fallback

export const readNumber = (value: unknown, fallback = 0): number =>
    typeof value === "number" && Number.isFinite(value) ? value : fallback

export const readStringArray = (value: unknown): string[] =>
    Array.isArray(value) ? value.filter((item): item is string => typeof item === "string") : []

export const readStringRecord = (value: unknown): Record<string, string> => {
    const result: Record<string, string> = {}
    if (!isRecord(value)) return result
    for (const [key, item] of Object.entries(value)) {
        if (typeof item === "string") {
            result[key] = item
        }
    }
    return result
}
