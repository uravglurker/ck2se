#!/usr/bin/env node
// Generates the small square CK2 icon button art in
// web/src/components/crusaderui/svg/:
//   crusader-icon-button.svg  24x24 beveled frame (beige bevel, black inner
//                             line, indigo field, soft outer halo)
//   crusader-icon-dice.svg    24x24 transparent glyph: the "randomize" die
//                             icon (measured pixel cells from
//                             gfx/interface/lobby_cust_random_small.dds)
// Usage: node tools/generate-crusader-icon-button.mjs

import { mkdirSync, writeFileSync } from "node:fs"
import { dirname, join } from "node:path"
import { fileURLToPath } from "node:url"

const HERE = dirname(fileURLToPath(import.meta.url))
const OUT_DIR = join(HERE, "..", "web", "src", "components", "crusaderui", "svg")

// Outer halo alpha (0..255) measured from the sprite; emitted as black runs.
const HALO = [
    [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
    [0, 5, 21, 34, 38, 38, 38, 38, 38, 38, 38, 38, 38, 38, 38, 38, 38, 38, 38, 38, 34, 21, 5, 0],
    [0, 21, 70, 107, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 107, 70, 21, 0],
    [0, 34, 107, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 107, 34, 0],
    [0, 38, 115, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 115, 38, 0],
    [0, 38, 115, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 115, 38, 0],
    [0, 38, 115, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 115, 38, 0],
    [0, 38, 115, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 115, 38, 0],
    [0, 38, 115, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 115, 38, 0],
    [0, 38, 115, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 115, 38, 0],
    [0, 38, 115, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 115, 38, 0],
    [0, 38, 115, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 115, 38, 0],
    [0, 38, 115, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 115, 38, 0],
    [0, 38, 115, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 115, 38, 0],
    [0, 38, 115, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 115, 38, 0],
    [0, 38, 115, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 115, 38, 0],
    [0, 38, 115, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 115, 38, 0],
    [0, 38, 115, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 115, 38, 0],
    [0, 38, 115, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 115, 38, 0],
    [0, 38, 115, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 115, 38, 0],
    [0, 34, 107, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 107, 34, 0],
    [0, 21, 70, 107, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 115, 107, 70, 21, 0],
    [0, 5, 21, 34, 38, 38, 38, 38, 38, 38, 38, 38, 38, 38, 38, 38, 38, 38, 38, 38, 34, 21, 5, 0],
    [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
]

// Randomize glyph, measured RGB cells at x 7..16, y 7..16 (null = field).
const GLYPH = [
    ["253,253,253", "197,197,197", "50,50,50", "254,254,254", "254,254,254", "76,76,76", "255,255,255", null, null, null],
    ["55,55,55", "255,255,255", "226,226,226", "201,201,201", "255,255,255", "255,255,255", "255,255,255", "255,255,255", "23,24,33", null],
    ["91,91,91", "61,61,61", "226,226,226", "217,217,217", "50,50,50", "222,222,222", "215,215,215", "32,32,32", "232,232,232", "22,23,32"],
    ["107,107,107", "111,111,111", "85,85,85", "125,125,125", "125,125,125", "137,137,137", "125,125,125", "148,148,148", "148,148,148", "148,148,148"],
    ["125,125,125", "3,3,3", "91,91,91", "148,148,148", "3,3,3", "147,147,147", "158,158,158", "171,171,171", "3,3,3", "129,129,129"],
    ["149,149,149", "3,3,3", "99,99,99", "148,148,148", "131,131,131", "147,147,147", "182,182,182", "182,182,182", "106,106,106", "148,148,148"],
    ["154,154,154", "125,125,125", "103,103,103", "194,194,194", "179,179,179", "148,148,148", "3,3,3", "153,153,153", "171,171,171", "163,163,163"],
    ["18,19,28", "154,154,154", "112,112,112", "206,206,206", "200,200,200", "172,172,172", "148,148,148", "157,157,157", "190,190,190", "200,200,200"],
    [null, "18,19,29", "132,132,132", "200,200,200", "3,3,3", "133,133,133", "192,192,192", "192,192,192", "3,3,3", "195,195,195"],
    [null, null, "18,19,30", "148,148,148", "146,146,146", "159,159,159", "196,196,196", "208,208,208", "232,232,232", "206,206,206"],
]

const haloRects = () => {
    const rects = []
    for (let y = 0; y < 24; y += 1) {
        let x = 0
        while (x < 24) {
            const a = HALO[y][x]
            if (a === 0 || a === 255) {
                x += 1
                continue
            }
            let end = x + 1
            while (end < 24 && HALO[y][end] === a) end += 1
            rects.push(`<rect x="${x}" y="${y}" width="${end - x}" height="1" fill="#000" fill-opacity="${(a / 255).toFixed(3)}"/>`)
            x = end
        }
    }
    return rects.join("")
}

const grad = (id, x1, y1, x2, y2, stops) =>
    `<linearGradient id="${id}" x1="${x1}" y1="${y1}" x2="${x2}" y2="${y2}" gradientUnits="userSpaceOnUse">` +
    stops.map(([o, c]) => `<stop offset="${o}%" stop-color="${c}"/>`).join("") +
    `</linearGradient>`

const buttonSvg = () => {
    const fieldRows = [
        "rgb(88,94,119)", "rgb(45,49,66)", "rgb(48,52,72)", "rgb(43,47,64)",
        "rgb(40,44,60)", "rgb(36,39,54)", "rgb(34,37,51)", "rgb(36,39,55)",
        "rgb(34,37,55)", "rgb(36,39,59)", "rgb(35,38,59)", "rgb(36,40,64)",
        "rgb(24,26,42)", "rgb(43,48,86)",
    ]
    const fieldStops = fieldRows
        .map((c, i) => {
            const o0 = (i / 14) * 100
            const o1 = ((i + 0.999) / 14) * 100
            return `<stop offset="${o0.toFixed(2)}%" stop-color="${c}"/><stop offset="${o1.toFixed(2)}%" stop-color="${c}"/>`
        })
        .join("")
    return `<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24">
<defs>
${grad("gTop", 3, 0, 21, 0, [
    [0, "rgb(191,184,168)"], [6, "rgb(242,237,223)"], [17, "rgb(243,238,226)"],
    [33, "rgb(241,235,220)"], [50, "rgb(213,204,187)"], [67, "rgb(186,179,161)"],
    [83, "rgb(196,188,171)"], [94, "rgb(201,193,177)"], [100, "rgb(154,148,135)"],
])}
${grad("gBottom", 3, 0, 21, 0, [
    [0, "rgb(152,146,132)"], [6, "rgb(117,112,100)"], [35, "rgb(133,127,111)"],
    [75, "rgb(134,128,113)"], [95, "rgb(141,135,122)"],
])}
${grad("gLeft", 0, 3, 0, 21, [
    [0, "rgb(150,143,126)"], [28, "rgb(197,188,161)"], [45, "rgb(186,176,151)"],
    [78, "rgb(209,200,179)"], [100, "rgb(152,146,132)"],
])}
${grad("gRight", 0, 3, 0, 21, [
    [0, "rgb(115,109,98)"], [17, "rgb(117,112,100)"], [39, "rgb(149,138,109)"],
    [61, "rgb(154,144,116)"], [83, "rgb(202,194,170)"], [100, "rgb(141,135,122)"],
])}
<linearGradient id="gField" x1="0" y1="5" x2="0" y2="19" gradientUnits="userSpaceOnUse">${fieldStops}</linearGradient>
${grad("gFieldSide", 5, 0, 19, 0, [
    [0, "rgba(150,160,205,0.26)"], [14, "rgba(150,160,205,0.08)"],
    [40, "rgba(150,160,205,0)"], [70, "rgba(0,0,10,0)"], [100, "rgba(0,0,10,0.16)"],
])}
</defs>
${haloRects()}
<rect x="3" y="3" width="18" height="18" fill="rgb(178,170,152)"/>
<rect x="3" y="3" width="18" height="1" fill="url(#gTop)"/>
<rect x="3" y="20" width="18" height="1" fill="url(#gBottom)"/>
<rect x="3" y="3" width="1" height="18" fill="url(#gLeft)"/>
<rect x="20" y="3" width="1" height="18" fill="url(#gRight)"/>
<rect x="4" y="4" width="16" height="16" fill="rgb(23,23,23)"/>
<rect x="5" y="5" width="14" height="14" fill="url(#gField)"/>
<rect x="5" y="5" width="14" height="14" fill="url(#gFieldSide)"/>
</svg>
`
}

const diceSvg = () => {
    const rects = []
    for (let r = 0; r < GLYPH.length; r += 1) {
        for (let c = 0; c < GLYPH[r].length; c += 1) {
            const cell = GLYPH[r][c]
            if (cell) rects.push(`<rect x="${7 + c}" y="${7 + r}" width="1" height="1" fill="rgb(${cell})"/>`)
        }
    }
    return (
        `<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24">` +
        rects.join("") +
        `</svg>\n`
    )
}

mkdirSync(OUT_DIR, { recursive: true })
for (const [name, content] of Object.entries({
    "crusader-icon-button.svg": buttonSvg(),
    "crusader-icon-dice.svg": diceSvg(),
})) {
    writeFileSync(join(OUT_DIR, name), content, "utf8")
    process.stdout.write(`wrote ${name} (${content.length} bytes)\n`)
}
