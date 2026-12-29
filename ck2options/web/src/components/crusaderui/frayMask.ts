// Per-instance torn-edge alpha mask for CrusaderPaper.
//
// Every sheet gets its own random seed, so the nicks, cuts and worn corners
// are unique to that paper instead of a fixed 9-slice asset. The seed is
// deterministic: the same seed and paper size rebuild the exact same mask.
//
// The mask is generated at the paper's real pixel size (64px corner slices +
// the live middle edge lengths), so nothing repeats along long edges: cuts and
// dips are scattered independently across the whole perimeter. It is used as
// a 9-slice `-webkit-mask-box-image` (slice 64, fill): white where the paper
// stays, transparent where the edge is torn away.

export const FRAY_FALLBACK_WIDTH = 512
export const FRAY_FALLBACK_HEIGHT = 256

const FRAY_D = 12
const FRAY_SLICE = 64
const FRAY_CD = 6.5
const FRAY_EDGE_CD = 6.2
// Expected number of deep cuts per pixel of edge length (~1 every 170px).
const FRAY_CUT_DENSITY = 1 / 170

interface IFrayRng {
    random: () => number
    uniform: (lo: number, hi: number) => number
    int: (lo: number, hi: number) => number
    pick: <T>(values: readonly T[], weights: readonly number[]) => T
}

interface IFrayCut {
    x: number
    width: number
    depth: number
    style: "sharp" | "stepped" | "crack"
}

// Small deterministic PRNG (mulberry32) so a paper seed reproduces its fray.
const makeRng = (seed: number): IFrayRng => {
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
        pick: <T>(values: readonly T[], weights: readonly number[]): T => {
            let r = random() * weights.reduce((sum, w) => sum + w, 0)
            for (let i = 0; i < values.length; i += 1) {
                r -= weights[i]
                if (r <= 0) return values[i]
            }
            return values[values.length - 1]
        },
    }
}

const nextSeed = (rng: IFrayRng): number => rng.int(0, 0xffffffff)

const f2 = (v: number): string => {
    const s = v.toFixed(2)
    return s.includes(".") ? s.replace(/0+$/, "").replace(/\.$/, "") : s
}

// Non-periodic 1D value noise sampled at n points from 0..length. The old
// 256px tile wrapped its lattice so repeats joined seamlessly; now the mask
// spans the whole edge, so wrapping only forced the first and last samples to
// correlate and is no longer wanted.
const valueNoise = (n: number, wavelength: number, rng: IFrayRng): number[] => {
    const cells = Math.max(1, Math.round((n - 1) / wavelength))
    const lat = Array.from({ length: cells + 1 }, () => rng.random())
    const out: number[] = []
    for (let s = 0; s < n; s += 1) {
        const x = n > 1 ? (s / (n - 1)) * cells : 0
        const i = Math.min(cells - 1, Math.floor(x))
        const f = x - Math.floor(x)
        const smooth = f * f * (3 - 2 * f)
        out.push(lat[i] + (lat[i + 1] - lat[i]) * smooth)
    }
    return out
}

const fbm = (n: number, rng: IFrayRng, spec: readonly (readonly [number, number])[]): number[] => {
    const out = new Array<number>(n).fill(0)
    for (const [wavelength, amp] of spec) {
        const v = valueNoise(n, wavelength, rng)
        for (let i = 0; i < n; i += 1) out[i] += amp * v[i]
    }
    const lo = Math.min(...out)
    const hi = Math.max(...out)
    const span = hi - lo || 1
    return out.map(v => (v - lo) / span)
}

const poisson = (rng: IFrayRng, mean: number): number => {
    const limit = Math.exp(-mean)
    let k = 0
    let p = 1
    do {
        k += 1
        p *= rng.random()
    } while (p > limit)
    return k - 1
}

