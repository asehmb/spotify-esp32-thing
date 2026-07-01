#include "ui.h"

#include <TFT_eSPI.h>

#ifndef ENABLE_ALBUM_ART
#define ENABLE_ALBUM_ART 1
#endif

#if ENABLE_ALBUM_ART
#include <HTTPClient.h>
#include <TJpg_Decoder.h>
#include <WiFiClientSecure.h>
#endif

namespace {

TFT_eSPI tft;

// ---- Theme ----------------------------------------------------------------
constexpr uint16_t COL_BG = TFT_BLACK;
constexpr uint16_t COL_TEXT = TFT_WHITE;
constexpr uint16_t COL_DIM = 0x8410;        // grey
constexpr uint16_t COL_ACCENT = 0x07E0;     // spotify-ish green
constexpr uint16_t COL_BTN = 0x2104;        // dark grey button face
constexpr uint16_t COL_BTN_HI = 0x4208;     // highlighted button
constexpr uint16_t COL_PROGRESS = 0x07E0;
constexpr uint16_t COL_PROGRESS_BG = 0x39E7;

// ---- Layout (320x240 landscape) ------------------------------------------
constexpr int16_t SCREEN_W = 320;
constexpr int16_t SCREEN_H = 240;

constexpr int16_t ART_X = 10;
constexpr int16_t ART_Y = 10;
constexpr int16_t ART_FRAME = 96;
constexpr int16_t ART_IMG = 64;  // spotify smallest image size

constexpr int16_t TEXT_X = ART_X + ART_FRAME + 12;
constexpr int16_t TITLE_Y = 14;
constexpr int16_t ARTIST_Y = 48;
constexpr int16_t ALBUM_Y = 74;

constexpr int16_t PROG_X = 10;
constexpr int16_t PROG_Y = 118;
constexpr int16_t PROG_W = SCREEN_W - 2 * PROG_X;
constexpr int16_t PROG_H = 8;
constexpr int16_t TIME_Y = PROG_Y + PROG_H + 4;

// Main control row.
constexpr int16_t ROW1_Y = 150;
constexpr int16_t ROW1_H = 48;
// Secondary control row.
constexpr int16_t ROW2_Y = ROW1_Y + ROW1_H + 6;
constexpr int16_t ROW2_H = 30;

struct ButtonRect {
  UiButton id;
  int16_t x, y, w, h;
};

// Three wide buttons on row 1, three on row 2.
const ButtonRect kButtons[] = {
    {BTN_PREV, 10, ROW1_Y, 96, ROW1_H},
    {BTN_PLAYPAUSE, 112, ROW1_Y, 96, ROW1_H},
    {BTN_NEXT, 214, ROW1_Y, 96, ROW1_H},
    {BTN_VOLDOWN, 10, ROW2_Y, 96, ROW2_H},
    {BTN_SHUFFLE, 112, ROW2_Y, 96, ROW2_H},
    {BTN_VOLUP, 214, ROW2_Y, 96, ROW2_H},
};
constexpr int kNumButtons = sizeof(kButtons) / sizeof(kButtons[0]);

// Cached state so we only do expensive redraws when something changes.
String g_lastTrackUri = "\x01";  // sentinel so first draw always redraws
bool g_lastIsPlaying = false;
int g_lastProgressPct = -1;
bool g_chromeDrawn = false;

const ButtonRect *rectFor(UiButton id) {
  for (int i = 0; i < kNumButtons; i++) {
    if (kButtons[i].id == id) return &kButtons[i];
  }
  return nullptr;
}

String truncateToWidth(const String &text, int font, int maxW) {
  if (tft.textWidth(text, font) <= maxW) return text;
  String t = text;
  while (t.length() > 1 && tft.textWidth(t + "...", font) > maxW) {
    t.remove(t.length() - 1);
  }
  return t + "...";
}

void formatTime(long ms, char *buf, size_t n) {
  long totalSec = ms / 1000;
  long m = totalSec / 60;
  long s = totalSec % 60;
  snprintf(buf, n, "%ld:%02ld", m, s);
}

// ---- Button icon drawing --------------------------------------------------
void drawPrevIcon(int16_t cx, int16_t cy) {
  tft.fillTriangle(cx + 8, cy - 9, cx + 8, cy + 9, cx - 2, cy, COL_TEXT);
  tft.fillTriangle(cx, cy - 9, cx, cy + 9, cx - 10, cy, COL_TEXT);
  tft.fillRect(cx - 13, cy - 9, 3, 18, COL_TEXT);
}

void drawNextIcon(int16_t cx, int16_t cy) {
  tft.fillTriangle(cx - 8, cy - 9, cx - 8, cy + 9, cx + 2, cy, COL_TEXT);
  tft.fillTriangle(cx, cy - 9, cx, cy + 9, cx + 10, cy, COL_TEXT);
  tft.fillRect(cx + 10, cy - 9, 3, 18, COL_TEXT);
}

void drawPlayIcon(int16_t cx, int16_t cy) {
  tft.fillTriangle(cx - 7, cy - 11, cx - 7, cy + 11, cx + 11, cy, COL_ACCENT);
}

void drawPauseIcon(int16_t cx, int16_t cy) {
  tft.fillRect(cx - 9, cy - 11, 6, 22, COL_ACCENT);
  tft.fillRect(cx + 3, cy - 11, 6, 22, COL_ACCENT);
}

void drawButtonFace(const ButtonRect &b, bool highlight) {
  uint16_t face = highlight ? COL_BTN_HI : COL_BTN;
  tft.fillRoundRect(b.x, b.y, b.w, b.h, 8, face);
  tft.drawRoundRect(b.x, b.y, b.w, b.h, 8, COL_DIM);

  int16_t cx = b.x + b.w / 2;
  int16_t cy = b.y + b.h / 2;

  switch (b.id) {
    case BTN_PREV:
      drawPrevIcon(cx, cy);
      break;
    case BTN_NEXT:
      drawNextIcon(cx, cy);
      break;
    case BTN_PLAYPAUSE:
      if (g_lastIsPlaying) {
        drawPauseIcon(cx, cy);
      } else {
        drawPlayIcon(cx, cy);
      }
      break;
    case BTN_VOLDOWN:
      tft.setTextDatum(MC_DATUM);
      tft.setTextColor(COL_TEXT, face);
      tft.drawString("VOL -", cx, cy, 2);
      break;
    case BTN_VOLUP:
      tft.setTextDatum(MC_DATUM);
      tft.setTextColor(COL_TEXT, face);
      tft.drawString("VOL +", cx, cy, 2);
      break;
    case BTN_SHUFFLE:
      tft.setTextDatum(MC_DATUM);
      tft.setTextColor(COL_TEXT, face);
      tft.drawString("SHUFFLE", cx, cy, 2);
      break;
    default:
      break;
  }
}

void drawAllButtons() {
  for (int i = 0; i < kNumButtons; i++) {
    drawButtonFace(kButtons[i], false);
  }
}

void drawArtPlaceholder() {
  tft.fillRoundRect(ART_X, ART_Y, ART_FRAME, ART_FRAME, 6, COL_BTN);
  tft.drawRoundRect(ART_X, ART_Y, ART_FRAME, ART_FRAME, 6, COL_DIM);
  // Simple music note glyph.
  int16_t cx = ART_X + ART_FRAME / 2;
  int16_t cy = ART_Y + ART_FRAME / 2;
  tft.fillCircle(cx - 6, cy + 12, 6, COL_DIM);
  tft.fillCircle(cx + 12, cy + 8, 6, COL_DIM);
  tft.fillRect(cx, cy - 18, 3, 30, COL_DIM);
  tft.fillRect(cx + 15, cy - 22, 3, 30, COL_DIM);
  tft.fillRect(cx, cy - 22, 18, 4, COL_DIM);
}

#if ENABLE_ALBUM_ART
bool tjpgOutput(int16_t x, int16_t y, uint16_t w, uint16_t h, uint16_t *bitmap) {
  if (y >= tft.height()) return false;
  tft.pushImage(x, y, w, h, bitmap);
  return true;
}

bool fetchAndDrawAlbumArt(const String &url) {
  if (url.isEmpty()) return false;

  WiFiClientSecure secure;
  secure.setInsecure();  // image CDN (i.scdn.co); cert not pinned

  HTTPClient http;
  if (!http.begin(secure, url)) return false;

  int code = http.GET();
  if (code != HTTP_CODE_OK) {
    http.end();
    return false;
  }

  int len = http.getSize();
  if (len <= 0 || len > 24576) {  // cap at 24KB to protect RAM
    http.end();
    return false;
  }

  uint8_t *buf = (uint8_t *)malloc(len);
  if (buf == nullptr) {
    http.end();
    return false;
  }

  WiFiClient *stream = http.getStreamPtr();
  int read = 0;
  unsigned long start = millis();
  while (read < len && (millis() - start) < 8000) {
    if (stream->available()) {
      read += stream->readBytes(buf + read, len - read);
    } else {
      delay(1);
    }
  }
  http.end();

  bool ok = false;
  if (read == len) {
    int16_t ix = ART_X + (ART_FRAME - ART_IMG) / 2;
    int16_t iy = ART_Y + (ART_FRAME - ART_IMG) / 2;
    TJpgDec.setJpgScale(1);
    TJpgDec.setCallback(tjpgOutput);
    ok = (TJpgDec.drawJpg(ix, iy, buf, len) == JDR_OK);
  }
  free(buf);
  return ok;
}
#endif  // ENABLE_ALBUM_ART

void drawTrackText(const NowPlaying &np) {
  // Clear text region (right of the album art, above the progress bar).
  tft.fillRect(TEXT_X, 8, SCREEN_W - TEXT_X, 96, COL_BG);

  int textW = SCREEN_W - TEXT_X - 6;

  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(COL_TEXT, COL_BG);
  tft.drawString(truncateToWidth(np.trackName, 4, textW), TEXT_X, TITLE_Y, 4);

  tft.setTextColor(COL_ACCENT, COL_BG);
  tft.drawString(truncateToWidth(np.artistName, 2, textW), TEXT_X, ARTIST_Y, 2);

  tft.setTextColor(COL_DIM, COL_BG);
  tft.drawString(truncateToWidth(np.albumName, 2, textW), TEXT_X, ALBUM_Y, 2);
}

void drawProgress(const NowPlaying &np) {
  int pct = 0;
  if (np.durationMs > 0) {
    pct = (int)((np.progressMs * 100) / np.durationMs);
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
  }

  if (pct != g_lastProgressPct) {
    tft.fillRoundRect(PROG_X, PROG_Y, PROG_W, PROG_H, PROG_H / 2,
                      COL_PROGRESS_BG);
    int fill = (PROG_W * pct) / 100;
    if (fill > 0) {
      tft.fillRoundRect(PROG_X, PROG_Y, fill, PROG_H, PROG_H / 2, COL_PROGRESS);
    }
    g_lastProgressPct = pct;
  }

  // Time labels.
  char cur[12], dur[12];
  formatTime(np.progressMs, cur, sizeof(cur));
  formatTime(np.durationMs, dur, sizeof(dur));
  tft.fillRect(PROG_X, TIME_Y, PROG_W, 16, COL_BG);
  tft.setTextColor(COL_DIM, COL_BG);
  tft.setTextDatum(TL_DATUM);
  tft.drawString(cur, PROG_X, TIME_Y, 2);
  tft.setTextDatum(TR_DATUM);
  tft.drawString(dur, PROG_X + PROG_W, TIME_Y, 2);
}

}  // namespace

