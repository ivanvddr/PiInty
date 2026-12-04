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
 * IntyUI.h : game browser, pause menu and virtual keypad (TFT_eSPI, core0)
 */
#pragma once
#include <stdint.h>
enum MenuAction { MA_RESUME, MA_KEYPAD, MA_RESET, MA_EXIT };
void uiMessage(const char* l1, const char* l2 = nullptr, uint16_t color = 0xFFFF);
int  uiBrowser(bool sdOk, bool flashOk);   // returns index in romList
int  uiPauseMenu();                        // returns MenuAction
int  uiKeypad();                           // returns 0..11 or -1 (cancel)
