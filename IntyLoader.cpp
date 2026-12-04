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
 */
#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <LittleFS.h>
#include <strings.h>
#include "IntyLoader.h"
#include "intv.h"

RomEntry romList[MAX_ROMS];
int romCount = 0;
static const char* err = "";
static char romDir[2][24] = {ROM_DIR, ROM_DIR};
const char* loaderError() { return err; }

void storageInit(bool &sdOk, bool &flashOk) {
  SPI1.setRX(PIN_SD_MISO); SPI1.setTX(PIN_SD_MOSI); SPI1.setSCK(PIN_SD_SCK);
  sdOk = SD.begin(PIN_SD_CS, SPI1);
  flashOk = LittleFS.begin();
}
fs::FS& storageFs(uint8_t src) { return src == 0 ? (fs::FS&)SD : (fs::FS&)LittleFS; }

static bool readFirst(fs::FS& fs, const char* const* paths, uint8_t* dst, size_t n) {
  for (; *paths; paths++) {
    if (!fs.exists(*paths)) continue;
    File f = fs.open(*paths, "r");
    if (!f) continue;
    bool ok = f.size() >= n && f.read(dst, n) == (int)n;
    f.close();
    if (ok) return true;
  }
  return false;
}

bool loaderBios(bool sdOk, bool flashOk) {
  static const char* const ep[] = {"/intv/exec.bin", "/exec.bin", "/intv/EXEC.BIN", "/EXEC.BIN", nullptr};
  static const char* const gp[] = {"/intv/grom.bin", "/grom.bin", "/intv/GROM.BIN", "/GROM.BIN", nullptr};
  static uint8_t tmp[8192];
  bool e = false, g = false;
  for (int s = 0; s < 2 && !(e && g); s++) {
    if ((s == 0 && !sdOk) || (s == 1 && !flashOk)) continue;
    fs::FS& fs = storageFs(s);
    if (!e && readFirst(fs, ep, tmp, 8192)) {
      for (int i = 0; i < 4096; i++) exec_rom[i] = ((tmp[2 * i] << 8) | tmp[2 * i + 1]) & 0x3FF;
      e = true;
    }
    if (!g && readFirst(fs, gp, tmp, 2048)) { memcpy(grom, tmp, 2048); g = true; }
  }
  if (!e) err = "exec.bin non trovato";
  else if (!g) err = "grom.bin non trovato";
  return e && g;
}

static bool extIs(const char* n, const char* ext) {
  size_t l = strlen(n), k = strlen(ext);
  return l > k && strcasecmp(n + l - k, ext) == 0;
}
static int cmp(const void* a, const void* b) { return strcasecmp(((RomEntry*)a)->name, ((RomEntry*)b)->name); }

static void scanFs(uint8_t src) {
  fs::FS& fs = storageFs(src);
  const char* dirs[] = {ROM_DIR, "/"};
  int before = romCount;
  for (int d = 0; d < 2 && romCount == before; d++) {
    File dir = fs.open(dirs[d], "r");
    if (!dir || !dir.isDirectory()) continue;
    strcpy(romDir[src], dirs[d]);
    for (File f = dir.openNextFile(); f && romCount < MAX_ROMS; f = dir.openNextFile()) {
      if (f.isDirectory()) continue;
      const char* n = f.name();
      const char* base = strrchr(n, '/'); base = base ? base + 1 : n;
      if (!(extIs(base, ".int") || extIs(base, ".bin") || extIs(base, ".rom"))) continue;
      if (!strcasecmp(base, "exec.bin") || !strcasecmp(base, "grom.bin")) continue;
      strncpy(romList[romCount].name, base, 47); romList[romCount].name[47] = 0;
      romList[romCount].src = src; romCount++;
    }
  }
}
void scanRoms(bool sdOk, bool flashOk) {
  romCount = 0;
  if (sdOk) scanFs(0);
  if (flashOk) scanFs(1);
  qsort(romList, romCount, sizeof(RomEntry), cmp);
}

