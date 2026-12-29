#include <Arduino.h>
#include <WiFi.h>
#include <Preferences.h>
#include <LovyanGFX.hpp>
#include <lgfx/v1/platforms/esp32s3/Panel_RGB.hpp>
#include <lgfx/v1/platforms/esp32s3/Bus_RGB.hpp>

// ==========================================
// HOSYOND 5" (ESP32-8048S050C) HARDWARE CONFIG
// ==========================================
class LGFX : public lgfx::LGFX_Device {
  lgfx::Bus_RGB _bus_instance;
  lgfx::Panel_RGB _panel_instance;
  lgfx::Light_PWM _light_instance;
  lgfx::Touch_GT911 _touch_instance;

public:
  LGFX(void) {
    {
      auto cfg = _panel_instance.config();
      cfg.memory_width = 800;
      cfg.memory_height = 480;
      cfg.panel_width = 800;
      cfg.panel_height = 480;
      cfg.offset_x = 0;
      cfg.offset_y = 0;
      _panel_instance.config(cfg);
    }
    {
      auto cfg = _bus_instance.config();
      cfg.panel = &_panel_instance;
      cfg.pin_d0  = GPIO_NUM_8;  // B0
      cfg.pin_d1  = GPIO_NUM_3;  // B1
      cfg.pin_d2  = GPIO_NUM_46; // B2
      cfg.pin_d3  = GPIO_NUM_9;  // B3
      cfg.pin_d4  = GPIO_NUM_1;  // B4
      cfg.pin_d5  = GPIO_NUM_5;  // G0
      cfg.pin_d6  = GPIO_NUM_6;  // G1
      cfg.pin_d7  = GPIO_NUM_7;  // G2
      cfg.pin_d8  = GPIO_NUM_15; // G3
      cfg.pin_d9  = GPIO_NUM_16; // G4
      cfg.pin_d10 = GPIO_NUM_4;  // G5
      cfg.pin_d11 = GPIO_NUM_45; // R0
      cfg.pin_d12 = GPIO_NUM_48; // R1
      cfg.pin_d13 = GPIO_NUM_47; // R2
      cfg.pin_d14 = GPIO_NUM_21; // R3
      cfg.pin_d15 = GPIO_NUM_14; // R4

      cfg.pin_henable = GPIO_NUM_40;
      cfg.pin_vsync   = GPIO_NUM_41;
      cfg.pin_hsync   = GPIO_NUM_39;
      cfg.pin_pclk    = GPIO_NUM_42;
      cfg.freq_write  = 14000000;

      cfg.hsync_polarity    = 0;
      cfg.hsync_front_porch = 8;
      cfg.hsync_pulse_width = 4;
      cfg.hsync_back_porch  = 8;
      cfg.vsync_polarity    = 0;
      cfg.vsync_front_porch = 8;
      cfg.vsync_pulse_width = 4;
      cfg.vsync_back_porch  = 8;
      cfg.pclk_idle_high    = 1;
      _bus_instance.config(cfg);
    }
    _panel_instance.setBus(&_bus_instance);

    {
      auto cfg = _light_instance.config();
      cfg.pin_bl = GPIO_NUM_2;
      _light_instance.config(cfg);
    }
    _panel_instance.light(&_light_instance);

    {
      auto cfg = _touch_instance.config();
      cfg.x_min = 0;
      cfg.x_max = 799;
      cfg.y_min = 0;
      cfg.y_max = 479;
      cfg.pin_int = GPIO_NUM_18;
      cfg.bus_shared = false;
      cfg.offset_rotation = 0;
      cfg.i2c_port = I2C_NUM_0;
      cfg.pin_sda = GPIO_NUM_19;
      cfg.pin_scl = GPIO_NUM_20;
      cfg.pin_rst = GPIO_NUM_38;
      cfg.freq = 400000;
      _touch_instance.config(cfg);
    }
    _panel_instance.setTouch(&_touch_instance);
    setPanel(&_panel_instance);
  }
};

LGFX tft;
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
int brightness = 220;
String pinInput = "";
const String CORRECT_PIN = "4095";
bool pinError = false;

