import "./src/env";
import type { NextConfig } from "next";

const nextConfig: NextConfig = {
  // Pagine che non esistono più: chi ha ancora la scheda aperta (o un
  // segnalibro) finisce dove sono andati a stare i loro contenuti.
  async redirects() {
    return [
      { source: "/console", destination: "/", permanent: false },
      { source: "/setup", destination: "/attitude", permanent: false },
    ];
  },
  turbopack: {
    rules: {
      // Tailwind CSS v4 passa dal suo loader per Turbopack (niente PostCSS).
      "*.css": {
        loaders: ["@tailwindcss/turbopack"],
      },
    },
  },
};

export default nextConfig;
