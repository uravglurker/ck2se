// Per-instance cracks for the CrusaderSlate stone frame.
//
// The base rail (profiles, corner curves, noise, shadow) stays a static
// 9-slice SVG; only the cracks are generated per frame from a random seed at
// the slate's measured pixel size. Cracks are placed with a Poisson process
// along the full straight span of each edge and clipped to the rail ring, so
// every frame has its own major slashes, chips and nicks in different spots
// (no 300px repeat, no shared fixed positions).

export const FRAME_FALLBACK_WIDTH = 512
export const FRAME_FALLBACK_HEIGHT = 256

// Frame geometry (same constants as tools/generate-crusader-frame.mjs).
const M = 5
const RAIL = 10
const CUT_A = 11.5
const CUT_U = 7.5
const CUT_V = 7.5
const NC = 13
const STRAIGHT_INSET = 13

// Crack densities per px of straight edge span (the reference 300px rail tile
// had 1 major, 1 medium, 5 edge nicks and 3 ridge chips).
const DENSITY = {
    major: 1 / 300,
    medium: 1 / 300,
    nick: 5 / 300,
    chip: 3 / 300,
}

interface IFrameRng {
    random: () => number
    uniform: (lo: number, hi: number) => number
    int: (lo: number, hi: number) => number
}

interface IFrameCrack {
    pos: number
    w0: number
    w1: number
    skew: number
    d0: number
    d1: number
    alpha: number
    light: boolean
    bright: boolean
}