// Touch debounce
uint16_t tx = 0, ty = 0;
bool touched = false;
unsigned long lastTouchTime = 0;

// Simulated / NTP Clock
unsigned long bootMillis = 0;
int startHour = 12, startMin = 0;

// App States
// 1. Flappy Bird
float birdY = 240, birdVel = 0;
int pipeX = 800, pipeGapY = 200;
int flappyScore = 0, flappyBest = 0;
bool flappyGameOver = false;
unsigned long lastFlappyFrame = 0;

// 2. Calculator
String calcDisplay = "0";
double calcFirstNum = 0;
char calcOp = 0;
bool calcNewInput = true;

// 3. Notes
String noteText = "";
bool capsLock = true;

// 4. Paint
uint16_t brushColor = TFT_CYAN;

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
  tft.fillRect(0, 0, 800, 32, 0x10A2);
  tft.setTextColor(TFT_WHITE, 0x10A2);
  tft.setTextSize(2);
  tft.setCursor(16, 8);
  tft.print("STORM OS");

  String t = getTimeString();
  tft.setCursor(350, 8);
  tft.print(t);

  // WiFi & Battery Icons
  tft.setCursor(640, 8);
  tft.setTextColor(WiFi.status() == WL_CONNECTED ? TFT_GREEN : TFT_LIGHTGREY, 0x10A2);
  tft.print(WiFi.status() == WL_CONNECTED ? "WiFi" : "NoWiFi");

  tft.drawRect(735, 8, 42, 16, TFT_WHITE);
  tft.fillRect(777, 12, 4, 8, TFT_WHITE);
  tft.fillRect(738, 11, 36, 10, TFT_GREEN);
}

void drawNavBar(bool showBack = true) {
  tft.fillRect(0, 436, 800, 44, 0x10A2);
  if (showBack) {
    tft.fillRoundRect(330, 442, 140, 32, 12, 0x2965);
    tft.setTextColor(TFT_WHITE, 0x2965);
    tft.setTextSize(2);
    tft.setCursor(368, 450);
    tft.print("HOME");
  }
}

// ==========================================
// BOOT SCREEN (CLOUD + LIGHTNING + STORM OS)
// ==========================================
void runBootAnimation() {
  tft.fillScreen(0x0841); // Deep storm navy

  // Draw Storm Cloud (overlapping circles + base)
  int cx = 400, cy = 155;
  uint16_t cloudDark = 0x4A69;
  uint16_t cloudLight = 0x7BEF;
  tft.fillCircle(cx - 65, cy + 10, 42, cloudDark);
  tft.fillCircle(cx + 65, cy + 10, 42, cloudDark);
  tft.fillCircle(cx - 25, cy - 15, 52, cloudLight);
  tft.fillCircle(cx + 30, cy - 10, 48, cloudLight);
  tft.fillRoundRect(cx - 95, cy + 5, 190, 50, 20, cloudLight);

  // Draw Glowing Lightning Bolt coming down from cloud
  uint16_t boltGlow = 0xFD20; // Orange-gold
  uint16_t boltCore = 0xFFE0; // Bright yellow
  tft.fillTriangle(cx + 5, cy + 45, cx - 28, cy + 115, cx + 10, cy + 115, boltGlow);
  tft.fillTriangle(cx - 5, cy + 105, cx + 28, cy + 105, cx - 18, cy + 185, boltGlow);

  tft.fillTriangle(cx + 3, cy + 50, cx - 22, cy + 112, cx + 8, cy + 112, boltCore);
  tft.fillTriangle(cx - 3, cy + 108, cx + 22, cy + 108, cx - 15, cy + 178, boltCore);

  // Text: STORM OS
  tft.setTextColor(TFT_WHITE, 0x0841);
  tft.setTextSize(4);
  tft.setCursor(305, 355);
  tft.print("STORM OS");

  // Loading bar
  tft.drawRoundRect(250, 410, 300, 16, 8, 0x4A69);
  for (int i = 0; i <= 292; i += 8) {
    tft.fillRoundRect(254, 414, i, 8, 4, accentColor);
    delay(25);
  }
  delay(250);
}

