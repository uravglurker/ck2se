#!/usr/bin/env node
// Generates web/src/components/crusaderui/svg/crusader-stone.svg:
// the dark slate tile behind the window's bottom button bar (and any dark
// stone surface). 256x256 seamless tile; base rgb(21,23,26) with anisotropic
// fractal-noise layers blended 'overlay' (horizontal streaks + grain).
//
// Calibrated against the bottom bar of the CK2 Ruler Designer window
// (crusader_bg_attr reference, 520x53 crop): mean RGB (23.7, 25.9, 28.9),
// lum std 4.2, detrended std 4.17, band energies s=1/2/4/8 =
// 2.0/2.8/3.3/3.7, autocorr h lags 1..6 = 0.75/0.51/0.42/0.38/0.34/0.31,
// v lags 1..6 = 0.68/0.38/0.30/0.23/0.16/0.11 (long horizontal streaks:
// large-scale fbm is strongly anisotropic, fine grain near pixel level).
// Rendered in Chrome the tile lands within +-0.4 levels of the target mean and
// within +-0.12 of the band energies (base colour tuned on the real render,
// because stacked overlay layers brighten the result slightly).
// Usage: node tools/generate-crusader-stone.mjs
import { mkdirSync, writeFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const HERE = dirname(fileURLToPath(import.meta.url))
const OUT_DIR = join(HERE, "..", "web", "src", "components", "crusaderui", "svg")
const OUT = join(OUT_DIR, "crusader-stone.svg")

const SIZE = 256
const BASE = "rgb(21,23,26)"
// [id, baseFrequencyX, baseFrequencyY, octaves, seed, opacity]
// Ordered as composited; fitted weights from the reference band energies and
// autocorrelations, then Chrome-rendered to calibrate the global brightness.
const LAYERS = [
    ["cloud", "0.05", "0.05", 2, 71, 0.308],
    ["grainA", "0.45", "0.3", 1, 53, 0.3],
    ["grainB", "0.55", "0.45", 1, 59, 0.345],
    ["grainC", "0.25", "0.6", 1, 73, 0.319],
    ["streakLong", "0.003", "0.08", 2, 3, 0.454],
    ["streakMid", "0.08", "0.15", 3, 83, 0.276],
]

const grayFilter = (id, fx, fy, octaves, seed) =>
    `<filter id="${id}" x="0" y="0" width="${SIZE}" height="${SIZE}" filterUnits="userSpaceOnUse" ` +
    `color-interpolation-filters="sRGB">` +
    `<feTurbulence type="fractalNoise" baseFrequency="${fx} ${fy}" numOctaves="${octaves}" seed="${seed}" ` +
    `stitchTiles="stitch" result="t"/>` +
    `<feColorMatrix in="t" type="matrix" values="1 0 0 0 0  1 0 0 0 0  1 0 0 0 0  0 0 0 0 1"/>` +
    `</filter>`

const stoneSvg = () => {
    const defs = LAYERS.map(([id, fx, fy, oct, seed]) => grayFilter(id, fx, fy, oct, seed))
    const rects = [`<rect width="${SIZE}" height="${SIZE}" fill="${BASE}"/>`]
    for (const [id, , , , , opacity] of LAYERS) {
        rects.push(
            `<rect width="${SIZE}" height="${SIZE}" filter="url(#${id})" opacity="${opacity}" ` +
                `style="mix-blend-mode:overlay"/>`
        )
    }
    return (
        `<svg xmlns="http://www.w3.org/2000/svg" width="${SIZE}" height="${SIZE}" ` +
        `viewBox="0 0 ${SIZE} ${SIZE}"><defs>${defs.join("")}</defs>${rects.join("")}</svg>`
    )
}

mkdirSync(OUT_DIR, { recursive: true })
writeFileSync(OUT, stoneSvg(), "utf8")
process.stdout.write(`wrote ${OUT}\n`)
