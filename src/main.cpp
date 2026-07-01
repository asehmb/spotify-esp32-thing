/*******************************************************************
 * ESP32 Spotify Controller
 *
 * A 2.8" SPI touchscreen remote for Spotify. Shows the currently
 * playing track + album art and controls playback over the Spotify
 * Web API (play/pause, next, previous, volume, shuffle).
 *
 * See README.md for wiring, the one-time refresh-token setup, and
 * touch calibration.
 *******************************************************************/

#include <Arduino.h>
#include <WiFi.h>

#include "secrets.h"
#include "spotify_client.h"
#include "touch.h"
#include "ui.h"

// How often to poll Spotify for the current track (ms).
static const unsigned long POLL_INTERVAL_MS = 4000;
// Quick follow-up poll after we issue a control command (ms).
static const unsigned long POST_ACTION_POLL_MS = 600;
// Debounce / minimum time between accepted touches (ms).
static const unsigned long TOUCH_DEBOUNCE_MS = 350;

SpotifyClient spotify;
NowPlaying current;

unsigned long lastPollAt = 0;
unsigned long pollAnchorMs = 0;  // millis() when `current` was last refreshed
unsigned long lastTouchAt = 0;
unsigned long lastProgressDrawAt = 0;
unsigned long nextPollDue = 0;

int localVolume = 50;  // best-effort local volume estimate (0-100)
bool haveValidTrack = false;

void connectWiFi() {
  ui::showStatus("Connecting WiFi", WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED) {
    delay(300);
    if (millis() - start > 30000) {
      ui::showStatus("WiFi failed", "Retrying...");
      WiFi.disconnect();
      delay(500);
      WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
      start = millis();
    }
  }
  Serial.print("WiFi connected, IP: ");
  Serial.println(WiFi.localIP());
}

void pollNowPlaying() {
  int status = spotify.update(current);
  lastPollAt = millis();
  pollAnchorMs = millis();

  if (status == 200 && current.valid) {
    haveValidTrack = true;
    ui::drawNowPlaying(current);
  } else if (status == 204) {
    haveValidTrack = false;
    ui::drawIdle();
  } else if (status < 0 || status >= 400) {
    Serial.printf("currentlyPlaying error status=%d\n", status);
    // Keep showing whatever we had; transient network/API hiccup.
  }
}

void schedulePoll(unsigned long delayMs) {
  nextPollDue = millis() + delayMs;
}

void handleButton(UiButton b) {
  if (b == BTN_NONE) return;
  ui::flashButton(b);

  bool actioned = true;
  switch (b) {
    case BTN_PREV:
      spotify.previous();
      break;
    case BTN_NEXT:
      spotify.next();
      break;
    case BTN_PLAYPAUSE:
      spotify.playPause(haveValidTrack && current.isPlaying);
      // Optimistic local toggle so the icon flips immediately.
      if (haveValidTrack) {
        current.isPlaying = !current.isPlaying;
        ui::drawNowPlaying(current);
      }
      break;
    case BTN_VOLDOWN:
      localVolume = max(0, localVolume - 10);
      spotify.setVolume(localVolume);
      break;
    case BTN_VOLUP:
      localVolume = min(100, localVolume + 10);
      spotify.setVolume(localVolume);
      break;
    case BTN_SHUFFLE:
      spotify.toggleShuffle();
      break;
    default:
      actioned = false;
      break;
  }

  if (actioned) {
    // Refresh immediately for snappy feedback, then schedule a corrective
    // poll since Spotify's state can lag slightly after a skip/seek.
    pollNowPlaying();
    schedulePoll(POST_ACTION_POLL_MS);
  }
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\nESP32 Spotify Controller booting...");

  ui::begin();
  touch::begin();

  connectWiFi();

  ui::showStatus("Spotify", "Authorizing...");
  if (!spotify.begin()) {
    ui::showStatus("Auth failed", "Check credentials");
    Serial.println("Spotify auth failed. Check client id/secret/refresh token.");
    // Keep trying so a transient failure recovers without a reflash.
    while (!spotify.begin()) {
      delay(5000);
    }
  }

  ui::showStatus("Spotify", "Loading...");
  pollNowPlaying();
  schedulePoll(POLL_INTERVAL_MS);
}

void loop() {
  // Reconnect WiFi if it dropped.
  if (WiFi.status() != WL_CONNECTED) {
    connectWiFi();
  }

  // Touch handling with debounce.
  int16_t tx, ty;
  if (touch::read(tx, ty)) {
    if (millis() - lastTouchAt > TOUCH_DEBOUNCE_MS) {
      lastTouchAt = millis();
      UiButton b = ui::buttonAt(tx, ty);
      handleButton(b);
    }
  }

  // Smoothly advance the progress bar between polls.
  if (haveValidTrack && current.isPlaying && current.durationMs > 0) {
    if (millis() - lastProgressDrawAt > 1000) {
      lastProgressDrawAt = millis();
      NowPlaying est = current;
      long elapsed = (long)(millis() - pollAnchorMs);
      est.progressMs = current.progressMs + elapsed;
      if (est.progressMs > est.durationMs) est.progressMs = est.durationMs;
      ui::drawNowPlaying(est);
    }
  }

  // Scheduled Spotify poll.
  if ((long)(millis() - nextPollDue) >= 0) {
    pollNowPlaying();
    schedulePoll(POLL_INTERVAL_MS);
  }

  delay(10);
}
