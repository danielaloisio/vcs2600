#pragma once
#include <cstdint>

// Every bus access takes exactly one CPU cycle.
struct Bus {
    virtual ~Bus() = default;
    virtual std::uint8_t read(std::uint16_t addr) = 0;
    virtual void write(std::uint16_t addr, std::uint8_t value) = 0;
};

// NMOS 6502 (the console's 6507 is the same chip with fewer pins),
// including the undocumented opcodes that several games use.
struct CpuRegs {
    std::uint8_t a = 0, x = 0, y = 0, s = 0xFD;
    std::uint16_t pc = 0;
    bool c = false, z = false, i = true, d = false, v = false, n = false;
    bool jammed = false;
};

class Cpu {
public:
    explicit Cpu(Bus& bus) : bus_(bus) {}
    void reset();
    void step();
    CpuRegs r;

    void adc(std::uint8_t v);
    void sbc(std::uint8_t v);

private:
    using u8 = std::uint8_t;
    using u16 = std::uint16_t;
    Bus& bus_;
    u16 base_ = 0;       // address before indexing
    bool cross_ = false; // indexing crossed a page

    u8 rd(u16 a) { return bus_.read(a); }
    void wr(u16 a, u8 v) { bus_.write(a, v); }
    u8 fetch() { return rd(r.pc++); }
    u16 fetch16() { u8 l = fetch(); u8 h = fetch(); return u16(l | h << 8); }
    void push(u8 v) { wr(u16(0x100 | r.s), v); r.s--; }
    u8 pop() { r.s++; return rd(u16(0x100 | r.s)); }
    u8 nz(int v) { u8 b = u8(v); r.z = b == 0; r.n = (b & 0x80) != 0; return b; }
    u8 flags() const;
    void setFlags(u8 p);
    void branch(bool take);
    void cmp(u8 reg, u8 v) { r.c = reg >= v; nz(reg - v); }
    u16 indexed(u16 b, u8 i, bool always);
    u8 asl(u8 v) { r.c = v >> 7; return nz(v << 1); }
    u8 lsr(u8 v) { r.c = v & 1; return nz(v >> 1); }
    u8 rol(u8 v) { bool c = r.c; r.c = v >> 7; return nz(v << 1 | int(c)); }
    u8 ror(u8 v) { bool c = r.c; r.c = v & 1; return nz(v >> 1 | int(c) << 7); }
    void arr(u8 v);
};
