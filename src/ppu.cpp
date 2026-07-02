#include "ppu.h"
#include "mmu.h"
#include "cpu.h"

PPU::PPU(MMU* mmu, CPU* cpu)
    : m_MMU(mmu)
    , m_CPU(cpu)
    , m_RetraceLY(RETRACE_LENGTH)
{
    Reset();
}

void PPU::Reset() {
    for (int y = 0; y < SCREEN_H; y++)
        for (int x = 0; x < SCREEN_W; x++)
            for (int c = 0; c < 3; c++)
                ScreenData[y][x][c] = 255;

    m_RetraceLY = RETRACE_LENGTH;
}

void PPU::Update(int cycles) {
    SetLCDStatus();

    u8& lcdc = m_MMU->DirectRef(0xFF40);
    if (TestBit(lcdc, 7))
        m_RetraceLY -= cycles;

    u8& ly = m_MMU->DirectRef(0xFF44);
    if (ly > VBLANK_LINE_MAX)
        ly = 0;

    if (m_RetraceLY <= 0)
        DrawCurrentLine();
}

void PPU::SetLCDStatus() {
    u8& lcdc = m_MMU->DirectRef(0xFF40);
    u8& stat = m_MMU->DirectRef(0xFF41);

    if (!TestBit(lcdc, 7)) {
        m_RetraceLY = RETRACE_LENGTH;
        m_MMU->DirectRef(0xFF44) = 0;
        stat &= 0xFC;
        stat = BitSet(stat, 0);
        m_MMU->DirectRef(0xFF41) = stat;
        return;
    }

    u8 ly = m_MMU->DirectRef(0xFF44);
    u8 currentMode = GetLCDMode();
    int mode = 0;
    bool reqInt = false;

    if (ly >= VBLANK_LINE) {
        // Mode 1: VBlank
        mode = 1;
        stat = BitSet(stat, 0);
        stat = BitReset(stat, 1);
        reqInt = TestBit(stat, 4);
    } else {
        int mode2Bounds = RETRACE_LENGTH - 80;
        int mode3Bounds = mode2Bounds - 172;

        if (m_RetraceLY >= mode2Bounds) {
            // Mode 2: OAM
            mode = 2;
            stat = BitSet(stat, 1);
            stat = BitReset(stat, 0);
            reqInt = TestBit(stat, 5);
        } else if (m_RetraceLY >= mode3Bounds) {
            // Mode 3: Drawing
            mode = 3;
            stat = BitSet(stat, 1);
            stat = BitSet(stat, 0);
        } else {
            // Mode 0: HBlank
            mode = 0;
            stat = BitReset(stat, 1);
            stat = BitReset(stat, 0);
            reqInt = TestBit(stat, 3);
        }
    }

    // just entered a new mode - request interrupt
    if (reqInt && currentMode != mode)
        m_CPU->RequestInterrupt(1);

    // coincidence flag
    if (ly == m_MMU->DirectRef(0xFF45)) {
        stat = BitSet(stat, 2);
        if (TestBit(stat, 6))
            m_CPU->RequestInterrupt(1);
    } else {
        stat = BitReset(stat, 2);
    }

    m_MMU->DirectRef(0xFF41) = stat;
}

u8 PPU::GetLCDMode() const {
    return m_MMU->DirectRef(0xFF41) & 0x3;
}

void PPU::DrawCurrentLine() {
    u8& lcdc = m_MMU->DirectRef(0xFF40);
    if (!TestBit(lcdc, 7)) return;

    m_MMU->DirectRef(0xFF44)++;
    m_RetraceLY = RETRACE_LENGTH;

    u8 scanLine = m_MMU->DirectRef(0xFF44);

    if (scanLine == VBLANK_LINE)
        m_CPU->RequestInterrupt(0); // VBlank interrupt

    if (scanLine > VBLANK_LINE_MAX)
        m_MMU->DirectRef(0xFF44) = 0;

    if (scanLine < VBLANK_LINE)
        DrawScanLine();
}

void PPU::DrawScanLine() {
    u8 lcdc = m_MMU->Read(0xFF40);
    if (!TestBit(lcdc, 7)) return;

    RenderBackground(lcdc);
    RenderSprites(lcdc);
}

