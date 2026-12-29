import type { IKoPreset } from "../types/keybind"
import { CrusaderButton } from "./crusaderui/CrusaderButton"
import { KoSelect } from "./KoSelect"

export interface IKoPresetSelectorProps {
    presets: IKoPreset[]
    selectedId: string
    onSelect: (presetId: string) => void
    onApply: () => void
    disabled: boolean
}

export const KoPresetSelector = ({ presets, selectedId, onSelect, onApply, disabled }: IKoPresetSelectorProps) => {
    const selected = presets.find(preset => preset.id === selectedId)
    const placeholder = presets.length === 0 ? "No presets" : "Select a preset..."
    return (
        <div className="ko-preset" title={selected ? selected.description : "Choose a keybinding preset"}>
            <KoSelect
                ariaLabel="Keybinding preset"
                value={selectedId}
                onChange={onSelect}
                disabled={disabled || presets.length === 0}
                placeholder={placeholder}
                options={presets.map(preset => ({ value: preset.id, label: preset.name }))}
            />
            <CrusaderButton
                size="small"
                onClick={onApply}
                disabled={disabled || selectedId === "" || !selected}
                title={selected ? selected.description : "Apply the selected preset"}
            >
                Apply preset
            </CrusaderButton>
        </div>
    )
}
