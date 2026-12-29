#include <Arduino.h>
#include <WiFi.h>
#include <Preferences.h>
#include <esp32_smartdisplay.h>

Preferences prefs;

// ==========================================
// OS STATE & GLOBALS
// ==========================================
lv_obj_t *scrBoot, *scrLock, *scrPin, *scrHome, *scrApp;
lv_obj_t *lblClockLock, *lblClockTop, *pinDots[4], *lblPinStatus;
lv_obj_t *bootBar;

String pinInput = "";
const String CORRECT_PIN = "4095";
unsigned long bootMillis = 0;
int startHour = 12, startMin = 0;
float backlightLevel = 0.8f;

// Flappy Bird state
lv_obj_t *flappyBird, *flappyPipeTop, *flappyPipeBot, *flappyHud, *flappyOverBox;
lv_timer_t *flappyTimer = nullptr;
float birdY = 200, birdVel = 0;
int pipeX = 800, pipeGapY = 180;
int flappyScore = 0, flappyBest = 0;
bool flappyDead = false;

// Calc state
lv_obj_t *lblCalc;
String calcDisp = "0";
double calcFirst = 0;
char calcOp = 0;
bool calcReset = true;

// Notes state
lv_obj_t *taNotes;

// ==========================================
// TIME HELPER
// ==========================================
String getTimeString() {
  unsigned long sec = (millis() - bootMillis) / 1000;
  int totalMin = startHour * 60 + startMin + (sec / 60);
  int h = (totalMin / 60) % 24;
  int m = totalMin % 60;
  int dh = h % 12;
  if (dh == 0) dh = 12;
  char buf[16];
  sprintf(buf, "%02d:%02d %s", dh, m, (h >= 12) ? "PM" : "AM");
  return String(buf);
}

// Forward declarations
void showLockScreen();
void showPinScreen();
void showHomeScreen();
void openFlappy();
void openCalc();
void openNotes();
void openPaint();
void openSettings();
void openSysInfo();

// ==========================================
// TOP STATUS BAR & BOTTOM NAV BAR
// ==========================================
void addStatusBar(lv_obj_t *parent) {
  lv_obj_t *bar = lv_obj_create(parent);
  lv_obj_set_size(bar, 800, 34);
  lv_obj_align(bar, LV_ALIGN_TOP_MID, 0, 0);
  lv_obj_set_style_bg_color(bar, lv_color_hex(0x0F172A), 0);
  lv_obj_set_style_border_width(bar, 0, 0);
  lv_obj_set_style_radius(bar, 0, 0);
  lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t *left = lv_label_create(bar);
  lv_label_set_text(left, "STORM OS");
  lv_obj_set_style_text_color(left, lv_color_hex(0x38BDF8), 0);
  lv_obj_align(left, LV_ALIGN_LEFT_MID, 8, 0);

  lblClockTop = lv_label_create(bar);
  lv_label_set_text(lblClockTop, getTimeString().c_str());
  lv_obj_set_style_text_color(lblClockTop, lv_color_white(), 0);
  lv_obj_align(lblClockTop, LV_ALIGN_CENTER, 0, 0);

  lv_obj_t *right = lv_label_create(bar);
  lv_label_set_text(right, "100% BAT");
  lv_obj_set_style_text_color(right, lv_color_hex(0x4ADE80), 0);
  lv_obj_align(right, LV_ALIGN_RIGHT_MID, -8, 0);
}

void addHomeButton(lv_obj_t *parent) {
  lv_obj_t *btn = lv_btn_create(parent);
  lv_obj_set_size(btn, 140, 36);
  lv_obj_align(btn, LV_ALIGN_BOTTOM_MID, 0, -6);
  lv_obj_set_style_bg_color(btn, lv_color_hex(0x1E293B), 0);
  lv_obj_set_style_radius(btn, 18, 0);
  lv_obj_add_event_cb(btn, [](lv_event_t *e) {
    if (flappyTimer) { lv_timer_del(flappyTimer); flappyTimer = nullptr; }
    showHomeScreen();
  }, LV_EVENT_CLICKED, NULL);

  lv_obj_t *lbl = lv_label_create(btn);
  lv_label_set_text(lbl, "HOME");
  lv_obj_center(lbl);
}

