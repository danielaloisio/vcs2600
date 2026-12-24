#include "cpu.hpp"

namespace {
enum class Op : std::uint8_t {
    ADC, AHX, ALR, ANC, AND, ARR, ASL, AXS, BCC, BCS, BEQ, BIT, BMI, BNE, BPL, BRK, BVC, BVS,
    CLC, CLD, CLI, CLV, CMP, CPX, CPY, DCP, DEC, DEX, DEY, EOR, INC, INX, INY, ISC, JMP, JSR,
    KIL, LAS, LAX, LDA, LDX, LDY, LSR, LXA, NOP, ORA, PHA, PHP, PLA, PLP, RLA, ROL, ROR, RRA,
    RTI, RTS, SAX, SBC, SEC, SED, SEI, SHX, SHY, SLO, SRE, STA, STX, STY, TAS, TAX, TAY, TSX,
    TXA, TXS, TYA, XAA
};
enum class Mode : std::uint8_t { imp, acc, imm, zp, zpx, zpy, abs, abx, aby, ind, izx, izy, rel };
enum class Kind { Read, Write, Modify };
struct Entry { Op op; Mode mode; };
constexpr Entry kOps[256] = {
#include "opcodes.inc"
};

Kind kindOf(Op o) {
    switch (o) {
    case Op::STA: case Op::STX: case Op::STY: case Op::SAX:
    case Op::AHX: case Op::SHX: case Op::SHY: case Op::TAS:
        return Kind::Write;
    case Op::ASL: case Op::LSR: case Op::ROL: case Op::ROR: case Op::INC: case Op::DEC:
    case Op::SLO: case Op::RLA: case Op::SRE: case Op::RRA: case Op::DCP: case Op::ISC:
        return Kind::Modify;
    default:
        return Kind::Read;
    }
}
} // namespace

std::uint8_t Cpu::flags() const {
    return u8(r.n << 7 | r.v << 6 | 0x30 | r.d << 3 | r.i << 2 | r.z << 1 | int(r.c));
}

void Cpu::setFlags(u8 p) {
    r.n = p & 0x80; r.v = p & 0x40; r.d = p & 8; r.i = p & 4; r.z = p & 2; r.c = p & 1;
}

void Cpu::reset() {
    r.s = 0xFD; r.i = true; r.d = false; r.jammed = false;
    u8 l = rd(0xFFFC);
    r.pc = u16(l | rd(0xFFFD) << 8);
}

void Cpu::branch(bool take) {
    auto off = std::int8_t(fetch());
    if (!take) return;
    rd(r.pc);
    u16 dest = u16(r.pc + off);
    if ((dest ^ r.pc) & 0xFF00) rd(u16((r.pc & 0xFF00) | (dest & 0xFF)));
    r.pc = dest;
}

std::uint16_t Cpu::indexed(u16 b, u8 i, bool always) {
    u16 e = u16(b + i);
    base_ = b;
    cross_ = ((b ^ e) & 0xFF00) != 0;
    if (always || cross_) rd(u16((b & 0xFF00) | (e & 0xFF)));
    return e;
}

void Cpu::adc(u8 v) {
    int a = r.a, c = r.c;
    int sum = a + v + c;
    if (!r.d) {
        r.v = (~(a ^ v) & (a ^ sum) & 0x80) != 0;
        r.c = sum > 0xFF;
        r.a = nz(sum);
        return;
    }
    r.z = (sum & 0xFF) == 0;
    int lo = (a & 15) + (v & 15) + c;
    if (lo > 9) lo = ((lo + 6) & 15) + 16;
    int res = (a & 0xF0) + (v & 0xF0) + lo;
    r.n = (res & 0x80) != 0;
    r.v = (~(a ^ v) & (a ^ res) & 0x80) != 0;
    if (res >= 0xA0) res += 0x60;
    r.c = res > 0xFF;
    r.a = u8(res);
}

void Cpu::sbc(u8 v) {
    int a = r.a, borrow = r.c ? 0 : 1;
    int res = a - v - borrow;
    r.v = ((a ^ v) & (a ^ res) & 0x80) != 0;
    r.c = res >= 0;
    nz(res);
    if (!r.d) { r.a = u8(res); return; }
    int lo = (a & 15) - (v & 15) - borrow;
    if (lo < 0) lo = ((lo - 6) & 15) - 16;
    int q = (a & 0xF0) - (v & 0xF0) + lo;
    if (q < 0) q -= 0x60;
    r.a = u8(q);
}

