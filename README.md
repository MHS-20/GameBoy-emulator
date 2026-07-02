# gbemu — Game Boy Emulator

A cycle-accurate Nintendo Game Boy (DMG) and Game Boy Color emulator written in C++11. Emulates the Sharp LR35902 CPU, pixel-processing unit, memory banking, and interrupt controller at the hardware level. Renders output through OpenGL via SDL2.

## Features

- **Full CPU emulation** — all 500+ opcodes of the Sharp LR35902, including extended CB-prefixed instructions (rotates, shifts, bit tests, swaps)
- **MBC1 and MBC2 cartridge mappers** — ROM banking up to 2 MB, RAM banking with battery-backed save regions, and mode switching between 16/8 memory models
- **Pixel-accurate PPU** — per-scanline background and sprite rendering with 8×8 and 8×16 sprite modes, colour palettes (BGP, OBP0, OBP1), window layer, sprite priority with background-hiding flag, and X/Y flip attributes
- **LCD status system** — four display modes (HBlank, VBlank, OAM scan, pixel transfer) with per-mode STAT interrupts and LY=LYC coincidence detection
- **Timer and divider** — four selectable clock speeds (1024, 16, 64, 256 cycles), divider auto-increment, and timer overflow interrupts
- **Prioritised interrupt controller** — VBlank, LCD STAT, Timer, and Joypad interrupts with per-source enable flags
- **Joypad input** — directional pad and action buttons with selective polling (bit 4 and bit 5 of P1 register), edge-triggered interrupt requests
- **Correct system initialisation** — sets all I/O registers to post-bootrom values (LCD control, palettes, audio registers, timer defaults) so ROMs boot directly without a boot ROM
- **DAA instruction** — proper BCD adjustment for the DAA opcode with full flag handling
- **DMA transfer** — 160-byte OAM DMA triggered by writes to register 0xFF46
- **Real-time rendering** — OpenGL texture-mapped quad refreshed at ~59.73 fps (70221 cycles per frame)
- **Settings file** — reads `settings.ini` in `key:value` format for runtime configuration
- **File logging** — all emulator events written to `emulator.log`

## Architecture

The emulator is structured as four principal subsystems, each responsible for a distinct hardware component of the Game Boy. They communicate through well-defined interfaces without circular coupling.

### MMU (Memory Management Unit)

Owns the full 64 KB address space of the Game Boy as well as cartridge ROM/RAM storage. Handles all memory-mapped I/O, cartridge banking, and address-space protection.

**Memory map:**

| Range | Purpose |
|-------|---------|
| 0x0000–0x3FFF | Fixed ROM bank 0 |
| 0x4000–0x7FFF | Switchable ROM bank |
| 0x8000–0x9FFF | VRAM (tile data and maps) |
| 0xA000–0xBFFF | External cartridge RAM (banked) |
| 0xC000–0xDFFF | Internal work RAM |
| 0xE000–0xFDFF | Echo RAM (mirrors 0xC000–0xDDFF) |
| 0xFE00–0xFE9F | OAM (sprite attribute table) |
| 0xFEA0–0xFEFF | Unusable |
| 0xFF00–0xFF7F | I/O registers |
| 0xFF80–0xFFFE | High RAM |
| 0xFFFF | Interrupt enable register |

**MBC1 banking** supports both ROM-only mode (up to 32 banks) and ROM+RAM mode with upper address-line remapping through writes to regions 0x2000–0x5FFF. Mode selection at 0x6000–0x7FFF toggles between 16 Mbit/8 KByte RAM mode and 4 Mbit/32 KByte RAM mode.

**MBC2 banking** uses a simpler scheme with only lower-nybble data latching, no RAM banking, and a fixed 512×4-bit internal RAM (emulated as full bytes).

**Write traps** throughout the MMU handle hardware-triggered side effects: DMA transfers on 0xFF46, divider reset on 0xFF04, timer control clock-speed recalculation on 0xFF07, LY reset on 0xFF44, and restricted-zone write suppression at 0xFEA0–0xFEFF and 0xFF4C–0xFF7F.

**Joypad reads** at address 0xFF00 are intercepted by the MMU and delegated to the CPU's joypad state resolver, which applies the P1 register's bit 4/bit 5 selection to return either direction or button state.

### CPU (Central Processing Unit)

Emulates the Sharp LR35902 — a hybrid of the Intel 8080 and Z80 instruction sets with Game Boy-specific extensions. Runs at ~4.19 MHz (one machine cycle = 4 clock cycles).

**Register file:**

- 8-bit registers: A, F, B, C, D, E, H, L — paired as 16-bit: AF, BC, DE, HL
- 16-bit Stack Pointer (SP)
- 16-bit Program Counter (PC)

**Flag register (F):** Zero (bit 7), Subtract (bit 6), Half Carry (bit 5), Carry (bit 4). Bits 0–3 are always zero.

**Instruction groups implemented:**

