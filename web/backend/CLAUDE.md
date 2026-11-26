# CLAUDE.md

Backend dell'interfaccia web di esp32-fc: apre la seriale del drone, parla il protocollo binario del firmware (`lib/fc_protocol`) e passa i dati al browser su un WebSocket. Le scelte di struttura vengono da homingo-backend; database, utenti, code e port/adapter no.

## Comandi

```bash
make install    # uv sync --extra dev
make dev        # API su :8200 (documentazione su /docs)
make check      # lint + typecheck (pyright strict) + confini degli import + test
```

Python 3.14, gestito con uv. I test non hanno bisogno della scheda: il drone è finto, dall'altro capo di una pseudo-seriale (`tests/fake_drone.py`).

## Struttura

- `app/protocol/`: il protocollo, gemello di `lib/fc_protocol`. Puro: niente seriale né FastAPI. I test usano gli stessi frame di riferimento del firmware, letti da `test/common/fc_protocol_vectors.h`: se il formato cambia, si cambia in entrambi i posti e nello stesso commit.
- `app/core/services/`: `LinkService` (uno per tutta l'app) apre la porta, manda HELLO ogni secondo, riconosce frame e righe di testo e li distribuisce agli iscritti. `BlackboxService` decide quali campioni della registrazione in volo chiedere: appena il drone ne ha una ferma che non abbiamo, la scarica a finestre (LinkService manda le richieste). `PortService` elenca le porte seriali e il drone sul WiFi (`socket://alphaflight.local:5760`).
- `app/core/api/`: router REST (`/api/ports`, `/api/link`, `/api/link/streams`, `/api/blackbox`) e il WebSocket `/api/ws`.
- `app/core/schemas/` e `app/core/mappers/`: il JSON che esce e la conversione dai dati del servizio.

## Regole

- Codice in inglese; docstring e commenti in italiano, brevi, e dicono il perché.
- Router → service. Un router conosce solo i servizi (da `core/deps.py`), gli schemi e i mapper: mai la seriale, mai il protocollo. Un servizio non conosce HTTP né schemi. Lo verifica `.importlinter`.
- Un router non converte: da dato del servizio a schema si passa per `mappers/<nome>_mapper.py`, una funzione `to_<schema>` per schema.
- Un file porta il suffisso del suo ruolo: `link_service.py`, `link_router.py`, `link_schema.py`, `link_mapper.py`. Il protocollo resta nominato per cosa fa.
- Un ordine solo in ogni modulo: docstring, import, costanti e tipi, funzioni pubbliche, private nell'ordine in cui si chiamano.
- Un blocco per volta: riga vuota tra blocchi di codice diversi.
- Il collegamento non deve mai bloccarsi per un browser lento: le code degli iscritti sono limitate e chi resta indietro perde dati.