const buildCuts = (rng: IFrayRng, length: number, maxDepth: number): IFrayCut[] => {
    const cuts: IFrayCut[] = []
    if (length < 12) return cuts
    const count = Math.min(10, poisson(rng, length * FRAY_CUT_DENSITY))
    const pad = Math.min(4, length * 0.12)
    for (let k = 0; k < count; k += 1) {
        for (let attempt = 0; attempt < 10; attempt += 1) {
            const style = rng.pick(["sharp", "stepped", "crack"] as const, [0.55, 0.33, 0.12])
            const width =
                style === "crack"
                    ? rng.uniform(1.6, 2.8)
                    : style === "stepped"
                      ? rng.uniform(5, 14)
                      : rng.uniform(4, 12)
            const low = pad
            const high = length - pad - width
            if (high <= low) continue
            const x = rng.uniform(low, high)
            const overlaps = cuts.some(cut => x < cut.x + cut.width + 2 && x + width + 2 > cut.x)
            if (overlaps) continue
            const depth = rng.uniform(maxDepth * 0.45, maxDepth)
            cuts.push({ x, width, depth, style })
            break
        }
    }
    return cuts.sort((a, b) => a.x - b.x)
}

// Builds the torn contour of one straight run: shallow value-noise fringe plus
// randomly placed deep cuts (sharp teeth, stepped chips, narrow cracks).
// Returns [distance along the edge, depth into the paper] vertices.
const raggedEdge = (seed: number, length: number, maxCutDepth: number): number[][] => {
    const rng = makeRng(seed)
    const n = length + 1
    const h = fbm(n, rng, [
        [9, 1.0],
        [5, 0.7],
        [3, 0.5],
    ])
    const f = fbm(n, rng, [
        [64, 1.0],
        [32, 0.7],
        [16, 0.55],
        [8, 0.4],
    ])
    const g = fbm(n, rng, [
        [12, 1.0],
        [6, 0.6],
    ])
    const base: number[] = []
    for (let i = 0; i < n; i += 1) {
        const v = f[i] * 0.7 + g[i] * 0.3
        const teeth = Math.max(0, (v - 0.62) * 8.5)
        let d = 0.45 + 0.75 * h[i] + teeth
        if (rng.random() < 0.025) d += rng.uniform(0.8, 2.2)
        base.push(Math.min(FRAY_D, d))
    }
    const baseAt = (s: number): number => {
        const clamped = Math.max(0, Math.min(length, s))
        const lo = Math.floor(clamped)
        const hi = Math.min(length, lo + 1)
        const t = clamped - lo
        return base[lo] + (base[hi] - base[lo]) * t
    }
    const cuts = buildCuts(rng, length, maxCutDepth)
    const insideCut = (s: number): boolean => cuts.some(cut => s > cut.x && s < cut.x + cut.width)
    const points: number[][] = []
    for (let s = 0; s <= length; s += 1) {
        if (!insideCut(s)) points.push([s, base[s]])
    }
    for (const cut of cuts) {
        const dStart = baseAt(cut.x)
        const dEnd = baseAt(cut.x + cut.width)
        const { x, width, depth, style } = cut
        if (style === "crack") {
            points.push([x, dStart], [x + width * 0.5, depth], [x + width, dEnd])
            continue
        }
        const p = rng.uniform(0.18, 0.82)
        if (style === "stepped") {
            const d0 = rng.uniform(1.2, depth * 0.55)
            const lower = depth * rng.uniform(0.4, 0.75)
            points.push(
                [x, dStart],
                [x + width * p * 0.5, d0],
                [x + width * p, depth],
                [x + width * (p + 0.22), lower],
                [x + width, dEnd]
            )
        } else {
            points.push([x, dStart], [x + width * p, depth], [x + width, dEnd])
        }
    }
    points.sort((a, b) => a[0] - b[0])
    const merged: number[][] = []
    for (const point of points) {
        const last = merged[merged.length - 1]
        if (last && Math.abs(last[0] - point[0]) < 1e-6) {
            if (point[1] > last[1]) last[1] = point[1]
        } else {
            merged.push(point)
        }
    }
    return merged
}

// worn corner: ragged quarter-round blob eroding the sharp paper corner
const cornerRounding = (seed: number): number[][] => {
    const rng = makeRng(seed)
    const r = rng.uniform(4.2, 5.8)
    const n = 6
    const pts: number[][] = []
    for (let i = 0; i <= n; i += 1) {
        const th = (Math.PI / 2) * (i / n)
        const rr = r * rng.uniform(0.82, 1.18)
        pts.push([rr * Math.cos(th), rr * Math.sin(th)])
    }
    return pts
}

const horizontalHole = (pts: readonly number[][], bottom: boolean, height: number): string => {
    const closeY = bottom ? height : 0
    let d = `M ${f2(FRAY_SLICE)} ${f2(closeY)}`
    for (const [s, depth] of pts) {
        d += ` L ${f2(FRAY_SLICE + s)} ${f2(bottom ? height - depth : depth)}`
    }
    d += ` L ${f2(FRAY_SLICE + pts[pts.length - 1][0])} ${f2(closeY)} Z`
    return d
}

