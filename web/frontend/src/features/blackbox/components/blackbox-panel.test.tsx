import { act, render, screen } from "@testing-library/react";
import userEvent from "@testing-library/user-event";

import {
  BLACKBOX_DOWNLOAD,
  BLACKBOX_STATUS,
  LINK_BINARY,
} from "@/lib/drone/__fixtures__/events";
import { droneStore } from "@/lib/drone/drone-store";
import { droneEventSchema } from "@/lib/drone/events";

import type { Recording } from "../schemas/recording";
import { blackboxService } from "../services/blackbox.service";
import { BlackboxPanel } from "./blackbox-panel";

vi.mock("../services/blackbox.service", () => ({
  blackboxService: { get: vi.fn() },
}));

// uPlot vuole un canvas vero: qui basta sapere cosa gli arriva.
vi.mock("./timeline-chart", () => ({
  TimelineChart: ({ spec }: { spec: { title: string } }) => (
    <div data-testid="chart">{spec.title}</div>
  ),
}));

const axis = {
  setpoint: [0, 100],
  gyro: [0, 90],
  p: [0, 0.1],
  i: [0, 0.01],
  d: [0, -0.02],
};

const RECORDING: Recording = {
  id: 4521,
  rate_hz: 1000,
  output_limit: 0.5,
  time_s: [0, 0.001],
  roll: axis,
  pitch: axis,
  yaw: axis,
  motors: [
    [0.1, 0.2],
    [0.1, 0.2],
    [0.1, 0.2],
    [0.1, 0.2],
  ],
};

async function nextFrame() {
  await act(() => new Promise((resolve) => setTimeout(resolve, 30)));
}

function dispatch(...events: unknown[]) {
  act(() => {
    droneStore.setSocket("open");
    events.forEach((e) => droneStore.dispatch(droneEventSchema.parse(e)));
  });
}

describe("BlackboxPanel", () => {
  afterEach(() => {
    vi.clearAllMocks();
    act(() => droneStore.setSocket("closed"));
  });

  it("senza registrazione lo dice, e mostra lo stato del drone", async () => {
    vi.mocked(blackboxService.get).mockResolvedValue({ recording: null });
    render(<BlackboxPanel />);
    dispatch(LINK_BINARY, BLACKBOX_STATUS, BLACKBOX_DOWNLOAD);
    await nextFrame();

    expect(
      screen.getByText("Nessuna registrazione scaricata.")
    ).toBeInTheDocument();
    expect(screen.getByText("#4521 · 3.51 s")).toBeInTheDocument();
    expect(screen.getByText("3.65 s")).toBeInTheDocument();
    expect(screen.getByText("CH6")).toBeInTheDocument();
    expect(screen.getByRole("progressbar")).toHaveAttribute(
      "aria-valuenow",
      "1250"
    );
    expect(screen.queryByTestId("chart")).not.toBeInTheDocument();
  });

  it("mostra i grafici della registrazione", async () => {
    vi.mocked(blackboxService.get).mockResolvedValue({ recording: RECORDING });
    render(<BlackboxPanel />);
    await nextFrame();

    expect(screen.getByText("Registrazione #4521")).toBeInTheDocument();
    expect(screen.getAllByTestId("chart").map((c) => c.textContent)).toEqual([
      "Setpoint e gyro",
      "P, I, D",
      "Uscita PID",
      "Motori",
      "Giro di controllo",
    ]);
    expect(screen.getByRole("button", { name: "Roll" })).toHaveAttribute(
      "aria-pressed",
      "true"
    );

    await userEvent.click(screen.getByRole("button", { name: "Yaw" }));
    expect(screen.getByRole("button", { name: "Yaw" })).toHaveAttribute(
      "aria-pressed",
      "true"
    );
  });

  it("finito uno scaricamento, ricarica la registrazione", async () => {
    vi.mocked(blackboxService.get).mockResolvedValue({ recording: null });
    render(<BlackboxPanel />);
    await nextFrame();
    expect(blackboxService.get).toHaveBeenCalledTimes(1);

    vi.mocked(blackboxService.get).mockResolvedValue({ recording: RECORDING });
    dispatch(LINK_BINARY, { ...BLACKBOX_DOWNLOAD, received: 3510 });
    await nextFrame();

    expect(blackboxService.get).toHaveBeenCalledTimes(2);
    expect(screen.getByText("Registrazione #4521")).toBeInTheDocument();
  });
});
