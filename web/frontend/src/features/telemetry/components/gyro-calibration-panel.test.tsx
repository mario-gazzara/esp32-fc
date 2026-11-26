import { act, render, screen } from "@testing-library/react";
import userEvent from "@testing-library/user-event";

import { ApiError } from "@/lib/api/client";
import { droneStore } from "@/lib/drone/drone-store";
import { droneEventSchema } from "@/lib/drone/events";

import { gyroService } from "../services/gyro.service";
import { GyroCalibrationPanel } from "./gyro-calibration-panel";

vi.mock("../services/gyro.service", () => ({
  gyroService: { calibrate: vi.fn() },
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

function sendGyro(timeUs: number, x: number) {
  droneStore.dispatch({
    type: "imu",
    time_us: timeUs,
    accel: { x: 0, y: 0, z: 1 },
    gyro: { x, y: 0.1, z: 0 },
  });
}

const calibrateButton = () =>
  screen.getByRole("button", { name: "Calibra gyro" });

describe("GyroCalibrationPanel", () => {
  afterEach(() => {
    vi.clearAllMocks();
    act(() => droneStore.setSocket("closed"));
  });

  it("senza drone il tasto è spento", () => {
    render(<GyroCalibrationPanel />);

    expect(calibrateButton()).toBeDisabled();
  });

  it("mostra la media del gyro sull'ultimo secondo", async () => {
    render(<GyroCalibrationPanel />);
    connect();
    act(() => {
      sendGyro(1_000, 2);
      sendGyro(2_000, -1);
    });
    await nextFrame();

    expect(screen.getByText("+0.50")).toBeInTheDocument();
    expect(screen.getByText("+0.10")).toBeInTheDocument();
  });

  it("chiede la calibrazione e mostra cosa risponde il drone", async () => {
    vi.mocked(gyroService.calibrate).mockResolvedValue(null);
    render(<GyroCalibrationPanel />);
    connect();
    await nextFrame();

    await userEvent.click(calibrateButton());
    act(() =>
      droneStore.dispatch({
        type: "log",
        level: "warning",
        text: "Calibrazione gyro: drone in movimento (1.20 °/s), riprovo",
        source: "frame",
      })
    );
    await nextFrame();

    expect(gyroService.calibrate).toHaveBeenCalledOnce();
    expect(screen.getByRole("status")).toHaveTextContent(
      "drone in movimento (1.20 °/s)"
    );
  });

  it("mostra l'errore del backend", async () => {
    vi.mocked(gyroService.calibrate).mockRejectedValue(
      new ApiError(409, "link_error", "Il drone non è collegato")
    );
    render(<GyroCalibrationPanel />);
    connect();
    await nextFrame();

    await userEvent.click(calibrateButton());

    expect(await screen.findByRole("alert")).toHaveTextContent(
      "Il drone non è collegato"
    );
  });
});
