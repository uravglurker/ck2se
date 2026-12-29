import { StrictMode } from "react"
import { createRoot } from "react-dom/client"
// Entry stylesheet first: it declares the cascade layer order for everything
// that follows (crusaderui.css is imported by the components below).
import "./styles.css"
import { App } from "./App"
import { loadDevShim } from "./lib/bridge"

const boot = async (): Promise<void> => {
    await loadDevShim()
    const container = document.getElementById("root")
    if (!container) throw new Error("Root element #root was not found.")
    createRoot(container).render(
        <StrictMode>
            <App />
        </StrictMode>
    )
}

void boot()
