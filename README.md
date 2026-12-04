# PiInty

PiInty is an Intellivision emulator developed for the Raspberry Pi Pico (RP2040) using the Arduino IDE environment.
The project integrates support for the ILI9341 SPI display, cartridge (.int/.bin/.rom) loading from SD card, controls input, and digital I2S audio output.

# 🚀 Features
* Core: emulation of the 16-bit CP1610 CPU @ ~895 kHz (3.579545 MHz / 4), STIC (AY-3-8900 video: 20×12 background cards from GROM/GRAM, colour stack + FGBG mode, coloured-squares mode, 8 MOBs with zoom/flip/expand and hardware collision detection) and PSG (AY-3-8914 audio).
* Display: ILI9341 320×240 SPI support (STIC 160×192 framebuffer upscaled ×2 → 320×192, letterboxed).
* Storage: loading .int/.bin/.rom cartridge files from MicroSD (with LittleFS fallback); optional jzintv-style .cfg memory mapping.
* Audio: I2S digital output at 44,100 Hz (736 mono samples per video frame) to a MAX98357A DAC/amplifier.
* Input: 5-way joystick (translated into the raw disc codes of the original hand controller), top/lower-left/lower-right side buttons, MENU key and virtual 12-key numeric keypad overlay.
* Menu: game browser with alphabetical list, SD/FLASH origin tag and paging.

# 🛠️ Hardware Requirements
To build the project, you will need the following components:
* Microcontroller: Raspberry Pi Pico (RP2040).
* Display: 2.8" ILI9341 SPI (320×240) with integrated SD reader.
* Audio:
  + MAX98357A I2S DAC + 3W class-D amplifier.
  + 3W / 4–8Ω speaker (connected in BTL between + and −).
* Input:
  + 1× directional board with 5-way switch + 4 buttons (A, B, C, MENU).

# 🔑 EXEC and GROM (required)
The Intellivision boots through two internal ROMs: the **EXEC** (8 KB of 10-bit decles, mapped at $1000–$1FFF) and the **GROM** (2 KB of character graphics, mapped at $3000–$37FF). These ROMs are copyrighted and are **NOT included** in the repository: without them the emulator stops on a red `BIOS mancante` screen.
1. Obtain `exec.bin` (8192 bytes) and `grom.bin` (2048 bytes) by dumping them from a real console you legally own.
2. Copy them onto the storage, either inside `/intv` or in the volume root (uppercase/lowercase names are both accepted):
```
/intv/exec.bin
/intv/grom.bin
```
3. When using LittleFS instead of a physical SD card, place the two files inside the local `data/intv` folder before running the upload tool (see *Software Setup*).
4. Start the emulator: the BIOS is loaded once at boot, before the game browser opens.

# 🔌 Wiring
The Raspberry Pi Pico is the core of the system. Below are the detailed connections, divided by module.

