#include <Arduino.h>
#include <WiFi.h>
#include <Wire.h>
#include <Preferences.h>
#include <Arduino_GFX_Library.h>
#include <TAMC_GT911.h>

// ==========================================
// OFFICIAL HOSYOND 5" (8048S050C) DISPLAY & TOUCH
// ==========================================
#define TFT_BL 2

Arduino_ESP32RGBPanel *rgbpanel = new Arduino_ESP32RGBPanel(
    40 /* DE */, 41 /* VSYNC */, 39 /* HSYNC */, 42 /* PCLK */,
    45 /* R0 */, 48 /* R1 */, 47 /* R2 */, 21 /* R3 */, 14 /* R4 */,
    5 /* G0 */, 6 /* G1 */, 7 /* G2 */, 15 /* G3 */, 16 /* G4 */, 4 /* G5 */,
    8 /* B0 */, 3 /* B1 */, 46 /* B2 */, 9 /* B3 */, 1 /* B4 */,
    0 /* hsync_polarity */, 8 /* hsync_front_porch */, 4 /* hsync_pulse_width */, 43 /* hsync_back_porch */,
    0 /* vsync_polarity */, 8 /* vsync_front_porch */, 4 /* vsync_pulse_width */, 12 /* vsync_back_porch */,
    1 /* pclk_active_neg */, 16000000 /* prefer_speed */
);

Arduino_RGB_Display *gfx = new Arduino_RGB_Display(800, 480, rgbpanel, 0, true);
TAMC_GT911 ts = TAMC_GT911(19 /* SDA */, 20 /* SCL */, 18 /* INT */, 38 /* RST */, 800, 480);

Preferences prefs;

// ==========================================
// OS STATE & COLORS
// ==========================================
enum ScreenState {
  SCREEN_BOOT,
  SCREEN_LOCK,
  SCREEN_PIN,
  SCREEN_HOME,
  APP_FLAPPY,
  APP_CALC,
  APP_NOTES,
  APP_PAINT,
  APP_SETTINGS,
  APP_SYSINFO
};

ScreenState currentScreen = SCREEN_BOOT;
uint16_t accentColor = 0x05FF; // Electric Cyan
int brightness = 180;
String pinInput = "";
const String CORRECT_PIN = "4095";
bool pinError = false;

unsigned long lastTouchTime = 0;
unsigned long bootMillis = 0;
int startHour = 12, startMin = 0;

// App States
float birdY = 240, birdVel = 0;
int pipeX = 800, pipeGapY = 200;
int flappyScore = 0, flappyBest = 0;
bool flappyGameOver = false;
unsigned long lastFlappyFrame = 0;

String calcDisplay = "0";
double calcFirstNum = 0;
char calcOp = 0;
bool calcNewInput = true;

String noteText = "";
uint16_t brushColor = CYAN;

// ==========================================
// HELPER FUNCTIONS
// ==========================================
String getTimeString() {
  unsigned long elapsedSec = (millis() - bootMillis) / 1000;
  int totalMin = startHour * 60 + startMin + (elapsedSec / 60);
  int h = (totalMin / 60) % 24;
  int m = totalMin % 60;
  int dispH = h % 12;
  if (dispH == 0) dispH = 12;
  char buf[16];
  sprintf(buf, "%02d:%02d %s", dispH, m, (h >= 12) ? "PM" : "AM");
  return String(buf);
}

bool inRect(int x, int y, int rx, int ry, int rw, int rh) {
  return (x >= rx && x <= rx + rw && y >= ry && y <= ry + rh);
}

void drawStatusBar() {
  gfx->fillRect(0, 0, 800, 32, 0x10A2);
  gfx->setTextColor(WHITE, 0x10A2);
  gfx->setTextSize(2);
  gfx->setCursor(16, 8);
  gfx->print("STORM OS");

  String t = getTimeString();
  gfx->setCursor(350, 8);
  gfx->print(t);

  gfx->setCursor(640, 8);
  gfx->setTextColor(WiFi.status() == WL_CONNECTED ? GREEN : LIGHTGREY, 0x10A2);
  gfx->print(WiFi.status() == WL_CONNECTED ? "WiFi" : "NoWiFi");

  gfx->drawRect(735, 8, 42, 16, WHITE);
  gfx->fillRect(777, 12, 4, 8, WHITE);
  gfx->fillRect(738, 11, 36, 10, GREEN);
}