// ==========================================
// LOCK SCREEN & PIN PAD (4095)
// ==========================================
void drawLockScreen() {
  tft.fillScreen(0x0862);
  // Subtle storm accent ring
  tft.drawCircle(400, 190, 130, 0x18E3);

  tft.setTextColor(TFT_WHITE, 0x0862);
  tft.setTextSize(6);
  String t = getTimeString();
  tft.setCursor(255, 145);
  tft.print(t);

  tft.setTextSize(2);
  tft.setTextColor(accentColor, 0x0862);
  tft.setCursor(315, 225);
  tft.print("STORM OS LOCKED");

  // Unlock button
  tft.fillRoundRect(280, 340, 240, 60, 30, accentColor);
  tft.setTextColor(TFT_BLACK, accentColor);
  tft.setTextSize(3);
  tft.setCursor(322, 358);
  tft.print("UNLOCK");
}

void drawPinScreen() {
  tft.fillScreen(0x0841);
  tft.setTextColor(TFT_WHITE, 0x0841);
  tft.setTextSize(3);
  tft.setCursor(295, 25);
  tft.print("ENTER PASSCODE");

  // PIN Dots box
  tft.fillRoundRect(275, 70, 250, 48, 12, 0x18E3);
  for (int i = 0; i < 4; i++) {
    int dx = 315 + i * 55;
    if (i < pinInput.length()) {
      tft.fillCircle(dx, 94, 10, pinError ? TFT_RED : accentColor);
    } else {
      tft.drawCircle(dx, 94, 10, TFT_LIGHTGREY);
    }
  }
  if (pinError) {
    tft.setTextColor(TFT_RED, 0x0841);
    tft.setTextSize(2);
    tft.setCursor(318, 124);
    tft.print("WRONG PIN (4095)");
  }

  // Keypad 1-9, C, 0, OK
  const char* keys[12] = {"1","2","3","4","5","6","7","8","9","CLR","0","OK"};
  int startX = 235, startY = 150;
  int btnW = 100, btnH = 68, gap = 15;

  for (int i = 0; i < 12; i++) {
    int col = i % 3;
    int row = i / 3;
    int bx = startX + col * (btnW + gap);
    int by = startY + row * (btnH + gap);
    uint16_t bg = (i == 11) ? accentColor : ((i == 9) ? 0x8800 : 0x2124);
    uint16_t fg = (i == 11) ? TFT_BLACK : TFT_WHITE;

    tft.fillRoundRect(bx, by, btnW, btnH, 16, bg);
    tft.setTextColor(fg, bg);
    tft.setTextSize(3);
    int txOff = (strlen(keys[i]) > 1) ? 22 : 42;
    tft.setCursor(bx + txOff, by + 22);
    tft.print(keys[i]);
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
  tft.fillScreen(0x0841);
  drawStatusBar();

  // Welcome Header
  tft.setTextColor(TFT_WHITE, 0x0841);
  tft.setTextSize(2);
  tft.setCursor(40, 50);
  tft.print("Welcome to Storm OS");

  // 3x2 App Grid
  int startX = 95, startY = 95;
  int iconW = 150, iconH = 135, gapX = 80, gapY = 35;

  for (int i = 0; i < 6; i++) {
    int col = i % 3;
    int row = i / 3;
    int ix = startX + col * (iconW + gapX);
    int iy = startY + row * (iconH + gapY);

    tft.fillRoundRect(ix, iy, iconW, iconH, 24, 0x18E3);
    tft.fillRoundRect(ix + 35, iy + 18, 80, 70, 18, apps[i].color);

    // Simple icon emblem
    tft.setTextColor(TFT_BLACK, apps[i].color);
    tft.setTextSize(3);
    tft.setCursor(ix + 65, iy + 40);
    tft.print(apps[i].name[0]);

    // Label
    tft.setTextColor(TFT_WHITE, 0x18E3);
    tft.setTextSize(2);
    int labelX = ix + (iconW - strlen(apps[i].name) * 12) / 2;
    tft.setCursor(labelX, iy + 102);
    tft.print(apps[i].name);
  }

  // Lock button in bottom bar
  tft.fillRect(0, 436, 800, 44, 0x10A2);
  tft.fillRoundRect(330, 442, 140, 32, 12, 0x8800);
  tft.setTextColor(TFT_WHITE, 0x8800);
  tft.setTextSize(2);
  tft.setCursor(368, 450);
  tft.print("LOCK");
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
  tft.fillScreen(0x3DDF); // Sky blue
  drawStatusBar();
  drawNavBar(true);
}

void updateFlappy() {
  if (millis() - lastFlappyFrame < 25) return;
  lastFlappyFrame = millis();

  if (flappyGameOver) return;

  // Erase old bird & pipes
  tft.fillRect(140, (int)birdY - 16, 36, 32, 0x3DDF);
  tft.fillRect(pipeX, 32, 65, 404, 0x3DDF);

  // Physics
  birdVel += 0.65;
  birdY += birdVel;
  pipeX -= 7;

  if (pipeX < -65) {
    pipeX = 800;
    pipeGapY = random(110, 310);
    flappyScore++;
    if (flappyScore > flappyBest) flappyBest = flappyScore;
  }

  // Draw Pipe
  int gapH = 135;
  tft.fillRect(pipeX, 32, 60, pipeGapY - 32, 0x05E0);
  tft.fillRect(pipeX, pipeGapY + gapH, 60, 436 - (pipeGapY + gapH), 0x05E0);

  // Draw Bird
  tft.fillRoundRect(142, (int)birdY - 14, 30, 26, 8, 0xFFE0);
  tft.fillCircle(164, (int)birdY - 6, 4, TFT_BLACK);
  tft.fillTriangle(172, (int)birdY - 2, 172, (int)birdY + 6, 180, (int)birdY + 2, 0xFD20);

  // Score HUD
  tft.fillRect(15, 40, 220, 28, 0x3DDF);
  tft.setTextColor(TFT_BLACK, 0x3DDF);
  tft.setTextSize(2);
  tft.setCursor(20, 45);
  tft.printf("Score: %d  Best: %d", flappyScore, flappyBest);

  // Collisions
  bool hitPipe = (172 > pipeX && 142 < pipeX + 60) &&
                 (birdY - 14 < pipeGapY || birdY + 12 > pipeGapY + gapH);
  if (birdY < 45 || birdY > 422 || hitPipe) {
    flappyGameOver = true;
    tft.fillRoundRect(240, 170, 320, 130, 20, 0x18E3);
    tft.setTextColor(TFT_WHITE, 0x18E3);
    tft.setTextSize(3);
    tft.setCursor(305, 195);
    tft.print("GAME OVER");
    tft.setTextSize(2);
    tft.setCursor(285, 245);
    tft.print("Tap screen to retry");
  }
}

// ==========================================
// APP 2: CALCULATOR
// ==========================================
void drawCalc() {
  tft.fillScreen(0x0841);
  drawStatusBar();
  drawNavBar(true);

  // Display
  tft.fillRoundRect(180, 48, 440, 68, 12, 0x18E3);
  tft.setTextColor(TFT_WHITE, 0x18E3);
  tft.setTextSize(4);
  tft.setCursor(200, 68);
  tft.print(calcDisplay);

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
    uint16_t fg = (c == 3 || i == 14) ? TFT_BLACK : TFT_WHITE;
    tft.fillRoundRect(bx, by, bw, bh, 12, bg);
    tft.setTextColor(fg, bg);
    tft.setTextSize(3);
    tft.setCursor(bx + 40, by + 20);
    tft.print(btns[i]);
  }
}

