#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

// 128 colors in ARGB8888, generated in YIQ space
inline std::array<std::uint32_t, 128> makePalette(bool pal) {
    static const double grayY[8] = {0, .25, .41, .54, .66, .77, .87, .94};
    static const double colorY[8] = {.17, .28, .39, .49, .58, .67, .76, .84};
    static const double palHue[16] = {0, 0, -33, -70, 0, -105, 30, -130, 60, -165, 85, 180, 110, 150, 0, 0};
    std::array<std::uint32_t, 128> out{};
    auto c = [](double v) { return std::uint32_t(std::clamp(std::lround(v * 255), 0L, 255L)); };
    for (int h = 0; h < 16; h++)
        for (int l = 0; l < 8; l++) {
            const bool gray = pal ? h < 2 || h > 13 : h == 0;
            const double y = gray ? grayY[l] : colorY[l];
            const double t = (pal ? palHue[h] : -33 + 26.2 * (h - 1)) * 3.14159265358979 / 180;
            const double k = gray ? 0 : .27, i = k * std::cos(t), q = k * std::sin(t);
            out[h * 8 + l] = 0xFF000000u | c(y + .956 * i + .621 * q) << 16 |
                             c(y - .272 * i - .647 * q) << 8 | c(y - 1.106 * i + 1.703 * q);
        }
    return out;
}
