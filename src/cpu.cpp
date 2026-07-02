#include "cpu.h"
#include "mmu.h"
#include "logging.h"

CPU::CPU(MMU* m)
    : m_MMU(m)
    , m_Cycles(0)
    , m_EnableInterrupts(false)
    , m_PendingInterruptDisabled(false)
    , m_PendingInterruptEnabled(false)
    , m_Halted(false)
    , m_JoypadState(0xFF)
    , m_DividerCounter(0)
    , m_TimerCounter(0)
    , m_CurrentClockSpeed(1024)
{
    AF.reg = 0;
    BC.reg = 0;
    DE.reg = 0;
    HL.reg = 0;
    SP.reg = 0;
    PC = 0;
}

void CPU::Reset() {
    m_Halted = false;
    m_Cycles = 0;
    m_EnableInterrupts = false;
    m_PendingInterruptDisabled = false;
    m_PendingInterruptEnabled = false;
    m_JoypadState = 0xFF;
    m_DividerCounter = 0;
    m_TimerCounter = 0;
    m_CurrentClockSpeed = 1024;

    PC = 0x100;
    AF.hi = 0x01;
    AF.lo = 0xB0;
    BC.reg = 0x0013;
    DE.reg = 0x00D8;
    HL.reg = 0x014D;
    SP.reg = 0xFFFE;

    m_MMU->DirectRef(0xFF00) = 0xFF;
    m_MMU->DirectRef(0xFF05) = 0x00;
    m_MMU->DirectRef(0xFF06) = 0x00;
    m_MMU->DirectRef(0xFF07) = 0x00;
    m_MMU->DirectRef(0xFF10) = 0x80;
    m_MMU->DirectRef(0xFF11) = 0xBF;
    m_MMU->DirectRef(0xFF12) = 0xF3;
    m_MMU->DirectRef(0xFF14) = 0xBF;
    m_MMU->DirectRef(0xFF16) = 0x3F;
    m_MMU->DirectRef(0xFF17) = 0x00;
    m_MMU->DirectRef(0xFF19) = 0xBF;
    m_MMU->DirectRef(0xFF1A) = 0x7F;
    m_MMU->DirectRef(0xFF1B) = 0xFF;
    m_MMU->DirectRef(0xFF1C) = 0x9F;
    m_MMU->DirectRef(0xFF1E) = 0xBF;
    m_MMU->DirectRef(0xFF20) = 0xFF;
    m_MMU->DirectRef(0xFF21) = 0x00;
    m_MMU->DirectRef(0xFF22) = 0x00;
    m_MMU->DirectRef(0xFF23) = 0xBF;
    m_MMU->DirectRef(0xFF24) = 0x77;
    m_MMU->DirectRef(0xFF25) = 0xF3;
    m_MMU->DirectRef(0xFF26) = 0xF1;
    m_MMU->DirectRef(0xFF40) = 0x91;
    m_MMU->DirectRef(0xFF42) = 0x00;
    m_MMU->DirectRef(0xFF43) = 0x00;
    m_MMU->DirectRef(0xFF45) = 0x00;
    m_MMU->DirectRef(0xFF47) = 0xFC;
    m_MMU->DirectRef(0xFF48) = 0xFF;
    m_MMU->DirectRef(0xFF49) = 0xFF;
    m_MMU->DirectRef(0xFF4A) = 0x00;
    m_MMU->DirectRef(0xFF4B) = 0x00;
    m_MMU->DirectRef(0xFFFF) = 0x00;
}

// ---------- flag helpers ----------

bool CPU::GetFlag(int bit) const {
    return TestBit(AF.lo, bit);
}

void CPU::SetFlag(int bit) {
    AF.lo = BitSet(AF.lo, bit);
}

void CPU::ClearFlag(int bit) {
    AF.lo = BitReset(AF.lo, bit);
}

// ---------- stack ----------

void CPU::PushWord(u16 val) {
    u8 hi = val >> 8;
    u8 lo = val & 0xFF;
    SP.reg--;
    m_MMU->Write(SP.reg, hi);
    SP.reg--;
    m_MMU->Write(SP.reg, lo);
}

