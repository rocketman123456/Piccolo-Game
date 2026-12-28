#pragma once

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>

// 50 ms of 1 kHz sine, mono PCM16 at 48 kHz. The loop ends on a zero crossing.
inline void writeTone(const std::filesystem::path& path)
{
    constexpr std::uint32_t frames = 2400;
    std::ofstream file(path, std::ios::binary);
    const auto little = [&](std::uint32_t value, int bytes) {
        for (int i = 0; i < bytes; ++i)
            file.put(static_cast<char>((value >> (8 * i)) & 255));
    };
    file.write("RIFF", 4);
    little(36 + frames * 2, 4);
    file.write("WAVEfmt ", 8);
    little(16, 4);
    little(1, 2);
    little(1, 2);
    little(48000, 4);
    little(96000, 4);
    little(2, 2);
    little(16, 2);
    file.write("data", 4);
    little(frames * 2, 4);
    for (std::uint32_t i = 0; i < frames; ++i)
        little(static_cast<std::int16_t>(12000 * std::sin(6.283185307179586 * i / 48)), 2);
    file.close();
    if (!file)
        throw std::runtime_error("Cannot write audio fixture");
}
