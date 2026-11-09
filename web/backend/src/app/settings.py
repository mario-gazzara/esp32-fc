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

    # Il drone torna al testo se non riceve HELLO per 3 secondi: uno al secondo
    # lascia margine per due HELLO persi.
    hello_interval_s: float = 1.0

    # In binario il drone manda STATUS ogni secondo: tre secondi senza frame
    # vuol dire che è tornato al testo (o è stato resettato).
    silence_timeout_s: float = 3.0


settings = Settings()
