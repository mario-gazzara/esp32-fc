import { Button as ButtonPrimitive } from "@base-ui/react/button";
import { cva, type VariantProps } from "class-variance-authority";
import { cn } from "cn";

// Le varianti di AlphaFlight: ambra piena per l'azione principale (Connetti),
// bordo neutro per il resto, bordo ambra per le azioni sui dati del drone.
const buttonVariants = cva(
  "inline-flex shrink-0 cursor-pointer items-center justify-center gap-1.5 rounded-md border border-transparent whitespace-nowrap transition-colors outline-none select-none disabled:cursor-default disabled:opacity-40 [&_svg]:pointer-events-none [&_svg]:shrink-0 [&_svg:not([class*='size-'])]:size-3.5",
  {
    variants: {
      variant: {
        default:
          "bg-primary font-semibold text-primary-foreground hover:not-disabled:bg-[#ffb547]",
        outline:
          "border-tick bg-transparent font-semibold text-foreground hover:not-disabled:bg-hover",
        quiet:
          "border-line-strong bg-transparent text-subtle hover:not-disabled:bg-hover",
        warn: "border-warn-line bg-transparent text-warn hover:not-disabled:bg-[#1d1608]",
        ghost:
          "bg-transparent text-subtle hover:not-disabled:bg-hover hover:not-disabled:text-foreground",
      },
      size: {
        default: "h-[30px] px-4 text-[13px]",
        sm: "h-[26px] px-2.5 text-xs",
        lg: "h-[34px] px-[18px] text-[13px]",
        icon: "size-[30px]",
        "icon-sm": "size-7",
      },
    },
    defaultVariants: {
      variant: "default",
      size: "default",
    },
  }
);

function Button({
  className,
  variant = "default",
  size = "default",
  ...props
}: ButtonPrimitive.Props & VariantProps<typeof buttonVariants>) {
  return (
    <ButtonPrimitive
      data-slot="button"
      className={cn(buttonVariants({ variant, size, className }))}
      {...props}
    />
  );
}

export { Button, buttonVariants };
