import { Logo } from "@/components/ui/logo";
import { ConnectionBar } from "@/features/connection/components/connection-bar";

/** La barra in alto: marchio (largo quanto il menu) e collegamento. */
export function TopBar() {
  return (
    <header className="border-line bg-chrome flex h-12 flex-none items-center border-b">
      <div className="border-line flex h-full w-52 flex-none items-center gap-2.5 border-r px-4">
        <Logo size={28} />
        <div className="flex flex-col leading-[1.15]">
          <span className="text-sm font-semibold tracking-[-0.01em]">
            AlphaFlight
          </span>
          <span className="text-muted-foreground text-[11px]">
            Configurator
          </span>
        </div>
      </div>

      <ConnectionBar />
    </header>
  );
}
