#!/usr/bin/env node
// Generates two procedural stone-trim assets in
// web/src/components/crusaderui/svg/:
//
//   crusader-stonewall.svg   300x46 seamless running-bond brick wall tile (both axes)
//   crusader-divider.svg     300x8  horizontal bevel rail trim (tiles in x)
//
// Both are rebuilt from the CK2 Ruler Designer window background
// (gfx/interface/lobby_cust_bg_attr.dds):
// - The wall band behind the tab row (y14..61) held two brick courses plus a
//   bevel rail; here the courses became a standalone tileable brick wall and
//   the rail was split out as its own trim (the two are composed next to each
//   other by components instead of being baked into one strip).
// - Brick tile (300x46): two uniform 21px courses + 2px joint each (row
//   colours in courseRow: top shadow 20,22,24, body 26,28.5,31.5, joint
//   19,21,24 / 14,16,17). Course B reuses course A's 7 brick widths shifted
//   by a constant ~half-brick offset (BOND_OFFSET 21) so the bond is regular
//   running bond with consistent brick proportions; each seam is a 1px dark
//   joint plus a uniform 1px lit bevel on the right; brick tone patches wrap
//   across the tile edge (split rects) so no brick spans a seam artifact.
// - Divider rows (8): dark lip (5,5,6), rail profile 90/44/134/71/47/79 (the
//   reference's bright ridge rail), dark lip (5,5,6).
// - Row profiles are painted as hard-banded vertical gradients (one stop pair
//   per row), not stacks of 1px rects: adjacent rects get antialiased seams
//   at fractional zoom (125/150/175%) which reads as scanline moire.
// - Noise: overlay layers calibrated on the reference brick faces
//   (mean ~ (26,28.5,31.5), lum std ~5) and rail rows (see constants).
// - The wall tile has NO inner rail rows: the rail is CrusaderDivider.
// Usage: node tools/generate-crusader-stonewall.mjs
import { mkdirSync, writeFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const HERE = dirname(fileURLToPath(import.meta.url))
const OUT_DIR = join(HERE, "..", "web", "src", "components", "crusaderui", "svg")

const f2 = v => {
    const s = v.toFixed(2)
    return s.includes(".") ? s.replace(/0+$/, "").replace(/\.$/, "") : s
}
const rgb = c => `rgb(${Math.round(c[0])},${Math.round(c[1])},${Math.round(c[2])})`

// Vertical hard-banded row gradient: one solid band per SVG row (two stops
// per row). Painting the row profile as a single gradient keeps the tile
// continuous when the browser scales it (a stack of 1px rects shows
// antialiased seams between rows at fractional zoom = scanline moire).
const rowGradient = (id, height, colorAt) => {
    const stops = []
    for (let y = 0; y < height; y += 1) {
        const c = rgb(colorAt(y))
        stops.push(`<stop offset="${f2(y / height)}" stop-color="${c}"/><stop offset="${f2((y + 0.999) / height)}" stop-color="${c}"/>`)
    }
    return `<linearGradient id="${id}" gradientUnits="userSpaceOnUse" x1="0" y1="0" x2="0" y2="${height}">${stops.join("")}</linearGradient>`
}

const makeRng = seed => {
    let a = seed >>> 0
    const random = () => {
        a = (a + 0x6d2b79f5) >>> 0
        let t = a
        t = Math.imul(t ^ (t >>> 15), t | 1)
        t ^= t + Math.imul(t ^ (t >>> 7), t | 61)
        return ((t ^ (t >>> 14)) >>> 0) / 4294967296
    }
    return {
        random,
        uniform: (lo, hi) => lo + (hi - lo) * random(),
        int: (lo, hi) => Math.floor(random() * (hi - lo + 1)) + lo,
    }
}

const noiseFilter = (id, w, h, fx, fy, oct, seed) =>
    `<filter id="${id}" x="0" y="0" width="${w}" height="${h}" filterUnits="userSpaceOnUse" ` +
    `color-interpolation-filters="sRGB">` +
    `<feTurbulence type="fractalNoise" baseFrequency="${fx} ${fy}" numOctaves="${oct}" seed="${seed}" ` +
    `stitchTiles="stitch" result="t"/>` +
    `<feColorMatrix in="t" type="matrix" values="1 0 0 0 0  1 0 0 0 0  1 0 0 0 0  0 0 0 0 1"/>` +
    `</filter>`

// dark wear patches (constant colour + noise alpha 0.92*R - 0.41)
const wearFilter = (id, w, h, fx, fy, seed) =>
    `<filter id="${id}" x="0" y="0" width="${w}" height="${h}" filterUnits="userSpaceOnUse" ` +
    `color-interpolation-filters="sRGB">` +
    `<feTurbulence type="fractalNoise" baseFrequency="${fx} ${fy}" numOctaves="2" seed="${seed}" ` +
    `stitchTiles="stitch" result="t"/>` +
    `<feColorMatrix in="t" type="matrix" values="0 0 0 0 0.035  0 0 0 0 0.038  0 0 0 0 0.05  0.92 0 0 0 -0.41"/>` +
    `</filter>`

// ------------------------------------------------------------- brick wall --
// Uniform running-bond brick wall: two 21px courses per 46px tile (plus a
// 2px joint under each). Course B reuses course A's brick widths shifted by a
// constant offset (~half a brick), so every brick has the same proportions
// and the tile wraps cleanly in both axes.
const BW = 300
const COURSE = 21
const JOINT = 2
const PITCH = COURSE + JOINT // 23
const BH = PITCH * 2 // 46
const ROW_SHIFT = 2.8
const OP_SCALE = 0.55
const TONE = 3.6
const BOND_OFFSET = 21

const courseRow = c => {
    if (c === 0) return [20, 22, 24]
    if (c === 1) return [25, 28, 31]
    if (c <= 19) return [26, 28.5, 31.5]
    if (c === 20) return [25, 27.5, 30.5]
    if (c === 21) return [19, 21, 24]
    return [14, 16, 17]
}
const wallRow = y => {
    const c = y % PITCH
    const raw = courseRow(c)
    const shaded = c === 0 ? ROW_SHIFT * 0.6 : c <= 20 ? ROW_SHIFT : 0
    return [raw[0] - shaded, raw[1] - shaded, raw[2] - shaded]
}

const normalizeWidths = (widths, total, minW) => {
    let sum = widths.reduce((a, b) => a + b, 0)
    let i = 0
    while (sum !== total) {
        const dir = sum < total ? 1 : -1
        const idx = i % widths.length
        if (widths[idx] + dir >= minW) {
            widths[idx] += dir
            sum += dir
        }
        i += 1
    }
    return widths
}

const makeCourse = (seams, rng) => {
    const sorted = [...new Set(seams.map(s => ((s % BW) + BW) % BW))].sort((a, b) => a - b)
    const spans = []
    for (let i = 0; i < sorted.length; i += 1) {
        const x = sorted[i]
        const next = sorted[(i + 1) % sorted.length]
        const w = (next - x + BW) % BW
        if (w > 0) spans.push({ x, w, tone: rng.uniform(-2.2, 2.2) })
    }
    return spans
}

const upperRng = makeRng(7)
const upperWidths = normalizeWidths(
    Array.from({ length: 7 }, () => upperRng.int(40, 46)),
    BW,
    38
)
const upperSeams = []
{
    let x = 0
    upperSeams.push(0)
    for (const w of upperWidths) {
        x += w
        if (x < BW) upperSeams.push(x)
    }
}
const UPPER = makeCourse(upperSeams, upperRng)
const lowerSeams = upperSeams.map(s => s + BOND_OFFSET)
const LOWER = makeCourse(lowerSeams, makeRng(19))

// Draw a rect that may cross the tile's x edge, split into wrapped pieces.
const wrapRect = (x, y, w, h, fill) => {
    const out = []
    let x0 = ((x % BW) + BW) % BW
    let rem = w
    while (rem > 0) {
        const seg = Math.min(rem, BW - x0)
        out.push(`<rect x="${x0}" y="${y}" width="${seg}" height="${h}" fill="${fill}"/>`)
        rem -= seg
        x0 = 0
    }
    return out.join("")
}

const brickPatches = (course, y0, y1, seamColor) => {
    const out = []
    const hh = y1 - y0 + 1
    for (const { x, w, tone } of course) {
        const t = tone * TONE
        if (Math.abs(t) > 0.2) {
            const c = t > 0 ? "255,255,255" : "0,0,0"
            const alpha = f2(Math.min(0.35, Math.abs(t) / 100))
            out.push(wrapRect(x, y0, w, hh, `rgba(${c},${alpha})`))
        }
    }
    for (const { x, w } of course) {
        const sx = (x + w) % BW
        const jx = sx === 0 ? BW - 1 : sx
        // 1px dark joint + uniform 1px lit bevel on its right (no per-seam
        // width/alpha variation: uneven highlights read as defects when tiled)
        out.push(`<rect x="${jx}" y="${y0}" width="1" height="${hh}" fill="${seamColor}"/>`)
        out.push(wrapRect(jx + 1, y0, 1, hh, "rgba(96,100,108,0.22)"))
    }
    return out.join("")
}

const wallSvg = () => {
    const defs = [
        noiseFilter("nCloud", BW, BH, "0.05", "0.12", 3, 11),
        noiseFilter("nPatch", BW, BH, "0.18", "0.3", 2, 23),
        noiseFilter("nGrain", BW, BH, "0.5", "0.55", 2, 37),
    ]
    return (
        `<svg xmlns="http://www.w3.org/2000/svg" width="${BW}" height="${BH}" viewBox="0 0 ${BW} ${BH}">` +
        `<defs>${rowGradient("wRows", BH, wallRow)}${defs.join("")}</defs>` +
        `<rect width="${BW}" height="${BH}" fill="url(#wRows)"/>` +
        brickPatches(UPPER, 0, COURSE - 1, "rgba(8,9,11,0.92)") +
        brickPatches(LOWER, PITCH, PITCH + COURSE - 1, "rgba(8,9,11,0.9)") +
        `<rect width="${BW}" height="${BH}" filter="url(#nCloud)" opacity="${f2(0.3 * OP_SCALE)}" style="mix-blend-mode:overlay"/>` +
        `<rect width="${BW}" height="${BH}" filter="url(#nPatch)" opacity="${f2(0.32 * OP_SCALE)}" style="mix-blend-mode:overlay"/>` +
        `<rect width="${BW}" height="${BH}" filter="url(#nGrain)" opacity="${f2(0.3 * OP_SCALE)}" style="mix-blend-mode:overlay"/>` +
        `</svg>`
    )
}

// ------------------------------------------------------------ bevel rail ----
const DW = 300
// row colours of the 8px divider: dark lip, rail profile, dark lip
const PROFILE = [
    [5, 5, 6],
    [90, 88, 95],
    [44, 44, 48.5],
    [134, 132, 137],
    [71, 70, 75],
    [47, 45, 50],
    [79, 78, 87],
    [5, 5, 6],
]
const DH = PROFILE.length
const DIVIDER_SHIFT = -3 // brightens the rail rows onto the reference means

const dividerSvg = () => {
    const defs = [
        noiseFilter("dStreakA", DW, DH, "0.22", "0.9", 1, 31),
        noiseFilter("dStreakB", DW, DH, "0.07", "0.45", 2, 43),
        wearFilter("dWear", DW, DH, "0.08", "0.55", 91),
    ]
    const dividerRow = y => {
        const c = PROFILE[y]
        return y > 0 && y < DH - 1 ? [c[0] - DIVIDER_SHIFT, c[1] - DIVIDER_SHIFT, c[2] - DIVIDER_SHIFT] : c
    }
    return (
        `<svg xmlns="http://www.w3.org/2000/svg" width="${DW}" height="${DH}" viewBox="0 0 ${DW} ${DH}">` +
        `<defs>${rowGradient("dRows", DH, dividerRow)}${defs.join("")}</defs>` +
        `<rect width="${DW}" height="${DH}" fill="url(#dRows)"/>` +
        `<rect width="${DW}" height="${DH}" filter="url(#dStreakA)" opacity="0.45" style="mix-blend-mode:overlay"/>` +
        `<rect width="${DW}" height="${DH}" filter="url(#dStreakB)" opacity="0.4" style="mix-blend-mode:overlay"/>` +
        `<rect width="${DW}" height="${DH}" filter="url(#dWear)" opacity="0.8"/>` +
        `</svg>`
    )
}

mkdirSync(OUT_DIR, { recursive: true })
writeFileSync(join(OUT_DIR, "crusader-stonewall.svg"), wallSvg(), "utf8")
writeFileSync(join(OUT_DIR, "crusader-divider.svg"), dividerSvg(), "utf8")
process.stdout.write(`wrote ${join(OUT_DIR, "crusader-stonewall.svg")}\n`)
process.stdout.write(`wrote ${join(OUT_DIR, "crusader-divider.svg")}\n`)
