"use client";

import Link from "next/link";
import { usePathname } from "next/navigation";

import { Chip } from "@/components/ui/chip";
import { useConsoleLayout } from "@/features/console/hooks/use-console-layout";
import { consoleLayout } from "@/features/console/lib/console-layout";
import { cn } from "@/lib/utils";

// Icone a tratto disegnate per AlphaFlight (24×24, come lucide).
const ICONS = {
  dashboard: "M4 4h7v7H4zM13 4h7v4h-7zM13 11h7v9h-7zM4 14h7v6H4z",
  attitude: "M3 12a9 9 0 1 0 18 0a9 9 0 1 0-18 0M3 12h5l2-3 4 6 2-3h5",
  receiver:
    "M12 20v-8M8.5 8.5a5 5 0 0 0 0 7M15.5 8.5a5 5 0 0 1 0 7M5.5 5.5a9.5 9.5 0 0 0 0 13M18.5 5.5a9.5 9.5 0 0 1 0 13M12 9.5m-1 0a1 1 0 1 0 2 0a1 1 0 1 0-2 0",
  motors: "M12 9a3 3 0 1 0 0 6a3 3 0 1 0 0-6M12 2v4M12 18v4M2 12h4M18 12h4",
  pid: "M4 7h8M16 7h4M4 17h4M12 17h8M14 4.5v5M10 14.5v5",
  console: "M4 5h16v14H4zM7.5 9.5l3 2.5-3 2.5M13 15h4",
  firmware:
    "M7 7h10v10H7zM10 3v4M14 3v4M10 17v4M14 17v4M3 10h4M3 14h4M17 10h4M17 14h4",
} as const;

type IconName = keyof typeof ICONS;

// Una pagina per argomento, come le schede di Betaflight. Quelle "presto"
// sono qui per far vedere dove andranno: quando arrivano, diventano link.
const PAGES: { href: string; label: string; icon: IconName }[] = [
  { href: "/", label: "Dashboard", icon: "dashboard" },
  { href: "/attitude", label: "Assetto", icon: "attitude" },
  { href: "/receiver", label: "Ricevente", icon: "receiver" },
];

const SOON: { label: string; icon: IconName }[] = [
  { label: "Motori", icon: "motors" },
  { label: "PID", icon: "pid" },
];

const ITEM =
  "flex h-[34px] w-full items-center gap-2.5 rounded-md px-2.5 text-left text-[13px]";

/** Il menu a sinistra. */
export function Sidebar() {
  const pathname = usePathname();
  const { mode } = useConsoleLayout();
  const consoleShown = mode !== "closed";

  return (
    <nav
      aria-label="Sezioni"
      className="border-line bg-chrome flex w-52 flex-none flex-col gap-0.5 border-r px-2 py-3"
    >
      {PAGES.map(({ href, label, icon }) => {
        const current = pathname === href;

        return (
          <Link
            key={href}
            href={href}
            aria-current={current ? "page" : undefined}
            className={cn(
              ITEM,
              current
                ? "bg-nav-active text-accent-foreground font-medium"
                : "text-subtle hover:bg-hover"
            )}
          >
            <NavIcon name={icon} active={current} />
            {label}
          </Link>
        );
      })}

      {SOON.map(({ label, icon }) => (
        <Soon key={label} label={label} icon={icon} />
      ))}

      {/* Non è una pagina: apre e chiude la console in basso. */}
      <button
        type="button"
        aria-pressed={consoleShown}
        onClick={consoleLayout.toggle}
        className={cn(
          ITEM,
          "cursor-pointer",
          consoleShown
            ? "bg-nav-active text-accent-foreground font-medium"
            : "text-subtle hover:bg-hover"
        )}
      >
        <NavIcon name="console" active={consoleShown} />
        Console
      </button>

      <Soon label="Firmware" icon="firmware" />
    </nav>
  );
}

function Soon({ label, icon }: { label: string; icon: IconName }) {
  return (
    <span aria-disabled className={cn(ITEM, "text-muted-foreground")}>
      <NavIcon name={icon} dim />
      {label}
      <Chip variant="soon" className="ml-auto">
        presto
      </Chip>
    </span>
  );
}

type NavIconProps = { name: IconName; active?: boolean; dim?: boolean };

function NavIcon({ name, active = false, dim = false }: NavIconProps) {
  return (
    <svg
      viewBox="0 0 24 24"
      fill="none"
      stroke="currentColor"
      strokeWidth={1.8}
      strokeLinecap="round"
      strokeLinejoin="round"
      aria-hidden
      className={cn(
        "size-[18px] flex-none",
        active ? "text-amber" : dim ? "text-dim" : "text-subtle"
      )}
    >
      <path d={ICONS[name]} />
    </svg>
  );
}
