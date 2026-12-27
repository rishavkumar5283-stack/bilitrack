#include <Wire.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <Adafruit_TCS34725.h>
#include <Preferences.h>

// ======================================
// HARDWARE CONNECTIONS
// ======================================

#define TFT_CS     5
#define TFT_RST    4
#define TFT_DC     2

#define TCS_SDA    21
#define TCS_SCL    22
#define TCS_LED    16

#define DARK_BUTTON  25
#define WHITE_BUTTON 26

// ======================================
// OBJECTS
// ======================================

Adafruit_ST7735 tft(TFT_CS, TFT_DC, TFT_RST);

Adafruit_TCS34725 tcs(
  TCS34725_INTEGRATIONTIME_50MS,
  TCS34725_GAIN_4X
);

Preferences prefs;

// ======================================
// DARK THEME COLOURS (RGB565)
// ======================================

#define BG       0x0000   // black background
#define CARD     0x18E3   // dark grey card
#define TEXT     0xFFFF   // white
#define SUBTEXT  0x9CF3   // light grey
#define GREEN    0x2EAB
#define RED      0xF9E7
#define BLUE     0x3D9F
#define PURPLE   0xB3BF

// ======================================
// SENSOR DATA
// ======================================

uint16_t r = 0;
uint16_t g = 0;
uint16_t b = 0;
uint16_t c = 0;

// CALIBRATION
float darkR = 0, darkG = 0, darkB = 0;
float whiteR = 1, whiteG = 1, whiteB = 1;

bool darkOK = false;
bool whiteOK = false;

// ======================================
// HEADER  (screen is 160x128 in landscape)
// ======================================

void drawHeader() {

  tft.fillScreen(BG);

  tft.setTextSize(2);
  tft.setTextColor(GREEN);
  tft.setCursor(26, 3);
  tft.print("BiliTrack");

  tft.drawFastHLine(5, 22, 150, GREEN);

  tft.setTextSize(1);
  tft.setTextColor(TEXT);
  tft.setCursor(8, 26);
  tft.print("NEONATAL JAUNDICE SCREEN");

  tft.setTextColor(SUBTEXT);
  tft.setCursor(29, 37);
  tft.print("HEALTHCARE & TECH");
}

// ======================================
// SENSOR VALUE CARDS
// ======================================

// Draws the fixed part of a card (only once)
void drawCard(int y, const char* label, uint16_t color) {

  tft.fillRoundRect(5, y, 150, 16, 4, CARD);
  tft.fillRoundRect(10, y + 3, 4, 10, 2, color);

  tft.setTextSize(1);
  tft.setTextColor(TEXT);
  tft.setCursor(21, y + 4);
  tft.print(label);
}

void drawCards() {

  drawCard(59,  "RED",   RED);
  drawCard(76,  "GREEN", GREEN);
  drawCard(93,  "BLUE",  BLUE);
  drawCard(110, "CLEAR", PURPLE);
}

// Redraws only the number, so the screen does not flicker
void drawValue(int y, uint16_t value, uint16_t color) {

  char text[6];
  snprintf(text, sizeof(text), "%5u", value);

  tft.setTextSize(2);
  tft.setTextColor(color, CARD);
  tft.setCursor(88, y);
  tft.print(text);
}

void showReadings() {

  drawValue(59,  r, RED);
  drawValue(76,  g, GREEN);
  drawValue(93,  b, BLUE);
  drawValue(110, c, PURPLE);
}

// ======================================
// CALIBRATION STATUS
// ======================================

void showStatus() {

  tft.setTextSize(1);

  tft.setTextColor(darkOK ? GREEN : SUBTEXT, BG);
  tft.setCursor(8, 48);
  tft.print("DARK:");
  tft.print(darkOK ? "OK" : "--");

  tft.setTextColor(whiteOK ? GREEN : SUBTEXT, BG);
  tft.setCursor(104, 48);
  tft.print("WHITE:");
  tft.print(whiteOK ? "OK" : "--");
}

// ======================================
// SENSOR READING
// ======================================

void readSensor() {

  tcs.getRawData(&r, &g, &b, &c);
}

// ======================================
// DARK CALIBRATION
// ======================================

void calibrateDark() {

  uint32_t sumR = 0;
  uint32_t sumG = 0;
  uint32_t sumB = 0;

  for (int i = 0; i < 10; i++) {

    readSensor();

    sumR += r;
    sumG += g;
    sumB += b;

    delay(100);
  }

  darkR = sumR / 10.0;
  darkG = sumG / 10.0;
  darkB = sumB / 10.0;

  darkOK = true;

  prefs.putFloat("darkR", darkR);
  prefs.putFloat("darkG", darkG);
  prefs.putFloat("darkB", darkB);
  prefs.putBool("darkOK", true);

  Serial.println("DARK CALIBRATION SAVED");
}

