import type { CSSProperties, MouseEvent, ReactNode } from "react"

export interface ICrusaderComponent {
    className?: string
    style?: CSSProperties
    onClick?: (e?: MouseEvent) => void
    onRightClick?: (e?: MouseEvent) => void
    children?: ReactNode
}
