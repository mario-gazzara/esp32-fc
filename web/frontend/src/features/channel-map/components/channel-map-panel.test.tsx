import { act, render, screen } from "@testing-library/react";
import userEvent from "@testing-library/user-event";

import { ApiError } from "@/lib/api/client";
import { CONFIG } from "@/lib/drone/__fixtures__/events";
import { DEFAULT_CHANNEL_MAP } from "@/lib/drone/channel-map";
import { droneStore } from "@/lib/drone/drone-store";
import { type ChannelMap, droneEventSchema } from "@/lib/drone/events";

import { channelMapService } from "../services/channel-map.service";
import { ChannelMapPanel } from "./channel-map-panel";

vi.mock("../services/channel-map.service", () => ({
  channelMapService: { set: vi.fn() },
}));

const TAER: ChannelMap = {
  roll: 1,
  pitch: 2,
  throttle: 0,
  yaw: 3,
  arm: 4,
  record: 5,
};

async function nextFrame() {
  await act(() => new Promise((resolve) => setTimeout(resolve, 30)));
}

function connect(channelMap: ChannelMap) {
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
      deadband: 0,
      yaw_deadband: 0,
      channel_map: channelMap,
      tuning: CONFIG.tuning,
    });
  });
}

const select = (name: string) => screen.getByRole("combobox", { name });
const saveButton = () =>
  screen.getByRole("button", { name: "Salva sul drone" });

describe("ChannelMapPanel", () => {
  afterEach(() => {
    vi.clearAllMocks();
    act(() => droneStore.setSocket("closed"));
  });

  it("mostra la mappa del drone e non salva finché non cambia", async () => {
    render(<ChannelMapPanel />);
    connect(TAER);
    await nextFrame();

    expect(select("Roll")).toHaveDisplayValue("CH2");
    expect(select("Gas")).toHaveDisplayValue("CH1");
    expect(select("Armamento")).toHaveDisplayValue("CH5");
    expect(select("Registrazione")).toHaveDisplayValue("CH6");
    expect(saveButton()).toBeDisabled();
  });

  it("mostra dal vivo il valore del canale scelto", async () => {
    render(<ChannelMapPanel />);
    connect(DEFAULT_CHANNEL_MAP);
    act(() => {
      droneStore.dispatch({
        type: "rc",
        time_us: 1,
        channels: [992, 992, 172, 992, 1811, 0, 1234],
        frames_per_second: 150,
      });
    });
    await nextFrame();

    expect(screen.getByText("1811")).toBeInTheDocument();
    await userEvent.selectOptions(select("Armamento"), "CH7");
    expect(screen.getByText("1234")).toBeInTheDocument();
  });

  it("AETR (predefinito) riempie la mappa di default e la salva", async () => {
    vi.mocked(channelMapService.set).mockResolvedValue(DEFAULT_CHANNEL_MAP);
    render(<ChannelMapPanel />);
    connect(TAER);
    await nextFrame();

    await userEvent.click(
      screen.getByRole("button", { name: "AETR (predefinito)" })
    );
    expect(select("Roll")).toHaveDisplayValue("CH1");
    await userEvent.click(saveButton());
    await nextFrame();

    expect(channelMapService.set).toHaveBeenCalledWith(DEFAULT_CHANNEL_MAP);
    expect(droneStore.getSnapshot().channelMap).toEqual(DEFAULT_CHANNEL_MAP);
    expect(screen.getByText("Salvato sul drone.")).toBeInTheDocument();
  });

  it("non salva un canale usato due volte", async () => {
    render(<ChannelMapPanel />);
    connect(DEFAULT_CHANNEL_MAP);
    await nextFrame();

    await userEvent.selectOptions(select("Armamento"), "CH3");

    expect(
      screen.getByText(/CH3 è usato da Gas e Armamento/)
    ).toBeInTheDocument();
    expect(saveButton()).toBeDisabled();
  });

  it("mostra l'errore del backend", async () => {
    vi.mocked(channelMapService.set).mockRejectedValue(
      new ApiError(409, "not_connected", "Il drone non è collegato")
    );
    render(<ChannelMapPanel />);
    connect(DEFAULT_CHANNEL_MAP);
    await nextFrame();

    await userEvent.selectOptions(select("Armamento"), "CH8");
    await userEvent.click(saveButton());

    expect(await screen.findByRole("alert")).toHaveTextContent(
      "Il drone non è collegato"
    );
  });
});
