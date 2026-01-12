#include "ArithmeticEncoder.h"
#include "ArithmeticDecoder.h"
#include "SymbolModel.h"
#include <cassert>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <vector>

static std::vector<std::uint8_t> makeRepeated(std::uint8_t b, std::size_t n) {
    return std::vector<std::uint8_t>(n, b);
}

static std::vector<std::uint8_t> makeIncreasing(std::size_t n) {
    std::vector<std::uint8_t> v;
    v.reserve(n);
    for (std::size_t i = 0; i < n; ++i) v.push_back(static_cast<std::uint8_t>(i % 256));
    return v;
}

static std::vector<std::uint8_t> makeRandom(std::size_t n, std::uint32_t seed) {
    std::mt19937 rng(seed);
    std::uniform_int_distribution<int> dist(0, 255);
    std::vector<std::uint8_t> v;
    v.reserve(n);
    for (std::size_t i = 0; i < n; ++i) v.push_back(static_cast<std::uint8_t>(dist(rng)));
    return v;
}

static void writeFileBytes(const std::string& path, const std::vector<std::uint8_t>& data) {
    std::ofstream out(path, std::ios::binary);
    assert(static_cast<bool>(out));
    if (!data.empty())
        out.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    assert(static_cast<bool>(out));
}

static std::vector<std::uint8_t> readFileBytes(const std::string& path) {
    return SymbolModel::readAllBytes(path);
}

static std::string tmpPath(const std::string& name) {
    auto dir = std::filesystem::temp_directory_path();
    auto p = dir / (std::string("ac_test_") + name);
    return p.string();
}

static void roundTripStatic(const std::vector<std::uint8_t>& data) {
    auto pkg = ArithmeticEncoder::encodeStatic(data);
    auto out = ArithmeticDecoder::decodeStatic(pkg);
    assert(out == data);
}

static void roundTripAdaptive(const std::vector<std::uint8_t>& data) {
    auto pkg = ArithmeticEncoder::encodeAdaptive(data);
    auto out = ArithmeticDecoder::decodeAdaptive(pkg);
    assert(out == data);
}

static void roundTripStreamingAdaptiveFile(const std::vector<std::uint8_t>& data, const std::string& tag) {
    std::string in = tmpPath(tag + "_in.bin");
    std::string ac = tmpPath(tag + "_stream.ac");
    std::string out = tmpPath(tag + "_out.bin");

    writeFileBytes(in, data);
    ArithmeticEncoder::encodeAdaptiveStream(in, ac);
    ArithmeticDecoder::decodeStream(ac, out);

    auto decoded = readFileBytes(out);
    assert(decoded == data);

    std::error_code ec;
    std::filesystem::remove(in, ec);
    std::filesystem::remove(ac, ec);
    std::filesystem::remove(out, ec);
}

int main() {
    roundTripStatic(std::vector<std::uint8_t>{});
    roundTripAdaptive(std::vector<std::uint8_t>{});

    roundTripStatic(makeRepeated(0x00, 1));
    roundTripStatic(makeRepeated(0x41, 64));
    roundTripStatic(makeIncreasing(1024));
    roundTripStatic(makeRandom(256, 123));
    roundTripStatic(makeRandom(4096, 777));

    roundTripAdaptive(makeRepeated(0x00, 1));
    roundTripAdaptive(makeRepeated(0x41, 64));
    roundTripAdaptive(makeIncreasing(1024));
    roundTripAdaptive(makeRandom(256, 123));
    roundTripAdaptive(makeRandom(4096, 777));

    roundTripStreamingAdaptiveFile(std::vector<std::uint8_t>{}, "empty");
    roundTripStreamingAdaptiveFile(makeRandom(128 * 1024, 999), "big1");
    roundTripStreamingAdaptiveFile(makeRandom(1024 * 1024, 4242), "big2");

    return 0;
}
