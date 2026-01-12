#pragma once
#include <array>
#include <cstdint>
#include <stdexcept>

class CumFreq {
public:
    std::array<std::uint64_t, 257> cum{};
    std::uint64_t total = 0;

    static CumFreq fromCounts(const std::array<std::uint64_t, 256>& counts) {
        CumFreq cf;
        cf.cum[0] = 0;
        for (int i = 0; i < 256; ++i) cf.cum[i + 1] = cf.cum[i] + counts[i];
        cf.total = cf.cum[256];
        if (cf.total == 0) throw std::runtime_error("Empty input: cannot build cumulative frequencies");
        return cf;
    }

    int findSymbol(std::uint64_t scaled) const {
        int lo = 0, hi = 255;
        while (lo < hi) {
            int mid = (lo + hi) / 2;
            if (scaled < cum[mid + 1]) hi = mid;
            else lo = mid + 1;
        }
        return lo;
    }
};