// ======================================
// WHITE CALIBRATION
// ======================================

void calibrateWhite() {

  uint32_t sumR = 0;
  uint32_t sumG = 0;
  uint32_t sumB = 0;

  for (int i = 0; i < 10; i++) {

    readSensor();

    sumR += r;
    sumG += g;
    sumB += b;

    delay(100);
  }

  whiteR = sumR / 10.0;
  whiteG = sumG / 10.0;
  whiteB = sumB / 10.0;

  whiteOK = true;

  prefs.putFloat("whiteR", whiteR);
  prefs.putFloat("whiteG", whiteG);
  prefs.putFloat("whiteB", whiteB);
  prefs.putBool("whiteOK", true);

  Serial.println("WHITE CALIBRATION SAVED");
}

// ======================================
// NORMALIZATION
// ======================================

float normalizeRGB(float raw, float dark, float white) {

  float range = white - dark;

  if (range <= 0) return 0;

  return constrain((raw - dark) / range, 0.0, 1.0);
}

// ======================================
// BUTTON CONTROL
// ======================================

void checkButtons() {

  static bool oldDark = HIGH;
  static bool oldWhite = HIGH;

  bool d = digitalRead(DARK_BUTTON);
  bool w = digitalRead(WHITE_BUTTON);

  if (oldDark == HIGH && d == LOW) {

    calibrateDark();
    showStatus();
  }

  if (oldWhite == HIGH && w == LOW) {

    calibrateWhite();
    showStatus();
  }

  oldDark = d;
  oldWhite = w;
}

// ======================================
// SENSOR ERROR
// ======================================

void sensorError() {

  tft.fillScreen(BG);

  tft.setTextSize(2);
  tft.setTextColor(RED);
  tft.setCursor(26, 30);
  tft.print("BiliTrack");

  tft.setTextSize(1);
  tft.setTextColor(TEXT);
  tft.setCursor(32, 64);
  tft.print("TCS SENSOR ERROR");

  tft.setTextColor(SUBTEXT);
  tft.setCursor(35, 82);
  tft.print("Check I2C wiring");
}

// ======================================
// SETUP
// ======================================

void setup() {

  Serial.begin(115200);

  Wire.begin(TCS_SDA, TCS_SCL);

  pinMode(TCS_LED, OUTPUT);
  digitalWrite(TCS_LED, HIGH);

  pinMode(DARK_BUTTON, INPUT_PULLUP);
  pinMode(WHITE_BUTTON, INPUT_PULLUP);

  // FLASH STORAGE
  prefs.begin("bilitrack", false);

  darkOK = prefs.getBool("darkOK", false);
  whiteOK = prefs.getBool("whiteOK", false);

  darkR = prefs.getFloat("darkR", 0);
  darkG = prefs.getFloat("darkG", 0);
  darkB = prefs.getFloat("darkB", 0);

  whiteR = prefs.getFloat("whiteR", 1);
  whiteG = prefs.getFloat("whiteG", 1);
  whiteB = prefs.getFloat("whiteB", 1);

  // TFT
  tft.initR(INITR_BLACKTAB);
  tft.setRotation(1);
  tft.setTextWrap(false);

  drawHeader();

  // TCS34725
  if (!tcs.begin()) {

    sensorError();

    Serial.println("TCS34725 NOT FOUND");

    while (true) {
      delay(100);
    }
  }

  Serial.println("========================");
  Serial.println("BILITRACK STARTED");
  Serial.println("TCS34725 CONNECTED");
  Serial.println("========================");

  drawCards();
  showStatus();
  showReadings();
}

// ======================================
// MAIN LOOP
// ======================================

void loop() {

  readSensor();

  showReadings();

  checkButtons();

  Serial.print("R: ");
  Serial.print(r);

  Serial.print(" G: ");
  Serial.print(g);

  Serial.print(" B: ");
  Serial.print(b);

  Serial.print(" C: ");
  Serial.println(c);

  if (darkOK && whiteOK) {

    Serial.print("Normalized RGB: ");
    Serial.print(normalizeRGB(r, darkR, whiteR), 3);
    Serial.print(", ");
    Serial.print(normalizeRGB(g, darkG, whiteG), 3);
    Serial.print(", ");
    Serial.println(normalizeRGB(b, darkB, whiteB), 3);
  }

  delay(150);
}
