# AGENTS.md — gbemu (rewrite)

C++11 Game Boy emulator with CMake build, SDL2 + OpenGL rendering.

## Build

```sh
mkdir -p build && cmake -B build && make -C build -j$(nproc)
```

Requires **SDL2** and **OpenGL** dev packages:

```sh
# Debian/Ubuntu
sudo apt install libsdl2-dev libgl-dev
```

## Run

The ROM path is **hardcoded** in `src/main.cpp:24` as `"ROMS/mario2.gb"`. No ROMs are included. Provide one or change the path.

No command-line args. Settings loaded from `settings.ini` (`key:value` format, optional).

## Architecture

| File | Role |
|------|------|
| `src/main.cpp` | Entrypoint, SDL2 window/GL init, main loop |
| `src/common.h` | Shared types (`u8`, `u16`, `u32`, `s8`, `s16`), bit helpers |
| `src/mmu.cpp` | Memory: ROM loading, MBC1/MBC2 banking, RAM, I/O writes |
| `src/cpu.cpp` | CPU: registers, all instruction helpers, timers, interrupts, joypad |
| `src/cpu_opcodes.cpp` | Opcode dispatch tables (256 regular + 256 CB-extended) |
| `src/ppu.cpp` | GPU: LCD modes, background/sprites, palette |
| `src/settings.cpp` | `settings.ini` key:value parser |
| `src/logging.cpp` | File logger (`emulator.log`) + console |

## Key differences from original

- **SDL2** instead of SDL 1.2 — uses `SDL2/SDL.h` and `SDL2/SDL_opengl.h`
- **C++11** style: `nullptr`, `using` type aliases, static local singletons
- **CMake** build system instead of Code::Blocks/VS2005
- Single-header pattern: `common.h` is included everywhere
- Timer and interrupt logic lives inside `CPU` class (not `Emulator`)

## Gotchas

- Joypad read at `0xFF00` must use `MMU::DirectRef()` to avoid infinite recursion (the `Read()` method traps that address)
- `MMU::DirectRef(addr)` returns a reference — use `DirectRef(addr) = val` not `DirectRef(addr, val)`
- The emulator runs a fixed `TARGET_CYCLES = 70221` per frame (Game Boy's ~4.2MHz / 59.73fps)
- No audio, no save/load, no MBC3/MBC5 support (matches original feature set)

## Controls

| Key | Game Boy button |
|-----|----------------|
| Arrow keys | D-Pad |
| A | B |
| S | A |
| Space | Select |
| Enter | Start |
