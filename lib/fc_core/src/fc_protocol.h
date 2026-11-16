#pragma once
#include <cstddef>
#include <cstdint>

// Protocollo tra il flight controller e l'interfaccia web (backend FastAPI).
// Questa libreria sa solo trasformare messaggi in byte e byte in messaggi:
// niente Serial, niente tempo. Chi legge e scrive i byte sulla seriale è Link.
//
// Formato di ogni frame:
//
//   [0xFE] [LEN] [TYPE] [PAYLOAD: LEN byte] [CRC8]
//
//   - 0xFE: sync. Non compare mai in un testo UTF-8, quindi le stampe di testo
//     non possono essere scambiate per l'inizio di un frame.
//   - LEN: byte del solo payload (0-255).
//   - CRC8: calcolato su LEN, TYPE e PAYLOAD (stesso algoritmo di CRSF).
//
// Numeri in little-endian, float a 32 bit (IEEE 754), testi UTF-8 senza
// terminatore. Le stesse regole le implementa il backend in Python: i frame di
// esempio in test/common/fc_protocol_vectors.h valgono per entrambi.
namespace fcp {

constexpr uint8_t VERSION = 1;

constexpr uint8_t SYNC = 0xFE;
constexpr size_t MAX_PAYLOAD = 255;
constexpr size_t OVERHEAD = 4; // sync + LEN + TYPE + CRC
constexpr size_t MAX_FRAME = MAX_PAYLOAD + OVERHEAD;

constexpr int CHANNELS = 16;

// Frequenze massime accettate da SET_STREAMS: oltre, il firmware le limita.
constexpr uint16_t MAX_IMU_HZ = 1000;
constexpr uint16_t MAX_RC_HZ = 100;

// Valori possibili dell'allineamento dell'IMU (0-7), vedi SET_ALIGNMENT.
constexpr uint8_t ALIGNMENT_COUNT = 8;

// Zona morta massima degli stick, in valori CRSF (come in Betaflight).
constexpr uint8_t MAX_DEADBAND = 100;

// Tipi di messaggio. Il bit alto indica la direzione:
// 0x0_ dal PC al drone, 0x8_ dal drone al PC.
enum Type : uint8_t {
  HELLO = 0x01,         // PC → drone: "ci sono", ogni secondo
  SET_STREAMS = 0x02,   // PC → drone: quali dati mandare e ogni quanto
  SET_ALIGNMENT = 0x03, // PC → drone: come è montata l'IMU (salvato in flash)
  SET_DEADBAND = 0x04,  // PC → drone: zona morta degli stick (salvata in flash)
  SET_CHANNEL_MAP = 0x05, // PC → drone: quale canale fa cosa (salvato in flash)
  INFO = 0x81,          // drone → PC: risposta a HELLO
  IMU = 0x82,           // drone → PC: accelerometro e giroscopio
  RC = 0x83,            // drone → PC: canali della radio
  STATUS = 0x84,        // drone → PC: statistiche, una volta al secondo
  LOG = 0x85,           // drone → PC: messaggio di testo
  CONFIG = 0x86,        // drone → PC: impostazioni salvate, dopo INFO e a ogni
                        // cambio
  BATTERY = 0x87,       // drone → PC: tensione della batteria, una volta al
                        // secondo
};

// enum class: nomi come DEBUG o ERROR sono spesso già macro in altri header.
enum class LogLevel : uint8_t { Debug = 0, Info = 1, Warning = 2, Error = 3 };

// ---------- messaggi ----------

struct SetStreamsMsg {
  uint16_t imuHz; // 0 = spento
  uint16_t rcHz;  // 0 = spento
};

struct DeadbandMsg {
  uint8_t deadband;
  uint8_t yawDeadband;
};

// Quale canale della radio (0-15) comanda cosa. Tutti diversi tra loro.
struct ChannelMapMsg {
  uint8_t roll;
  uint8_t pitch;
  uint8_t throttle;
  uint8_t yaw;
  uint8_t arm; // interruttore di armamento
};

// Le impostazioni del drone che l'interfaccia può leggere e cambiare.
struct ConfigMsg {
  // Come è montato il chip dell'IMU, 0-7:
  //   bit 0-1: dove punta la freccia X del chip rispetto al muso
  //            (0 avanti, 1 destra, 2 dietro, 3 sinistra)
  //   bit 2:   chip capovolto (componenti verso il basso)
  uint8_t alignment;
  uint8_t deadband;    // roll e pitch, 0-MAX_DEADBAND
  uint8_t yawDeadband; // yaw, 0-MAX_DEADBAND
  ChannelMapMsg channelMap;
};

struct ImuMsg {
  uint32_t timeUs;  // micros() al momento della lettura
  float ax, ay, az; // g
  float gx, gy, gz; // °/s, offset della calibrazione già tolto
};

struct RcMsg {
  uint32_t timeUs;
  uint16_t channels[CHANNELS]; // grezzi CRSF: 172-1811, 0 = mai ricevuto
  uint16_t framesPerSecond;    // frame CRSF validi nell'ultimo secondo
};

struct StatusMsg {
  uint16_t imuReads;  // letture riuscite nell'ultimo secondo
  uint16_t imuErrors; // letture fallite nell'ultimo secondo
  uint16_t loopMaxUs; // giro di loop più lungo nell'ultimo secondo
  uint32_t uptimeMs;  // tempo dall'accensione
};

struct BatteryMsg {
  uint16_t voltageMv; // tensione della batteria, filtrata, in millivolt
  uint16_t pinMv;     // millivolt sul pin dell'ADC: servono a calibrare il
                      // partitore
};

// ---------- codifica ----------
// Ogni funzione scrive un frame completo in "out", che deve avere almeno
// MAX_FRAME byte, e restituisce quanti byte ha scritto.

size_t encodeHello(uint8_t version, uint8_t *out);
size_t encodeSetStreams(const SetStreamsMsg &msg, uint8_t *out);
size_t encodeImu(const ImuMsg &msg, uint8_t *out);
size_t encodeRc(const RcMsg &msg, uint8_t *out);
size_t encodeStatus(const StatusMsg &msg, uint8_t *out);
size_t encodeSetAlignment(uint8_t alignment, uint8_t *out);
size_t encodeSetDeadband(const DeadbandMsg &msg, uint8_t *out);
size_t encodeSetChannelMap(const ChannelMapMsg &msg, uint8_t *out);
size_t encodeConfig(const ConfigMsg &msg, uint8_t *out);
size_t encodeBattery(const BatteryMsg &msg, uint8_t *out);

// INFO e LOG contengono testo: se è troppo lungo per un frame viene tagliato
// (254 byte al massimo), senza spezzare a metà un carattere UTF-8 come "°".
size_t encodeInfo(uint8_t version, const char *firmware, uint8_t *out);
size_t encodeLog(LogLevel level, const char *text, uint8_t *out);

// ---------- parser ----------

// Riceve i byte uno alla volta (come CrsfParser) e riconosce i frame validi.
// I byte che non appartengono a un frame (testo, rumore, frame con CRC
// sbagliato) vengono scartati e il parser cerca il sync successivo.
class FrameParser {
public:
  // true sul byte che completa un frame valido: a quel punto getType(),
  // getLength() e getPayload() descrivono il frame, fino al feed() successivo.
  bool feed(uint8_t byte);

