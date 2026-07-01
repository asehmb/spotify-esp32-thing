#pragma once

#include <Arduino.h>

// ---------------------------------------------------------------------------
// Resistive touch (XPT2046) calibration.
//
// These map the raw 0-4095 ADC readings to the 320x240 screen in rotation 1.
// They vary slightly from panel to panel. To calibrate:
//   1. Build with -DTOUCH_DEBUG (or set TOUCH_DEBUG 1 below) and flash.
//   2. Touch the four corners and read the raw X/Y printed on the serial
//      monitor.
//   3. Put the min/max raw values you observed into the constants below.
//   4. Flip the axes if needed.
// ---------------------------------------------------------------------------

#ifndef TOUCH_DEBUG
#define TOUCH_DEBUG 0
#endif

// Raw ADC extents observed at the screen edges.
#ifndef TS_MIN_X
#define TS_MIN_X 250
#endif
#ifndef TS_MAX_X
#define TS_MAX_X 3850
#endif
#ifndef TS_MIN_Y
#define TS_MIN_Y 250
#endif
#ifndef TS_MAX_Y
#define TS_MAX_Y 3850
#endif

// Set to 1 if a given axis is mirrored relative to the display.
#ifndef TS_FLIP_X
#define TS_FLIP_X 0
#endif
#ifndef TS_FLIP_Y
#define TS_FLIP_Y 0
#endif

// Minimum pressure to register a real touch.
#ifndef TS_MIN_PRESSURE
#define TS_MIN_PRESSURE 300
#endif

namespace touch {

void begin();

// Returns true and fills sx/sy (screen coords) if the panel is being pressed.
bool read(int16_t &sx, int16_t &sy);

}  // namespace touch
