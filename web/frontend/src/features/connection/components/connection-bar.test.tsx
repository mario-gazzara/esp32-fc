import { act, render, screen } from "@testing-library/react";
import userEvent from "@testing-library/user-event";

import { droneStore } from "@/lib/drone/drone-store";
import { droneEventSchema } from "@/lib/drone/events";

import { linkService } from "../services/link.service";
import { ConnectionBar } from "./connection-bar";
import { LinkGate } from "./link-gate";

vi.mock("../services/link.service", () => ({
  linkService: {
    listPorts: vi.fn(),
    connect: vi.fn(),
    disconnect: vi.fn(),
  },
}));

const PORTS = [
  {
    device: "/dev/cu.usbserial-0001",
    description: "CP2102",
    likely_board: true,
  },
  { device: "/dev/cu.Bluetooth", description: "n/a", likely_board: false },
];

/** Lo store avvisa a ogni fotogramma: nei test aspettiamo il fotogramma. */
async function nextFrame() {
  await act(() => new Promise((resolve) => setTimeout(resolve, 30)));
}

function linkEvent(mode: "closed" | "binary") {
  return droneEventSchema.parse({
    type: "link",
    mode,
    port: mode === "binary" ? "/dev/cu.usbserial-0001" : null,
    firmware:
      mode === "binary"
        ? { protocol_version: 1, name: "alphaflight-fc" }
        : null,
    error: null,
  });
}

describe("ConnectionBar", () => {
  beforeEach(() => {
    vi.mocked(linkService.listPorts).mockResolvedValue(PORTS);
    droneStore.setSocket("open");
    droneStore.dispatch(linkEvent("closed"));
  });

  afterEach(() => {
    vi.clearAllMocks();
  });

  it("senza backend lo dice e non permette di connettersi", async () => {
    droneStore.setSocket("closed");
    render(<ConnectionBar />);
    await nextFrame();

    expect(screen.getByText("Backend spento")).toBeInTheDocument();
    expect(screen.getByRole("button", { name: "Connetti" })).toBeDisabled();
  });

  it("propone per prima la porta che sembra una scheda e la usa per connettersi", async () => {
    render(<ConnectionBar />);
    await nextFrame();

    expect(screen.getByRole("combobox", { name: "Porta" })).toHaveValue(
      "/dev/cu.usbserial-0001"
    );

    await userEvent.click(screen.getByRole("button", { name: "Connetti" }));

    expect(linkService.connect).toHaveBeenCalledWith("/dev/cu.usbserial-0001");
  });

  it("collegato mostra firmware e protocollo, e permette di disconnettersi", async () => {
    render(<ConnectionBar />);
    act(() => droneStore.dispatch(linkEvent("binary")));
    await nextFrame();

    expect(screen.getByText("Collegato")).toBeInTheDocument();
    expect(screen.getByText("alphaflight-fc")).toBeInTheDocument();
    expect(screen.getByText("protocollo v1")).toBeInTheDocument();

    await userEvent.click(screen.getByRole("button", { name: "Disconnetti" }));

    expect(linkService.disconnect).toHaveBeenCalled();
  });
});

describe("LinkGate", () => {
  beforeEach(() => {
    vi.mocked(linkService.listPorts).mockResolvedValue(PORTS);
  });

  it("senza drone invita a collegarsi con la porta scelta in alto", async () => {
    droneStore.setSocket("open");
    droneStore.dispatch(linkEvent("closed"));
    render(
      <>
        <ConnectionBar />
        <LinkGate>
          <p>pannelli</p>
        </LinkGate>
      </>
    );
    await nextFrame();

    expect(screen.getByText("Nessun drone collegato")).toBeInTheDocument();

    const connect = screen.getAllByRole("button", { name: "Connetti" });
    await userEvent.click(connect[connect.length - 1]);

    expect(linkService.connect).toHaveBeenCalledWith("/dev/cu.usbserial-0001");
  });

  it("collegato mostra i pannelli e basta", async () => {
    droneStore.setSocket("open");
    render(
      <LinkGate>
        <p>pannelli</p>
      </LinkGate>
    );
    act(() => droneStore.dispatch(linkEvent("binary")));
    await nextFrame();

    expect(
      screen.queryByText("Nessun drone collegato")
    ).not.toBeInTheDocument();
    expect(screen.getByText("pannelli")).toBeVisible();
  });
});
