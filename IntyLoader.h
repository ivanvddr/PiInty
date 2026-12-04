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
 * IntyLoader.h : storage (SD + LittleFS), BIOS and cartridge loading, ROM list
 */
#pragma once
#include <FS.h>
#include "config.h"

struct RomEntry { char name[48]; uint8_t src; };   // src 0 = SD, 1 = flash
extern RomEntry romList[MAX_ROMS];
extern int romCount;

void   storageInit(bool &sdOk, bool &flashOk);
fs::FS& storageFs(uint8_t src);
bool   loaderBios(bool sdOk, bool flashOk);          // exec.bin + grom.bin
void   scanRoms(bool sdOk, bool flashOk);
bool   loaderCart(const RomEntry &e);
const char* loaderError();
