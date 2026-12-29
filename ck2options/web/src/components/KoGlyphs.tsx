// Inline glyphs painted inside CrusaderIconButton (24x24 beveled frame).
// Kept as tiny ASCII SVG paths so the panel needs no new art asset; colour
// comes from CSS (currentColor) and follows the button's state filters.

export const KoResetGlyph = () => (
    <svg
        className="ko-icon-glyph ko-icon-glyph-gold"
        viewBox="0 0 24 24"
        width="16"
        height="16"
        aria-hidden="true"
        focusable="false"
    >
        <g fill="none" stroke="currentColor" strokeWidth="2.3" strokeLinecap="square" strokeLinejoin="miter">
            <polyline points="4.6 6.2 4.6 10.6 9 10.6" />
            <path d="M6.2 15.2a7.4 7.4 0 1 0 1.7-8.2L4.6 10.6" />
        </g>
    </svg>
)

export const KoClearGlyph = () => (
    <svg className="ko-icon-glyph" viewBox="0 0 24 24" width="14" height="14" aria-hidden="true" focusable="false">
        <path d="M7 7 17 17 M17 7 7 17" fill="none" stroke="currentColor" strokeWidth="2.4" strokeLinecap="square" />
    </svg>
)
