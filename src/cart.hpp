#pragma once
#include <array>
#include <cstdint>
#include <vector>

// Cartridge and bank switching. Throws std::runtime_error if the ROM is not recognized.
class Cart {
public:
    enum class Type { K4, F8, F6, F4, FA, E0, E7, FE, T3F };
    struct State {
        int bank = 0, ramBank = 0;
        bool feArmed = false;
        std::array<int, 4> slice{{4, 5, 6, 7}};
        std::array<std::uint8_t, 2048> ram{};
    };

    explicit Cart(std::vector<std::uint8_t> rom);
    void reset();
    std::uint8_t read(std::uint16_t addr);
    void write(std::uint16_t addr, std::uint8_t v);
    // Some cartridges snoop the bus outside the ROM range
    void snoop(std::uint16_t addr, std::uint8_t v, bool isWrite);
    const char* name() const;
    State st;

private:
    std::vector<std::uint8_t> rom_;
    Type type_ = Type::K4;
    bool superchip_ = false;
    void detect();
    void hotspot(int a);
    bool has(std::initializer_list<std::vector<std::uint8_t>> patterns) const;
};
