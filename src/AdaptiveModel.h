#pragma once
#include <array>
#include <cstdint>

class AdaptiveModel {
public:
    AdaptiveModel() {
        bit_.fill(0);
        freq_.fill(1);
        total_ = 0;
        for (int i = 0; i < 256; ++i) add(i, 1);
    }

    std::uint64_t total() const { return total_; }

    std::uint64_t cumLo(int sym) const { return sum(sym); }
    std::uint64_t cumHi(int sym) const { return sum(sym + 1); }

    int findSymbol(std::uint64_t scaled) const {
        int idx = 0;
        std::uint64_t bitMask = 1;
        while ((bitMask << 1) <= 256) bitMask <<= 1;

        std::uint64_t acc = 0;
        for (; bitMask != 0; bitMask >>= 1) {
            int next = idx + static_cast<int>(bitMask);
            if (next <= 256 && acc + bit_[next] <= scaled) {
                idx = next;
                acc += bit_[next];
            }
        }
        if (idx >= 256) idx = 255;
        return idx;
    }

    void update(int sym) {
        add(sym, 1);
        freq_[sym]++;

        if (total_ >= (1u << 20)) {
            bit_.fill(0);
            total_ = 0;

            for (int i = 0; i < 256; ++i) {
                std::uint64_t nf = (freq_[i] + 1) / 2;
                if (nf == 0) nf = 1;
                freq_[i] = nf;
                add(i, nf);
            }
        }
    }

private:
    std::array<std::uint64_t, 256> freq_{};
    std::array<std::uint64_t, 257> bit_{};
    std::uint64_t total_ = 0;

    void add(int sym, std::uint64_t delta) {
        int i = sym + 1;
        total_ += delta;
        for (; i <= 256; i += i & -i) bit_[i] += delta;
    }

    std::uint64_t sum(int symCount) const {
        std::uint64_t s = 0;
        int i = symCount;
        for (; i > 0; i -= i & -i) s += bit_[i];
        return s;
    }
};
