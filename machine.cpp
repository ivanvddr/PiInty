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
 * ============================================================================
 *  machine.cpp : memory map + frame scheduler
 */
#include "intv.h"
#include <string.h>
#include <stdlib.h>

uint32_t g_frameCycle;
uint8_t  g_pad0, g_pad1;
uint16_t ram16[0x160];
uint8_t  gram[512], grom[2048];
uint16_t exec_rom[4096];
static uint8_t  ram8[0xF0];
static uint16_t* pg[256];            // plain read-only pages (EXEC, cartridge)
static uint8_t  pgOwned[256], pgRam[256];
static int32_t  carry;

void machine_init() {
  memset(pg, 0, sizeof(pg)); memset(pgOwned, 0, sizeof(pgOwned)); memset(pgRam, 0, sizeof(pgRam));
  for (int i = 0; i < 16; i++) pg[0x10 + i] = exec_rom + i * 256;
}

uint16_t* intv_romPage(uint8_t page) {
  if (page < 0x40) return nullptr;
  if (!pgOwned[page]) {
    uint16_t* p = (uint16_t*)malloc(512);
    if (!p) return nullptr;
    memset(p, 0, 512);
    pg[page] = p; pgOwned[page] = 1;
  }
  return pg[page];
}
uint16_t* intv_ramPage(uint8_t page) {
  uint16_t* p = intv_romPage(page);
  if (p) pgRam[page] = 1;
  return p;
}
void intv_unloadCart() {
  for (int p = 0; p < 256; p++) if (pgOwned[p]) { free(pg[p]); pg[p] = nullptr; pgOwned[p] = 0; pgRam[p] = 0; }
}

uint16_t HOT(mem_read)(uint16_t a) {
  uint16_t* p = pg[a >> 8];
  if (p) return p[a & 0xFF];
  if (a < 0x0200) {
    if (a < 0x0080) return stic_read(a & 0x3F);
    if (a < 0x0100) return 0xFFFF;
    if (a < 0x01F0) return ram8[a - 0x100];
    return psg_read(a & 15);
  }
  if (a < 0x0360) return ram16[a - 0x200];
  if (a >= 0x3000 && a < 0x3800) return grom[a - 0x3000];
  if (a >= 0x3800 && a < 0x4000) return gram[a & 0x1FF];
  return 0xFFFF;
}

void HOT(mem_write)(uint16_t a, uint16_t v) {
  if (a < 0x0200) {
    if (a < 0x0080) stic_write(a & 0x3F, v);
    else if (a >= 0x0100) {
      if (a < 0x01F0) ram8[a - 0x100] = (uint8_t)v;
      else psg_write(a & 15, v);
    }
    return;
  }
  if (a < 0x0360) { ram16[a - 0x200] = v; return; }
  if (a >= 0x3800 && a < 0x4000) { gram[a & 0x1FF] = (uint8_t)v; return; }
  if (a >= 0x4000 && pgRam[a >> 8]) pg[a >> 8][a & 0xFF] = v;
}

void machine_reset() {
  memset(ram8, 0, sizeof(ram8)); memset(ram16, 0, sizeof(ram16)); memset(gram, 0, sizeof(gram));
  g_pad0 = g_pad1 = 0; carry = 0;
  stic_reset(); psg_reset(); cpu_reset();
}

void HOT(machine_runFrame)() {
  int32_t cyc = carry;
  bool rendered = false;
  cpu.intr = 1;                                   // INTRM asserted at frame start
  psg_beginFrame();
  while (cyc < CYCLES_PER_FRAME) {
    if (!rendered && cyc >= VBLANK_CYCLES) { stic_render(); rendered = true; cpu.intr = 0; }
    g_frameCycle = cyc;
    cyc += cpu_step();
  }
  if (!rendered) { stic_render(); cpu.intr = 0; }
  carry = cyc - CYCLES_PER_FRAME;
  psg_endFrame();
}