// ==========================================
// APP 3: NOTES (WITH KEYBOARD)
// ==========================================
void drawNotes() {
  tft.fillScreen(0x0841);
  drawStatusBar();
  drawNavBar(true);

  // Note Box
  tft.fillRoundRect(30, 44, 740, 155, 12, 0x18E3);
  tft.setTextColor(TFT_WHITE, 0x18E3);
  tft.setTextSize(2);
  tft.setCursor(45, 58);
  tft.print(noteText + "_");

  // Simple On-Screen Keyboard
  const char* row1 = "QWERTYUIOP";
  const char* row2 = "ASDFGHJKL";
  const char* row3 = "ZXCVBNM";

  for (int i = 0; i < 10; i++) {
    int bx = 35 + i * 74, by = 212;
    tft.fillRoundRect(bx, by, 66, 50, 8, 0x2965);
    tft.setTextColor(TFT_WHITE, 0x2965);
    tft.setCursor(bx + 25, by + 16);
    tft.print(row1[i]);
  }
  for (int i = 0; i < 9; i++) {
    int bx = 70 + i * 74, by = 270;
    tft.fillRoundRect(bx, by, 66, 50, 8, 0x2965);
    tft.setTextColor(TFT_WHITE, 0x2965);
    tft.setCursor(bx + 25, by + 16);
    tft.print(row2[i]);
  }
  for (int i = 0; i < 7; i++) {
    int bx = 144 + i * 74, by = 328;
    tft.fillRoundRect(bx, by, 66, 50, 8, 0x2965);
    tft.setTextColor(TFT_WHITE, 0x2965);
    tft.setCursor(bx + 25, by + 16);
    tft.print(row3[i]);
  }
  // Space, Backspace, Save
  tft.fillRoundRect(220, 384, 260, 44, 8, 0x2965);
  tft.setCursor(315, 398);
  tft.print("SPACE");

  tft.fillRoundRect(500, 384, 120, 44, 8, 0x8800);
  tft.setCursor(530, 398);
  tft.print("DEL");

  tft.fillRoundRect(640, 384, 120, 44, 8, accentColor);
  tft.setTextColor(TFT_BLACK, accentColor);
  tft.setCursor(672, 398);
  tft.print("SAVE");
}