void drawNavBar(bool showBack = true) {
  gfx->fillRect(0, 436, 800, 44, 0x10A2);
  if (showBack) {
    gfx->fillRoundRect(330, 442, 140, 32, 12, 0x2965);
    gfx->setTextColor(WHITE, 0x2965);
    gfx->setTextSize(2);
    gfx->setCursor(368, 450);
    gfx->print("HOME");
  }
}

// ==========================================
// BOOT SCREEN (CLOUD + LIGHTNING + STORM OS)
// ==========================================
void runBootAnimation() {
  gfx->fillScreen(0x0841);

  int cx = 400, cy = 155;
  uint16_t cloudDark = 0x4A69;
  uint16_t cloudLight = 0x7BEF;
  gfx->fillCircle(cx - 65, cy + 10, 42, cloudDark);
  gfx->fillCircle(cx + 65, cy + 10, 42, cloudDark);
  gfx->fillCircle(cx - 25, cy - 15, 52, cloudLight);
  gfx->fillCircle(cx + 30, cy - 10, 48, cloudLight);
  gfx->fillRoundRect(cx - 95, cy + 5, 190, 50, 20, cloudLight);

  uint16_t boltGlow = 0xFD20;
  uint16_t boltCore = 0xFFE0;
  gfx->fillTriangle(cx + 5, cy + 45, cx - 28, cy + 115, cx + 10, cy + 115, boltGlow);
  gfx->fillTriangle(cx - 5, cy + 105, cx + 28, cy + 105, cx - 18, cy + 185, boltGlow);

  gfx->fillTriangle(cx + 3, cy + 50, cx - 22, cy + 112, cx + 8, cy + 112, boltCore);
  gfx->fillTriangle(cx - 3, cy + 108, cx + 22, cy + 108, cx - 15, cy + 178, boltCore);

  gfx->setTextColor(WHITE, 0x0841);
  gfx->setTextSize(4);
  gfx->setCursor(305, 355);
  gfx->print("STORM OS");

  gfx->drawRoundRect(250, 410, 300, 16, 8, 0x4A69);
  for (int i = 0; i <= 292; i += 8) {
    gfx->fillRoundRect(254, 414, i, 8, 4, accentColor);
    delay(25);
  }
  delay(250);
}

// ==========================================
// LOCK SCREEN & PIN PAD (4095)
// ==========================================
void drawLockScreen() {
  gfx->fillScreen(0x0862);
  gfx->drawCircle(400, 190, 130, 0x18E3);

  gfx->setTextColor(WHITE, 0x0862);
  gfx->setTextSize(6);
  String t = getTimeString();
  gfx->setCursor(255, 145);
  gfx->print(t);

  gfx->setTextSize(2);
  gfx->setTextColor(accentColor, 0x0862);
  gfx->setCursor(315, 225);
  gfx->print("STORM OS LOCKED");

  gfx->fillRoundRect(280, 340, 240, 60, 30, accentColor);
  gfx->setTextColor(BLACK, accentColor);
  gfx->setTextSize(3);
  gfx->setCursor(322, 358);
  gfx->print("UNLOCK");
}

void drawPinScreen() {
  gfx->fillScreen(0x0841);
  gfx->setTextColor(WHITE, 0x0841);
  gfx->setTextSize(3);
  gfx->setCursor(295, 25);
  gfx->print("ENTER PASSCODE");

  gfx->fillRoundRect(275, 70, 250, 48, 12, 0x18E3);
  for (int i = 0; i < 4; i++) {
    int dx = 315 + i * 55;
    if (i < (int)pinInput.length()) {
      gfx->fillCircle(dx, 94, 10, pinError ? RED : accentColor);
    } else {
      gfx->drawCircle(dx, 94, 10, LIGHTGREY);
    }
  }
  if (pinError) {
    gfx->setTextColor(RED, 0x0841);
    gfx->setTextSize(2);
    gfx->setCursor(318, 124);
    gfx->print("WRONG PIN (4095)");
  }

  const char* keys[12] = {"1","2","3","4","5","6","7","8","9","CLR","0","OK"};
  int startX = 235, startY = 150;
  int btnW = 100, btnH = 68, gap = 15;

  for (int i = 0; i < 12; i++) {
    int col = i % 3;
    int row = i / 3;
    int bx = startX + col * (btnW + gap);
    int by = startY + row * (btnH + gap);
    uint16_t bg = (i == 11) ? accentColor : ((i == 9) ? 0x8800 : 0x2124);
    uint16_t fg = (i == 11) ? BLACK : WHITE;

    gfx->fillRoundRect(bx, by, btnW, btnH, 16, bg);
    gfx->setTextColor(fg, bg);
    gfx->setTextSize(3);
    int txOff = (strlen(keys[i]) > 1) ? 22 : 42;
    gfx->setCursor(bx + txOff, by + 22);
    gfx->print(keys[i]);
  }
}

