#include "Huffman.h"
#include <queue>
#include <vector>

struct HuffNode {
    std::uint64_t w;
    int left;
    int right;
};

HuffmanStats Huffman::compute(const std::array<std::uint64_t, 256>& counts) {
    std::uint64_t total_sym = 0;
    int active = 0;
    for (auto c : counts) {
        total_sym += c;
        if (c > 0) active++;
    }
    if (total_sym == 0) return {};

    if (active == 1) {
        HuffmanStats st;
        st.total_bits = total_sym;
        st.avg_bits_per_symbol = 1.0L;
        return st;
    }

    std::vector<HuffNode> nodes;
    nodes.reserve(512);

    struct Item {
        std::uint64_t w;
        int idx;
    };
    struct Cmp {
        bool operator()(const Item& a, const Item& b) const { return a.w > b.w; }
    };

    std::priority_queue<Item, std::vector<Item>, Cmp> pq;

    std::vector<int> symNode(256, -1);
    for (int i = 0; i < 256; ++i) {
        if (counts[i] == 0) continue;
        int idx = static_cast<int>(nodes.size());
        nodes.push_back(HuffNode{counts[i], -1, -1});
        symNode[i] = idx;
        pq.push(Item{counts[i], idx});
    }

    while (pq.size() > 1) {
        auto a = pq.top(); pq.pop();
        auto b = pq.top(); pq.pop();
        int idx = static_cast<int>(nodes.size());
        nodes.push_back(HuffNode{a.w + b.w, a.idx, b.idx});
        pq.push(Item{nodes[idx].w, idx});
    }

    int root = pq.top().idx;

    std::array<int, 256> depth{};
    depth.fill(0);

    std::vector<std::pair<int,int>> st;
    st.push_back({root, 0});
    while (!st.empty()) {
        auto [u, d] = st.back();
        st.pop_back();
        const auto& nd = nodes[u];
        if (nd.left == -1 && nd.right == -1) {
            for (int s = 0; s < 256; ++s) {
                if (symNode[s] == u) {
                    depth[s] = d;
                    break;
                }
            }
        } else {
            if (nd.left != -1) st.push_back({nd.left, d + 1});
            if (nd.right != -1) st.push_back({nd.right, d + 1});
        }
    }

    std::uint64_t total_bits = 0;
    for (int s = 0; s < 256; ++s) {
        if (counts[s] == 0) continue;
        total_bits += counts[s] * static_cast<std::uint64_t>(depth[s]);
    }

    HuffmanStats out;
    out.total_bits = total_bits;
    out.avg_bits_per_symbol = static_cast<long double>(total_bits) / static_cast<long double>(total_sym);
    return out;
}
