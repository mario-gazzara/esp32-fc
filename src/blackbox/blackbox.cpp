#include "blackbox.h"

#include <Arduino.h>
#include <algorithm>
#include <esp_heap_caps.h>
#include <esp_random.h>

using namespace std;
using namespace fcp;

static_assert(MOTORS == MOTOR_COUNT, "protocollo e mixer: stessi motori");

namespace {

BlackboxAxis toAxis(float setpoint, float gyro, const PidTerms &terms) {
  return {setpoint, gyro, terms.p, terms.i, terms.d};
}

} // namespace

Blackbox::Blackbox(Logger &logger, Link &link, const Receiver &receiver,
                   const Settings &settings, const Imu &imu,
                   const PidController &pid, const Motors &motors,
                   uint32_t periodUs)
    : logger(logger), link(link), receiver(receiver), settings(settings),
      imu(imu), pid(pid), motors(motors), rateHz(1000000UL / periodUs) {}

void Blackbox::begin() {
  // A blocchi: la RAM dell'ESP32 è divisa in zone, un pezzo unico da 150 KB
  // non c'è.
  size_t count = 0;
  while (count < MAX_BLOCKS &&
         heap_caps_get_free_size(MALLOC_CAP_8BIT) >
             RESERVE_BYTES + BlackboxRecorder::BLOCK_BYTES) {
    blocks[count] = static_cast<uint8_t *>(
        heap_caps_malloc(BlackboxRecorder::BLOCK_BYTES, MALLOC_CAP_8BIT));
    if (blocks[count] == nullptr)
      break;
    count++;
  }

  // Numero di partenza a caso: dopo un riavvio l'interfaccia non scambia la
  // registrazione nuova per una già scaricata.
  recorder.begin(blocks, count, uint16_t(esp_random()));

  logger.logInfo("Registrazione: %u campioni (%.1f s a %u Hz), RAM libera "
                 "%u KB",
                 recorder.getCapacity(),
                 float(recorder.getCapacity()) / rateHz, rateHz,
                 unsigned(heap_caps_get_free_size(MALLOC_CAP_8BIT) / 1024));
}

void Blackbox::record(uint32_t nowUs, bool armed) {
  uint8_t channel = settings.getChannelMap().record;
  bool switchOn = receiver.getChannel(channel) > SWITCH_ON;
  bool wasRecording = recorder.isRecording();

  recorder.update(armed, switchOn, makeSample(nowUs));

  if (recorder.isRecording() == wasRecording)
    return;

  if (recorder.isRecording()) {
    next = end = 0; // la registrazione chiesta non c'è più
    logger.logInfo("Registrazione %u partita", recorder.getId());
  } else {
    logStop();
  }
}

void Blackbox::update(uint32_t nowUs, bool armed) {
  if (statusTimer.isReady(nowUs))
    sendStatus();

  if (!link.isConnected())
    next = end = 0; // nessuno a cui mandarli

  BlackboxReadMsg read;
  if (link.takeBlackboxReadRequest(read) && read.id == recorder.getId() &&
      !recorder.isRecording()) {
    uint32_t last = uint32_t(read.first) + read.count;
    next = read.first;
    end = uint16_t(min<uint32_t>(last, recorder.getCount()));
  }

  // In volo il loop serve al controllo.
  if (!armed)
    sendRequested();
}

BlackboxSample Blackbox::makeSample(uint32_t nowUs) const {
  const Vec3 &setpoint = pid.getSetpoint();
  const Vec3 &gyro = imu.getGyro();

  BlackboxSample sample;
  sample.timeUs = nowUs;
  sample.roll = toAxis(setpoint.x, gyro.x, pid.getRollTerms());
  sample.pitch = toAxis(setpoint.y, gyro.y, pid.getPitchTerms());
  sample.yaw = toAxis(setpoint.z, gyro.z, pid.getYawTerms());

  const MotorCommands &outputs = motors.getOutputs();
  for (size_t m = 0; m < MOTOR_COUNT; m++)
    sample.motors[m] = outputs[m];

  return sample;
}

void Blackbox::logStop() {
  uint16_t count = recorder.getCount();
  bool full = count == recorder.getCapacity();

  logger.logInfo("Registrazione %u ferma: %u campioni (%.2f s)%s",
                 recorder.getId(), count, float(count) / rateHz,
                 full ? ", memoria piena" : "");
}

void Blackbox::sendStatus() {
  link.sendBlackboxStatus({recorder.getId(), recorder.getCount(),
                           recorder.getCapacity(), rateHz,
                           uint8_t(recorder.isRecording())});
}

void Blackbox::sendRequested() {
  const uint8_t *samples[BLACKBOX_SAMPLES_PER_FRAME];

  for (int frame = 0; frame < FRAMES_PER_LOOP && next < end; frame++) {
    uint8_t count = uint8_t(min<uint32_t>(end - next,
                                          BLACKBOX_SAMPLES_PER_FRAME));
    for (uint8_t s = 0; s < count; s++)
      samples[s] = recorder.getSample(next + s);

    // Senza posto si riprova al prossimo giro.
    if (!link.sendBlackboxData(recorder.getId(), next, samples, count))
      return;

    next += count;
  }
}
