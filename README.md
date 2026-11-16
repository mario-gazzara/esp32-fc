# esp32-fc

Flight controller su ESP32 (PlatformIO + Arduino framework).

## Struttura

| Percorso | Contenuto |
|----------|-----------|
| `src/main.cpp` | Firmware: apre UART2 verso la ricevente e decodifica i frame CRSF |
| `src/` | Classi che usano Arduino, divise per cartella: `radio`, `motors`, `control`, `sensors`, `comms`, `utils`, `debug` |
| `include/pins.h` | Tutti i pin dell'ESP32 usati dal firmware |
| `lib/fc_core/` | C++ puro, testato anche sul Mac: parser CRSF, protocollo verso il PC, conti dell'IMU, timer |
| `test/test_crsf/` | Unit test Unity, eseguibili in locale (`native`) e sulla scheda (`esp32dev`) |
| `test/common/` | Helper condivisi dai test: costruzione di frame CRSF validi |
| `test_host/` | Stessi test con doctest, compilati con `make` per il debug con lldb |

## Comandi

```sh
pio run                      # compila il firmware
pio run -t upload            # carica sull'ESP32
pio device monitor           # monitor seriale a 115200
pio test -e native           # unit test sul Mac (Unity)
pio test -e esp32dev         # unit test sulla scheda (Unity)
make -C test_host test       # unit test sul Mac (doctest)
pio run -t compiledb         # rigenera compile_commands.json per clangd
```

In VS Code la configurazione di debug **"Debug host tests (doctest)"** compila
`test_host` e avvia il binario sotto lldb: si possono mettere breakpoint
direttamente nel parser.

## Collegamenti

| ESP32 | Ricevente |
|-------|-----------|
| GPIO16 (RX2) | TX |
| GPIO17 (TX2) | RX |
| GND | GND |
| 5V | 5V |
