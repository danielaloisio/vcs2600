#include "cart.hpp"
#include <algorithm>
#include <stdexcept>

Cart::Cart(std::vector<std::uint8_t> rom) : rom_(std::move(rom)) {
    if (rom_.empty() || rom_.size() > 65536) throw std::runtime_error("invalid ROM size");
    if (rom_.size() > 8192 && rom_.size() % 1024 == 512) rom_.resize(rom_.size() - 512);
    if (rom_.size() < 4096) {
        const auto n = rom_.size();
        rom_.resize(4096);
        for (std::size_t i = n; i < 4096; i++) rom_[i] = rom_[i % n];
    }
    detect();
    reset();
}

bool Cart::has(std::initializer_list<std::vector<std::uint8_t>> patterns) const {
    return std::any_of(patterns.begin(), patterns.end(), [&](const auto& p) {
        return std::search(rom_.begin(), rom_.end(), p.begin(), p.end()) != rom_.end();
    });
}

void Cart::detect() {
    const auto n = rom_.size();
    if (n == 4096) { type_ = Type::K4; return; }
    if (n != 8192 && n != 12288 && n != 16384 && n != 32768)
        throw std::runtime_error("unsupported cartridge type");

    // Superchip: the RAM area shows up as repeated data at the start of each bank
    bool sc = n != 12288;
    for (std::size_t b = 0; b < n && sc; b += 4096)
        sc = std::equal(rom_.begin() + b, rom_.begin() + b + 128, rom_.begin() + b + 128);
    int sta3f = 0;
    for (std::size_t i = 0; i + 1 < n; i++) sta3f += rom_[i] == 0x85 && rom_[i + 1] == 0x3F;

    if (n == 12288) type_ = Type::FA;
    else if (n == 8192) {
        type_ = Type::F8;
        if (sc) {}
        else if (has({{0x8D,0xE0,0x1F},{0x8D,0xE0,0x5F},{0x8D,0xE9,0xFF},{0x0C,0xE0,0x1F},
                      {0xAD,0xE0,0x1F},{0xAD,0xE9,0xFF},{0xAD,0xED,0xFF},{0xAD,0xF3,0xBF}})) type_ = Type::E0;
        else if (sta3f > 1) type_ = Type::T3F;
        else if (has({{0x20,0x00,0xD0,0xC6,0xC5},{0x20,0xC3,0xF8,0xA5,0x82},
                      {0xD0,0xFB,0x20,0x73,0xFE},{0x20,0x00,0xF0,0x84,0xD6}})) type_ = Type::FE;
    } else if (n == 16384) {
        type_ = Type::F6;
        if (!sc && has({{0xAD,0xE2,0xFF},{0xAD,0xE5,0xFF},{0xAD,0xE5,0x1F},{0xAD,0xE7,0x1F},
                        {0x0C,0xE7,0x1F},{0x8D,0xE7,0xFF},{0x8D,0xE7,0x1F}})) type_ = Type::E7;
    } else {
        type_ = !sc && sta3f > 3 ? Type::T3F : Type::F4;
    }
    superchip_ = sc && (type_ == Type::F8 || type_ == Type::F6 || type_ == Type::F4);
}

void Cart::reset() {
    st = State{};
    if (type_ == Type::F8 || type_ == Type::F6 || type_ == Type::F4 || type_ == Type::FA)
        st.bank = int(rom_.size() / 4096) - 1;
}

const char* Cart::name() const {
    static const char* names[] = {"4K", "F8", "F6", "F4", "FA", "E0", "E7", "FE", "3F"};
    return names[int(type_)];
}

void Cart::hotspot(int a) {
    auto range = [&](int first, int count) { if (a >= first && a < first + count) st.bank = a - first; };
    switch (type_) {
    case Type::F8: range(0xFF8, 2); break;
    case Type::FA: range(0xFF8, 3); break;
    case Type::F6: range(0xFF6, 4); break;
    case Type::F4: range(0xFF4, 8); break;
    case Type::E0: if (a >= 0xFE0 && a < 0xFF8) st.slice[(a - 0xFE0) >> 3] = a & 7; break;
    case Type::E7:
        range(0xFE0, 8);
        if (a >= 0xFE8 && a < 0xFEC) st.ramBank = a & 3;
        break;
    default: break;
    }
}

std::uint8_t Cart::read(std::uint16_t addr) {
    const int a = addr & 0xFFF;
    hotspot(a);
    if (superchip_ && a >= 0x80 && a < 0x100) return st.ram[a & 0x7F];
    switch (type_) {
    case Type::FA: if (a >= 0x100 && a < 0x200) return st.ram[a & 0xFF]; break;
    case Type::E0: return rom_[st.slice[a >> 10] * 1024 + (a & 0x3FF)];
    case Type::T3F:
        return a < 0x800 ? rom_[(st.bank * 2048 + a) % rom_.size()] : rom_[rom_.size() - 2048 + (a & 0x7FF)];
    case Type::E7:
        if (a < 0x800) return st.bank == 7 ? st.ram[a & 0x3FF] : rom_[st.bank * 2048 + a];
        if (a >= 0x900 && a < 0xA00) return st.ram[1024 + st.ramBank * 256 + (a & 0xFF)];
        return rom_[7 * 2048 + (a & 0x7FF)];
    default: break;
    }
    return rom_[st.bank * 4096 + a];
}

void Cart::write(std::uint16_t addr, std::uint8_t v) {
    const int a = addr & 0xFFF;
    hotspot(a);
    if (superchip_ && a < 0x80) st.ram[a] = v;
    else if (type_ == Type::FA && a < 0x100) st.ram[a] = v;
    else if (type_ == Type::E7) {
        if (a < 0x400 && st.bank == 7) st.ram[a] = v;
        else if (a >= 0x800 && a < 0x900) st.ram[1024 + st.ramBank * 256 + (a & 0xFF)] = v;
    }
}

void Cart::snoop(std::uint16_t a, std::uint8_t v, bool isWrite) {
    if (type_ == Type::T3F) {
        if (isWrite && a < 0x40) st.bank = v;
    } else if (type_ == Type::FE) {
        if (st.feArmed) { st.bank = v & 0x20 ? 0 : 1; st.feArmed = false; }
        else if (a == 0x1FE) st.feArmed = true;
    }
}
