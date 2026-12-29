#pragma once
#include <Wire.h>
#include "climate.h"

namespace climate {
class Monitor {
  static constexpr uint8_t airAddress = 0x44;
  static constexpr uint8_t firstProbe = 0x48;
  uint32_t started = 0;
  int phase = 0;
  bool pending = false;
  bool configured[3] = {};

  bool receive(uint8_t address, uint8_t *bytes, int size) {
    if (Wire.requestFrom(int(address), size) != size) return false;
    for (int i = 0; i < size; ++i) {
      int value = Wire.read();
      if (value < 0) return false;
      bytes[i] = value;
    }
    return true;
  }

  bool readProbe(uint8_t address, uint8_t reg, uint8_t *bytes, int size) {
    Wire.beginTransmission(address);
    Wire.write(reg);
    return Wire.endTransmission(false) == 0 && receive(address, bytes, size);
  }

  void sampleProbe(int index) {
    uint8_t address = firstProbe + index;
    uint8_t config, bytes[2];
    if (!configured[index]) {
      // TMP75 в непрерывном режиме, 12 бит. Первый отсчёт на следующем обходе.
      Wire.beginTransmission(address);
      Wire.write(0x01);
      Wire.write(0x60);
      configured[index] = Wire.endTransmission() == 0;
      readings.updateSurface(index, nullptr);
      return;
    }
    bool ok = readProbe(address, 1, &config, 1) && (config & 0x7f) == 0x60
              && readProbe(address, 0, bytes, 2);
    configured[index] = ok;
    readings.updateSurface(index, ok ? bytes : nullptr);
  }

public:
  Readings readings;

  // Вызывается после обновления ЦАП. За один шаг обслуживаем один датчик.
  void poll(uint32_t now) {
    if (phase == 0) {
      started = now;
      Wire.beginTransmission(airAddress);
      Wire.write(0xfd);
      pending = Wire.endTransmission() == 0;
    } else if (phase == 1) {
      if (now - started < 10) return;
      uint8_t bytes[6];
      readings.updateAir(pending && receive(airAddress, bytes, 6) ? bytes : nullptr);
    } else if (phase <= 4) {
      sampleProbe(phase - 2);
    } else {
      if (now - started >= 2000) phase = 0;
      return;
    }
    ++phase;
  }
};
}
