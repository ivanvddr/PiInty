/*
 * Questo file fa parte del progetto PiInty.
 *
 * Copyright (C) 2026 Ivan Vettori
 *
 * Questo file è opera originale dell'autore e viene rilasciato
 * sotto licenza GNU General Public License v3.0.
 * Puoi ridistribuirlo e/o modificarlo secondo i termini della GPLv3.
 *
 * Questo programma è distribuito nella speranza che sia utile,
 * ma SENZA ALCUNA GARANZIA; senza neppure la garanzia implicita
 * di COMMERCIABILITÀ o IDONEITÀ PER UN PARTICOLARE SCOPO.
 */
#include <Arduino.h>
#include "IntyUI.h"
#include "IntyAV.h"
#include "IntyPad.h"
#include "IntyLoader.h"

#define COL_BG   0x0000
#define COL_FG   0xFFFF
#define COL_SEL  0x02BF
#define COL_DIM  0x8410
#define COL_HDR  0xFD20

static Buttons prevB;
static uint32_t repeatAt;

// edge + auto-repeat for the 4 directions, edge only for the other buttons
static Buttons uiPoll() {
  Buttons b, e; padRead(b);
  uint32_t now = millis();
  bool dirNow = b.up || b.down || b.left || b.right;
  bool dirPrev = prevB.up || prevB.down || prevB.left || prevB.right;
  bool rep = dirNow && (!dirPrev || now >= repeatAt);
  if (rep) repeatAt = now + (dirPrev ? 110 : 350);
  e.up = b.up && (rep || !prevB.up);       e.down = b.down && (rep || !prevB.down);
  e.left = b.left && (rep || !prevB.left); e.right = b.right && (rep || !prevB.right);
  e.center = b.center && !prevB.center; e.a = b.a && !prevB.a; e.b = b.b && !prevB.b;
  e.c = b.c && !prevB.c; e.menu = b.menu && !prevB.menu;
  if (!rep && dirNow) { e.up = e.down = e.left = e.right = false; }
  prevB = b;
  return e;
}
static void uiWaitRelease() { Buttons b; do { delay(15); padRead(b); } while (b.up||b.down||b.left||b.right||b.center||b.a||b.b||b.c||b.menu); prevB = b; }

void uiMessage(const char* l1, const char* l2, uint16_t color) {
  tft.fillScreen(COL_BG);
  tft.setTextPadding(0); tft.setTextSize(2);
  tft.setTextDatum(MC_DATUM); tft.setTextColor(color, COL_BG);
  tft.drawString(l1, 160, l2 ? 112 : 120, 1);
  tft.setTextSize(1);
  if (l2) { tft.setTextColor(COL_DIM, COL_BG); tft.drawString(l2, 160, 130, 1); }
  tft.setTextDatum(TL_DATUM);
}

// ------------------------------------------------------------- browser
#define ROWS   14
#define ROW_H  13
static void drawList(int sel, int top, bool sd, bool fl) {
  tft.setTextPadding(0); tft.setTextSize(1);
  tft.fillRect(0, 0, 320, 24, COL_HDR);
  tft.setTextColor(0x0000, COL_HDR);
  tft.setTextDatum(TL_DATUM); tft.drawString("PiInty - @IV Intellivision Emulator", 6, 8, 1);
  char cnt[24]; snprintf(cnt, sizeof(cnt), "%d/%d", romCount ? sel + 1 : 0, romCount);
  tft.setTextDatum(TR_DATUM); tft.drawString(cnt, 314, 8, 1);
  for (int r = 0; r < ROWS; r++) {
    int i = top + r, y = 28 + r * ROW_H, ty = y + 3;
    bool s2 = (i == sel);
    uint16_t bgc = s2 ? COL_SEL : COL_BG;
    tft.fillRect(0, y, 320, ROW_H, bgc);
    if (i >= romCount) continue;
    const char* lbl = romList[i].src ? "FLASH" : "SD";
    int maxW = 320 - 6 - tft.textWidth(lbl, 1) - 16;      // keep the label area free
    char nm[48]; strncpy(nm, romList[i].name, 47); nm[47] = 0;
    char* dot = strrchr(nm, '.'); if (dot) *dot = 0;
    while (nm[0] && tft.textWidth(nm, 1) > maxW) nm[strlen(nm) - 1] = 0;
    tft.setTextColor(COL_FG, bgc);
    tft.setTextDatum(TL_DATUM); tft.drawString(nm, 6, ty, 1);          // name first
    tft.setTextColor(COL_DIM, bgc);
    tft.setTextDatum(TR_DATUM); tft.drawString(lbl, 314, ty, 1);       // label after
  }
  tft.fillRect(0, 216, 320, 24, COL_BG);
  tft.setTextColor(COL_DIM, COL_BG); tft.setTextDatum(TL_DATUM);
  tft.drawString(romCount ? "su/giu: scegli  sx/dx: pagina  A/centro: avvia"
                          : (sd || fl) ? "Nessun .int/.bin/.rom in /intv" : "Nessuna memoria (SD/flash)", 6, 224, 1);
}