// ==========================================
// HOME SCREEN
// ==========================================
struct AppIcon {
  const char* name;
  uint16_t color;
  ScreenState target;
};

AppIcon apps[6] = {
  {"Flappy",   0xFD20, APP_FLAPPY},
  {"Calc",     0x05FF, APP_CALC},
  {"Notes",    0xFFE0, APP_NOTES},
  {"Paint",    0xF81F, APP_PAINT},
  {"Settings", 0x7BEF, APP_SETTINGS},
  {"System",   0x07E0, APP_SYSINFO}
};

void drawHomeScreen() {
  gfx->fillScreen(0x0841);
  drawStatusBar();

  gfx->setTextColor(WHITE, 0x0841);
  gfx->setTextSize(2);
  gfx->setCursor(40, 50);
  gfx->print("Welcome to Storm OS");

  int startX = 95, startY = 95;
  int iconW = 150, iconH = 135, gapX = 80, gapY = 35;

  for (int i = 0; i < 6; i++) {
    int col = i % 3;
    int row = i / 3;
    int ix = startX + col * (iconW + gapX);
    int iy = startY + row * (iconH + gapY);

    gfx->fillRoundRect(ix, iy, iconW, iconH, 24, 0x18E3);
    gfx->fillRoundRect(ix + 35, iy + 18, 80, 70, 18, apps[i].color);

    gfx->setTextColor(BLACK, apps[i].color);
    gfx->setTextSize(3);
    gfx->setCursor(ix + 65, iy + 40);
    gfx->print(apps[i].name[0]);

    gfx->setTextColor(WHITE, 0x18E3);
    gfx->setTextSize(2);
    int labelX = ix + (iconW - strlen(apps[i].name) * 12) / 2;
    gfx->setCursor(labelX, iy + 102);
    gfx->print(apps[i].name);
  }

  gfx->fillRect(0, 436, 800, 44, 0x10A2);
  gfx->fillRoundRect(330, 442, 140, 32, 12, 0x8800);
  gfx->setTextColor(WHITE, 0x8800);
  gfx->setTextSize(2);
  gfx->setCursor(368, 450);
  gfx->print("LOCK");
}

// ==========================================
// APP 1: FLAPPY BIRD (60FPS)
// ==========================================
void initFlappy() {
  birdY = 220;
  birdVel = 0;
  pipeX = 800;
  pipeGapY = random(110, 310);
  flappyScore = 0;
  flappyGameOver = false;
  gfx->fillScreen(0x3DDF);
  drawStatusBar();
  drawNavBar(true);
}

void updateFlappy() {
  if (millis() - lastFlappyFrame < 25) return;
  lastFlappyFrame = millis();

  if (flappyGameOver) return;

  gfx->fillRect(140, (int)birdY - 16, 36, 32, 0x3DDF);
  gfx->fillRect(pipeX, 32, 65, 404, 0x3DDF);

  birdVel += 0.65;
  birdY += birdVel;
  pipeX -= 7;

  if (pipeX < -65) {
    pipeX = 800;
    pipeGapY = random(110, 310);
    flappyScore++;
    if (flappyScore > flappyBest) flappyBest = flappyScore;
  }

  int gapH = 135;
  gfx->fillRect(pipeX, 32, 60, pipeGapY - 32, 0x05E0);
  gfx->fillRect(pipeX, pipeGapY + gapH, 60, 436 - (pipeGapY + gapH), 0x05E0);

  gfx->fillRoundRect(142, (int)birdY - 14, 30, 26, 8, 0xFFE0);
  gfx->fillCircle(164, (int)birdY - 6, 4, BLACK);
  gfx->fillTriangle(172, (int)birdY - 2, 172, (int)birdY + 6, 180, (int)birdY + 2, 0xFD20);

  gfx->fillRect(15, 40, 220, 28, 0x3DDF);
  gfx->setTextColor(BLACK, 0x3DDF);
  gfx->setTextSize(2);
  gfx->setCursor(20, 45);
  gfx->printf("Score: %d  Best: %d", flappyScore, flappyBest);

  bool hitPipe = (172 > pipeX && 142 < pipeX + 60) &&
                 (birdY - 14 < pipeGapY || birdY + 12 > pipeGapY + gapH);
  if (birdY < 45 || birdY > 422 || hitPipe) {
    flappyGameOver = true;
    gfx->fillRoundRect(240, 170, 320, 130, 20, 0x18E3);
    gfx->setTextColor(WHITE, 0x18E3);
    gfx->setTextSize(3);
    gfx->setCursor(305, 195);
    gfx->print("GAME OVER");
    gfx->setTextSize(2);
    gfx->setCursor(285, 245);
    gfx->print("Tap screen to retry");
  }
}

