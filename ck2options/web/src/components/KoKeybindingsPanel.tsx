import { useMemo, useState } from "react"
import { useKeybindings } from "../hooks/useKeybindings"
import { bridgeHideMenu } from "../lib/bridge"
import { filterActions, groupActions, resolveActionDescription, resolveActionLabel } from "../lib/presentation"
import { effectiveChord, isDirtyEntry } from "../lib/staged"
import type { IKoAction } from "../types/keybind"
import { KoActionRow } from "./KoActionRow"
import { KoChordChips } from "./KoChordChips"
import { KoNotice } from "./KoNotice"
import { KoPresetSelector } from "./KoPresetSelector"
import { KoSearchField } from "./KoSearchField"
import { CrusaderButton } from "./crusaderui/CrusaderButton"
import { CrusaderDivider } from "./crusaderui/CrusaderDivider"
import { CrusaderList } from "./crusaderui/CrusaderList"
import { CrusaderPaper } from "./crusaderui/CrusaderPaper"
import { CrusaderSlate } from "./crusaderui/CrusaderSlate"

export const KoKeybindingsPanel = () => {
    const controller = useKeybindings()
    const [search, setSearch] = useState("")
    const [selectedPresetId, setSelectedPresetId] = useState("")
    const [hidden, setHidden] = useState(false)

    const {
        loading,
        loadError,
        mock,
        available,
        apiLastError,
        toggle,
        actions,
        presets,
        labels,
        staged,
        conflictViews,
        dirtyCount,
        feedback,
        busy,
        armedActionId,
        captureFailure,
    } = controller

    const filteredActions = useMemo(
        () => filterActions(actions, search, action => effectiveChord(action, staged), labels),
        [actions, search, staged, labels]
    )
    const groups = useMemo(() => groupActions(filteredActions, labels), [filteredActions, labels])

    const handleClose = (): void => {
        if (bridgeHideMenu()) return
        console.info("ck2ui bridge unavailable; hiding the preview panel locally.")
        setHidden(true)
    }

    const renderRow = (action: IKoAction) => {
        const entry = staged[action.id]
        const isDirty = isDirtyEntry(action, entry)
        const conflict = conflictViews.get(action.id)
        return (
            <KoActionRow
                key={action.id}
                action={action}
                label={resolveActionLabel(action, labels)}
                description={resolveActionDescription(action, labels)}
                effectiveChord={effectiveChord(action, staged)}
                isDirty={isDirty}
                isReset={entry?.reset ?? false}
                conflict={conflict}
                isCapturing={armedActionId === action.id}
                isBusy={busy}
                toggleChord={toggle}
                captureFailure={
                    captureFailure !== null && captureFailure.actionId === action.id ? captureFailure.message : null
                }
                onArm={controller.armCapture}
                onCapture={controller.completeCapture}
                onCancelCapture={controller.cancelCapture}
                onCaptureFailure={controller.reportCaptureFailure}
                onReset={controller.resetRow}
            />
        )
    }

    if (hidden) {
        return (
            <div className="ko-app ko-app-hidden">
                <CrusaderButton onClick={() => setHidden(false)}>Show keybindings menu</CrusaderButton>
            </div>
        )
    }

    const countLabel =
        filteredActions.length === actions.length
            ? `${actions.length} actions`
            : `${filteredActions.length} of ${actions.length} actions`
    const dirtyLabel =
        dirtyCount === 0 ? "No unsaved changes" : `${dirtyCount} unsaved ${dirtyCount === 1 ? "change" : "changes"}`

    return (
        <div className="ko-app">
            <CrusaderSlate frame patina className="ko-window">
                <CrusaderSlate background="brick" className="ko-band" />
                <CrusaderDivider className="ko-band-divider" />
                <CrusaderPaper
                    lining="aged"
                    patina
                    frayed
                    className="ko-sheet mx-[-3px] flex min-h-0 flex-1 flex-col px-[16px] pt-[10px] pb-[12px]"
                >
                    <header className="ko-ribbon">
                        <h1 className="ko-title">Keybindings</h1>
                        <p className="ko-subtitle">
                            {toggle !== "" ? (
                                <>
                                    <span className="ko-subtitle-label">Toggle menu</span>
                                    <KoChordChips chord={toggle} />
                                </>
                            ) : (
                                <span className="ko-subtitle-label">Options menu</span>
                            )}
                            {mock && (
                                <span
                                    className="ko-mock-pill"
                                    title="The /ck2options routes are unreachable; showing mock data."
                                >
                                    Mock data
                                </span>
                            )}
                        </p>
                    </header>
                    <div className="ko-toolbar">
                        <KoSearchField value={search} onChange={setSearch} />
                        <span className="ko-count">{countLabel}</span>
                    </div>
                    <div className="ko-controls">
                        <KoPresetSelector
                            presets={presets}
                            selectedId={selectedPresetId}
                            onSelect={setSelectedPresetId}
                            onApply={() => {
                                if (selectedPresetId !== "") void controller.applyPreset(selectedPresetId)
                            }}
                            disabled={busy || loading || !available}
                        />
                        <span className="ko-controls-gap" aria-hidden="true" />
                        <CrusaderButton
                            size="small"
                            onClick={() => {
                                void controller.resetAll()
                            }}
                            disabled={busy || loading || !available || actions.length === 0}
                            title="Clear every override and restore all defaults"
                        >
                            Reset all
                        </CrusaderButton>
                        <CrusaderButton
                            size="small"
                            onClick={handleClose}
                            ariaLabel="Close keybindings menu"
                            title="Close (hide)"
                        >
                            Close
                        </CrusaderButton>
                    </div>
                    {!available && !loading && (
                        <div className="ko-notice ko-notice-error" role="alert">
                            <span className="ko-notice-text">
                                Keybind engine unavailable
                                {apiLastError !== null && apiLastError !== "" ? `: ${apiLastError}` : "."}
                            </span>
                        </div>
                    )}
                    {loadError !== null && (
                        <div className="ko-notice ko-notice-error" role="alert">
                            <span className="ko-notice-text">{loadError}</span>
                        </div>
                    )}
                    {feedback !== null && <KoNotice feedback={feedback} onDismiss={controller.dismissFeedback} />}
                    <main className="ko-list" role="list">
                        {loading ? (
                            <p className="ko-empty">Loading keybindings...</p>
                        ) : groups.length === 0 ? (
                            <p className="ko-empty">
                                {actions.length === 0 ? "No actions available." : `No actions match "${search}".`}
                            </p>
                        ) : (
                            groups.map(group => (
                                <section key={group.group} className="ko-group">
                                    <h2 className="ko-group-heading">
                                        <span>{group.heading}</span>
                                        <span className="ko-group-count">{group.actions.length}</span>
                                    </h2>
                                    <CrusaderList lining="none" className="ko-group-rows">
                                        {group.actions.map(renderRow)}
                                    </CrusaderList>
                                </section>
                            ))
                        )}
                    </main>
                </CrusaderPaper>
                <footer className="ko-footer">
                    <span className="ko-dirty-summary">{dirtyLabel}</span>
                    <div className="ko-footer-actions">
                        <CrusaderButton size="small" onClick={controller.discard} disabled={dirtyCount === 0 || busy}>
                            Cancel
                        </CrusaderButton>
                        <CrusaderButton
                            size="small"
                            onClick={() => {
                                void controller.save()
                            }}
                            disabled={dirtyCount === 0 || busy}
                        >
                            {busy ? "Working..." : "Save"}
                        </CrusaderButton>
                    </div>
                </footer>
            </CrusaderSlate>
        </div>
    )
}
