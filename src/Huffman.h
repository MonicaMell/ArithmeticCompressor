#pragma once
#include <array>
#include <cstdint>

struct HuffmanStats {
    std::uint64_t total_bits = 0;
    long double avg_bits_per_symbol = 0.0L;
};

class Huffman {
public:
    static HuffmanStats compute(const std::array<std::uint64_t, 256>& counts);
};