void PPU::RenderBackground(u8 lcdc) {
    if (!TestBit(lcdc, 0)) return;

    u16 tileData;
    u16 bgMemory;
    bool unsig = true;

    u8 scrollY = m_MMU->Read(0xFF42);
    u8 scrollX = m_MMU->Read(0xFF43);
    u8 windowY = m_MMU->Read(0xFF4A);
    u8 windowX = m_MMU->Read(0xFF4B) - 7;

    bool usingWindow = false;
    if (TestBit(lcdc, 5)) {
        if (windowY <= m_MMU->Read(0xFF44))
            usingWindow = true;
    }

    if (TestBit(lcdc, 4)) {
        tileData = 0x8000;
    } else {
        tileData = 0x8800;
        unsig = false;
    }

    if (!usingWindow) {
        bgMemory = TestBit(lcdc, 3) ? 0x9C00 : 0x9800;
    } else {
        bgMemory = TestBit(lcdc, 6) ? 0x9C00 : 0x9800;
    }

    u8 yPos;
    if (!usingWindow)
        yPos = scrollY + m_MMU->Read(0xFF44);
    else
        yPos = m_MMU->Read(0xFF44) - windowY;

    u16 tileRow = ((u8)(yPos / 8)) * 32;

    for (int pixel = 0; pixel < 160; pixel++) {
        u8 xPos = pixel + scrollX;

        if (usingWindow && pixel >= windowX)
            xPos = pixel - windowX;

        u16 tileCol = xPos / 8;
        s16 tileNum;
        u16 tileAddr = bgMemory + tileRow + tileCol;

        if (unsig)
            tileNum = (u8)m_MMU->Read(tileAddr);
        else
            tileNum = (s8)m_MMU->Read(tileAddr);

        u16 tileLocation;
        if (unsig)
            tileLocation = tileData + (tileNum * 16);
        else
            tileLocation = tileData + ((tileNum + 128) * 16);

        u8 line = (yPos % 8) * 2;
        u8 data1 = m_MMU->Read(tileLocation + line);
        u8 data2 = m_MMU->Read(tileLocation + line + 1);

        int colBit = 7 - (xPos % 8);

        int colourNum = BitGetVal(data2, colBit) << 1;
        colourNum |= BitGetVal(data1, colBit);

        Colour col = GetColour(colourNum, 0xFF47);

        int r = 0, g = 0, b = 0;
        switch (col) {
            case WHITE:      r = 255; g = 255; b = 255; break;
            case LIGHT_GRAY: r = 0xCC; g = 0xCC; b = 0xCC; break;
            case DARK_GRAY:  r = 0x77; g = 0x77; b = 0x77; break;
            case BLACK: break;
        }

        int finalY = m_MMU->Read(0xFF44);
        if (finalY < 0 || finalY > 143 || pixel < 0 || pixel > 159)
            continue;

        ScreenData[finalY][pixel][0] = r;
        ScreenData[finalY][pixel][1] = g;
        ScreenData[finalY][pixel][2] = b;
    }
}

void PPU::RenderSprites(u8 lcdc) {
    if (!TestBit(lcdc, 1)) return;

    bool use8x16 = TestBit(lcdc, 2);

    for (int sprite = 0; sprite < 40; sprite++) {
        u8 index = sprite * 4;
        u8 yPos = m_MMU->Read(0xFE00 + index) - 16;
        u8 xPos = m_MMU->Read(0xFE00 + index + 1) - 8;
        u8 tileLoc = m_MMU->Read(0xFE00 + index + 2);
        u8 attribs = m_MMU->Read(0xFE00 + index + 3);

        bool yFlip = TestBit(attribs, 6);
        bool xFlip = TestBit(attribs, 5);

        int scanline = m_MMU->Read(0xFF44);
        int ysize = use8x16 ? 16 : 8;

        if (scanline >= yPos && scanline < (yPos + ysize)) {
            int line = scanline - yPos;

            if (yFlip) {
                line -= ysize;
                line *= -1;
            }

            line *= 2;
            u8 data1 = m_MMU->Read(0x8000 + (tileLoc * 16) + line);
            u8 data2 = m_MMU->Read(0x8000 + (tileLoc * 16) + line + 1);

            for (int tilePixel = 7; tilePixel >= 0; tilePixel--) {
                int colBit = tilePixel;
                if (xFlip) {
                    colBit -= 7;
                    colBit *= -1;
                }

                int colourNum = BitGetVal(data2, colBit) << 1;
                colourNum |= BitGetVal(data1, colBit);

                u16 palAddr = TestBit(attribs, 4) ? 0xFF49 : 0xFF48;
                Colour col = GetColour(colourNum, palAddr);

                if (col == WHITE) continue; // transparent

                int r = 0, g = 0, b = 0;
                switch (col) {
                    case WHITE:      r = 255; g = 255; b = 255; break;
                    case LIGHT_GRAY: r = 0xCC; g = 0xCC; b = 0xCC; break;
                    case DARK_GRAY:  r = 0x77; g = 0x77; b = 0x77; break;
                    case BLACK: break;
                }

                int xPix = 7 - tilePixel;
                int pixel = xPos + xPix;

                if (scanline < 0 || scanline > 143 || pixel < 0 || pixel > 159)
                    continue;

                // behind background check
                if (TestBit(attribs, 7)) {
                    if (ScreenData[scanline][pixel][0] != 255 ||
                        ScreenData[scanline][pixel][1] != 255 ||
                        ScreenData[scanline][pixel][2] != 255)
                        continue;
                }

                ScreenData[scanline][pixel][0] = r;
                ScreenData[scanline][pixel][1] = g;
                ScreenData[scanline][pixel][2] = b;
            }
        }
    }
}

PPU::Colour PPU::GetColour(u8 colourNum, u16 address) const {
    u8 palette = m_MMU->Read(address);
    int hi, lo;

    switch (colourNum) {
        case 0: hi = 1; lo = 0; break;
        case 1: hi = 3; lo = 2; break;
        case 2: hi = 5; lo = 4; break;
        case 3: hi = 7; lo = 6; break;
        default: return WHITE;
    }

    int colour = (BitGetVal(palette, hi) << 1) | BitGetVal(palette, lo);

    switch (colour) {
        case 0: return WHITE;
        case 1: return LIGHT_GRAY;
        case 2: return DARK_GRAY;
        case 3: return BLACK;
        default: return WHITE;
    }
}
