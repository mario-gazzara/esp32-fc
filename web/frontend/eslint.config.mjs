import { defineConfig, globalIgnores } from "eslint/config";
import nextVitals from "eslint-config-next/core-web-vitals";
import nextTs from "eslint-config-next/typescript";
import boundaries from "eslint-plugin-boundaries";

/**
 * Confini tra le parti (l'equivalente di import-linter nel backend).
 *
 * Livelli, dall'alto in basso: app → shell → feature → shared.
 * - app (src/app): solo le pagine, può importare tutto quello che sta sotto.
 * - shell (src/components/shell): la cornice della pagina, fatta di feature.
 * - feature (src/features/<nome>): importa se stessa e shared. Mai un'altra
 *   feature, mai app o shell. Quello che serve a due feature va in shared.
 * - shared (components/ui, lib, hooks, types): importa solo shared.
 */
const boundariesConfig = {
  files: ["src/**/*.{ts,tsx}"],
  plugins: { boundaries },
  settings: {
    "import/resolver": { typescript: { alwaysTryTypes: true } },
    "boundaries/include": ["src/**/*"],
    // Vince il primo che corrisponde: shell sta prima di shared.
    "boundaries/elements": [
      { type: "app", pattern: "src/app", partialMatch: false },
      { type: "shell", pattern: "src/components/shell", partialMatch: false },
      {
        type: "feature",
        pattern: "src/features/*",
        capture: ["name"],
        partialMatch: false,
      },
      {
        type: "shared",
        pattern: ["src/components", "src/lib", "src/hooks", "src/types"],
        partialMatch: false,
      },
    ],
    // File singoli alla radice di src (env).
    "boundaries/files": [{ category: "root", pattern: "src/*.ts" }],
  },
  rules: {
    "boundaries/no-unknown-files": "error",
    "boundaries/dependencies": [
      "error",
      {
        default: "disallow",
        message:
          "{{ from.element.types.[0] }} non può importare da {{ to.element.types.[0] }}: i livelli vanno app → shell → feature → shared",
        policies: [
          {
            from: { element: { type: "app" } },
            allow: {
              to: [
                { element: { type: "app" } },
                { element: { type: "shell" } },
                { element: { type: "feature" } },
                { element: { type: "shared" } },
                { file: { categories: "root" } },
              ],
            },
          },
          {
            from: { element: { type: "shell" } },
            allow: {
              to: [
                { element: { type: "shell" } },
                { element: { type: "feature" } },
                { element: { type: "shared" } },
                { file: { categories: "root" } },
              ],
            },
          },
          {
            from: { element: { type: "feature" } },
            allow: {
              to: [
                {
                  element: {
                    type: "feature",
                    captured: { name: "{{ from.element.captured.name }}" },
                  },
                },
                { element: { type: "shared" } },
                { file: { categories: "root" } },
              ],
            },
          },
          {
            from: { element: { type: "shared" } },
            allow: {
              to: [
                { element: { type: "shared" } },
                { file: { categories: "root" } },
              ],
            },
          },
          {
            from: { file: { categories: "root" } },
            allow: {
              to: [
                { element: { type: "shared" } },
                { file: { categories: "root" } },
              ],
            },
          },
        ],
      },
    ],
  },
};

const eslintConfig = defineConfig([
  ...nextVitals,
  ...nextTs,
  boundariesConfig,
  globalIgnores([".next/**", "out/**", "build/**", "next-env.d.ts"]),
]);

export default eslintConfig;
