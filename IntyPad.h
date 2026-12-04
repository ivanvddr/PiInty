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
 * IntyPad.h : passive controller (5-way switch + buttons) -> Intellivision pad
 */
#pragma once
#include <Arduino.h>
#include "config.h"

struct Buttons { bool up, down, left, right, center, a, b, c, menu; };

inline void padInit() {
  const uint8_t pins[] = {PIN_UP, PIN_DOWN, PIN_LEFT, PIN_RIGHT, PIN_CENTER, PIN_BTN_A, PIN_BTN_B, PIN_BTN_C, PIN_MENU};
  for (uint8_t p : pins) pinMode(p, INPUT_PULLUP);
}
inline void padRead(Buttons &b) {
  b.up = !digitalRead(PIN_UP);     b.down = !digitalRead(PIN_DOWN);
  b.left = !digitalRead(PIN_LEFT); b.right = !digitalRead(PIN_RIGHT);
  b.center = !digitalRead(PIN_CENTER);
  b.a = !digitalRead(PIN_BTN_A);   b.b = !digitalRead(PIN_BTN_B);
  b.c = !digitalRead(PIN_BTN_C);   b.menu = !digitalRead(PIN_MENU);
}
// Raw code as seen on the PSG I/O port (the console inverts it on read).
inline uint8_t padRaw(const Buttons &b) {
  // idx: up=1 right=2 down=4 left=8 -> 16-direction disc code
  static const uint8_t disc[16] = {0, 0x04, 0x02, 0x16, 0x01, 0, 0x13, 0x02,
                                   0x08, 0x1C, 0, 0x04, 0x19, 0x08, 0x01, 0};
  uint8_t raw = disc[(b.up ? 1 : 0) | (b.right ? 2 : 0) | (b.down ? 4 : 0) | (b.left ? 8 : 0)];
  if (b.a) raw |= 0xA0;
  if (b.b) raw |= 0x60;
  if (b.c) raw |= 0xC0;
  return raw;
}
// Keypad 1 2 3 / 4 5 6 / 7 8 9 / CLEAR 0 ENTER (row-major)
static const uint8_t KEYPAD_RAW[12] = {0x81, 0x41, 0x21, 0x82, 0x42, 0x22, 0x84, 0x44, 0x24, 0x88, 0x48, 0x28};
static const char    KEYPAD_LBL[12][3] = {"1","2","3","4","5","6","7","8","9","CL","0","EN"};