// ==========================================
// APP 2: CALCULATOR
// ==========================================
void drawCalc() {
  gfx->fillScreen(0x0841);
  drawStatusBar();
  drawNavBar(true);

  gfx->fillRoundRect(180, 48, 440, 68, 12, 0x18E3);
  gfx->setTextColor(WHITE, 0x18E3);
  gfx->setTextSize(4);
  gfx->setCursor(200, 68);
  gfx->print(calcDisplay);

  const char* btns[16] = {
    "7","8","9","/",
    "4","5","6","*",
    "1","2","3","-",
    "C","0","=","+"
  };
  int sx = 180, sy = 130, bw = 100, bh = 66, gap = 12;
  for (int i = 0; i < 16; i++) {
    int c = i % 4, r = i / 4;
    int bx = sx + c * (bw + gap);
    int by = sy + r * (bh + gap);
    uint16_t bg = (c == 3 || i == 14) ? accentColor : (i == 12 ? 0x8800 : 0x2124);
    uint16_t fg = (c == 3 || i == 14) ? BLACK : WHITE;
    gfx->fillRoundRect(bx, by, bw, bh, 12, bg);
    gfx->setTextColor(fg, bg);
    gfx->setTextSize(3);
    gfx->setCursor(bx + 40, by + 20);
    gfx->print(btns[i]);
  }
}

// ==========================================
// APP 3: NOTES (WITH KEYBOARD)
// ==========================================
void drawNotes() {
  gfx->fillScreen(0x0841);
  drawStatusBar();
  drawNavBar(true);

  gfx->fillRoundRect(30, 44, 740, 155, 12, 0x18E3);
  gfx->setTextColor(WHITE, 0x18E3);
  gfx->setTextSize(2);
  gfx->setCursor(45, 58);
  gfx->print(noteText + "_");

  const char* row1 = "QWERTYUIOP";
  const char* row2 = "ASDFGHJKL";
  const char* row3 = "ZXCVBNM";

  for (int i = 0; i < 10; i++) {
    int bx = 35 + i * 74, by = 212;
    gfx->fillRoundRect(bx, by, 66, 50, 8, 0x2965);
    gfx->setTextColor(WHITE, 0x2965);
    gfx->setCursor(bx + 25, by + 16);
    gfx->print(row1[i]);
  }
  for (int i = 0; i < 9; i++) {
    int bx = 70 + i * 74, by = 270;
    gfx->fillRoundRect(bx, by, 66, 50, 8, 0x2965);
    gfx->setTextColor(WHITE, 0x2965);
    gfx->setCursor(bx + 25, by + 16);
    gfx->print(row2[i]);
  }
  for (int i = 0; i < 7; i++) {
    int bx = 144 + i * 74, by = 328;
    gfx->fillRoundRect(bx, by, 66, 50, 8, 0x2965);
    gfx->setTextColor(WHITE, 0x2965);
    gfx->setCursor(bx + 25, by + 16);
    gfx->print(row3[i]);
  }
  gfx->fillRoundRect(220, 384, 260, 44, 8, 0x2965);
  gfx->setCursor(315, 398);
  gfx->print("SPACE");

  gfx->fillRoundRect(500, 384, 120, 44, 8, 0x8800);
  gfx->setCursor(530, 398);
  gfx->print("DEL");

  gfx->fillRoundRect(640, 384, 120, 44, 8, accentColor);
  gfx->setTextColor(BLACK, accentColor);
  gfx->setCursor(672, 398);
  gfx->print("SAVE");
}

