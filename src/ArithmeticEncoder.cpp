#include "ArithmeticEncoder.h"
#include "SymbolModel.h"
#include "BitIO.h"
#include "CumFreq.h"
#include "AdaptiveModel.h"
#include "BitIOStream.h"
#include "Memory.h"
#include <fstream>
#include <stdexcept>

static void writeU64(std::ostream& os, std::uint64_t x) {
    os.write(reinterpret_cast<const char*>(&x), sizeof(x));
}
static void writeU8(std::ostream& os, std::uint8_t x) {
    os.write(reinterpret_cast<const char*>(&x), sizeof(x));
}
static void writeBytes(std::ostream& os, const std::vector<std::uint8_t>& v) {
    if (!v.empty()) os.write(reinterpret_cast<const char*>(v.data()), static_cast<std::streamsize>(v.size()));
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
static void encodeRangeMem(const std::vector<std::uint8_t>& data, Model& model, BitWriter& bw) {
    const std::uint32_t FULL = 0xFFFFFFFFu;
    const std::uint32_t HALF = 0x80000000u;
    const std::uint32_t Q1   = 0x40000000u;
    const std::uint32_t Q3   = 0xC0000000u;

    std::uint32_t low = 0;
    std::uint32_t high = FULL;
    std::uint32_t underflow = 0;

    auto outBitPlusUnderflow = [&](bool bit) {
        bw.putBit(bit);
        while (underflow > 0) {
            bw.putBit(!bit);
            underflow--;
        }
    };

    for (std::uint8_t s : data) {
        std::uint64_t range = static_cast<std::uint64_t>(high - low) + 1ULL;
        std::uint64_t tot = model.total();
        std::uint64_t sym_lo = model.cumLo(s);
        std::uint64_t sym_hi = model.cumHi(s);

        std::uint32_t new_low = static_cast<std::uint32_t>(low + (range * sym_lo) / tot);
        std::uint32_t new_high = static_cast<std::uint32_t>(low + (range * sym_hi) / tot - 1ULL);

        low = new_low;
        high = new_high;

        for (;;) {
            if (high < HALF) {
                outBitPlusUnderflow(false);
            } else if (low >= HALF) {
                outBitPlusUnderflow(true);
                low -= HALF;
                high -= HALF;
            } else if (low >= Q1 && high < Q3) {
                underflow++;
                low -= Q1;
                high -= Q1;
            } else {
                break;
            }
            low <<= 1;
            high = (high << 1) | 1u;
        }

        model.update(s);
    }

    underflow++;
    if (low < Q1) outBitPlusUnderflow(false);
    else outBitPlusUnderflow(true);
}

EncodedPackage ArithmeticEncoder::encodeStatic(const std::vector<std::uint8_t>& data) {
    EncodedPackage pkg;
    pkg.mode = 0;
    pkg.original_size = static_cast<std::uint64_t>(data.size());

    if (data.empty()) {
        pkg.counts.fill(0);
        pkg.bit_len = 0;
        pkg.payload.clear();
        return pkg;
    }

    pkg.counts = SymbolModel::countBytes(data);

    CumFreq cf = CumFreq::fromCounts(pkg.counts);
    StaticModel model(cf);

    BitWriter bw;
    encodeRangeMem(data, model, bw);

    pkg.bit_len = bw.bitLength();
    pkg.payload = bw.bytes();
    return pkg;
}

EncodedPackage ArithmeticEncoder::encodeAdaptive(const std::vector<std::uint8_t>& data) {
    EncodedPackage pkg;
    pkg.mode = 1;
    pkg.original_size = static_cast<std::uint64_t>(data.size());
    pkg.counts.fill(0);

    if (data.empty()) {
        pkg.bit_len = 0;
        pkg.payload.clear();
        return pkg;
    }

    AdaptiveModel model;
    BitWriter bw;
    encodeRangeMem(data, model, bw);

    pkg.bit_len = bw.bitLength();
    pkg.payload = bw.bytes();
    return pkg;
}

void ArithmeticEncoder::save(const EncodedPackage& pkg, const std::string& outPath) {
    std::ofstream out(outPath, std::ios::binary);
    if (!out) throw std::runtime_error("Cannot open output file: " + outPath);

    const char magic[4] = {'A','C','0','3'};
    out.write(magic, 4);
    writeU8(out, pkg.mode);
    writeU64(out, pkg.original_size);

    if (pkg.mode == 0) {
        for (int i = 0; i < 256; ++i) writeU64(out, pkg.counts[i]);
    }

    writeU64(out, pkg.bit_len);
    writeU64(out, static_cast<std::uint64_t>(pkg.payload.size()));
    writeBytes(out, pkg.payload);

    if (!out) throw std::runtime_error("Failed while writing output");
}

static std::uint64_t fileSizeBytes(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("Cannot open input file: " + path);
    in.seekg(0, std::ios::end);
    std::streampos p = in.tellg();
    if (p < 0) throw std::runtime_error("Cannot stat input file");
    return static_cast<std::uint64_t>(p);
}

void ArithmeticEncoder::encodeAdaptiveStream(const std::string& inPath, const std::string& outPath) {
    encodeAdaptiveStream(inPath, outPath, nullptr);
}

void ArithmeticEncoder::encodeAdaptiveStream(const std::string& inPath, const std::string& outPath, std::uint64_t* peak_rss_bytes) {
    std::ifstream in(inPath, std::ios::binary);
    if (!in) throw std::runtime_error("Cannot open input file: " + inPath);

    std::uint64_t original_size = fileSizeBytes(inPath);

    std::ofstream out(outPath, std::ios::binary);
    if (!out) throw std::runtime_error("Cannot open output file: " + outPath);

    samplePeak(peak_rss_bytes);

    const char magic[4] = {'A','C','0','3'};
    out.write(magic, 4);
    writeU8(out, 1);
    writeU64(out, original_size);

    std::streampos bitlen_pos = out.tellp();
    writeU64(out, 0);
    std::streampos payload_pos = out.tellp();
    writeU64(out, 0);

    if (original_size == 0) {
        out.seekp(bitlen_pos);
        writeU64(out, 0);
        out.seekp(payload_pos);
        writeU64(out, 0);
        return;
    }

    std::streampos payload_start = out.tellp();

    StreamBitWriter bw(out);
    AdaptiveModel model;

    const std::uint32_t FULL = 0xFFFFFFFFu;
    const std::uint32_t HALF = 0x80000000u;
    const std::uint32_t Q1   = 0x40000000u;
    const std::uint32_t Q3   = 0xC0000000u;

    std::uint32_t low = 0;
    std::uint32_t high = FULL;
    std::uint32_t underflow = 0;

    auto outBitPlusUnderflow = [&](bool bit) {
        bw.putBit(bit);
        while (underflow > 0) {
            bw.putBit(!bit);
            underflow--;
        }
    };

    std::vector<char> buf(64 * 1024);
    while (in) {
        in.read(buf.data(), static_cast<std::streamsize>(buf.size()));
        std::streamsize got = in.gcount();

        samplePeak(peak_rss_bytes);

        for (std::streamsize i = 0; i < got; ++i) {
            std::uint8_t s = static_cast<std::uint8_t>(static_cast<unsigned char>(buf[static_cast<std::size_t>(i)]));

            std::uint64_t range = static_cast<std::uint64_t>(high - low) + 1ULL;
            std::uint64_t tot = model.total();
            std::uint64_t sym_lo = model.cumLo(s);
            std::uint64_t sym_hi = model.cumHi(s);

            std::uint32_t new_low = static_cast<std::uint32_t>(low + (range * sym_lo) / tot);
            std::uint32_t new_high = static_cast<std::uint32_t>(low + (range * sym_hi) / tot - 1ULL);

            low = new_low;
            high = new_high;

            for (;;) {
                if (high < HALF) {
                    outBitPlusUnderflow(false);
                } else if (low >= HALF) {
                    outBitPlusUnderflow(true);
                    low -= HALF;
                    high -= HALF;
                } else if (low >= Q1 && high < Q3) {
                    underflow++;
                    low -= Q1;
                    high -= Q1;
                } else {
                    break;
                }
                low <<= 1;
                high = (high << 1) | 1u;
            }

            model.update(s);
        }
    }

    underflow++;
    if (low < Q1) outBitPlusUnderflow(false);
    else outBitPlusUnderflow(true);

    bw.flush();

    std::uint64_t bit_len = bw.bitLength();
    std::uint64_t payload_size = bw.bytesWritten();

    out.seekp(bitlen_pos);
    writeU64(out, bit_len);
    out.seekp(payload_pos);
    writeU64(out, payload_size);

    out.seekp(payload_start + static_cast<std::streamoff>(payload_size));
    if (!out) throw std::runtime_error("Failed while finalizing output");
}