// Map file decles [off ..] to addresses [a..b] (page aligned start expected)
static bool mapRange(File& f, uint32_t a, uint32_t b, uint32_t off) {
  static uint8_t buf[512];
  for (uint32_t pg = a >> 8; pg <= (b >> 8) && pg < 256; pg++) {
    if (!f.seek((off + ((pg << 8) - a)) * 2)) { err = "seek fallito"; return false; }
    int n = f.read(buf, 512);
    if (n <= 0) break;
    uint16_t* p = intv_romPage(pg);
    if (!p) { err = "Memoria insufficiente"; return false; }
    for (int i = 0; i < n / 2; i++) p[i] = ((buf[2 * i] << 8) | buf[2 * i + 1]) & 0x3FF;
  }
  return true;
}
static uint32_t parseNum(const char* p, const char** end) {
  while (*p == ' ' || *p == '\t') p++;
  int base = 10;
  if (*p == '$') { base = 16; p++; } else if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) { base = 16; p += 2; }
  char* e; uint32_t v = strtoul(p, &e, base); *end = e; return v;
}
static bool loadWithCfg(fs::FS& fs, const char* cfgPath, File& rom) {
  if (!fs.exists(cfgPath)) return false;
  File c = fs.open(cfgPath, "r");
  if (!c) return false;
  static char txt[2048];
  int n = c.read((uint8_t*)txt, sizeof(txt) - 1); c.close();
  if (n <= 0) return false;
  txt[n] = 0;
  int sect = 0, maps = 0;
  for (char* line = strtok(txt, "\r\n"); line; line = strtok(nullptr, "\r\n")) {
    char* sc = strchr(line, ';'); if (sc) *sc = 0;
    while (*line == ' ' || *line == '\t') line++;
    if (*line == '[') { sect = !strncasecmp(line, "[mapping]", 9) ? 1 : !strncasecmp(line, "[memattr]", 9) ? 2 : 0; continue; }
    if (!sect) continue;
    const char* p; uint32_t a = parseNum(line, &p);
    while (*p == ' ') p++;
    if (*p != '-') continue;
    uint32_t b = parseNum(p + 1, &p);
    while (*p == ' ' || *p == '\t') p++;
    if (*p != '=') continue;
    p++;
    if (sect == 1) {
      uint32_t dest = parseNum(p, &p);              
      Serial.printf("[loader] cfg: file $%04X-$%04X -> $%04X-$%04X\n", (unsigned)a, (unsigned)b,
                    (unsigned)dest, (unsigned)(dest + b - a));
      if (b < a || !mapRange(rom, dest, dest + (b - a), a)) return false;
      maps++;
    } else if (strstr(p, "RAM") || strstr(p, "ram")) {
      for (uint32_t pg = a >> 8; pg <= (b >> 8) && pg < 256; pg++) intv_ramPage(pg);
      Serial.printf("[loader] cfg: RAM $%04X-$%04X\n", (unsigned)a, (unsigned)b);
    }
  }
  return maps > 0;
}

bool loaderCart(const RomEntry &e) {
  char path[80];
  snprintf(path, sizeof(path), "%s%s%s", romDir[e.src], romDir[e.src][1] ? "/" : "", e.name);
  File f = storageFs(e.src).open(path, "r");
  if (!f) { err = "Impossibile aprire il file"; return false; }
  intv_unloadCart();
  static uint8_t buf[512];

  if (extIs(e.name, ".rom")) {                       //  .ROM container
    uint8_t h[3];
    if (f.read(h, 3) != 3 || h[0] != 0xA8 || h[2] != (uint8_t)(0xFF - h[1])) { err = "ROM header non valido"; return false; }
    for (int s = 0; s < h[1]; s++) {
      uint8_t r[2];
      if (f.read(r, 2) != 2 || r[1] < r[0]) { err = "ROM corrotta"; return false; }
      for (int p = r[0]; p <= r[1]; p++) {
        if (f.read(buf, 512) != 512) { err = "ROM troncata"; return false; }
        uint16_t* pg = intv_romPage(p);
        if (pg) for (int i = 0; i < 256; i++) pg[i] = ((buf[2 * i] << 8) | buf[2 * i + 1]) & 0x3FF;
      }
      f.read(buf, 2);                            
    }
    return true;
  }
  {
    char cfg[96]; strncpy(cfg, path, sizeof(cfg) - 5); cfg[sizeof(cfg) - 5] = 0;
    char* dot = strrchr(cfg, '.'); if (dot) strcpy(dot, ".cfg"); else strcat(cfg, ".cfg");
    if (loadWithCfg(storageFs(e.src), cfg, f)) return true;
    intv_unloadCart();
  }
  // raw .int / .bin without .cfg: contiguous big-endian decles from $5000
  size_t words = f.size() / 2;
  if (!words) { err = "File vuoto"; return false; }
  if (words > 0xB000) words = 0xB000;
  Serial.printf("[loader] no .cfg: mappa contigua da $5000 (%u decle)\n", (unsigned)words);
  if (!mapRange(f, 0x5000, 0x5000 + words - 1, 0)) return false;
  Serial.printf("[loader] %s: %u decle\n", e.name, (unsigned)words);
  return true;
}
