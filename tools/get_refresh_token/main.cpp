/*******************************************************************
 * One-time helper to obtain a Spotify refresh token (on-device fallback).
 *
 * NOTE: Spotify now requires HTTPS redirect URIs, except loopback
 * (http://127.0.0.1:PORT/...). The ESP32 cannot receive a loopback redirect
 * from your browser, so this helper uses a MANUAL code-paste flow instead of
 * hosting the callback. (If you have Python, tools/get_refresh_token.py is
 * easier and fully automatic.)
 *
 * Spotify dashboard setup (one time):
 *   Add this EXACT Redirect URI to your app:
 *       http://127.0.0.1:8888/callback
 *
 * Usage:
 *   1. Copy include/secrets.h.example -> include/secrets.h and fill in
 *      WiFi + Spotify CLIENT_ID / CLIENT_SECRET (refresh token can stay blank).
 *   2. Build & flash:  pio run -e get_refresh_token -t upload -t monitor
 *   3. Open the authorize URL printed on the serial monitor in your browser,
 *      log in and approve.
 *   4. Your browser redirects to http://127.0.0.1:8888/callback?code=...
 *      The page won't load (nothing is listening) - that's expected. Copy the
 *      value of the "code" parameter from the browser's address bar.
 *   5. Paste that code into the serial monitor and press Enter.
 *   6. The refresh token is printed. Paste it into SPOTIFY_REFRESH_TOKEN in
 *      include/secrets.h.
 *******************************************************************/

#include <WiFi.h>
#include <WiFiClientSecure.h>

#include <SpotifyArduino.h>
#include <SpotifyArduinoCert.h>
#include <ArduinoJson.h>

#include "secrets.h"

// Loopback redirect URI accepted by Spotify. Must match the one registered in
// the Spotify dashboard EXACTLY.
const char *REDIRECT_URI = "http://127.0.0.1:8888/callback";
const char *REDIRECT_URI_ENC = "http%3A%2F%2F127.0.0.1%3A8888%2Fcallback";
const char *SCOPES_ENC =
    "user-read-playback-state%20user-read-currently-playing%20user-modify-playback-state";

WiFiClientSecure client;
SpotifyArduino spotify(client, SPOTIFY_CLIENT_ID, SPOTIFY_CLIENT_SECRET);

void printAuthorizeUrl() {
  Serial.println();
  Serial.println("1) Make sure this Redirect URI is registered in your Spotify app:");
  Serial.print("     ");
  Serial.println(REDIRECT_URI);
  Serial.println();
  Serial.println("2) Open this URL in your browser, log in and approve:");
  Serial.print("https://accounts.spotify.com/authorize?response_type=code&client_id=");
  Serial.print(SPOTIFY_CLIENT_ID);
  Serial.print("&scope=");
  Serial.print(SCOPES_ENC);
  Serial.print("&redirect_uri=");
  Serial.println(REDIRECT_URI_ENC);
  Serial.println();
  Serial.println("3) After approving, your browser goes to 127.0.0.1:8888/callback?code=...");
  Serial.println("   (the page will fail to load - that's fine). Copy the 'code' value");
  Serial.println("   from the address bar, paste it below and press Enter:");
  Serial.println();
}

String readCodeFromSerial() {
  String code = "";
  while (true) {
    while (Serial.available()) {
      char c = (char)Serial.read();
      if (c == '\n' || c == '\r') {
        if (code.length() > 0) {
          code.trim();
          return code;
        }
      } else {
        code += c;
      }
    }
    delay(10);
  }
}

void setup() {
  Serial.begin(115200);
  delay(200);

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("\nConnecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();
  Serial.print("Connected. IP address: ");
  Serial.println(WiFi.localIP());

  client.setCACert(spotify_server_cert);

  printAuthorizeUrl();

  String code = readCodeFromSerial();
  Serial.print("Exchanging code (");
  Serial.print(code.length());
  Serial.println(" chars) for tokens...");

  const char *refreshToken = spotify.requestAccessTokens(code.c_str(), REDIRECT_URI);
  if (refreshToken != nullptr && strlen(refreshToken) > 0) {
    Serial.println();
    Serial.println("================ REFRESH TOKEN ================");
    Serial.println(refreshToken);
    Serial.println("===============================================");
    Serial.println("Paste this into SPOTIFY_REFRESH_TOKEN in include/secrets.h");
  } else {
    Serial.println("Failed to get refresh token. Check the code and your credentials,");
    Serial.println("then reset the board to try again.");
  }
}

void loop() {
  delay(1000);
}
