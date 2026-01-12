#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

class SymbolModel {
public:
    using Counts = std::array<std::uint64_t, 256>;

    static std::vector<std::uint8_t> readAllBytes(const std::string& path);
    static Counts countBytes(const std::vector<std::uint8_t>& data);

    static long double totalCount(const Counts& c);
    static std::array<long double, 256> probabilities(const Counts& c);
};