int uiBrowser(bool sdOk, bool flashOk) {
  tft.fillScreen(COL_BG);
  int sel = 0, top = 0;
  drawList(sel, top, sdOk, flashOk);
  uiWaitRelease();
  for (;;) {
    delay(8);
    Buttons e = uiPoll();
    int old = sel;
    if (e.up && sel > 0) sel--;
    if (e.down && sel < romCount - 1) sel++;
    if (e.left)  sel = max(0, sel - ROWS);
    if (e.right) sel = min(romCount - 1, sel + ROWS);
    if (romCount && (e.center || e.a)) { uiWaitRelease(); return sel; }
    if (sel != old) {
      if (sel < top) top = sel;
      if (sel >= top + ROWS) top = sel - ROWS + 1;
      drawList(sel, top, sdOk, flashOk);
    }
  }
}

// ------------------------------------------------------------- pause menu
int uiPauseMenu() {
  static const char* items[4] = {"Riprendi", "Tastierino", "Reset", "Esci"};
  int sel = 0; bool redraw = true;
  uiWaitRelease();
  for (;;) {
    if (redraw) {
      tft.fillRect(80, 60, 160, 120, COL_BG); tft.drawRect(80, 60, 160, 120, COL_HDR);
      for (int i = 0; i < 4; i++) {
        tft.setTextColor(COL_FG, i == sel ? COL_SEL : COL_BG);
        tft.fillRect(84, 68 + i * 27, 152, 24, i == sel ? COL_SEL : COL_BG);
        tft.setTextSize(2); tft.setTextDatum(MC_DATUM); tft.drawString(items[i], 160, 80 + i * 27, 1); tft.setTextSize(1);
      }
      tft.setTextDatum(TL_DATUM); redraw = false;
    }
    delay(8);
    Buttons e = uiPoll();
    if (e.up)   { sel = (sel + 3) % 4; redraw = true; }
    if (e.down) { sel = (sel + 1) % 4; redraw = true; }
    if (e.menu || e.b) { uiWaitRelease(); return MA_RESUME; }
    if (e.center || e.a) { uiWaitRelease(); return sel; }
  }
}

// ------------------------------------------------------------- keypad
int uiKeypad() {
  int sel = 4; bool redraw = true;
  uiWaitRelease();
  for (;;) {
    if (redraw) {
      tft.fillRect(88, 28, 144, 184, COL_BG); tft.drawRect(88, 28, 144, 184, COL_HDR);
      for (int i = 0; i < 12; i++) {
        int x = 94 + (i % 3) * 46, y = 34 + (i / 3) * 44;
        tft.fillRect(x, y, 42, 40, i == sel ? COL_SEL : 0x2104);
        tft.setTextColor(COL_FG, i == sel ? COL_SEL : 0x2104);
        tft.setTextSize(2); tft.setTextDatum(MC_DATUM); tft.drawString(KEYPAD_LBL[i], x + 21, y + 20, 1); tft.setTextSize(1);
      }
      tft.setTextDatum(TL_DATUM); redraw = false;
    }
    delay(8);
    Buttons e = uiPoll();
    if (e.left)  { sel = (sel / 3) * 3 + (sel % 3 + 2) % 3; redraw = true; }
    if (e.right) { sel = (sel / 3) * 3 + (sel % 3 + 1) % 3; redraw = true; }
    if (e.up)    { sel = (sel + 9) % 12; redraw = true; }
    if (e.down)  { sel = (sel + 3) % 12; redraw = true; }
    if (e.menu || e.b) { uiWaitRelease(); return -1; }
    if (e.center || e.a) { uiWaitRelease(); return sel; }
  }
}