const makeRng = (seed: number): IFrameRng => {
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

const nextSeed = (rng: IFrameRng): number => rng.int(0, 0xffffffff)

const f2 = (v: number): string => {
    const s = v.toFixed(2)
    return s.includes(".") ? s.replace(/0+$/, "").replace(/\.$/, "") : s
}

const poisson = (rng: IFrameRng, mean: number): number => {
    const limit = Math.exp(-mean)
    let k = 0
    let p = 1
    do {
        k += 1
        p *= rng.random()
    } while (p > limit)
    return k - 1
}

// ------------------------------------------------------------- rail clip --
const bezierCurve = (a: number, u: number, v: number): number[][] => {
    const pts: number[][] = []
    for (let i = 0; i < NC; i += 1) {
        const t = i / (NC - 1)
        const m = 1 - t
        pts.push([
            m * m * m * a + 3 * m * m * t * u + 3 * m * t * t * v,
            3 * m * m * t * v + 3 * m * t * t * u + t * t * t * a,
        ])
    }
    return pts
}

const linePts = (p0: readonly number[], p1: readonly number[]): number[][] => {
    const pts: number[][] = []
    for (let i = 0; i < NC; i += 1) {
        const t = i / (NC - 1)
        pts.push([p0[0] + (p1[0] - p0[0]) * t, p0[1] + (p1[1] - p0[1]) * t])
    }
    return pts
}

const CORNER_SIL = bezierCurve(CUT_A, CUT_U, CUT_V)
const CORNER_EDGE = linePts([14, 9], [10, 13])

// Closed clockwise polygon from a corner curve shape, for arbitrary frame size.
const buildPoly = (corner: readonly number[][], width: number, height: number): number[][] => {
    const b0x = M
    const b1x = width - M
    const b0y = M
    const b1y = height - M - 1
    const pts: number[][] = []
    for (let i = NC - 1; i >= 0; i -= 1) pts.push([b0x + corner[i][0], b0y + corner[i][1]])
    for (let i = 0; i < NC; i += 1) pts.push([b1x - corner[i][0], b0y + corner[i][1]])
    for (let i = NC - 1; i >= 0; i -= 1) pts.push([b1x - corner[i][0], b1y - corner[i][1]])
    for (let i = 0; i < NC; i += 1) pts.push([b0x + corner[i][0], b1y - corner[i][1]])
    return pts
}

const polyPath = (pts: readonly number[][]): string => `M ${pts.map(([x, y]) => `${f2(x)} ${f2(y)}`).join(" L ")} Z`

const railClipPath = (width: number, height: number): string =>
    `${polyPath(buildPoly(CORNER_SIL, width, height))} ${polyPath(buildPoly(CORNER_EDGE, width, height))}`

// ---------------------------------------------------------------- cracks --
const makeCrack = (pos: number, fields: Omit<IFrameCrack, "pos">): IFrameCrack => ({ pos, ...fields })

const edgeCracks = (seed: number, spanStart: number, spanEnd: number): IFrameCrack[] => {
    const rng = makeRng(seed)
    const span = Math.max(0, spanEnd - spanStart)
    const margin = 5
    const usable = Math.max(0, span - margin * 2)
    const place = (): number => spanStart + margin + rng.random() * usable
    const out: IFrameCrack[] = []

    for (let i = 0; i < Math.min(10, poisson(rng, span * DENSITY.major)); i += 1) {
        out.push(
            makeCrack(place(), {
                w0: rng.uniform(2.6, 3.6),
                w1: rng.uniform(1.2, 2.0),
                skew: rng.uniform(-3.6, 3.6) || 2.2,
                d0: -0.1,
                d1: 1.1,
                alpha: rng.uniform(0.58, 0.74),
                light: true,
                bright: false,
            })
        )
    }
    for (let i = 0; i < Math.min(10, poisson(rng, span * DENSITY.medium)); i += 1) {
        out.push(
            makeCrack(place(), {
                w0: rng.uniform(1.6, 2.4),
                w1: rng.uniform(0.8, 1.4),
                skew: rng.uniform(-2.8, 2.8) || -2.0,
                d0: rng.uniform(0.42, 0.55),
                d1: rng.uniform(0.95, 1.12),
                alpha: rng.uniform(0.45, 0.62),
                light: false,
                bright: false,
            })
        )
    }
    for (let i = 0; i < Math.min(24, poisson(rng, span * DENSITY.nick)); i += 1) {
        const outer = rng.random() < 0.5
        const depth = rng.uniform(0.24, 0.46)
        out.push(
            makeCrack(place(), {
                w0: rng.uniform(1.0, 2.0),
                w1: rng.uniform(0.5, 1.2),
                skew: rng.uniform(-1.6, 1.6),
                d0: outer ? -0.04 : 1 - depth,
                d1: outer ? depth : 1.04,
                alpha: rng.uniform(0.42, 0.64),
                light: false,
                bright: false,
            })
        )
    }
    for (let i = 0; i < Math.min(16, poisson(rng, span * DENSITY.chip)); i += 1) {
        out.push(
            makeCrack(place(), {
                w0: rng.uniform(1.6, 3.6),
                w1: rng.uniform(1.0, 2.2),
                skew: rng.uniform(-1.0, 1.0),
                d0: rng.uniform(-0.04, 0.12),
                d1: rng.uniform(0.2, 0.36),
                alpha: rng.uniform(0.28, 0.46),
                light: false,
                bright: rng.random() < 1 / 3,
            })
        )
    }
    return out
}

const crackPolygons = (
    cracks: readonly IFrameCrack[],
    horizontal: boolean,
    flip: boolean,
    width: number,
    height: number
): string => {
    const polygons: string[] = []
    for (const c of cracks) {
        const build = (wScale: number, offset: number, fill: string): string => {
            const across0 = M + c.d0 * RAIL
            const across1 = M + c.d1 * RAIL
            const w0 = c.w0 * wScale
            const w1 = c.w1 * wScale
            const pts = [
                [c.pos - w0 / 2 + offset, across0],
                [c.pos + w0 / 2 + offset, across0],
                [c.pos + w1 / 2 + c.skew + offset, across1],
                [c.pos - w1 / 2 + c.skew + offset, across1],
            ]
            const mapped = horizontal
                ? pts.map(([u, v]) => (flip ? [u, height - v] : [u, v]))
                : pts.map(([u, v]) => (flip ? [width - v, u] : [v, u]))
            return `<polygon points="${mapped.map(([x, y]) => `${f2(x)},${f2(y)}`).join(" ")}" fill="${fill}"/>`
        }
        const dark = c.bright ? "rgba(172,172,184,0.2)" : `rgba(8,9,12,${f2(c.alpha)})`
        polygons.push(build(1, 0, dark))
        if (c.light) polygons.push(build(0.45, 2.0, "rgba(186,186,198,0.14)"))
    }
    return polygons.join("")
}

export const frameCrackSvg = (
    seed: number,
    rawWidth: number = FRAME_FALLBACK_WIDTH,
    rawHeight: number = FRAME_FALLBACK_HEIGHT
): string => {
    const width = Math.max(128, Math.round(rawWidth) || FRAME_FALLBACK_WIDTH)
    const height = Math.max(128, Math.round(rawHeight) || FRAME_FALLBACK_HEIGHT)
    const hStart = M + STRAIGHT_INSET
    const hEnd = width - M - STRAIGHT_INSET
    const vStart = M + STRAIGHT_INSET
    const vEnd = height - M - 1 - STRAIGHT_INSET
    const base = makeRng(seed)
    const cracks =
        crackPolygons(edgeCracks(nextSeed(base), hStart, hEnd), true, false, width, height) +
        crackPolygons(edgeCracks(nextSeed(base), hStart, hEnd), true, true, width, height) +
        crackPolygons(edgeCracks(nextSeed(base), vStart, vEnd), false, false, width, height) +
        crackPolygons(edgeCracks(nextSeed(base), vStart, vEnd), false, true, width, height)
    return (
        `<svg xmlns="http://www.w3.org/2000/svg" width="${width}" height="${height}" ` +
        `viewBox="0 0 ${width} ${height}">` +
        `<defs><clipPath id="frameCracks"><path d="${railClipPath(width, height)}" clip-rule="evenodd"/></clipPath></defs>` +
        `<g clip-path="url(#frameCracks)">${cracks}</g>` +
        "</svg>"
    )
}

export const frameCrackUrl = (
    seed: number,
    width: number = FRAME_FALLBACK_WIDTH,
    height: number = FRAME_FALLBACK_HEIGHT
): string => `url("data:image/svg+xml,${encodeURIComponent(frameCrackSvg(seed, width, height))}")`
