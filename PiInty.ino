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
 * Vedi la licenza GPLv3 per maggiori dettagli.
 * 
 * ============================================================================
 *   PiInty - Intellivision emulator for Raspberry Pi Pico (RP2040)
 *   Board: "Raspberry Pi Pico" (Earle Philhower core), CPU 300 MHz, Flash 2MB
 *  (FS: 1MB for LittleFS), Optimize: -O3.   Libraries: TFT_eSPI (+ built-ins)
 * 
 *   core0 : CP1610 + STIC + PSG emulation, input, UI, audio (I2S, blocking)
 *   core1 : frame scaling 160x96 -> 320x192 + SPI/DMA push to the ILI9341
 *   Pacing: the I2S DMA queue is the master clock (736 samples = 1 frame).
 *  ============================================================================
 */
#include <Arduino.h>
#include "config.h"
#include "intv.h"
#include "IntyAV.h"
#include "IntyPad.h"
#include "IntyLoader.h"
#include "IntyUI.h"
#ifdef ARDUINO_ARCH_RP2040
  #include <pico/stdlib.h>
  #include <hardware/vreg.h>
  #include <hardware/clocks.h>
#endif

static bool sdOk, flashOk;
static volatile bool coreGo = false;
static uint8_t keyRaw = 0; static int keyFrames = 0;

static void overclock() {
#if defined(ARDUINO_ARCH_RP2040) && OVERCLOCK_KHZ
  vreg_set_voltage(VREG_VOLTAGE_1_30);
  sleep_ms(10);
  set_sys_clock_khz(OVERCLOCK_KHZ, true);
  clock_configure(clk_peri, 0, CLOCKS_CLK_PERI_CTRL_AUXSRC_VALUE_CLK_SYS,
                  OVERCLOCK_KHZ * 1000u, OVERCLOCK_KHZ * 1000u);
#endif
}

void setup() {
  overclock();
  Serial.begin(115200);
  padInit();
  tft.init(); tft.setRotation(TFT_ROTATION); tft.setSwapBytes(false); tft.fillScreen(TFT_BLACK);
  avInit();
  machine_init();
  storageInit(sdOk, flashOk);
  if (!loaderBios(sdOk, flashOk)) {
    uiMessage("BIOS mancante", loaderError(), TFT_RED);
    while (true) delay(1000);                       // exec.bin / grom.bin required
  }
  scanRoms(sdOk, flashOk);
  coreGo = true;
}

void setup1() { while (!coreGo) delay(1); }
void loop1()  { avCore1Loop(); }

static bool startGame(int idx) {
  uiMessage("Caricamento...", romList[idx].name);
  if (!loaderCart(romList[idx])) { uiMessage("Errore", loaderError(), TFT_RED); delay(2500); return false; }
  machine_reset();
  {                                                    // diagnostics: detect bad loads
    uint32_t cs = 0, es = 0;
    for (uint32_t a = 0x5000; a < 0x10000; a++) cs += mem_read(a) * (1 + (a & 7));
    for (uint32_t a = 0x1000; a < 0x2000; a++) es += mem_read(a) * (1 + (a & 7));
    Serial.printf("[boot] exec sum=%08lX  cart sum=%08lX  hdr $5000: %03X %03X %03X %03X\n",
                  (unsigned long)es, (unsigned long)cs, mem_read(0x5000), mem_read(0x5001), mem_read(0x5002), mem_read(0x5003));
  }
  Serial.printf("[mem] free heap %u bytes\n", (unsigned)rp2040.getFreeHeap());
  tft.fillScreen(TFT_BLACK);
  keyFrames = 0;
  videoStart();
  return true;
}

static void runGame() {
  static Buttons prev;
  uint32_t frames = 0, t0 = millis(), emuUs = 0;
  for (;;) {
    Buttons b; padRead(b);
    bool menu = b.menu && !prev.menu, kp = b.center && !prev.center;
    prev = b;
    if (menu || kp) {
      videoStop();                                   // core1 releases the TFT
      int act = kp ? MA_KEYPAD : uiPauseMenu();
      if (act == MA_KEYPAD) { int k = uiKeypad(); if (k >= 0) { keyRaw = KEYPAD_RAW[k]; keyFrames = 8; } }
      else if (act == MA_RESET) machine_reset();
      else if (act == MA_EXIT) { intv_unloadCart(); return; }
      tft.fillScreen(TFT_BLACK);
      padRead(prev);
      videoStart();
      continue;
    }
    g_pad0 = padRaw(b);
    if (keyFrames > 0) { g_pad0 |= keyRaw; keyFrames--; }

    int idx; stic_fb = videoAcquire(idx);
    uint32_t s = micros();
    machine_runFrame();
    emuUs += micros() - s;
    videoPublish(idx, stic_borderColor());
    audioWrite(psg_buffer());                        // blocks: real-time pacing

    if (++frames == 300) {
      Serial.printf("fps %.2f  emu %lu us/frame  pc=%04X r6=%04X halt=%u I=%u  [%04X..%04X]=%03X %03X %03X %03X %03X\n",
                    300000.0f / (millis() - t0), emuUs / 300, cpu.r[7], cpu.r[6], cpu.halted, cpu.I,
                    (unsigned)(cpu.r[7] - 3), (unsigned)(cpu.r[7] + 1),
                    mem_read(cpu.r[7] - 3), mem_read(cpu.r[7] - 2), mem_read(cpu.r[7] - 1), mem_read(cpu.r[7]), mem_read(cpu.r[7] + 1));
      frames = 0; emuUs = 0; t0 = millis();
    }
  }
}

void loop() {
  int idx = uiBrowser(sdOk, flashOk);
  if (startGame(idx)) { runGame(); scanRoms(sdOk, flashOk); }
}
