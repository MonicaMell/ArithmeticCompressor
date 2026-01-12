#include "SymbolModel.h"
#include "ArithmeticEncoder.h"
#include "ArithmeticDecoder.h"
#include "Entropy.h"
#include "Huffman.h"
#include "Memory.h"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>

static void usage() {
    std::cout
        << "Usage:\n"
        << "  ac encode <input_file> <output_file.ac>\n"
        << "  ac decode <input_file.ac> <output_file>\n"
        << "  ac encode-adaptive <input_file> <output_file.ac>\n"
        << "  ac decode-adaptive <input_file.ac> <output_file>\n"
        << "  ac encode-adaptive-stream <input_file> <output_file.ac>\n"
        << "  ac decode-stream <input_file.ac> <output_file>\n"
        << "  ac eval <input_file> <output_report.txt>\n"
        << "  ac eval-adaptive <input_file> <output_report.txt>\n"
        << "  ac eval-stream <input_file> <output_report.txt>\n"
        << "  ac --help\n";
}

static long double bps(std::uint64_t bits, std::uint64_t symbols) {
    if (symbols == 0) return 0.0L;
    return static_cast<long double>(bits) / static_cast<long double>(symbols);
}

static std::uint64_t fileSize(const std::string& path) {
    return static_cast<std::uint64_t>(std::filesystem::file_size(path));
}

static void writeEvalReport(const std::string& inPath,
                            const std::string& outPath,
                            std::uint64_t input_bytes,
                            long double H,
                            const HuffmanStats& hst,
                            const EncodedPackage& pkg,
                            std::uint64_t compressed_bytes,
                            bool ok,
                            long long dt_entropy,
                            long long dt_huff,
                            long long dt_ac_enc,
                            long long dt_ac_dec,
                            std::uint64_t rss0,
                            std::uint64_t rss_after,
                            std::uint64_t rss_peak,
                            const std::string& modeName) {
    std::ofstream rep(outPath);
    if (!rep) throw std::runtime_error("Cannot open report file: " + outPath);

    rep << "Performance & Efficiency Evaluation (" << modeName << ")\n";
    rep << "Input file: " << inPath << "\n";
    rep << "Input size (bytes): " << input_bytes << "\n";
    rep << "Compressed size (bytes): " << compressed_bytes << "\n";
    rep << std::fixed << std::setprecision(6);
    rep << "Compression ratio (compressed/input): "
        << (input_bytes == 0 ? 0.0 : (static_cast<double>(compressed_bytes) / static_cast<double>(input_bytes))) << "\n\n";

    rep << "Entropy H (bits/symbol): " << static_cast<double>(H) << "\n";
    rep << "Huffman avg length (bits/symbol): " << static_cast<double>(hst.avg_bits_per_symbol) << "\n";
    rep << "Arithmetic avg length (bits/symbol): " << static_cast<double>(bps(pkg.bit_len, pkg.original_size)) << "\n\n";

    rep << "Huffman total bits: " << hst.total_bits << "\n";
    rep << "Arithmetic total bits: " << pkg.bit_len << "\n";
    rep << "Arithmetic payload bytes: " << pkg.payload.size() << "\n\n";

    rep << "Correctness (decode==input): " << (ok ? "PASS" : "FAIL") << "\n\n";

    rep << "Runtime (microseconds):\n";
    rep << "  Entropy: " << dt_entropy << "\n";
    rep << "  Huffman: " << dt_huff << "\n";
    rep << "  Arithmetic encode: " << dt_ac_enc << "\n";
    rep << "  Arithmetic decode: " << dt_ac_dec << "\n\n";

    rep << "Memory (RSS bytes):\n";
    rep << "  Before: " << rss0 << "\n";
    rep << "  After:  " << rss_after << "\n";
    rep << "  Peak (sampled): " << rss_peak << "\n";
}

static std::string tmpDecodedPath() {
    auto dir = std::filesystem::temp_directory_path();
    auto p = dir / "ac_eval_stream_decoded.bin";
    return p.string();
}

