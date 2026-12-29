#!/usr/bin/env node
// Generates web/src/components/crusaderui/svg/crusader-panel.svg:
// the worn "stitched" 3px paper-panel border (dark / dusty pink / dark rows)
// measured from the stacked rows in the CK2 Ruler Designer background DDS.
// 30x30 9-slice: 3px corners + 24px edge sections that tile with
// border-image-repeat: repeat (the edge slices are transparent in the middle
// so the panel's paper background shows through).
// Usage: node tools/generate-crusader-panel.mjs

import { mkdirSync, writeFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const HERE = dirname(fileURLToPath(import.meta.url))
const OUT = join(HERE, "..", "web", "src", "components", "crusaderui", "svg", "crusader-panel.svg")

const SLICE = 3
const TILE = 24
const SIZE = 2 * SLICE + TILE // 30

const mulberry32 = seed => {
    let a = seed >>> 0
    return () => {
        a = (a + 0x6d2b79f5) | 0
        let t = Math.imul(a ^ (a >>> 15), 1 | a)
        t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t
        return ((t ^ (t >>> 14)) >>> 0) / 4294967296
    }
}

// Deterministic strip of noisy pixels standardized to the measured mean/std.
// One shared noise drives the channels (the reference pink row is a pure
// brightness ripple: R-G and R-B stay constant).
const strip = (seed, n, mean, std) => {
    const rnd = mulberry32(seed)
    const raw = Array.from({ length: n }, () => rnd() * 2 - 1)
    const m = raw.reduce((a, b) => a + b, 0) / n
    const s = Math.sqrt(raw.reduce((a, b) => a + (b - m) ** 2, 0) / n) || 1
    const norm = raw.map(v => (v - m) / s)
    const clamp = v => Math.max(0, Math.min(255, Math.round(v)))
    return norm.map(v => [clamp(mean[0] + v * std[0]), clamp(mean[1] + v * std[1]), clamp(mean[2] + v * std[2])])
}

// Horizontal / vertical edge strips (24px periods) measured from the stitch
// rows/columns: dark row mean RGB ~74/66/59, pink highlight ~145/101/92.
const H_DARK = strip(17, TILE, [73.9, 65.8, 59.4], [9.8, 9.4, 8.7])
const H_PINK = strip(29, TILE, [144.2, 100.2, 91.2], [12.1, 12.1, 12.1])
const V_DARK = strip(41, TILE, [73.5, 64.9, 59.0], [8.6, 8.7, 8.3])
const V_PINK = strip(53, TILE, [146.2, 102.2, 93.2], [13.4, 13.4, 13.4])

const rgb = c => `rgb(${c[0]},${c[1]},${c[2]})`

const svgParts = []
const rect = (x, y, w, h, c) => {
    svgParts.push(`<rect x="${x}" y="${y}" width="${w}" height="${h}" fill="${rgb(c)}"/>`)
}

// Horizontal edges: top rows 0..2, bottom rows SIZE-3..SIZE-1; fill the full
// width first, corners are overlaid afterwards.
for (let i = 0; i < TILE; i += 1) {
    rect(SLICE + i, 0, 1, 1, H_DARK[i])
    rect(SLICE + i, 1, 1, 1, H_PINK[i])
    rect(SLICE + i, 2, 1, 1, H_DARK[i])
    rect(SLICE + i, SIZE - 3, 1, 1, H_DARK[i])
    rect(SLICE + i, SIZE - 2, 1, 1, H_PINK[i])
    rect(SLICE + i, SIZE - 1, 1, 1, H_DARK[i])
}
// Vertical edges: cols 0..2 and SIZE-3..SIZE-1 across the edge middle.
for (let i = 0; i < TILE; i += 1) {
    rect(0, SLICE + i, 1, 1, V_DARK[i])
    rect(1, SLICE + i, 1, 1, V_PINK[i])
    rect(2, SLICE + i, 1, 1, V_DARK[i])
    rect(SIZE - 3, SLICE + i, 1, 1, V_DARK[i])
    rect(SIZE - 2, SLICE + i, 1, 1, V_PINK[i])
    rect(SIZE - 1, SLICE + i, 1, 1, V_DARK[i])
}
// 3x3 mitered corners: the vertical strip crosses over the horizontal strip,
// leaving dark outer / pink cross / dark inner (measured TL pattern:
// D P D / D P P / D P D). Mirror it for the other corners.
const cornerColor = (kind, i, j) => {
    const noise = (mulberry32(90 + i * 5 + j * 11)() - 0.5) * 8
    if (kind === "pink") return [Math.round(150 + noise), Math.round(106 + noise), Math.round(97 + noise)]
    return [Math.round(74 + noise), Math.round(66 + noise), Math.round(59 + noise)]
}
const cornerKind = (r, c, corner) => {
    // local coordinates normalized to the top-left orientation
    const rr = corner === "tl" || corner === "tr" ? r : 2 - r
    const cc = corner === "tl" || corner === "bl" ? c : 2 - c
    if (cc === 1) return "pink"
    if (rr === 1 && cc === 2) return "pink"
    return "dark"
}
for (const [corner, ox, oy] of [
    ["tl", 0, 0],
    ["tr", SIZE - 3, 0],
    ["bl", 0, SIZE - 3],
    ["br", SIZE - 3, SIZE - 3],
]) {
    for (let r = 0; r < 3; r += 1) {
        for (let c = 0; c < 3; c += 1) {
            rect(ox + c, oy + r, 1, 1, cornerColor(cornerKind(r, c, corner), r, c))
        }
    }
}

const svg =
    `<svg xmlns="http://www.w3.org/2000/svg" width="${SIZE}" height="${SIZE}" viewBox="0 0 ${SIZE} ${SIZE}">` +
    svgParts.join("") +
    `</svg>`

mkdirSync(dirname(OUT), { recursive: true })
writeFileSync(OUT, svg, "utf8")
process.stdout.write(`wrote ${OUT} (${svg.length} bytes)\n`)
