#pragma once
#include <cstddef>
#include <cstdint>

#include "fc_protocol.h"

namespace fcp {

// Lo stato della conversazione con l'interfaccia: c'è qualcuno collegato?
// Quali dati ha chiesto, e ogni quanto? Non legge né scrive byte (lo fa Link):
// riceve i frame già decodificati e il tempo da fuori, così si testa in locale.
//
// Regole:
//   - All'avvio nessuno è collegato: il firmware stampa testo, come sempre.
//   - Un HELLO collega l'interfaccia (modalità binaria) e va risposto con INFO.
//   - Se per TIMEOUT_US non arriva un altro HELLO, l'interfaccia è sparita:
//     si torna al testo e le frequenze tornano a zero. Quando si ricollega,
//     l'interfaccia deve rimandare SET_STREAMS.
//   - SET_STREAMS vale solo con l'interfaccia collegata. Frequenze oltre i
//     massimi (MAX_IMU_HZ, MAX_RC_HZ) vengono limitate.
//   - SET_ALIGNMENT vale solo con l'interfaccia collegata e con un valore
//     valido (sotto ALIGNMENT_COUNT). La sessione non lo applica: lo tiene
//     da parte finché main non lo ritira con takeAlignment(), salva e
//     conferma con CONFIG.
//   - SET_DEADBAND funziona allo stesso modo (takeDeadband), con entrambi i
//     valori entro MAX_DEADBAND.
//   - Anche SET_CHANNEL_MAP (takeChannelMap), se isValidChannelMap.
class Session {
public:
  static constexpr uint32_t TIMEOUT_US = 3000000; // 3 secondi

  // Cosa deve rispondere Link a un frame ricevuto.
  enum class Reply { None, Info };

  // Un frame valido arrivato dal PC (type, payload e length dal FrameParser).
  // I tipi sconosciuti e i payload di lunghezza sbagliata vengono ignorati.
  Reply handleFrame(uint8_t type, const uint8_t *payload, size_t length,
                    uint32_t nowUs);

  // Da chiamare a ogni giro di loop: controlla il timeout.
  void update(uint32_t nowUs);

  bool isConnected() const { return connected; }

  // Frequenze chieste dall'interfaccia, 0 = non mandare.
  uint16_t getImuHz() const { return streams.imuHz; }
  uint16_t getRcHz() const { return streams.rcHz; }

  // true se è arrivato un nuovo allineamento da applicare: lo scrive in
  // "alignment" e lo dimentica (ogni richiesta si ritira una volta sola).
  bool takeAlignment(uint8_t &alignment);

  // Come takeAlignment, per la zona morta degli stick.
  bool takeDeadband(DeadbandMsg &deadband);

  // Come takeAlignment, per la mappa dei canali.
  bool takeChannelMap(ChannelMapMsg &channelMap);

private:
  void disconnect();

  bool connected = false;
  uint32_t lastHelloUs = 0;
  SetStreamsMsg streams{0, 0};

  bool hasAlignment = false;
  uint8_t requestedAlignment = 0;

  bool hasDeadband = false;
  DeadbandMsg requestedDeadband{0, 0};

  bool hasChannelMap = false;
  ChannelMapMsg requestedChannelMap{};
};

} // namespace fcp