int main(int argc, char** argv) {
    try {
        if (argc == 2) {
            std::string cmd = argv[1];
            if (cmd == "--help" || cmd == "help" || cmd == "-h") {
                usage();
                return 0;
            }
            usage();
            return 1;
        }

        if (argc != 4) {
            usage();
            return 1;
        }

        std::string cmd = argv[1];
        std::string inPath = argv[2];
        std::string outPath = argv[3];

        if (cmd == "encode") {
            auto data = SymbolModel::readAllBytes(inPath);

            auto t0 = std::chrono::steady_clock::now();
            auto pkg = ArithmeticEncoder::encodeStatic(data);
            auto t1 = std::chrono::steady_clock::now();

            ArithmeticEncoder::save(pkg, outPath);
            auto t2 = std::chrono::steady_clock::now();

            auto dt_encode = std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();
            auto dt_save = std::chrono::duration_cast<std::chrono::microseconds>(t2 - t1).count();

            std::cout << "Static encoded " << pkg.original_size << " bytes -> " << outPath << "\n";
            std::cout << "Bits written: " << pkg.bit_len << " (" << std::fixed << std::setprecision(4)
                      << bps(pkg.bit_len, pkg.original_size) << " bits/byte)\n";
            std::cout << "Encode time: " << dt_encode << " us, Save time: " << dt_save << " us\n";
        } else if (cmd == "encode-adaptive") {
            auto data = SymbolModel::readAllBytes(inPath);

            auto t0 = std::chrono::steady_clock::now();
            auto pkg = ArithmeticEncoder::encodeAdaptive(data);
            auto t1 = std::chrono::steady_clock::now();

            ArithmeticEncoder::save(pkg, outPath);
            auto t2 = std::chrono::steady_clock::now();

            auto dt_encode = std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();
            auto dt_save = std::chrono::duration_cast<std::chrono::microseconds>(t2 - t1).count();

            std::cout << "Adaptive encoded " << pkg.original_size << " bytes -> " << outPath << "\n";
            std::cout << "Bits written: " << pkg.bit_len << " (" << std::fixed << std::setprecision(4)
                      << bps(pkg.bit_len, pkg.original_size) << " bits/byte)\n";
            std::cout << "Encode time: " << dt_encode << " us, Save time: " << dt_save << " us\n";
        } else if (cmd == "encode-adaptive-stream") {
            ArithmeticEncoder::encodeAdaptiveStream(inPath, outPath);
            std::cout << "Adaptive streaming encoded -> " << outPath << "\n";
        } else if (cmd == "decode") {
            auto t0 = std::chrono::steady_clock::now();
            auto pkg = ArithmeticDecoder::load(inPath);
            auto t1 = std::chrono::steady_clock::now();
            auto data = ArithmeticDecoder::decodeAuto(pkg);
            auto t2 = std::chrono::steady_clock::now();

            ArithmeticDecoder::saveBytes(data, outPath);
            auto t3 = std::chrono::steady_clock::now();

            auto dt_load = std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();
            auto dt_decode = std::chrono::duration_cast<std::chrono::microseconds>(t2 - t1).count();
            auto dt_save = std::chrono::duration_cast<std::chrono::microseconds>(t3 - t2).count();

            std::cout << "Decoded " << data.size() << " bytes -> " << outPath << "\n";
            std::cout << "Load time: " << dt_load << " us, Decode time: " << dt_decode << " us, Save time: " << dt_save << " us\n";
        } else if (cmd == "decode-adaptive") {
            auto t0 = std::chrono::steady_clock::now();
            auto pkg = ArithmeticDecoder::load(inPath);
            auto t1 = std::chrono::steady_clock::now();
            auto data = ArithmeticDecoder::decodeAdaptive(pkg);
            auto t2 = std::chrono::steady_clock::now();

            ArithmeticDecoder::saveBytes(data, outPath);
            auto t3 = std::chrono::steady_clock::now();

            auto dt_load = std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();
            auto dt_decode = std::chrono::duration_cast<std::chrono::microseconds>(t2 - t1).count();
            auto dt_save = std::chrono::duration_cast<std::chrono::microseconds>(t3 - t2).count();

            std::cout << "Adaptive decoded " << data.size() << " bytes -> " << outPath << "\n";
            std::cout << "Load time: " << dt_load << " us, Decode time: " << dt_decode << " us, Save time: " << dt_save << " us\n";
        } else if (cmd == "decode-stream") {
            ArithmeticDecoder::decodeStream(inPath, outPath);
            std::cout << "Streaming decoded -> " << outPath << "\n";
        } else if (cmd == "eval" || cmd == "eval-adaptive") {
            bool adaptive = (cmd == "eval-adaptive");

            auto data = SymbolModel::readAllBytes(inPath);
            auto counts = SymbolModel::countBytes(data);

            std::uint64_t input_bytes = static_cast<std::uint64_t>(data.size());

            std::uint64_t rss0 = Memory::currentRSSBytes();

            auto t0 = std::chrono::steady_clock::now();
            long double H = Entropy::shannonBitsPerSymbol(counts);
            auto t1 = std::chrono::steady_clock::now();
            auto hst = Huffman::compute(counts);
            auto t2 = std::chrono::steady_clock::now();

            EncodedPackage pkg;
            if (adaptive) pkg = ArithmeticEncoder::encodeAdaptive(data);
            else pkg = ArithmeticEncoder::encodeStatic(data);

            auto t3 = std::chrono::steady_clock::now();

            std::vector<std::uint8_t> decoded;
            if (adaptive) decoded = ArithmeticDecoder::decodeAdaptive(pkg);
            else decoded = ArithmeticDecoder::decodeStatic(pkg);

            auto t4 = std::chrono::steady_clock::now();

            std::uint64_t rss_after = Memory::currentRSSBytes();

            bool ok = (decoded == data);

            auto dt_entropy = std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();
            auto dt_huff = std::chrono::duration_cast<std::chrono::microseconds>(t2 - t1).count();
            auto dt_ac_enc = std::chrono::duration_cast<std::chrono::microseconds>(t3 - t2).count();
            auto dt_ac_dec = std::chrono::duration_cast<std::chrono::microseconds>(t4 - t3).count();

            std::uint64_t compressed_bytes = static_cast<std::uint64_t>(pkg.payload.size());
            std::uint64_t rss_peak = rss_after;
            if (rss0 > rss_peak) rss_peak = rss0;

            writeEvalReport(inPath, outPath, input_bytes, H, hst, pkg, compressed_bytes, ok,
                            dt_entropy, dt_huff, dt_ac_enc, dt_ac_dec, rss0, rss_after, rss_peak,
                            adaptive ? "Adaptive Arithmetic Coding" : "Static Arithmetic Coding");

            std::cout << "Wrote evaluation report -> " << outPath << "\n";
        } else if (cmd == "eval-stream") {
            auto data = SymbolModel::readAllBytes(inPath);
            auto counts = SymbolModel::countBytes(data);
            std::uint64_t input_bytes = static_cast<std::uint64_t>(data.size());

            std::uint64_t rss0 = Memory::currentRSSBytes();
            std::uint64_t peak = rss0;

            auto t0 = std::chrono::steady_clock::now();
            long double H = Entropy::shannonBitsPerSymbol(counts);
            auto t1 = std::chrono::steady_clock::now();
            auto hst = Huffman::compute(counts);
            auto t2 = std::chrono::steady_clock::now();

            std::string tmpDecoded = tmpDecodedPath();

            auto t_enc0 = std::chrono::steady_clock::now();
            ArithmeticEncoder::encodeAdaptiveStream(inPath, outPath, &peak);
            auto t_enc1 = std::chrono::steady_clock::now();

            auto t_dec0 = std::chrono::steady_clock::now();
            ArithmeticDecoder::decodeStream(outPath, tmpDecoded, &peak);
            auto t_dec1 = std::chrono::steady_clock::now();

            auto pkg = ArithmeticDecoder::load(outPath);

            auto decoded = SymbolModel::readAllBytes(tmpDecoded);
            bool ok = (decoded == data);

            std::uint64_t rss_after = Memory::currentRSSBytes();
            if (rss_after > peak) peak = rss_after;

            auto dt_entropy = std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();
            auto dt_huff = std::chrono::duration_cast<std::chrono::microseconds>(t2 - t1).count();
            auto dt_ac_enc = std::chrono::duration_cast<std::chrono::microseconds>(t_enc1 - t_enc0).count();
            auto dt_ac_dec = std::chrono::duration_cast<std::chrono::microseconds>(t_dec1 - t_dec0).count();

            std::uint64_t compressed_bytes = fileSize(outPath);

            writeEvalReport(inPath, outPath + ".report.txt", input_bytes, H, hst, pkg, compressed_bytes, ok,
                            dt_entropy, dt_huff, dt_ac_enc, dt_ac_dec, rss0, rss_after, peak,
                            "Adaptive Arithmetic Coding (Streaming)");

            std::error_code ec;
            std::filesystem::remove(tmpDecoded, ec);

            std::cout << "Wrote streaming evaluation report -> " << outPath << ".report.txt\n";
        } else {
            usage();
            return 1;
        }

        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 2;
    }
}
