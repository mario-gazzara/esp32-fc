import Link from "next/link";

import { buttonVariants } from "@/components/ui/button";

/** Indirizzo sbagliato: lo diciamo dentro l'app, non con la pagina di Next. */
export default function NotFound() {
  return (
    <div className="flex flex-1 flex-col items-center justify-center gap-3 text-center">
      <p className="text-amber font-mono text-sm">404</p>
      <h1 className="text-foreground text-lg font-medium">
        Questa pagina non esiste
      </h1>
      <p className="text-subtle max-w-sm text-sm">
        Forse era una pagina delle versioni precedenti. Le sezioni sono nel menu
        a sinistra.
      </p>
      <Link href="/" className={buttonVariants({ variant: "outline" })}>
        Torna alla Dashboard
      </Link>
    </div>
  );
}