// ==========================================
// 1. BOOT SCREEN (CLOUD + LIGHTNING + STORM OS)
// ==========================================
void runBootScreen() {
  scrBoot = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scrBoot, lv_color_hex(0x060B19), 0);
  lv_scr_load(scrBoot);

  // Cloud puffs
  int puffs[4][4] = {
    {310, 120, 85, 85},
    {365, 95, 105, 105},
    {430, 105, 95, 95},
    {300, 145, 210, 65}
  };
  for (int i = 0; i < 4; i++) {
    lv_obj_t *c = lv_obj_create(scrBoot);
    lv_obj_set_pos(c, puffs[i][0], puffs[i][1]);
    lv_obj_set_size(c, puffs[i][2], puffs[i][3]);
    lv_obj_set_style_radius(c, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(c, lv_color_hex(0x94A3B8), 0);
    lv_obj_set_style_border_width(c, 0, 0);
  }

  // Lightning Bolt (using angled yellow bars)
  lv_obj_t *bolt1 = lv_obj_create(scrBoot);
  lv_obj_set_pos(bolt1, 385, 195);
  lv_obj_set_size(bolt1, 26, 75);
  lv_obj_set_style_bg_color(bolt1, lv_color_hex(0xFACC15), 0);
  lv_obj_set_style_border_width(bolt1, 0, 0);
  lv_obj_set_style_transform_angle(bolt1, 200, 0);

  lv_obj_t *bolt2 = lv_obj_create(scrBoot);
  lv_obj_set_pos(bolt2, 405, 250);
  lv_obj_set_size(bolt2, 22, 85);
  lv_obj_set_style_bg_color(bolt2, lv_color_hex(0xFDE047), 0);
  lv_obj_set_style_border_width(bolt2, 0, 0);
  lv_obj_set_style_transform_angle(bolt2, 220, 0);

  // STORM OS Title
  lv_obj_t *title = lv_label_create(scrBoot);
  lv_label_set_text(title, "STORM OS");
  lv_obj_set_style_text_font(title, &lv_font_montserrat_36, 0);
  lv_obj_set_style_text_color(title, lv_color_white(), 0);
  lv_obj_align(title, LV_ALIGN_CENTER, 0, 115);

  // Loading Bar
  bootBar = lv_bar_create(scrBoot);
  lv_obj_set_size(bootBar, 320, 16);
  lv_obj_align(bootBar, LV_ALIGN_CENTER, 0, 165);
  lv_obj_set_style_bg_color(bootBar, lv_color_hex(0x1E293B), LV_PART_MAIN);
  lv_obj_set_style_bg_color(bootBar, lv_color_hex(0x38BDF8), LV_PART_INDICATOR);

  for (int p = 0; p <= 100; p += 5) {
    lv_bar_set_value(bootBar, p, LV_ANIM_OFF);
    lv_timer_handler();
    delay(40);
  }
  delay(200);
}

// ==========================================
// 2. LOCK SCREEN & 4095 PIN PAD
// ==========================================
void showLockScreen() {
  scrLock = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scrLock, lv_color_hex(0x090D16), 0);
  lv_scr_load(scrLock);

  lblClockLock = lv_label_create(scrLock);
  lv_label_set_text(lblClockLock, getTimeString().c_str());
  lv_obj_set_style_text_font(lblClockLock, &lv_font_montserrat_36, 0);
  lv_obj_set_style_text_color(lblClockLock, lv_color_white(), 0);
  lv_obj_align(lblClockLock, LV_ALIGN_CENTER, 0, -60);

  lv_obj_t *sub = lv_label_create(scrLock);
  lv_label_set_text(sub, "STORM OS  |  TAP TO UNLOCK");
  lv_obj_set_style_text_color(sub, lv_color_hex(0x38BDF8), 0);
  lv_obj_align(sub, LV_ALIGN_CENTER, 0, 0);

  lv_obj_t *btn = lv_btn_create(scrLock);
  lv_obj_set_size(btn, 220, 60);
  lv_obj_align(btn, LV_ALIGN_CENTER, 0, 90);
  lv_obj_set_style_bg_color(btn, lv_color_hex(0x0284C7), 0);
  lv_obj_set_style_radius(btn, 30, 0);
  lv_obj_add_event_cb(btn, [](lv_event_t *e) { showPinScreen(); }, LV_EVENT_CLICKED, NULL);

  lv_obj_t *lbl = lv_label_create(btn);
  lv_label_set_text(lbl, "UNLOCK");
  lv_obj_set_style_text_font(lbl, &lv_font_montserrat_24, 0);
  lv_obj_center(lbl);
}

