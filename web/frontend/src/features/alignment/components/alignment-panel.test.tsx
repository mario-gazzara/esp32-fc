import { act, render, screen } from "@testing-library/react";
import userEvent from "@testing-library/user-event";

import { ApiError } from "@/lib/api/client";
import { CONFIG } from "@/lib/drone/__fixtures__/events";
import { DEFAULT_CHANNEL_MAP } from "@/lib/drone/channel-map";
import { droneStore } from "@/lib/drone/drone-store";
import { droneEventSchema } from "@/lib/drone/events";

import { alignmentService } from "../services/alignment.service";
import { AlignmentPanel } from "./alignment-panel";

vi.mock("../services/alignment.service", () => ({
  alignmentService: { set: vi.fn() },
}));

async function nextFrame() {
  await act(() => new Promise((resolve) => setTimeout(resolve, 30)));
}

function connect(alignment: number) {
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
    droneStore.dispatch({
      type: "config",
      alignment,
      deadband: 0,
      yaw_deadband: 0,
      channel_map: DEFAULT_CHANNEL_MAP,
      tuning: CONFIG.tuning,
    });
  });
}

describe("AlignmentPanel", () => {
  afterEach(() => {
    vi.clearAllMocks();
    act(() => droneStore.setSocket("closed"));
  });

  it("mostra il valore del drone e non salva finché non cambia", async () => {
    render(<AlignmentPanel />);
    connect(3);
    await nextFrame();

    expect(screen.getByRole("radio", { name: "Sinistra" })).toBeChecked();
    expect(
      screen.getByRole("radio", { name: "No, faccia in su" })
    ).toBeChecked();
    expect(
      screen.getByRole("button", { name: "Salva sul drone" })
    ).toBeDisabled();
  });

  it("salva la scelta come numero 0-7", async () => {
    vi.mocked(alignmentService.set).mockResolvedValue({ alignment: 6 });
    render(<AlignmentPanel />);
    connect(3);
    await nextFrame();

    await userEvent.click(screen.getByRole("radio", { name: "Dietro" }));
    await userEvent.click(screen.getByRole("radio", { name: "Sì, capovolto" }));
    await userEvent.click(
      screen.getByRole("button", { name: "Salva sul drone" })
    );
    await nextFrame();

    expect(alignmentService.set).toHaveBeenCalledWith(6);
    expect(droneStore.getSnapshot().alignment).toBe(6);
    expect(screen.getByText("Salvato sul drone.")).toBeInTheDocument();
  });

  it("mostra l'errore del backend", async () => {
    vi.mocked(alignmentService.set).mockRejectedValue(
      new ApiError(409, "not_connected", "Il drone non è collegato")
    );
    render(<AlignmentPanel />);
    connect(3);
    await nextFrame();

    await userEvent.click(screen.getByRole("radio", { name: "Avanti" }));
    await userEvent.click(
      screen.getByRole("button", { name: "Salva sul drone" })
    );

    expect(await screen.findByRole("alert")).toHaveTextContent(
      "Il drone non è collegato"
    );
  });
});
