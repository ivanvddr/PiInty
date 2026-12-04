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
 *
 *  psg.cpp : AY-3-8914 (3 tone + noise + envelope), sample-accurate catch-up
 *  Register writes first generate the samples up to the CPU cycle at which the
 *  write occurs, so the audio stays in sync with the emulated timeline.
 */
#include "intv.h"
#include <string.h>

// PSG "step" = CPU clock / 8 ; fixed point 1/1024 step
#define STEP_INC  ((uint32_t)((double)CPU_HZ / 8.0 / AUDIO_RATE * 1024.0 + 0.5))

static uint8_t  reg[16];
static uint32_t tCnt[3], tPer[3], nCnt, nPer, eCnt, ePer;
static uint8_t  tOut[3], nOut = 1;
static uint32_t lfsr = 1;
static int      envCnt, envHoldVol;
static bool     envUp, envHold;
static int16_t  buf[SAMPLES_PER_FRAME];
static int      done;
static int32_t  hpX, hpY;
static int      ampTab[16];

static void HOT(envStart)() {
  uint8_t t = reg[10] & 15;
  envCnt = 0; envUp = (t & 4) != 0; envHold = false;
}
static inline __attribute__((always_inline)) int envVol() { return envHold ? envHoldVol : (envUp ? envCnt : 15 - envCnt); }
static void HOT(envStep)() {
  if (envHold) return;
  if (++envCnt < 16) return;
  envCnt = 0;
  uint8_t t = reg[10] & 15;
  if (!(t & 8)) { envHold = true; envHoldVol = 0; return; }
  if (t & 1) { envHold = true; envHoldVol = (envUp ^ ((t & 2) != 0)) ? 15 : 0; return; }
  if (t & 2) envUp = !envUp;
}

static void HOT(recalc)() {
  for (int i = 0; i < 3; i++) {
    uint32_t p = reg[i] | ((reg[4 + i] & 15) << 8);
    tPer[i] = (p ? p : 1) * 1024u;
  }
  uint32_t np = reg[9] & 31;            nPer = (np ? np : 1) * 2 * 1024u;
  uint32_t ep = reg[3] | (reg[7] << 8); ePer = (ep ? ep : 1) * 2 * 1024u;
}

void psg_reset() {
  static const float tab[16] = {0, .0137f, .0205f, .0291f, .0423f, .0618f, .0847f, .1369f,
                                .1691f, .2647f, .3527f, .4499f, .5704f, .6873f, .8482f, 1.0f};
  for (int i = 0; i < 16; i++) ampTab[i] = (int)(tab[i] * 9000);
  memset(reg, 0, sizeof(reg)); reg[8] = 0x3F;
  memset(tCnt, 0, sizeof(tCnt)); memset(tOut, 0, sizeof(tOut));
  nCnt = eCnt = 0; nOut = 1; lfsr = 1; hpX = hpY = 0; done = 0;
  envStart(); recalc();
  memset(buf, 0, sizeof(buf));
}

static void HOT(gen)(int from, int to) {
  const uint32_t inc = STEP_INC;
  for (int i = from; i < to; i++) {
    nCnt += inc;
    while (nCnt >= nPer) { nCnt -= nPer; uint32_t b = (lfsr ^ (lfsr >> 3)) & 1; lfsr = (lfsr >> 1) | (b << 16); nOut = lfsr & 1; }
    eCnt += inc;
    while (eCnt >= ePer) { eCnt -= ePer; envStep(); }
    int mix = 0;
    for (int ch = 0; ch < 3; ch++) {
      tCnt[ch] += inc;
      while (tCnt[ch] >= tPer[ch]) { tCnt[ch] -= tPer[ch]; tOut[ch] ^= 1; }
      bool t = tOut[ch] || (reg[8] & (1 << ch));
      bool n = nOut     || (reg[8] & (8 << ch));
      if (t && n) {
        uint8_t v = reg[11 + ch];
        mix += ampTab[(v & 0x10) ? envVol() : (v & 15)];
      }
    }
    int32_t y = mix - hpX + ((hpY * 255) >> 8);       // DC blocker
    hpX = mix; hpY = y;
    if (y > 32767) y = 32767; else if (y < -32768) y = -32768;
    buf[i] = (int16_t)y;
  }
}

static void HOT(catchup)(uint32_t cycle) {
  uint32_t t = (uint32_t)(((uint64_t)cycle * SAMPLES_PER_FRAME) / CYCLES_PER_FRAME);
  if (t > SAMPLES_PER_FRAME) t = SAMPLES_PER_FRAME;
  if ((int)t > done) { gen(done, t); done = t; }
}

void HOT(psg_write)(uint8_t r, uint16_t v) {
  r &= 15; catchup(g_frameCycle);
  v &= 0xFF;
  if (r >= 4 && r <= 6) v &= 15; else if (r == 9) v &= 31; else if (r == 10) v &= 15; else if (r >= 11 && r <= 13) v &= 31;
  reg[r] = (uint8_t)v;
  if (r == 10) envStart();
  recalc();
}
uint16_t HOT(psg_read)(uint8_t r) {
  r &= 15;
  if (r == 14) return (uint8_t)~g_pad0;
  if (r == 15) return (uint8_t)~g_pad1;
  return reg[r];
}
void psg_beginFrame() { done = 0; }
void psg_endFrame()   { if (done < SAMPLES_PER_FRAME) { gen(done, SAMPLES_PER_FRAME); done = SAMPLES_PER_FRAME; } }
const int16_t* psg_buffer() { return buf; }
