#pragma once

#include "common.h"

class CPU;

class MMU {
public:
    MMU();

    void LoadROM(const std::string& path);
    void Reset();

    u8  Read(u16 addr) const;
    u16 ReadWord(u16 addr) const;
    void Write(u16 addr, u8 value);

    u8& DirectRef(u16 addr) { return m_Rom[addr]; }

    bool IsMBC1() const { return m_UsingMBC1; }
    bool IsMBC2() const { return m_UsingMBC2; }

    void SetCPU(CPU* cpu) { m_CPU = cpu; }

private:
    void CreateRamBanks(int numBanks);

    u8  m_Rom[0x10000];
    u8  m_GameBank[0x200000];
    std::vector<u8*> m_RamBank;

    bool m_EnableRamBank;
    bool m_UsingMBC1;
    bool m_UsingMBC2;
    bool m_UsingMemoryModel16_8;
    int  m_CurrentRomBank;
    int  m_CurrentRamBank;

    CPU* m_CPU;
};
