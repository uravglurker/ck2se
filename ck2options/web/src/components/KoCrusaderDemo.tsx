import type { ReactNode } from "react"
import { CrusaderButton } from "./crusaderui/CrusaderButton"
import { CrusaderDivider } from "./crusaderui/CrusaderDivider"
import { CrusaderIconButton } from "./crusaderui/CrusaderIconButton"
import { CrusaderInput } from "./crusaderui/CrusaderInput"
import { CrusaderList } from "./crusaderui/CrusaderList"
import { CrusaderPaper } from "./crusaderui/CrusaderPaper"
import { CrusaderSlate } from "./crusaderui/CrusaderSlate"

const STAT_ROWS: Array<[string, string]> = [
    ["Diplomacy", "5 (5)"],
    ["Martial", "5 (5)"],
    ["Stewardship", "5 (4)"],
    ["Intrigue", "5 (6)"],
    ["Learning", "5 (5)"],
]

const BODY = "text-[15px] leading-[1.55]"

const SLATE_BODY = `${BODY} text-crusader-slate-text`

const HEADLINE = "m-0 text-[23px] leading-[1.2] font-bold tracking-[0.01em]"

const PAPER_ROW = "flex items-center justify-between px-[10px] py-[2px] text-[15px] leading-[1.4] font-semibold"

const Section = ({ kicker, children }: { kicker: string; children: ReactNode }) => (
    <div>
        <div className="mb-[10px] text-[11px] tracking-[0.14em] text-crusader-ink-soft uppercase">{kicker}</div>
        {children}
    </div>
)