// ==========================================
// APP 4: PAINT
// ==========================================
void drawPaint() {
  gfx->fillScreen(WHITE);
  drawStatusBar();
  drawNavBar(true);

  uint16_t colors[6] = {BLACK, RED, GREEN, BLUE, YELLOW, MAGENTA};
  for (int i = 0; i < 6; i++) {
    gfx->fillRect(20 + i * 65, 38, 55, 36, colors[i]);
    gfx->drawRect(20 + i * 65, 38, 55, 36, DARKGREY);
  }
  gfx->fillRoundRect(660, 38, 120, 36, 8, 0x8800);
  gfx->setTextColor(WHITE, 0x8800);
  gfx->setTextSize(2);
  gfx->setCursor(688, 48);
  gfx->print("CLEAR");
}

// ==========================================
// APP 5: SETTINGS
// ==========================================
void drawSettings() {
  gfx->fillScreen(0x0841);
  drawStatusBar();
  drawNavBar(true);

  gfx->setTextColor(WHITE, 0x0841);
  gfx->setTextSize(3);
  gfx->setCursor(40, 50);
  gfx->print("Storm OS Settings");

  gfx->fillRoundRect(40, 100, 720, 75, 14, 0x18E3);
  gfx->setTextSize(2);
  gfx->setCursor(60, 128);
  gfx->printf("Screen Brightness: %d%%", (brightness * 100) / 255);

  gfx->fillRoundRect(500, 112, 100, 50, 10, 0x2965);
  gfx->setCursor(540, 128);
  gfx->print("-");
  gfx->fillRoundRect(620, 112, 100, 50, 10, accentColor);
  gfx->setTextColor(BLACK, accentColor);
  gfx->setCursor(662, 128);
  gfx->print("+");

  gfx->fillRoundRect(40, 195, 720, 85, 14, 0x18E3);
  gfx->setTextColor(WHITE, 0x18E3);
  gfx->setCursor(60, 228);
  gfx->print("Theme Accent:");

  uint16_t themes[4] = {0x05FF, 0x07E0, 0xFD20, 0xF81F};
  for (int i = 0; i < 4; i++) {
    gfx->fillCircle(340 + i * 95, 237, 26, themes[i]);
    if (accentColor == themes[i]) {
      gfx->drawCircle(340 + i * 95, 237, 30, WHITE);
    }
  }

  gfx->fillRoundRect(40, 300, 720, 75, 14, 0x18E3);
  gfx->setTextColor(WHITE, 0x18E3);
  gfx->setCursor(60, 328);
  gfx->print("Adjust Clock:");

  gfx->fillRoundRect(420, 312, 140, 50, 10, 0x2965);
  gfx->setCursor(450, 328);
  gfx->print("+1 Hour");

  gfx->fillRoundRect(580, 312, 140, 50, 10, 0x2965);
  gfx->setCursor(612, 328);
  gfx->print("+1 Min");
}

// ==========================================
// APP 6: SYSTEM & STORAGE INFO
// ==========================================
void drawSysInfo() {
  gfx->fillScreen(0x0841);
  drawStatusBar();
  drawNavBar(true);

  gfx->fillRoundRect(40, 55, 720, 355, 16, 0x18E3);
  gfx->setTextColor(accentColor, 0x18E3);
  gfx->setTextSize(3);
  gfx->setCursor(70, 80);
  gfx->print("STORM OS v1.0 - SYSTEM INFO");

  gfx->setTextColor(WHITE, 0x18E3);
  gfx->setTextSize(2);
  gfx->setCursor(70, 140);
  gfx->printf("Chip: ESP32-S3 Dual-Core @ %d MHz", ESP.getCpuFreqMHz());
  gfx->setCursor(70, 180);
  gfx->printf("Total Flash: %d MB (Internal Storage)", ESP.getFlashChipSize() / (1024 * 1024));
  gfx->setCursor(70, 220);
  gfx->printf("Free Heap RAM: %d KB", ESP.getFreeHeap() / 1024);
  gfx->setCursor(70, 260);
  gfx->printf("Free PSRAM: %d KB", ESP.getFreePsram() / 1024);
  gfx->setCursor(70, 300);
  gfx->print("Display: 800x480 IPS RGB (ST7262 + GT911)");
  gfx->setCursor(70, 340);
  gfx->print("SD Card Required: NONE (100% Internal)");
}

