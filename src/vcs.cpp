#include "vcs.hpp"
#include <cstring>
#include <random>

namespace {
// For each NUSIZ mode and distance from the object's start: which bit to draw (-1 = none).
// Modes 8..15 repeat 0..7 without the main copy.
struct Tables {
    std::int8_t player[16][160];
    bool missile[4][8][160];
    Tables() {
        std::memset(player, -1, sizeof player);
        std::memset(missile, 0, sizeof missile);
        const std::vector<int> copies[8] = {{0}, {0, 16}, {0, 32}, {0, 16, 32}, {0, 64}, {0}, {0, 32, 64}, {0}};
        for (int n = 0; n < 8; n++) {
            const int w = n == 5 ? 2 : n == 7 ? 4 : 1;
            for (int off : copies[n]) {
                for (int i = 0; i < 8 * w; i++) {
                    const int d = off + i + (w > 1 ? 1 : 0);
                    const auto bit = std::int8_t(7 - i / w);
                    player[n][d] = bit;
                    if (off) player[n + 8][d] = bit;
                }
                for (int size = 0; size < 4; size++)
                    for (int i = 0; i < 1 << size; i++) missile[size][n][off + i] = true;
            }
        }
    }
};
const Tables kTab;
inline int dist(int x, int pos) { int d = x - pos; return d < 0 ? d + 160 : d; }
} // namespace

int AudioChannel::clock() {
    const bool enable = div == freq;
    div = (enable || div == 31) ? 0 : div + 1;
    if (enable) {
        const int c = control, n = noise, p = pulse;
        const bool n0 = n & 1;
        bool hold = false, nf, pf;
        if ((c & 3) == 2) hold = (n & 0x1E) != 2;
        else if ((c & 3) == 3) hold = !n0;
        if ((c & 3) == 0) nf = ((p ^ n) & 1) || !(n || p != 10) || !(c & 12);
        else nf = ((n >> 2 ^ n) & 1) || n == 0;
        switch (c >> 2) {
        case 0: pf = ((p >> 1 ^ p) & 1) && p != 10 && (c & 3); break;
        case 1: pf = !(p & 8); break;
        case 2: pf = !n0; break;
        default: pf = !((p & 2) || !(p & 14)); break;
        }
        noise = n >> 1 | (nf ? 16 : 0);
        if (!hold) pulse = (~(p >> 1) & 7) | (pf ? 8 : 0);
    }
    return (pulse & 1) * volume;
}

Vcs::Vcs(std::vector<std::uint8_t> rom) : cart(std::move(rom)), cpu(*this) { power(); }

void Vcs::power(bool randomRam) {
    cart.reset();
    s = State{};
    if (randomRam) {
        std::random_device rnd;
        for (auto& b : s.ram) b = std::uint8_t(rnd());
    }
    audioOut.clear();
    cpu.reset();
}

void Vcs::runFrame() {
    frameDone_ = false;
    for (int guard = 0; guard < 40000 && !frameDone_; guard++) cpu.step();
}

void Vcs::endFrame() {
    lines = s.line;
    frame = s.fb;
    s.fb.fill(0);
    s.line = 0;
    frameDone_ = true;
}

void Vcs::clock() {
    if (s.h >= 68) pixel(s.h - 68);
    if ((s.h == 37 || s.h == 149) && audioOut.size() < 8000) {
        const int a = s.audio[0].clock(), b = s.audio[1].clock();
        audioOut.push_back(float(a + b) / 30.0f);
    }
    if (++s.h == 228) {
        s.h = 0;
        s.comb = s.wsync = false;
        if (++s.line >= kMaxLines) endFrame();
    }
}

void Vcs::tick() {
    clock(); clock(); clock();
    s.cycles++;
    if (s.timerWrapped || --s.timerSub <= 0) {
        s.timer--;
        if (!s.timerWrapped) s.timerSub = s.timerStep;
        if (s.timer < 0) { s.timer = 255; s.timerWrapped = true; s.timerFlags = 0xC0; }
    }
}

