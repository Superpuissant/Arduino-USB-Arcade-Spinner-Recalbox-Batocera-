/*
 * Arduino USB Arcade Spinner - Dual Mode (Souris / Atari) + Recalbox / Batocera + Menu Config + EEPROM + 5 Mini-Jeux
 * Version Native Haute Définition OLED 128x64 (SH1106) + HID-Project
 * Câblage : Encodeur D0/D1 | OLED VCC=5V (ou A0), SCK=D3, SDA=D2 | Buzzer D9
 */
#include <avr/eeprom.h>
#include <HID-Project.h>

#define MOUSE_SIDE (1 << 3)
#define MOUSE_EXTRA (1 << 4)
#define OLED_VCC_PIN A0
#define SCREEN_ADDRESS 0x3C
#define BUZZER_PIN 9
#define SCREENSAVER_DELAY_MS 15000UL
#define TURBO_INTERVAL_MS 33
#define CONFIG_MENU_DELAY_MS 1500UL
#define EEPROM_MAGIC 0xA9
#define NUM_GAMES 5
#define NUM_CFG_ITEMS 9

#define STEERING_90_DEG_TICKS 512
#define CLUTCH_DIVISOR 3

enum HidMode : uint8_t { HID_MODE_MOUSE = 0,
                         HID_MODE_ATARI = 1 };
enum SysTarget : uint8_t { SYS_RECALBOX = 0,
                           SYS_BATOCERA = 1 };
enum ArcadeState : uint8_t {
  STATE_OFF = 0,
  STATE_MENU,
  STATE_BREAKOUT,
  STATE_PONG,
  STATE_LANDER,
  STATE_TEMPEST,
  STATE_HANGON,
  STATE_CONFIG,
};

void startBlink(uint8_t count, uint16_t durationMs = 80);
void switchHidMode(enum HidMode newMode);
int16_t iabs(int16_t v) {
  return (v < 0) ? -v : v;
}

uint8_t oledBuf[1024];
bool oledAvailable = false;
uint8_t soundVolume = 1;
bool invertDirection = false;
bool accelEnabled = false;
bool clutchOnAEnabled = false;
bool clutchActive = false;
bool settingsDirty = false;
enum SysTarget currentSys = SYS_RECALBOX;
int8_t lastDir = 0;
uint32_t lastMoveMs = 0;

const uint8_t FONT5X7[] PROGMEM = {
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x5F, 0x00, 0x00, 0x00, 0x07, 0x00, 0x07, 0x00,
  0x14, 0x7F, 0x14, 0x7F, 0x14, 0x24, 0x2A, 0x7F, 0x2A, 0x12, 0x23, 0x13, 0x08, 0x64, 0x62,
  0x36, 0x49, 0x55, 0x22, 0x50, 0x00, 0x05, 0x03, 0x00, 0x00, 0x00, 0x1C, 0x22, 0x41, 0x00,
  0x00, 0x41, 0x22, 0x1C, 0x00, 0x14, 0x08, 0x3E, 0x08, 0x14, 0x08, 0x08, 0x3E, 0x08, 0x08,
  0x00, 0x50, 0x30, 0x00, 0x00, 0x08, 0x08, 0x08, 0x08, 0x08, 0x00, 0x60, 0x60, 0x00, 0x00,
  0x20, 0x10, 0x08, 0x04, 0x02, 0x3E, 0x51, 0x49, 0x45, 0x3E, 0x00, 0x42, 0x7F, 0x40, 0x00,
  0x42, 0x61, 0x51, 0x49, 0x46, 0x21, 0x41, 0x45, 0x4B, 0x31, 0x18, 0x14, 0x12, 0x7F, 0x10,
  0x27, 0x45, 0x45, 0x45, 0x39, 0x3C, 0x4A, 0x49, 0x49, 0x30, 0x01, 0x71, 0x09, 0x05, 0x03,
  0x36, 0x49, 0x49, 0x49, 0x36, 0x06, 0x49, 0x49, 0x29, 0x1E, 0x00, 0x36, 0x36, 0x00, 0x00,
  0x00, 0x56, 0x36, 0x00, 0x00, 0x08, 0x14, 0x22, 0x41, 0x00, 0x14, 0x14, 0x14, 0x14, 0x14,
  0x00, 0x41, 0x22, 0x14, 0x08, 0x02, 0x01, 0x51, 0x09, 0x06, 0x32, 0x49, 0x79, 0x41, 0x3E,
  0x7E, 0x11, 0x11, 0x11, 0x7E, 0x7F, 0x49, 0x49, 0x49, 0x36, 0x3E, 0x41, 0x41, 0x41, 0x22,
  0x7F, 0x41, 0x41, 0x22, 0x1C, 0x7F, 0x49, 0x49, 0x49, 0x41, 0x7F, 0x09, 0x09, 0x09, 0x01,
  0x3E, 0x41, 0x49, 0x49, 0x7A, 0x7F, 0x08, 0x08, 0x08, 0x7F, 0x00, 0x41, 0x7F, 0x41, 0x00,
  0x20, 0x40, 0x41, 0x3F, 0x01, 0x7F, 0x08, 0x14, 0x22, 0x41, 0x7F, 0x40, 0x40, 0x40, 0x40,
  0x7F, 0x02, 0x0C, 0x02, 0x7F, 0x7F, 0x04, 0x08, 0x10, 0x7F, 0x3E, 0x41, 0x41, 0x41, 0x3E,
  0x7F, 0x09, 0x09, 0x09, 0x06, 0x3E, 0x41, 0x51, 0x21, 0x5E, 0x7F, 0x09, 0x19, 0x29, 0x46,
  0x46, 0x49, 0x49, 0x49, 0x31, 0x01, 0x01, 0x7F, 0x01, 0x01, 0x3F, 0x40, 0x40, 0x40, 0x3F,
  0x1F, 0x20, 0x40, 0x20, 0x1F, 0x3F, 0x40, 0x38, 0x40, 0x3F, 0x63, 0x14, 0x08, 0x14, 0x63,
  0x07, 0x08, 0x70, 0x08, 0x07, 0x61, 0x51, 0x49, 0x45, 0x43
};

// --- Synthétiseur Sonore ---
uint16_t sfxFreq = 0;
int16_t sfxSlide = 0;
uint8_t sfxTicks = 0;
bool sfxNoise = false;
const uint8_t* melPtr = nullptr;
uint8_t melLen = 0, melIdx = 0, melNoteTicks = 0;

const uint8_t MEL_LEVELUP[] PROGMEM = { 65, 2, 82, 2, 98, 2, 131, 2, 110, 2, 131, 2, 165, 3, 131, 2, 196, 6 };
const uint8_t MEL_GAMEOVER[] PROGMEM = { 78, 3, 73, 3, 69, 3, 65, 4, 0, 1, 62, 3, 58, 3, 49, 10 };
const uint8_t MEL_BOOT[] PROGMEM = { 65, 2, 82, 2, 98, 2, 131, 2, 98, 2, 131, 2, 165, 4, 0, 1 };
extern bool screensaverActive;

void hwToneStop() {
  TCCR1A = 0;
  TCCR1B = 0;
  PORTB &= ~_BV(5);
}
void hwToneSet(uint16_t freq) {
  if (soundVolume == 0 || freq < 50) {
    hwToneStop();
    return;
  }
  uint16_t top = (uint16_t)(2000000UL / freq) - 1;
  uint16_t duty = top >> (soundVolume == 1 ? 6 : (soundVolume == 2 ? 3 : 1));
  if (duty < 2) duty = 2;
  TCCR1A = _BV(COM1A1) | _BV(WGM11);
  TCCR1B = _BV(WGM13) | _BV(WGM12) | _BV(CS11);
  ICR1 = top;
  OCR1A = duty;
}
void sfxPlay(uint16_t freq, uint8_t ticks, int16_t slide = 0) {
  if (soundVolume == 0 || screensaverActive || melPtr != nullptr) return;
  sfxNoise = false;
  sfxFreq = freq;
  sfxTicks = ticks;
  sfxSlide = slide;
  hwToneSet(freq);
}
void sfxExplosion(uint8_t ticks = 12) {
  melPtr = nullptr;
  sfxPlay(160, ticks, -6);
  sfxNoise = true;
}
void playMelody(const uint8_t* progmemMel, uint8_t numNotes) {
  if (soundVolume == 0 || screensaverActive) return;
  sfxTicks = 0;
  sfxNoise = false;
  melPtr = progmemMel;
  melLen = numNotes;
  melIdx = melNoteTicks = 0;
}
void sfxUpdate() {
  if (melPtr != nullptr) {
    if (melNoteTicks == 0) {
      if (melIdx >= melLen) {
        melPtr = nullptr;
        hwToneStop();
        return;
      }
      uint16_t f = (uint16_t)pgm_read_byte(&melPtr[melIdx * 2]) << 3;
      melNoteTicks = pgm_read_byte(&melPtr[melIdx * 2 + 1]);
      melIdx++;
      f > 0 ? hwToneSet(f) : hwToneStop();
    }
    if (melNoteTicks > 0) melNoteTicks--;
    return;
  }
  if (sfxTicks == 0) return;
  if (--sfxTicks == 0) {
    sfxNoise = false;
    hwToneStop();
  } else if (sfxNoise) {
    uint16_t jitter = (uint16_t)((micros() ^ (sfxTicks * 73)) & 0x7F);
    int16_t base = (int16_t)sfxFreq + sfxSlide;
    sfxFreq = (uint16_t)((base < 55) ? 55 : base);
    hwToneSet(sfxFreq + jitter);
  } else if (sfxSlide != 0) {
    int16_t nextF = (int16_t)sfxFreq + sfxSlide;
    sfxFreq = (uint16_t)((nextF < 60) ? 60 : ((nextF > 4000) ? 4000 : nextF));
    hwToneSet(sfxFreq);
  }
}

