"""Configurazione, da variabili d'ambiente o da .env.local."""

from pydantic_settings import BaseSettings, SettingsConfigDict


class Settings(BaseSettings):
    model_config = SettingsConfigDict(
        env_file=(".env.local", ".env"),
        env_file_encoding="utf-8",
        env_ignore_empty=True,
        extra="ignore",
    )

    cors_origins: list[str] = ["http://localhost:3200"]

    # Deve coincidere con USB_BAUD in src/main.cpp del firmware.
    serial_baudrate: int = 921600

    # Il drone sul WiFi: devono coincidere con HOSTNAME e PORT in
    # src/comms/wifi_port.h del firmware.
    drone_wifi_host: str = "alphaflight.local"
    drone_wifi_port: int = 5760

    # Il drone torna al testo se non riceve HELLO per 3 secondi: uno al secondo
    # lascia margine per due HELLO persi.
    hello_interval_s: float = 1.0

    # In binario il drone manda STATUS ogni secondo: tre secondi senza frame
    # vuol dire che è tornato al testo (o è stato resettato).
    silence_timeout_s: float = 3.0

    # La registrazione in volo si chiede a finestre: 250 campioni sono 50 frame,
    # ~11 KB. Se per mezzo secondo non arriva niente, si richiede la finestra.
    blackbox_window: int = 250
    blackbox_timeout_s: float = 0.5


settings = Settings()
