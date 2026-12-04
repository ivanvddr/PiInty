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
 * IntyAV.h : video (core1, DMA) and audio (I2S, blocking = frame pacing)
 */
#pragma once
#include <TFT_eSPI.h>
#include <stdint.h>
extern TFT_eSPI tft;

void avInit();                       // call from setup() (core0)
void avCore1Loop();                  // call from loop1()
void videoStart();                   // hand the TFT over to core1
void videoStop();                    // take the TFT back (core1 idle)
uint8_t* videoAcquire(int &idx);     // free frame buffer to render into
void videoPublish(int idx, uint8_t border);
void audioWrite(const int16_t* mono);   // blocks until DMA has room
