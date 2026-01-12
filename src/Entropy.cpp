#include "Entropy.h"
#include <cmath>

long double Entropy::shannonBitsPerSymbol(const std::array<std::uint64_t, 256>& counts) {
    long double total = 0.0L;
    for (auto c : counts) total += static_cast<long double>(c);
    if (total == 0.0L) return 0.0L;

    long double H = 0.0L;
    for (auto c : counts) {
        if (c == 0) continue;
        long double p = static_cast<long double>(c) / total;
        H -= p * (std::log(p) / std::log(2.0L));
    }
    return H;
}
