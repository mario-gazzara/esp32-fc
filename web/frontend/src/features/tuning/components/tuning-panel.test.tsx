import { act, render, screen } from "@testing-library/react";
import userEvent from "@testing-library/user-event";

import { ApiError } from "@/lib/api/client";
import { CONFIG } from "@/lib/drone/__fixtures__/events";
import { droneStore } from "@/lib/drone/drone-store";
import { droneEventSchema } from "@/lib/drone/events";

import { tuningService } from "../services/tuning.service";
import { TuningPanel } from "./tuning-panel";

vi.mock("../services/tuning.service", () => ({
  tuningService: { set: vi.fn() },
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
    droneStore.dispatch(droneEventSchema.parse(CONFIG));
  });
}

async function retype(name: string, value: string) {
  const input = screen.getByRole("spinbutton", { name });
  await userEvent.clear(input);
  await userEvent.type(input, value);
}

const saveButton = () =>
  screen.getByRole("button", { name: "Salva sul drone" });

describe("TuningPanel", () => {
  afterEach(() => {
    vi.clearAllMocks();
    act(() => droneStore.setSocket("closed"));
  });

  it("mostra i valori del drone e non salva finché non cambiano", async () => {
    render(<TuningPanel />);
    connect();
    await nextFrame();

    expect(screen.getByRole("spinbutton", { name: "P Roll" })).toHaveValue(
      1.44
    );
    expect(screen.getByRole("spinbutton", { name: "I Pitch" })).toHaveValue(
      20.5
    );
    expect(screen.getByRole("spinbutton", { name: "D Pitch" })).toHaveValue(
      0.018
    );
    expect(
      screen.getByRole("spinbutton", { name: "Max rate Yaw" })
    ).toHaveValue(400);
    expect(saveButton()).toBeDisabled();
  });

  it("salva PID e rate di tutti gli assi", async () => {
    const saved = {
      ...CONFIG.tuning,
      pitch: { p: 1.2, i: 20.5, d: 0.008, rate: 600 },
    };
    vi.mocked(tuningService.set).mockResolvedValue(saved);
    render(<TuningPanel />);
    connect();
    await nextFrame();

    await retype("P Pitch", "1.2");
    await retype("D Pitch", "0.008");
    await userEvent.click(saveButton());
    await nextFrame();

    expect(tuningService.set).toHaveBeenCalledWith(saved);
    expect(droneStore.getSnapshot().tuning).toEqual(saved);
    expect(screen.getByText("Salvato sul drone.")).toBeInTheDocument();
  });

  it("non salva un valore fuori scala", async () => {
    render(<TuningPanel />);
    connect();
    await nextFrame();

    await retype("Max rate Roll", "2500");

    expect(
      screen.getByText("Fuori scala: P 0-10, I 0-100, D 0-0.2, rate 0-2000.")
    ).toBeInTheDocument();
    expect(saveButton()).toBeDisabled();
  });

  it("mostra l'errore del backend", async () => {
    vi.mocked(tuningService.set).mockRejectedValue(
      new ApiError(409, "link_error", "Il drone non è collegato")
    );
    render(<TuningPanel />);
    connect();
    await nextFrame();

    await retype("P Yaw", "1.2");
    await userEvent.click(saveButton());

    expect(await screen.findByRole("alert")).toHaveTextContent(
      "Il drone non è collegato"
    );
  });
});
