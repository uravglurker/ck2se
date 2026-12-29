import { formatKeyCapLabel, splitChordTokens } from "../lib/chord"

export interface IKoChordChipsProps {
    chord: string
    tone?: "default" | "conflict" | "modified"
    unboundLabel?: string
}

export const KoChordChips = ({ chord, tone = "default", unboundLabel = "Unbound" }: IKoChordChipsProps) => {
    const tokens = splitChordTokens(chord)
    if (tokens.length === 0) {
        return <span className={`ko-chord ko-chord-${tone} ko-unbound`}>{unboundLabel}</span>
    }
    return (
        <span className={`ko-chord ko-chord-${tone}`}>
            {tokens.map((token, index) => (
                <kbd
                    key={`${token}-${index}`}
                    className={index === tokens.length - 1 ? "ko-keycap ko-keycap-key" : "ko-keycap ko-keycap-mod"}
                >
                    {formatKeyCapLabel(token)}
                </kbd>
            ))}
        </span>
    )
}
