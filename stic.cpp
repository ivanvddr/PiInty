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
#include "intv.h"
#include <string.h>

const uint32_t intv_palette[16] = {
  0x000000, 0x002DFF, 0xFF3E00, 0xC9D464, 0x00780F, 0x00A720, 0xFAEA27, 0xFFFCFF,
  0xA7A8A8, 0x5ACBFF, 0xFFA600, 0x3C5800, 0xFF3276, 0xBD95FF, 0x6CCD30, 0xC81A7D };

static uint16_t sr[0x40];
static bool fgbgMode, dispEnable;
uint8_t* stic_fb;
static uint16_t rowMask[8][128];        // per MOB, per scanline: bit k = column k

void stic_reset() { memset(sr, 0, sizeof(sr)); fgbgMode = false; dispEnable = false; }

uint16_t HOT(stic_read)(uint8_t r) {
  r &= 0x3F;
  if (r == 0x21) { fgbgMode = false; return 0x3FFF; }        // read -> colour stack
  if (r >= 0x18 && r <= 0x1F) return 0x3C00 | (sr[r] & 0x03FF);
  return sr[r];
}
void HOT(stic_write)(uint8_t r, uint16_t v) {
  r &= 0x3F; v &= 0x3FFF;
  if (r >= 0x18 && r <= 0x1F) { sr[r] = v & ~(1 << (r - 0x18)); return; }   // write resets the latch
  if (r == 0x20) dispEnable = true;
  else if (r == 0x21) fgbgMode = true;                      // write -> FGBG
  sr[r] = v;
}
uint8_t stic_borderColor() { return sr[0x2C] & 15; }

static inline __attribute__((always_inline)) void put(uint8_t* fb, int x, int y, uint8_t v) {
  if ((unsigned)x < SCREEN_W && (unsigned)y < SCREEN_H) fb[y * SCREEN_W + x] = v;
}

