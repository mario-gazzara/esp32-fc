import { ChevronDown } from "lucide-react";

import { cn } from "@/lib/utils";

/**
 * Il <select> del browser con la freccia disegnata da noi: quella di sistema
 * cambia da un browser all'altro e stona sul fondo scuro.
 */
function NativeSelect({
  className,
  wrapperClassName,
  ...props
}: React.ComponentProps<"select"> & { wrapperClassName?: string }) {
  return (
    <span className={cn("relative flex items-center", wrapperClassName)}>
      <select
        data-slot="native-select"
        className={cn(
          "h-[30px] w-full appearance-none rounded-md border border-line-strong bg-background pr-7 pl-2.5 font-mono text-xs text-foreground outline-none disabled:opacity-55",
          className
        )}
        {...props}
      />
      <ChevronDown
        aria-hidden
        className="pointer-events-none absolute right-2.5 size-3 text-muted-foreground"
        strokeWidth={2.2}
      />
    </span>
  );
}

export { NativeSelect };
