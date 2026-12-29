import { useState } from "react"

export interface IKoSelectOption {
    value: string
    label: string
}

export interface IKoSelectProps {
    value: string
    options: IKoSelectOption[]
    onChange: (value: string) => void
    ariaLabel: string
    placeholder?: string
    disabled?: boolean
}

export const KoSelect = ({ value, options, onChange, ariaLabel, placeholder, disabled = false }: IKoSelectProps) => {
    const [open, setOpen] = useState(false)
    const selected = options.find(option => option.value === value)
    const label = selected ? selected.label : (placeholder ?? "")
    const isDisabled = disabled || options.length === 0
    const isOpen = open && !isDisabled

    const choose = (next: string): void => {
        setOpen(false)
        if (next !== value) onChange(next)
    }

    return (
        <div
            className="ko-select"
            onKeyDown={event => {
                if (event.key === "Escape" && isOpen) {
                    event.stopPropagation()
                    setOpen(false)
                }
            }}
        >
            <button
                type="button"
                className="crusader-button crusader-button-small ko-select-trigger"
                aria-label={ariaLabel}
                aria-haspopup="listbox"
                aria-expanded={isOpen}
                disabled={isDisabled}
                onClick={() => {
                    if (!isDisabled) setOpen(current => !current)
                }}
            >
                <span className={selected ? "ko-select-label" : "ko-select-label ko-select-placeholder"}>{label}</span>
                <span className="ko-select-caret" aria-hidden="true" />
            </button>
            {isOpen && (
                <>
                    <div className="ko-select-backdrop" onClick={() => setOpen(false)} />
                    <div className="ko-select-menu" role="listbox" aria-label={ariaLabel}>
                        {placeholder !== undefined && (
                            <button
                                type="button"
                                role="option"
                                aria-selected={value === ""}
                                className={
                                    value === "" ? "ko-select-option ko-select-option-selected" : "ko-select-option"
                                }
                                onClick={() => choose("")}
                            >
                                {placeholder}
                            </button>
                        )}
                        {options.map(option => (
                            <button
                                key={option.value}
                                type="button"
                                role="option"
                                aria-selected={option.value === value}
                                className={
                                    option.value === value
                                        ? "ko-select-option ko-select-option-selected"
                                        : "ko-select-option"
                                }
                                onClick={() => choose(option.value)}
                            >
                                {option.label}
                            </button>
                        ))}
                    </div>
                </>
            )}
        </div>
    )
}
