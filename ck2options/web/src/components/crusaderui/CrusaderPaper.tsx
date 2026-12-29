import "./crusaderui.css"
import cn from "classnames"
import { useMemo, useRef, useState } from "react"
import type { CSSProperties } from "react"
import { FRAY_FALLBACK_HEIGHT, FRAY_FALLBACK_WIDTH, frayMaskUrl } from "./frayMask"
import type { ICrusaderComponent } from "./types"
import { useMeasuredSize } from "./useMeasuredSize"

export interface ICrusaderPaper extends ICrusaderComponent {
    /** "normal" is the 3px stitched row border, "aged" the embossed groove, "none" leaves the edges bare. */
    lining?: "normal" | "aged" | "none"
    /** "medium" is the lit parchment sheet; "light" and "dark" are the flat row washes. */
    paper?: "light" | "medium" | "dark"
    patina?: boolean
    frayed?: boolean
    /** Seed for the procedural fray; omitted means a fresh random seed per paper. */
    seed?: number
}

const LINING_CLASS: Record<NonNullable<ICrusaderPaper["lining"]>, string> = {
    normal: "crusader-paper-lining-normal",
    aged: "crusader-paper-lining-aged",
    none: "",
}

const PAPER_CLASS: Record<NonNullable<ICrusaderPaper["paper"]>, string> = {
    light: "crusader-paper-light",
    medium: "",
    dark: "crusader-paper-dark",
}

export const CrusaderPaper = ({
    children,
    onRightClick,
    className,
    style,
    lining = "none",
    paper = "medium",
    patina = false,
    frayed = false,
    seed,
    ...props
}: ICrusaderPaper) => {
    const [randomSeed] = useState(() => Math.floor(Math.random() * 0x100000000))
    const rootRef = useRef<HTMLDivElement>(null)
    const size = useMeasuredSize(rootRef, frayed, FRAY_FALLBACK_WIDTH, FRAY_FALLBACK_HEIGHT)
    const resolvedSeed = seed ?? randomSeed
    const frayMask = useMemo(
        () => (frayed && size ? frayMaskUrl(resolvedSeed, size.width, size.height) : undefined),
        [frayed, resolvedSeed, size]
    )
    const paperStyle = frayMask ? ({ ...style, "--crusader-paper-fray": frayMask } as CSSProperties) : style
    return (
        <div
            ref={rootRef}
            className={cn(
                "crusader-paper",
                LINING_CLASS[lining],
                PAPER_CLASS[paper],
                { "crusader-paper-frayed": frayed },
                className
            )}
            style={paperStyle}
            onContextMenu={onRightClick}
            {...props}
        >
            <div className="crusader-paper-body" aria-hidden="true" />
            {patina && <span className="crusader-paper-patina" aria-hidden="true" />}
            {lining === "aged" && <span className="crusader-paper-line" aria-hidden="true" />}
            {children}
        </div>
    )
}
