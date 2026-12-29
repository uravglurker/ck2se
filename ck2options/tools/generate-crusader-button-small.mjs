#!/usr/bin/env node
// Generates web/src/components/crusaderui/svg/crusader-button-small.svg.
// The CK2 standard button sprite (gfx/interface/standard_button_164.dds,
// 164x30): a blue plaque with tighter curved ends, silver edge, dark groove
// and an indigo field carrying a repeating 19px damask wallpaper motif.
// Everything is procedural: per-row stepped silhouette/field paths, measured
// per-row bevel band spans with specular highlight chunks, hard-banded row
// gradients, a measured 19x16 motif table and grain noise.
// The SVG is a horizontal 3-slice (25px caps + 114px middle = 6 motif
// periods) so border-image-repeat: repeat preserves the pattern phase at any
// width.
// Usage: node tools/generate-crusader-button-small.mjs

import { mkdirSync, writeFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const HERE = dirname(fileURLToPath(import.meta.url))
const OUT = join(HERE, "..", "web", "src", "components", "crusaderui", "svg", "crusader-button-small.svg")

const W = 164
const H = 30
const CX = 82
// 3-slice caps: 25px; middle = 164 - 50 = 114 = 6 * 19 (wallpaper period).
const CAP = 25

const f2 = v => {
    const s = v.toFixed(2)
    return s.includes(".") ? s.replace(/0+$/, "").replace(/\.$/, "") : s
}

// Measured from the sprite (gfx/interface/standard_button_164.dds), left
// half in SVG pixel coordinates. The cap bevel is *stepped* pixel art, not a
// smooth arc: the bright bevel is broken up by dark teeth/notches on the
// diagonal. S_ROWS is the outer silhouette (alpha 50% crossing per row); the
// band spans are explicit per-row [y, xStart, xEnd) pixel runs (xEnd = CX
// runs across the center and mirrors to the other side). The field boundary
// F_ROWS is the indigo field edge per row.
const S_ROWS = [
    [1, 12.24], [2, 10.65], [3, 9.63], [4, 8.79], [5, 7.75], [6, 6.64], [7, 6.04],
    [8, 5.41], [9, 4.3], [10, 3.35], [11, 2.72], [12, 2.34], [13, 2.17],
    [14, 2.17], [15, 2.34], [16, 2.72], [17, 3.35], [18, 4.3], [19, 5.41],
    [20, 6.07], [21, 6.79], [22, 8.02], [23, 8.98], [24, 9.86], [25, 10.99],
    [26, 12.71],
]
const F_ROWS = [
    [5, 15], [6, 13], [7, 12], [8, 11], [9, 11], [10, 10], [11, 8], [12, 7],
    [13, 7], [14, 7], [15, 7], [16, 9], [17, 10], [18, 11], [19, 12], [20, 12],
    [21, 13], [22, 16],
]
// Per-row left-half spans [y, x0, x1) for the bevel bands. Claimed in paint
// order over the black silhouette: bright, mid, groove.
const BRIGHT = [
    [2, 12, CX], [3, 11, 18], [4, 10, 13], [5, 10, 12], [6, 9, 11], [7, 7, 11],
    [8, 7, 10], [9, 6, 9], [10, 5, 8], [11, 4, 6], [12, 3, 5], [13, 3, 5],
    [14, 3, 4], [17, 7, 9], [18, 7, 9], [19, 7, 10], [20, 7, 10], [21, 9, 10],
    [22, 10, 12], [23, 10, 14], [24, 12, CX],
]
const MIDSPAN = [
    [3, 18, CX], [4, 13, 14], [5, 9, 10], [6, 7, 9], [6, 11, 13], [8, 10, 11],
    [9, 5, 6], [9, 10, 11], [10, 4, 5], [10, 8, 10], [11, 3, 4], [11, 6, 7],
    [12, 5, 6], [14, 4, 5], [15, 3, 6], [16, 4, 7], [17, 5, 7], [18, 6, 7],
    [19, 10, 11], [20, 10, 11], [21, 10, 12], [22, 9, 10], [22, 12, 13],
    [23, 14, 15], [24, 11, 12], [25, 13, CX],
]
const GROOVE = [
    [4, 14, CX], [5, 12, 15], [7, 11, 12], [9, 9, 10], [11, 7, 8], [12, 6, 7],
    [13, 5, 7], [14, 5, 7], [15, 6, 7], [16, 7, 9], [17, 4, 5], [17, 9, 10],
    [18, 5, 6], [18, 9, 11], [19, 6, 7], [19, 11, 12], [20, 11, 12],
    [21, 8, 9], [21, 12, 13], [22, 13, 16], [23, 15, CX], [25, 12, 13],
]
// Specular chunks on the cap bevel (pixels measured at luminance >= 105):
// these are the bright spikes between the dark grooves.
const HILITE = [
    [3, 11, 16], [4, 10, 13], [7, 7, 9], [8, 7, 8], [9, 7, 8], [10, 5, 6],
    [11, 4, 6], [12, 4, 5], [19, 7, 8], [20, 7, 8],
]
const TOP_Y = 1.29
const BOT_Y = 26.71
const FIELD_TOP_Y = 5
const FIELD_BOT_Y = 23

const linearPath = (pts, closed) => {
    const d = pts.map(([x, y], i) => `${i === 0 ? "M" : "L"} ${f2(x)} ${f2(y)}`).join(" ")
    return `${d}${closed ? " Z" : ""}`
}
// Closed stepped loop from a per-row left boundary table (rows top to
// bottom): flat top edge, stepped right side down, flat bottom, stepped left
// side back up. Mirrors around CX.
const rowLoop = (rows, topY, botY) => {
    const n = rows.length
    const pts = [[rows[0][1], topY], [W - rows[0][1], topY]]
    for (let i = 0; i < n; i += 1) {
        const y0 = i === 0 ? topY : rows[i][0]
        const y1 = i === n - 1 ? botY : rows[i][0] + 1
        const xr = W - rows[i][1]
        pts.push([xr, y0], [xr, y1])
        if (i < n - 1) pts.push([W - rows[i + 1][1], y1])
    }
    pts.push([rows[n - 1][1], botY])
    for (let i = n - 1; i >= 0; i -= 1) {
        const y0 = i === n - 1 ? botY : rows[i][0] + 1
        const y1 = i === 0 ? topY : rows[i][0]
        pts.push([rows[i][1], y0], [rows[i][1], y1])
        if (i > 0) pts.push([rows[i - 1][1], y1])
    }
    return pts
}
// Horizontal pixel-run band path (left half + mirrored right half). Runs
// with the same span on consecutive rows merge into one rect; shape-rendering
// crispEdges keeps the teeth square.
const bandRects = spans => {
    const runs = []
    for (const [y, x0, x1] of spans) {
        if (x1 >= CX) runs.push([y, x0, W - x0])
        else runs.push([y, x0, x1], [y, W - x1, W - x0])
    }
    runs.sort((a, b) => a[1] - b[1] || a[2] - b[2] || a[0] - b[0])
    const rects = []
    for (const [y, x0, x1] of runs) {
        const prev = rects.find(r => r[1] === x0 && r[2] === x1 && r[3] + r[4] === y)
        if (prev) prev[4] += 1
        else rects.push([y, x0, x1, y, 1])
    }
    return rects
        .map(([y, x0, x1, , h]) => `M ${x0} ${y} H ${x1} V ${y + h} H ${x0} Z`)
        .join(" ")
}

const S_PATH = linearPath(rowLoop(S_ROWS, TOP_Y, BOT_Y), true)
const F_PATH = linearPath(rowLoop(F_ROWS, FIELD_TOP_Y, FIELD_BOT_Y), true)
const BRIGHT_PATH = bandRects(BRIGHT)
const MID_PATH = bandRects(MIDSPAN)
const GROOVE_PATH = bandRects(GROOVE)
const HILITE_PATH = bandRects(HILITE)
const RING_PATH = `${S_PATH} ${F_PATH}`

// Bevel band colours measured from the sprite (mean RGB of each band).
const EDGE = "#020203"
const BEVEL = "rgb(103,104,111)"
const HILITE_COLOR = "rgb(128,130,137)"
const MID = "rgb(53,53,59)"

// Field row medians (rows 5..22) from the sprite; the hard-banded vertical
// gradient keeps every 1px row crisp.
const FIELD_ROWS = [
    [5, "#242434"], [6, "#52516d"], [7, "#575674"], [8, "#555472"],
    [9, "#4c4c6a"], [10, "#4e4d6b"], [11, "#504f6d"], [12, "#4a4a68"],
    [13, "#444260"], [14, "#444361"], [15, "#444260"], [16, "#3a3957"],
    [17, "#323250"], [18, "#363654"], [19, "#353452"], [20, "#32304e"],
    [21, "#282743"], [22, "#111121"],
]
const FIELD_TOP = 5.0
const FIELD_BOT = 23.0
const fieldStops = FIELD_ROWS.map(([y, c], i) => {
    const o0 = ((y - FIELD_TOP) / (FIELD_BOT - FIELD_TOP)) * 100
    const o1 = ((y + (i === FIELD_ROWS.length - 1 ? 1 : 0.999) - FIELD_TOP) / (FIELD_BOT - FIELD_TOP)) * 100
    return `<stop offset="${f2(o0)}%" stop-color="${c}"/><stop offset="${f2(o1)}%" stop-color="${c}"/>`
}).join("")

// Measured wallpaper motif: folded 19-period residual (grayscale offset from
// the row base), rows 6..21 of the field.
const PATTERN = [
    [-12, -1, 6, 6, 6, 7, 6, 6, 6, -7, -13, -12, -4, 8, 9, 6, 1, -9, -9],
    [2, 6, 6, -4, -12, -14, -10, 2, 6, 5, -2, -1, 3, 5, 5, 5, 5, 0, -7],
    [7, 6, -6, -11, -11, -11, -11, -10, 1, 5, 6, 7, 7, 4, -7, 0, 6, 8, 8],
    [9, -5, -7, -7, -2, 2, -5, -6, -8, 2, 7, 8, 8, -4, -9, -10, 6, 10, 10],
    [6, -4, -10, -5, 3, 5, 2, -9, -8, 2, 7, 7, 6, 0, -12, -11, 5, 9, 8],
    [0, 0, -1, 0, -1, 0, 1, 0, -1, 1, 1, 0, -1, 0, 0, -2, 0, 2, 2],
    [-2, 3, 5, 5, -2, -2, 2, 4, 5, 1, -8, -13, -2, 5, 5, 5, 5, -7, -10],
    [1, 2, 7, 7, -9, -14, 1, 6, 7, -6, -2, -8, -3, 7, 8, 7, 5, -7, -8],
    [-2, 4, 5, 4, -1, -1, 2, 4, 5, 2, -10, -14, 0, 5, 5, 5, 5, -7, -10],
    [1, 1, -2, 0, 1, 1, 0, -1, 0, 0, -1, 0, 1, 0, -2, -2, 0, 1, 2],
    [8, -5, -11, -6, 6, 7, 1, -11, -9, 1, 6, 7, 7, 0, -13, -13, 6, 9, 9],
    [11, -3, -7, -8, -1, 1, -7, -7, -9, 2, 8, 8, 8, -4, -9, -11, 8, 10, 10],
    [8, 7, -6, -11, -11, -10, -11, -10, 0, 5, 6, 6, 5, 4, -6, 1, 7, 8, 7],
    [3, 6, 6, -2, -12, -14, -8, 3, 5, 6, -3, -3, 2, 6, 7, 6, 5, -3, -10],
    [-12, -3, 7, 8, 7, 6, 8, 8, 4, -7, -11, -11, -7, 7, 8, 6, 0, -10, -8],
    [0, -5, -5, 0, 4, 5, 3, -3, -6, -2, 2, 2, -3, -1, 8, 2, -6, 1, 3],
]
// Row base luminance of the folded tile (for converting residual to overlay alpha).
const ROW_LUM = [87.2, 93.2, 91.0, 86.0, 84.1, 87.3, 79.8, 73.5, 73.8, 74.9, 65.5, 60.7, 60.6, 59.6, 56.4, 47.6]

const patternMarkup = () => {
    const rects = []
    for (let y = 0; y < PATTERN.length; y += 1) {
        let x = 0
        while (x < 19) {
            const v = PATTERN[y][x]
            if (v === 0) {
                x += 1
                continue
            }
            const dark = v < 0
            const alpha = Math.min(0.5, dark ? -v / ROW_LUM[y] : v / (255 - ROW_LUM[y]))
            const fill = dark ? "#000" : "#fff"
            // merge horizontal runs with the same rounded opacity
            let end = x + 1
            while (end < 19) {
                const w = PATTERN[y][end]
                if (w === 0 || w < 0 !== dark) break
                const a = Math.min(0.5, dark ? -w / ROW_LUM[y] : w / (255 - ROW_LUM[y]))
                if (Math.abs(a - alpha) > 0.004) break
                end += 1
            }
            rects.push(
                `<rect x="${x}" y="${y}" width="${end - x}" height="1" fill="${fill}" fill-opacity="${f2(alpha)}"/>`
            )
            x = end
        }
    }
    return `<pattern id="wall" x="16" y="6" width="19" height="16" patternUnits="userSpaceOnUse">${rects.join("")}</pattern>`
}

// Horizontal lighting of the field (center glow, darker ends), measured as
// luminance delta vs the mean row; expressed as two overlay gradients.
const GLOW = [
    [6, -21], [10, -16], [14, -8], [18, -8], [22, -6], [26, -3], [30, 0], [34, 0],
    [38, 0], [42, 0], [46, 1], [50, 2], [54, 2], [58, 2], [62, 3], [66, 5],
    [70, 6], [74, 5], [78, 4], [82, 5], [86, 5], [90, 5], [94, 4], [98, 2],
    [102, 2], [106, 3], [110, 2], [114, 0], [118, -2], [122, -3], [126, -4],
    [130, -6], [134, -8], [138, -9], [142, -8], [146, -7], [150, -10], [154, -16], [158, -21],
]
const glowGrad = (id, kind) => {
    // The row medians already sit at the x=24..140 average glow, so the
    // overlay is centered over that span. The overlay colours keep the
    // field's indigo hue so the modulation stays near-additive per channel.
    const center = 0.72
    const stops = GLOW.map(([x, d0]) => {
        const d = d0 - center
        const alpha = kind === "dark"
            ? (d < 0 ? Math.min(0.5, -d / 56) : 0)
            : (d > 0 ? Math.min(0.5, d / 100) : 0)
        const color = kind === "dark" ? "#1a1935" : "#b6b5d1"
        return `<stop offset="${f2((x / W) * 100)}%" stop-color="${color}" stop-opacity="${f2(alpha)}"/>`
    }).join("")
    return `<linearGradient id="${id}" x1="0" y1="0" x2="${W}" y2="0" gradientUnits="userSpaceOnUse">${stops}</linearGradient>`
}

// The bottom rail profile is vertically flipped versus the top (edge, bright,
// mid, groove going up), so the straight bottom span is repainted with its
// own hard-banded profile over the bands.
const bottomStops = [
    [23, "#030305"], [24, "rgb(113,114,122)"], [25, "rgb(61,61,67)"],
]
const bottomGradStops = bottomStops
    .map(([, c], i) => {
        const o0 = (i / bottomStops.length) * 100
        const o1 = ((i + 0.999) / bottomStops.length) * 100
        return `<stop offset="${f2(o0)}%" stop-color="${c}"/><stop offset="${f2(o1)}%" stop-color="${c}"/>`
    })
    .join("")

// The groove is lit dimly near the end caps (about rgb(38,38,44)) while the
// straight rails drop to near black.
const grooveGrad = () => {
    const spec = [
        [0, "rgb(28,28,34)"], [8, "rgb(28,28,34)"], [20, "rgb(5,5,6)"],
        [144, "rgb(5,5,6)"], [156, "rgb(28,28,34)"], [164, "rgb(28,28,34)"],
    ]
    const stops = spec.map(([x, c]) => `<stop offset="${f2((x / W) * 100)}%" stop-color="${c}"/>`).join("")
    return `<linearGradient id="gGroove" x1="0" y1="0" x2="${W}" y2="0" gradientUnits="userSpaceOnUse">${stops}</linearGradient>`
}

const makeSvg = () => `<svg xmlns="http://www.w3.org/2000/svg" width="${W}" height="${H}" viewBox="0 0 ${W} ${H}">
<defs>
<path id="s" d="${S_PATH}"/>
<path id="f" d="${F_PATH}"/>
<clipPath id="cs"><use href="#s"/></clipPath>
<clipPath id="cf"><use href="#f"/></clipPath>
<clipPath id="cring"><path d="${RING_PATH}" clip-rule="evenodd"/></clipPath>
<clipPath id="cfieldRows"><rect x="0" y="6" width="${W}" height="16"/></clipPath>
<linearGradient id="gField" x1="0" y1="${FIELD_TOP}" x2="0" y2="${FIELD_BOT}" gradientUnits="userSpaceOnUse">${fieldStops}</linearGradient>
<linearGradient id="gBottom" x1="0" y1="23" x2="0" y2="26" gradientUnits="userSpaceOnUse">${bottomGradStops}</linearGradient>
<clipPath id="cBottom"><rect x="14" y="23" width="136" height="3"/></clipPath>
${glowGrad("gGlowDark", "dark")}
${glowGrad("gGlowLight", "light")}
${grooveGrad()}
<filter id="shadow" x="-10%" y="-40%" width="120%" height="180%">
  <feGaussianBlur stdDeviation="0.85"/>
</filter>
<filter id="grain" x="0" y="0" width="${W}" height="${H}" filterUnits="userSpaceOnUse">
  <feTurbulence type="fractalNoise" baseFrequency="0.55 0.8" numOctaves="1" seed="19" stitchTiles="stitch" result="t"/>
  <feColorMatrix in="t" type="matrix" values="0 0 0 0 0  0 0 0 0 0  0 0 0 0 0  1.4 0 0 0 -0.9"/>
</filter>
${patternMarkup()}
</defs>
<use href="#s" fill="#000" opacity="0.42" filter="url(#shadow)"/>
<use href="#s" fill="${EDGE}"/>
<path d="${BRIGHT_PATH}" fill="${BEVEL}" shape-rendering="crispEdges"/>
<path d="${HILITE_PATH}" fill="${HILITE_COLOR}" shape-rendering="crispEdges"/>
<path d="${MID_PATH}" fill="${MID}" shape-rendering="crispEdges"/>
<path d="${GROOVE_PATH}" fill="url(#gGroove)" shape-rendering="crispEdges"/>
<g shape-rendering="crispEdges">
  <rect x="12" y="2" width="140" height="1" fill="rgb(117,118,125)"/>
  <rect x="13" y="2" width="7" height="1" fill="rgb(138,140,146)"/>
  <rect x="144" y="2" width="7" height="1" fill="rgb(138,140,146)"/>
</g>
<g clip-path="url(#cring)"><g clip-path="url(#cBottom)"><rect x="14" y="23" width="136" height="3" fill="url(#gBottom)"/></g></g>
<g clip-path="url(#cf)">
  <rect x="0" y="${FIELD_TOP}" width="${W}" height="${FIELD_BOT - FIELD_TOP}" fill="url(#gField)"/>
  <rect x="0" y="${FIELD_TOP}" width="${W}" height="${FIELD_BOT - FIELD_TOP}" fill="#1a1935" opacity="0.035"/>
  <rect width="${W}" height="${H}" fill="url(#gGlowDark)"/>
  <rect width="${W}" height="${H}" fill="url(#gGlowLight)"/>
  <g clip-path="url(#cfieldRows)"><rect x="0" y="6" width="${W}" height="16" fill="url(#wall)"/></g>
</g>
<g clip-path="url(#cs)"><rect width="${W}" height="${H}" filter="url(#grain)" opacity="0.35"/></g>
</svg>
`

mkdirSync(join(HERE, "..", "web", "src", "components", "crusaderui", "svg"), { recursive: true })
const svg = makeSvg()
writeFileSync(OUT, svg, "utf8")
process.stdout.write(`wrote ${OUT} (${svg.length} bytes, cap ${CAP}px)\n`)
