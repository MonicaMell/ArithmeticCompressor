#pragma once
#include <cstdint>
#include <vector>
#include <stdexcept>

class BitWriter {
public:
    void putBit(bool b) {
        if (bit_pos_ == 0) buffer_.push_back(0);
        if (b) buffer_.back() |= static_cast<std::uint8_t>(1u << (7 - bit_pos_));
        bit_pos_ = (bit_pos_ + 1) & 7u;
        bit_len_++;
    }

    void putBits(std::uint32_t v, int n) {
        for (int i = n - 1; i >= 0; --i) putBit((v >> i) & 1u);
    }

    const std::vector<std::uint8_t>& bytes() const { return buffer_; }
    std::uint64_t bitLength() const { return bit_len_; }

private:
    std::vector<std::uint8_t> buffer_;
    std::uint8_t bit_pos_ = 0;
    std::uint64_t bit_len_ = 0;
};

class BitReader {
public:
    BitReader(const std::vector<std::uint8_t>& buf, std::uint64_t bit_len)
        : buffer_(buf), bit_len_(bit_len) {}

    bool getBit() {
        if (pos_ >= bit_len_) return false;
        std::uint64_t byte_i = pos_ / 8;
        std::uint8_t bit_i = static_cast<std::uint8_t>(pos_ % 8);
        std::uint8_t byte = buffer_.at(static_cast<std::size_t>(byte_i));
        bool b = (byte >> (7 - bit_i)) & 1u;
        pos_++;
        return b;
    }

    std::uint32_t getBits(int n) {
        std::uint32_t v = 0;
        for (int i = 0; i < n; ++i) v = (v << 1) | (getBit() ? 1u : 0u);
        return v;
    }

private:
    const std::vector<std::uint8_t>& buffer_;
    std::uint64_t bit_len_;
    std::uint64_t pos_ = 0;
};