u16 CPU::PopWord() {
    u16 lo = m_MMU->Read(SP.reg);
    u16 hi = m_MMU->Read(SP.reg + 1);
    SP.reg += 2;
    return (hi << 8) | lo;
}

// ---------- instruction implementations ----------

void CPU::CPU_8BIT_LOAD(u8& reg) {
    m_Cycles += 8;
    u8 n = m_MMU->Read(PC);
    PC++;
    reg = n;
}

void CPU::CPU_16BIT_LOAD(u16& reg) {
    m_Cycles += 12;
    u16 nn = m_MMU->ReadWord(PC);
    PC += 2;
    reg = nn;
}

void CPU::CPU_REG_LOAD(u8& reg, u8 val, int cycles) {
    m_Cycles += cycles;
    reg = val;
}

void CPU::CPU_REG_LOAD_ROM(u8& reg, u16 addr) {
    m_Cycles += 8;
    reg = m_MMU->Read(addr);
}

void CPU::CPU_16BIT_DEC(u16& reg, int cycles) {
    m_Cycles += cycles;
    reg--;
}

void CPU::CPU_16BIT_INC(u16& reg, int cycles) {
    m_Cycles += cycles;
    reg++;
}

void CPU::CPU_8BIT_ADD(u8& reg, u8 toAdd, int cycles, bool immediate, bool addCarry) {
    m_Cycles += cycles;
    u8 before = reg;
    u8 adding;

    if (immediate) {
        adding = m_MMU->Read(PC);
        PC++;
    } else {
        adding = toAdd;
    }

    if (addCarry && GetFlag(FLAG_C))
        adding++;

    reg += adding;

    AF.lo = 0;
    if (reg == 0) SetFlag(FLAG_Z);
    if (((before & 0xF) + (adding & 0xF)) > 0xF) SetFlag(FLAG_H);
    if ((before + adding) > 0xFF) SetFlag(FLAG_C);
}

void CPU::CPU_8BIT_SUB(u8& reg, u8 subtracting, int cycles, bool immediate, bool subCarry) {
    m_Cycles += cycles;
    u8 before = reg;
    u8 toSub;

    if (immediate) {
        toSub = m_MMU->Read(PC);
        PC++;
    } else {
        toSub = subtracting;
    }

    if (subCarry && GetFlag(FLAG_C))
        toSub++;

    reg -= toSub;

    AF.lo = 0;
    if (reg == 0) SetFlag(FLAG_Z);
    SetFlag(FLAG_N);
    if (before < toSub) SetFlag(FLAG_C);

    s16 htest = (before & 0xF) - (toSub & 0xF);
    if (htest < 0) SetFlag(FLAG_H);
}

void CPU::CPU_8BIT_AND(u8& reg, u8 val, int cycles, bool immediate) {
    m_Cycles += cycles;
    u8 myAnd;

    if (immediate) {
        myAnd = m_MMU->Read(PC);
        PC++;
    } else {
        myAnd = val;
    }

    reg &= myAnd;

    AF.lo = 0;
    if (reg == 0) SetFlag(FLAG_Z);
    SetFlag(FLAG_H);
}

void CPU::CPU_8BIT_OR(u8& reg, u8 val, int cycles, bool immediate) {
    m_Cycles += cycles;
    u8 myOr;

    if (immediate) {
        myOr = m_MMU->Read(PC);
        PC++;
    } else {
        myOr = val;
    }

    reg |= myOr;

    AF.lo = 0;
    if (reg == 0) SetFlag(FLAG_Z);
}

void CPU::CPU_8BIT_XOR(u8& reg, u8 val, int cycles, bool immediate) {
    m_Cycles += cycles;
    u8 myXor;

    if (immediate) {
        myXor = m_MMU->Read(PC);
        PC++;
    } else {
        myXor = val;
    }

    reg ^= myXor;

    AF.lo = 0;
    if (reg == 0) SetFlag(FLAG_Z);
}

