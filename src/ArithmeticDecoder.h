#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "ArithmeticEncoder.h"

class ArithmeticDecoder {
public:
    static EncodedPackage load(const std::string& path);

    static std::vector<std::uint8_t> decodeStatic(const EncodedPackage& pkg);
    static std::vector<std::uint8_t> decodeAdaptive(const EncodedPackage& pkg);
    static std::vector<std::uint8_t> decodeAuto(const EncodedPackage& pkg);

    static void saveBytes(const std::vector<std::uint8_t>& data, const std::string& outPath);

    static void decodeStream(const std::string& inPath, const std::string& outPath);
    static void decodeStream(const std::string& inPath, const std::string& outPath, std::uint64_t* peak_rss_bytes);
};
