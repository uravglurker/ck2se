#!/usr/bin/env node
// Generates the procedural CK2 paper assets in web/src/components/crusaderui/svg/:
//
//   crusader-paper.svg           256x256 seamless tile: parchment base + noise
//   crusader-paper-line.svg      376x376 9-slice: weathered embossed line
//   crusader-paper-patina.svg    368x368 9-slice: margin patina + smudges
//
// All art is procedural (paths, gradients and feTurbulence noise, no bitmaps),
// calibrated against the CK2 paper panel in the reference screenshots.
// Usage: node tools/generate-crusader-paper.mjs

import { mkdirSync, writeFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const HERE = dirname(fileURLToPath(import.meta.url))
const OUT_DIR = join(HERE, "..", "web", "src", "components", "crusaderui", "svg")

// -------------------------------------------------------------- paper tile --
// 256x256 seamless tile. Base colour + feTurbulence noise layers blended with
// 'overlay'. Opacities were least-squares fit so luminance std, band energies,
// autocorrelation and channel stats match the reference paper.
const TILE_SIZE = 256
const TILE_BASE = "#af9f81"
// [id, baseFrequency, numOctaves, seed, opacity]
const TILE_LAYERS = [
    ["clouds", "0.018", "3", "5", "0.089"],
    ["patch", "0.07", "3", "23", "0.104"],
    ["freckle", "0.25", "2", "53", "0.053"],
    ["rough", "0.45", "1", "71", "0.102"],
    ["grain", "0.62", "1", "89", "0.153"],
]
// Colour noise layers: "independent" carries separate noise in R, G and B,
// "blue" only perturbs blue (yellowish / bluish blotches). [id, kind, freq, oct, seed, opacity]
const TILE_TINTS = [
    ["tint", "independent", "0.04", "1", "157", "0.042"],
    ["blue", "blue", "0.06", "1", "193", "0.088"],
]

const grayFilter = (id, freq, octaves, seed) =>
    `<filter id="${id}" x="0" y="0" width="${TILE_SIZE}" height="${TILE_SIZE}" filterUnits="userSpaceOnUse" ` +
    `color-interpolation-filters="sRGB">` +
    `<feTurbulence type="fractalNoise" baseFrequency="${freq}" numOctaves="${octaves}" seed="${seed}" ` +
    `stitchTiles="stitch" result="t"/>` +
    `<feColorMatrix in="t" type="matrix" values="1 0 0 0 0  1 0 0 0 0  1 0 0 0 0  0 0 0 0 1"/>` +
    `</filter>`

const tintFilter = (id, kind, freq, octaves, seed) => {
    const values =
        kind === "independent"
            ? "1 0 0 0 0  0 1 0 0 0  0 0 1 0 0  0 0 0 0 1"
            : "0 0 0 0 0.5  0 0 0 0 0.5  0 0 1 0 0  0 0 0 0 1"
    return (
        `<filter id="${id}" x="0" y="0" width="${TILE_SIZE}" height="${TILE_SIZE}" filterUnits="userSpaceOnUse" ` +
        `color-interpolation-filters="sRGB">` +
        `<feTurbulence type="fractalNoise" baseFrequency="${freq}" numOctaves="${octaves}" seed="${seed}" ` +
        `stitchTiles="stitch" result="t"/>` +
        `<feColorMatrix in="t" type="matrix" values="${values}"/>` +
        `</filter>`
    )
}

const paperTileSvg = () => {
    const defs = [
        ...TILE_LAYERS.map(([id, freq, oct, seed]) => grayFilter(id, freq, oct, seed)),
        ...TILE_TINTS.map(([id, kind, freq, oct, seed]) => tintFilter(id, kind, freq, oct, seed)),
    ]
    const rects = [`<rect width="${TILE_SIZE}" height="${TILE_SIZE}" fill="${TILE_BASE}"/>`]
    const overlays = [
        ...TILE_LAYERS.map(([id, , , , opacity]) => [id, opacity]),
        ...TILE_TINTS.map(([id, , , , , opacity]) => [id, opacity]),
    ]
    for (const [id, opacity] of overlays) {
        rects.push(
            `<rect width="${TILE_SIZE}" height="${TILE_SIZE}" filter="url(#${id})" opacity="${opacity}" ` +
                `style="mix-blend-mode:overlay"/>`
        )
    }
    return (
        `<svg xmlns="http://www.w3.org/2000/svg" width="${TILE_SIZE}" height="${TILE_SIZE}" ` +
        `viewBox="0 0 ${TILE_SIZE} ${TILE_SIZE}"><defs>${defs.join("")}</defs>${rects.join("")}</svg>`
    )
}

// -------------------------------------------------------------- embossed line
// 3px groove inset ~4px from the paper edge: a solid red-brown core (#835644)
// flanked by two dark olive rows whose opacity breaks up per pixel (wear).
// 9-slice source (slice 60, edge sections repeat every 256px); hugs its edge.
const LINE_SLICE = 60
const LINE_T = LINE_SLICE * 2 + 256 // 376
const LINE_CORE = "#835644"
const FLANK_COLOUR = ["0.235", "0.225", "0.185"] // dark olive, ~ (60, 57, 47)

const lineFlankFilter = (id, seed, vertical, x, y, slope, intercept) => {
    const bf = vertical ? "0.02 0.72" : "0.72 0.02"
    const [fw, fh] = vertical ? [1, LINE_T] : [LINE_T, 1]
    return (
        `<filter id="${id}" x="${x}" y="${y}" width="${fw}" height="${fh}" filterUnits="userSpaceOnUse" ` +
        `color-interpolation-filters="sRGB">` +
        `<feTurbulence type="fractalNoise" baseFrequency="${bf}" numOctaves="2" seed="${seed}" ` +
        `stitchTiles="stitch" result="t"/>` +
        `<feColorMatrix in="t" type="matrix" values="0 0 0 0 ${FLANK_COLOUR[0]}  0 0 0 0 ${FLANK_COLOUR[1]}  ` +
        `0 0 0 0 ${FLANK_COLOUR[2]}  ${slope} 0 0 0 ${intercept}"/>` +
        `</filter>`
    )
}

const paperLineSvg = () => {
    const T = LINE_T
    const defs = []
    const rects = [
        `<rect x="0" y="1" width="${T}" height="1" fill="${LINE_CORE}"/>`,
        `<rect x="0" y="${T - 2}" width="${T}" height="1" fill="${LINE_CORE}"/>`,
        `<rect x="1" y="0" width="1" height="${T}" fill="${LINE_CORE}"/>`,
        `<rect x="${T - 2}" y="0" width="1" height="${T}" fill="${LINE_CORE}"/>`,
    ]
    // outer (offset 0) and inner (offset 2) flank on each side: [id, seed, vertical, x, y]
    const specs = [
        ["fht0", 13, false, 0, 0],
        ["fht2", 29, false, 0, 2],
        ["fhb2", 47, false, 0, T - 3],
        ["fhb0", 61, false, 0, T - 1],
        ["fvl0", 73, true, 0, 0],
        ["fvl2", 83, true, 2, 0],
        ["fvr2", 97, true, T - 3, 0],
        ["fvr0", 103, true, T - 1, 0],
    ]
    const slope = 1.65
    const intercept = -0.08
    for (const [id, seed, vertical, x, y] of specs) {
        defs.push(lineFlankFilter(id, seed, vertical, x, y, slope, intercept))
        const [w, h] = vertical ? [1, T] : [T, 1]
        rects.push(`<rect x="${x}" y="${y}" width="${w}" height="${h}" filter="url(#${id})"/>`)
    }
    return (
        `<svg xmlns="http://www.w3.org/2000/svg" width="${T}" height="${T}" viewBox="0 0 ${T} ${T}">` +
        `<defs>${defs.join("")}</defs>${rects.join("")}</svg>`
    )
}

// ------------------------------------------------------------------- patina --
// Weathering near the frame: a greenish-grey patina in the margin band and
// soft olive-brown smudges around corners and edges. 9-slice source (slice 56).
const PATINA_SLICE = 56
const PATINA_T = PATINA_SLICE * 2 + 256 // 368
// band falloff from the paper edge inward, [fraction of the slice, opacity]
const PATINA_BAND = [
    [0, 1.0],
    [0.07, 0.92],
    [0.11, 0.55],
    [0.18, 0.25],
    [0.3, 0.08],
    [0.6, 0.0],
]
// [id, cx, cy, radius]
const PATINA_BLOBS = [
    ["rc0", 8, 8, 47],
    ["rc1", PATINA_T - 8, 8, 46],
    ["rc2", 8, PATINA_T - 8, 46],
    ["rc3", PATINA_T - 8, PATINA_T - 8, 47],
    ["re0", 120, 8, 26],
    ["re1", 232, 12, 17],
    ["re2", 292, 6, 12],
    ["re3", 150, PATINA_T - 10, 26],
    ["re4", 270, PATINA_T - 8, 16],
    ["re5", 8, 120, 24],
    ["re6", 12, 230, 17],
    ["re7", PATINA_T - 8, 140, 24],
    ["re8", PATINA_T - 10, 250, 15],
]
// finger smudges near corners: [cx, cy, rx, ry, rotation]
const PATINA_SMUDGES = [
    [34, 30, 18, 9, -35],
    [PATINA_T - 32, 28, 17, 8, 35],
    [32, PATINA_T - 34, 16, 8, 30],
    [PATINA_T - 30, PATINA_T - 32, 18, 9, -30],
]

const alphaStops = spec =>
    spec.map(([off, alpha]) => `<stop offset="${off}" stop-color="#fff" stop-opacity="${alpha}"/>`).join("")

const edgeGrad = (id, x1, y1, x2, y2, profile) =>
    `<linearGradient id="${id}" gradientUnits="userSpaceOnUse" x1="${x1}" y1="${y1}" x2="${x2}" y2="${y2}">` +
    alphaStops(profile) +
    `</linearGradient>`

const radialGrad = (id, cx, cy, r, profile) =>
    `<radialGradient id="${id}" gradientUnits="userSpaceOnUse" cx="${cx}" cy="${cy}" r="${r}">` +
    alphaStops(profile) +
    `</radialGradient>`

const patinaNoiseFilter = (id, seed, colour, slope, intercept, freq, octaves) =>
    `<filter id="${id}" x="0" y="0" width="${PATINA_T}" height="${PATINA_T}" filterUnits="userSpaceOnUse" ` +
    `color-interpolation-filters="sRGB">` +
    `<feTurbulence type="fractalNoise" baseFrequency="${freq}" numOctaves="${octaves}" seed="${seed}" ` +
    `stitchTiles="stitch" result="t"/>` +
    `<feColorMatrix in="t" type="matrix" values="0 0 0 0 ${colour[0]}  0 0 0 0 ${colour[1]}  ` +
    `0 0 0 0 ${colour[2]}  ${slope} 0 0 0 ${intercept}" result="d"/>` +
    `<feComposite in="d" in2="SourceGraphic" operator="in"/>` +
    `</filter>`

const paperPatinaSvg = () => {
    const T = PATINA_T
    const defs = [
        edgeGrad("gTop", 0, 0, 0, PATINA_SLICE, PATINA_BAND),
        edgeGrad("gBottom", 0, T, 0, T - PATINA_SLICE, PATINA_BAND),
        edgeGrad("gLeft", 0, 0, PATINA_SLICE, 0, PATINA_BAND),
        edgeGrad("gRight", T, 0, T - PATINA_SLICE, 0, PATINA_BAND),
    ]
    const blobs = []
    for (const [id, cx, cy, r] of PATINA_BLOBS) {
        defs.push(
            radialGrad(id, cx, cy, r, [
                [0, 0.95],
                [0.45, 0.6],
                [0.8, 0.2],
                [1, 0],
            ])
        )
        blobs.push(`<circle cx="${cx}" cy="${cy}" r="${r}" fill="url(#${id})"/>`)
    }
    const smudges = []
    PATINA_SMUDGES.forEach(([cx, cy, rx, ry, rot], i) => {
        defs.push(
            radialGrad(`rs${i}`, 0, 0, 1, [
                [0, 0.7],
                [0.55, 0.4],
                [1, 0],
            ])
        )
        smudges.push(
            `<ellipse cx="0" cy="0" rx="${rx}" ry="${ry}" fill="url(#rs${i})" ` +
                `transform="translate(${cx} ${cy}) rotate(${rot})"/>`
        )
    })
    defs.push(patinaNoiseFilter("grimeBand", 131, ["0.47", "0.675", "0.44"], 0.55, -0.145, "0.035", "4"))
    defs.push(patinaNoiseFilter("grimeDirt", 157, ["0.353", "0.329", "0.25"], 0.55, -0.14, "0.05", "3"))
    const band =
        `<g filter="url(#grimeBand)">` +
        `<rect x="0" y="0" width="${T}" height="${T}" fill="url(#gTop)"/>` +
        `<rect x="0" y="0" width="${T}" height="${T}" fill="url(#gBottom)"/>` +
        `<rect x="0" y="0" width="${T}" height="${T}" fill="url(#gLeft)"/>` +
        `<rect x="0" y="0" width="${T}" height="${T}" fill="url(#gRight)"/>` +
        `</g>`
    const dirt = `<g filter="url(#grimeDirt)">${blobs.join("")}${smudges.join("")}</g>`
    return (
        `<svg xmlns="http://www.w3.org/2000/svg" width="${T}" height="${T}" viewBox="0 0 ${T} ${T}">` +
        `<defs>${defs.join("")}</defs>${band}${dirt}</svg>`
    )
}

// -------------------------------------------------------------------- main --
const FILES = {
    "crusader-paper.svg": paperTileSvg(),
    "crusader-paper-line.svg": paperLineSvg(),
    "crusader-paper-patina.svg": paperPatinaSvg(),
}

mkdirSync(OUT_DIR, { recursive: true })
for (const [name, content] of Object.entries(FILES)) {
    const path = join(OUT_DIR, name)
    writeFileSync(path, content, "utf8")
    process.stdout.write(`wrote ${name} (${content.length} bytes)\n`)
}