// ==========================================
// APP 4: PAINT
// ==========================================
void drawPaint() {
  tft.fillScreen(TFT_WHITE);
  drawStatusBar();
  drawNavBar(true);

  uint16_t colors[6] = {TFT_BLACK, TFT_RED, TFT_GREEN, TFT_BLUE, TFT_YELLOW, TFT_MAGENTA};
  for (int i = 0; i < 6; i++) {
    tft.fillRect(20 + i * 65, 38, 55, 36, colors[i]);
    tft.drawRect(20 + i * 65, 38, 55, 36, TFT_DARKGREY);
  }
  tft.fillRoundRect(660, 38, 120, 36, 8, 0x8800);
  tft.setTextColor(TFT_WHITE, 0x8800);
  tft.setTextSize(2);
  tft.setCursor(688, 48);
  tft.print("CLEAR");
}

// ==========================================
// APP 5: SETTINGS
// ==========================================
void drawSettings() {
  tft.fillScreen(0x0841);
  drawStatusBar();
  drawNavBar(true);

  tft.setTextColor(TFT_WHITE, 0x0841);
  tft.setTextSize(3);
  tft.setCursor(40, 50);
  tft.print("Storm OS Settings");

  // Brightness Controls
  tft.fillRoundRect(40, 100, 720, 75, 14, 0x18E3);
  tft.setTextSize(2);
  tft.setCursor(60, 128);
  tft.printf("Screen Brightness: %d%%", (brightness * 100) / 255);

  tft.fillRoundRect(500, 112, 100, 50, 10, 0x2965);
  tft.setCursor(540, 128);
  tft.print("-");
  tft.fillRoundRect(620, 112, 100, 50, 10, accentColor);
  tft.setTextColor(TFT_BLACK, accentColor);
  tft.setCursor(662, 128);
  tft.print("+");

  // Accent Color Picker
  tft.fillRoundRect(40, 195, 720, 85, 14, 0x18E3);
  tft.setTextColor(TFT_WHITE, 0x18E3);
  tft.setCursor(60, 228);
  tft.print("Theme Accent:");

  uint16_t themes[4] = {0x05FF, 0x07E0, 0xFD20, 0xF81F};
  for (int i = 0; i < 4; i++) {
    tft.fillCircle(340 + i * 95, 237, 26, themes[i]);
    if (accentColor == themes[i]) {
      tft.drawCircle(340 + i * 95, 237, 30, TFT_WHITE);
    }
  }

  // Clock Adjust (+1 Hr / +1 Min)
  tft.fillRoundRect(40, 300, 720, 75, 14, 0x18E3);
  tft.setTextColor(TFT_WHITE, 0x18E3);
  tft.setCursor(60, 328);
  tft.print("Adjust Clock:");

  tft.fillRoundRect(420, 312, 140, 50, 10, 0x2965);
  tft.setCursor(450, 328);
  tft.print("+1 Hour");

  tft.fillRoundRect(580, 312, 140, 50, 10, 0x2965);
  tft.setCursor(612, 328);
  tft.print("+1 Min");
}

