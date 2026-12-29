import "./crusaderui.css"
import cn from "classnames"
import type { ICrusaderComponent } from "./types"

export const CrusaderDivider = ({ onRightClick, className, ...props }: ICrusaderComponent) => {
    return (
        <div className={cn("crusader-divider", className)} onContextMenu={onRightClick} aria-hidden="true" {...props} />
    )
}
