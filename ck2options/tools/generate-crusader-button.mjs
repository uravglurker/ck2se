#!/usr/bin/env node
// Generates web/src/components/crusaderui/crusader-button.svg.
// The CK2 big-button plaque is drawn procedurally (paths, gradients and SVG
// filter noise, no bitmaps), measured from the game's big_button sprite:
// 232x52, stretched as a horizontal 3-slice with 56px end caps.
// Usage: node tools/generate-crusader-button.mjs

import { mkdirSync, writeFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const HERE = dirname(fileURLToPath(import.meta.url))
const OUT_DIR = join(HERE, "..", "web", "src", "components", "crusaderui", "svg")
const OUT = join(OUT_DIR, "crusader-button.svg")

const W = 232
const H = 52

// Outer silhouette (metal frame), left boundary, [y, x], flat top -> left tip.
// The bottom half mirrors around S_SUM.
const S_SUM = 51.0
const S_LEFT = [
    [4.95, 19.5], [5.3, 18.1], [6.3, 16.4], [7.3, 15.3], [8.3, 14.35],
    [9.3, 13.6], [10.3, 13.0], [11.1, 12.5], [11.6, 12.1], [12.0, 9.8],
    [12.6, 9.25], [13.6, 9.25], [14.3, 9.4], [15.2, 8.3], [16.0, 7.4],
    [16.8, 6.4], [17.6, 5.4], [18.5, 4.5], [19.5, 3.75], [20.5, 3.25],
    [21.5, 2.9], [22.5, 2.55], [23.5, 2.4], [25.5, 2.33],
]
// Inner field boundary (left half), [y, x], top edge -> tip -> bottom edge.
const F_TOP_PTS = [
    [9.9, 20.0], [10.6, 19.3], [11.5, 18.4], [12.5, 17.4], [13.5, 16.7],
    [14.5, 16.6], [15.5, 15.9], [16.5, 15.2], [17.5, 13.9], [18.5, 12.9],
    [19.5, 11.9], [20.5, 10.9], [21.5, 9.8], [22.5, 8.9], [23.5, 8.1],
    [24.5, 7.85], [25.75, 7.75],
]
const F_BOT_PTS = [
    [25.75, 7.75], [27.0, 7.85], [28.0, 8.0], [29.0, 8.3], [30.0, 8.9],
    [31.0, 10.4], [32.0, 12.3], [33.0, 13.8], [34.0, 14.9], [35.0, 15.9],
    [36.0, 16.9], [37.0, 17.4], [38.0, 18.1], [39.0, 18.6], [40.0, 19.6],
    [40.9, 20.6], [41.9, 21.8],
]

// Vertical field profile measured from the game's big_button sprite: [y, hex].
const BLUE_PROFILE = [
    [9.9, "#33364a"], [10.5, "#45485b"], [11.5, "#5d617c"], [12.5, "#5a5e7f"],
    [13.5, "#4a4d71"], [14.5, "#434469"], [15.5, "#3e3f60"], [16.5, "#3a3b5a"],
    [17.5, "#373755"], [18.5, "#343451"], [19.5, "#32324e"], [20.5, "#302f4b"],
    [21.5, "#2d2c48"], [22.5, "#2d2b46"], [23.5, "#2b2a45"], [24.5, "#2b2944"],
    [25.5, "#2b2943"], [26.5, "#2b2943"], [27.5, "#2c2a45"], [28.5, "#2c2a45"],
    [29.5, "#2c2b45"], [30.5, "#2d2c46"], [31.5, "#2e2d49"], [32.5, "#302f4b"],
    [33.5, "#32324e"], [34.5, "#33334f"], [35.5, "#363654"], [36.5, "#393a59"],
    [37.5, "#3e4166"], [38.5, "#42466d"], [39.5, "#4c5081"], [40.5, "#4f5588"],
    [41.3, "#2d314e"], [41.9, "#202337"],
]
const F_TOP = BLUE_PROFILE[0][0]
const F_BOT = BLUE_PROFILE[BLUE_PROFILE.length - 1][0]

const PAL = {
    field: BLUE_PROFILE.map(([y, c]) => [`${(((y - F_TOP) / (F_BOT - F_TOP)) * 100).toFixed(2)}%`, c]),
    glow: "170,182,220",
    cornerTop: "185,200,245",
    rim: "195,208,255",
    rimEnd: "170,185,235",
    nub: "225,228,236",
    noiseTint: ["0.80 0.84 1.0", "0.02 0.02 0.08"],
}

const f2 = value => value.toFixed(2)

// Catmull-Rom through [x, y] points -> cubic bezier segments.
const smoothPath = pts => {
    const d = []
    for (let i = 0; i < pts.length - 1; i += 1) {
        const p0 = i > 0 ? pts[i - 1] : pts[i]
        const p1 = pts[i]
        const p2 = pts[i + 1]
        const p3 = i + 2 < pts.length ? pts[i + 2] : pts[i + 1]
        const c1 = [p1[0] + (p2[0] - p0[0]) / 6.0, p1[1] + (p2[1] - p0[1]) / 6.0]
        const c2 = [p2[0] - (p3[0] - p1[0]) / 6.0, p2[1] - (p3[1] - p1[1]) / 6.0]
        d.push(`C ${f2(c1[0])} ${f2(c1[1])} ${f2(c2[0])} ${f2(c2[1])} ${f2(p2[0])} ${f2(p2[1])}`)
    }
    return d.join(" ")
}

const plaquePath = (topPts, botPts) => {
    const full = [...topPts, ...botPts.slice(1)]
    const left = full.map(([y, x]) => [x, y])
    const right = left.map(([x, y]) => [W - x, y])
    const [topX, topY] = left[0]
    const [botX, botY] = left[left.length - 1]
    let d = `M ${f2(topX)} ${f2(topY)} L ${f2(W - topX)} ${f2(topY)} `
    d += `${smoothPath(right)} L ${f2(botX)} ${f2(botY)} `
    d += `${smoothPath([...left].reverse().slice(1))} Z`
    return d
}

const sBotPts = [...S_LEFT].reverse().slice(1).map(([y, x]) => [S_SUM - y, x])
const S_PATH = plaquePath(S_LEFT, sBotPts)
const F_PATH = plaquePath(F_TOP_PTS, F_BOT_PTS)

// Gradient / mask stops. Each item is [offset, color, opacity?].
const stops = spec =>
    spec
        .map(item => {
            const alpha = item.length > 2 ? ` stop-opacity="${f2(item[2])}"` : ""
            return `<stop offset="${item[0]}" stop-color="${item[1]}"${alpha}/>`
        })
        .join("")

const makeSvg = p => `<svg xmlns="http://www.w3.org/2000/svg" width="${W}" height="${H}" viewBox="0 0 ${W} ${H}">
<defs>
<path id="s" d="${S_PATH}"/>
<path id="f" d="${F_PATH}"/>
<clipPath id="cs"><use href="#s"/></clipPath>
<clipPath id="cf"><use href="#f"/></clipPath>
<clipPath id="endBand"><rect x="0" y="12.4" width="48" height="26.2"/><rect x="184" y="12.4" width="48" height="26.2"/></clipPath>
<linearGradient id="gGroove" x1="0" y1="4.8" x2="0" y2="46.4" gradientUnits="userSpaceOnUse">${stops([
    ["0%", "#0b0c0e"],
    ["40%", "#121318"],
    ["80%", "#121318"],
    ["100%", "#111217"],
])}</linearGradient>
<linearGradient id="gMid" x1="0" y1="4.8" x2="0" y2="46.4" gradientUnits="userSpaceOnUse">${stops([
    ["0%", "#4c4d54"],
    ["30%", "#4a4b52"],
    ["70%", "#4c4d54"],
    ["100%", "#5f6067"],
])}</linearGradient>
<linearGradient id="gDark" x1="0" y1="4.8" x2="0" y2="46.4" gradientUnits="userSpaceOnUse">${stops([
    ["0%", "#37373c"],
    ["50%", "#343439"],
    ["100%", "#3c3c42"],
])}</linearGradient>
<linearGradient id="gLight" x1="0" y1="4.9" x2="0" y2="46.1" gradientUnits="userSpaceOnUse">${stops([
    ["0%", "#8b8e95"],
    ["9%", "#8d9097"],
    ["16.5%", "#aeb1b8"],
    ["21%", "#82848c"],
    ["28%", "#6c6d75"],
    ["50%", "#676870"],
    ["72%", "#6c6d75"],
    ["80%", "#7f8189"],
    ["84.5%", "#b2b5bc"],
    ["90%", "#7f8189"],
    ["100%", "#64666d"],
])}</linearGradient>
<linearGradient id="gMetalEnd" x1="0" y1="12.4" x2="0" y2="38.6" gradientUnits="userSpaceOnUse">${stops([
    ["0%", "#63646c"],
    ["20%", "#5c5d65"],
    ["50%", "#5b5c64"],
    ["80%", "#60616a"],
    ["100%", "#6b6c74"],
])}</linearGradient>
<linearGradient id="gField" x1="0" y1="${F_TOP}" x2="0" y2="${F_BOT}" gradientUnits="userSpaceOnUse">${stops(p.field)}</linearGradient>
<linearGradient id="gEnds" x1="8" y1="0" x2="224" y2="0" gradientUnits="userSpaceOnUse">${stops([
    ["0%", `rgb(${p.glow})`, 0.08],
    ["6%", `rgb(${p.glow})`, 0.06],
    ["14%", `rgb(${p.glow})`, 0.03],
    ["24%", `rgb(${p.glow})`, 0],
    ["76%", `rgb(${p.glow})`, 0],
    ["86%", `rgb(${p.glow})`, 0.03],
    ["94%", `rgb(${p.glow})`, 0.06],
    ["100%", `rgb(${p.glow})`, 0.08],
])}</linearGradient>
<linearGradient id="gRimEnds" x1="0" y1="0" x2="232" y2="0" gradientUnits="userSpaceOnUse">${stops([
    ["0%", `rgb(${p.rimEnd})`, 0.05],
    ["6%", `rgb(${p.rimEnd})`, 0.035],
    ["12%", `rgb(${p.rimEnd})`, 0.01],
    ["20%", `rgb(${p.rimEnd})`, 0],
    ["80%", `rgb(${p.rimEnd})`, 0],
    ["88%", `rgb(${p.rimEnd})`, 0.01],
    ["94%", `rgb(${p.rimEnd})`, 0.035],
    ["100%", `rgb(${p.rimEnd})`, 0.05],
])}</linearGradient>
<linearGradient id="gRim" x1="0" y1="9.85" x2="0" y2="41.9" gradientUnits="userSpaceOnUse">${stops([
    ["0%", `rgb(${p.rim})`, 0.06],
    ["4%", `rgb(${p.rim})`, 0.03],
    ["10%", `rgb(${p.rim})`, 0],
    ["25%", `rgb(${p.rim})`, 0],
    ["86%", `rgb(${p.rim})`, 0],
    ["93%", `rgb(${p.rim})`, 0],
    ["98%", `rgb(${p.rim})`, 0.02],
    ["100%", `rgb(${p.rim})`, 0.02],
])}</linearGradient>
<linearGradient id="gTopV" x1="0" y1="9.9" x2="0" y2="15.5" gradientUnits="userSpaceOnUse">${stops([
    ["0%", `rgb(${p.rim})`, 0.10],
    ["13%", `rgb(${p.rim})`, 0.30],
    ["27%", `rgb(${p.rim})`, 0.62],
    ["50%", `rgb(${p.rim})`, 0.30],
    ["78%", `rgb(${p.rim})`, 0.05],
    ["100%", `rgb(${p.rim})`, 0],
])}</linearGradient>
<linearGradient id="gEndsMaskGrad" x1="0" y1="0" x2="232" y2="0" gradientUnits="userSpaceOnUse">${stops([
    ["0%", "#ffffff", 0.95],
    ["7%", "#ffffff", 0.8],
    ["14%", "#ffffff", 0.4],
    ["22%", "#ffffff", 0.12],
    ["30%", "#ffffff", 0],
    ["70%", "#ffffff", 0],
    ["78%", "#ffffff", 0.12],
    ["86%", "#ffffff", 0.4],
    ["93%", "#ffffff", 0.8],
    ["100%", "#ffffff", 0.95],
])}</linearGradient>
<linearGradient id="fadeBottomGrad" x1="0" y1="0" x2="0" y2="52" gradientUnits="userSpaceOnUse">${stops([
    ["0%", "#ffffff", 1.0],
    ["72%", "#ffffff", 1.0],
    ["82%", "#ffffff", 0.35],
    ["93%", "#ffffff", 0],
])}</linearGradient>
<mask id="fadeBottom" maskUnits="userSpaceOnUse" x="0" y="0" width="${W}" height="${H}">
  <rect width="${W}" height="${H}" fill="url(#fadeBottomGrad)"/>
</mask>
<mask id="endsMask" maskUnits="userSpaceOnUse" x="0" y="0" width="${W}" height="${H}">
  <rect width="${W}" height="${H}" fill="url(#gEndsMaskGrad)"/>
</mask>
<radialGradient id="gNub" cx="0.5" cy="0.5" r="0.5">${stops([
    ["0%", `rgb(${p.nub})`, 0.42],
    ["50%", `rgb(${p.nub})`, 0.20],
    ["100%", `rgb(${p.nub})`, 0],
])}</radialGradient>
<radialGradient id="gCornerT" cx="0.5" cy="0.5" r="0.5">${stops([
    ["0%", `rgb(${p.cornerTop})`, 0.18],
    ["45%", `rgb(${p.cornerTop})`, 0.08],
    ["100%", `rgb(${p.cornerTop})`, 0],
])}</radialGradient>
<filter id="blur" x="-10%" y="-40%" width="120%" height="180%"><feGaussianBlur stdDeviation="0.9"/></filter>
<filter id="nLight" x="0" y="0" width="${W}" height="${H}" filterUnits="userSpaceOnUse">
  <feTurbulence type="fractalNoise" baseFrequency="0.3 0.6" numOctaves="2" seed="7" stitchTiles="stitch" result="t"/>
  <feColorMatrix in="t" type="matrix" values="0 0 0 0 ${p.noiseTint[0].split(" ")[0]}  0 0 0 0 ${p.noiseTint[0].split(" ")[1]}  0 0 0 0 ${p.noiseTint[0].split(" ")[2]}  1.9 0 0 0 -0.8"/>
</filter>
<filter id="nDark" x="0" y="0" width="${W}" height="${H}" filterUnits="userSpaceOnUse">
  <feTurbulence type="fractalNoise" baseFrequency="0.26 0.55" numOctaves="2" seed="23" stitchTiles="stitch" result="t"/>
  <feColorMatrix in="t" type="matrix" values="0 0 0 0 ${p.noiseTint[1].split(" ")[0]}  0 0 0 0 ${p.noiseTint[1].split(" ")[1]}  0 0 0 0 ${p.noiseTint[1].split(" ")[2]}  0 1.9 0 0 -0.8"/>
</filter>
<filter id="grainW" x="0" y="0" width="${W}" height="${H}" filterUnits="userSpaceOnUse">
  <feTurbulence type="fractalNoise" baseFrequency="0.3 0.45" numOctaves="2" seed="11" stitchTiles="stitch" result="t"/>
  <feColorMatrix in="t" type="matrix" values="0 0 0 0 0.86  0 0 0 0 0.88  0 0 0 0 0.96  2.2 0 0 0 -1.357"/>
</filter>
<filter id="grainB" x="0" y="0" width="${W}" height="${H}" filterUnits="userSpaceOnUse">
  <feTurbulence type="fractalNoise" baseFrequency="0.3 0.45" numOctaves="2" seed="11" stitchTiles="stitch" result="t"/>
  <feColorMatrix in="t" type="matrix" values="0 0 0 0 0.02  0 0 0 0 0.02  0 0 0 0 0.06  -2.2 0 0 0 1.357"/>
</filter>
</defs>
<use href="#s" fill="#000" opacity="0.8" filter="url(#blur)" transform="translate(0 2.0)"/>
<use href="#s" fill="url(#gGroove)"/>
<g clip-path="url(#cs)" fill="none">
  <g clip-path="url(#endBand)">
    <use href="#s" stroke="url(#gMetalEnd)" stroke-width="8.4" stroke-linejoin="round"/>
  </g>
</g>
<g clip-path="url(#cs)" fill="none">
  <use href="#s" stroke="url(#gMid)" stroke-width="6.0" stroke-linejoin="round"/>
  <use href="#s" stroke="url(#gDark)" stroke-width="4.0" stroke-linejoin="round"/>
  <use href="#s" stroke="url(#gLight)" stroke-width="2.0" stroke-linejoin="round"/>
</g>
<g clip-path="url(#cs)">
  <ellipse cx="12" cy="12.6" rx="8" ry="7" fill="url(#gNub)"/>
  <ellipse cx="12" cy="38.4" rx="8" ry="7" fill="url(#gNub)"/>
  <ellipse cx="220" cy="12.6" rx="8" ry="7" fill="url(#gNub)"/>
  <ellipse cx="220" cy="38.4" rx="8" ry="7" fill="url(#gNub)"/>
  <rect width="${W}" height="${H}" filter="url(#grainW)" opacity="0.34"/>
  <rect width="${W}" height="${H}" filter="url(#grainB)" opacity="0.34"/>
</g>
<g clip-path="url(#cf)">
  <rect width="${W}" height="${H}" fill="url(#gField)"/>
  <g mask="url(#fadeBottom)"><rect width="${W}" height="${H}" fill="url(#gEnds)"/></g>
  <ellipse cx="20.5" cy="12.0" rx="13" ry="2.8" fill="url(#gCornerT)"/>
  <ellipse cx="211.5" cy="12.0" rx="13" ry="2.8" fill="url(#gCornerT)"/>
  <use href="#f" fill="none" stroke="url(#gRim)" stroke-width="2.2"/>
  <g mask="url(#fadeBottom)"><use href="#f" fill="none" stroke="url(#gRimEnds)" stroke-width="3.2"/></g>
  <g mask="url(#endsMask)">
    <use href="#f" fill="none" stroke="url(#gTopV)" stroke-width="5.8"/>
  </g>
  <rect width="${W}" height="${H}" filter="url(#nLight)" opacity="0.34" style="mix-blend-mode:soft-light"/>
  <rect width="${W}" height="${H}" filter="url(#nDark)" opacity="0.41" style="mix-blend-mode:soft-light"/>
</g>
</svg>
`

mkdirSync(OUT_DIR, { recursive: true })
writeFileSync(OUT, makeSvg(PAL), "utf8")
process.stdout.write(`wrote ${OUT}\n`)