export const KoCrusaderDemo = () => (
    <div className="crusader-demo-backdrop box-border h-screen overflow-auto px-5 pt-11 pb-[72px] font-crusader text-crusader-ink">
        <div className="mx-auto flex max-w-[760px] flex-col gap-[30px]">
            <CrusaderSlate frame>
                <CrusaderSlate background="brick" className="mx-[-3px] mt-[-5px] h-[46px]" />
                <CrusaderDivider className="mx-[-3px]" />
                <div className="px-[14px] pt-5 pb-4 text-center">
                    <div className="mb-1 text-[11px] tracking-[0.22em] text-[#aeb7c4] uppercase">
                        Est. 1066 &middot; Pixels guaranteed
                    </div>
                    <h1 className="m-0 mb-[2px] text-[46px] leading-[1.05] font-bold tracking-[0.015em] text-[#f4f5f8] [text-shadow:0_2px_2px_rgba(0,0,0,0.55)]">
                        Crusader UI
                    </h1>
                    <p className="m-0 mb-3 text-[19px] text-[#d9dde6] italic">Unapologetically eclectic.</p>
                    <p className="mx-auto mt-0 mb-[18px] max-w-[520px] text-[15px] leading-[1.55] text-crusader-slate-text opacity-[0.92]">
                        A component kit for interfaces that feel looted from a 2012 grand strategy game, because we
                        reverse-engineered its textures, one DDS file at a time.
                    </p>
                    <div className="flex flex-wrap justify-center gap-[14px]">
                        <CrusaderButton>Get the Kit</CrusaderButton>
                        <CrusaderButton>Admire the Grime</CrusaderButton>
                    </div>
                </div>
            </CrusaderSlate>

            <Section kicker="Chapter I &mdash; The Parchment">
                <CrusaderSlate frame patina background="smooth" className="p-5">
                    <CrusaderPaper lining="aged" patina frayed className="m-6">
                        <h2 className={`${HEADLINE} mb-2`}>
                            Experience 1066 with authentic procedural grime and patina
                        </h2>
                        <p className={`m-0 ${BODY}`}>
                            Every button, slate and slab of parchment is grown from seeded SVG turbulence and calibrated
                            against the original game pixels. No bitmaps were shipped. No mercy was shown to the noise
                            filters.
                        </p>
                    </CrusaderPaper>
                    <CrusaderPaper lining="aged" patina frayed className="m-6">
                        <h2 className={`${HEADLINE} mb-2`}>
                            Paper so authentically dirty you don&rsquo;t want to touch it
                        </h2>
                        <p className={`mt-0 mb-[10px] ${BODY}`}>
                            Our parchment carries fractal-noise aging, a worn embossed lining, margin patina and frayed
                            edges torn by a per-sheet PRNG seed, so no two pieces of paper get the same nicks and cuts.
                        </p>
                        <p className={`m-0 font-bold ${BODY}`}>
                            Includes: margin grime, corner smudges, torn edges, and questionable hygiene.
                        </p>
                    </CrusaderPaper>
                </CrusaderSlate>
            </Section>

            <Section kicker="Chapter II &mdash; The Parchment">
                <CrusaderPaper lining="aged" patina frayed className="mx-7 my-6">
                    <h2 className={`${HEADLINE} mb-2`}>
                        Paper so authentically dirty you don&rsquo;t want to touch it
                    </h2>
                    <p className={`mt-0 mb-[10px] ${BODY}`}>
                        Our parchment carries fractal-noise aging, a worn embossed lining, margin patina and frayed
                        edges torn by a per-sheet PRNG seed &mdash; every sheet gets its own nicks, cuts and worn
                        corners, like a trusted medieval plague with a fresh strain each load.
                    </p>
                    <p className={`m-0 font-bold ${BODY}`}>
                        Includes: margin grime, corner smudges, torn edges, and questionable hygiene.
                    </p>
                </CrusaderPaper>
            </Section>

            <Section kicker="Chapter III &mdash; The Stone">
                <CrusaderSlate frame patina className="px-[26px] py-6">
                    <h2 className={`${HEADLINE} mb-2 text-crusader-slate-bright`}>
                        Cracked stone borders, included at no extra charge
                    </h2>
                    <p className={`mt-0 mb-[10px] ${SLATE_BODY}`}>
                        Frames with properly scooped quarter-round corners, brick laid in a running bond so orderly
                        it&rsquo;s downright suspicious, and a divider that &mdash; unlike your vassals &mdash; actually
                        lines up.
                    </p>
                    <CrusaderDivider className="mx-[-3px] my-4" />
                    <p className="m-0 text-[14px] leading-[1.55] text-crusader-slate-text opacity-[0.85]">
                        Every rail profile was measured from the game texture, and every frame now grows its own cracks.
                        The grime wash is optional; the smugness is not.
                    </p>
                </CrusaderSlate>
            </Section>

            <Section kicker="Chapter IV &mdash; The Small Blue Buttons">
                <CrusaderSlate frame patina className="p-5">
                    <CrusaderDivider className="mx-[-3px] mt-[-5px] mb-4" />
                    <div className="px-3 pb-1 text-center">
                        <h2 className={`${HEADLINE} mb-2 text-crusader-slate-bright`}>Tight curves, tiny wallpaper</h2>
                        <p className="mx-auto mt-0 mb-4 max-w-[540px] text-[15px] leading-[1.55] text-crusader-slate-text">
                            The standard 164x30 button: same blue as its big brother, with tighter pointed ends and a
                            nineteen-pixel damask wallpaper repeating across the field. Wider labels just tile another
                            strip of wallpaper.
                        </p>
                        <div className="flex flex-wrap items-center justify-center gap-3">
                            <CrusaderButton size="small">Cancel</CrusaderButton>
                            <CrusaderButton size="small">Finish</CrusaderButton>
                            <CrusaderButton size="small" disabled>
                                Disabled
                            </CrusaderButton>
                            <CrusaderButton size="small">Accept the Consequences</CrusaderButton>
                        </div>
                    </div>
                </CrusaderSlate>
            </Section>

            <Section kicker="Chapter V &mdash; The Paperwork">
                <CrusaderPaper lining="aged" patina frayed className="mx-7 my-6">
                    <h2 className={`${HEADLINE} mb-2`}>Little panels, alternating shades, worn borders</h2>
                    <p className={`mt-0 mb-[10px] ${BODY}`}>
                        Paper rows with a three-pixel stitched border that has been rubbed thin in all the right places.
                        Alternate the light and dark shades and you have a ledger column fit for a court.
                    </p>
                    <CrusaderList lining="normal" className="mb-[22px]">
                        {STAT_ROWS.map(([label, value]) => (
                            <div key={label} className={PAPER_ROW}>
                                <span>{label}:</span>
                                <span>{value}</span>
                            </div>
                        ))}
                    </CrusaderList>
                    <h2 className={`${HEADLINE} mb-2`}>The input box</h2>
                    <p className={`mt-0 mb-[10px] ${BODY}`}>
                        Dark olive parchment set into a worn grey bevel, crisp white lettering, and a little beveled
                        icon button docked in the corner. Type a name; roll the die when the muse is out.
                    </p>
                    <div className="grid grid-cols-[repeat(auto-fit,minmax(210px,1fr))] gap-3">
                        <div className="block text-[14px] font-bold">
                            First Name
                            <CrusaderInput defaultValue="Raoul" aria-label="First name" className="mt-[6px] w-full">
                                <CrusaderIconButton ariaLabel="Randomize first name" title="Randomize">
                                    <span className="crusader-icon-dice" aria-hidden="true" />
                                </CrusaderIconButton>
                            </CrusaderInput>
                        </div>
                        <div className="block text-[14px] font-bold">
                            Dynasty
                            <CrusaderInput
                                defaultValue="de Sancerre"
                                aria-label="Dynasty"
                                className="mt-[6px] w-full"
                            />
                        </div>
                    </div>
                </CrusaderPaper>
            </Section>

            <Section kicker="Chapter VI &mdash; The Testimony">
                <CrusaderPaper lining="aged" patina frayed className="mx-[26px] my-[22px]">
                    <p className="mt-0 mb-[10px] text-[19px] leading-[1.45] italic">
                        &ldquo;I only came for the keybindings menu. Then the patina moved me to tears in front of my
                        entire court.&rdquo;
                    </p>
                    <div className="text-[12px] tracking-[0.04em]">
                        &mdash; Bertram of the Scriptorium, Court Chronicler, sometime around 1066
                    </div>
                </CrusaderPaper>
            </Section>

            <CrusaderSlate frame>
                <CrusaderDivider className="mx-[-3px] mt-[-6px] mb-[18px]" />
                <div className="px-3 pb-2 text-center">
                    <h2 className={`${HEADLINE} mb-[10px] text-crusader-slate-bright`}>
                        Ready to make your vassals jealous?
                    </h2>
                    <p className="mx-auto mt-0 mb-[18px] max-w-[520px] text-[15px] leading-[1.55] text-crusader-slate-text opacity-90">
                        Ship interfaces with actual texture. Bring your own layout; we&rsquo;ll bring the grime, the
                        patina and the cracked stone rails.
                    </p>
                    <div className="flex flex-wrap justify-center gap-[14px]">
                        <CrusaderButton>Join the Crusade</CrusaderButton>
                        <CrusaderButton>Flee to the Scriptorium</CrusaderButton>
                    </div>
                </div>
            </CrusaderSlate>

            <div className="text-center text-[12px] leading-[1.6] text-crusader-ink-soft opacity-[0.85]">
                Crusader UI &mdash; no external fonts, no network requests, no parchment left clean.
            </div>
        </div>
    </div>
)