// ==========================================
// NAVIGATION & TOUCH ROUTER
// ==========================================
void switchScreen(ScreenState next) {
  currentScreen = next;
  switch (next) {
    case SCREEN_LOCK:  drawLockScreen(); break;
    case SCREEN_PIN:   pinInput = ""; pinError = false; drawPinScreen(); break;
    case SCREEN_HOME:  drawHomeScreen(); break;
    case APP_FLAPPY:   initFlappy(); break;
    case APP_CALC:     drawCalc(); break;
    case APP_NOTES:    drawNotes(); break;
    case APP_PAINT:    drawPaint(); break;
    case APP_SETTINGS: drawSettings(); break;
    case APP_SYSINFO:  drawSysInfo(); break;
    default: break;
  }
}

void handleTouch() {
  ts.read();
  if (!ts.isTouched) return;

  int x = map(ts.points[0].x, 800, 0, 0, 799);
  int y = map(ts.points[0].y, 480, 0, 0, 479);
  if (x < 0) x = ts.points[0].x;
  if (y < 0) y = ts.points[0].y;

  if (currentScreen == APP_PAINT && y > 80 && y < 432) {
    gfx->fillCircle(x, y, 6, brushColor);
    return;
  }

  if (millis() - lastTouchTime < 180) return;
  lastTouchTime = millis();

  if (currentScreen >= APP_FLAPPY && inRect(x, y, 330, 442, 140, 32)) {
    switchScreen(SCREEN_HOME);
    return;
  }

  if (currentScreen == SCREEN_LOCK) {
    if (inRect(x, y, 280, 340, 240, 60)) {
      switchScreen(SCREEN_PIN);
    }
  }
  else if (currentScreen == SCREEN_PIN) {
    const char* keys[12] = {"1","2","3","4","5","6","7","8","9","CLR","0","OK"};
    int startX = 235, startY = 150, btnW = 100, btnH = 68, gap = 15;
    for (int i = 0; i < 12; i++) {
      int bx = startX + (i % 3) * (btnW + gap);
      int by = startY + (i / 3) * (btnH + gap);
      if (inRect(x, y, bx, by, btnW, btnH)) {
        if (i == 9) {
          pinInput = "";
          pinError = false;
        } else if (i == 11) {
          if (pinInput == CORRECT_PIN) {
            switchScreen(SCREEN_HOME);
            return;
          } else {
            pinError = true;
            pinInput = "";
          }
        } else if (pinInput.length() < 4) {
          pinError = false;
          pinInput += keys[i];
          if (pinInput == CORRECT_PIN) {
            switchScreen(SCREEN_HOME);
            return;
          }
        }
        drawPinScreen();
        break;
      }
    }
  }
  else if (currentScreen == SCREEN_HOME) {
    if (inRect(x, y, 330, 442, 140, 32)) {
      switchScreen(SCREEN_LOCK);
      return;
    }
    int startX = 95, startY = 95, iconW = 150, iconH = 135, gapX = 80, gapY = 35;
    for (int i = 0; i < 6; i++) {
      int ix = startX + (i % 3) * (iconW + gapX);
      int iy = startY + (i / 3) * (iconH + gapY);
      if (inRect(x, y, ix, iy, iconW, iconH)) {
        switchScreen(apps[i].target);
        return;
      }
    }
  }
  else if (currentScreen == APP_FLAPPY) {
    if (flappyGameOver) {
      initFlappy();
    } else {
      birdVel = -8.5;
    }
  }
  else if (currentScreen == APP_CALC) {
    const char* btns[16] = {"7","8","9","/","4","5","6","*","1","2","3","-","C","0","=","+"};
    int sx = 180, sy = 130, bw = 100, bh = 66, gap = 12;
    for (int i = 0; i < 16; i++) {
      int bx = sx + (i % 4) * (bw + gap);
      int by = sy + (i / 4) * (bh + gap);
      if (inRect(x, y, bx, by, bw, bh)) {
        String k = btns[i];
        if (k == "C") {
          calcDisplay = "0"; calcFirstNum = 0; calcOp = 0; calcNewInput = true;
        } else if (k == "+" || k == "-" || k == "*" || k == "/") {
          calcFirstNum = calcDisplay.toDouble();
          calcOp = k[0];
          calcNewInput = true;
        } else if (k == "=") {
          double second = calcDisplay.toDouble();
          double res = second;
          if (calcOp == '+') res = calcFirstNum + second;
          if (calcOp == '-') res = calcFirstNum - second;
          if (calcOp == '*') res = calcFirstNum * second;
          if (calcOp == '/' && second != 0) res = calcFirstNum / second;
          calcDisplay = String(res, 2);
          if (calcDisplay.endsWith(".00")) calcDisplay.remove(calcDisplay.length() - 3);
          calcNewInput = true;
        } else {
          if (calcNewInput || calcDisplay == "0") {
            calcDisplay = k;
            calcNewInput = false;
          } else if (calcDisplay.length() < 12) {
            calcDisplay += k;
          }
        }
        drawCalc();
        break;
      }
    }
  }
  else if (currentScreen == APP_NOTES) {
    const char* row1 = "QWERTYUIOP";
    const char* row2 = "ASDFGHJKL";
    const char* row3 = "ZXCVBNM";
    for (int i = 0; i < 10; i++) {
      if (inRect(x, y, 35 + i * 74, 212, 66, 50)) { noteText += row1[i]; drawNotes(); return; }
    }
    for (int i = 0; i < 9; i++) {
      if (inRect(x, y, 70 + i * 74, 270, 66, 50)) { noteText += row2[i]; drawNotes(); return; }
    }
    for (int i = 0; i < 7; i++) {
      if (inRect(x, y, 144 + i * 74, 328, 66, 50)) { noteText += row3[i]; drawNotes(); return; }
    }
    if (inRect(x, y, 220, 384, 260, 44)) { noteText += " "; drawNotes(); }
    else if (inRect(x, y, 500, 384, 120, 44) && noteText.length() > 0) {
      noteText.remove(noteText.length() - 1); drawNotes();
    }
    else if (inRect(x, y, 640, 384, 120, 44)) {
      prefs.putString("note", noteText);
      gfx->fillRoundRect(300, 100, 200, 40, 10, GREEN);
      gfx->setTextColor(BLACK, GREEN);
      gfx->setCursor(355, 112);
      gfx->print("SAVED!");
      delay(400);
      drawNotes();
    }
  }
  else if (currentScreen == APP_PAINT) {
    uint16_t colors[6] = {BLACK, RED, GREEN, BLUE, YELLOW, MAGENTA};
    for (int i = 0; i < 6; i++) {
      if (inRect(x, y, 20 + i * 65, 38, 55, 36)) { brushColor = colors[i]; return; }
    }
    if (inRect(x, y, 660, 38, 120, 36)) { drawPaint(); }
  }
  else if (currentScreen == APP_SETTINGS) {
    if (inRect(x, y, 500, 112, 100, 50)) {
      brightness = max(40, brightness - 30);
      analogWrite(TFT_BL, brightness);
      drawSettings();
    } else if (inRect(x, y, 620, 112, 100, 50)) {
      brightness = min(255, brightness + 30);
      analogWrite(TFT_BL, brightness);
      drawSettings();
    }
    uint16_t themes[4] = {0x05FF, 0x07E0, 0xFD20, 0xF81F};
    for (int i = 0; i < 4; i++) {
      if (inRect(x, y, 310 + i * 95, 207, 60, 60)) {
        accentColor = themes[i];
        drawSettings();
        return;
      }
    }
    if (inRect(x, y, 420, 312, 140, 50)) { startHour = (startHour + 1) % 24; drawSettings(); }
    if (inRect(x, y, 580, 312, 140, 50)) { startMin = (startMin + 1) % 60; drawSettings(); }
  }
}

void setup() {
  Serial.begin(115200);
  prefs.begin("stormos", false);
  noteText = prefs.getString("note", "WELCOME TO STORM OS!");

  gfx->begin();
  pinMode(TFT_BL, OUTPUT);
  analogWrite(TFT_BL, brightness);

  ts.begin();
  ts.setRotation(ROTATION_INVERTED);

  bootMillis = millis();
  runBootAnimation();
  switchScreen(SCREEN_LOCK);
}

void loop() {
  handleTouch();
  if (currentScreen == APP_FLAPPY) {
    updateFlappy();
  }
}
