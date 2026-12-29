#!/usr/bin/env node
// Generates the CK2 input box art in web/src/components/crusaderui/svg/:
//
//   crusader-input-field.svg  128x128 seamless tile: dark olive field with
//                             faint mottled ornament (calibrated to the edit
//                             box fill in lobby_cust_bg_attr.dds)
//   crusader-input-frame.svg  134x30 9-slice (slice 3): 3px inset bevel frame
//                             (dark outer edge, worn grey highlight, dark
//                             inner line) with 128x24 noise strips
//
// Measured from the Ruler Designer background DDS (edit boxes 173x30).
// Usage: node tools/generate-crusader-input.mjs

import { mkdirSync, writeFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const HERE = dirname(fileURLToPath(import.meta.url))
const OUT_DIR = join(HERE, "..", "web", "src", "components", "crusaderui", "svg")

// --------------------------------------------------------------- field tile
const TILE = 128
const FIELD_BASE = "#564f43"
// [id, baseFrequency, numOctaves, seed, opacity]
const FIELD_LAYERS = [
    ["clouds", "0.025", "3", "7", "0.13"],
    ["patch", "0.09", "2", "19", "0.16"],
    ["grain", "0.52", "1", "43", "0.13"],
]

const grayFilter = (id, freq, octaves, seed, size) =>
    `<filter id="${id}" x="0" y="0" width="${size[0]}" height="${size[1]}" filterUnits="userSpaceOnUse" ` +
    `color-interpolation-filters="sRGB">` +
    `<feTurbulence type="fractalNoise" baseFrequency="${freq}" numOctaves="${octaves}" seed="${seed}" ` +
    `stitchTiles="stitch" result="t"/>` +
    `<feColorMatrix in="t" type="matrix" values="1 0 0 0 0  1 0 0 0 0  1 0 0 0 0  0 0 0 0 1"/>` +
    `</filter>`

const fieldSvg = () => {
    const defs = FIELD_LAYERS.map(([id, freq, oct, seed]) => grayFilter(id, freq, oct, seed, [TILE, TILE]))
    const rects = [`<rect width="${TILE}" height="${TILE}" fill="${FIELD_BASE}"/>`]
    for (const [id, , , , opacity] of FIELD_LAYERS) {
        rects.push(
            `<rect width="${TILE}" height="${TILE}" filter="url(#${id})" opacity="${opacity}" ` +
                `style="mix-blend-mode:overlay"/>`
        )
    }
    return (
        `<svg xmlns="http://www.w3.org/2000/svg" width="${TILE}" height="${TILE}" viewBox="0 0 ${TILE} ${TILE}">` +
        `<defs>${defs.join("")}</defs>${rects.join("")}</svg>`
    )
}

// ---------------------------------------------------------------- input frame
// 3px border (slice 3); 128x24 middle sections stretch to any field size.
const EDGE_W = 128
const EDGE_H = 24
const FW = 2 * 3 + EDGE_W
const FH = 2 * 3 + EDGE_H

const mulberry32 = seed => {
    let a = seed >>> 0
    return () => {
        a = (a + 0x6d2b79f5) | 0
        let t = Math.imul(a ^ (a >>> 15), 1 | a)
        t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t
        return ((t ^ (t >>> 14)) >>> 0) / 4294967296
    }
}

// Smooth periodic noise: white noise low-passed with a Gaussian kernel then
// standardized to mean 0 / std 1. Matches the measured border streaking
// (lag-1 ~0.8-0.9, lag-2 ~0.6-0.8).
const smoothNoise = (seed, n, sigma, periodic) => {
    const rnd = mulberry32(seed)
    const white = Array.from({ length: n }, () => rnd() * 2 - 1)
    const radius = Math.max(1, Math.ceil(sigma * 3))
    const kernel = []
    for (let i = -radius; i <= radius; i += 1) kernel.push(Math.exp(-(i * i) / (2 * sigma * sigma)))
    const ksum = kernel.reduce((a, b) => a + b, 0)
    const out = []
    for (let x = 0; x < n; x += 1) {
        let s = 0
        for (let k = -radius; k <= radius; k += 1) {
            let j = x + k
            if (periodic) j = ((j % n) + n) % n
            else j = Math.min(n - 1, Math.max(0, j))
            s += white[j] * kernel[k + radius]
        }
        out.push(s / ksum)
    }
    const mean = out.reduce((a, b) => a + b, 0) / n
    const std = Math.sqrt(out.reduce((a, b) => a + (b - mean) ** 2, 0) / n) || 1
    return out.map(v => (v - mean) / std)
}

const clampByte = v => Math.max(0, Math.min(255, Math.round(v)))
const rgb = (r, g, b) => `rgb(${clampByte(r)},${clampByte(g)},${clampByte(b)})`

// One noisy strip: mean RGB + per-channel std, driven by one shared noise.
const noisyColors = (seed, n, sigma, periodic, mean, std) => {
    const ns = smoothNoise(seed, n, sigma, periodic)
    return ns.map(v => rgb(mean[0] + v * std[0], mean[1] + v * std[1], mean[2] + v * std[2]))
}

const frameSvg = () => {
    const rects = []
    const seg = (x, y, w, h, fill) => {
        rects.push(`<rect x="${x}" y="${y}" width="${w}" height="${h}" fill="${fill}"/>`)
    }
    // top edge: rows 0..2 across x 3..131
    const top0 = noisyColors(101, EDGE_W, 2.6, true, [19.4, 17.7, 14.9], [20.4, 18.5, 15.5])
    const top1 = noisyColors(103, EDGE_W, 2.6, true, [51.3, 50.4, 51.9], [20.3, 20.0, 20.6])
    const top2 = noisyColors(107, EDGE_W, 2.0, true, [23.5, 21.8, 18.5], [3.8, 3.6, 3.2])
    for (let i = 0; i < EDGE_W; i += 1) {
        seg(3 + i, 0, 1, 1, top0[i])
        seg(3 + i, 1, 1, 1, top1[i])
        seg(3 + i, 2, 1, 1, top2[i])
    }
    // bottom edge: rows 27..29 (inner -> outer)
    const bot0 = noisyColors(109, EDGE_W, 2.2, true, [30.3, 28.0, 23.6], [2.0, 2.1, 2.2])
    const bot1 = noisyColors(113, EDGE_W, 2.6, true, [110.0, 108.2, 111.2], [13.8, 13.4, 13.4])
    const bot2 = noisyColors(127, EDGE_W, 2.0, true, [60.5, 55.9, 47.1], [4.2, 4.4, 4.5])
    for (let i = 0; i < EDGE_W; i += 1) {
        seg(3 + i, 27, 1, 1, bot0[i])
        seg(3 + i, 28, 1, 1, bot1[i])
        seg(3 + i, 29, 1, 1, bot2[i])
    }
    // left edge: cols 0..2 across y 3..26
    const left0 = noisyColors(131, EDGE_H, 2.0, true, [58.8, 52.3, 42.2], [2.3, 2.0, 1.5])
    const left1 = noisyColors(137, EDGE_H, 2.0, true, [110.0, 107.4, 108.5], [7.4, 7.0, 7.1])
    const left2 = noisyColors(139, EDGE_H, 1.6, true, [29.1, 25.8, 20.9], [0.6, 0.6, 0.7])
    for (let i = 0; i < EDGE_H; i += 1) {
        seg(0, 3 + i, 1, 1, left0[i])
        seg(1, 3 + i, 1, 1, left1[i])
        seg(2, 3 + i, 1, 1, left2[i])
    }
    // right edge: cols 131..133 (inner -> outer)
    const right0 = noisyColors(149, EDGE_H, 1.6, true, [31.6, 29.5, 25.6], [1.4, 1.4, 1.2])
    const right1 = noisyColors(151, EDGE_H, 2.0, true, [110.0, 107.4, 108.5], [7.4, 7.0, 7.1])
    const right2 = noisyColors(157, EDGE_H, 2.0, true, [63.9, 59.6, 51.7], [3.5, 3.2, 2.9])
    for (let i = 0; i < EDGE_H; i += 1) {
        seg(131, 3 + i, 1, 1, right0[i])
        seg(132, 3 + i, 1, 1, right1[i])
        seg(133, 3 + i, 1, 1, right2[i])
    }
    // mitered 3px ring corners: ring 0 = dark outer, 1 = grey bevel, 2 = dark inner
    const ringColor = (ring, r, c) => {
        const jitter = (mulberry32(200 + r * 7 + c * 13)() - 0.5) * 6
        if (ring === 0) return rgb(62 + jitter, 55 + jitter, 45 + jitter)
        if (ring === 1) return rgb(106 + jitter, 103 + jitter, 104 + jitter)
        return rgb(20 + jitter, 18 + jitter, 15 + jitter)
    }
    const corners = [
        [0, 0, (r, c) => Math.min(r, c)],
        [FW - 3, 0, (r, c) => Math.min(r, 2 - c)],
        [0, FH - 3, (r, c) => Math.min(2 - r, c)],
        [FW - 3, FH - 3, (r, c) => Math.min(2 - r, 2 - c)],
    ]
    for (const [ox, oy, ringFn] of corners) {
        for (let r = 0; r < 3; r += 1) {
            for (let c = 0; c < 3; c += 1) {
                seg(ox + c, oy + r, 1, 1, ringColor(ringFn(r, c), r, c))
            }
        }
    }
    return (
        `<svg xmlns="http://www.w3.org/2000/svg" width="${FW}" height="${FH}" viewBox="0 0 ${FW} ${FH}">` +
        rects.join("") +
        `</svg>`
    )
}

mkdirSync(OUT_DIR, { recursive: true })
for (const [name, content] of Object.entries({
    "crusader-input-field.svg": fieldSvg(),
    "crusader-input-frame.svg": frameSvg(),
})) {
    writeFileSync(join(OUT_DIR, name), content, "utf8")
    process.stdout.write(`wrote ${name} (${content.length} bytes)\n`)
}
