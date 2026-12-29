import "./crusaderui.css"
import cn from "classnames"
import type { ICrusaderComponent } from "./types"

export interface ICrusaderButton extends ICrusaderComponent {
    disabled?: boolean
    className?: string
    title?: string
    ariaLabel?: string
    size?: "large" | "small"
}

export const CrusaderButton = ({
    children,
    onRightClick,
    className,
    ariaLabel,
    disabled,
    size = "large",
    ...props
}: ICrusaderButton) => {
    return (
        <button
            type="button"
            className={cn("crusader-button", { "crusader-button-small": size === "small" }, className)}
            disabled={disabled}
            aria-label={ariaLabel}
            onContextMenu={onRightClick}
            {...props}
        >
            {children}
        </button>
    )
}
