#include <Wire.h>
#include <SPI.h>
#include <DMD2.h>
#include <RTClib.h>

// ============================================================
// RTC
// ============================================================

RTC_DS3231 rtc;

// ============================================================
// BLUETOOTH (HARDWARE SERIAL)
//
// HC-05 TXD -> D0 (RX)
// HC-05 RXD <- D1 (TX)  via voltage divider (1k / 2k)
//
// !! Unplug HC-05 from D0 while uploading code !!
// ============================================================

#define bluetooth Serial

// ============================================================
// 32x16 HUB12 MATRIX
//
// OE  -> D9
// A   -> D6
// B   -> D7
// C   -> NC
// CLK -> D13
// LAT -> D8
// R   -> D11
// G   -> NC
// D   -> NC
// ============================================================

SoftDMD dmd(
  1,
  1,
  9,      // OE
  6,      // A
  7,      // B
  8,      // LAT
  13,     // CLK
  11      // DATA
);

// ============================================================
// DISPLAY GEOMETRY
// ============================================================

#define PANEL_W   32
#define PANEL_H   16

#define DIGIT_W   6
#define DIGIT_H   10
#define COLON_W   2
#define GAP       1     // space between every element

// Fine-tune if your panel looks shifted (in pixels).
//   OFFSET_X: negative = move left,  positive = move right
//   OFFSET_Y: negative = move up,    positive = move down
#define OFFSET_X  0
#define OFFSET_Y  0

// ============================================================
// 6 x 10 DIGIT FONT
// ============================================================

const byte digits[10][10] = {

  // 0
  { 0b111111, 0b111111, 0b110011, 0b110011, 0b110011,
    0b110011, 0b110011, 0b110011, 0b111111, 0b111111 },

  // 1
  { 0b001100, 0b001100, 0b011100, 0b011100, 0b001100,
    0b001100, 0b001100, 0b001100, 0b111111, 0b111111 },

  // 2
  { 0b111111, 0b111111, 0b000011, 0b000011, 0b111111,
    0b111111, 0b110000, 0b110000, 0b111111, 0b111111 },

  // 3
  { 0b111111, 0b111111, 0b000011, 0b000011, 0b111111,
    0b111111, 0b000011, 0b000011, 0b111111, 0b111111 },

  // 4
  { 0b110011, 0b110011, 0b110011, 0b110011, 0b111111,
    0b111111, 0b000011, 0b000011, 0b000011, 0b000011 },

  // 5
  { 0b111111, 0b111111, 0b110000, 0b110000, 0b111111,
    0b111111, 0b000011, 0b000011, 0b111111, 0b111111 },

  // 6
  { 0b111111, 0b111111, 0b110000, 0b110000, 0b111111,
    0b111111, 0b110011, 0b110011, 0b111111, 0b111111 },

  // 7
  { 0b111111, 0b111111, 0b000011, 0b000011, 0b000110,
    0b001100, 0b011000, 0b011000, 0b011000, 0b011000 },

  // 8
  { 0b111111, 0b111111, 0b110011, 0b110011, 0b111111,
    0b111111, 0b110011, 0b110011, 0b111111, 0b111111 },

  // 9
  { 0b111111, 0b111111, 0b110011, 0b110011, 0b111111,
    0b111111, 0b000011, 0b000011, 0b111111, 0b111111 }
};

// ============================================================
// DRAW DIGIT
// ============================================================

void drawDigit(byte number, int x, int y) {

  for (int row = 0; row < DIGIT_H; row++) {
    for (int col = 0; col < DIGIT_W; col++) {
      if (digits[number][row] & (1 << (5 - col))) {
        dmd.setPixel(x + col, y + row);
      }
    }
  }
}

// ============================================================
// DRAW COLON
// ============================================================

void drawColon(int x, int y, bool visible) {

  if (!visible)
    return;

  dmd.setPixel(x,     y + 2);
  dmd.setPixel(x + 1, y + 2);
  dmd.setPixel(x,     y + 3);
  dmd.setPixel(x + 1, y + 3);

  dmd.setPixel(x,     y + 6);
  dmd.setPixel(x + 1, y + 6);
  dmd.setPixel(x,     y + 7);
  dmd.setPixel(x + 1, y + 7);
}

// ============================================================
// DISPLAY RTC TIME (12-hour, no AM/PM, always centered)
// ============================================================