void updatePinDots() {
  for (int i = 0; i < 4; i++) {
    if (i < (int)pinInput.length()) {
      lv_obj_set_style_bg_color(pinDots[i], lv_color_hex(0x38BDF8), 0);
    } else {
      lv_obj_set_style_bg_color(pinDots[i], lv_color_hex(0x334155), 0);
    }
  }
}

void showPinScreen() {
  pinInput = "";
  scrPin = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scrPin, lv_color_hex(0x090D16), 0);
  lv_scr_load(scrPin);

  lblPinStatus = lv_label_create(scrPin);
  lv_label_set_text(lblPinStatus, "ENTER PASSCODE (4095)");
  lv_obj_set_style_text_font(lblPinStatus, &lv_font_montserrat_24, 0);
  lv_obj_set_style_text_color(lblPinStatus, lv_color_white(), 0);
  lv_obj_align(lblPinStatus, LV_ALIGN_TOP_MID, 0, 20);

  for (int i = 0; i < 4; i++) {
    pinDots[i] = lv_obj_create(scrPin);
    lv_obj_set_size(pinDots[i], 22, 22);
    lv_obj_set_style_radius(pinDots[i], LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(pinDots[i], lv_color_hex(0x334155), 0);
    lv_obj_set_style_border_width(pinDots[i], 0, 0);
    lv_obj_align(pinDots[i], LV_ALIGN_TOP_MID, -75 + i * 50, 68);
  }

  const char *keys[12] = {"1","2","3","4","5","6","7","8","9","CLR","0","OK"};
  for (int i = 0; i < 12; i++) {
    lv_obj_t *btn = lv_btn_create(scrPin);
    lv_obj_set_size(btn, 105, 68);
    lv_obj_set_pos(btn, 225 + (i % 3) * 120, 115 + (i / 3) * 82);
    lv_obj_set_style_radius(btn, 16, 0);
    lv_obj_set_style_bg_color(btn, (i == 9) ? lv_color_hex(0x991B1B) : ((i == 11) ? lv_color_hex(0x0284C7) : lv_color_hex(0x1E293B)), 0);

    lv_obj_t *lbl = lv_label_create(btn);
    lv_label_set_text(lbl, keys[i]);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_24, 0);
    lv_obj_center(lbl);

    lv_obj_add_event_cb(btn, [](lv_event_t *e) {
      lv_obj_t *b = lv_event_get_target(e);
      const char *txt = lv_label_get_text(lv_obj_get_child(b, 0));
      if (strcmp(txt, "CLR") == 0) {
        pinInput = "";
        lv_label_set_text(lblPinStatus, "ENTER PASSCODE");
      } else if (strcmp(txt, "OK") == 0) {
        if (pinInput == CORRECT_PIN) { showHomeScreen(); return; }
        pinInput = "";
        lv_label_set_text(lblPinStatus, "WRONG PASSCODE!");
      } else if (pinInput.length() < 4) {
        pinInput += txt;
        if (pinInput == CORRECT_PIN) { showHomeScreen(); return; }
      }
      updatePinDots();
    }, LV_EVENT_CLICKED, NULL);
  }
}

// ==========================================
// 3. HOME SCREEN
// ==========================================
void showHomeScreen() {
  scrHome = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scrHome, lv_color_hex(0x090D16), 0);
  lv_scr_load(scrHome);
  addStatusBar(scrHome);

  struct AppDef { const char *name; uint32_t col; void (*fn)(); };
  AppDef appList[6] = {
    {"Flappy Bird", 0xF97316, openFlappy},
    {"Calculator",  0x0284C7, openCalc},
    {"Notes",       0xEAB308, openNotes},
    {"Paint",       0xEC4899, openPaint},
    {"Settings",    0x64748B, openSettings},
    {"System Info", 0x16A34A, openSysInfo}
  };

  for (int i = 0; i < 6; i++) {
    lv_obj_t *card = lv_btn_create(scrHome);
    lv_obj_set_size(card, 190, 145);
    lv_obj_set_pos(card, 75 + (i % 3) * 230, 65 + (i / 3) * 175);
    lv_obj_set_style_radius(card, 22, 0);
    lv_obj_set_style_bg_color(card, lv_color_hex(appList[i].col), 0);
    lv_obj_add_event_cb(card, [](lv_event_t *e) {
      void (*fn)() = (void (*)())lv_event_get_user_data(e);
      fn();
    }, LV_EVENT_CLICKED, (void *)appList[i].fn);

    lv_obj_t *lbl = lv_label_create(card);
    lv_label_set_text(lbl, appList[i].name);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_24, 0);
    lv_obj_center(lbl);
  }

  // Lock button
  lv_obj_t *lockBtn = lv_btn_create(scrHome);
  lv_obj_set_size(lockBtn, 140, 36);
  lv_obj_align(lockBtn, LV_ALIGN_BOTTOM_MID, 0, -6);
  lv_obj_set_style_bg_color(lockBtn, lv_color_hex(0x991B1B), 0);
  lv_obj_set_style_radius(lockBtn, 18, 0);
  lv_obj_add_event_cb(lockBtn, [](lv_event_t *e) { showLockScreen(); }, LV_EVENT_CLICKED, NULL);
  lv_obj_t *ll = lv_label_create(lockBtn);
  lv_label_set_text(ll, "LOCK");
  lv_obj_center(ll);
}

