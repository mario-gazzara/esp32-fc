import { act, render, screen } from "@testing-library/react";
import userEvent from "@testing-library/user-event";

import { ApiError } from "@/lib/api/client";
import { CONFIG } from "@/lib/drone/__fixtures__/events";
import { DEFAULT_CHANNEL_MAP } from "@/lib/drone/channel-map";
import { droneStore } from "@/lib/drone/drone-store";
import { droneEventSchema } from "@/lib/drone/events";

import { deadbandService } from "../services/deadband.service";
import { DeadbandPanel } from "./deadband-panel";

vi.mock("../services/deadband.service", () => ({
  deadbandService: { set: vi.fn() },
}));

async function nextFrame() {
  await act(() => new Promise((resolve) => setTimeout(resolve, 30)));
}

function connect(deadband: number, yawDeadband: number) {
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
      alignment: 0,
      deadband,
      yaw_deadband: yawDeadband,
      channel_map: DEFAULT_CHANNEL_MAP,
      tuning: CONFIG.tuning,
    });
  });
}

async function retype(name: string, value: string) {
  const input = screen.getByRole("spinbutton", { name });
  await userEvent.clear(input);
  await userEvent.type(input, value);
}

describe("DeadbandPanel", () => {
  afterEach(() => {
    vi.clearAllMocks();
    act(() => droneStore.setSocket("closed"));
  });

  it("mostra i valori del drone e non salva finché non cambiano", async () => {
    render(<DeadbandPanel />);
    connect(0, 4);
    await nextFrame();

    expect(
      screen.getByRole("spinbutton", { name: "Roll / Pitch" })
    ).toHaveValue(0);
    expect(screen.getByRole("spinbutton", { name: "Yaw" })).toHaveValue(4);
    expect(
      screen.getByRole("button", { name: "Salva sul drone" })
    ).toBeDisabled();
  });

  it("salva i due valori", async () => {
    vi.mocked(deadbandService.set).mockResolvedValue({
      deadband: 5,
      yaw_deadband: 10,
    });
    render(<DeadbandPanel />);
    connect(0, 0);
    await nextFrame();

    await retype("Roll / Pitch", "5");
    await retype("Yaw", "10");
    await userEvent.click(
      screen.getByRole("button", { name: "Salva sul drone" })
    );
    await nextFrame();

    expect(deadbandService.set).toHaveBeenCalledWith(5, 10);
    expect(droneStore.getSnapshot().deadband).toBe(5);
    expect(droneStore.getSnapshot().yawDeadband).toBe(10);
    expect(screen.getByText("Salvato sul drone.")).toBeInTheDocument();
  });

  it("non salva un valore fuori da 0-100", async () => {
    render(<DeadbandPanel />);
    connect(0, 0);
    await nextFrame();

    await retype("Yaw", "150");

    expect(screen.getByText("Fuori scala: 0-100.")).toBeInTheDocument();
    expect(
      screen.getByRole("button", { name: "Salva sul drone" })
    ).toBeDisabled();
  });

  it("mostra l'errore del backend", async () => {
    vi.mocked(deadbandService.set).mockRejectedValue(
      new ApiError(409, "not_connected", "Il drone non è collegato")
    );
    render(<DeadbandPanel />);
    connect(0, 0);
    await nextFrame();

    await retype("Roll / Pitch", "3");
    await userEvent.click(
      screen.getByRole("button", { name: "Salva sul drone" })
    );

    expect(await screen.findByRole("alert")).toHaveTextContent(
      "Il drone non è collegato"
    );
  });
});
