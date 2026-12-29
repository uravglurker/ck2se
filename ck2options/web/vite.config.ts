import { fileURLToPath } from "node:url"
import { defineConfig } from "vite"
import react from "@vitejs/plugin-react"
import tailwindcss from "@tailwindcss/vite"

const webRoot = fileURLToPath(new URL(".", import.meta.url))
const uiOutDir = fileURLToPath(new URL("../ui", import.meta.url))
const apiPort = process.env.CK2OPTIONS_API_PORT ?? "1066"

export default defineConfig({
    root: webRoot,
    base: "./",
    plugins: [react(), tailwindcss()],
    server: {
        port: 5173,
        strictPort: false,
        proxy: {
            "/ck2options": {
                target: `http://127.0.0.1:${apiPort}`,
                changeOrigin: false,
            },
        },
    },
    build: {
        outDir: uiOutDir,
        emptyOutDir: true,
        target: "es2022",
        rolldownOptions: {
            output: {
                charset: "ascii",
            },
        },
    },
})
