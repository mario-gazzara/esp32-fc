import type { Metadata } from "next";
import { IBM_Plex_Mono, IBM_Plex_Sans } from "next/font/google";

import { DroneSocket } from "@/components/shell/drone-socket";
import { Sidebar } from "@/components/shell/sidebar";
import { StatusBar } from "@/components/shell/status-bar";
import { TopBar } from "@/components/shell/top-bar";
import { ConsoleDock } from "@/features/console/components/console-dock";
import { APP_NAME } from "@/lib/app-info";

import "./globals.css";

// Un font da strumentazione: leggibile piccolo, cifre tutte larghe uguali.
const plexSans = IBM_Plex_Sans({
  variable: "--font-plex-sans",
  subsets: ["latin"],
  weight: ["400", "500", "600"],
});

// Per i numeri che cambiano: le cifre non ballano.
const plexMono = IBM_Plex_Mono({
  variable: "--font-plex-mono",
  subsets: ["latin"],
  weight: ["400", "500"],
});

export const metadata: Metadata = {
  title: APP_NAME,
  description: "Configurazione e debug del flight controller AlphaFlight",
};

export default function RootLayout({ children }: LayoutProps<"/">) {
  return (
    <html
      lang="it"
      className={`dark ${plexSans.variable} ${plexMono.variable} h-full antialiased`}
    >
      {/* Tutto alto quanto la finestra, senza scroll della pagina: scorrono
          solo l'interno dei pannelli e la console. */}
      <body className="flex h-full min-h-[720px] flex-col overflow-hidden">
        <DroneSocket />
        <TopBar />

        <div className="flex min-h-0 flex-1">
          <Sidebar />

          <div className="flex min-w-0 flex-1 flex-col">
            <main className="relative flex min-h-0 flex-1 flex-col gap-3 overflow-hidden p-4">
              {children}
            </main>
            <ConsoleDock />
          </div>
        </div>

        <StatusBar />
      </body>
    </html>
  );
}
