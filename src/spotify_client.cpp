#include "spotify_client.h"

#include <functional>

#include <SpotifyArduinoCert.h>

#include "secrets.h"

// SpotifyArduino's currentlyPlaying callback is a plain function pointer and
// cannot capture state, so we route the result through this file-scope pointer.
static NowPlaying *g_target = nullptr;

static void currentlyPlayingCallback(CurrentlyPlaying current) {
  if (g_target == nullptr) {
    return;
  }

  NowPlaying &np = *g_target;
  np.valid = true;
  np.isPlaying = current.isPlaying;
  np.progressMs = current.progressMs;
  np.durationMs = current.durationMs;

  np.trackName = current.trackName ? current.trackName : "";
  np.albumName = current.albumName ? current.albumName : "";
  np.trackUri = current.trackUri ? current.trackUri : "";

  // Join up to the first couple of artist names.
  np.artistName = "";
  for (int i = 0; i < current.numArtists; i++) {
    if (current.artists[i].artistName == nullptr) {
      continue;
    }
    if (np.artistName.length() > 0) {
      np.artistName += ", ";
    }
    np.artistName += current.artists[i].artistName;
  }

  // Library keeps the smallest images last; grab the smallest for a thumbnail.
  np.albumArtUrl = "";
  if (current.numImages > 0) {
    const char *url = current.albumImages[current.numImages - 1].url;
    if (url != nullptr) {
      np.albumArtUrl = url;
    }
  }
}

SpotifyClient::SpotifyClient()
    : spotify_(client_, SPOTIFY_CLIENT_ID, SPOTIFY_CLIENT_SECRET,
               SPOTIFY_REFRESH_TOKEN) {}

bool SpotifyClient::begin() {
  client_.setCACert(spotify_server_cert);
  return spotify_.refreshAccessToken();
}

int SpotifyClient::update(NowPlaying &out) {
  NowPlaying fresh;  // start clean each poll
  g_target = &fresh;
  int status = spotify_.getCurrentlyPlaying(currentlyPlayingCallback);
  g_target = nullptr;

  if (status == 200) {
    out = fresh;  // fresh.valid == true
  } else {
    out.valid = false;
  }
  return status;
}

// TLS handshakes to the Spotify API occasionally fail on the ESP32 (e.g.
// start_ssl_client: -76) under transient network/memory conditions. Retrying
// the request a couple of times makes control commands reliable.
static bool withRetry(std::function<bool()> fn, int attempts = 3) {
  for (int i = 0; i < attempts; i++) {
    if (fn()) {
      return true;
    }
    delay(200);
  }
  return false;
}

bool SpotifyClient::play() {
  return withRetry([this]() { return spotify_.play(); });
}

bool SpotifyClient::pause() {
  return withRetry([this]() { return spotify_.pause(); });
}

bool SpotifyClient::playPause(bool currentlyPlaying) {
  return currentlyPlaying ? pause() : play();
}

bool SpotifyClient::next() {
  return withRetry([this]() { return spotify_.nextTrack(); });
}

bool SpotifyClient::previous() {
  return withRetry([this]() { return spotify_.previousTrack(); });
}

bool SpotifyClient::setVolume(int percent) {
  if (percent < 0) percent = 0;
  if (percent > 100) percent = 100;
  return withRetry([this, percent]() { return spotify_.setVolume(percent); });
}

bool SpotifyClient::toggleShuffle() {
  shuffleOn_ = !shuffleOn_;
  bool desired = shuffleOn_;
  return withRetry([this, desired]() { return spotify_.toggleShuffle(desired); });
}