void CPU::CPU_8BIT_COMPARE(u8 reg, u8 subtracting, int cycles, bool immediate) {
    m_Cycles += cycles;
    u8 before = reg;
    u8 toSub;

    if (immediate) {
        toSub = m_MMU->Read(PC);
        PC++;
    } else {
        toSub = subtracting;
    }

    reg -= toSub;

    AF.lo = 0;
    if (reg == 0) SetFlag(FLAG_Z);
    SetFlag(FLAG_N);
    if (before < toSub) SetFlag(FLAG_C);

    s16 htest = (before & 0xF) - (toSub & 0xF);
    if (htest < 0) SetFlag(FLAG_H);
}

void CPU::CPU_8BIT_INC(u8& reg, int cycles) {
    m_Cycles += cycles;
    u8 before = reg;
    reg++;

    if (reg == 0) SetFlag(FLAG_Z); else ClearFlag(FLAG_Z);
    ClearFlag(FLAG_N);
    if ((before & 0xF) == 0xF) SetFlag(FLAG_H); else ClearFlag(FLAG_H);
}

void CPU::CPU_8BIT_MEMORY_INC(u16 addr, int cycles) {
    m_Cycles += cycles;
    u8 before = m_MMU->Read(addr);
    m_MMU->Write(addr, before + 1);
    u8 now = before + 1;

    if (now == 0) SetFlag(FLAG_Z); else ClearFlag(FLAG_Z);
    ClearFlag(FLAG_N);
    if ((before & 0xF) == 0xF) SetFlag(FLAG_H); else ClearFlag(FLAG_H);
}

void CPU::CPU_8BIT_DEC(u8& reg, int cycles) {
    m_Cycles += cycles;
    u8 before = reg;
    reg--;

    if (reg == 0) SetFlag(FLAG_Z); else ClearFlag(FLAG_Z);
    SetFlag(FLAG_N);
    if ((before & 0x0F) == 0) SetFlag(FLAG_H); else ClearFlag(FLAG_H);
}

void CPU::CPU_8BIT_MEMORY_DEC(u16 addr, int cycles) {
    m_Cycles += cycles;
    u8 before = m_MMU->Read(addr);
    m_MMU->Write(addr, before - 1);
    u8 now = before - 1;

    if (now == 0) SetFlag(FLAG_Z); else ClearFlag(FLAG_Z);
    SetFlag(FLAG_N);
    if ((before & 0x0F) == 0) SetFlag(FLAG_H); else ClearFlag(FLAG_H);
}

void CPU::CPU_16BIT_ADD(u16& reg, u16 toAdd, int cycles) {
    m_Cycles += cycles;
    u16 before = reg;
    reg += toAdd;

    ClearFlag(FLAG_N);
    if ((before + toAdd) > 0xFFFF) SetFlag(FLAG_C); else ClearFlag(FLAG_C);

    if ((((before >> 8) & 0xF) + ((toAdd >> 8) & 0xF)) > 0xF)
        SetFlag(FLAG_H);
    else
        ClearFlag(FLAG_H);
}

void CPU::CPU_JUMP(bool conditional, int flag, bool condition) {
    m_Cycles += 12;
    u16 nn = m_MMU->ReadWord(PC);
    PC += 2;

    if (!conditional || GetFlag(flag) == condition)
        PC = nn;
}

void CPU::CPU_JUMP_IMMEDIATE(bool conditional, int flag, bool condition) {
    m_Cycles += 8;
    s8 n = static_cast<s8>(m_MMU->Read(PC));
    PC++;

    if (!conditional || GetFlag(flag) == condition)
        PC += n;
}

void CPU::CPU_CALL(bool conditional, int flag, bool condition) {
    m_Cycles += 12;
    u16 nn = m_MMU->ReadWord(PC);
    PC += 2;

    if (!conditional || GetFlag(flag) == condition) {
        PushWord(PC);
        PC = nn;
    }
}

void CPU::CPU_RETURN(bool conditional, int flag, bool condition) {
    m_Cycles += 8;
    if (!conditional || GetFlag(flag) == condition)
        PC = PopWord();
}

void CPU::CPU_RESTART(u8 n) {
    PushWord(PC);
    m_Cycles += 32;
    PC = n;
}