// --- Pilote I2C & OLED 128x64 (SH1106) ---
bool i2cStart(uint8_t addr) {
  uint16_t t = 1000;
  TWCR = _BV(TWINT) | _BV(TWSTA) | _BV(TWEN);
  while (!(TWCR & _BV(TWINT)) && --t)
    ;
  if (!t) return false;
  TWDR = addr << 1;
  TWCR = _BV(TWINT) | _BV(TWEN);
  t = 1000;
  while (!(TWCR & _BV(TWINT)) && --t)
    ;
  return t && ((TWSR & 0xF8) == 0x18);
}
void i2cWrite(uint8_t data) {
  uint16_t t = 1000;
  TWDR = data;
  TWCR = _BV(TWINT) | _BV(TWEN);
  while (!(TWCR & _BV(TWINT)) && --t)
    ;
}
void i2cStop() {
  TWCR = _BV(TWINT) | _BV(TWSTO) | _BV(TWEN);
}
void oledCmd(uint8_t c) {
  if (i2cStart(SCREEN_ADDRESS)) {
    i2cWrite(0x00);
    i2cWrite(c);
  }
  i2cStop();
}
bool oledInit() {
  delay(100);
  DDRD &= ~(_BV(0) | _BV(1));
  PORTD |= _BV(0) | _BV(1);
  TWSR = 0;
  TWBR = 12;
  TWCR = _BV(TWEN);
  if (!i2cStart(SCREEN_ADDRESS)) {
    i2cStop();
    return false;
  }
  i2cStop();
  static const uint8_t initSeq[] PROGMEM = { 0xAE, 0xA8, 0x3F, 0xAD, 0x8B, 0x8D, 0x14, 0xA1, 0xC8, 0xDA, 0x12, 0x81, 0x7F, 0xA6, 0xAF };
  for (uint8_t i = 0; i < sizeof(initSeq); i++) oledCmd(pgm_read_byte(&initSeq[i]));
  return true;
}
void oledClear(bool borders = false) {
  memset(oledBuf, 0, 1024);
  if (borders) {
    memset(oledBuf, 0x01, 128);
    memset(oledBuf + 896, 0x80, 128);
  }
}
void oledDisplay() {
  if (!oledAvailable) return;
  for (uint8_t p = 0; p < 8; p++) {
    oledCmd(0xB0 + p);
    oledCmd(0x02);
    oledCmd(0x10);
    if (i2cStart(SCREEN_ADDRESS)) {
      i2cWrite(0x40);
      uint16_t base = (uint16_t)p << 7;
      for (uint8_t x = 0; x < 128; x++) i2cWrite(oledBuf[base + x]);
    }
    i2cStop();
  }
}
void oledPixel(int16_t x, int16_t y, bool on = true) {
  if ((uint16_t)x >= 128 || (uint16_t)y >= 64) return;
  uint16_t idx = ((y >> 3) << 7) + x;
  uint8_t mask = 1 << (y & 7);
  if (on) oledBuf[idx] |= mask;
  else oledBuf[idx] &= ~mask;
}
void oledRect(int16_t x, int16_t y, int16_t w, int16_t h, bool on = true) {
  for (int16_t i = x; i < x + w; i++)
    for (int16_t j = y; j < y + h; j++)
      oledPixel(i, j, on);
}
void oledLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1) {
  int16_t dx = iabs(x1 - x0), sx = x0 < x1 ? 1 : -1;
  int16_t dy = -iabs(y1 - y0), sy = y0 < y1 ? 1 : -1, err = dx + dy;
  for (;;) {
    oledPixel(x0, y0, true);
    if (x0 == x1 && y0 == y1) break;
    int16_t e2 = err << 1;
    if (e2 >= dy) {
      err += dy;
      x0 += sx;
    }
    if (e2 <= dx) {
      err += dx;
      y0 += sy;
    }
  }
}
void oledChar(int16_t x, int16_t y, char c, bool on = true) {
  if (c >= 'a' && c <= 'z') c -= 32;
  if (c < 32 || c > 90) c = 32;
  uint16_t base = (uint16_t)(c - 32) * 5;
  for (uint8_t col = 0; col < 5; col++) {
    uint8_t bits = pgm_read_byte(&FONT5X7[base + col]);
    for (uint8_t row = 0; row < 7; row++)
      if (bits & (1 << row)) oledPixel(x + col, y + row, on);
  }
}
void oledPrintP(int16_t x, int16_t y, const __FlashStringHelper* fstr, bool on = true) {
  PGM_P p = reinterpret_cast<PGM_P>(fstr);
  char c;
  while ((c = pgm_read_byte(p++)) != 0) {
    oledChar(x, y, c, on);
    x += 6;
  }
}
void oledHeader(const __FlashStringHelper* title, uint8_t x = 4) {
  oledClear();
  oledRect(0, 0, 128, 12);
  oledPrintP(x, 2, title, false);
}
void oledFooter(const __FlashStringHelper* msg) {
  oledRect(0, 51, 128, 1);
  oledPrintP(2, 55, msg);
}
void oledPrintIndexedP(int16_t x, int16_t y, const char* list, uint8_t idx, bool on = true) {
  while (idx--)
    while (pgm_read_byte(list++))
      ;
  oledPrintP(x, y, (const __FlashStringHelper*)list, on);
}
void oledPrintNum(int16_t x, int16_t y, uint16_t val, bool on = true) {
  char buf[5];
  uint8_t i = 5;
  do {
    buf[--i] = '0' + (val % 10);
    val /= 10;
  } while (val > 0);
  for (; i < 5; i++) {
    oledChar(x, y, buf[i], on);
    x += 6;
  }
}
void oledPrintOnOff(int16_t x, int16_t y, bool state, bool on = true) {
  oledPrintP(x, y, state ? F("ON") : F("OFF"), on);
}

void playBootLogo() {
  playMelody(MEL_BOOT, sizeof(MEL_BOOT) >> 1);
  if (!oledAvailable) return;
  for (uint8_t f = 0; f < 28; f++) {
    oledClear(true);
    for (uint8_t s = 0; s < 12; s++) {
      uint8_t dist = ((f * 5) + (s * 11)) & 63;
      int8_t dx = (s & 1) ? 1 : -1, dy = (s & 2) ? 1 : -1;
      int16_t sx = 64 + (dx * ((dist * ((s & 4) ? 3 : 2)) >> 1)), sy = 32 + (dy * (dist >> 1));
      oledPixel(sx, sy, true);
      if (dist > 28) oledPixel(sx + dx, sy, true);
    }
    int16_t shipX = f * 10, barW = (shipX > 112) ? 112 : shipX;
    if (barW > 8) {
      oledRect(8, 12, barW, 18);
      oledPrintP(46, 18, F("ARCADE"), false);
      if (barW < 112) oledRect(8 + barW, 12, 112 - barW, 18, false);
    }
    if (shipX < 126) {
      oledLine(shipX, 21, shipX - 8, 16);
      oledLine(shipX, 21, shipX - 8, 26);
      oledLine(shipX - 8, 16, shipX - 6, 21);
      oledLine(shipX - 8, 26, shipX - 6, 21);
    }
    if (f >= 12) {
      oledRect(38, 37, 52, 11, false);
      if (f < 20 || (f & 2)) oledPrintP(43, 39, F("SPINNER"), true);
      oledRect(24, 50, 80, 1, true);
    }
    oledDisplay();
    sfxUpdate();
    delay(25);
  }
}
// --- Profils & Tables PROGMEM ---
#define MENU_TICKS_PER_STEP 120
const uint16_t GAME_PPR[10] PROGMEM = { 72, 194, 256, 480, 533, 778, 1069, 1361, 1620, 1944 };
const uint16_t ATARI_PULSE_US[10] PROGMEM = { 250, 600, 1200, 2000, 3000, 4200, 5800, 7500, 9600, 12000 };
const uint8_t PROFILE_PCT[2][10] PROGMEM = {
  { 4, 10, 13, 25, 27, 40, 55, 70, 83, 100 },
  { 2, 5, 10, 17, 25, 35, 48, 63, 80, 100 }
};
const char MOUSE_NAMES_STR[] PROGMEM = "TEMPEST\0INT. 1\0TRON / DISCS\0BLASTEROIDS\0OMEGA / SEGA\0INT. 2\0INT. 3\0INT. 4\0ARKANOID\0PUCHI CARAT";
const char ATARI_NAMES_STR[] PROGMEM = "U-PRECIS\0TRES LENT\0LENT\0MOD-LENT\0MODERE\0STANDARD\0SOUTENU\0RAPIDE\0T-RAPIDE\0MAX";
const char CFG_LABELS_STR[] PROGMEM = "MODE\0PROFIL\0SYSTEME\0INVERSION\0ACCEL.\0PRECIS A\0TURBO\0VOLUME\0MINI-JEUX";

#define PIN_A 0
#define PIN_B 1
#define BTN_B 5
#define BTN_A 4
#define BTN_START 14
#define BTN_HOTKEY 15
#define BTN_SELECT 6
#define LED_RX 17
#define NUM_PROFILES 10
#define FP_SHIFT 8
#define POLL_INTERVAL_US 1000
#define ATARI_TICKS_PER_PULSE 6
#define ATARI_MAX_HOLD_US 25000UL
static const uint8_t BTN_PIN_TABLE[5] PROGMEM = { BTN_B, BTN_A, BTN_SELECT, BTN_START, BTN_HOTKEY };
static const uint8_t BTN_MAP_TABLE[5] PROGMEM = { MOUSE_LEFT, MOUSE_RIGHT, MOUSE_MIDDLE, MOUSE_EXTRA, MOUSE_SIDE };

volatile int16_t spinnerPos = 0;
uint8_t currentProfile = 8, currentAtariProfile = 5;
enum HidMode currentHidMode = HID_MODE_MOUSE;
bool turboFireEnabled = false, turboPulseState = false;
uint32_t lastTurboToggleMs = 0;
uint16_t currentGamePpr, currentAtariPulseUs;
int16_t atariTickAccum = 0, menuTickAccum = 0;
uint32_t holdLeftUntilUs = 0, holdRightUntilUs = 0;
bool leftKeyHeld = false, rightKeyHeld = false;
bool batoKeyHeld[4] = { false, false, false, false };
uint32_t lastActivityMs = 0, lastDemoSwitchMs = 0;
bool screensaverActive = false;
uint8_t screensaverMode = 0;

void loadSettingsFromEEPROM() {
  if (eeprom_read_byte((const uint8_t*)0) != EEPROM_MAGIC) return;
  uint8_t d[8];
  for (uint8_t i = 0; i < 8; i++) d[i] = eeprom_read_byte((const uint8_t*)(i + 1));
  if (d[0] <= HID_MODE_ATARI) currentHidMode = (enum HidMode)d[0];
  if (d[1] < NUM_PROFILES) currentProfile = d[1];
  if (d[2] < NUM_PROFILES) currentAtariProfile = d[2];
  if (d[3] <= 3) soundVolume = d[3];
  invertDirection = (d[4] == 1);
  accelEnabled = (d[5] == 1);
  clutchOnAEnabled = (d[6] == 1);
  if (d[7] <= SYS_BATOCERA) currentSys = (enum SysTarget)d[7];
}
void saveSettingsToEEPROM() {
  if (!settingsDirty) return;
  uint8_t vals[9] = {
    EEPROM_MAGIC, (uint8_t)currentHidMode, currentProfile, currentAtariProfile,
    soundVolume, (uint8_t)invertDirection, (uint8_t)accelEnabled,
    (uint8_t)clutchOnAEnabled, (uint8_t)currentSys
  };
  for (uint8_t i = 0; i < 9; i++) eeprom_update_byte((uint8_t*)i, vals[i]);
  settingsDirty = false;
}
int16_t readSpinnerDelta() {
  cli();
  int16_t raw = spinnerPos;
  spinnerPos = 0;
  sei();
  if (raw != 0) {
    int8_t curDir = (raw > 0) ? 1 : -1;
    uint32_t now = millis();
    int16_t aRaw = (raw > 0) ? raw : -raw;
    if (curDir != lastDir && aRaw == 1 && (now - lastMoveMs) > 40) return 0;
    lastDir = curDir;
    lastMoveMs = now;
    if (!screensaverActive) lastActivityMs = now;
  }
  return raw;
}
// --- 5 Mini-Jeux (Natifs 128 x 64) ---
const int8_t TUBE_OUT_X[8] PROGMEM = { 36, 52, 76, 92, 92, 76, 52, 36 };
const int8_t TUBE_OUT_Y[8] PROGMEM = { 20, 3, 3, 20, 44, 61, 61, 44 };
const int8_t TUBE_IN_X[8] PROGMEM = { 55, 60, 68, 73, 73, 68, 60, 55 };
const int8_t TUBE_IN_Y[8] PROGMEM = { 28, 23, 23, 28, 36, 41, 41, 36 };
const char GAME_TITLES_STR[] PROGMEM = "BREAKOUT\0PONG VS CPU\0LUNAR LANDER\0TEMPEST TUBE\0SUPER HANG-ON";
enum ArcadeState arcadeState = STATE_OFF;
uint8_t selectedGame = 0, selectedCfgItem = 0, gameLives = 3, gridCols[8], extraCounter = 0, invulnFrames = 0;
bool waitReleaseCombo = false, pendingFire = false, pendingAltFire = false, gameOver = false, actionActive = false;
uint32_t lastGameFrameMs = 0;
int16_t playerY = 24, gameTickAccum = 0, steerAngleTicks = 0, objX16, objY16, objVX16, objVY16, enemyY16, enemyVY16;
uint16_t gameScore = 0;

