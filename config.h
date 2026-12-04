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
 *  PiInty - Intellivision emulator for RP2040 (Arduino-Pico core)
 *  config.h : pin map and global constants
 */
#pragma once

// ---- Overclock (0 = leave the core default) --------------------------------
//  Raises VREG to 1.30V, sets clk_sys and re-declares clk_peri so SPI/PIO
//  libraries compute their dividers from the real clock.
#define OVERCLOCK_KHZ       300000

// ---- Display: pins are set in User_Setup_IntyPico.h (TFT_eSPI) -------------
//   SCK GP18, MOSI GP19, MISO GP16 (unused), CS GP17, DC GP20, RST GP21
#define TFT_ROTATION        1      // 1 = landscape 320x240, 3 = flipped 180deg
#define VIDEO_USE_DMA       1      // 0 = blocking pushImage (slower)

// ---- SD card (SPI1) --------------------------------------------------------
#define PIN_SD_SCK          10
#define PIN_SD_MOSI         11
#define PIN_SD_MISO         12
#define PIN_SD_CS           13

// ---- I2S -> MAX98357A  (LRCLK is automatically BCLK+1 = GP27) --------------
#define PIN_I2S_DIN         28
#define PIN_I2S_BCLK        26
#define AUDIO_ENABLED       1      // 0 = pace the frame with micros() instead
#define AUDIO_VOLUME        60     // percent (0..100)

// ---- Controller (active low, internal pull-ups) ----------------------------
#define PIN_UP              2
#define PIN_DOWN            3
#define PIN_LEFT            4
#define PIN_RIGHT           5
#define PIN_CENTER          6      // in game: opens the virtual keypad
#define PIN_BTN_A           7      // top side buttons   (raw 0xA0)
#define PIN_BTN_B           8      // lower-left button  (raw 0x60)
#define PIN_BTN_C           9      // lower-right button (raw 0xC0)
#define PIN_MENU            14     // pause menu

// ---- Intellivision timing (NTSC) -------------------------------------------
#define CPU_HZ              894886u   // 3.579545 MHz / 4
#define CYCLES_PER_FRAME    14934     // CPU cycles per video frame
#define VBLANK_CYCLES       3791      // CPU/STIC window before display fetch
#define AUDIO_RATE          44100
#define SAMPLES_PER_FRAME   736       // 44100 * 14934 / 894886 = 735.97

// ---- Video -----------------------------------------------------------------
#define SCREEN_W            160
#define SCREEN_H            192       // STIC scanlines (bg pixel rows are 2 lines)
#define TFT_W               320
#define TFT_H               240
#define BAR_H               ((TFT_H - SCREEN_H) / 2)       // 24 px top/bottom

#define ROM_DIR             "/intv"
#define MAX_ROMS            160
