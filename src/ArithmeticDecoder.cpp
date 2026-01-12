#include "ArithmeticDecoder.h"
#include "BitIO.h"
#include "CumFreq.h"
#include "AdaptiveModel.h"
#include "BitIOStream.h"
#include "Memory.h"
#include <fstream>
#include <stdexcept>

static std::uint64_t readU64(std::istream& is) {
    std::uint64_t x{};
    is.read(reinterpret_cast<char*>(&x), sizeof(x));
    return x;
}
static std::uint8_t readU8(std::istream& is) {
    std::uint8_t x{};
    is.read(reinterpret_cast<char*>(&x), sizeof(x));
    return x;
}
static std::vector<std::uint8_t> readBytes(std::istream& is, std::uint64_t n) {
    std::vector<std::uint8_t> v(static_cast<std::size_t>(n));
    if (n) is.read(reinterpret_cast<char*>(v.data()), static_cast<std::streamsize>(n));
    return v;
}

static void samplePeak(std::uint64_t* peak_rss_bytes) {
    if (!peak_rss_bytes) return;
    std::uint64_t r = Memory::currentRSSBytes();
    if (r > *peak_rss_bytes) *peak_rss_bytes = r;
}

struct StaticModel {
    CumFreq cf;
    explicit StaticModel(const CumFreq& x) : cf(x) {}
    std::uint64_t total() const { return cf.total; }
    std::uint64_t cumLo(int sym) const { return cf.cum[static_cast<std::size_t>(sym)]; }
    std::uint64_t cumHi(int sym) const { return cf.cum[static_cast<std::size_t>(sym) + 1]; }
    int findSymbol(std::uint64_t scaled) const { return cf.findSymbol(scaled); }
    void update(int) {}
};

template <typename Model>
static std::vector<std::uint8_t> decodeRangeMem(const EncodedPackage& pkg, Model& model) {
    if (pkg.original_size == 0) return {};

    BitReader br(pkg.payload, pkg.bit_len);

    const std::uint32_t FULL = 0xFFFFFFFFu;
    const std::uint32_t HALF = 0x80000000u;
    const std::uint32_t Q1   = 0x40000000u;
    const std::uint32_t Q3   = 0xC0000000u;

    std::uint32_t low = 0;
    std::uint32_t high = FULL;
    std::uint32_t code = br.getBits(32);

    std::vector<std::uint8_t> out;
    out.reserve(static_cast<std::size_t>(pkg.original_size));

    for (std::uint64_t k = 0; k < pkg.original_size; ++k) {
        std::uint64_t range = static_cast<std::uint64_t>(high - low) + 1ULL;
        std::uint64_t tot = model.total();
        std::uint64_t scaled = (((static_cast<std::uint64_t>(code - low) + 1ULL) * tot) - 1ULL) / range;

        int sym = model.findSymbol(scaled);
        std::uint64_t sym_lo = model.cumLo(sym);
        std::uint64_t sym_hi = model.cumHi(sym);

        std::uint32_t new_low = static_cast<std::uint32_t>(low + (range * sym_lo) / tot);
        std::uint32_t new_high = static_cast<std::uint32_t>(low + (range * sym_hi) / tot - 1ULL);

        low = new_low;
        high = new_high;

        for (;;) {
            if (high < HALF) {
            } else if (low >= HALF) {
                low -= HALF;
                high -= HALF;
                code -= HALF;
            } else if (low >= Q1 && high < Q3) {
                low -= Q1;
                high -= Q1;
                code -= Q1;
            } else {
                break;
            }
            low <<= 1;
            high = (high << 1) | 1u;
            code = (code << 1) | (br.getBit() ? 1u : 0u);
        }

        out.push_back(static_cast<std::uint8_t>(sym));
        model.update(sym);
    }

    return out;
}

EncodedPackage ArithmeticDecoder::load(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("Cannot open compressed file: " + path);

    char magic[4];
    in.read(magic, 4);
    if (!in) throw std::runtime_error("Bad file");

    EncodedPackage pkg;

    if (magic[0] == 'A' && magic[1] == 'C' && magic[2] == '0' && magic[3] == '2') {
        pkg.mode = 0;
        pkg.original_size = readU64(in);
        for (int i = 0; i < 256; ++i) pkg.counts[i] = readU64(in);
        pkg.bit_len = readU64(in);
        std::uint64_t payload_size = readU64(in);
        pkg.payload = readBytes(in, payload_size);
        if (!in) throw std::runtime_error("Failed while reading AC02");
        return pkg;
    }

    if (!(magic[0] == 'A' && magic[1] == 'C' && magic[2] == '0' && magic[3] == '3'))
        throw std::runtime_error("Bad file format");

    pkg.mode = readU8(in);
    pkg.original_size = readU64(in);

    pkg.counts.fill(0);
    if (pkg.mode == 0) {
        for (int i = 0; i < 256; ++i) pkg.counts[i] = readU64(in);
    }

    pkg.bit_len = readU64(in);
    std::uint64_t payload_size = readU64(in);
    pkg.payload = readBytes(in, payload_size);

    if (!in) throw std::runtime_error("Failed while reading AC03");
    return pkg;
}

std::vector<std::uint8_t> ArithmeticDecoder::decodeStatic(const EncodedPackage& pkg) {
    if (pkg.original_size == 0) return {};
    CumFreq cf = CumFreq::fromCounts(pkg.counts);
    StaticModel model(cf);
    return decodeRangeMem(pkg, model);
}

