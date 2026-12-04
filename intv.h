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
 * intv.h : public API of the emulation core (no Arduino dependency)
 */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include "config.h"

// Hot paths live in RAM (no XIP cache misses / flash jitter) on RP2040.
#ifdef ARDUINO_ARCH_RP2040
  #include <pico.h>
  #define HOT(f) __not_in_flash_func(f)
#else
  #define HOT(f) f
#endif

// ---- CP1610 ----------------------------------------------------------------
struct CP1610 {
  uint16_t r[8];                       // R0..R7 (R6=SP, R7=PC)
  uint8_t  S, Z, O, C, I;              // flags + interrupt enable
  uint8_t  sdbd, inhibit, halted, intr;
};
extern CP1610 cpu;
void cpu_reset();
int  cpu_step();                       // runs one instruction, returns cycles

// ---- machine / memory map --------------------------------------------------
extern uint32_t g_frameCycle;          // cycle inside the current frame
extern uint8_t  g_pad0, g_pad1;        // raw controller codes (1 = pressed bits)
extern uint16_t ram16[0x160];          // 0x0200-0x035F (BACKTAB at 0..239)
extern uint8_t  gram[512];
extern uint8_t  grom[2048];
extern uint16_t exec_rom[4096];        // 0x1000-0x1FFF

void     machine_init();
void     machine_reset();
void     machine_runFrame();           // 1 video frame of CPU + STIC + PSG
uint16_t mem_read(uint16_t a);
void     mem_write(uint16_t a, uint16_t v);
uint16_t* intv_romPage(uint8_t page);  // allocate+map a 256-decle ROM page
uint16_t* intv_ramPage(uint8_t page);  // same, but writable (cartridge RAM)
void     intv_unloadCart();

// ---- STIC (AY-3-8900) ------------------------------------------------------
extern uint8_t* stic_fb;               // 160x192 target; bits0-3 colour, bit7 fg flag
extern const uint32_t intv_palette[16];
void     stic_reset();
uint16_t stic_read(uint8_t reg);
void     stic_write(uint8_t reg, uint16_t v);
void     stic_render();
uint8_t  stic_borderColor();

// ---- PSG (AY-3-8914) -------------------------------------------------------
void     psg_reset();
void     psg_write(uint8_t reg, uint16_t v);
uint16_t psg_read(uint8_t reg);
void     psg_beginFrame();
void     psg_endFrame();               // completes SAMPLES_PER_FRAME samples
const int16_t* psg_buffer();