namespace ui {

void begin() {
#ifdef TFT_BL
  pinMode(TFT_BL, OUTPUT);
  digitalWrite(TFT_BL, TFT_BACKLIGHT_ON);
#endif
  tft.init();
  tft.setRotation(1);  // landscape, 320x240
  tft.setSwapBytes(true);  // required for correct TJpg_Decoder colors
  tft.fillScreen(COL_BG);
#if ENABLE_ALBUM_ART
  TJpgDec.setCallback(tjpgOutput);
#endif
}

void showStatus(const char *title, const char *detail) {
  g_chromeDrawn = false;
  tft.fillScreen(COL_BG);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(COL_TEXT, COL_BG);
  tft.drawString(title, SCREEN_W / 2, SCREEN_H / 2 - 14, 4);
  if (detail != nullptr) {
    tft.setTextColor(COL_DIM, COL_BG);
    tft.drawString(detail, SCREEN_W / 2, SCREEN_H / 2 + 16, 2);
  }
}

void drawIdle() {
  if (!g_chromeDrawn) {
    tft.fillScreen(COL_BG);
    drawArtPlaceholder();
    drawAllButtons();
    g_chromeDrawn = true;
  }
  tft.fillRect(TEXT_X, 8, SCREEN_W - TEXT_X, 96, COL_BG);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(COL_TEXT, COL_BG);
  tft.drawString("Nothing playing", TEXT_X, TITLE_Y, 4);
  tft.setTextColor(COL_DIM, COL_BG);
  tft.drawString("Start playback on a", TEXT_X, ARTIST_Y, 2);
  tft.drawString("Spotify device", TEXT_X, ALBUM_Y, 2);

  // Clear progress area.
  tft.fillRect(PROG_X, PROG_Y, PROG_W, PROG_H + 22, COL_BG);
  g_lastProgressPct = -1;
  g_lastTrackUri = "\x01";
}

void drawNowPlaying(const NowPlaying &np) {
  bool firstChrome = !g_chromeDrawn;
  if (firstChrome) {
    tft.fillScreen(COL_BG);
    drawAllButtons();
    g_chromeDrawn = true;
  }

  bool trackChanged = (np.trackUri != g_lastTrackUri);
  bool playStateChanged = (np.isPlaying != g_lastIsPlaying);

  if (trackChanged) {
    g_lastTrackUri = np.trackUri;
    drawTrackText(np);
    g_lastProgressPct = -1;  // force progress redraw
#if ENABLE_ALBUM_ART
    drawArtPlaceholder();
    fetchAndDrawAlbumArt(np.albumArtUrl);
#else
    drawArtPlaceholder();
#endif
  }

  if (playStateChanged || trackChanged) {
    g_lastIsPlaying = np.isPlaying;
    const ButtonRect *pp = rectFor(BTN_PLAYPAUSE);
    if (pp) drawButtonFace(*pp, false);
  }

  drawProgress(np);
}

void flashButton(UiButton b) {
  const ButtonRect *r = rectFor(b);
  if (r == nullptr) return;
  drawButtonFace(*r, true);
  delay(90);
  drawButtonFace(*r, false);
}

UiButton buttonAt(int16_t x, int16_t y) {
  for (int i = 0; i < kNumButtons; i++) {
    const ButtonRect &b = kButtons[i];
    if (x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h) {
      return b.id;
    }
  }
  return BTN_NONE;
}

}  // namespace ui