int16_t clampVal(int16_t v, int16_t lo, int16_t hi) {
  return (v < lo) ? lo : ((v > hi) ? hi : v);
}

void initBreakoutBricks() {
  static const uint8_t PATS[8] PROGMEM = { 0x7F, 0x55, 0x6B, 0x3E, 0x77, 0x49, 0x5D, 0x63 };
  uint16_t rnd = (uint16_t)(micros() ^ millis());
  for (uint8_t r = 0; r < 4; r++) {
    gridCols[r] = pgm_read_byte(&PATS[(rnd + r) & 7]);
    rnd >>= 3;
  }
  gridCols[4] = gridCols[0] & pgm_read_byte(&PATS[rnd & 7]);
}
void initGameVariables(uint8_t gameIdx) {
  uint8_t savedDiff = gridCols[0];
  gameScore = 0;
  gameLives = 3;
  gameOver = actionActive = false;
  playerY = 24;
  objX16 = objY16 = 0;
  gameTickAccum = steerAngleTicks = extraCounter = invulnFrames = 0;
  for (uint8_t i = 0; i < 8; i++) gridCols[i] = 0;
  if (gameIdx == 0) {
    playerY = 56;
    initBreakoutBricks();
    objX16 = 64 << 4;
    objY16 = 54 << 4;
    objVX16 = 20;
    objVY16 = -28;
    enemyY16 = 0;
  } else if (gameIdx == 1) {
    gridCols[0] = (savedDiff <= 2) ? savedDiff : 1;
    enemyY16 = 24 << 4;
    objX16 = 8 << 4;
    objY16 = 30 << 4;
    objVX16 = 36 + (gridCols[0] * 6);
    objVY16 = 20;
  } else if (gameIdx == 2) {
    objX16 = 20 << 4;
    objY16 = 6 << 4;
    objVX16 = 4;
    playerY = 0;
    enemyY16 = 220;
    gridCols[0] = 35 + (millis() & 63);
  } else if (gameIdx == 3) {
    playerY = 0;
    actionActive = true;
    gridCols[6] = 1;
  } else {
    playerY = 0;
    objVX16 = 0;
    enemyVY16 = 0;
    gridCols[0] = 20;
    gridCols[1] = 70;
    gridCols[2] = 42;
    gridCols[3] = 86;
    gridCols[4] = 0;
    gridCols[5] = screensaverActive ? 0 : 90;
    gridCols[6] = 75;
    gridCols[7] = 30;
  }
}
void releaseSystemKeys() {
  Keyboard.releaseAll();
  batoKeyHeld[0] = batoKeyHeld[1] = batoKeyHeld[2] = batoKeyHeld[3] = false;
}

void enterUiState(ArcadeState st) {
  arcadeState = st;
  screensaverActive = false;
  waitReleaseCombo = true;
  pendingFire = pendingAltFire = false;
  gameTickAccum = 0;
  Mouse.releaseAll();
  releaseAtariKeys();
}
void openArcadeMenu() {
  enterUiState(STATE_MENU);
  startBlink(3, 60);
  playMelody(MEL_LEVELUP, sizeof(MEL_LEVELUP) >> 1);
}
void openConfigMenu() {
  enterUiState(STATE_CONFIG);
  startBlink(2, 60);
  sfxPlay(780, 3, 120);
}
void launchSelectedGame(uint8_t gameIdx) {
  if (gameIdx == 1 && arcadeState != STATE_PONG) gridCols[0] = 1;
  initGameVariables(gameIdx);
  sfxPlay(660, 5, 90);
  arcadeState = (ArcadeState)(STATE_BREAKOUT + gameIdx);
}
void drawHudAndBorders() {
  oledClear(true);
  if (screensaverActive) {
    oledPrintP(4, 3, F("DEMO"));
    return;
  }
  if (gameOver) {
    oledPrintP(34, 22, F("GAME OVER"));
    oledPrintP(26, 36, F("SCORE : "));
    oledPrintNum(74, 36, gameScore);
    return;
  }
  oledPrintNum(4, 3, gameScore);
  for (uint8_t l = 0; l < gameLives; l++) oledRect(102 + (l * 6), 4, 4, 4);
}
void loseGameLife(bool demo) {
  if (gameLives > 1) {
    gameLives--;
    sfxExplosion(9);
  } else {
    gameOver = true;
    playMelody(MEL_GAMEOVER, sizeof(MEL_GAMEOVER) >> 1);
  }
}

// --- Jeu 1 : BREAKOUT ---
bool hitBreakoutBrick(int16_t bx, int16_t by) {
  if (by < 11 || by > 26 || bx < 8 || bx >= 120) return false;
  uint8_t col = (bx - 8) >> 4, row = (by - 11) >> 2;
  if (!(gridCols[row] & (1 << col))) return false;
  if (row == 0 && (gridCols[4] & (1 << col))) {
    gridCols[4] &= ~(1 << col);
    gameScore += 5;
    sfxPlay(920, 2);
  } else {
    gridCols[row] &= ~(1 << col);
    gameScore += 10 + ((3 - row) * 5);
    sfxPlay(580 + ((3 - row) * 90), 3);
    if (gridCols[6] == 0 && ((micros() ^ millis()) & 3) == 0) {
      gridCols[6] = 15 + (col << 4);
      gridCols[7] = 13 + (row << 2);
    }
  }
  if ((gridCols[0] | gridCols[1] | gridCols[2] | gridCols[3]) == 0) {
    initBreakoutBricks();
    actionActive = false;
    playMelody(MEL_LEVELUP, sizeof(MEL_LEVELUP) >> 1);
  }
  return true;
}
void tickBreakout(int16_t moveSteps, bool fire, bool demo) {
  uint8_t padW = (gridCols[5] == 1) ? 24 : 16;
  int16_t maxPadX = 124 - padW;
  if (demo) {
    playerY = clampVal(playerY + clampVal(((objX16 >> 4) - (padW >> 1)) - playerY, -4, 4), 4, maxPadX);
    fire = true;
  } else playerY = clampVal(playerY + moveSteps, 4, maxPadX);
  extraCounter++;
  if (gameOver) {
    if (fire) {
      demo ? initGameVariables(0) : launchSelectedGame(0);
      return;
    }
    drawHudAndBorders();
    oledDisplay();
    return;
  }
  if (fire && actionActive && gridCols[5] == 2 && steerAngleTicks == 0) {
    enemyY16 = playerY + (padW >> 1);
    steerAngleTicks = 56;
    sfxPlay(1100, 2, -140);
  }
  if (steerAngleTicks > 0) {
    if (steerAngleTicks > 4) {
      steerAngleTicks -= 4;
      if (hitBreakoutBrick(enemyY16, steerAngleTicks)) steerAngleTicks = 0;
    } else steerAngleTicks = 0;
  }
  if (gridCols[6] > 0) {
    gridCols[7] += 1;
    if (gridCols[7] >= 56 && gridCols[7] <= 61 && gridCols[6] >= (playerY - 2) && gridCols[6] <= (playerY + padW + 2)) {
      gridCols[5] = (uint8_t)(((micros() ^ extraCounter) % 3) + 1);
      gridCols[6] = 0;
      gameScore += 50;
      sfxPlay(880, 4, 120);
    } else if (gridCols[7] >= 62) gridCols[6] = 0;
  }
  if (!actionActive) {
    objX16 = (playerY + (padW >> 1)) << 4;
    objY16 = 55 << 4;
    if (fire) {
      actionActive = true;
      objVX16 = (extraCounter & 1) ? 18 : -18;
      objVY16 = -28;
      sfxPlay(520, 3, 60);
    }
  } else {
    objX16 += objVX16;
    objY16 += objVY16;
    int16_t bx = objX16 >> 4, by = objY16 >> 4;
    if (bx <= 3) {
      objX16 = 3 << 4;
      objVX16 = -objVX16;
      sfxPlay(310, 2);
    } else if (bx >= 123) {
      objX16 = 123 << 4;
      objVX16 = -objVX16;
      sfxPlay(310, 2);
    }
    if (by <= 10) {
      objY16 = 10 << 4;
      objVY16 = -objVY16;
      sfxPlay(330, 2);
    }
    if (objVY16 > 0 && by >= 56 && by <= 60 && bx >= (playerY - 1) && bx <= (playerY + padW + 1)) {
      objY16 = 56 << 4;
      objVX16 = clampVal((bx - (playerY + (padW >> 1))) * 4, -34, 34);
      if (objVX16 > -5 && objVX16 < 5) objVX16 = (objVX16 >= 0) ? 6 : -6;
      objVY16 = clampVal(-objVY16 - 1, -44, -22);
      sfxPlay(480, 3);
    }
    if (by > 61) {
      if (gridCols[5] == 3) {
        gridCols[5] = 0;
        objY16 = 60 << 4;
        objVY16 = -objVY16;
        sfxPlay(740, 4, 150);
      } else {
        actionActive = false;
        gridCols[5] = gridCols[6] = 0;
        objVY16 = -28;
        loseGameLife(demo);
      }
    } else if (hitBreakoutBrick(bx, by)) objVY16 = -objVY16;
  }
  drawHudAndBorders();
  if (!gameOver) {
    oledRect(2, 9, 124, 1);
    oledRect(2, 9, 1, 54);
    oledRect(125, 9, 1, 54);
    for (uint8_t r = 0; r < 4; r++)
      for (uint8_t c = 0; c < 7; c++)
        if (gridCols[r] & (1 << c)) {
          int16_t bx = 8 + (c << 4), by = 11 + (r << 2);
          oledRect(bx, by, 14, 3);
          if (r == 0 && (gridCols[4] & (1 << c))) oledRect(bx + 1, by + 1, 12, 1, false);
        }
    if (gridCols[6] > 0) {
      oledRect(gridCols[6] - 3, gridCols[7] - 1, 7, 3);
      oledPixel(gridCols[6], gridCols[7], false);
    }
    if (steerAngleTicks > 0) oledRect(enemyY16, steerAngleTicks, 1, 3);
    if (gridCols[5] == 3) {
      for (uint8_t sx = 4 + (extraCounter & 2); sx < 124; sx += 4) oledRect(sx, 62, 2, 1);
    }
    oledRect(playerY, 58, padW, 3);
    if (gridCols[5] == 2) {
      oledPixel(playerY + 1, 57, true);
      oledPixel(playerY + padW - 2, 57, true);
    }
    oledRect((objX16 >> 4) - 1, (objY16 >> 4) - 1, 2, 2);
  }
  oledDisplay();
}
// --- Jeu 2 : PONG ---
void tickPong(int16_t moveSteps, bool fire, bool altFire, bool demo) {
  playerY = demo ? clampVal(playerY + clampVal(((objY16 >> 4) - 6) - playerY, -4, 4), 2, 49) : clampVal(playerY + moveSteps, 2, 49);
  uint8_t diff = demo ? 1 : gridCols[0];
  if (demo) fire = true;
  if (gameOver) {
    if (fire) {
      demo ? initGameVariables(1) : launchSelectedGame(1);
      return;
    }
  } else if (!actionActive) {
    if (altFire && !demo) {
      gridCols[0] = (gridCols[0] + 1) % 3;
      diff = gridCols[0];
      sfxPlay(550 + (diff * 150), 2);
    }
    objX16 = 8 << 4;
    objY16 = (playerY + 6) << 4;
    if (fire) {
      actionActive = true;
      objVX16 = 36 + (diff * 6);
      sfxPlay(500, 3);
    }
  } else {
    objX16 += objVX16;
    objY16 += objVY16;
    int16_t bx = objX16 >> 4, by = objY16 >> 4;
    if (by <= 2 || by >= 60) {
      objY16 = (by <= 2 ? 2 : 60) << 4;
      objVY16 = -objVY16;
      sfxPlay(310, 2);
    }
    int16_t cpuSpd = 22 + (diff * 11);
    enemyY16 = clampVal(enemyY16 + clampVal(((by - 6) << 4) - enemyY16, -cpuSpd, cpuSpd), 2 << 4, 49 << 4);
    int16_t ey = enemyY16 >> 4, maxBallSpd = 62 + (diff * 8);
    if (objVX16 < 0 && bx <= 6 && bx >= 3 && by >= (playerY - 1) && by <= (playerY + 13)) {
      objX16 = 6 << 4;
      objVX16 = clampVal(-objVX16 + 3, 28, maxBallSpd);
      objVY16 = (by - (playerY + 6)) * 6;
      sfxPlay(520, 3);
    }
    if (objVX16 > 0 && bx >= 120 && bx <= 123 && by >= (ey - 1) && by <= (ey + 13)) {
      objX16 = 120 << 4;
      objVX16 = clampVal(-objVX16 - 3, -maxBallSpd, -28);
      objVY16 = (by - (ey + 6)) * (5 + diff);
      sfxPlay(420, 3);
    }
    if (bx < 0) {
      actionActive = false;
      loseGameLife(demo);
    } else if (bx > 127) {
      gameScore += 100 * (diff + 1);
      actionActive = false;
      playMelody(MEL_LEVELUP, sizeof(MEL_LEVELUP) >> 1);
    }
  }
  drawHudAndBorders();
  if (!gameOver) {
    if (!screensaverActive) oledPrintP(46, 3, (diff == 0) ? F("A:FAC") : ((diff == 1) ? F("A:MOY") : F("A:DUR")));
    for (uint8_t y = 3; y < 61; y += 6) oledRect(64, y, 1, 3);
    oledRect(4, playerY, 2, 13);
    oledRect(122, enemyY16 >> 4, 2, 13);
    oledRect(objX16 >> 4, objY16 >> 4, 3, 3);
  }
  oledDisplay();
}