// ==========================================
// APP 1: FLAPPY BIRD
// ==========================================
void openFlappy() {
  scrApp = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scrApp, lv_color_hex(0x38BDF8), 0);
  lv_obj_clear_flag(scrApp, LV_OBJ_FLAG_SCROLLABLE);
  lv_scr_load(scrApp);
  addStatusBar(scrApp);
  addHomeButton(scrApp);

  birdY = 200; birdVel = 0; pipeX = 800; pipeGapY = 170;
  flappyScore = 0; flappyDead = false;

  flappyPipeTop = lv_obj_create(scrApp);
  lv_obj_set_style_bg_color(flappyPipeTop, lv_color_hex(0x16A34A), 0);
  lv_obj_set_style_border_width(flappyPipeTop, 0, 0);

  flappyPipeBot = lv_obj_create(scrApp);
  lv_obj_set_style_bg_color(flappyPipeBot, lv_color_hex(0x16A34A), 0);
  lv_obj_set_style_border_width(flappyPipeBot, 0, 0);

  flappyBird = lv_obj_create(scrApp);
  lv_obj_set_size(flappyBird, 34, 28);
  lv_obj_set_style_bg_color(flappyBird, lv_color_hex(0xFACC15), 0);
  lv_obj_set_style_radius(flappyBird, 10, 0);
  lv_obj_set_style_border_width(flappyBird, 0, 0);

  flappyHud = lv_label_create(scrApp);
  lv_obj_set_pos(flappyHud, 20, 44);
  lv_obj_set_style_text_font(flappyHud, &lv_font_montserrat_24, 0);
  lv_obj_set_style_text_color(flappyHud, lv_color_black(), 0);

  lv_obj_add_event_cb(scrApp, [](lv_event_t *e) {
    if (flappyDead) { openFlappy(); }
    else { birdVel = -8.5f; }
  }, LV_EVENT_PRESSED, NULL);

  flappyTimer = lv_timer_create([](lv_timer_t *t) {
    if (flappyDead) return;
    birdVel += 0.65f;
    birdY += birdVel;
    pipeX -= 8;
    if (pipeX < -65) {
      pipeX = 800;
      pipeGapY = random(90, 260);
      flappyScore++;
      if (flappyScore > flappyBest) flappyBest = flappyScore;
    }
    lv_obj_set_pos(flappyBird, 140, (int)birdY);
    lv_obj_set_pos(flappyPipeTop, pipeX, 34);
    lv_obj_set_size(flappyPipeTop, 60, pipeGapY - 34);
    lv_obj_set_pos(flappyPipeBot, pipeX, pipeGapY + 145);
    lv_obj_set_size(flappyPipeBot, 60, 430 - (pipeGapY + 145));

    char buf[40];
    sprintf(buf, "Score: %d   Best: %d", flappyScore, flappyBest);
    lv_label_set_text(flappyHud, buf);

    bool hit = (174 > pipeX && 140 < pipeX + 60) &&
               (birdY < pipeGapY || birdY + 28 > pipeGapY + 145);
    if (birdY < 34 || birdY > 405 || hit) {
      flappyDead = true;
      lv_label_set_text(flappyHud, "GAME OVER! Tap screen to retry");
    }
  }, 25, NULL);
}

