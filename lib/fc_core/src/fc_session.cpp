#include "fc_session.h"

namespace fcp {

Session::Reply Session::handleFrame(uint8_t type, const uint8_t *payload,
                                    size_t length, uint32_t nowUs) {
  switch (type) {
  case HELLO: {
    uint8_t version;
    if (!decodeHello(payload, length, version))
      return Reply::None;

    // Ci colleghiamo anche se la versione è diversa: INFO dice al PC la
    // nostra, e sta all'interfaccia avvisare che non combaciano.
    connected = true;
    lastHelloUs = nowUs;
    return Reply::Info;
  }

  case SET_STREAMS: {
    SetStreamsMsg msg;
    if (!connected || !decodeSetStreams(payload, length, msg))
      return Reply::None;

    streams.imuHz = msg.imuHz > MAX_IMU_HZ ? MAX_IMU_HZ : msg.imuHz;
    streams.rcHz = msg.rcHz > MAX_RC_HZ ? MAX_RC_HZ : msg.rcHz;
    return Reply::None;
  }

  case SET_ALIGNMENT: {
    uint8_t alignment;
    if (!connected || !decodeSetAlignment(payload, length, alignment) ||
        alignment >= ALIGNMENT_COUNT)
      return Reply::None;

    hasAlignment = true;
    requestedAlignment = alignment;
    return Reply::None;
  }

  case SET_DEADBAND: {
    DeadbandMsg msg;
    if (!connected || !decodeSetDeadband(payload, length, msg) ||
        msg.deadband > MAX_DEADBAND || msg.yawDeadband > MAX_DEADBAND)
      return Reply::None;

    hasDeadband = true;
    requestedDeadband = msg;
    return Reply::None;
  }

  case SET_CHANNEL_MAP: {
    ChannelMapMsg msg;
    if (!connected || !decodeSetChannelMap(payload, length, msg) ||
        !isValidChannelMap(msg))
      return Reply::None;

    hasChannelMap = true;
    requestedChannelMap = msg;
    return Reply::None;
  }

  case SET_MOTOR_DIRECTION: {
    MotorDirectionMsg msg;
    if (!connected || !decodeSetMotorDirection(payload, length, msg) ||
        msg.motor >= MOTORS || msg.reversed > 1)
      return Reply::None;

    hasMotorDirection = true;
    requestedMotorDirection = msg;
    return Reply::None;
  }

  case SET_TUNING: {
    TuningMsg msg;
    if (!connected || !decodeSetTuning(payload, length, msg) ||
        !isValidTuning(msg))
      return Reply::None;

    hasTuning = true;
    requestedTuning = msg;
    return Reply::None;
  }

  case BLACKBOX_READ: {
    BlackboxReadMsg msg;
    if (!connected || !decodeBlackboxRead(payload, length, msg) ||
        msg.count == 0)
      return Reply::None;

    hasBlackboxRead = true;
    requestedBlackboxRead = msg;
    return Reply::None;
  }

  case CALIBRATE_GYRO:
    if (!connected || !decodeCalibrateGyro(payload, length))
      return Reply::None;

    hasGyroCalibration = true;
    return Reply::None;

  default:
    // Tipo che non conosciamo (magari di una versione più nuova): ignorato.
    return Reply::None;
  }
}

bool Session::takeAlignment(uint8_t &alignment) {
  if (!hasAlignment)
    return false;

  hasAlignment = false;
  alignment = requestedAlignment;
  return true;
}

bool Session::takeDeadband(DeadbandMsg &deadband) {
  if (!hasDeadband)
    return false;

  hasDeadband = false;
  deadband = requestedDeadband;
  return true;
}

bool Session::takeChannelMap(ChannelMapMsg &channelMap) {
  if (!hasChannelMap)
    return false;

  hasChannelMap = false;
  channelMap = requestedChannelMap;
  return true;
}

bool Session::takeMotorDirection(MotorDirectionMsg &direction) {
  if (!hasMotorDirection)
    return false;

  hasMotorDirection = false;
  direction = requestedMotorDirection;
  return true;
}

bool Session::takeTuning(TuningMsg &tuning) {
  if (!hasTuning)
    return false;

  hasTuning = false;
  tuning = requestedTuning;
  return true;
}

bool Session::takeBlackboxRead(BlackboxReadMsg &read) {
  if (!hasBlackboxRead)
    return false;

  hasBlackboxRead = false;
  read = requestedBlackboxRead;
  return true;
}

bool Session::takeGyroCalibration() {
  if (!hasGyroCalibration)
    return false;

  hasGyroCalibration = false;
  return true;
}

void Session::update(uint32_t nowUs) {
  // Sottrazione tra unsigned: funziona anche quando micros() riparte da zero,
  // come in Interval.
  if (connected && nowUs - lastHelloUs >= TIMEOUT_US)
    disconnect();
}

void Session::disconnect() {
  connected = false;
  streams = SetStreamsMsg{0, 0};
  hasBlackboxRead = false; // nessuno a cui mandare i campioni
}

} // namespace fcp
