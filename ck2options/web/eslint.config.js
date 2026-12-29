import js from "@eslint/js"
import globals from "globals"
import reactHooks from "eslint-plugin-react-hooks"
import reactRefresh from "eslint-plugin-react-refresh"
import tseslint from "typescript-eslint"
import { defineConfig, globalIgnores } from "eslint/config"

export default defineConfig([
    globalIgnores(["../ui", "node_modules", "dist"]),
    {
        files: ["**/*.{ts,tsx}"],
        extends: [
            js.configs.recommended,
            tseslint.configs.recommended,
            reactHooks.configs.flat.recommended,
            reactRefresh.configs.vite,
        ],
        languageOptions: {
            ecmaVersion: 2022,
            globals: globals.browser,
        },
        rules: {
            indent: "off",
            quotes: ["error", "double", "avoid-escape"],
            semi: ["error", "never"],
            "prefer-arrow-callback": "error",
            "func-style": ["error", "expression"],
            "no-restricted-syntax": [
                "error",
                {
                    selector: "ClassDeclaration",
                    message: "Classes are not allowed; use arrow functions and plain objects.",
                },
                {
                    selector: "ClassExpression",
                    message: "Classes are not allowed; use arrow functions and plain objects.",
                },
                {
                    selector: "FunctionDeclaration",
                    message: "Arrow functions only.",
                },
                {
                    selector: "FunctionExpression",
                    message: "Arrow functions only.",
                },
            ],
            "react-refresh/only-export-components": "off",
            "react-hooks/set-state-in-effect": "off",
            "@typescript-eslint/no-empty-object-type": "off",
            "@typescript-eslint/no-unused-vars": "off",
            "@typescript-eslint/no-explicit-any": "error",
        },
    },
])