// ==========================================
// APP 2: CALCULATOR
// ==========================================
void openCalc() {
  scrApp = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scrApp, lv_color_hex(0x090D16), 0);
  lv_scr_load(scrApp);
  addStatusBar(scrApp);
  addHomeButton(scrApp);

  lv_obj_t *box = lv_obj_create(scrApp);
  lv_obj_set_size(box, 440, 62);
  lv_obj_align(box, LV_ALIGN_TOP_MID, 0, 44);
  lv_obj_set_style_bg_color(box, lv_color_hex(0x1E293B), 0);

  lblCalc = lv_label_create(box);
  lv_label_set_text(lblCalc, calcDisp.c_str());
  lv_obj_set_style_text_font(lblCalc, &lv_font_montserrat_24, 0);
  lv_obj_set_style_text_color(lblCalc, lv_color_white(), 0);
  lv_obj_align(lblCalc, LV_ALIGN_RIGHT_MID, -10, 0);

  const char *btns[16] = {"7","8","9","/","4","5","6","*","1","2","3","-","C","0","=","+"};
  for (int i = 0; i < 16; i++) {
    lv_obj_t *b = lv_btn_create(scrApp);
    lv_obj_set_size(b, 100, 64);
    lv_obj_set_pos(b, 180 + (i % 4) * 112, 118 + (i / 4) * 76);
    lv_obj_set_style_bg_color(b, (i % 4 == 3 || i == 14) ? lv_color_hex(0x0284C7) : (i == 12 ? lv_color_hex(0x991B1B) : lv_color_hex(0x1E293B)), 0);
    lv_obj_t *l = lv_label_create(b);
    lv_label_set_text(l, btns[i]);
    lv_obj_set_style_text_font(l, &lv_font_montserrat_24, 0);
    lv_obj_center(l);

    lv_obj_add_event_cb(b, [](lv_event_t *e) {
      const char *k = lv_label_get_text(lv_obj_get_child(lv_event_get_target(e), 0));
      if (strcmp(k, "C") == 0) { calcDisp = "0"; calcFirst = 0; calcOp = 0; calcReset = true; }
      else if (strchr("+-*/", k[0])) { calcFirst = calcDisp.toDouble(); calcOp = k[0]; calcReset = true; }
      else if (strcmp(k, "=") == 0) {
        double sec = calcDisp.toDouble(), res = sec;
        if (calcOp == '+') res = calcFirst + sec;
        if (calcOp == '-') res = calcFirst - sec;
        if (calcOp == '*') res = calcFirst * sec;
        if (calcOp == '/' && sec != 0) res = calcFirst / sec;
        calcDisp = String(res, 2);
        if (calcDisp.endsWith(".00")) calcDisp.remove(calcDisp.length() - 3);
        calcReset = true;
      } else {
        if (calcReset || calcDisp == "0") { calcDisp = k; calcReset = false; }
        else if (calcDisp.length() < 12) { calcDisp += k; }
      }
      lv_label_set_text(lblCalc, calcDisp.c_str());
    }, LV_EVENT_CLICKED, NULL);
  }
}

// ==========================================
// APP 3: NOTES (WITH LVGL KEYBOARD)
// ==========================================
void openNotes() {
  scrApp = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scrApp, lv_color_hex(0x090D16), 0);
  lv_scr_load(scrApp);
  addStatusBar(scrApp);
  addHomeButton(scrApp);

  taNotes = lv_textarea_create(scrApp);
  lv_obj_set_size(taNotes, 740, 145);
  lv_obj_align(taNotes, LV_ALIGN_TOP_MID, 0, 44);
  lv_textarea_set_text(taNotes, prefs.getString("note", "Welcome to Storm OS!").c_str());

  lv_obj_t *kb = lv_keyboard_create(scrApp);
  lv_obj_set_size(kb, 760, 225);
  lv_obj_align(kb, LV_ALIGN_TOP_MID, 0, 200);
  lv_keyboard_set_textarea(kb, taNotes);
  lv_obj_add_event_cb(kb, [](lv_event_t *e) {
    prefs.putString("note", lv_textarea_get_text(taNotes));
  }, LV_EVENT_READY, NULL);
}

// ==========================================
// APP 4: PAINT
// ==========================================
void openPaint() {
  scrApp = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scrApp, lv_color_white(), 0);
  lv_obj_clear_flag(scrApp, LV_OBJ_FLAG_SCROLLABLE);
  lv_scr_load(scrApp);
  addStatusBar(scrApp);
  addHomeButton(scrApp);

  lv_obj_add_event_cb(scrApp, [](lv_event_t *e) {
    lv_indev_t *indev = lv_indev_get_act();
    lv_point_t p;
    lv_indev_get_point(indev, &p);
    if (p.y > 40 && p.y < 430) {
      lv_obj_t *dot = lv_obj_create(scrApp);
      lv_obj_set_size(dot, 14, 14);
      lv_obj_set_pos(dot, p.x - 7, p.y - 7);
      lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
      lv_obj_set_style_bg_color(dot, lv_color_hex(0x0284C7), 0);
      lv_obj_set_style_border_width(dot, 0, 0);
    }
  }, LV_EVENT_PRESSING, NULL);
}

