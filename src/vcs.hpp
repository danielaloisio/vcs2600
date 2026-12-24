#pragma once
#include "cart.hpp"
#include "cpu.hpp"
#include <array>
#include <cstdint>
#include <vector>

// One of the TIA's two sound channels
struct AudioChannel {
    std::uint8_t control = 0, freq = 0, volume = 0;
    int div = 0, pulse = 0, noise = 0;
    int clock();
};

class Vcs : private Bus {
public:
    static constexpr int kWidth = 160, kMaxLines = 320, kAudioRate = 31440;
    using Frame = std::array<std::uint8_t, kWidth * kMaxLines>;

    // Console panel switches (SWCHB bits; 0 = pressed)
    enum Switch : std::uint8_t { Reset = 0x01, Select = 0x02, Color = 0x08, DiffA = 0x40, DiffB = 0x80 };

    struct Input {
        std::uint8_t joystick = 0xFF; // bits 7..4 = player 1 (right, left, down, up), 3..0 = player 2
        bool fire[2] = {false, false};
        std::uint8_t switches = 0x0B;
        bool paddleMode = false;
        double paddle = 0.5;          // 0 = right, 1 = left
        void setSwitch(std::uint8_t bit, bool pressed) {
            switches = std::uint8_t(pressed ? switches & ~bit : switches | bit);
        }
    };

    // Everything that changes during play; copying this struct saves the state
    struct State {
        std::array<std::uint8_t, 128> ram{};
        Frame fb{};
        int h = 0, line = 0;
        bool wsync = false, comb = false;
        std::uint8_t color[4] = {};
        int pos[5] = {}, motion[5] = {};   // players 0/1, missiles 0/1, ball
        int suppress[2] = {};              // main copy is not drawn right after RESPx
        std::uint8_t nusiz[2] = {}, grp[2] = {}, oldGrp[2] = {}, ctrlpf = 0, vblank = 0, vsync = 0, pf[3] = {};
        bool reflect[2] = {}, vdel[3] = {}, enam[2] = {}, resmp[2] = {}, ball = false, oldBall = false, pfBit = false;
        std::uint8_t collision[8] = {}, latch[2] = {0x80, 0x80};
        AudioChannel audio[2];
        int timer = 0x50, timerSub = 1024, timerStep = 1024;
        bool timerWrapped = false;
        std::uint8_t timerFlags = 0, portA = 0, ddrA = 0, ddrB = 0, bus = 0;
        std::uint64_t cycles = 0, paddleDump = 0;
    };
    struct Snapshot { State s; CpuRegs cpu; Cart::State cart; };

    explicit Vcs(std::vector<std::uint8_t> rom);
    void power(bool randomRam = true);
    void runFrame();
    Snapshot save() const { return {s, cpu.r, cart.st}; }
    void load(const Snapshot& snap) { s = snap.s; cpu.r = snap.cpu; cart.st = snap.cart; audioOut.clear(); }

    Cart cart;
    Cpu cpu;
    State s;
    Input input;
    Frame frame{};
    int lines = 262;
    std::vector<float> audioOut; // samples at kAudioRate; the consumer clears it

private:
    bool frameDone_ = false;
    std::uint8_t read(std::uint16_t a) override;
    void write(std::uint16_t a, std::uint8_t v) override;
    void tick();
    void clock();
    void pixel(int x);
    void endFrame();
    std::uint8_t tiaRead(int reg);
    void tiaWrite(int reg, std::uint8_t v);
    std::uint8_t riotRead(std::uint16_t a);
    void riotWrite(std::uint16_t a, std::uint8_t v);
    int strobePos(int offset) const { return s.h < 68 ? offset - 2 : (s.h - 68 + offset) % 160; }
};