std::vector<std::uint8_t> ArithmeticDecoder::decodeAdaptive(const EncodedPackage& pkg) {
    if (pkg.original_size == 0) return {};
    AdaptiveModel model;
    return decodeRangeMem(pkg, model);
}

std::vector<std::uint8_t> ArithmeticDecoder::decodeAuto(const EncodedPackage& pkg) {
    if (pkg.mode == 1) return decodeAdaptive(pkg);
    return decodeStatic(pkg);
}

void ArithmeticDecoder::saveBytes(const std::vector<std::uint8_t>& data, const std::string& outPath) {
    std::ofstream out(outPath, std::ios::binary);
    if (!out) throw std::runtime_error("Cannot open output file: " + outPath);
    if (!data.empty()) out.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    if (!out) throw std::runtime_error("Failed while writing decoded output");
}

void ArithmeticDecoder::decodeStream(const std::string& inPath, const std::string& outPath) {
    decodeStream(inPath, outPath, nullptr);
}

void ArithmeticDecoder::decodeStream(const std::string& inPath, const std::string& outPath, std::uint64_t* peak_rss_bytes) {
    std::ifstream in(inPath, std::ios::binary);
    if (!in) throw std::runtime_error("Cannot open compressed file: " + inPath);

    samplePeak(peak_rss_bytes);

    char magic[4];
    in.read(magic, 4);
    if (!in) throw std::runtime_error("Bad file");

    if (!(magic[0] == 'A' && magic[1] == 'C' && magic[2] == '0' && magic[3] == '3'))
        throw std::runtime_error("decode-stream supports AC03 only");

    std::uint8_t mode = readU8(in);
    std::uint64_t original_size = readU64(in);

    CumFreq static_cf;
    AdaptiveModel adaptive_model;

    if (mode == 0) {
        std::array<std::uint64_t, 256> counts{};
        for (int i = 0; i < 256; ++i) counts[i] = readU64(in);
        static_cf = CumFreq::fromCounts(counts);
    }

    std::uint64_t bit_len = readU64(in);
    std::uint64_t payload_size = readU64(in);
    (void)payload_size;

    std::streampos payload_start = in.tellg();

    std::ofstream out(outPath, std::ios::binary);
    if (!out) throw std::runtime_error("Cannot open output file: " + outPath);

    if (original_size == 0) return;

    StreamBitReader br(in, bit_len);

    const std::uint32_t FULL = 0xFFFFFFFFu;
    const std::uint32_t HALF = 0x80000000u;
    const std::uint32_t Q1   = 0x40000000u;
    const std::uint32_t Q3   = 0xC0000000u;

    std::uint32_t low = 0;
    std::uint32_t high = FULL;
    std::uint32_t code = br.getBits32();

    for (std::uint64_t k = 0; k < original_size; ++k) {
        if (peak_rss_bytes && (k % 65536 == 0)) samplePeak(peak_rss_bytes);

        std::uint64_t range = static_cast<std::uint64_t>(high - low) + 1ULL;

        if (mode == 1) {
            std::uint64_t tot = adaptive_model.total();
            std::uint64_t scaled = (((static_cast<std::uint64_t>(code - low) + 1ULL) * tot) - 1ULL) / range;
            int sym = adaptive_model.findSymbol(scaled);

            std::uint64_t sym_lo = adaptive_model.cumLo(sym);
            std::uint64_t sym_hi = adaptive_model.cumHi(sym);

            std::uint32_t new_low = static_cast<std::uint32_t>(low + (range * sym_lo) / tot);
            std::uint32_t new_high = static_cast<std::uint32_t>(low + (range * sym_hi) / tot - 1ULL);

            low = new_low;
            high = new_high;

            for (;;) {
                if (high < HALF) {
                } else if (low >= HALF) {
                    low -= HALF;
                    high -= HALF;
                    code -= HALF;
                } else if (low >= Q1 && high < Q3) {
                    low -= Q1;
                    high -= Q1;
                    code -= Q1;
                } else {
                    break;
                }
                low <<= 1;
                high = (high << 1) | 1u;
                code = (code << 1) | (br.getBit() ? 1u : 0u);
            }

            out.put(static_cast<char>(static_cast<std::uint8_t>(sym)));
            adaptive_model.update(sym);
        } else {
            std::uint64_t tot = static_cf.total;
            std::uint64_t scaled = (((static_cast<std::uint64_t>(code - low) + 1ULL) * tot) - 1ULL) / range;
            int sym = static_cf.findSymbol(scaled);

            std::uint64_t sym_lo = static_cf.cum[static_cast<std::size_t>(sym)];
            std::uint64_t sym_hi = static_cf.cum[static_cast<std::size_t>(sym) + 1];

            std::uint32_t new_low = static_cast<std::uint32_t>(low + (range * sym_lo) / tot);
            std::uint32_t new_high = static_cast<std::uint32_t>(low + (range * sym_hi) / tot - 1ULL);

            low = new_low;
            high = new_high;

            for (;;) {
                if (high < HALF) {
                } else if (low >= HALF) {
                    low -= HALF;
                    high -= HALF;
                    code -= HALF;
                } else if (low >= Q1 && high < Q3) {
                    low -= Q1;
                    high -= Q1;
                    code -= Q1;
                } else {
                    break;
                }
                low <<= 1;
                high = (high << 1) | 1u;
                code = (code << 1) | (br.getBit() ? 1u : 0u);
            }

            out.put(static_cast<char>(static_cast<std::uint8_t>(sym)));
        }

        if (!out) throw std::runtime_error("Failed while writing decoded output");
    }

    in.seekg(payload_start);
}
