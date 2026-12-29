import "./crusaderui.css"
import cn from "classnames"
import type { ComponentPropsWithoutRef, CSSProperties, ReactNode } from "react"
import type { ICrusaderComponent } from "./types"

export interface ICrusaderInput extends Omit<
    ComponentPropsWithoutRef<"input">,
    "children" | "className" | "style" | "onClick" | "onContextMenu"
> {
    className?: string
    style?: CSSProperties
    onClick?: ICrusaderComponent["onClick"]
    onRightClick?: ICrusaderComponent["onRightClick"]
    /** Trailing action rendered inside the field (e.g. a 24px icon button). */
    children?: ReactNode
}

export const CrusaderInput = ({ children, onRightClick, className, style, onClick, ...props }: ICrusaderInput) => {
    return (
        <div className={cn("crusader-input", className)} style={style} onClick={onClick} onContextMenu={onRightClick}>
            <input className="crusader-input-field" {...props} />
            {children ? <span className="crusader-input-action">{children}</span> : null}
        </div>
    )
}
