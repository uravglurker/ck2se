#!/usr/bin/env node
// Generates two assets in web/src/components/crusaderui/svg/:
//   crusader-frame.svg             348x348 9-slice: stone window frame rail
//                                  (corner 24 + edge tile 300 + corner 24)
//   crusader-frame-silhouette.svg  348x348 9-slice alpha mask: opaque frame
//                                  silhouette (rounded-cutout corners, no
//                                  shadow/hole) used to clip the full-bleed
//                                  patina overlay to the frame outline
// Cracks are added per instance by CrusaderSlate via
// src/components/crusaderui/frameCracks.ts.
//
// Rebuilt from the CK2 Ruler Designer window background
// (gfx/interface/lobby_cust_bg_attr.dds, 560x568): a beveled rail around the
// whole window. Corners are rounded cutouts (not chamfer steps): the outer
// silhouette curves from the horizontal edge to the vertical edge, and the
// rail profile wraps around the bend as ribbons interpolating between the
// outer silhouette and the rail's inner edge (the band narrows at 45 deg,
// like the original). Only the four corner curves are steep; the edges are
// straight and tile every 300px like the original rail.
// - rail profiles are hard-banded 1px rows (horizontal 9 rows, vertical 10)
//   for the straight spans, and the same H profile is projected onto the
//   corner ribbons (measured: the reference bend keeps the top-rail profile)
// - noise filters for the edge tiles use filter regions of exactly 300 with
//   stitchTiles; corners get 24px filters (the edge-tile noise cannot cover
//   them)
// - cracks are NOT baked into this asset: CrusaderSlate generates them per
//   instance from a random seed at the measured slate size (frameCracks.ts)
//   so every frame gets its own cracks at different spots along the edges
// - the dark outer edge is a soft shadow (blurred ring expanded 1.6px), not an
//   opaque rim: the rail meets its shadow at full brightness
// - border-image-repeat: repeat; border-image-width: 24px (no scaling)
// Usage: node tools/generate-crusader-frame.mjs
import { mkdirSync, writeFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const HERE = dirname(fileURLToPath(import.meta.url))
const OUT_DIR = join(HERE, "..", "web", "src", "components", "crusaderui", "svg")
const OUT = join(OUT_DIR, "crusader-frame.svg")
const OUT_SILHOUETTE = join(OUT_DIR, "crusader-frame-silhouette.svg")

const f2 = v => {
    const s = v.toFixed(2)
    return s.includes(".") ? s.replace(/0+$/, "").replace(/\.$/, "") : s
}

// ---------------------------------------------------------------- geometry --
const M = 5 // transparent margin for the soft outer shadow
const C = 24 // corner slice
const T = 300 // edge tile length (the reference rail repeats every 300px)
const S = 2 * C + T // 348
const RAIL_H = 9 // horizontal rail thickness (top/bottom)
const RAIL_V = 10 // vertical rail thickness (left/right)
const B0X = M
const B1X = S - M
const B0Y = M
const B1Y = S - M - 1 // 1px lower: the reference's bottom shadow is 6px, side 5px

// Corner cutout curve, in local coords of the box corner, running from the
// horizontal-edge point (a, 0) to the vertical-edge point (0, a). Fitted to
// the reference's opaque silhouette boundary (alpha ~0.95 crossings, mean
// error 0.3px): a concave quarter-round cutout with a=11.5.
const CUT_A = 11.5
const CUT_U = 7.5
const CUT_V = 7.5
const NC = 13 // samples per corner curve

const bezierCurve = (a, u, v, n = NC) => {
    const pts = []
    for (let i = 0; i < n; i += 1) {
        const t = i / (n - 1)
        const m = 1 - t
        pts.push([
            m * m * m * a + 3 * m * m * t * u + 3 * m * t * t * v,
            3 * m * m * t * v + 3 * m * t * t * u + t * t * t * a,
        ])
    }
    return pts
}
const linePts = (p0, p1, n = NC) => {
    const pts = []
    for (let i = 0; i < n; i += 1) {
        const t = i / (n - 1)
        pts.push([p0[0] + (p1[0] - p0[0]) * t, p0[1] + (p1[1] - p0[1]) * t])
    }
    return pts
}

// Closed clockwise polygon from a corner curve shape (same point count for
// every shape so bands can interpolate between them).
const buildPoly = corner => {
    const pts = []
    // TL: vertical edge -> horizontal edge (reverse curve)
    for (let i = NC - 1; i >= 0; i -= 1) pts.push([B0X + corner[i][0], B0Y + corner[i][1]])
    // TR: horizontal -> vertical (mirror x)
    for (let i = 0; i < NC; i += 1) pts.push([B1X - corner[i][0], B0Y + corner[i][1]])
    // BR: vertical -> horizontal (mirror x & y)
    for (let i = NC - 1; i >= 0; i -= 1) pts.push([B1X - corner[i][0], B1Y - corner[i][1]])
    // BL: horizontal -> vertical (mirror y)
    for (let i = 0; i < NC; i += 1) pts.push([B0X + corner[i][0], B1Y - corner[i][1]])
    return pts
}

// outer silhouette: rounded cutout
const CORNER_SIL = bezierCurve(CUT_A, CUT_U, CUT_V)
// rail inner edge: straight diagonal from abs (19,14) to (15,18)
// -> local from box corner (5,5): (14,9) -> (10,13)
const CORNER_EDGE = linePts([14, 9], [10, 13])
// The reference texture has a 1-2px dark gap between the rail and the
// opening (abs (21,15)->(17,19)); we fold that gap into the hole (hole ==
// rail inner edge) because the flat #060709 ring read as a hard 1px line
// around the slate once the frame was weathered. The rough hole bounds are
// still 14px top / 15px sides+bottom from the outer box.
const SIL = buildPoly(CORNER_SIL)
const EDGE = buildPoly(CORNER_EDGE)

const polyPath = pts => `M ${pts.map(([x, y]) => `${f2(x)} ${f2(y)}`).join(" L ")} Z`
const lerpPoly = (p, q, t) => p.map((pt, i) => [pt[0] + (q[i][0] - pt[0]) * t, pt[1] + (q[i][1] - pt[1]) * t])

const CX = (B0X + B1X) / 2
const CY = (B0Y + B1Y) / 2
// Offset the outer silhouette inward by d (negative expands outward); used
// only for the soft shadow rim.
const offsetSil = d => {
    const n = SIL.length
    return SIL.map((p, i) => {
        const p0 = SIL[(i - 1 + n) % n]
        const p2 = SIL[(i + 1) % n]
        let tx = p2[0] - p0[0]
        let ty = p2[1] - p0[1]
        const l = Math.hypot(tx, ty) || 1
        tx /= l
        ty /= l
        let nx = -ty
        let ny = tx
        if ((CX - p[0]) * nx + (CY - p[1]) * ny < 0) {
            nx = -nx
            ny = -ny
        }
        return [p[0] + nx * d, p[1] + ny * d]
    })
}

const railShape = polyPath(SIL) + " " + polyPath(EDGE)
const frameShape = railShape
const shadowFill = polyPath(offsetSil(-1.6)) + " " + polyPath(offsetSil(6))

// Rail cross-section colours outer -> inner (RGB), measured medians from the
// reference (bright ridge / dark groove / second ridge). Bright rows were
// tuned so the final Chrome render matches the reference rail means.
const PROFILE_H = [
    [87, 85, 90],
    [118, 116, 121],
    [52, 50, 54],
    [44, 43, 48],
    [60, 59, 63],
    [122, 120, 125],
    [116, 113, 117],
    [63, 61, 64],
    [90, 88, 93],
]
const PROFILE_V = [
    [72, 71, 76],
    [75, 74, 78],
    [74, 72, 76],
    [134, 133, 138],
    [100, 99, 104],
    [51, 52, 57],
    [43, 43, 48],
    [89, 87, 91],
    [106, 105, 109],
    [63, 62, 65],
]
const rgb = c => `rgb(${c[0]},${c[1]},${c[2]})`

// Hard-banded gradient: each profile row is a solid 1px band (a normal
// gradient interpolates between rows and smears the profile).
const linearProfileGrad = (id, x1, y1, x2, y2, profile) => {
    const n = profile.length
    const stops = profile
        .map((c, i) => {
            const a = i / n
            const b = (i + 0.999) / n
            return (
                `<stop offset="${f2(a)}" stop-color="${rgb(c)}"/>` +
                `<stop offset="${f2(b)}" stop-color="${rgb(c)}"/>`
            )
        })
        .join("")
    return `<linearGradient id="${id}" gradientUnits="userSpaceOnUse" x1="${x1}" y1="${y1}" x2="${x2}" y2="${y2}">${stops}</linearGradient>`
}

const TOP_Y0 = B0Y
const TOP_Y1 = TOP_Y0 + RAIL_H
const BOT_Y1 = B1Y
const BOT_Y0 = BOT_Y1 - RAIL_H
const LEFT_X0 = B0X
const LEFT_X1 = LEFT_X0 + RAIL_V
const RIGHT_X1 = B1X
const RIGHT_X0 = RIGHT_X1 - RAIL_V
const SIDE_A = M + 13 // straight-span rects start past the corner curves
const SIDE_B = S - M - 13
const SIDE_AY = M + 13
const SIDE_BY = S - M - 1 - 13

// Corner ribbons: band i spans t in [i/NB, (i+1)/NB] between SIL and EDGE, so
// the profile compresses around the bend. NB matches the 9-row H profile
// (rows resampled onto 10 bands; the straight rects take over after SIDE_A).
const NB = 10
const ribbonBand = (profile, resample) => {
    const out = []
    for (let i = 0; i < NB; i += 1) {
        const inner = lerpPoly(SIL, EDGE, i / NB)
        const outer = lerpPoly(SIL, EDGE, (i + 1) / NB)
        const c = resample
            ? profile[Math.min(profile.length - 1, Math.floor(((i + 0.5) / NB) * profile.length))]
            : profile[i]
        out.push(`<path d="${polyPath(inner)} ${polyPath(outer)}" fill="${rgb(c)}" fill-rule="evenodd"/>`)
    }
    return out.join("")
}

// ------------------------------------------------------------- noise filters
// Edge-tile noise: filter regions are exactly one tile long (300px) with
// stitchTiles, so the pattern repeats seamlessly under border-image-repeat.
// Along-rail and across-rail frequencies swap between horizontal and vertical
// edges to keep grain streaks running along the rail.
const noiseFilter = (id, x, y, w, h, fx, fy, oct, seed) =>
    `<filter id="${id}" x="${x}" y="${y}" width="${w}" height="${h}" filterUnits="userSpaceOnUse" ` +
    `color-interpolation-filters="sRGB">` +
    `<feTurbulence type="fractalNoise" baseFrequency="${fx} ${fy}" numOctaves="${oct}" seed="${seed}" ` +
    `stitchTiles="stitch" result="t"/>` +
    `<feColorMatrix in="t" type="matrix" values="1 0 0 0 0  1 0 0 0 0  1 0 0 0 0  0 0 0 0 1"/>` +
    `</filter>`

// [id, along freq, across freq, octaves, seed, opacity, blend]
// Fit to the reference rail: residual (per-pixel, after removing the row
// profile and along-rail brightness) std ~0.17 relative, along-x autocorr
// lags 1..8 ~0.79/0.54/0.46/0.40/0.29/0.25, along-rail brightness drift
// detrended std ~0.083 relative.
const NOISE_LAYERS = [
    ["streakC", "0.035", "1.1", 1, 71, 0.4, "overlay"],
    ["streakA", "0.22", "0.9", 1, 31, 0.5, "overlay"],
    ["streakB", "0.07", "0.45", 2, 43, 0.42, "overlay"],
    ["cloud", "0.02", "0.16", 2, 57, 0.34, "soft-light"],
]

// Grime / wear patches: constant dark colour with noise-driven alpha
// (alpha = 0.92*R - 0.41, R ~ 0.5 mean -> sparse dark scuffs).
const wearFilter = (id, horizontal, seed) => {
    const along = "0.08"
    const across = "0.55"
    const fx = horizontal ? along : across
    const fy = horizontal ? across : along
    return (
        `<filter id="${id}" x="${horizontal ? C : 0}" y="${horizontal ? 0 : C}" ` +
        `width="${horizontal ? T : S}" height="${horizontal ? S : T}" filterUnits="userSpaceOnUse" ` +
        `color-interpolation-filters="sRGB">` +
        `<feTurbulence type="fractalNoise" baseFrequency="${fx} ${fy}" numOctaves="2" seed="${seed}" ` +
        `stitchTiles="stitch" result="t"/>` +
        `<feColorMatrix in="t" type="matrix" values="0 0 0 0 0.035  0 0 0 0 0.038  0 0 0 0 0.05  0.92 0 0 0 -0.41"/>` +
        `</filter>`
    )
}

const noiseDefs = horizontal =>
    NOISE_LAYERS.map(([id, along, across, oct, seed], i) => {
        const fx = horizontal ? along : across
        const fy = horizontal ? across : along
        return noiseFilter(
            `${id}${horizontal ? "H" : "V"}${i}`,
            horizontal ? C : 0,
            horizontal ? 0 : C,
            horizontal ? T : S,
            horizontal ? S : T,
            fx,
            fy,
            oct,
            seed
        )
    }).join("")

// Corner blocks get their own small 24x24 noise filters (the edge-tile
// periodic noise cannot cover the corners without breaking the 300px repeat).
const cornerOrigins = [
    [0, 0],
    [S - C, 0],
    [0, S - C],
    [S - C, S - C],
]

const allNoiseDefs = () => {
    let defs = noiseDefs(true) + noiseDefs(false)
    defs += wearFilter("wearH", true, 91) + wearFilter("wearV", false, 97)
    for (const [ox, oy] of cornerOrigins) {
        NOISE_LAYERS.forEach(([id, along, across, oct, seed], i) => {
            defs += noiseFilter(`${id}C${ox}_${oy}${i}`, ox, oy, C, C, along, across, oct, seed + 7)
        })
    }
    return defs
}

// All noise rects live in the same clip group as the rail fills so
// mix-blend-mode blends against the rail gradients.
const allNoiseRects = () => {
    const out = []
    const add = horizontal => {
        NOISE_LAYERS.forEach(([id, along, across, oct, seed, op, blend], i) => {
            const rx = horizontal ? C : 0
            const ry = horizontal ? 0 : C
            const rw = horizontal ? T : S
            const rh = horizontal ? S : T
            out.push(
                `<rect x="${rx}" y="${ry}" width="${rw}" height="${rh}" filter="url(#${id}${horizontal ? "H" : "V"}${i})" ` +
                    `opacity="${f2(op)}" style="mix-blend-mode:${blend}"/>`
            )
        })
    }
    add(true)
    add(false)
    out.push(`<rect x="${C}" y="0" width="${T}" height="${S}" filter="url(#wearH)" opacity="0.85"/>`)
    out.push(`<rect x="0" y="${C}" width="${S}" height="${T}" filter="url(#wearV)" opacity="0.85"/>`)
    for (const [ox, oy] of cornerOrigins) {
        NOISE_LAYERS.forEach(([id, along, across, oct, seed, op, blend], i) => {
            out.push(
                `<rect x="${ox}" y="${oy}" width="${C}" height="${C}" filter="url(#${id}C${ox}_${oy}${i})" ` +
                    `opacity="${f2(op)}" style="mix-blend-mode:${blend}"/>`
            )
        })
    }
    return out.join("")
}

// ---------------------------------------------------------------- compose ---
const frameSvg = () => {
    const defs = [
        `<filter id="soft" x="-10%" y="-10%" width="120%" height="120%"><feGaussianBlur stdDeviation="1.5"/></filter>`,
        `<clipPath id="railClip"><path d="${railShape}" clip-rule="evenodd"/></clipPath>`,
        linearProfileGrad("gTop", 0, TOP_Y0, 0, TOP_Y1, PROFILE_H),
        linearProfileGrad("gBottom", 0, BOT_Y1, 0, BOT_Y0, PROFILE_H),
        linearProfileGrad("gLeft", LEFT_X0, 0, LEFT_X1, 0, PROFILE_V),
        linearProfileGrad("gRight", RIGHT_X1, 0, RIGHT_X0, 0, PROFILE_V),
        allNoiseDefs(),
    ]

    const sides =
        `<rect x="${SIDE_A}" y="${TOP_Y0}" width="${SIDE_B - SIDE_A}" height="${RAIL_H}" fill="url(#gTop)"/>` +
        `<rect x="${SIDE_A}" y="${BOT_Y0}" width="${SIDE_B - SIDE_A}" height="${RAIL_H}" fill="url(#gBottom)"/>` +
        `<rect x="${LEFT_X0}" y="${SIDE_AY}" width="${RAIL_V}" height="${SIDE_BY - SIDE_AY}" fill="url(#gLeft)"/>` +
        `<rect x="${RIGHT_X0}" y="${SIDE_AY}" width="${RAIL_V}" height="${SIDE_BY - SIDE_AY}" fill="url(#gRight)"/>`

    return (
        `<svg xmlns="http://www.w3.org/2000/svg" width="${S}" height="${S}" viewBox="0 0 ${S} ${S}">` +
        `<defs>${defs.join("")}</defs>` +
        // soft shadow rim (blurred expanded silhouette, feather outside)
        `<path d="${shadowFill}" fill="rgba(0,0,0,1)" fill-rule="evenodd" filter="url(#soft)"/>` +
        // dark frame body behind the rail
        `<path d="${frameShape}" fill="#060709" fill-rule="evenodd"/>` +
        `<g clip-path="url(#railClip)">` +
        // corner ribbons + straight spans
        ribbonBand(PROFILE_H, true) +
        sides +
        allNoiseRects() +
        `</g>` +
        `</svg>`
    )
}

const silhouetteSvg = () =>
    `<svg xmlns="http://www.w3.org/2000/svg" width="${S}" height="${S}" viewBox="0 0 ${S} ${S}">` +
    `<path d="${polyPath(SIL)}" fill="#fff"/></svg>`

mkdirSync(OUT_DIR, { recursive: true })
writeFileSync(OUT, frameSvg(), "utf8")
process.stdout.write(`wrote ${OUT}\n`)
writeFileSync(OUT_SILHOUETTE, silhouetteSvg(), "utf8")
process.stdout.write(`wrote ${OUT_SILHOUETTE}\n`)
