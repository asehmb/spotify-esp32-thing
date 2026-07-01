#pragma once

#include <Arduino.h>
#include <WiFiClientSecure.h>
#include <SpotifyArduino.h>

// Snapshot of the currently playing track, copied out of the library's
// short-lived callback buffers so it stays valid after polling returns.
struct NowPlaying {
  bool valid = false;      // true when Spotify reported an active track
  bool isPlaying = false;  // play/pause state
  String trackName;
  String artistName;
  String albumName;
  String trackUri;         // used to detect track changes
  String albumArtUrl;      // smallest available album image
  long progressMs = 0;
  long durationMs = 0;
};

class SpotifyClient {
 public:
  SpotifyClient();

  // Sets the TLS root cert and performs the first access-token refresh.
  // Returns true if an access token was obtained.
  bool begin();

  // Polls the "currently playing" endpoint. Returns the HTTP status code
  // (200 = track returned, 204 = nothing playing). On 200, `out` is filled.
  int update(NowPlaying &out);

  // Player controls. Each returns true on success.
  bool play();
  bool pause();
  bool playPause(bool currentlyPlaying);  // toggles based on current state
  bool next();
  bool previous();
  bool setVolume(int percent);            // 0-100
  bool toggleShuffle();

 private:
  WiFiClientSecure client_;
  SpotifyArduino spotify_;
  bool shuffleOn_ = false;
};
