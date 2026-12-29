import { memo } from "react"
import { actionKindBadge, actionUsesEscape, conflictTitleText, summariseDeclarations } from "../lib/presentation"
import type { IKoAction, IKoConflictView } from "../types/keybind"
import { KoChordCapture } from "./KoChordCapture"
import { KoChordChips } from "./KoChordChips"
import { KoResetGlyph } from "./KoGlyphs"
import { CrusaderIconButton } from "./crusaderui/CrusaderIconButton"

export interface IKoActionRowProps {
    action: IKoAction
    label: string
    description: string
    effectiveChord: string
    isDirty: boolean
    isReset: boolean
    conflict: IKoConflictView | undefined
    isCapturing: boolean
    isBusy: boolean
    toggleChord: string
    captureFailure: string | null
    onArm: (actionId: string) => void
    onCapture: (actionId: string, chord: string) => void
    onCancelCapture: () => void
    onCaptureFailure: (actionId: string, message: string | null) => void
    onReset: (actionId: string) => void
}

const KoActionRowBase = ({
    action,
    label,
    description,
    effectiveChord,
    isDirty,
    isReset,
    conflict,
    isCapturing,
    isBusy,
    toggleChord,
    captureFailure,
    onArm,
    onCapture,
    onCancelCapture,
    onCaptureFailure,
    onReset,
}: IKoActionRowProps) => {
    const badge = actionKindBadge(action)
    const declarationSummary =
        action.divergent && action.declarations.length > 0 ? summariseDeclarations(action.declarations) : ""
    const escapeWarning =
        actionUsesEscape(action) && effectiveChord !== "ESCAPE" && (action.isOverride || isDirty)
            ? "Dialogs may no longer close with Escape."
            : ""
    const descriptionText = description !== "" ? description : action.id
    const rowClasses = [
        "ko-row",
        isCapturing ? "ko-row-capturing" : "",
        conflict ? "ko-row-conflict" : "",
        isDirty ? "ko-row-dirty" : "",
    ]
        .filter(part => part !== "")
        .join(" ")
    const canReset = action.isOverride || isDirty
    const resetTitle = action.isOverride
        ? `Reset to default (${action.defaultChord === "" ? "Unbound" : action.defaultChord})`
        : "Already at default"

    return (
        <div className={rowClasses} role="listitem" data-action-id={action.id}>
            <button
                type="button"
                className="ko-row-main"
                onClick={() => onArm(action.id)}
                disabled={isCapturing || isBusy}
                aria-label={`Capture chord for ${label}`}
            >
                <span className="ko-row-text">
                    <span className="ko-row-title">
                        <span className="ko-row-label">{label}</span>
                        {badge !== "" && <span className="ko-badge">{badge}</span>}
                        {isDirty && (
                            <span className="ko-badge ko-badge-dirty">{isReset ? "Reset staged" : "Modified"}</span>
                        )}
                    </span>
                    <span className="ko-row-description">{descriptionText}</span>
                    {declarationSummary !== "" && (
                        <span className="ko-row-declarations">Shipped keys: {declarationSummary}</span>
                    )}
                    {escapeWarning !== "" && <span className="ko-row-warning">{escapeWarning}</span>}
                </span>
            </button>
            <div className="ko-row-chord">
                {isCapturing ? (
                    <KoChordCapture
                        actionId={action.id}
                        actionLabel={label}
                        toggleChord={toggleChord}
                        failureMessage={captureFailure}
                        onCaptured={chord => onCapture(action.id, chord)}
                        onCancel={onCancelCapture}
                        onFailure={message => onCaptureFailure(action.id, message)}
                    />
                ) : (
                    <>
                        <KoChordChips
                            chord={effectiveChord}
                            tone={conflict ? "conflict" : isDirty ? "modified" : "default"}
                        />
                        {conflict && (
                            <span className="ko-conflict-badge" title={conflictTitleText(conflict.otherLabels)}>
                                ! {conflict.text}
                            </span>
                        )}
                    </>
                )}
            </div>
            <div className="ko-row-actions">
                <CrusaderIconButton
                    className="ko-row-reset"
                    onClick={() => onReset(action.id)}
                    disabled={isBusy || isCapturing || !canReset}
                    title={resetTitle}
                    ariaLabel={`Reset ${label} to default`}
                >
                    <KoResetGlyph />
                </CrusaderIconButton>
            </div>
        </div>
    )
}

export const KoActionRow = memo(KoActionRowBase)
