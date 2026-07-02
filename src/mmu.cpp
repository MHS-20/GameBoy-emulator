#include "mmu.h"
#include "cpu.h"
#include "logging.h"

MMU::MMU()
    : m_EnableRamBank(false)
    , m_UsingMBC1(false)
    , m_UsingMBC2(false)
    , m_UsingMemoryModel16_8(true)
    , m_CurrentRomBank(1)
    , m_CurrentRamBank(0)
    , m_CPU(nullptr)
{
    memset(m_Rom, 0, sizeof(m_Rom));
    memset(m_GameBank, 0, sizeof(m_GameBank));
}

void MMU::LoadROM(const std::string& path) {
    memset(m_Rom, 0, sizeof(m_Rom));
    memset(m_GameBank, 0, sizeof(m_GameBank));

    FILE* f = fopen(path.c_str(), "rb");
    fread(m_GameBank, 1, sizeof(m_GameBank), f);
    fclose(f);

    memcpy(&m_Rom[0x0], &m_GameBank[0], 0x8000);
    m_CurrentRomBank = 1;
}

void MMU::Reset() {
    m_CurrentRamBank = 0;
    m_EnableRamBank = false;
    m_UsingMemoryModel16_8 = true;
    m_UsingMBC2 = false;

    switch (Read(0x147)) {
        case 0:  m_UsingMBC1 = false; break;
        case 1:
        case 2:
        case 3:  m_UsingMBC1 = true;  break;
        case 5:
        case 6:  m_UsingMBC2 = true;  break;
        default: break;
    }

    int numRamBanks = 0;
    switch (Read(0x149)) {
        case 0: numRamBanks = 0;  break;
        case 1:
        case 2: numRamBanks = 1;  break;
        case 3: numRamBanks = 4;  break;
        case 4: numRamBanks = 16; break;
    }
    CreateRamBanks(numRamBanks);
}

void MMU::CreateRamBanks(int numBanks) {
    for (auto* ptr : m_RamBank)
        delete[] ptr;
    m_RamBank.clear();

    for (int i = 0; i < 17; i++) {
        u8* ram = new u8[0x2000];
        memset(ram, 0, 0x2000);
        m_RamBank.push_back(ram);
    }

    for (int i = 0; i < 0x2000; i++)
        m_RamBank[0][i] = m_Rom[0xA000 + i];
}

u8 MMU::Read(u16 addr) const {
    // ROM bank switch area
    if (addr >= 0x4000 && addr <= 0x7FFF) {
        u32 newAddr = addr + ((m_CurrentRomBank - 1) * 0x4000);
        return m_GameBank[newAddr];
    }

    // RAM bank area
    if (addr >= 0xA000 && addr <= 0xBFFF) {
        u16 offset = addr - 0xA000;
        return m_RamBank.at(m_CurrentRamBank)[offset];
    }

    // Joypad register - route through CPU
    if (addr == 0xFF00 && m_CPU)
        return m_CPU->GetJoypadState();

    return m_Rom[addr];
}

u16 MMU::ReadWord(u16 addr) const {
    u16 lo = Read(addr);
    u16 hi = Read(addr + 1);
    return (hi << 8) | lo;
}

void MMU::Write(u16 addr, u8 data) {
    // RAM enable (0x0000-0x1FFF)
    if (addr <= 0x1FFF) {
        if (m_UsingMBC1) {
            if ((data & 0xF) == 0xA)
                m_EnableRamBank = true;
            else if (data == 0x0)
                m_EnableRamBank = false;
        } else if (m_UsingMBC2) {
            if (!TestBit(addr, 8)) {
                if ((data & 0xF) == 0xA)
                    m_EnableRamBank = true;
                else if (data == 0x0)
                    m_EnableRamBank = false;
            }
        }
        return;
    }

    // ROM bank select (0x2000-0x3FFF)
    if (addr >= 0x2000 && addr <= 0x3FFF) {
        if (m_UsingMBC1) {
            if (data == 0x00) data++;
            data &= 31;
            m_CurrentRomBank &= 224;
            m_CurrentRomBank |= data;
        } else if (m_UsingMBC2) {
            data &= 0xF;
            m_CurrentRomBank = data;
        }
        return;
    }

    // RAM bank / upper ROM bits (0x4000-0x5FFF)
    if (addr >= 0x4000 && addr <= 0x5FFF) {
        if (m_UsingMBC1) {
            if (m_UsingMemoryModel16_8) {
                m_CurrentRamBank = 0;
                data &= 3;
                data <<= 5;
                if ((m_CurrentRomBank & 31) == 0) data++;
                m_CurrentRomBank &= 31;
                m_CurrentRomBank |= data;
            } else {
                m_CurrentRamBank = data & 0x3;
            }
        }
        return;
    }

    // Mode select (0x6000-0x7FFF)
    if (addr >= 0x6000 && addr <= 0x7FFF) {
        if (m_UsingMBC1) {
            data &= 1;
            if (data == 1) {
                m_CurrentRamBank = 0;
                m_UsingMemoryModel16_8 = false;
            } else {
                m_UsingMemoryModel16_8 = true;
            }
        }
        return;
    }

    // External RAM (0xA000-0xBFFF)
    if (addr >= 0xA000 && addr <= 0xBFFF) {
        if (m_UsingMBC1 && m_EnableRamBank) {
            u16 offset = addr - 0xA000;
            m_RamBank.at(m_CurrentRamBank)[offset] = data;
        } else if (m_UsingMBC2 && addr < 0xA200) {
            u16 offset = addr - 0xA000;
            m_RamBank.at(m_CurrentRamBank)[offset] = data;
        }
        return;
    }

    // Work RAM + echo (0xC000-0xFDFF)
    if (addr >= 0xC000 && addr <= 0xDFFF) {
        m_Rom[addr] = data;
        return;
    }
    if (addr >= 0xE000 && addr <= 0xFDFF) {
        m_Rom[addr] = data;
        m_Rom[addr - 0x2000] = data;
        return;
    }

    // Restricted area
    if (addr >= 0xFEA0 && addr <= 0xFEFF) {
        return;
    }

    // Divider reset
    if (addr == 0xFF04) {
        m_Rom[0xFF04] = 0;
        return;
    }

    // Timer Control
    if (addr == 0xFF07) {
        m_Rom[addr] = data;
        return;
    }

    // LY reset
    if (addr == 0xFF44) {
        m_Rom[0xFF44] = 0;
        return;
    }

    // LYC
    if (addr == 0xFF45) {
        m_Rom[addr] = data;
        return;
    }

    // DMA transfer
    if (addr == 0xFF46) {
        u16 base = data << 8;
        for (int i = 0; i < 0xA0; i++)
            m_Rom[0xFE00 + i] = Read(base + i);
        return;
    }

    // Restricted area
    if (addr >= 0xFF4C && addr <= 0xFF7F) {
        return;
    }

    // Default
    m_Rom[addr] = data;
}