// --- Jeu 3 : LUNAR LANDER ---
void tickLander(int16_t moveSteps, bool fire) {
  playerY = clampVal(playerY + moveSteps, 0, 12);
  int16_t padX = gridCols[0];
  bool rcsLeft = false, rcsRight = false;

  if (gameOver) {
    if (fire) {
      uint16_t s = gameScore;
      launchSelectedGame(2);
      if (actionActive) gameScore = s;
      return;
    }
  } else {
    if (extraCounter & 1) objVY16 += 1;
    if (playerY > 0 && enemyY16 > 0) {
      objVY16 -= (playerY + 2) >> 2;
      int16_t nf = enemyY16 - ((playerY + 3) >> 2);
      enemyY16 = (nf > 0) ? nf : 0;
      if ((extraCounter & 1) == 0) sfxPlay(85 + (playerY * 14) + ((millis() & 31)), 2);
    }
    extraCounter++;
    if (fire && enemyY16 > 0) {
      if ((objX16 >> 4) < (padX + 6)) {
        objVX16 += 2;
        rcsLeft = true;
      } else {
        objVX16 -= 2;
        rcsRight = true;
      }
      enemyY16--;
      sfxPlay(240, 2);
    }
    objX16 += objVX16;
    objY16 += objVY16;
    int16_t sx = objX16 >> 4, sy = objY16 >> 4;
    if (sx < 16) {
      objX16 = 16 << 4;
      objVX16 = -objVX16;
    } else if (sx > 118) {
      objX16 = 118 << 4;
      objVX16 = -objVX16;
    }
    if (sy < 4) {
      objY16 = 4 << 4;
      objVY16 = 0;
    }
    // Collision avec le relief montagneux à côté de la piste (y >= 49) ou atterrissage (y >= 54)
    bool hitMountain = (sy >= 48) && (sx < (padX - 4) || (sx + 7) > (padX + 23));
    if (sy >= 54 || hitMountain) {
      gameOver = true;
      if (!hitMountain && sx >= (padX - 2) && (sx + 7) <= (padX + 21) && objVY16 <= 26) {
        actionActive = true;
        gameScore += 100 + (uint16_t)enemyY16;
        playMelody(MEL_BOOT, sizeof(MEL_BOOT) >> 1);
      } else {
        actionActive = false;
        gameScore = 0;
        sfxExplosion(16);
      }
    }
  }

  oledClear(true);
  if (gameOver) {
    if (actionActive) {
      oledPrintP(32, 12, F("REUSSI !"));
      oledPrintP(24, 28, F("SCORE : "));
      oledPrintNum(72, 28, gameScore);
      oledPrintP(22, 46, F("[B : SUIVANT]"));
    } else {
      oledPrintP(36, 16, F("CRASH LUNAIRE"));
      oledPrintP(22, 38, F("[B : REJOUER]"));
    }
    oledDisplay();
    return;
  }

  // Jauges carburant & poussée + HUD
  oledRect(2, 10, 5, 48);
  oledRect(3, 11, 3, 46, false);
  uint8_t fuelH = (uint8_t)(((uint16_t)enemyY16 * 46) >> 8);
  if (fuelH > 0) oledRect(3, 57 - fuelH, 3, fuelH);
  if (playerY > 0 && enemyY16 > 0) oledRect(9, 57 - (playerY * 3), 3, playerY * 3);
  oledPrintNum(18, 3, gameScore);
  oledPrintP(86, 3, F("V:"));
  oledPrintNum(98, 3, (objVY16 > 0) ? (uint16_t)objVY16 : 0);

  // Relief lunaire accidenté autour de la piste plate
  int16_t pL = padX - 2, pR = padX + 21;
  oledLine(15, 60, 24, 49);
  oledLine(24, 49, (pL > 26) ? pL : 26, 60);
  oledRect(pL, 59, 23, 2);
  if ((extraCounter & 4) == 0) {
    oledPixel(pL, 58, true);
    oledPixel(pR - 1, 58, true);
  }
  oledLine(pR, 60, (pR < 110) ? pR + 10 : 112, 48);
  oledLine((pR < 110) ? pR + 10 : 112, 48, 127, 60);

  // Module lunaire + flamme principale + flammes latérales RCS
  int16_t sx = objX16 >> 4, sy = objY16 >> 4;
  oledRect(sx + 1, sy, 5, 4);
  oledLine(sx + 1, sy + 4, sx, sy + 6);
  oledLine(sx + 5, sy + 4, sx + 6, sy + 6);
  if (playerY > 0 && enemyY16 > 0) oledRect(sx + 3, sy + 5, 1, (playerY > 6) ? 5 : 3);
  if (rcsLeft) oledRect(sx - 3, sy + 1, 3, 2);
  if (rcsRight) oledRect(sx + 7, sy + 1, 3, 2);

  oledDisplay();
}