void HOT(stic_render)() {
  uint8_t* fb = stic_fb;
  bool en = dispEnable; dispEnable = false;
  if (!fb) return;
  const uint8_t border = sr[0x2C] & 15;
  memset(fb, border, SCREEN_W * SCREEN_H);
  if (!en) return;

  const int  hd = sr[0x30] & 7, vd = sr[0x31] & 7;
  const bool leftInh = sr[0x32] & 1, topInh = sr[0x32] & 2;

  // ---------------------------------------------------------- background
  uint8_t csp = 0;
  for (int row = 0; row < 12; row++) {
    for (int col = 0; col < 20; col++) {
      uint16_t w = ram16[row * 20 + col];
      int x0 = col * 8 + hd, y0 = (row * 8 + vd) * 2;
      if (!fgbgMode && (w & 0x1800) == 0x1000) {            // colored squares
        uint8_t cs = sr[0x28 + csp] & 15;
        uint8_t raw[4] = { (uint8_t)(w & 7), (uint8_t)((w >> 3) & 7), (uint8_t)((w >> 6) & 7),
                           (uint8_t)(((w >> 11) & 4) | ((w >> 9) & 3)) };
        for (int q = 0; q < 4; q++) {
          uint8_t v = (raw[q] == 7) ? cs : (raw[q] | 0x80);
          for (int yy = 0; yy < 8; yy++) for (int xx = 0; xx < 4; xx++)
            put(fb, x0 + (q & 1) * 4 + xx, y0 + (q >> 1) * 8 + yy, v);
        }
        continue;
      }
      uint8_t fg, bg; bool gm; int card;
      if (!fgbgMode) {
        if (w & 0x2000) csp = (csp + 1) & 3;
        bg = sr[0x28 + csp] & 15;
        fg = (w & 7) | ((w & 0x1000) >> 9);
        gm = w & 0x800;
        card = gm ? ((w >> 3) & 0x3F) : ((w >> 3) & 0xFF);
      } else {
        fg = w & 7;
        bg = ((w >> 9) & 3) | ((w >> 11) & 4) | ((w >> 9) & 8);    // bits 10,9 | 13 -> bit2 | 12 -> bit3
        gm = w & 0x800;
        card = (w >> 3) & 0x3F;
      }
      const uint8_t* bmp = gm ? &gram[card * 8] : &grom[card * 8];
      for (int yy = 0; yy < 8; yy++) {
        uint8_t b = bmp[yy];
        for (int xx = 0; xx < 8; xx++) {
          uint8_t v = (b & (0x80 >> xx)) ? (fg | 0x80) : bg;
          put(fb, x0 + xx, y0 + 2 * yy, v); put(fb, x0 + xx, y0 + 2 * yy + 1, v);
        }
      }
    }
  }

  // ---------------------------------------------------------------- MOBs
  const int leftB = leftInh ? 8 : 0, topB = topInh ? 16 : 0;       // sprite clip (delay not included)
  bool cm[8]; int mx[8], mtop[8], mh[8], mw[8];
  for (int m = 7; m >= 0; m--) {
    cm[m] = false;
    uint16_t X = sr[m], Y = sr[8 + m], A = sr[16 + m];
    int xpos = X & 0xFF;
    bool vis = X & 0x200, coll = X & 0x100;
    if (xpos == 0 || (!vis && !coll)) continue;                    // X=0: hidden, no collisions
    int xs = (X & 0x400) ? 2 : 1;
    int zoom = ((Y & 0x200) ? 4 : 1) * ((Y & 0x100) ? 2 : 1);
    int rows = (Y & 0x80) ? 16 : 8;
    int H = rows * zoom, W = 8 * xs;
    bool xf = Y & 0x400, yf = Y & 0x800;
    bool gm = A & 0x800, behind = A & 0x2000;
    int card = gm ? ((A >> 3) & 0x3F) : ((A >> 3) & 0xFF);
    uint8_t fg = (A & 7) | ((A & 0x1000) >> 9);
    int px = xpos - 8 + hd, top = ((Y & 0x7F) - 8 + vd) * 2;
    int base = card * 8;
    uint16_t bits = 0;
    for (int j = 0; j < H; j++) {
      int dr = (yf ? (H - 1 - j) : j) / zoom;                      // data row 0..rows-1
      int idx = base + dr;
      uint8_t b = gm ? (idx < 512 ? gram[idx] : 0xFF) : (idx < 2048 ? grom[idx] : 0);
      uint16_t mask = 0;
      for (int k = 0; k < W; k++)
        if (b & (0x80 >> (k / xs))) mask |= 1u << (xf ? (W - 1 - k) : k);
      if (coll) rowMask[m][j] = mask;
      int y = top + j;
      for (int col = 0; col < W; col++) {
        if (!(mask & (1u << col))) continue;
        int x = px + col;
        if (x < leftB || x > 158 || y < topB || y > SCREEN_H - 1) { if (coll) sr[0x18 + m] |= 0x200; continue; }
        uint8_t &p = fb[y * SCREEN_W + x];
        if (p & 0x80) { if (coll) sr[0x18 + m] |= 0x100; if (behind) continue; }
        if (vis) p = (p & 0x80) | fg;
      }
    }
    (void)bits;
    if (coll) { cm[m] = true; mx[m] = px; mtop[m] = top; mh[m] = H; mw[m] = W; }
  }
  for (int i = 0; i < 7; i++) {                                    // sprite-sprite collisions
    if (!cm[i]) continue;
    for (int j = i + 1; j < 8; j++) {
      if (!cm[j]) continue;
      if (mx[j] >= mx[i] + mw[i] || mx[i] >= mx[j] + mw[j]) continue;
      int y0 = mtop[i] > mtop[j] ? mtop[i] : mtop[j];
      int y1 = (mtop[i] + mh[i]) < (mtop[j] + mh[j]) ? (mtop[i] + mh[i]) : (mtop[j] + mh[j]);
      int d = mx[j] - mx[i];
      for (int y = y0; y < y1; y++) {
        uint32_t mi = rowMask[i][y - mtop[i]], mj = rowMask[j][y - mtop[j]];
        uint32_t al = d >= 0 ? (mj << d) : (mj >> (-d));
        if (mi & al) { sr[0x18 + i] |= 1 << j; sr[0x18 + j] |= 1 << i; break; }
      }
    }
  }

  // ------------------------------------------------------------- borders
  int lw = leftInh ? 8 : hd, th = topInh ? 16 : vd * 2;
  for (int y = 0; y < SCREEN_H; y++) {
    for (int x = 0; x < lw; x++) fb[y * SCREEN_W + x] = border;
    fb[y * SCREEN_W + 159] = border;                               // 159th column is never shown
  }
  for (int y = 0; y < th; y++) for (int x = 0; x < SCREEN_W; x++) fb[y * SCREEN_W + x] = border;
}
