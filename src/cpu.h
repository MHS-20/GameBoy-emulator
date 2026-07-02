#pragma once

#include "common.h"

class MMU;

// Flags
#define FLAG_Z 7
#define FLAG_N 6
#define FLAG_H 5
#define FLAG_C 4

#define FLAG_MASK_Z (1 << FLAG_Z)
#define FLAG_MASK_N (1 << FLAG_N)
#define FLAG_MASK_H (1 << FLAG_H)
#define FLAG_MASK_C (1 << FLAG_C)

class CPU {
public:
    CPU(MMU* mmu);
    void Reset();

    u8  ExecuteNextOpcode();
    void UpdateTimers(int cycles);

    void KeyPressed(int key);
    void KeyReleased(int key);
    void RequestInterrupt(int bit);

    // registers
    union Register {
        u16 reg;
        struct { u8 lo; u8 hi; };
    };

    Register AF, BC, DE, HL;
    Register SP;
    u16 PC;
    int  m_Cycles;

    bool m_EnableInterrupts;
    bool m_PendingInterruptDisabled;
    bool m_PendingInterruptEnabled;
    bool m_Halted;

    void PushWord(u16 val);
    u16  PopWord();

    void DoInterrupts();

    u8  GetJoypadState() const;

private:
    MMU* m_MMU;

    // flags helpers
    bool GetFlag(int bit) const;
    void SetFlag(int bit);
    void ClearFlag(int bit);

    void ServiceInterrupt(int num);

    void ExecuteOpcode(u8 opcode);
    void ExecuteExtendedOpcode();

    // ----- instruction implementations -----
    void CPU_8BIT_LOAD(u8& reg);
    void CPU_16BIT_LOAD(u16& reg);
    void CPU_REG_LOAD(u8& reg, u8 val, int cycles);
    void CPU_REG_LOAD_ROM(u8& reg, u16 addr);
    void CPU_8BIT_ADD(u8& reg, u8 toAdd, int cycles, bool immediate, bool addCarry);
    void CPU_8BIT_SUB(u8& reg, u8 toSub, int cycles, bool immediate, bool subCarry);
    void CPU_8BIT_AND(u8& reg, u8 val, int cycles, bool immediate);
    void CPU_8BIT_OR(u8& reg, u8 val, int cycles, bool immediate);
    void CPU_8BIT_XOR(u8& reg, u8 val, int cycles, bool immediate);
    void CPU_8BIT_COMPARE(u8 reg, u8 val, int cycles, bool immediate);
    void CPU_8BIT_INC(u8& reg, int cycles);
    void CPU_8BIT_MEMORY_INC(u16 addr, int cycles);
    void CPU_8BIT_DEC(u8& reg, int cycles);
    void CPU_8BIT_MEMORY_DEC(u16 addr, int cycles);
    void CPU_16BIT_INC(u16& reg, int cycles);
    void CPU_16BIT_DEC(u16& reg, int cycles);
    void CPU_16BIT_ADD(u16& reg, u16 toAdd, int cycles);
    void CPU_JUMP(bool conditional, int flag, bool condition);
    void CPU_JUMP_IMMEDIATE(bool conditional, int flag, bool condition);
    void CPU_CALL(bool conditional, int flag, bool condition);
    void CPU_RETURN(bool conditional, int flag, bool condition);
    void CPU_RESTART(u8 n);
    void CPU_DAA();

    // rotate / shift / bit
    void CPU_RLC(u8& reg);
    void CPU_RLC_MEM(u16 addr);
    void CPU_RRC(u8& reg);
    void CPU_RRC_MEM(u16 addr);
    void CPU_RL(u8& reg);
    void CPU_RL_MEM(u16 addr);
    void CPU_RR(u8& reg);
    void CPU_RR_MEM(u16 addr);
    void CPU_SLA(u8& reg);
    void CPU_SLA_MEM(u16 addr);
    void CPU_SRA(u8& reg);
    void CPU_SRA_MEM(u16 addr);
    void CPU_SRL(u8& reg);
    void CPU_SRL_MEM(u16 addr);
    void CPU_SWAP(u8& reg);
    void CPU_SWAP_MEM(u16 addr);
    void CPU_TEST_BIT(u8 reg, int bit, int cycles);
    void CPU_RESET_BIT(u8& reg, int bit);
    void CPU_RESET_BIT_MEM(u16 addr, int bit);
    void CPU_SET_BIT(u8& reg, int bit);
    void CPU_SET_BIT_MEM(u16 addr, int bit);

    // joypad
    u8  m_JoypadState;

    // timer state
    int m_DividerCounter;
    int m_TimerCounter;
    int m_CurrentClockSpeed;
    u8  GetTimerControl() const;
    void SetTimerControl(u8 val);
};
