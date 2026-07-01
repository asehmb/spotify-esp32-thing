#pragma once

#include <Arduino.h>

#include "spotify_client.h"

// Logical buttons rendered on the bottom of the screen.
enum UiButton {
  BTN_NONE = 0,
  BTN_PREV,
  BTN_PLAYPAUSE,
  BTN_NEXT,
  BTN_VOLDOWN,
  BTN_SHUFFLE,
  BTN_VOLUP,
};

namespace ui {

// Initializes the display, backlight and draws the static chrome.
void begin();

// Full-screen status / message (used during boot, WiFi, errors).
void showStatus(const char *title, const char *detail = nullptr);

// Draws the now-playing panel. When the track changed since the last call the
// text and album art are redrawn; otherwise only the dynamic bits (progress
// bar, play/pause icon) are refreshed to avoid flicker.
void drawNowPlaying(const NowPlaying &np);

// Shows a "nothing playing" placeholder while keeping the control buttons.
void drawIdle();

// Briefly highlights a pressed button for tactile feedback.
void flashButton(UiButton b);

// Returns which button (if any) contains the given screen coordinate.
UiButton buttonAt(int16_t x, int16_t y);

}  // namespace ui
