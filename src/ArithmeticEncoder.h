#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

struct EncodedPackage {
    std::uint8_t mode = 0;
    std::uint64_t original_size = 0;
    std::array<std::uint64_t, 256> counts{};
    std::uint64_t bit_len = 0;
    std::vector<std::uint8_t> payload;
};

class ArithmeticEncoder {
public:
    static EncodedPackage encodeStatic(const std::vector<std::uint8_t>& data);
    static EncodedPackage encodeAdaptive(const std::vector<std::uint8_t>& data);

    static void save(const EncodedPackage& pkg, const std::string& outPath);

    static void encodeAdaptiveStream(const std::string& inPath, const std::string& outPath);
    static void encodeAdaptiveStream(const std::string& inPath, const std::string& outPath, std::uint64_t* peak_rss_bytes);
};
