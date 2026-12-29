import { KoCrusaderDemo } from "./components/KoCrusaderDemo"
import { KoKeybindingsPanel } from "./components/KoKeybindingsPanel"

const wantsDemo = (): boolean => new URLSearchParams(window.location.search).has("demo")

export const App = () => (wantsDemo() ? <KoCrusaderDemo /> : <KoKeybindingsPanel />)
