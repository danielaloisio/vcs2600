// Core tests. "vcs_test --hash" prints one hash per frame of a fixed playthrough.
#include "demo_rom.hpp"
#include "vcs.hpp"
#include <cstdio>
#include <cstring>
#include <iterator>
#include <memory>

static int failures = 0;
static void check(bool ok, const char* what) {
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) failures++;
}

struct FlatBus : Bus {
    std::uint8_t mem[65536] = {};
    int cycles = 0;
    std::uint8_t read(std::uint16_t a) override { cycles++; return mem[a]; }
    void write(std::uint16_t a, std::uint8_t v) override { cycles++; mem[a] = v; }
};

static void testCycles() {
    // cycles per opcode with no page crossing and no branch taken (0 = jams the CPU)
    static const char* ref =
        "7608335532224466" "2508446624274477" "6608335542224466" "2508446624274477"
        "6608335532223466" "2508446624274477" "6608335542225466" "2508446624274477"
        "2626333322224444" "2606444425255555" "2626333322224444" "2505444424244444"
        "2628335522224466" "2508446624274477" "2628335522224466" "2508446624274477";
    auto bus = std::make_unique<FlatBus>();
    int bad = 0;
    for (int o = 0; o < 256; o++) {
        if (ref[o] == '0') continue;
        std::memset(bus->mem, 0, sizeof bus->mem);
        bus->mem[0x400] = std::uint8_t(o); bus->mem[0x401] = 0x10; bus->mem[0x402] = 0x20;
        Cpu c(*bus);
        c.r.pc = 0x400; c.r.s = 0xF0;
        if ((o & 31) == 16) { // make the branch condition false
            const bool want = !(o & 0x20);
            c.r.n = c.r.v = c.r.c = c.r.z = want;
        }
        bus->cycles = 0;
        c.step();
        if (bus->cycles != ref[o] - '0') bad++;
    }
    check(bad == 0, "cycle counts of all opcodes");
}

static void testArithmetic() {
    FlatBus* bus = new FlatBus;
    Cpu c(*bus);
    int bad = 0;
    auto bcd = [](int x) { return x / 10 * 16 + x % 10; };
    for (int a = 0; a < 100; a++) for (int b = 0; b < 100; b++) for (int k = 0; k < 2; k++) {
        c.r.d = true;
        c.r.a = std::uint8_t(bcd(a)); c.r.c = k; c.adc(std::uint8_t(bcd(b)));
        bad += c.r.a != bcd((a + b + k) % 100) || c.r.c != (a + b + k > 99);
        c.r.a = std::uint8_t(bcd(a)); c.r.c = k; c.sbc(std::uint8_t(bcd(b)));
        const int d = a - b - 1 + k;
        bad += c.r.a != bcd((d + 100) % 100) || c.r.c != (d >= 0);
    }
    for (int a = 0; a < 256; a++) for (int b = 0; b < 256; b++) for (int k = 0; k < 2; k++) {
        c.r.d = false;
        c.r.a = std::uint8_t(a); c.r.c = k; c.adc(std::uint8_t(b));
        int t = std::int8_t(a) + std::int8_t(b) + k;
        bad += c.r.a != ((a + b + k) & 255) || c.r.v != (t > 127 || t < -128);
        c.r.a = std::uint8_t(a); c.r.c = k; c.sbc(std::uint8_t(b));
        t = std::int8_t(a) - std::int8_t(b) - 1 + k;
        bad += c.r.a != ((a - b - 1 + k) & 255) || c.r.v != (t > 127 || t < -128);
    }
    delete bus;
    check(bad == 0, "addition and subtraction, binary and decimal");
}

static std::unique_ptr<Vcs> console() {
    auto v = std::make_unique<Vcs>(std::vector<std::uint8_t>(std::begin(kDemoRom), std::end(kDemoRom)));
    v->power(false);
    return v;
}

// Bot: chases the meteor and fires nonstop
static void botFrame(Vcs& v, int n) {
    const int ship = v.s.ram[0], meteor = v.s.ram[1];
    v.input.joystick = n < 30 ? 0xFF : ship < meteor - 1 ? 0x7F : ship > meteor + 1 ? 0xBF : 0xFF;
    v.input.fire[0] = n >= 30;
    v.runFrame();
}

static std::uint32_t hash(const Vcs& v) {
    std::uint32_t h = 2166136261u;
    for (auto b : v.frame) h = (h ^ b) * 16777619u;
    for (auto b : v.s.ram) h = (h ^ b) * 16777619u;
    for (float f : v.audioOut) h = (h ^ std::uint32_t(f * 30 + 0.5f)) * 16777619u;
    return h;
}

int main(int argc, char** argv) {
    if (argc > 1 && !std::strcmp(argv[1], "--hash")) {
        auto v = console();
        for (int i = 0; i < 3000; i++) {
            v->audioOut.clear();
            botFrame(*v, i);
            std::printf("%08x\n", hash(*v));
        }
        return 0;
    }
    testCycles();
    testArithmetic();
    auto v = console();
    bool ntsc = true;
    for (int i = 0; i < 900; i++) { v->audioOut.clear(); botFrame(*v, i); if (i > 2) ntsc &= v->lines == 262; }
    check(ntsc, "262 lines per frame");
    check(v->s.ram[7] > 5 && v->s.ram[11] == 1, "automated playthrough scores points");
    const auto snap = v->save();
    auto play = [&] { for (int i = 100; i < 200; i++) { v->audioOut.clear(); botFrame(*v, i); } return hash(*v); };
    const auto h1 = play();
    v->load(snap);
    check(h1 == play(), "save and load replays the identical game");
    bool refused = false;
    try { Vcs bad(std::vector<std::uint8_t>(5000)); } catch (const std::exception&) { refused = true; }
    check(refused, "invalid ROM is rejected");
    return failures ? 1 : 0;
}
