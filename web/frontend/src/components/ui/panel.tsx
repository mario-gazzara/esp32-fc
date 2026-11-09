import { cn } from "@/lib/utils";

/** Un riquadro della pagina: bordo, fondo del pannello, intestazione da 40px. */
function Panel({ className, ...props }: React.ComponentProps<"section">) {
  return (
    <section
      data-slot="panel"
      className={cn(
        "flex min-h-0 min-w-0 flex-col overflow-hidden rounded-lg border border-line bg-panel",
        className
      )}
      {...props}
    />
  );
}

function PanelHeader({ className, ...props }: React.ComponentProps<"div">) {
  return (
    <div
      data-slot="panel-header"
      className={cn(
        "flex h-10 flex-none items-center gap-2.5 border-b border-line px-3",
        className
      )}
      {...props}
    />
  );
}

function PanelTitle({ className, ...props }: React.ComponentProps<"h2">) {
  return (
    <h2
      data-slot="panel-title"
      className={cn("text-[13px] font-semibold", className)}
      {...props}
    />
  );
}

/** Spinge quello che segue in fondo a destra dell'intestazione. */
function PanelSpacer() {
  return <div aria-hidden className="flex-1" />;
}

/** Il titolo della pagina, sopra i pannelli. */
function PageTitle({ className, ...props }: React.ComponentProps<"h1">) {
  return (
    <h1
      className={cn("text-xl font-semibold tracking-[-0.01em]", className)}
      {...props}
    />
  );
}

export { PageTitle, Panel, PanelHeader, PanelSpacer, PanelTitle };
