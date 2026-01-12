#include "SymbolModel.h"
#include <fstream>
#include <stdexcept>

std::vector<std::uint8_t> SymbolModel::readAllBytes(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("Cannot open input file: " + path);

    in.seekg(0, std::ios::end);
    std::streamoff n = in.tellg();
    if (n < 0) n = 0;
    in.seekg(0, std::ios::beg);

    std::vector<std::uint8_t> data(static_cast<std::size_t>(n));
    if (!data.empty()) in.read(reinterpret_cast<char*>(data.data()), n);
    return data;
}

SymbolModel::Counts SymbolModel::countBytes(const std::vector<std::uint8_t>& data) {
    Counts c{};
    c.fill(0);
    for (std::uint8_t b : data) c[b]++;
    return c;
}

long double SymbolModel::totalCount(const Counts& c) {
    long double s = 0.0L;
    for (auto v : c) s += static_cast<long double>(v);
    return s;
}

std::array<long double, 256> SymbolModel::probabilities(const Counts& c) {
    std::array<long double, 256> p{};
    long double tot = totalCount(c);
    if (tot == 0.0L) {
        p.fill(0.0L);
        return p;
    }
    for (int i = 0; i < 256; i++) {
        p[i] = static_cast<long double>(c[i]) / tot;
    }
    return p;
}
