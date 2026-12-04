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
 * cpu1610.cpp : General Instrument CP1610 core
 */
#include "intv.h"
#include <string.h>

CP1610 cpu;

#define RD(a)    mem_read((uint16_t)(a))
#define WR(a, v) mem_write((uint16_t)(a), (uint16_t)(v))

static inline __attribute__((always_inline)) void setSZ(uint16_t v) { cpu.S = v >> 15; cpu.Z = (v == 0); }

static inline __attribute__((always_inline)) uint16_t doAdd(uint16_t a, uint16_t b, uint32_t cin) {
  uint32_t r = (uint32_t)a + b + cin;
  uint16_t res = (uint16_t)r;
  cpu.C = (r >> 16) & 1;
  cpu.O = ((~(a ^ b) & (a ^ res)) >> 15) & 1;
  setSZ(res);
  return res;
}
static inline __attribute__((always_inline)) uint16_t doSub(uint16_t a, uint16_t b) {      // a - b, C = no borrow
  uint32_t r = (uint32_t)a + (uint16_t)~b + 1;
  uint16_t res = (uint16_t)r;
  cpu.C = (r >> 16) & 1;
  cpu.O = (((a ^ b) & (a ^ res)) >> 15) & 1;
  setSZ(res);
  return res;
}

void cpu_reset() {
  memset(&cpu, 0, sizeof(cpu));
  cpu.r[7] = 0x1000;
}

// Source operand for MVI/ADD/SUB/CMP/AND/XOR (modes: 0 direct, 1-3 @Rn,
// 4-5 @Rn++, 6 @R6 pre-decrement, 7 immediate). SDBD = two bytes.
static uint16_t HOT(readOperand)(uint8_t mode, bool dbl, int &cyc) {
  uint16_t a, v;
  switch (mode) {
    case 0:  a = RD(cpu.r[7]++) & 0x3FF; cyc = 10; break;
    case 4: case 5: a = cpu.r[mode]++;   cyc = 8;  break;
    case 6:  a = --cpu.r[6];             cyc = 11; break;
    case 7:  a = cpu.r[7]++;             cyc = 8;  break;
    default: a = cpu.r[mode];            cyc = 8;  break;
  }
  v = RD(a);
  if (dbl) {
    uint16_t a2;
    switch (mode) {
      case 4: case 5: a2 = cpu.r[mode]++; break;
      case 6:         a2 = --cpu.r[6];    break;
      case 7:         a2 = cpu.r[7]++;    break;
      default:        a2 = a + 1;         break;
    }
    v = (v & 0xFF) | ((RD(a2) & 0xFF) << 8);
    cyc += 6;
  }
  return v;
}