void Vcs::pixel(int x) {
    if ((x & 3) == 0) {
        int i = x >> 2;
        if (i >= 20) i = s.ctrlpf & 1 ? 39 - i : i - 20;
        s.pfBit = (i < 4 ? s.pf[0] >> (4 + i) : i < 12 ? s.pf[1] >> (11 - i) : s.pf[2] >> (i - 12)) & 1;
    }
    enum { P0 = 1, P1 = 2, M0 = 4, M1 = 8, BL = 16, PF = 32 };
    int m = s.pfBit ? PF : 0;
    for (int p = 0; p < 2; p++) {
        int mode = s.nusiz[p] & 7;
        if (s.suppress[p]) { s.suppress[p]--; mode += 8; }
        const int g = s.vdel[p] ? s.oldGrp[p] : s.grp[p];
        if (g) {
            const int b = kTab.player[mode][dist(x, s.pos[p])];
            if (b >= 0 && (g >> (s.reflect[p] ? 7 - b : b) & 1)) m |= P0 << p;
        }
        if (s.enam[p] && !s.resmp[p] &&
            kTab.missile[s.nusiz[p] >> 4 & 3][s.nusiz[p] & 7][dist(x, s.pos[2 + p])]) m |= M0 << p;
    }
    if ((s.vdel[2] ? s.oldBall : s.ball) && dist(x, s.pos[4]) < 1 << (s.ctrlpf >> 4 & 3)) m |= BL;

    if (m & (m - 1)) { // two or more objects on the same pixel
        auto hit = [&](int reg, int a7, int b7, int a6, int b6) {
            if ((m & a7) && (m & b7)) s.collision[reg] |= 0x80;
            if ((m & a6) && (m & b6)) s.collision[reg] |= 0x40;
        };
        hit(0, M0, P1, M0, P0); hit(1, M1, P0, M1, P1);
        hit(2, P0, PF, P0, BL); hit(3, P1, PF, P1, BL);
        hit(4, M0, PF, M0, BL); hit(5, M1, PF, M1, BL);
        if ((m & BL) && (m & PF)) s.collision[6] |= 0x80;
        hit(7, P0, P1, M0, M1);
    }

    std::uint8_t out = 0;
    if (!(s.vblank & 2) && !(s.comb && x < 8)) {
        out = s.color[3];
        const bool score = (s.ctrlpf & 6) == 2 && (m & PF) && !(m & BL);
        if ((s.ctrlpf & 4) && (m & (PF | BL))) out = s.color[2];
        else if (m & (P0 | M0)) out = s.color[0];
        else if (m & (P1 | M1)) out = s.color[1];
        else if (m & (PF | BL)) out = score ? s.color[x < 80 ? 0 : 1] : s.color[2];
    }
    s.fb[s.line * kWidth + x] = out;
}

std::uint8_t Vcs::read(std::uint16_t a) {
    a &= 0x1FFF;
    do tick(); while (s.wsync); // WSYNC halts the CPU until the end of the line
    std::uint8_t v;
    if (a & 0x1000) v = cart.read(a);
    else if (!(a & 0x80)) v = std::uint8_t(tiaRead(a & 15) | (s.bus & 0x3F));
    else if (!(a & 0x200)) v = s.ram[a & 0x7F];
    else v = riotRead(a);
    cart.snoop(a, v, false);
    return s.bus = v;
}

void Vcs::write(std::uint16_t a, std::uint8_t v) {
    a &= 0x1FFF;
    tick();
    s.bus = v;
    if (a & 0x1000) cart.write(a, v);
    else if (!(a & 0x80)) tiaWrite(a & 0x3F, v);
    else if (!(a & 0x200)) s.ram[a & 0x7F] = v;
    else riotWrite(a, v);
    cart.snoop(a, v, true);
}

std::uint8_t Vcs::tiaRead(int reg) {
    if (reg < 8) return s.collision[reg] & 0xC0;
    if (reg < 12) {
        if (s.vblank & 0x80 || !input.paddleMode) return 0;
        const double p = reg == 8 ? input.paddle : 1.0;
        return double(s.cycles - s.paddleDump) > p * 28000 + 300 ? 0x80 : 0;
    }
    if (reg < 14) {
        const int i = reg - 12;
        const std::uint8_t v = !input.paddleMode && input.fire[i] ? 0 : 0x80;
        return s.vblank & 0x40 ? s.latch[i] &= v : v;
    }
    return 0;
}