const verticalHole = (pts: readonly number[][], right: boolean, width: number): string => {
    const closeX = right ? width : 0
    let d = `M ${f2(closeX)} ${f2(FRAY_SLICE)}`
    for (const [s, depth] of pts) {
        d += ` L ${f2(right ? width - depth : depth)} ${f2(FRAY_SLICE + s)}`
    }
    d += ` L ${f2(closeX)} ${f2(FRAY_SLICE + pts[pts.length - 1][0])} Z`
    return d
}

const cornerHoles = (seed: number, name: string, width: number, height: number): string => {
    const rng = makeRng(seed)
    const top = raggedEdge(nextSeed(rng), FRAY_SLICE, FRAY_CD)
    const side = raggedEdge(nextSeed(rng), FRAY_SLICE, FRAY_CD)
    const p1 = `M 0 0 ${top.map(([s, d]) => `L ${f2(s)} ${f2(d)}`).join(" ")} L ${f2(top[top.length - 1][0])} 0 Z`
    const p2 = `M 0 0 ${side.map(([s, d]) => `L ${f2(d)} ${f2(s)}`).join(" ")} L 0 ${f2(side[side.length - 1][0])} Z`
    const arc = cornerRounding(nextSeed(rng))
    const p3 = `M 0 0 ${arc.map(([x, y]) => `L ${f2(x)} ${f2(y)}`).join(" ")} Z`
    const transform = {
        tl: "",
        tr: ` transform="translate(${width} 0) scale(-1 1)"`,
        bl: ` transform="translate(0 ${height}) scale(1 -1)"`,
        br: ` transform="translate(${width} ${height}) scale(-1 -1)"`,
    }[name]
    return (
        `<g${transform}>` +
        `<path fill="#000" d="${p1}"/>` +
        `<path fill="#000" d="${p2}"/>` +
        `<path fill="#000" d="${p3}"/>` +
        "</g>"
    )
}

export const frayMaskSvg = (
    seed: number,
    rawWidth: number = FRAY_FALLBACK_WIDTH,
    rawHeight: number = FRAY_FALLBACK_HEIGHT
): string => {
    const width = Math.max(FRAY_SLICE * 2, Math.round(rawWidth) || FRAY_FALLBACK_WIDTH)
    const height = Math.max(FRAY_SLICE * 2, Math.round(rawHeight) || FRAY_FALLBACK_HEIGHT)
    const middleW = width - FRAY_SLICE * 2
    const middleH = height - FRAY_SLICE * 2
    const base = makeRng(seed)
    const holes = [
        `<path d="${horizontalHole(raggedEdge(nextSeed(base), middleW, FRAY_EDGE_CD), false, height)}"/>`,
        `<path d="${horizontalHole(raggedEdge(nextSeed(base), middleW, FRAY_EDGE_CD), true, height)}"/>`,
        `<path d="${verticalHole(raggedEdge(nextSeed(base), middleH, FRAY_EDGE_CD), false, width)}"/>`,
        `<path d="${verticalHole(raggedEdge(nextSeed(base), middleH, FRAY_EDGE_CD), true, width)}"/>`,
        ...["tl", "tr", "bl", "br"].map(name => cornerHoles(nextSeed(base), name, width, height)),
    ]
    return (
        `<svg xmlns="http://www.w3.org/2000/svg" width="${width}" height="${height}" ` +
        `viewBox="0 0 ${width} ${height}">` +
        `<defs><mask id="fray" maskUnits="userSpaceOnUse" x="0" y="0" width="${width}" height="${height}">` +
        `<rect width="${width}" height="${height}" fill="#fff"/>` +
        `<g fill="#000">${holes.join("")}</g>` +
        "</mask></defs>" +
        `<rect width="${width}" height="${height}" fill="#fff" mask="url(#fray)"/>` +
        "</svg>"
    )
}

export const frayMaskUrl = (
    seed: number,
    width: number = FRAY_FALLBACK_WIDTH,
    height: number = FRAY_FALLBACK_HEIGHT
): string => `url("data:image/svg+xml,${encodeURIComponent(frayMaskSvg(seed, width, height))}")`
