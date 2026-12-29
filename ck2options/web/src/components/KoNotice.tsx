import type { IKoFeedback } from "../types/keybind"

export interface IKoNoticeProps {
    feedback: IKoFeedback
    onDismiss: () => void
}

export const KoNotice = ({ feedback, onDismiss }: IKoNoticeProps) => (
    <div className={`ko-notice ko-notice-${feedback.tone}`} role={feedback.tone === "error" ? "alert" : "status"}>
        <span className="ko-notice-text">{feedback.text}</span>
        <button type="button" className="ko-notice-dismiss" onClick={onDismiss} aria-label="Dismiss message">
            Dismiss
        </button>
    </div>
)