void CPU::CPU_DAA() {
    m_Cycles += 4;

    if (GetFlag(FLAG_N)) {
        if ((AF.hi & 0x0F) > 0x09 || (AF.lo & FLAG_MASK_H)) {
            AF.hi -= 0x06;
            if ((AF.hi & 0xF0) == 0xF0) SetFlag(FLAG_C); else ClearFlag(FLAG_C);
        }
        if ((AF.hi & 0xF0) > 0x90 || GetFlag(FLAG_C))
            AF.hi -= 0x60;
    } else {
        if ((AF.hi & 0x0F) > 9 || (AF.lo & FLAG_MASK_H)) {
            AF.hi += 0x06;
            if ((AF.hi & 0xF0) == 0) SetFlag(FLAG_C); else ClearFlag(FLAG_C);
        }
        if ((AF.hi & 0xF0) > 0x90 || GetFlag(FLAG_C))
            AF.hi += 0x60;
    }

    if (AF.hi == 0) SetFlag(FLAG_Z); else ClearFlag(FLAG_Z);
    ClearFlag(FLAG_H);
}

// ---------- rotate / shift / bit operations ----------

void CPU::CPU_RLC(u8& reg) {
    m_Cycles += 8;
    bool msb = TestBit(reg, 7);
    AF.lo = 0;
    reg <<= 1;
    if (msb) {
        SetFlag(FLAG_C);
        reg = BitSet(reg, 0);
    }
    if (reg == 0) SetFlag(FLAG_Z);
}

void CPU::CPU_RLC_MEM(u16 addr) {
    m_Cycles += 16;
    u8 val = m_MMU->Read(addr);
    bool msb = TestBit(val, 7);
    AF.lo = 0;
    val <<= 1;
    if (msb) {
        SetFlag(FLAG_C);
        val = BitSet(val, 0);
    }
    if (val == 0) SetFlag(FLAG_Z);
    m_MMU->Write(addr, val);
}

void CPU::CPU_RRC(u8& reg) {
    m_Cycles += 8;
    bool lsb = TestBit(reg, 0);
    AF.lo = 0;
    reg >>= 1;
    if (lsb) {
        SetFlag(FLAG_C);
        reg = BitSet(reg, 7);
    }
    if (reg == 0) SetFlag(FLAG_Z);
}

void CPU::CPU_RRC_MEM(u16 addr) {
    m_Cycles += 16;
    u8 val = m_MMU->Read(addr);
    bool lsb = TestBit(val, 0);
    AF.lo = 0;
    val >>= 1;
    if (lsb) {
        SetFlag(FLAG_C);
        val = BitSet(val, 7);
    }
    if (val == 0) SetFlag(FLAG_Z);
    m_MMU->Write(addr, val);
}

void CPU::CPU_RL(u8& reg) {
    m_Cycles += 8;
    bool carry = GetFlag(FLAG_C);
    bool msb = TestBit(reg, 7);
    AF.lo = 0;
    reg <<= 1;
    if (msb) SetFlag(FLAG_C);
    if (carry) reg = BitSet(reg, 0);
    if (reg == 0) SetFlag(FLAG_Z);
}

void CPU::CPU_RL_MEM(u16 addr) {
    m_Cycles += 16;
    u8 val = m_MMU->Read(addr);
    bool carry = GetFlag(FLAG_C);
    bool msb = TestBit(val, 7);
    AF.lo = 0;
    val <<= 1;
    if (msb) SetFlag(FLAG_C);
    if (carry) val = BitSet(val, 0);
    if (val == 0) SetFlag(FLAG_Z);
    m_MMU->Write(addr, val);
}

void CPU::CPU_RR(u8& reg) {
    m_Cycles += 8;
    bool carry = GetFlag(FLAG_C);
    bool lsb = TestBit(reg, 0);
    AF.lo = 0;
    reg >>= 1;
    if (lsb) SetFlag(FLAG_C);
    if (carry) reg = BitSet(reg, 7);
    if (reg == 0) SetFlag(FLAG_Z);
}

void CPU::CPU_RR_MEM(u16 addr) {
    m_Cycles += 16;
    u8 val = m_MMU->Read(addr);
    bool carry = GetFlag(FLAG_C);
    bool lsb = TestBit(val, 0);
    AF.lo = 0;
    val >>= 1;
    if (lsb) SetFlag(FLAG_C);
    if (carry) val = BitSet(val, 7);
    if (val == 0) SetFlag(FLAG_Z);
    m_MMU->Write(addr, val);
}