// --- Jeu 4 : TEMPEST TUBE ---
void getTubeLanePos(uint8_t lane, uint8_t depth, int16_t& x, int16_t& y) {
  uint8_t n1 = lane & 7, n2 = (lane + 1) & 7;
  int16_t ox = ((int16_t)pgm_read_byte(&TUBE_OUT_X[n1]) + (int16_t)pgm_read_byte(&TUBE_OUT_X[n2])) >> 1;
  int16_t oy = ((int16_t)pgm_read_byte(&TUBE_OUT_Y[n1]) + (int16_t)pgm_read_byte(&TUBE_OUT_Y[n2])) >> 1;
  int16_t ix = ((int16_t)pgm_read_byte(&TUBE_IN_X[n1]) + (int16_t)pgm_read_byte(&TUBE_IN_X[n2])) >> 1;
  int16_t iy = ((int16_t)pgm_read_byte(&TUBE_IN_Y[n1]) + (int16_t)pgm_read_byte(&TUBE_IN_Y[n2])) >> 1;
  x = ix + (((ox - ix) * (int16_t)depth) >> 7);
  y = iy + (((oy - iy) * (int16_t)depth) >> 7);
}
void tickTempest(int16_t moveSteps, bool fire, bool zapper, bool demo) {
  if (demo) {
    uint8_t maxDepth = 0;
    int8_t targetLane = -1;
    for (uint8_t e = 0; e < 3; e++)
      if (gridCols[e] > maxDepth) {
        maxDepth = gridCols[e];
        targetLane = gridCols[e + 3] & 7;
      }
    if (targetLane >= 0 && (extraCounter & 1) == 0) {
      int8_t diff = (targetLane - (int8_t)playerY + 8) & 7;
      if (diff > 0 && diff <= 4) playerY = (playerY + 1) & 7;
      else if (diff > 4) playerY = (playerY + 7) & 7;
    }
    fire = ((extraCounter & 3) == 0);
  } else if (moveSteps != 0) {
    playerY = (playerY + moveSteps) & 7;
    sfxPlay(240 + (playerY * 25), 1);
  }
  if (steerAngleTicks > 0) steerAngleTicks--;
  if (gameOver) {
    if (fire) {
      demo ? initGameVariables(3) : launchSelectedGame(3);
      return;
    }
  } else {
    if (zapper && actionActive && !demo) {
      actionActive = false;
      steerAngleTicks = 4;
      for (uint8_t e = 0; e < 3; e++)
        if (gridCols[e] > 0) {
          gridCols[e] = 0;
          gameScore += 25;
        }
      sfxPlay(1200, 10, -100);
    }
    if (fire) {
      if (objX16 == 0) {
        objX16 = 120;
        objVX16 = playerY;
        sfxPlay(980, 2, -90);
      } else if (objY16 == 0 && objX16 < 90) {
        objY16 = 120;
        objVY16 = playerY;
        sfxPlay(980, 2, -90);
      }
    }
    if (objX16 > 0) objX16 = (objX16 > 11) ? (objX16 - 11) : 0;
    if (objY16 > 0) objY16 = (objY16 > 11) ? (objY16 - 11) : 0;
    if (++extraCounter >= ((gameScore > 400) ? 14 : ((gameScore > 150) ? 19 : 25))) {
      extraCounter = 0;
      for (uint8_t e = 0; e < 3; e++)
        if (gridCols[e] == 0) {
          gridCols[e] = 5;
          uint8_t r = (uint8_t)(micros() ^ millis());
          gridCols[e + 3] = (r & 7) | ((r & 0x30) == 0x30 ? 0x08 : 0);
          break;
        }
    }
    uint8_t enemySpeed = (gameScore > 500) ? 4 : 3;
    for (uint8_t e = 0; e < 3; e++) {
      if (gridCols[e] > 0) {
        uint8_t lane = gridCols[e + 3] & 7;
        bool isPulsar = (gridCols[e + 3] & 0x08) != 0;
        gridCols[e] += enemySpeed;
        bool hit = (objX16 > 0 && objVX16 == lane && iabs((int16_t)objX16 - (int16_t)gridCols[e]) <= 14);
        if (hit) objX16 = 0;
        else if (objY16 > 0 && objVY16 == lane && iabs((int16_t)objY16 - (int16_t)gridCols[e]) <= 14) {
          hit = true;
          objY16 = 0;
        }
        if (hit) {
          gridCols[e] = 0;
          gameScore += isPulsar ? 50 : 25;
          sfxPlay(420, 3, 70);
          continue;
        }
        if (gridCols[e] >= 124) {
          gridCols[e] = 0;
          if (lane == (uint8_t)playerY) {
            actionActive = true;
            loseGameLife(demo);
          } else {
            gridCols[e] = 110;
            gridCols[e + 3] = ((lane + 1) & 7) | (gridCols[e + 3] & 0x08);
          }
        }
      }
    }
  }
  drawHudAndBorders();
  if (!gameOver) {
    if (actionActive && !screensaverActive) oledPrintP(4, 50, F("A:ZAP"));
    for (uint8_t i = 0; i < 8; i++) {
      uint8_t n = (i + 1) & 7;
      oledLine(pgm_read_byte(&TUBE_OUT_X[i]), pgm_read_byte(&TUBE_OUT_Y[i]), pgm_read_byte(&TUBE_OUT_X[n]), pgm_read_byte(&TUBE_OUT_Y[n]));
      oledLine(pgm_read_byte(&TUBE_IN_X[i]), pgm_read_byte(&TUBE_IN_Y[i]), pgm_read_byte(&TUBE_IN_X[n]), pgm_read_byte(&TUBE_IN_Y[n]));
      oledLine(pgm_read_byte(&TUBE_OUT_X[i]), pgm_read_byte(&TUBE_OUT_Y[i]), pgm_read_byte(&TUBE_IN_X[i]), pgm_read_byte(&TUBE_IN_Y[i]));
      if (steerAngleTicks > 0 && ((i + steerAngleTicks) & 1)) {
        int16_t zx, zy;
        getTubeLanePos(i, 64, zx, zy);
        oledLine(64, 32, zx, zy);
      }
    }
    uint8_t p1 = playerY & 7, p2 = (playerY + 1) & 7;
    int16_t px, py, tipX, tipY;
    int16_t ox1 = pgm_read_byte(&TUBE_OUT_X[p1]), oy1 = pgm_read_byte(&TUBE_OUT_Y[p1]);
    int16_t ox2 = pgm_read_byte(&TUBE_OUT_X[p2]), oy2 = pgm_read_byte(&TUBE_OUT_Y[p2]);
    getTubeLanePos(playerY, 124, px, py);
    getTubeLanePos(playerY, 102, tipX, tipY);
    oledLine(ox1, oy1, tipX, tipY);
    oledLine(ox2, oy2, tipX, tipY);
    oledLine(ox1, oy1, px, py);
    oledLine(ox2, oy2, px, py);
    int16_t sx, sy;
    if (objX16 > 0) {
      getTubeLanePos(objVX16, objX16, sx, sy);
      oledRect(sx - 1, sy - 1, 3, 3);
    }
    if (objY16 > 0) {
      getTubeLanePos(objVY16, objY16, sx, sy);
      oledRect(sx - 1, sy - 1, 3, 3);
    }
    for (uint8_t e = 0; e < 3; e++) {
      if (gridCols[e] > 0) {
        getTubeLanePos(gridCols[e + 3] & 7, gridCols[e], sx, sy);
        bool isPulsar = (gridCols[e + 3] & 0x08) != 0;
        if (isPulsar && (extraCounter & 2)) {
          oledLine(sx - 3, sy, sx + 3, sy);
          oledLine(sx, sy - 3, sx, sy + 3);
        } else {
          oledLine(sx - 2, sy - 2, sx + 2, sy + 2);
          oledLine(sx - 2, sy + 2, sx + 2, sy - 2);
        }
      }
    }
  }
  oledDisplay();
}
// --- Jeu 5 : SUPER HANG-ON ---
int16_t getHangOnRoadX(int16_t y, int16_t horizonY) {
  int16_t invDy = 62 - y, span = 62 - horizonY, ratio = (invDy << 4) / span;
  return 64 + ((objY16 * ratio * ratio) >> 8);
}
void tickHangOn(int16_t rawDelta, bool gasHeld, bool recenter, bool demo) {
  static uint8_t subSecTicks = 0, cpZ = 0, cpBanner = 0;
  static uint16_t nextCpScore = 500;
  if (recenter && !demo && !gameOver) {
    steerAngleTicks = 0;
    sfxPlay(700, 2, 80);
  }
  if (demo) {
    int16_t targetX = 0;
    for (uint8_t m = 0; m < 2; m++)
      if (gridCols[m] > 50) {
        int16_t mx = (int16_t)gridCols[m + 2] - 64;
        if (iabs(playerY - mx) < 16) targetX = (mx > 0) ? -22 : 22;
      }
    int16_t desiredSteer = ((targetX - playerY) * 18) + (objY16 * 10);
    steerAngleTicks = clampVal(steerAngleTicks + clampVal(desiredSteer - steerAngleTicks, -45, 45), -STEERING_90_DEG_TICKS, STEERING_90_DEG_TICKS);
    gasHeld = true;
  } else steerAngleTicks = clampVal(steerAngleTicks + (-rawDelta), -STEERING_90_DEG_TICKS, STEERING_90_DEG_TICKS);
  int16_t effSteer = (iabs(steerAngleTicks) <= 24) ? 0 : steerAngleTicks;
  if (invulnFrames > 0) invulnFrames--;
  if (gameOver) {
    if (gasHeld) {
      cpZ = cpBanner = subSecTicks = 0;
      nextCpScore = 500;
      demo ? initGameVariables(4) : launchSelectedGame(4);
      return;
    }
    drawHudAndBorders();
    oledDisplay();
    return;
  }
  if (gridCols[5] > 0) {
    cpZ = cpBanner = subSecTicks = 0;
    nextCpScore = 500;
    if (gridCols[5] == 90 || gridCols[5] == 60 || gridCols[5] == 30) sfxPlay(440, 4);
    if (--gridCols[5] == 0) sfxPlay(880, 8);
    gasHeld = false;
    objX16 = (gridCols[5] == 0) ? 25 : 0;
  } else {
    // Décompte du chrono (30 frames de 33 ms ≈ 1 seconde)
    if (!demo && ++subSecTicks >= 30) {
      subSecTicks = 0;
      if (gridCols[7] > 0) {
        gridCols[7]--;
        if (gridCols[7] <= 5 && gridCols[7] > 0) sfxPlay(950, 2);
      }
      if (gridCols[7] == 0) {
        gameOver = true;
        playMelody(MEL_GAMEOVER, sizeof(MEL_GAMEOVER) >> 1);
      }
    }
    if (cpBanner > 0) cpBanner--;

    bool offRoad = (iabs(playerY) > 38);
    int16_t maxSpd = offRoad ? 45 : (gasHeld ? 98 : 65);
    if (objX16 < maxSpd) objX16 += (gasHeld ? 3 : 1);
    else if (objX16 > maxSpd) objX16 -= 3;
    if (gridCols[6] > 0) {
      gridCols[6]--;
      objVX16 = 0;
    } else if ((extraCounter & 63) == 0) {
      uint8_t r = (uint8_t)((micros() ^ millis()) & 15);
      objVX16 = (r < 5) ? -20 : ((r > 10) ? 20 : 0);
    }
    if (objY16 < objVX16) objY16++;
    else if (objY16 > objVX16) objY16--;
    int8_t targetSlope = (int8_t)(objVX16 >> 2);
    if (enemyVY16 < targetSlope) enemyVY16++;
    else if (enemyVY16 > targetSlope) enemyVY16--;
    int16_t steerRate = (effSteer * 5) >> 9;
    playerY = clampVal(playerY + steerRate - ((objY16 * objX16) >> 9), -54, 54);
    uint8_t step = (uint8_t)(objX16 >> 4);
    extraCounter += step;
    enemyY16 += step;
    if (enemyY16 >= 32) {
      enemyY16 -= 32;
      gameScore += (objX16 > 75) ? 10 : 5;
      if (cpZ == 0 && gameScore >= nextCpScore) {
        cpZ = 1;
        nextCpScore += 500;
      }
    }
    if (cpZ > 0) {
      cpZ += (step > 0) ? step : 1;
      if (cpZ >= 100) {
        cpZ = 0;
        cpBanner = 35;
        gameScore += 100;
        uint8_t nt = gridCols[7] + 15;
        gridCols[7] = (nt > 45) ? 45 : nt;
        playMelody(MEL_LEVELUP, sizeof(MEL_LEVELUP) >> 1);
      }
    }
    if (iabs(objY16) >= 12) {
      if ((gridCols[4] += step) >= 100) gridCols[4] = 0;
    } else gridCols[4] = 0;
    if (step > 0 && (extraCounter & 7) < step) sfxPlay(offRoad ? 85 : (90 + (objX16 << 1)), 1);
    for (uint8_t m = 0; m < 2; m++) {
      uint8_t relSpd = (objX16 > 45) ? ((objX16 - 35) >> 4) : ((objX16 > 0) ? 1 : 0);
      gridCols[m] += relSpd;
      if (gridCols[m] >= 100) {
        gridCols[m] = 0;
        gridCols[m + 2] = 36 + (((millis() >> 2) + (m * 29)) & 55);
        if (objX16 > 65) sfxPlay(680, 1, 80);
      } else if (gridCols[m] >= 84 && gridCols[m] <= 96 && invulnFrames == 0) {
        if (iabs(playerY - ((int16_t)gridCols[m + 2] - 64)) < 11) {
          invulnFrames = 35;
          objX16 = 25;
          loseGameLife(demo);
        }
      }
    }
  }
  drawHudAndBorders();
  if (gameOver) {
    oledDisplay();
    return;
  }
  oledRect(44, 12, 41, 1);
  oledPixel(64, 11);
  oledPixel(64, 13);
  int16_t knobX = 64 + ((steerAngleTicks * 20) >> 9);
  oledRect(knobX - 1, 11, 3, 3);
  int16_t horizonY = 20 + enemyVY16, roadSpan = 62 - horizonY;
  if (!screensaverActive) {
    // Affichage du chrono T:xx en haut à gauche sous le score, et vitesse au centre
    oledPrintP(4, 12, F("T:"));
    oledPrintNum(16, 12, gridCols[7]);
    if (gridCols[5] > 0) {
      oledPrintP(44, 3, F("PRET:"));
      oledPrintNum(74, 3, (gridCols[5] + 29) / 30);
    } else {
      oledPrintNum(48, 3, (uint16_t)objX16 * 3);
      oledPrintP(68, 3, F("KMH"));
    }
  }
  oledRect(0, horizonY, 128, 1);
  int16_t mtnShift = (objY16 << 1);
  for (int16_t mx = -32 - (mtnShift & 31); mx < 128; mx += 32) {
    oledLine(mx, horizonY, mx + 12, horizonY - 6);
    oledLine(mx + 12, horizonY - 6, mx + 24, horizonY);
    oledLine(mx + 18, horizonY, mx + 26, horizonY - 3);
    oledLine(mx + 26, horizonY - 3, mx + 34, horizonY);
  }
  for (int16_t y = horizonY + 1; y < 63; y++) {
    int16_t dy = y - horizonY, halfW = 6 + ((dy * 48) / roadSpan);
    int16_t roadCenter = getHangOnRoadX(y, horizonY), leftEdge = roadCenter - halfW, rightEdge = roadCenter + halfW;
    int16_t zPerspective = (roadSpan * 8) / (dy + 10);
    bool stripe = ((zPerspective + (extraCounter >> 1)) & 4) != 0;
    if (stripe) {
      uint8_t curbW = (dy > (roadSpan >> 1)) ? 3 : 2;
      oledRect(leftEdge - curbW + 1, y, curbW, 1, true);
      oledRect(rightEdge, y, curbW, 1, true);
      if (dy > 4) {
        oledPixel(roadCenter, y, true);
        if (dy > (roadSpan >> 1)) oledPixel(roadCenter + 1, y, true);
      }
    } else {
      oledPixel(leftEdge, y, true);
      oledPixel(rightEdge, y, true);
    }
  }
  // Tracé de l'arche CHECKPOINT en 3D
  if (cpZ > 4) {
    int16_t cy = horizonY + 1 + (((int16_t)cpZ * roadSpan) / 100);
    int16_t dy = cy - horizonY, halfW = 7 + ((dy * 48) / roadSpan);
    int16_t rc = getHangOnRoadX(cy, horizonY);
    uint8_t archH = 6 + (cpZ >> 3);
    oledRect(rc - halfW - 1, cy - archH, 2, archH + 1);
    oledRect(rc + halfW, cy - archH, 2, archH + 1);
    oledRect(rc - halfW - 1, cy - archH, (halfW << 1) + 3, 2);
  }
  if (gridCols[4] > 8) {
    uint8_t sz = gridCols[4];
    int16_t sy = horizonY + 1 + (((int16_t)sz * roadSpan) / 100);
    int16_t dy = sy - horizonY, halfW = 8 + ((dy * 48) / roadSpan);
    int16_t roadCenter = getHangOnRoadX(sy, horizonY);
    int16_t sx = (objY16 < 0) ? (roadCenter + halfW + 5) : (roadCenter - halfW - 12);
    if (sx >= 2 && sx <= 116 && sy > horizonY + 4) {
      oledRect(sx, sy - 7, 9, 7);
      oledRect(sx + 4, sy, 2, 4);
      oledChar(sx + 2, sy - 7, (objY16 < 0) ? '<' : '>', false);
    }
    int16_t px = (objY16 < 0) ? (roadCenter - halfW - 5) : (roadCenter + halfW + 4);
    if (px >= 2 && px <= 125 && sy > horizonY + 5) {
      uint8_t ph = 3 + (sz >> 4);
      oledRect(px, sy - ph, 2, ph);
    }
  }
  int8_t curveLean = (objY16 > 8) ? 1 : ((objY16 < -8) ? -1 : 0);
  for (uint8_t m = 0; m < 2; m++) {
    uint8_t z = gridCols[m];
    int16_t ey = horizonY + 1 + (((int16_t)z * roadSpan) / 100);
    int16_t roadCenter = getHangOnRoadX(ey, horizonY);
    int16_t ex = roadCenter + ((((int16_t)gridCols[m + 2] - 64) * (14 + z)) >> 7);
    if (z < 28) oledRect(ex - 1, ey - 2, 3, 3);
    else if (z < 62) {
      oledRect(ex - 2, ey - 4, 5, 5);
      oledRect(ex - 1 + curveLean, ey - 6, 3, 2);
      oledPixel(ex, ey - 2, false);
    } else {
      oledRect(ex - 2, ey - 1, 5, 4);
      oledRect(ex - 4 + curveLean, ey - 5, 9, 4);
      oledRect(ex - 3 + (curveLean << 1), ey - 8, 7, 3);
      oledRect(ex - 2 + (curveLean << 1), ey - 11, 5, 3);
      oledRect(ex - 1 + curveLean, ey - 4, 3, 2, false);
    }
  }
  if (gridCols[5] > 0 && !screensaverActive) {
    oledRect(48, 28, 32, 13);
    oledPrintP(55, 31, (gridCols[5] > 60) ? F(" 3 ") : ((gridCols[5] > 30) ? F(" 2 ") : F(" 1 ")), false);
  } else if (gridCols[6] > 55 && !screensaverActive) oledPrintP(52, 28, F("GO !"));
  else if (cpBanner > 0 && !screensaverActive && (cpBanner & 2)) oledPrintP(26, 26, F("CHECKPOINT +15S"));

  if (!screensaverActive) {
    uint8_t rpmH = (uint8_t)(((uint16_t)objX16 * 46) >> 8);
    oledRect(122, 42, 4, 20);
    oledRect(123, 43, 2, 18, false);
    if (rpmH > 0) oledRect(123, 61 - rpmH, 2, rpmH);
  }
  bool offRoad = (iabs(playerY) > 38);
  if ((invulnFrames & 2) == 0) {
    int16_t px = 64 + playerY, shake = (offRoad && (extraCounter & 2)) ? -1 : 0;
    int16_t lean = steerAngleTicks >> 8;
    oledRect(px - 2, 57 + shake, 5, 5);
    oledRect(px - 4 + lean, 53 + shake, 9, 4);
    oledPixel(px - 4 + lean, 55 + shake, false);
    oledPixel(px + 4 + lean, 55 + shake, false);
    oledRect(px - 3 + (lean << 1), 49 + shake, 7, 4);
    oledRect(px - 2 + (lean << 1), 46 + shake, 5, 3);
    oledPixel(px + (lean << 1), 47 + shake, false);
    if (gasHeld && !offRoad) {
      uint8_t flameLen = (extraCounter & 2) ? 3 : 2;
      oledRect(px - 5 + lean, 58, 2, flameLen);
      oledRect(px + 4 + lean, 58, 2, 5 - flameLen);
    }
  }
  oledDisplay();
}
// --- Menu de Configuration (10 Options) ---
static void updateSensitivity() {
  currentGamePpr = pgm_read_word(&GAME_PPR[currentProfile]);
  currentAtariPulseUs = pgm_read_word(&ATARI_PULSE_US[currentAtariProfile]);
}
uint8_t stepWheelMenu(int16_t rawDelta, uint8_t cur, uint8_t maxItems) {
  gameTickAccum += (-rawDelta);
  while (gameTickAccum >= MENU_TICKS_PER_STEP) {
    gameTickAccum -= MENU_TICKS_PER_STEP;
    cur = (cur + 1) % maxItems;
    sfxPlay(750, 1);
  }
  while (gameTickAccum <= -MENU_TICKS_PER_STEP) {
    gameTickAccum += MENU_TICKS_PER_STEP;
    cur = (cur + (maxItems - 1)) % maxItems;
    sfxPlay(650, 1);
  }
  return cur;
}
void oledPrintMode(int16_t x, int16_t y, bool on = true) {
  oledPrintP(x, y, (currentHidMode == HID_MODE_ATARI) ? F("ATARI") : F("MOUSE"), on);
}
void tickConfigMenu(int16_t rawDelta, bool btnBPress, bool btnAPress) {
  if (btnAPress) {
    saveSettingsToEEPROM();
    arcadeState = STATE_OFF;
    sfxPlay(480, 3, -90);
    updateOLED();
    return;
  }
  selectedCfgItem = stepWheelMenu(rawDelta, selectedCfgItem, NUM_CFG_ITEMS);
  if (btnBPress) {
    settingsDirty = true;
    sfxPlay(880, 2, 80);
    switch (selectedCfgItem) {
      case 0: currentHidMode = (currentHidMode == HID_MODE_MOUSE) ? HID_MODE_ATARI : HID_MODE_MOUSE; break;
      case 1:
        if (currentHidMode == HID_MODE_MOUSE) currentProfile = (currentProfile + 1) % NUM_PROFILES;
        else currentAtariProfile = (currentAtariProfile + 1) % NUM_PROFILES;
        updateSensitivity();
        break;
      case 2: currentSys = (currentSys == SYS_RECALBOX) ? SYS_BATOCERA : SYS_RECALBOX; break;
      case 3: invertDirection = !invertDirection; break;
      case 4: accelEnabled = !accelEnabled; break;
      case 5: clutchOnAEnabled = !clutchOnAEnabled; break;
      case 6: turboFireEnabled = !turboFireEnabled; break;
      case 7:
        soundVolume = (soundVolume + 1) & 3;
        if (soundVolume == 0) {
          melPtr = nullptr;
          hwToneStop();
        }
        break;
      case 8:
        saveSettingsToEEPROM();
        openArcadeMenu();
        waitReleaseCombo = false;
        return;
    }
  }
  oledHeader(F("CONFIGURATION"));
  oledPrintNum(104, 2, selectedCfgItem + 1, false);
  oledPrintP(110, 2, F("/9"), false);
  uint8_t topIdx = (selectedCfgItem == 0) ? 0 : ((selectedCfgItem >= NUM_CFG_ITEMS - 1) ? NUM_CFG_ITEMS - 3 : selectedCfgItem - 1);
  for (uint8_t row = 0; row < 3; row++) {
    uint8_t idx = topIdx + row;
    int16_t y = 15 + (row * 11);
    bool sel = (idx == selectedCfgItem);
    if (sel) oledRect(0, y - 1, 123, 9, true);
    oledPrintIndexedP(3, y, CFG_LABELS_STR, idx, !sel);
    int16_t vx = 68;
    switch (idx) {
      case 0: oledPrintMode(vx, y, !sel); break;
      case 1:
        {
          uint8_t p = (currentHidMode == HID_MODE_MOUSE) ? currentProfile : currentAtariProfile;
          oledPrintNum(vx, y, p + 1, !sel);
          oledPrintP(p >= 9 ? vx + 12 : vx + 6, y, F("/10"), !sel);
          break;
        }
      case 2: oledPrintP(vx, y, (currentSys == SYS_BATOCERA) ? F("BATOCERA") : F("RECALBOX"), !sel); break;
      case 7: oledPrintNum(vx, y, soundVolume, !sel); break;
      case 8: oledPrintP(vx, y, F("OUVRIR >"), !sel); break;
      default:
        {
          bool st = (idx == 3) ? invertDirection : ((idx == 4) ? accelEnabled : ((idx == 5) ? clutchOnAEnabled : turboFireEnabled));
          oledPrintOnOff(vx, y, st, !sel);
          break;
        }
    }
  }
  oledRect(125, 14, 2, 34);
  oledRect(124, 14 + (selectedCfgItem * 3), 4, 6, true);
  oledFooter(F("[MOL]NAV [B]MOD [A]OK"));
  oledDisplay();
}
void tickArcadeMenu(int16_t rawDelta, bool fire, bool back) {
  if (back) {
    arcadeState = STATE_OFF;
    sfxPlay(480, 3, -90);
    updateOLED();
    return;
  }
  selectedGame = stepWheelMenu(rawDelta, selectedGame, NUM_GAMES);
  if (fire) {
    launchSelectedGame(selectedGame);
    return;
  }
  oledHeader(F("ARCADE"));
  oledPrintP(82, 2, F("VOL:"), false);
  oledPrintNum(106, 2, soundVolume, false);
  oledPrintP(4, 26, F("> "));
  oledPrintNum(16, 26, selectedGame + 1);
  oledPrintP(22, 26, F(". "));
  oledPrintIndexedP(34, 26, GAME_TITLES_STR, selectedGame);
  oledFooter(F("[B]JOUER [A]RETOUR"));
  oledDisplay();
}
void updateArcadeEngine(int16_t rawDelta, bool fire, bool altFire) {
  if (!oledAvailable) return;
  if (arcadeState == STATE_CONFIG) {
    tickConfigMenu(rawDelta, fire, altFire);
    return;
  }
  if (arcadeState == STATE_MENU) {
    tickArcadeMenu(rawDelta, fire, altFire);
    return;
  }
  if (arcadeState == STATE_HANGON) {
    tickHangOn(rawDelta, fire, altFire, false);
    return;
  }
  gameTickAccum += (-rawDelta);
  int16_t stepDiv = (arcadeState == STATE_TEMPEST) ? 60 : 16;
  int16_t moveSteps = gameTickAccum / stepDiv;
  gameTickAccum -= moveSteps * stepDiv;
  switch (arcadeState) {
    case STATE_BREAKOUT: tickBreakout(moveSteps, fire, false); break;
    case STATE_PONG: tickPong(moveSteps, fire, altFire, false); break;
    case STATE_LANDER: tickLander(moveSteps, fire); break;
    case STATE_TEMPEST: tickTempest(moveSteps, fire, altFire, false); break;
    default: break;
  }
}
void startRandomScreensaver(bool forceChange) {
  if (!screensaverActive || forceChange) {
    uint8_t nextMode = (uint8_t)((micros() ^ millis()) % (NUM_GAMES + 1));
    if (screensaverActive && nextMode == screensaverMode) nextMode = (nextMode + 1) % (NUM_GAMES + 1);
    screensaverMode = nextMode;
    screensaverActive = true;
    lastDemoSwitchMs = millis();
    if (screensaverMode == 0) extraCounter = 0;
    else initGameVariables(screensaverMode - 1);
  }
}
void tickScreensaver() {
  if ((millis() - lastDemoSwitchMs) >= 10000UL) startRandomScreensaver(true);
  if (screensaverMode == 0) {
    static const uint8_t STAR_Y[16] PROGMEM = { 3, 41, 17, 55, 9, 47, 25, 61, 13, 35, 51, 6, 29, 58, 21, 44 };
    oledClear();
    for (uint8_t i = 0; i < 16; i++) {
      uint8_t speed = (i & 3) == 0 ? 3 : ((i & 1) ? 2 : 1);
      uint8_t sx = (127 - ((extraCounter * speed) + (i * 23))) & 0x7F;
      uint8_t sy = pgm_read_byte(&STAR_Y[i]);
      oledPixel(sx, sy, true);
      if (speed == 3) oledPixel(sx + 1, sy, true);
    }
    extraCounter++;
    oledDisplay();
  } else {
    switch (screensaverMode) {
      case 1: tickBreakout(0, true, true); break;
      case 2: tickPong(0, true, false, true); break;
      case 3: tickLander(0, false); break;
      case 4: tickTempest(0, true, false, true); break;
      default: tickHangOn(0, true, false, true); break;
    }
  }
}

