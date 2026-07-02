#pragma once

#include "common.h"

class MMU;
class CPU;

#define SCREEN_W 160
#define SCREEN_H 144

#define VBLANK_LINE 0x90
#define VBLANK_LINE_MAX 0x99
#define RETRACE_LENGTH 456

class PPU {
public:
    PPU(MMU* mmu, CPU* cpu);

    void Reset();
    void Update(int cycles);

    u8 ScreenData[SCREEN_H][SCREEN_W][3];

private:
    MMU* m_MMU;
    CPU* m_CPU;

    int m_RetraceLY;

    enum Colour { WHITE, LIGHT_GRAY, DARK_GRAY, BLACK };

    u8   GetLCDMode() const;
    void SetLCDStatus();
    void DrawCurrentLine();
    void DrawScanLine();
    void RenderBackground(u8 lcdControl);
    void RenderSprites(u8 lcdControl);
    Colour GetColour(u8 colourNum, u16 address) const;
};
