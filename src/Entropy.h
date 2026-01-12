 #pragma once
#include <array>
#include <cstdint>

class Entropy {
public:
    static long double shannonBitsPerSymbol(const std::array<std::uint64_t, 256>& counts);
};
