#include "touch.h"

#include <SPI.h>
#include <XPT2046_Touchscreen.h>

namespace {

constexpr int16_t SCREEN_W = 320;
constexpr int16_t SCREEN_H = 240;

// Pins come from platformio.ini build flags.
XPT2046_Touchscreen ts(TOUCH_CS_PIN, TOUCH_IRQ_PIN);

}  // namespace

namespace touch {

void begin() {
  // Touch shares the display's hardware SPI bus (SCLK 18 / MISO 19 / MOSI 23).
  ts.begin();
  ts.setRotation(1);  // match the display orientation
}

bool read(int16_t &sx, int16_t &sy) {
  if (!ts.touched()) return false;

  TS_Point p = ts.getPoint();
  if (p.z < TS_MIN_PRESSURE) return false;

#if TOUCH_DEBUG
  Serial.printf("touch raw x=%d y=%d z=%d\n", p.x, p.y, p.z);
#endif

  long x = map(p.x, TS_MIN_X, TS_MAX_X, 0, SCREEN_W);
  long y = map(p.y, TS_MIN_Y, TS_MAX_Y, 0, SCREEN_H);

#if TS_FLIP_X
  x = SCREEN_W - x;
#endif
#if TS_FLIP_Y
  y = SCREEN_H - y;
#endif

  sx = (int16_t)constrain(x, 0, SCREEN_W - 1);
  sy = (int16_t)constrain(y, 0, SCREEN_H - 1);
  return true;
}

}  // namespace touch