// ==========================================
// APP 5: SETTINGS
// ==========================================
void openSettings() {
  scrApp = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scrApp, lv_color_hex(0x090D16), 0);
  lv_scr_load(scrApp);
  addStatusBar(scrApp);
  addHomeButton(scrApp);

  lv_obj_t *lbl = lv_label_create(scrApp);
  lv_label_set_text(lbl, "Screen Brightness");
  lv_obj_set_style_text_font(lbl, &lv_font_montserrat_24, 0);
  lv_obj_set_style_text_color(lbl, lv_color_white(), 0);
  lv_obj_set_pos(lbl, 60, 70);

  lv_obj_t *slider = lv_slider_create(scrApp);
  lv_obj_set_size(slider, 680, 24);
  lv_obj_set_pos(slider, 60, 115);
  lv_slider_set_range(slider, 15, 100);
  lv_slider_set_value(slider, (int)(backlightLevel * 100), LV_ANIM_OFF);
  lv_obj_add_event_cb(slider, [](lv_event_t *e) {
    int v = lv_slider_get_value(lv_event_get_target(e));
    backlightLevel = v / 100.0f;
    smartdisplay_lcd_set_backlight(backlightLevel);
  }, LV_EVENT_VALUE_CHANGED, NULL);

  lv_obj_t *btnHr = lv_btn_create(scrApp);
  lv_obj_set_size(btnHr, 180, 56);
  lv_obj_set_pos(btnHr, 60, 180);
  lv_obj_add_event_cb(btnHr, [](lv_event_t *e) { startHour = (startHour + 1) % 24; openSettings(); }, LV_EVENT_CLICKED, NULL);
  lv_obj_t *lh = lv_label_create(btnHr);
  lv_label_set_text(lh, "+1 Hour");
  lv_obj_center(lh);

  lv_obj_t *btnMin = lv_btn_create(scrApp);
  lv_obj_set_size(btnMin, 180, 56);
  lv_obj_set_pos(btnMin, 260, 180);
  lv_obj_add_event_cb(btnMin, [](lv_event_t *e) { startMin = (startMin + 1) % 60; openSettings(); }, LV_EVENT_CLICKED, NULL);
  lv_obj_t *lm = lv_label_create(btnMin);
  lv_label_set_text(lm, "+1 Minute");
  lv_obj_center(lm);
}

// ==========================================
// APP 6: SYSTEM INFO
// ==========================================
void openSysInfo() {
  scrApp = lv_obj_create(NULL);
  lv_obj_set_style_bg_color(scrApp, lv_color_hex(0x090D16), 0);
  lv_scr_load(scrApp);
  addStatusBar(scrApp);
  addHomeButton(scrApp);

  char info[320];
  sprintf(info,
    "STORM OS v1.0 (Official 8048S050C Driver)\n\n"
    "CPU: ESP32-S3 Dual-Core @ %d MHz\n"
    "Internal Flash: %d MB (Zero SD Card Needed)\n"
    "Free Heap RAM: %d KB\n"
    "Free PSRAM: %d KB\n"
    "Display: 800x480 IPS RGB + GT911 Touch",
    ESP.getCpuFreqMHz(),
    ESP.getFlashChipSize() / (1024 * 1024),
    ESP.getFreeHeap() / 1024,
    ESP.getFreePsram() / 1024);

  lv_obj_t *lbl = lv_label_create(scrApp);
  lv_label_set_text(lbl, info);
  lv_obj_set_style_text_font(lbl, &lv_font_montserrat_24, 0);
  lv_obj_set_style_text_color(lbl, lv_color_white(), 0);
  lv_obj_set_pos(lbl, 50, 60);
}

// ==========================================
// SETUP & LOOP
// ==========================================
void setup() {
  Serial.begin(115200);
  prefs.begin("stormos", false);

  smartdisplay_init();
  smartdisplay_lcd_set_backlight(backlightLevel);

  bootMillis = millis();
  runBootScreen();
  showLockScreen();
}

void loop() {
  lv_timer_handler();
  delay(5);
}
