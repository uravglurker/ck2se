import "./crusaderui.css"
import cn from "classnames"
import { useMemo, useRef, useState } from "react"
import type { CSSProperties } from "react"
import { FRAME_FALLBACK_HEIGHT, FRAME_FALLBACK_WIDTH, frameCrackUrl } from "./frameCracks"
import type { ICrusaderComponent } from "./types"
import { useMeasuredSize } from "./useMeasuredSize"

export interface ICrusaderSlate extends ICrusaderComponent {
    background?: "smooth" | "brick"
    frame?: boolean
    patina?: boolean
    /** Seed for the procedural frame cracks; omitted means a fresh random seed per slate. */
    seed?: number
}

export const CrusaderSlate = ({
    children,
    onRightClick,
    className,
    style,
    background = "smooth",
    frame = false,
    patina = false,
    seed,
    ...props
}: ICrusaderSlate) => {
    const [randomSeed] = useState(() => Math.floor(Math.random() * 0x100000000))
    const rootRef = useRef<HTMLDivElement>(null)
    const size = useMeasuredSize(rootRef, frame, FRAME_FALLBACK_WIDTH, FRAME_FALLBACK_HEIGHT)
    const resolvedSeed = seed ?? randomSeed
    const crackOverlay = useMemo(
        () => (frame && size ? frameCrackUrl(resolvedSeed, size.width, size.height) : undefined),
        [frame, resolvedSeed, size]
    )
    const slateStyle = crackOverlay ? ({ ...style, "--crusader-slate-cracks": crackOverlay } as CSSProperties) : style
    return (
        <div
            ref={rootRef}
            className={cn(
                "crusader-slate",
                `crusader-slate-${background}`,
                { "crusader-slate-framed": frame },
                className
            )}
            style={slateStyle}
            onContextMenu={onRightClick}
            {...props}
        >
            {patina && <span className="crusader-slate-patina" aria-hidden="true" />}
            {children}
            {frame && <span className="crusader-slate-frame" aria-hidden="true" />}
        </div>
    )
}
