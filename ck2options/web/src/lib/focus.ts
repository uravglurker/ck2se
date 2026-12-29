export interface IKoEditableCandidate {
    tagName: string
    isContentEditable?: boolean
    blur?: () => void
}

export const isEditableElement = (element: IKoEditableCandidate | null | undefined): boolean => {
    if (element === null || element === undefined) return false
    if (element.isContentEditable === true) return true
    const tag = element.tagName.toUpperCase()
    return tag === "INPUT" || tag === "TEXTAREA" || tag === "SELECT"
}

export const blurEditableFocus = (): boolean => {
    if (typeof document === "undefined") return false
    const active = document.activeElement as IKoEditableCandidate | null
    if (!isEditableElement(active)) return false
    if (typeof active?.blur === "function") active.blur()
    return true
}