| Group | Operations |
|-------|-----------|
| 8-bit loads | Register-to-register, immediate, indirect through HL/BC/DE, register-to-(HL), (HL)-to-register, decrementing/incrementing loads |
| 16-bit loads | Immediate loads, (nn)-to-SP store, HL↔SP transfer |
| 8-bit ALU | ADD, ADC, SUB, SBC, AND, OR, XOR, CP against all registers, (HL), and immediate |
| 16-bit ALU | ADD HL,rr for BC/DE/HL/SP; LD HL,SP+n |
| Increment/decrement | 8-bit INC/DEC for all registers and (HL); 16-bit INC/DEC for BC/DE/HL/SP |
| Jumps | JP nn, JP cc,nn (NZ/Z/NC/C), JP (HL), JR n, JR cc,n |
| Calls | CALL nn, CALL cc,nn |
| Returns | RET, RET cc, RETI |
| Restarts | RST 00/08/10/18/20/28/30/38 |
| Stack | PUSH/POP for AF/BC/DE/HL |
| Rotates/shifts | RLCA, RLA, RRCA, RRA |
| CB-prefix | RLC, RRC, RL, RR, SLA, SRA, SRL, SWAP, BIT, RES, SET — all across A/B/C/D/E/H/L/(HL) |
| Misc | DAA (BCD adjust), CPL, CCF, SCF, NOP, HALT, STOP, DI, EI |
| I/O | LDH (n),A; LDH A,(n); LD (C),A; LD A,(C); LD (nn),A; LD A,(nn) |

**Opcode dispatch** uses a 256-entry switch statement. Extended CB-prefixed opcodes are dispatched through a separate 256-entry switch after reading the second opcode byte. Both dispatch tables cover all documented opcodes.

**CPU halt state** burns 4 cycles per iteration without advancing PC until an interrupt fires, at which point the ISR address is jumped to and execution resumes.

**Interrupt handling** checks the IE (0xFFFF) and IF (0xFF0F) registers each cycle. If both an enable and request flag are set for a given source, the current PC is pushed onto the stack, interrupts are globally disabled, the corresponding request flag is cleared, and execution jumps to the fixed ISR vector.

### PPU (Pixel Processing Unit)

Renders a 160×144 pixel image at ~59.73 Hz through scanline-based drawing. Operates in four LCD modes per scanline:

| Mode | Name | Duration | Description |
|------|------|----------|-------------|
| 0 | HBlank | 204 cycles | Horizontal blanking between scanlines |
| 1 | VBlank | 4560 cycles | Vertical blanking (scanlines 144–153) |
| 2 | OAM Scan | 80 cycles | Sprite attribute table scan |
| 3 | Pixel Transfer | 172 cycles | Active pixel drawing |

The mode state machine is driven by a retrace counter that decrements each machine cycle. When it reaches zero, the current scanline is drawn and LY increments.

**Background rendering** uses the tile map at either 0x9800 or 0x9C00 (selected by LCDC bit 3/6), with tile data sourced from either 0x8000 (unsigned addressing) or 0x8800 (signed offset from 0x9000, selected by LCDC bit 4). Each tile is 8×8 pixels with 2 bits per pixel for 4-colour output, resolved through the background palette register (BGP at 0xFF47). ScrollX/ScrollY (0xFF42/0xFF43) determine the viewport offset. The window layer overlays the background when enabled and when LY reaches the window Y-coordinate (WY at 0xFF4A).

**Sprite rendering** reads the OAM table at 0xFE00–0xFE9F (40 entries × 4 bytes). Each sprite specifies Y-position, X-position, tile index, and attribute flags. The attribute byte encodes palette selection (OBP0 vs OBP1), X-flip, Y-flip, and background priority. Sprites can be 8×8 or 8×16 (selected by LCDC bit 2). Pixels with colour index 0 are transparent. Sprites with the background-priority flag set are hidden behind non-white background pixels. Only sprites whose Y-range overlaps the current scanline are drawn.

**Colour palette** resolution uses a 2-bit colour index per pixel mapped through the palette register at 0xFF47 (background) or 0xFF48/0xFF49 (sprites) to produce one of four shades: white, light grey, dark grey, or black.

### Timer Subsystem

Two independent counters driven by the CPU clock:

- **Divider (DIV, 0xFF04):** increments every 256 machine cycles. Always running. Readable and writable (write resets to zero).
- **Timer (TIMA, 0xFF05):** increments at a configurable rate set by bits 0–1 of TAC (0xFF07), gated by TAC bit 2. When it overflows (0xFF→0x00), it reloads from TMA (0xFF06) and fires interrupt 2.

## Build and Run

**Dependencies:** CMake ≥ 3.10, C++11 compiler, SDL2, OpenGL.

```sh
# Debian/Ubuntu
sudo apt install cmake libsdl2-dev libgl-dev

# Build
mkdir -p build && cmake -B build && make -C build -j$(nproc)

# Run
./build/gbemu
```

Place a Game Boy ROM (`.gb` or `.gbc`) at `ROMS/mario2.gb`, or update the `ROM_PATH` constant in `src/main.cpp`. No ROMs are distributed with the emulator.

**Controls:**

| Key | Game Boy |
|-----|----------|
| Arrow keys | D-Pad |
| A | B |
| S | A |
| Space | Select |
| Enter | Start |

## Limitations

- **No MBC3 or MBC5 support** — games like Pokémon Gold/Silver (MBC3 with RTC) or larger later releases (MBC5) will not boot
- **No audio emulation** — the APU (channels 1–4) registers are initialised to default values but no sound is produced
- **No save file persistence** — RAM banking works in-memory but is never written to disk
- **No boot ROM** — I/O registers are set to post-bootrom values directly
- **No Game Boy Color-specific features** — dual-speed mode and HDMA are not implemented (though GB/GBC dual-mode ROMs may partially work)
- **No debugger or disassembler** — runtime inspection is limited to `emulator.log`