void Cpu::arr(u8 v) {
    int t = r.a & v;
    int res = t >> 1 | int(r.c) << 7;
    nz(res);
    r.v = ((res >> 6 ^ res >> 5) & 1) != 0;
    if (r.d) {
        if ((t & 15) + (t & 1) > 5) res = (res & 0xF0) | ((res + 6) & 15);
        r.c = (t & 0xF0) + (t & 0x10) > 0x50;
        if (r.c) res += 0x60;
    } else {
        r.c = (res >> 6) & 1;
    }
    r.a = u8(res);
}

void Cpu::step() {
    if (r.jammed) { rd(0xFFFF); return; }
    const Entry e = kOps[fetch()];
    const Kind kind = kindOf(e.op);

    // Instructions with their own cycle sequence
    switch (e.op) {
    case Op::BPL: branch(!r.n); return;
    case Op::BMI: branch(r.n); return;
    case Op::BVC: branch(!r.v); return;
    case Op::BVS: branch(r.v); return;
    case Op::BCC: branch(!r.c); return;
    case Op::BCS: branch(r.c); return;
    case Op::BNE: branch(!r.z); return;
    case Op::BEQ: branch(r.z); return;
    case Op::KIL: r.jammed = true; return;
    case Op::JMP: {
        u16 p = fetch16();
        if (e.mode == Mode::ind) { // 6502 page-wrap bug preserved
            u8 l = rd(p);
            p = u16(l | rd(u16((p & 0xFF00) | ((p + 1) & 0xFF))) << 8);
        }
        r.pc = p;
        return;
    }
    case Op::JSR: {
        u8 l = fetch();
        rd(u16(0x100 | r.s));
        push(u8(r.pc >> 8)); push(u8(r.pc));
        r.pc = u16(l | rd(r.pc) << 8);
        return;
    }
    case Op::RTS: {
        rd(r.pc); rd(u16(0x100 | r.s));
        u8 l = pop();
        r.pc = u16(l | pop() << 8);
        rd(r.pc); r.pc++;
        return;
    }
    case Op::RTI: {
        rd(r.pc); rd(u16(0x100 | r.s));
        setFlags(pop());
        u8 l = pop();
        r.pc = u16(l | pop() << 8);
        return;
    }
    case Op::BRK: {
        fetch();
        push(u8(r.pc >> 8)); push(u8(r.pc)); push(flags());
        r.i = true;
        u8 l = rd(0xFFFE);
        r.pc = u16(l | rd(0xFFFF) << 8);
        return;
    }
    case Op::PHA: rd(r.pc); push(r.a); return;
    case Op::PHP: rd(r.pc); push(flags()); return;
    case Op::PLA: rd(r.pc); rd(u16(0x100 | r.s)); r.a = nz(pop()); return;
    case Op::PLP: rd(r.pc); rd(u16(0x100 | r.s)); setFlags(pop()); return;
    default: break;
    }

    // Effective address
    u16 ea = 0;
    const bool slow = kind != Kind::Read;
    switch (e.mode) {
    case Mode::imp: case Mode::acc: rd(r.pc); break;
    case Mode::imm: ea = r.pc++; break;
    case Mode::zp: ea = fetch(); break;
    case Mode::zpx: ea = fetch(); rd(ea); ea = u8(ea + r.x); break;
    case Mode::zpy: ea = fetch(); rd(ea); ea = u8(ea + r.y); break;
    case Mode::abs: ea = fetch16(); break;
    case Mode::abx: ea = indexed(fetch16(), r.x, slow); break;
    case Mode::aby: ea = indexed(fetch16(), r.y, slow); break;
    case Mode::izx: {
        u8 p = fetch(); rd(p); p = u8(p + r.x);
        u8 l = rd(p); ea = u16(l | rd(u8(p + 1)) << 8);
        break;
    }
    case Mode::izy: {
        u8 p = fetch(); u8 l = rd(p);
        u16 b = u16(l | rd(u8(p + 1)) << 8);
        ea = indexed(b, r.y, slow);
        break;
    }
    default: break;
    }

    if (e.mode == Mode::imp) {
        switch (e.op) {
        case Op::CLC: r.c = false; break;
        case Op::SEC: r.c = true; break;
        case Op::CLI: r.i = false; break;
        case Op::SEI: r.i = true; break;
        case Op::CLV: r.v = false; break;
        case Op::CLD: r.d = false; break;
        case Op::SED: r.d = true; break;
        case Op::TAX: r.x = nz(r.a); break;
        case Op::TAY: r.y = nz(r.a); break;
        case Op::TXA: r.a = nz(r.x); break;
        case Op::TYA: r.a = nz(r.y); break;
        case Op::TSX: r.x = nz(r.s); break;
        case Op::TXS: r.s = r.x; break;
        case Op::INX: r.x = nz(r.x + 1); break;
        case Op::INY: r.y = nz(r.y + 1); break;
        case Op::DEX: r.x = nz(r.x - 1); break;
        case Op::DEY: r.y = nz(r.y - 1); break;
        default: break; // NOP
        }
        return;
    }

    if (kind == Kind::Write) {
        u8 v = 0;
        auto high = [&](u8 x) { // unstable writes (SHX, SHY...)
            u8 res = u8(x & ((base_ >> 8) + 1));
            if (cross_) ea = u16(res << 8 | (ea & 0xFF));
            return res;
        };
        switch (e.op) {
        case Op::STA: v = r.a; break;
        case Op::STX: v = r.x; break;
        case Op::STY: v = r.y; break;
        case Op::SAX: v = r.a & r.x; break;
        case Op::AHX: v = high(r.a & r.x); break;
        case Op::SHX: v = high(r.x); break;
        case Op::SHY: v = high(r.y); break;
        default: r.s = r.a & r.x; v = high(r.s); break; // TAS
        }
        wr(ea, v);
        return;
    }

    if (kind == Kind::Modify) {
        const bool acc = e.mode == Mode::acc;
        u8 v = acc ? r.a : rd(ea);
        if (!acc) wr(ea, v);
        switch (e.op) {
        case Op::ASL: v = asl(v); break;
        case Op::LSR: v = lsr(v); break;
        case Op::ROL: v = rol(v); break;
        case Op::ROR: v = ror(v); break;
        case Op::INC: v = nz(v + 1); break;
        case Op::DEC: v = nz(v - 1); break;
        case Op::SLO: v = asl(v); r.a = nz(r.a | v); break;
        case Op::RLA: v = rol(v); r.a = nz(r.a & v); break;
        case Op::SRE: v = lsr(v); r.a = nz(r.a ^ v); break;
        case Op::RRA: v = ror(v); adc(v); break;
        case Op::DCP: v--; cmp(r.a, v); break;
        default: v++; sbc(v); break; // ISC
        }
        if (acc) r.a = v; else wr(ea, v);
        return;
    }

    const u8 v = rd(ea);
    switch (e.op) {
    case Op::LDA: r.a = nz(v); break;
    case Op::LDX: r.x = nz(v); break;
    case Op::LDY: r.y = nz(v); break;
    case Op::LAX: r.a = r.x = nz(v); break;
    case Op::ORA: r.a = nz(r.a | v); break;
    case Op::AND: r.a = nz(r.a & v); break;
    case Op::EOR: r.a = nz(r.a ^ v); break;
    case Op::ADC: adc(v); break;
    case Op::SBC: sbc(v); break;
    case Op::CMP: cmp(r.a, v); break;
    case Op::CPX: cmp(r.x, v); break;
    case Op::CPY: cmp(r.y, v); break;
    case Op::BIT: r.z = (r.a & v) == 0; r.n = v & 0x80; r.v = v & 0x40; break;
    case Op::ANC: r.a = nz(r.a & v); r.c = r.n; break;
    case Op::ALR: r.a = lsr(r.a & v); break;
    case Op::ARR: arr(v); break;
    case Op::XAA: r.a = nz((r.a | 0xEE) & r.x & v); break;
    case Op::LXA: r.a = r.x = nz((r.a | 0xEE) & v); break;
    case Op::LAS: r.a = r.x = r.s = nz(v & r.s); break;
    case Op::AXS: { int t = (r.a & r.x) - v; r.c = t >= 0; r.x = nz(t); break; }
    default: break; // NOP with operand
    }
}