void displayTime(bool colonVisible) {

  DateTime now = rtc.now();

  // 12-hour format: 0 -> 12, 13 -> 1 ...
  byte hour = now.hour() % 12;
  if (hour == 0)
    hour = 12;

  byte minute = now.minute();

  // Number of hour digits: "9:45" has 1, "12:45" has 2
  byte hourDigits = (hour >= 10) ? 2 : 1;

  // Space between hour and colon. With 1 hour digit it is 2 px so the
  // total width is even (24) and the margins are exactly equal.
  int hourGap = (hourDigits == 2) ? GAP : GAP + 1;

  // Total width of the whole time string, then center it
  //   "12:45" -> 6+1+6+1+2+1+6+1+6 = 30 px -> x = 1  (1 px left, 1 px right)
  //   " 9:45" -> 6+2+2+1+6+1+6     = 24 px -> x = 4  (4 px left, 4 px right)
  int totalW = (hourDigits - 1) * (DIGIT_W + GAP)  // tens-of-hour digit
             + DIGIT_W + hourGap                   // hour digit
             + COLON_W + GAP                       // colon
             + DIGIT_W + GAP + DIGIT_W;            // MM

  int x = (PANEL_W - totalW) / 2 + OFFSET_X;
  int y = (PANEL_H - DIGIT_H) / 2 + OFFSET_Y;      // = 3 (3 px top, 3 px bottom)

  dmd.clearScreen();

  // HH (no leading zero)
  if (hourDigits == 2) {
    drawDigit(hour / 10, x, y);
    x += DIGIT_W + GAP;
  }
  drawDigit(hour % 10, x, y);
  x += DIGIT_W + hourGap;

  // :
  drawColon(x, y, colonVisible);
  x += COLON_W + GAP;

  // MM
  drawDigit(minute / 10, x, y);
  x += DIGIT_W + GAP;
  drawDigit(minute % 10, x, y);
}

// ============================================================
// PRINT DATE/TIME
// ============================================================

void printTwoDigits(int v) {
  if (v < 10)
    bluetooth.print("0");
  bluetooth.print(v);
}

void printDateTime(DateTime t) {

  bluetooth.print(t.year());
  bluetooth.print("-");
  printTwoDigits(t.month());
  bluetooth.print("-");
  printTwoDigits(t.day());
  bluetooth.print(" ");
  printTwoDigits(t.hour());
  bluetooth.print(":");
  printTwoDigits(t.minute());
  bluetooth.print(":");
  printTwoDigits(t.second());
  bluetooth.println();
}

// ============================================================
// UPDATE RTC FROM BLUETOOTH
// Format: TIME,YYYY,MM,DD,hh,mm,ss
// ============================================================

void updateRTC(String data) {

  int year, month, day, hour, minute, second;

  int result = sscanf(
    data.c_str(),
    "TIME,%d,%d,%d,%d,%d,%d",
    &year, &month, &day, &hour, &minute, &second
  );

  if (result != 6) {
    bluetooth.print("FORMAT_ERROR: [");
    bluetooth.print(data);
    bluetooth.println("]");
    return;
  }

  if (
    year < 2000 || year > 2099 ||
    month < 1   || month > 12  ||
    day < 1     || day > 31    ||
    hour < 0    || hour > 23   ||
    minute < 0  || minute > 59 ||
    second < 0  || second > 59
  ) {
    bluetooth.println("INVALID_TIME");
    return;
  }

  bluetooth.print("OLD RTC: ");
  printDateTime(rtc.now());

  rtc.adjust(DateTime(year, month, day, hour, minute, second));

  delay(100);

  bluetooth.print("NEW RTC: ");
  printDateTime(rtc.now());

  bluetooth.println("SYNC_OK");

  // Immediately update matrix
  displayTime(true);
}

// ============================================================
// BLUETOOTH RECEIVE
// Command ends on newline, or after 200 ms of silence
// ============================================================

String rxBuffer = "";
unsigned long lastRxTime = 0;

void processBluetooth() {

  while (bluetooth.available()) {

    char c = bluetooth.read();
    lastRxTime = millis();

    if (c == '\r' || c == '\n') {
      if (rxBuffer.length() > 0) {
        updateRTC(rxBuffer);
        rxBuffer = "";
      }
      continue;
    }

    // Printable ASCII only
    if (c >= 32 && c <= 126 && rxBuffer.length() < 50) {
      rxBuffer += c;
    }
  }

  // No newline received? Process after 200 ms of silence
  if (rxBuffer.length() > 0 && millis() - lastRxTime > 200) {
    updateRTC(rxBuffer);
    rxBuffer = "";
  }
}

// ============================================================
// SETUP
// ============================================================

void setup() {

  bluetooth.begin(9600);

  rxBuffer.reserve(51);

  // RTC
  Wire.begin();

  if (!rtc.begin()) {
    bluetooth.println("RTC NOT FOUND");
    while (1) {
      delay(1000);
    }
  }

  if (rtc.lostPower()) {
    bluetooth.println("RTC LOST POWER - SET TO COMPILE TIME");
    rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
  }

  // Matrix
  dmd.begin();
  dmd.setBrightness(255);
  dmd.clearScreen();

  displayTime(true);

  bluetooth.println("32x16 CLOCK READY");
}

// ============================================================
// LOOP
// ============================================================

void loop() {

  processBluetooth();

  // Blink colon every second
  static unsigned long lastBlink = 0;
  static bool colonState = true;

  if (millis() - lastBlink >= 1000) {

    lastBlink = millis();
    colonState = !colonState;

    displayTime(colonState);
  }
}
