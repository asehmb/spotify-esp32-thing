/*******************************************************************
 * Standalone display + touch self-test (no WiFi / no Spotify).
 *
 * Use this to verify wiring independent of the app:
 *   pio run -e display_test -t upload -t monitor
 *
 * Expected behavior:
 *   - Backlight turns on.
 *   - Screen cycles RED -> GREEN -> BLUE -> WHITE with a label on each.
 *   - Then shows a test pattern; touching the screen draws a green dot and
 *     prints raw touch coordinates to the serial monitor (useful for
 *     calibration).
 *
 * If the screen stays blank here too, it is a wiring / power / SPI-speed /
 * driver issue, not an application bug.
 *******************************************************************/

#include <Arduino.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <XPT2046_Touchscreen.h>

TFT_eSPI tft;
XPT2046_Touchscreen ts(TOUCH_CS_PIN, TOUCH_IRQ_PIN);

void fillWithLabel(uint16_t color, uint16_t textColor, const char *label) {
  tft.fillScreen(color);
  tft.setTextColor(textColor, color);
  tft.setTextDatum(MC_DATUM);
  tft.drawString(label, tft.width() / 2, tft.height() / 2, 4);
  Serial.printf("Screen: %s\n", label);
  delay(1200);
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\n--- Display self-test ---");

#ifdef TFT_BL
  pinMode(TFT_BL, OUTPUT);
  digitalWrite(TFT_BL, TFT_BACKLIGHT_ON);
  Serial.printf("Backlight pin %d driven %s\n", TFT_BL,
                TFT_BACKLIGHT_ON ? "HIGH" : "LOW");
#endif

  tft.init();
  tft.setRotation(1);
  tft.setSwapBytes(true);

  fillWithLabel(TFT_RED, TFT_WHITE, "RED");
  fillWithLabel(TFT_GREEN, TFT_BLACK, "GREEN");
  fillWithLabel(TFT_BLUE, TFT_WHITE, "BLUE");
  fillWithLabel(TFT_WHITE, TFT_BLACK, "WHITE");

  tft.fillScreen(TFT_BLACK);
  tft.drawRect(0, 0, tft.width(), tft.height(), TFT_WHITE);
  tft.fillRect(10, 10, 60, 60, TFT_RED);
  tft.fillRect(80, 10, 60, 60, TFT_GREEN);
  tft.fillRect(150, 10, 60, 60, TFT_BLUE);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setTextDatum(TL_DATUM);
  tft.drawString("Touch to test", 10, 90, 4);
  tft.drawString("Raw coords -> serial", 10, 120, 2);

  ts.begin();
  ts.setRotation(1);
  Serial.println("Setup done. Touch the screen.");
}

void loop() {
  if (ts.touched()) {
    TS_Point p = ts.getPoint();
    Serial.printf("touch raw x=%d y=%d z=%d\n", p.x, p.y, p.z);
    long sx = map(p.x, 250, 3850, 0, tft.width());
    long sy = map(p.y, 250, 3850, 0, tft.height());
    sx = constrain(sx, 0, tft.width() - 1);
    sy = constrain(sy, 0, tft.height() - 1);
    tft.fillCircle(sx, sy, 3, TFT_GREEN);
  }
  delay(20);
}
