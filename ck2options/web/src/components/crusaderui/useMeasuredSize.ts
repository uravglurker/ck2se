import { useLayoutEffect, useState } from "react"
import type { RefObject } from "react"

export interface ISize {
    width: number
    height: number
}

// Measures an element's border-box size in CSS px before paint and tracks
// resizes, falling back to fixed dimensions when layout reports 0 (jsdom,
// hidden elements). Used by per-instance procedural overlays (fray masks,
// slate frame cracks) whose SVG must match the live element 1:1.
export const useMeasuredSize = (
    ref: RefObject<HTMLElement | null>,
    enabled: boolean,
    fallbackWidth: number,
    fallbackHeight: number
): ISize | null => {
    const [size, setSize] = useState<ISize | null>(null)

    useLayoutEffect(() => {
        if (!enabled) return
        const element = ref.current
        if (!element) return
        const measure = () => {
            const width = element.offsetWidth || fallbackWidth
            const height = element.offsetHeight || fallbackHeight
            setSize(previous =>
                previous && previous.width === width && previous.height === height ? previous : { width, height }
            )
        }
        measure()
        if (typeof ResizeObserver === "undefined") return
        const observer = new ResizeObserver(measure)
        observer.observe(element)
        return () => observer.disconnect()
    }, [ref, enabled, fallbackWidth, fallbackHeight])

    return size
}