  uint8_t getType() const { return frameType; }
  uint8_t getLength() const { return frameLength; }
  const uint8_t *getPayload() const { return buffer; }

private:
  enum State { WAIT_SYNC, READ_LEN, READ_TYPE, READ_PAYLOAD, READ_CRC };

  State state = WAIT_SYNC;
  uint8_t frameLength = 0;
  uint8_t frameType = 0;
  size_t received = 0; // byte di payload ricevuti finora
  uint8_t crc = 0;     // CRC calcolato man mano che arrivano i byte
  uint8_t buffer[MAX_PAYLOAD];
};

// ---------- decodifica dei comandi ----------
// false se il payload non ha la lunghezza giusta per quel messaggio.

bool decodeHello(const uint8_t *payload, size_t length, uint8_t &version);
bool decodeSetStreams(const uint8_t *payload, size_t length,
                      SetStreamsMsg &msg);
bool decodeSetAlignment(const uint8_t *payload, size_t length,
                        uint8_t &alignment);
bool decodeSetDeadband(const uint8_t *payload, size_t length,
                       DeadbandMsg &msg);
bool decodeSetChannelMap(const uint8_t *payload, size_t length,
                         ChannelMapMsg &msg);

// true se ogni canale esiste (sotto CHANNELS) e non ce ne sono due uguali.
bool isValidChannelMap(const ChannelMapMsg &msg);

// CRC-8/DVB-S2 (polinomio 0xD5), lo stesso di CRSF.
uint8_t computeCrc8(const uint8_t *data, size_t length);

} // namespace fcp