// ==========================================
// APP 6: SYSTEM & STORAGE INFO
// ==========================================
void drawSysInfo() {
  tft.fillScreen(0x0841);
  drawStatusBar();
  drawNavBar(true);

  tft.fillRoundRect(40, 55, 720, 355, 16, 0x18E3);
  tft.setTextColor(accentColor, 0x18E3);
  tft.setTextSize(3);
  tft.setCursor(70, 80);
  tft.print("STORM OS v1.0 - SYSTEM INFO");

  tft.setTextColor(TFT_WHITE, 0x18E3);
  tft.setTextSize(2);
  tft.setCursor(70, 140);
  tft.printf("Chip: ESP32-S3 Dual-Core @ %d MHz", ESP.getCpuFreqMHz());
  tft.setCursor(70, 180);
  tft.printf("Total Flash: %d MB (Internal Storage)", ESP.getFlashChipSize() / (1024 * 1024));
  tft.setCursor(70, 220);
  tft.printf("Free Heap RAM: %d KB", ESP.getFreeHeap() / 1024);
  tft.setCursor(70, 260);
  tft.printf("Free PSRAM: %d KB", ESP.getFreePsram() / 1024);
  tft.setCursor(70, 300);
  tft.print("Display: 800x480 IPS RGB (ST7262 + GT911)");
  tft.setCursor(70, 340);
  tft.print("SD Card Required: NONE (100% Internal)");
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
  uint16_t x, y;
  if (!tft.getTouch(&x, &y)) return;

  // Continuous drawing in Paint
  if (currentScreen == APP_PAINT && y > 80 && y < 432) {
    tft.fillCircle(x, y, 6, brushColor);
    return;
  }

  // Debounce UI taps
  if (millis() - lastTouchTime < 180) return;
  lastTouchTime = millis();

  // Global Home button on apps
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
        if (i == 9) { // CLR
          pinInput = "";
          pinError = false;
        } else if (i == 11) { // OK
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
      tft.fillRoundRect(300, 100, 200, 40, 10, TFT_GREEN);
      tft.setTextColor(TFT_BLACK, TFT_GREEN);
      tft.setCursor(355, 112);
      tft.print("SAVED!");
      delay(400);
      drawNotes();
    }
  }
  else if (currentScreen == APP_PAINT) {
    uint16_t colors[6] = {TFT_BLACK, TFT_RED, TFT_GREEN, TFT_BLUE, TFT_YELLOW, TFT_MAGENTA};
    for (int i = 0; i < 6; i++) {
      if (inRect(x, y, 20 + i * 65, 38, 55, 36)) { brushColor = colors[i]; return; }
    }
    if (inRect(x, y, 660, 38, 120, 36)) { drawPaint(); }
  }
  else if (currentScreen == APP_SETTINGS) {
    if (inRect(x, y, 500, 112, 100, 50)) {
      brightness = max(40, brightness - 30);
      tft.setBrightness(brightness);
      drawSettings();
    } else if (inRect(x, y, 620, 112, 100, 50)) {
      brightness = min(255, brightness + 30);
      tft.setBrightness(brightness);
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

  tft.init();
  tft.setRotation(0);
  tft.setBrightness(brightness);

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
