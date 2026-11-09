import { cva, type VariantProps } from "class-variance-authority";

import { cn } from "@/lib/utils";

const chipVariants = cva(
  "inline-flex h-[18px] flex-none items-center rounded px-[7px] text-[11px] whitespace-nowrap",
  {
    variants: {
      variant: {
        // Un'etichetta neutra: protocollo, "CRSF", "16 canali".
        outline: "border border-line-strong font-mono text-subtle",
        // Un dato vivo: "IMU 100 Hz".
        data: "bg-data-bg font-mono text-data-soft",
        // Qualcosa che manca o aspetta: "In attesa".
        warn: "border border-warn-line text-warn",
        // Una funzione che non c'è ancora.
        soon: "bg-tag text-muted-foreground",
      },
    },
    defaultVariants: { variant: "outline" },
  }
);

function Chip({
  className,
  variant,
  ...props
}: React.ComponentProps<"span"> & VariantProps<typeof chipVariants>) {
  return (
    <span className={cn(chipVariants({ variant }), className)} {...props} />
  );
}

export { Chip };