void Vcs::tiaWrite(int reg, std::uint8_t v) {
    switch (reg) {
    case 0x00: if ((s.vsync & 2) && !(v & 2)) endFrame(); s.vsync = v; break;
    case 0x01:
        if ((s.vblank & 0x80) && !(v & 0x80)) s.paddleDump = s.cycles;
        if (!(v & 0x40)) s.latch[0] = s.latch[1] = 0x80;
        s.vblank = v;
        break;
    case 0x02: if (s.h != 0) s.wsync = true; break;
    case 0x03: s.h = 0; break;
    case 0x04: case 0x05: s.nusiz[reg - 0x04] = v; break;
    case 0x06: case 0x07: case 0x08: case 0x09: s.color[reg - 0x06] = v; break;
    case 0x0A: s.ctrlpf = v; break;
    case 0x0B: case 0x0C: s.reflect[reg - 0x0B] = v & 8; break;
    case 0x0D: case 0x0E: case 0x0F: s.pf[reg - 0x0D] = v; break;
    case 0x10: case 0x11: s.pos[reg - 0x10] = strobePos(5); s.suppress[reg - 0x10] = 155; break;
    case 0x12: case 0x13: case 0x14: s.pos[reg - 0x10] = strobePos(4); break;
    case 0x15: case 0x16: s.audio[reg - 0x15].control = v & 15; break;
    case 0x17: case 0x18: s.audio[reg - 0x17].freq = v & 31; break;
    case 0x19: case 0x1A: s.audio[reg - 0x19].volume = v & 15; break;
    case 0x1B: s.grp[0] = v; s.oldGrp[1] = s.grp[1]; break;
    case 0x1C: s.grp[1] = v; s.oldGrp[0] = s.grp[0]; s.oldBall = s.ball; break;
    case 0x1D: case 0x1E: s.enam[reg - 0x1D] = v & 2; break;
    case 0x1F: s.ball = v & 2; break;
    case 0x20: case 0x21: case 0x22: case 0x23: case 0x24: { // signed nibble
        const int nib = v >> 4;
        s.motion[reg - 0x20] = nib > 7 ? nib - 16 : nib;
        break;
    }
    case 0x25: case 0x26: case 0x27: s.vdel[reg - 0x25] = v & 1; break;
    case 0x28: case 0x29: {
        const int i = reg - 0x28;
        if (s.resmp[i] && !(v & 2)) {
            const int n = s.nusiz[i] & 7;
            s.pos[2 + i] = (s.pos[i] + (n == 5 ? 8 : n == 7 ? 16 : 4)) % 160;
        }
        s.resmp[i] = v & 2;
        break;
    }
    case 0x2A: {
        int extra = 0;
        if (s.h < 68) s.comb = true;       // black lines on the left
        else if (s.h >= 217) extra = 8;    // HMOVE at the end of the line
        else break;
        for (int i = 0; i < 5; i++) s.pos[i] = (s.pos[i] - s.motion[i] - extra + 320) % 160;
        break;
    }
    case 0x2B: for (int& m : s.motion) m = 0; break;
    case 0x2C: for (auto& c : s.collision) c = 0; break;
    default: break;
    }
}

std::uint8_t Vcs::riotRead(std::uint16_t a) {
    if (!(a & 4)) switch (a & 3) {
    case 0: {
        const int j = input.paddleMode ? (input.fire[0] ? 0x7F : 0xFF) : input.joystick;
        return std::uint8_t(j & (s.portA | ~s.ddrA));
    }
    case 1: return s.ddrA;
    case 2: return input.switches | 0x34;
    default: return s.ddrB;
    }
    if (a & 1) { const auto f = s.timerFlags; s.timerFlags &= 0x80; return f; }
    s.timerFlags &= 0x40;
    if (s.timerWrapped && s.timer != 255) { s.timerWrapped = false; s.timerSub = s.timerStep; }
    return std::uint8_t(s.timer);
}

void Vcs::riotWrite(std::uint16_t a, std::uint8_t v) {
    if ((a & 0x14) == 0x14) {
        static const int step[4] = {1, 8, 64, 1024};
        s.timerStep = step[a & 3];
        s.timer = v;
        s.timerSub = 1;
        s.timerWrapped = false;
        s.timerFlags &= 0x40;
    } else if (!(a & 4)) switch (a & 3) {
    case 0: s.portA = v; break;
    case 1: s.ddrA = v; break;
    case 3: s.ddrB = v; break;
    default: break;
    }
}
