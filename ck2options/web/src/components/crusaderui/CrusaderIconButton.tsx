import "./crusaderui.css"
import cn from "classnames"
import type { ICrusaderComponent } from "./types"

export interface ICrusaderIconButton extends ICrusaderComponent {
    disabled?: boolean
    title?: string
    ariaLabel?: string
}

export const CrusaderIconButton = ({
    children,
    onRightClick,
    className,
    ariaLabel,
    disabled,
    ...props
}: ICrusaderIconButton) => {
    return (
        <button
            type="button"
            className={cn("crusader-icon-button", className)}
            disabled={disabled}
            aria-label={ariaLabel}
            onContextMenu={onRightClick}
            {...props}
        >
            {children}
        </button>
    )
}