void CPU::CPU_SLA(u8& reg) {
    m_Cycles += 8;
    bool msb = TestBit(reg, 7);
    reg <<= 1;
    AF.lo = 0;
    if (msb) SetFlag(FLAG_C);
    if (reg == 0) SetFlag(FLAG_Z);
}

void CPU::CPU_SLA_MEM(u16 addr) {
    m_Cycles += 16;
    u8 val = m_MMU->Read(addr);
    bool msb = TestBit(val, 7);
    val <<= 1;
    AF.lo = 0;
    if (msb) SetFlag(FLAG_C);
    if (val == 0) SetFlag(FLAG_Z);
    m_MMU->Write(addr, val);
}

void CPU::CPU_SRA(u8& reg) {
    m_Cycles += 8;
    bool lsb = TestBit(reg, 0);
    bool msb = TestBit(reg, 7);
    AF.lo = 0;
    reg >>= 1;
    if (msb) reg = BitSet(reg, 7);
    if (lsb) SetFlag(FLAG_C);
    if (reg == 0) SetFlag(FLAG_Z);
}

void CPU::CPU_SRA_MEM(u16 addr) {
    m_Cycles += 16;
    u8 val = m_MMU->Read(addr);
    bool lsb = TestBit(val, 0);
    bool msb = TestBit(val, 7);
    AF.lo = 0;
    val >>= 1;
    if (msb) val = BitSet(val, 7);
    if (lsb) SetFlag(FLAG_C);
    if (val == 0) SetFlag(FLAG_Z);
    m_MMU->Write(addr, val);
}

void CPU::CPU_SRL(u8& reg) {
    m_Cycles += 8;
    bool lsb = TestBit(reg, 0);
    AF.lo = 0;
    reg >>= 1;
    if (lsb) SetFlag(FLAG_C);
    if (reg == 0) SetFlag(FLAG_Z);
}

void CPU::CPU_SRL_MEM(u16 addr) {
    m_Cycles += 16;
    u8 val = m_MMU->Read(addr);
    bool lsb = TestBit(val, 0);
    AF.lo = 0;
    val >>= 1;
    if (lsb) SetFlag(FLAG_C);
    if (val == 0) SetFlag(FLAG_Z);
    m_MMU->Write(addr, val);
}

void CPU::CPU_SWAP(u8& reg) {
    m_Cycles += 8;
    AF.lo = 0;
    reg = ((reg & 0xF0) >> 4) | ((reg & 0x0F) << 4);
    if (reg == 0) SetFlag(FLAG_Z);
}

void CPU::CPU_SWAP_MEM(u16 addr) {
    m_Cycles += 16;
    u8 val = m_MMU->Read(addr);
    AF.lo = 0;
    val = ((val & 0xF0) >> 4) | ((val & 0x0F) << 4);
    if (val == 0) SetFlag(FLAG_Z);
    m_MMU->Write(addr, val);
}

void CPU::CPU_TEST_BIT(u8 reg, int bit, int cycles) {
    if (TestBit(reg, bit)) ClearFlag(FLAG_Z); else SetFlag(FLAG_Z);
    ClearFlag(FLAG_N);
    SetFlag(FLAG_H);
    m_Cycles += cycles;
}

void CPU::CPU_RESET_BIT(u8& reg, int bit) {
    reg = BitReset(reg, bit);
    m_Cycles += 8;
}

void CPU::CPU_RESET_BIT_MEM(u16 addr, int bit) {
    u8 val = m_MMU->Read(addr);
    val = BitReset(val, bit);
    m_MMU->Write(addr, val);
    m_Cycles += 16;
}

void CPU::CPU_SET_BIT(u8& reg, int bit) {
    reg = BitSet(reg, bit);
    m_Cycles += 8;
}

void CPU::CPU_SET_BIT_MEM(u16 addr, int bit) {
    u8 val = m_MMU->Read(addr);
    val = BitSet(val, bit);
    m_MMU->Write(addr, val);
    m_Cycles += 16;
}

// ---------- joypad ----------