int HOT(cpu_step)() {
  CP1610 &c = cpu;
  if (c.halted) return 4;

  uint8_t inh = c.inhibit; c.inhibit = 0;
  if (c.intr && c.I && !c.sdbd && !inh) {          // INTRM acknowledge
    c.intr = 0;
    WR(c.r[6], c.r[7]); c.r[6]++;
    c.r[7] = 0x1004;            // I stays set: the Exec idles with EIS executed once
    return 12;
  }

  const bool dbl = c.sdbd;
  uint16_t op = RD(c.r[7]++) & 0x3FF;
  int cyc = 6;

  switch (op >> 6) {
    // ------------------------------------------------------------ 0x000-0x03F
    case 0:
      if (op < 8) {
        cyc = 4;
        switch (op) {
          case 0: c.halted = 1; break;                       // HLT
          case 1: c.sdbd = 1; break;                         // SDBD
          case 2: c.I = 1; break;                            // EIS
          case 3: c.I = 0; break;                            // DIS
          case 4: {                                          // J / JSR family
            uint16_t w2 = RD(c.r[7]++) & 0x3FF;
            uint16_t w3 = RD(c.r[7]++) & 0x3FF;
            uint16_t target = ((w2 & 0xFC) << 8) | w3;
            uint8_t rr = (w2 >> 8) & 3, ff = w2 & 3;
            if (rr != 3) c.r[4 + rr] = c.r[7];
            if (ff == 1) c.I = 1; else if (ff == 2) c.I = 0;
            c.r[7] = target; cyc = 12;
          } break;
          case 5: break;                                     // TCI
          case 6: c.C = 0; break;                            // CLRC
          case 7: c.C = 1; break;                            // SETC
        }
      } else if (op < 0x30) {
        uint8_t r = op & 7; uint16_t v = c.r[r];
        switch ((op >> 3) - 1) {
          case 0: v = (uint16_t)(v + 1); setSZ(v); break;    // INCR
          case 1: v = (uint16_t)(v - 1); setSZ(v); break;    // DECR
          case 2: v = (uint16_t)~v;      setSZ(v); break;    // COMR
          case 3: v = doSub(0, v);       break;              // NEGR
          case 4: v = doAdd(v, 0, c.C);  break;              // ADCR
        }
        c.r[r] = v;
      } else if (op < 0x34) {                                // GSWD
        uint16_t s = (c.S << 3) | (c.Z << 2) | (c.O << 1) | c.C;
        c.r[op & 3] = (s << 12) | (s << 4);
      } else if (op < 0x38) {                                // NOP / SIN
      } else {                                               // RSWD
        uint16_t v = c.r[op & 7];
        c.S = (v >> 7) & 1; c.Z = (v >> 6) & 1; c.O = (v >> 5) & 1; c.C = (v >> 4) & 1;
      }
      break;

    // ------------------------------------------------------------ 0x040-0x07F
    case 1: {                                              // shifts / rotates
      uint8_t kind = (op >> 3) & 7, r = op & 3, n = ((op >> 2) & 1) ? 2 : 1;
      uint32_t v = c.r[r];
      switch (kind) {
        case 0:                                              // SWAP (S = bit 7)
          if (n == 2) v = ((v & 0xFF) << 8) | (v & 0xFF);
          else        v = ((v << 8) | (v >> 8)) & 0xFFFF;
          c.S = (v >> 7) & 1; c.Z = (v == 0);
          break;
        case 1: v = (v << n) & 0xFFFF; setSZ(v); break;      // SLL
        case 2:                                              // RLC (C, and O for x2)
          if (n == 1) { uint8_t co = (v >> 15) & 1; v = ((v << 1) | c.C) & 0xFFFF; c.C = co; }
          else { uint8_t co = (v >> 15) & 1, oo = (v >> 14) & 1;
                 v = ((v << 2) | (c.C << 1) | c.O) & 0xFFFF; c.C = co; c.O = oo; }
          setSZ(v); break;
        case 3:                                              // SLLC
          c.C = (v >> 15) & 1; if (n == 2) c.O = (v >> 14) & 1;
          v = (v << n) & 0xFFFF; setSZ(v); break;
        case 4: v >>= n; c.S = (v >> 7) & 1; c.Z = (v == 0); break;                  // SLR
        case 5: v = (uint16_t)((int16_t)v >> n); c.S = (v >> 7) & 1; c.Z = (v == 0); break;  // SAR
        case 6:                                              // RRC (S = bit 7)
          if (n == 1) { uint8_t co = v & 1; v = (v >> 1) | ((uint32_t)c.C << 15); c.C = co; }
          else { uint8_t co = v & 1, oo = (v >> 1) & 1;
                 v = (v >> 2) | ((uint32_t)c.C << 14) | ((uint32_t)c.O << 15); c.C = co; c.O = oo; }
          c.S = (v >> 7) & 1; c.Z = (v == 0); break;
        case 7:                                              // SARC (S = bit 7)
          c.C = v & 1; if (n == 2) c.O = (v >> 1) & 1;
          v = (uint16_t)((int16_t)v >> n); c.S = (v >> 7) & 1; c.Z = (v == 0); break;
      }
      c.r[r] = v; cyc = (n == 2) ? 8 : 6;
    } break;

    // ------------------------------------- MOVR ADDR SUBR CMPR ANDR XORR
    case 2: case 3: case 4: case 5: case 6: case 7: {
      uint8_t s = (op >> 3) & 7, d = op & 7;
      uint16_t a = c.r[d], b = c.r[s];
      switch (op >> 6) {
        case 2: setSZ(b); c.r[d] = b; if (d >= 6) cyc = 7; break;
        case 3: c.r[d] = doAdd(a, b, 0); break;
        case 4: c.r[d] = doSub(a, b); break;
        case 5: doSub(a, b); break;
        case 6: a &= b; setSZ(a); c.r[d] = a; break;
        case 7: a ^= b; setSZ(a); c.r[d] = a; break;
      }
    } break;

    // ------------------------------------------------------------ branches
    case 8: {
      uint16_t disp = RD(c.r[7]++) & 0x3FF;
      bool take = false;
      if (!(op & 0x10)) {                                    // (BEXT never taken)
        switch (op & 7) {
          case 0: take = true; break;
          case 1: take = c.C; break;
          case 2: take = c.O; break;
          case 3: take = !c.S; break;
          case 4: take = c.Z; break;
          case 5: take = (c.S != c.O); break;
          case 6: take = c.Z || (c.S != c.O); break;
          case 7: take = (c.C != c.S); break;
        }
        if (op & 8) take = !take;
      }
      cyc = 7;
      if (take) {
        c.r[7] = (op & 0x20) ? (uint16_t)(c.r[7] - 1 - disp) : (uint16_t)(c.r[7] + disp);
        cyc = 9;
      }
    } break;

    // ----------------------------- MVO / MVI / ADD / SUB / CMP / AND / XOR
    default: {
      uint8_t reg = op & 7, mode = (op >> 3) & 7;
      int g = op >> 6;
      if (g == 9) {                                          // MVO
        uint16_t a;
        switch (mode) {
          case 0:  a = RD(c.r[7]++) & 0x3FF; cyc = 11; break;
          case 4: case 5: case 6: a = c.r[mode]++; cyc = 9; break;
          case 7:  a = c.r[7]++; cyc = 9; break;
          default: a = c.r[mode]; cyc = 9; break;
        }
        WR(a, c.r[reg]);
      } else {
        uint16_t v = readOperand(mode, dbl, cyc);
        switch (g) {
          case 10: c.r[reg] = v; break;                                  // MVI (no flags)
          case 11: c.r[reg] = doAdd(c.r[reg], v, 0); break;
          case 12: c.r[reg] = doSub(c.r[reg], v); break;
          case 13: doSub(c.r[reg], v); break;
          case 14: { uint16_t x = c.r[reg] & v; setSZ(x); c.r[reg] = x; } break;
          case 15: { uint16_t x = c.r[reg] ^ v; setSZ(x); c.r[reg] = x; } break;
        }
      }
    } break;
  }

  if (dbl && op != 0x001) c.sdbd = 0;
  // Interrupts are sampled only after "interruptible" opcodes (Intellivision Wiki,
  // CP1610 table): not after HLT/SDBD/EIS/DIS/TCI/CLRC/SETC, shifts, MVO*.
  c.inhibit = (op < 8 && op != 4) || (op >> 6) == 1 || (op >> 6) == 9;
  return cyc;
}
