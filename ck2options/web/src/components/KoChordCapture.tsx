import { useEffect, useRef, useState } from "react"
import { modifierStateFromEvent, resolveCaptureEvent } from "../lib/chord"
import type { IKoModifierState } from "../types/keybind"

export interface IKoChordCaptureProps {
    actionId: string
    actionLabel: string
    toggleChord: string
    failureMessage: string | null
    onCaptured: (chord: string) => void
    onCancel: () => void
    onFailure: (message: string | null) => void
}

const EMPTY_MODIFIERS: IKoModifierState = { ctrl: false, alt: false, shift: false, meta: false }

export const KoChordCapture = ({
    actionId,
    actionLabel,
    toggleChord,
    failureMessage,
    onCaptured,
    onCancel,
    onFailure,
}: IKoChordCaptureProps) => {
    const controlRef = useRef<HTMLButtonElement | null>(null)
    const [modifiers, setModifiers] = useState<IKoModifierState>(EMPTY_MODIFIERS)
    const callbacksRef = useRef({ onCaptured, onCancel, onFailure, toggleChord })

    useEffect(() => {
        callbacksRef.current = { onCaptured, onCancel, onFailure, toggleChord }
    })

    useEffect(() => {
        const control = controlRef.current
        if (control) control.focus({ preventScroll: true })

        const handleKeyDown = (event: KeyboardEvent): void => {
            event.preventDefault()
            event.stopPropagation()
            setModifiers(modifierStateFromEvent(event, "down"))
            if (event.repeat) return
            const callbacks = callbacksRef.current
            const outcome = resolveCaptureEvent(event, callbacks.toggleChord)
            if (outcome.kind === "modifier") {
                callbacks.onFailure(null)
            } else if (outcome.kind === "cancel") {
                callbacks.onCancel()
            } else if (outcome.kind === "error") {
                callbacks.onFailure(outcome.message)
            } else {
                callbacks.onCaptured(outcome.chord)
            }
        }

        const handleKeyUp = (event: KeyboardEvent): void => {
            event.preventDefault()
            event.stopPropagation()
            setModifiers(modifierStateFromEvent(event, "up"))
        }

        const handleWindowBlur = (): void => {
            setModifiers(EMPTY_MODIFIERS)
        }

        window.addEventListener("keydown", handleKeyDown, true)
        window.addEventListener("keyup", handleKeyUp, true)
        window.addEventListener("blur", handleWindowBlur)
        return () => {
            window.removeEventListener("keydown", handleKeyDown, true)
            window.removeEventListener("keyup", handleKeyUp, true)
            window.removeEventListener("blur", handleWindowBlur)
        }
    }, [])

    const active = modifiers.ctrl || modifiers.alt || modifiers.shift || modifiers.meta
    const hint = active ? "Press a key combination" : "Press keys..."
    const chipClass = (isActive: boolean): string => (isActive ? "ko-mod-chip ko-mod-active" : "ko-mod-chip")

    return (
        <div className="ko-capture-area">
            <button
                ref={controlRef}
                type="button"
                className="ko-capture-control"
                aria-label={`Capturing chord for ${actionLabel}`}
                data-capture-action={actionId}
                onClick={event => {
                    event.preventDefault()
                    controlRef.current?.focus({ preventScroll: true })
                }}
            >
                <span className="ko-capture-label">{hint}</span>
                <span className="ko-live-mods" aria-hidden="true">
                    <span className={chipClass(modifiers.ctrl)}>CTRL</span>
                    <span className={chipClass(modifiers.alt)}>ALT</span>
                    <span className={chipClass(modifiers.shift)}>SHIFT</span>
                    {modifiers.meta && <span className="ko-mod-chip ko-mod-meta">WIN</span>}
                </span>
            </button>
            <span className="ko-capture-hint">Escape cancels. Modifiers + key.</span>
            {failureMessage !== null && (
                <span className="ko-row-error" role="alert">
                    {failureMessage}
                </span>
            )}
        </div>
    )
}