u8 CPU::GetJoypadState() const {
    u8 res = m_MMU->DirectRef(0xFF00);
    res ^= 0xFF;

    if (!TestBit(res, 4)) {
        u8 top = (m_JoypadState >> 4) | 0xF0;
        res &= top;
    } else if (!TestBit(res, 5)) {
        u8 bot = (m_JoypadState & 0xF) | 0xF0;
        res &= bot;
    }
    return res;
}

void CPU::KeyPressed(int key) {
    bool previouslyUnset = !TestBit(m_JoypadState, key);
    m_JoypadState = BitReset(m_JoypadState, key);

    bool button = (key > 3);
    u8 keyReq = m_MMU->DirectRef(0xFF00);
    bool requestInt = false;

    if (button && !TestBit(keyReq, 5))
        requestInt = true;
    else if (!button && !TestBit(keyReq, 4))
        requestInt = true;

    if (requestInt && !previouslyUnset)
        RequestInterrupt(4);
}

void CPU::KeyReleased(int key) {
    m_JoypadState = BitSet(m_JoypadState, key);
}

// ---------- interrupts ----------

void CPU::RequestInterrupt(int bit) {
    u8 flags = m_MMU->Read(0xFF0F);
    flags = BitSet(flags, bit);
    m_MMU->Write(0xFF0F, flags);
}

void CPU::ServiceInterrupt(int num) {
    PushWord(PC);
    m_Halted = false;

    switch (num) {
        case 0: PC = 0x40; break; // VBlank
        case 1: PC = 0x48; break; // LCD STAT
        case 2: PC = 0x50; break; // Timer
        case 4: PC = 0x60; break; // Joypad
        default: break;
    }

    m_EnableInterrupts = false;
    u8 flags = m_MMU->Read(0xFF0F);
    flags = BitReset(flags, num);
    m_MMU->Write(0xFF0F, flags);
}

void CPU::DoInterrupts() {
    if (!m_EnableInterrupts) return;

    u8 reqFlags = m_MMU->Read(0xFF0F);
    if (reqFlags == 0) return;

    for (int bit = 0; bit < 8; bit++) {
        if (TestBit(reqFlags, bit)) {
            u8 enableReg = m_MMU->Read(0xFFFF);
            if (TestBit(enableReg, bit)) {
                ServiceInterrupt(bit);
                return;
            }
        }
    }
}

// ---------- timers ----------

void CPU::UpdateTimers(int cycles) {
    u8 timerCtrl = m_MMU->DirectRef(0xFF07);

    m_DividerCounter += cycles;
    if (m_DividerCounter >= 256) {
        m_DividerCounter = 0;
        m_MMU->DirectRef(0xFF04)++;
    }

    if (TestBit(timerCtrl, 2)) {
        m_TimerCounter += cycles;

        int speed = m_CurrentClockSpeed;
        switch (timerCtrl & 0x03) {
            case 0: speed = 1024; break;
            case 1: speed = 16;   break;
            case 2: speed = 64;   break;
            case 3: speed = 256;  break;
        }
        m_CurrentClockSpeed = speed;

        if (m_TimerCounter >= m_CurrentClockSpeed) {
            m_TimerCounter = 0;
            if (m_MMU->DirectRef(0xFF05) == 0xFF) {
                m_MMU->DirectRef(0xFF05) = m_MMU->DirectRef(0xFF06);
                RequestInterrupt(2);
            }
            m_MMU->DirectRef(0xFF05)++;
        }
    }
}

// ---------- main execute ----------

u8 CPU::ExecuteNextOpcode() {
    u8 opcode = m_MMU->Read(PC);

    if (!m_Halted) {
        PC++;
        ExecuteOpcode(opcode);
    } else {
        m_Cycles += 4;
    }

    // pending interrupt disable (takes effect after next instruction)
    if (m_PendingInterruptDisabled) {
        if (m_MMU->Read(PC - 1) != 0xF3) {
            m_PendingInterruptDisabled = false;
            m_EnableInterrupts = false;
        }
    }

    if (m_PendingInterruptEnabled) {
        if (m_MMU->Read(PC - 1) != 0xFB) {
            m_PendingInterruptEnabled = false;
            m_EnableInterrupts = true;
        }
    }

    return opcode;
}
