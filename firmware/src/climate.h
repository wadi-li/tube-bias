#pragma once
#include <math.h>
#include <stdint.h>

namespace climate {
constexpr int16_t missing = INT16_MIN;
constexpr int count = 10;
enum Field { Air, Humidity, DewPoint, Transformer, Left, Right,
             MaxAir, MaxTransformer, MaxLeft, MaxRight };

inline uint8_t crc8(const uint8_t *bytes) {
  uint8_t crc = 0xff;
  for (int i = 0; i < 2; ++i) {
    crc ^= bytes[i];
    for (int bit = 0; bit < 8; ++bit) {
      crc = (crc & 0x80) ? (crc << 1) ^ 0x31 : crc << 1;
    }
  }
  return crc;
}

inline float dewPoint(float air, float humidity) {
  // Приближение Магнуса для насыщения над водой.
  if (!(humidity > 0) || air < -40 || air > 60) return NAN;
  float gamma = logf(humidity / 100) + (17.62f * air) / (243.12f + air);
  return 243.12f * gamma / (17.62f - gamma);
}

struct Readings {
  int16_t data[count];

  Readings() {
    for (auto &item : data) item = missing;
  }

  void temperature(int field, int maximum, float degrees) {
    if (!isfinite(degrees)) {
      data[field] = missing;
      return;
    }
    data[field] = lroundf(degrees * 100);
    if (data[field] > data[maximum]) data[maximum] = data[field];
  }

  void updateAir(const uint8_t *bytes) {
    if (!bytes || crc8(bytes) != bytes[2] || crc8(bytes + 3) != bytes[5]) {
      data[Air] = data[Humidity] = data[DewPoint] = missing;
      return;
    }
    float air = -45.f + 175.f * ((bytes[0] << 8) | bytes[1]) / 65535.f;
    float rh = -6.f + 125.f * ((bytes[3] << 8) | bytes[4]) / 65535.f;
    rh = fmaxf(0, fminf(100, rh));
    temperature(Air, MaxAir, air);
    data[Humidity] = lroundf(rh * 100);
    float dew = dewPoint(air, rh);
    data[DewPoint] = isfinite(dew) ? lroundf(dew * 100) : missing;
  }

  void updateSurface(int index, const uint8_t *bytes) {
    float degrees = NAN;
    if (bytes && !(bytes[1] & 15)) {
      int raw = (bytes[0] << 4) | (bytes[1] >> 4);
      if (raw & 0x800) raw -= 4096;
      degrees = raw / 16.f;
      if (degrees < -55 || degrees > 125) degrees = NAN;
    }
    temperature(Transformer + index, MaxTransformer + index, degrees);
  }
};
}