// --- Interface OLED Principale ---
void updateOLED() {
  if (!oledAvailable || arcadeState != STATE_OFF || screensaverActive) return;
  oledClear();
  oledRect(0, 0, 128, 12);
  uint8_t profIdx, pct, tagX;
  oledPrintMode(3, 2, false);
  if (currentHidMode == HID_MODE_ATARI) {
    tagX = 35;
    profIdx = currentAtariProfile;
    oledPrintIndexedP(2, 18, ATARI_NAMES_STR, profIdx);
    uint16_t us = currentAtariPulseUs;
    oledPrintNum((us >= 10000) ? 86 : ((us >= 1000) ? 92 : 98), 18, us);
    oledPrintP(116, 18, F("US"));
  } else {
    tagX = 41;
    profIdx = currentProfile;
    oledPrintIndexedP(2, 18, MOUSE_NAMES_STR, profIdx);
    uint16_t ppr = clutchActive ? (currentGamePpr / 3) : currentGamePpr;
    if (ppr < 12) ppr = 12;
    oledPrintNum((ppr >= 1000) ? 86 : ((ppr >= 100) ? 92 : 98), 18, ppr);
    oledPrintP(110, 18, F("PPR"));
  }
  pct = pgm_read_byte(&PROFILE_PCT[currentHidMode][profIdx]);
  oledPrintP(tagX, 2, (currentSys == SYS_BATOCERA) ? F("B") : F("R"), false);
  tagX += 7;
  if (turboFireEnabled) {
    oledPrintP(tagX, 2, F("T"), false);
    tagX += 7;
  }
  if (invertDirection) {
    oledPrintP(tagX, 2, F("I"), false);
    tagX += 7;
  }
  if (accelEnabled && currentHidMode == HID_MODE_MOUSE) {
    oledPrintP(tagX, 2, F("A"), false);
    tagX += 7;
  }
  if (clutchActive) oledPrintP(tagX, 2, F("[C]"), false);
  else if (clutchOnAEnabled) oledPrintP(tagX, 2, F("C"), false);
  if (clutchActive && pct > 1) pct = (uint8_t)(((uint16_t)pct * 171) >> 9);
  oledPrintP(86, 2, F("["), false);
  oledPrintNum(92, 2, profIdx + 1, false);
  oledPrintP(profIdx >= 9 ? 104 : 98, 2, F("/10]"), false);
  oledRect(2, 34, 94, 1);
  oledRect(2, 46, 94, 1);
  oledRect(2, 34, 1, 13);
  oledRect(95, 34, 1, 13);
  uint8_t fillW = (uint8_t)(((uint16_t)pct * 230 + 128) >> 8);
  if (fillW == 0 && pct > 0) fillW = 1;
  if (fillW > 0) oledRect(4, 36, fillW, 9);
  oledPrintNum((pct < 10) ? 110 : ((pct < 100) ? 104 : 98), 37, pct);
  oledPrintP(116, 37, F("%"));
  if (clutchActive) oledFooter(F("MODE PRECISION"));
  else if (clutchOnAEnabled) oledFooter(F("[A]:PRECIS  [MODE]:CFG"));
  else oledFooter(F("[MODE 1.5S]:CONFIG"));
  oledDisplay();
}
static uint8_t blinkCount = 0, blinkPhase = 0;
static uint32_t blinkTimer = 0;
static uint16_t blinkDuration = 80;
static bool blinkActive = false;
static inline void setLeds(bool on) {
  if (on) {
    PORTC |= _BV(7);
    PORTB &= ~_BV(0);
  } else {
    PORTC &= ~_BV(7);
    PORTB |= _BV(0);
  }
}
void startBlink(uint8_t count, uint16_t durationMs) {
  blinkCount = count;
  blinkDuration = durationMs;
  blinkPhase = 1;
  blinkTimer = millis();
  blinkActive = true;
  setLeds(true);
}
void updateBlink() {
  if (!blinkActive || (millis() - blinkTimer) < blinkDuration) return;
  blinkTimer = millis();
  if (blinkPhase) {
    setLeds(false);
    blinkPhase = 0;
    if (--blinkCount == 0) blinkActive = false;
  } else {
    setLeds(true);
    blinkPhase = 1;
  }
}
static inline int8_t clamp8(int16_t val) {
  return (val > 127) ? 127 : ((val < -127) ? -127 : (int8_t)val);
}
ISR(INT2_vect) {
  static uint8_t prev = 0;
  uint8_t portD = PIND, a = (portD >> 2) & 1, b = (portD >> 3) & 1;
  uint8_t curr = (b << 1) | (b ^ a), diff = (prev - curr) & 3;
  if (diff == 1) spinnerPos++;
  else if (diff == 3) spinnerPos--;
  prev = curr;
}
ISR(INT3_vect, ISR_ALIASOF(INT2_vect));
inline bool readButton(uint8_t pin) {
  if (pin == 4) return !(PIND & _BV(4));
  if (pin == 5) return !(PINC & _BV(6));
  if (pin == 6) return !(PIND & _BV(7));
  if (pin == 14) return !(PINB & _BV(3));
  return !(PINB & _BV(1));
}
void feedbackToggle(bool state) {
  settingsDirty = true;
  startBlink(state ? 2 : 1, 100);
  sfxPlay(state ? 780 : 520, 4, state ? 120 : -120);
  updateOLED();
}
void releaseAtariKeys() {
  Keyboard.releaseAll();
  batoKeyHeld[0] = batoKeyHeld[1] = batoKeyHeld[2] = batoKeyHeld[3] = false;
  holdLeftUntilUs = holdRightUntilUs = 0;
  atariTickAccum = 0;
}
void switchHidMode(enum HidMode newMode) {
  bool wasArcade = (arcadeState != STATE_OFF);
  arcadeState = STATE_OFF;
  screensaverActive = false;
  lastActivityMs = millis();
  if (currentHidMode == newMode && !wasArcade) return;
  if (currentHidMode != newMode) {
    currentHidMode = newMode;
    settingsDirty = true;
  }
  menuTickAccum = 0;
  Mouse.releaseAll();
  releaseAtariKeys();
  if (currentHidMode == HID_MODE_ATARI) {
    startBlink(1, 500);
    sfxPlay(440, 5, -60);
  } else {
    startBlink(currentProfile + 1, 80);
    sfxPlay(440, 5, 60);
  }
  updateOLED();
}
void setup() {
  DDRF |= _BV(7);
  PORTF |= _BV(7);
  DDRB |= _BV(5) | _BV(0);
  DDRC |= _BV(7);
  DDRD &= ~(_BV(2) | _BV(3) | _BV(4) | _BV(7));
  PORTD |= _BV(2) | _BV(3) | _BV(4) | _BV(7);
  DDRC &= ~_BV(6);
  PORTC |= _BV(6);
  DDRB &= ~(_BV(1) | _BV(3));
  PORTB |= _BV(1) | _BV(3);
  delay(50);
  setLeds(false);
  loadSettingsFromEEPROM();
  oledAvailable = oledInit();
  updateSensitivity();
  playBootLogo();
  Mouse.begin();
  Keyboard.begin();
  updateOLED();
  EICRA |= _BV(ISC20) | _BV(ISC30);
  EIMSK |= _BV(INT2) | _BV(INT3);
  lastActivityMs = millis();
  startBlink(currentProfile + 1, 80);
}
bool prevBtnA = false, prevBtnB = false, prevBtnSelect = false, prevBtnStart = false, prevHotkey = false;
void savePrevBtns(bool a, bool b, bool sel, bool st, bool hk) {
  prevBtnA = a;
  prevBtnB = b;
  prevBtnSelect = sel;
  prevBtnStart = st;
  prevHotkey = hk;
}
void loop() {
  static uint32_t comboHoldStartMs = 0, hotkeyHoldStartMs = 0, lastPollTime = 0, lastSfxTickMs = 0;
  static bool wokeFromDemo = false, hotkeySoloHold = false;
  static int32_t mouseAccum = 0;
  uint32_t nowMs = millis();
  if ((nowMs - lastSfxTickMs) >= 25) {
    lastSfxTickMs = nowMs;
    sfxUpdate();
  }
  if ((nowMs - lastTurboToggleMs) >= TURBO_INTERVAL_MS) {
    lastTurboToggleMs = nowMs;
    turboPulseState = !turboPulseState;
  }
  updateBlink();
  bool hotkey = readButton(BTN_HOTKEY), btnA = readButton(BTN_A), btnB = readButton(BTN_B), btnSelect = readButton(BTN_SELECT), btnStart = readButton(BTN_START);
  if (hotkey) {
    lastActivityMs = nowMs;
    if (screensaverActive) {
      screensaverActive = false;
      wokeFromDemo = true;
      hotkeySoloHold = false;
      sfxPlay(600, 2, 100);
      updateOLED();
    }
  } else wokeFromDemo = false;
  if (hotkey && !prevHotkey) {
    menuTickAccum = 0;
    hotkeyHoldStartMs = nowMs;
    hotkeySoloHold = (arcadeState == STATE_OFF && !btnA && !btnB && !btnSelect && !btnStart);
  } else if (!hotkey && prevHotkey) {
    hotkeySoloHold = false;
    saveSettingsToEEPROM();
  }
  if (btnA || btnB || btnSelect || btnStart) hotkeySoloHold = false;
  if (hotkey && hotkeySoloHold && arcadeState == STATE_OFF && (nowMs - hotkeyHoldStartMs) >= CONFIG_MENU_DELAY_MS) {
    hotkeySoloHold = false;
    openConfigMenu();
  }
    if (hotkey && arcadeState == STATE_OFF) {
    if (btnB && !prevBtnB && currentHidMode != HID_MODE_MOUSE) {
      mouseAccum = 0;
      switchHidMode(HID_MODE_MOUSE);
    } else if (btnA && !prevBtnA && currentHidMode != HID_MODE_ATARI) {
      mouseAccum = 0;
      switchHidMode(HID_MODE_ATARI);
    }
  }

  if (arcadeState != STATE_OFF) {
    lastActivityMs = nowMs;
    if (waitReleaseCombo) {
      if (!hotkey && !btnA && !btnB) waitReleaseCombo = pendingFire = pendingAltFire = false;
    } else {
      if (hotkey && !prevHotkey) {
        arcadeState = STATE_OFF;
        updateOLED();
        sfxPlay(440, 3, -60);
      }
      if (!hotkey && btnB && !prevBtnB) pendingFire = true;
      if (!hotkey && btnA && !prevBtnA) {
        if (arcadeState == STATE_CONFIG || arcadeState == STATE_MENU || arcadeState == STATE_TEMPEST || arcadeState == STATE_PONG || arcadeState == STATE_HANGON) pendingAltFire = true;
        else pendingFire = true;
      }
      if (!hotkey && btnSelect && !prevBtnSelect && arcadeState != STATE_CONFIG) {
        if (arcadeState == STATE_MENU) {
          soundVolume = (soundVolume + 1) & 3;
          settingsDirty = true;
          saveSettingsToEEPROM();
          if (soundVolume == 0) {
            melPtr = nullptr;
            hwToneStop();
          } else sfxPlay(880, 3);
        } else {
          openArcadeMenu();
          waitReleaseCombo = false;
        }
      }
    }
    if ((nowMs - lastGameFrameMs) >= 33) {
      lastGameFrameMs = nowMs;
      int16_t rawDelta = readSpinnerDelta();
      bool effectiveFire = pendingFire || (arcadeState == STATE_HANGON && !hotkey && btnB);
      updateArcadeEngine(rawDelta, effectiveFire, pendingAltFire);
      pendingFire = pendingAltFire = false;
    }
    savePrevBtns(btnA, btnB, btnSelect, btnStart, hotkey);
    return;
  }
  if (hotkey) {
    if (clutchActive) {
      clutchActive = false;
      updateOLED();
    }
    if (leftKeyHeld) {
      Keyboard.release(KEY_LEFT_ARROW);
      leftKeyHeld = false;
      holdLeftUntilUs = 0;
    }
    if (rightKeyHeld) {
      Keyboard.release(KEY_RIGHT_ARROW);
      rightKeyHeld = false;
      holdRightUntilUs = 0;
    }
    uint32_t now = micros();
    if ((now - lastPollTime) >= POLL_INTERVAL_US) {
      lastPollTime = now;
      int16_t rawDelta = readSpinnerDelta();
      if (iabs(rawDelta) > 3) {
        hotkeyHoldStartMs = nowMs;
        hotkeySoloHold = false;
      }
      menuTickAccum += (-rawDelta);
      int8_t stepChange = 0;
      while (menuTickAccum >= MENU_TICKS_PER_STEP) {
        menuTickAccum -= MENU_TICKS_PER_STEP;
        stepChange++;
      }
      while (menuTickAccum <= -MENU_TICKS_PER_STEP) {
        menuTickAccum += MENU_TICKS_PER_STEP;
        stepChange--;
      }
      if (stepChange != 0) {
        uint8_t* tp = (currentHidMode == HID_MODE_MOUSE) ? &currentProfile : &currentAtariProfile;
        uint8_t np = (uint8_t)clampVal((int16_t)(*tp) + stepChange, 0, NUM_PROFILES - 1);
        if (np != *tp) {
          *tp = np;
          settingsDirty = true;
          updateSensitivity();
          updateOLED();
          sfxPlay(stepChange > 0 ? 800 : 600, 2);
        } else sfxPlay(180, 2);
      }
    }
    prevBtnA = btnA;
    prevBtnB = btnB;
    prevBtnSelect = btnSelect;
    prevBtnStart = btnStart;
    prevHotkey = hotkey;
    return;
  }
  bool newClutch = (clutchOnAEnabled && btnA);
  if (newClutch != clutchActive) {
    clutchActive = newClutch;
    if (!screensaverActive) updateOLED();
  }
  if ((nowMs - lastActivityMs) >= SCREENSAVER_DELAY_MS) {
    startRandomScreensaver(false);
    if ((nowMs - lastGameFrameMs) >= 35) {
      lastGameFrameMs = nowMs;
      tickScreensaver();
    }
  }
  for (uint8_t i = 0; i < 4; i++) {
    if (i == 1 && clutchOnAEnabled) continue;
    uint8_t pin = pgm_read_byte(&BTN_PIN_TABLE[i]);
    bool rawPressed = readButton(pin);
    bool pressed = (i == 0 && turboFireEnabled && rawPressed) ? turboPulseState : rawPressed;

    if (currentSys == SYS_BATOCERA && i >= 2) {
      KeyboardKeycode kcode = (i == 2) ? KEY_RIGHT_SHIFT : KEY_RETURN;
      if (pressed != batoKeyHeld[i]) {
        pressed ? Keyboard.press(kcode) : Keyboard.release(kcode);
        batoKeyHeld[i] = pressed;
      }
    } else {
      uint8_t mbtn = pgm_read_byte(&BTN_MAP_TABLE[i]);
      if (pressed != Mouse.isPressed(mbtn)) {
        pressed ? Mouse.press(mbtn) : Mouse.release(mbtn);
      }
    }
  }
  uint32_t nowUs = micros();
  if ((nowUs - lastPollTime) >= POLL_INTERVAL_US) {
    lastPollTime = nowUs;
    int16_t rawDelta = readSpinnerDelta();
    if (invertDirection) rawDelta = -rawDelta;
    if (currentHidMode == HID_MODE_MOUSE) {
      if (rawDelta != 0 || blinkActive) {
        static int16_t scrollAccum = 0;
        int32_t effDelta = rawDelta;
        if (accelEnabled && !clutchActive) {
          int16_t absD = iabs(rawDelta);
          if (absD > 8) effDelta = ((int32_t)rawDelta * 9) >> 2;
          else if (absD > 3) effDelta = ((int32_t)rawDelta * 3) >> 1;
        }
        uint16_t effPpr = clutchActive ? (currentGamePpr / 3) : currentGamePpr;
        if (effPpr < 12) effPpr = 12;
        mouseAccum += (effDelta * (int32_t)effPpr * 14) >> 7;
        int8_t md = clamp8(mouseAccum >> FP_SHIFT);
        mouseAccum -= (int32_t)md << FP_SHIFT;
        scrollAccum += rawDelta;
        int8_t sd = clamp8(scrollAccum >> 7);
        scrollAccum -= sd * 128;
        Mouse.move(-md, 0, sd);
      }
    } else {
      atariTickAccum += (-rawDelta);
      int16_t ticksPerPulse = clutchActive ? (ATARI_TICKS_PER_PULSE * CLUTCH_DIVISOR) : ATARI_TICKS_PER_PULSE;
      int16_t steps = atariTickAccum / ticksPerPulse;
      atariTickAccum -= steps * ticksPerPulse;
      if (steps < 0) {
        if (rightKeyHeld) {
          Keyboard.release(KEY_RIGHT_ARROW);
          rightKeyHeld = false;
          holdRightUntilUs = 0;
        }
        uint32_t addUs = (uint32_t)(-steps) * currentAtariPulseUs;
        uint32_t base = (leftKeyHeld && ((int32_t)(holdLeftUntilUs - nowUs) > 0)) ? holdLeftUntilUs : nowUs;
        holdLeftUntilUs = base + addUs;
        if ((int32_t)(holdLeftUntilUs - nowUs) > (int32_t)ATARI_MAX_HOLD_US) holdLeftUntilUs = nowUs + ATARI_MAX_HOLD_US;
      } else if (steps > 0) {
        if (leftKeyHeld) {
          Keyboard.release(KEY_LEFT_ARROW);
          leftKeyHeld = false;
          holdLeftUntilUs = 0;
        }
        uint32_t addUs = (uint32_t)(steps)*currentAtariPulseUs;
        uint32_t base = (rightKeyHeld && ((int32_t)(holdRightUntilUs - nowUs) > 0)) ? holdRightUntilUs : nowUs;
        holdRightUntilUs = base + addUs;
        if ((int32_t)(holdRightUntilUs - nowUs) > (int32_t)ATARI_MAX_HOLD_US) holdRightUntilUs = nowUs + ATARI_MAX_HOLD_US;
      }
    }
  }
  if (currentHidMode == HID_MODE_ATARI) {
    if (holdLeftUntilUs != 0 && (int32_t)(holdLeftUntilUs - nowUs) > 0) {
      if (!leftKeyHeld) {
        Keyboard.press(KEY_LEFT_ARROW);
        leftKeyHeld = true;
      }
    } else if (leftKeyHeld) {
      Keyboard.release(KEY_LEFT_ARROW);
      leftKeyHeld = false;
      holdLeftUntilUs = 0;
    }
    if (holdRightUntilUs != 0 && (int32_t)(holdRightUntilUs - nowUs) > 0) {
      if (!rightKeyHeld) {
        Keyboard.press(KEY_RIGHT_ARROW);
        rightKeyHeld = true;
      }
    } else if (rightKeyHeld) {
      Keyboard.release(KEY_RIGHT_ARROW);
      rightKeyHeld = false;
      holdRightUntilUs = 0;
    }
  }
  prevBtnA = btnA;
  prevBtnB = btnB;
  prevBtnSelect = btnSelect;
  prevBtnStart = btnStart;
  prevHotkey = hotkey;
}