## 1. ILI9341 Display & SD Card
The display and SD card use two separate SPI buses to ensure maximum loading speed and video refresh rate.
The display pins are defined in the TFT_eSPI `User_Setup.h` (the table below shows the author's mapping, documented in `config.h`); the SD pins are hardcoded in `config.h`.
| Component | Module Pin | Pico Pin (GPIO) | Note |
| --- | --- | --- | --- |
| Display | VCC | VSYS | Powered directly from Pico |
|  | GND | GND |  |
|  | SDO (MISO) | GP16 | Unused (the panel is written to, never read) |
|  | LED | 3V3 |  |
|  | SCK | GP18 | Must match User_Setup.h |
|  | SDI (MOSI) | GP19 | Must match User_Setup.h |
|  | DC | GP20 | Must match User_Setup.h |
|  | RESET | GP21 | Must match User_Setup.h |
|  | CS | GP17 | Must match User_Setup.h |
| SD Card | SD_CS | GP13 |  |
|  | SD_SCK | GP10 |  |
|  | SD_MOSI | GP11 |  |
|  | SD_MISO | GP12 |  |

## 2. Audio (I2S → MAX98357A)
Audio is generated digitally through the PIO I2S peripheral at 44,100 Hz: no external low-pass filter is needed, because the MAX98357A integrates the DAC and the class-D amplifier.
| MAX98357A | Pico Pin (GPIO) | Note |
| --- | --- | --- |
| VIN | VSYS (5V) | Common GND shared with the Pico |
| GND | GND |  |
| BCLK | GP26 |  |
| LRC | GP27 | Generated automatically by the library (adjacent GPIO, not separately configurable) |
| DIN | GP28 | Data to the DAC |
| + / − | Speaker | BTL output: connect the speaker ONLY between + and −, never to GND |
* Samples are duplicated on L and R (mono), so the left / right / (L+R) strap of the SD pin of the amplifier is irrelevant.
* The GAIN pin can be left unconnected (default gain); the volume is set in software via `AUDIO_VOLUME` (default 60%).

## 3. Controls (5-way switch + buttons)
All inputs use internal pull-up resistors.
Each button closes the contact to GND (active low).
| GPIO | Intellivision Function |
| --- | --- |
| GP2 | UP |
| GP3 | DOWN |
| GP4 | LEFT |
| GP5 | RIGHT |
| GP6 | CENTER (5th way of the directional switch) — in game opens the virtual keypad |
| GP7 | Action A — top side buttons (raw $A0) |
| GP8 | Action B — lower-left side button (raw $60) |
| GP9 | Action C — lower-right side button (raw $C0) |
| GP14 | MENU — pause menu |
The 5-way switch is translated into the raw disc codes read on the PSG I/O port by the real console (cardinal directions + diagonals).

# 📝 Technical Notes
* Power:
Pico powered via USB.
Display VCC from VSYS, LED backlight from 3V3.
MAX98357A powered from 5V with a common GND shared with the Pico.
* Dual-core architecture:
CORE0: CP1610 + STIC + PSG emulation, controller input, UI and audio synthesis (blocking I2S write).
CORE1: ×2 horizontal upscale + SPI DMA blit (12 bands of 16 lines, double-buffered band buffer) from a triple-buffered 160×192 framebuffer.
Handshake on the TFT SPI bus when menu/keypad take over the display (`videoStart`/`videoStop`).
* Video:
STIC renders a 160×192 framebuffer: each background pixel row spans 2 scanlines (159×96 effective background — the 159th column is never shown), while MOBs keep full per-scanline resolution through the foreground flag bit.
16-colour palette rendered to RGB565; the 24 px letterbox bars above and below the picture are repainted only when the border colour changes.
* Cartridge loading:
ROM pages of 256 decles are allocated on demand and mapped from $5000 up (the EXEC pages at $1000–$1FFF are always resident; cartridge RAM pages are writable).
The .ROM container format (0xA8 magic + per-segment page ranges) is supported natively.
For .int/.bin files an optional jzintv-style `.cfg` (`[mapping]` / `[memattr]` sections) is honoured; otherwise the dump is mapped contiguously from $5000 (up to 45,056 decles).
* Interrupts and timing:
NTSC frame = 14,934 CPU cycles; the VBLANK interrupt fires 3,791 cycles into the frame, exactly when STIC rendering is performed (like the real hardware); leftover cycles carry over to the next frame.
* Audio:
The PSG is synthesised frame-accurately: 736 mono samples per NTSC frame (44100 × 14934 / 894886 ≈ 736).
The blocking `audioWrite()` makes the I2S DMA queue the master clock of the whole emulation (6 × 368-sample buffers ≈ 3 frames of latency).
With `AUDIO_ENABLED 0` the frame is paced by `micros()` instead.
* Controller port:
The emulator generates the raw controller codes of the original hand controller: disc directions, side buttons ($A0 top / $60 lower-left / $C0 lower-right) and the 12-key keypad (1–9, CLEAR, 0, ENTER); virtual keypad presses are injected for 8 frames.
* Memory map:
8-bit system RAM ($0100–$01EF), 16-bit scratchpad RAM including BACKTAB ($0200–$035F), STIC/PSG registers ($0000–$00FF), GROM ($3000–$37FF), GRAM ($3800–$39FF), cartridge pages ($5000–$FFFF).
* Serial diagnostics (USB @ 115200):
At boot the EXEC/cartridge checksums and the header words at $5000 are dumped; every 300 frames the log prints fps, emulated µs/frame, PC, R6, HALT/I flags and the five words around the PC; the loader prints each `.cfg` mapping it applies.
* SRAM placement:
Time-critical code (CPU instruction handlers, STIC renderer, memory access) is placed in internal SRAM out of the XIP path via `__not_in_flash_func` (the `HOT()` macro in `intv.h`).

# 📂 Software Setup
The project is developed for Arduino IDE using the arduino-pico core (Earle Philhower RP2040 core).
Recommended board settings (as used by the author):
- Board: "Raspberry Pi Pico"
- CPU Frequency: 300 MHz
- Flash Size: 2 MB (FS: 1 MB for LittleFS)
- Optimize: -O3

## Required Libraries
Make sure you have installed:
- TFT_eSPI (configured for ILI9341 on Pico)
- SD and LittleFS (bundled with the arduino-pico core)

## TFT_eSPI Configuration:
```
Replace User_Setup.h with:<br/>
- Driver: ILI9341<br/>
- Pins: SCK GP18, MOSI GP19, CS GP17, DC GP20, RST GP21<br/>
- DMA: Enabled<br/>
```
If you notice graphical glitches, reduce the SPI frequency.

## SD Card Structure
The emulator looks for cartridges inside the /intv directory (falling back to the volume root).
Organize your SD card like this:
```
intv/
├─ exec.bin
├─ grom.bin
├─ game1.int
├─ game2.bin
└─ game3.rom
```
`exec.bin` and `grom.bin` are skipped when scanning for games; up to 160 titles are listed (file names within 47 characters).

## Using LittleFS Instead of a Physical SD Card
Instead of using a physical SD card, you can store the BIOS and the games directly inside the Pico's onboard flash memory.
To do this, use the LittleFS Upload Tool for Arduino IDE, which uploads the contents of your local /data folder into the Pico's flash filesystem (the repository already ships the `data/intv` folder, containing a `LEGGIMI.txt` note).
Official documentation:
Arduino-Pico LittleFS guide:
[https://arduino-pico.readthedocs.io/en/latest/filesystems.html](https://arduino-pico.readthedocs.io/en/latest/filesystems.html)
LittleFS Upload Tool (arduino-littlefs-upload):
[https://github.com/earlephilhower/arduino-littlefs-upload](https://github.com/earlephilhower/arduino-littlefs-upload)

# 🎮 Usage
1. **Startup**: On boot, the emulator loads the BIOS from SD/LittleFS and then opens the game browser. If `exec.bin`/`grom.bin` are missing, a red "BIOS mancante" message is shown.
2. **Game Browser**: The header shows "PiInty - @IV Intellivision Emulator" with a counter (n/total); titles are listed alphabetically (14 rows per page) with their origin tag (SD or FLASH). UP/DOWN to move, LEFT/RIGHT to page, and press A or CENTER to boot the selected file.
3. **Virtual Keypad**: In game, press CENTER to overlay the original 12-key keypad (1 2 3 / 4 5 6 / 7 8 9 / CLEAR 0 ENTER); select a key with the disc and confirm with A or CENTER to inject it into the controller port (held for 8 frames).
4. **Pause Menu**: In game, press MENU: `Riprendi` (resume), `Tastierino` (keypad), `Reset` (console reset), `Esci` (unload the cartridge and return to the browser). Pressing B closes the menu and resumes.
5. **Side Buttons**: A = the two top side buttons of the hand controller, B = lower-left button, C = lower-right button — exactly the contacts read by the original console ($A0 / $60 / $C0).

# ⚡ Performance & Overclock
To achieve real-time emulation speed, the Raspberry Pi Pico is pushed beyond its factory specifications.
In config.h:
```
#define OVERCLOCK_KHZ       300000 // Overclock to 300MHz
```
The core voltage is raised to 1.30V (VREG_VOLTAGE_1_30) and `clk_peri` is re-declared from the real system clock, so SPI/PIO libraries compute their dividers from the actual frequency.
This configuration allows:
- Real-time execution of the ~895 kHz CP1610 core with STIC and PSG
- Exact 44,100 Hz I2S output used as the master clock of the emulation
- SPI DMA blit interleaved with the audio pumping
Timing strategy (real timing > framerate):
- The frame is paced by the I2S DMA queue: 736 samples @ 44.1 kHz ≈ one 60 Hz NTSC frame (16.7 ms).
- STIC rendering happens inside the VBLANK window, 3,791 cycles into the frame, like the real hardware.
- The emulated frame cost is printed every 300 frames on the USB serial log.
You may still notice slowdowns in some games, graphical glitches, or audio ticks due to timing desynchronization.

# ⚠️ Disclaimer
This project is provided "as is", for hobby and experimental use.
Overclock: 300 MHz with 1.30V core voltage may reduce microcontroller lifespan or cause thermal instability.
Hardware: The author is not responsible for damage to components (Pico, display, amplifier, speaker), overheating, or malfunctions caused by incorrect wiring or use of the provided software.
Risks: Any hardware or software modification is performed at the user's own risk.
Software: The EXEC ROM, the GROM and the game ROMs are copyrighted works — dump them only from hardware/media you legally own. This repository does not contain and does not distribute any.

# 📄 License & Credits
Released under the GNU General Public License v3.0 (see LICENSE).
Browser, menu and audio pipeline follow the architecture of the author's previous Pico emulators (Pi64, PiLynx).
**Author**: Ivan Vettori *ivanvddr*
**License**: GNU GPL v3.0

