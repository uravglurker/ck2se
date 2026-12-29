import { CrusaderIconButton } from "./crusaderui/CrusaderIconButton"
import { CrusaderInput } from "./crusaderui/CrusaderInput"
import { KoClearGlyph } from "./KoGlyphs"

export interface IKoSearchFieldProps {
    value: string
    onChange: (value: string) => void
}

export const KoSearchField = ({ value, onChange }: IKoSearchFieldProps) => (
    <div className="ko-search">
        <CrusaderInput
            type="search"
            className="w-full"
            value={value}
            placeholder="Search actions, groups or chords..."
            aria-label="Search keybindings"
            spellCheck={false}
            autoComplete="off"
            onChange={event => onChange(event.target.value)}
        >
            {value !== "" && (
                <CrusaderIconButton ariaLabel="Clear search" title="Clear search" onClick={() => onChange("")}>
                    <KoClearGlyph />
                </CrusaderIconButton>
            )}
        </CrusaderInput>
    </div>
)
