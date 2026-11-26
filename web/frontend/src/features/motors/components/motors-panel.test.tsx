import { act, render, screen, within } from "@testing-library/react";
import userEvent from "@testing-library/user-event";

import { ApiError } from "@/lib/api/client";
import { droneStore } from "@/lib/drone/drone-store";
import { droneEventSchema } from "@/lib/drone/events";

import { motorsService } from "../services/motors.service";
import { MotorsPanel } from "./motors-panel";

vi.mock("../services/motors.service", () => ({
  motorsService: { setDirection: vi.fn() },
}));

async function nextFrame() {
  await act(() => new Promise((resolve) => setTimeout(resolve, 30)));
}

function connect() {
  act(() => {
    droneStore.setSocket("open");
    droneStore.dispatch(
      droneEventSchema.parse({
        type: "link",
        mode: "binary",
        port: "/dev/cu.usbserial-0001",
        firmware: { protocol_version: 1, name: "alphaflight-fc" },
        error: null,
      })
    );
  });
}

describe("MotorsPanel", () => {
  afterEach(() => {
    vi.clearAllMocks();
    act(() => droneStore.setSocket("closed"));
  });

  it("senza drone i pulsanti sono spenti", () => {
    render(<MotorsPanel />);

    const m2 = screen.getByRole("group", { name: "M2" });
    expect(
      within(m2).getByRole("button", { name: "Invertito" })
    ).toBeDisabled();
  });

  it("manda il verso del motore scelto (M2 = 1)", async () => {
    vi.mocked(motorsService.setDirection).mockResolvedValue({
      motor: 1,
      reversed: true,
    });
    render(<MotorsPanel />);
    connect();
    await nextFrame();

    const m2 = screen.getByRole("group", { name: "M2" });
    await userEvent.click(
      within(m2).getByRole("button", { name: "Invertito" })
    );
    await nextFrame();

    expect(motorsService.setDirection).toHaveBeenCalledWith(1, true);
    expect(within(m2).getByText("Inviato: invertito.")).toBeInTheDocument();
  });

  it("mostra l'errore del backend", async () => {
    vi.mocked(motorsService.setDirection).mockRejectedValue(
      new ApiError(409, "link_error", "Il drone non è collegato")
    );
    render(<MotorsPanel />);
    connect();
    await nextFrame();

    const m3 = screen.getByRole("group", { name: "M3" });
    await userEvent.click(within(m3).getByRole("button", { name: "Normale" }));
    await nextFrame();

    expect(within(m3).getByRole("alert")).toHaveTextContent(
      "Il drone non è collegato"
    );
  });
});
