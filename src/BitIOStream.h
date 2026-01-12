#pragma once
#include <cstdint>
#include <istream>
#include <ostream>
#include <stdexcept>

class StreamBitWriter {
public:
    explicit StreamBitWriter(std::ostream& os) : os_(os) {}

    void putBit(bool b) {
        cur_ = static_cast<std::uint8_t>((cur_ << 1) | (b ? 1 : 0));
        bits_in_cur_++;
        bit_len_++;
        if (bits_in_cur_ == 8) flushByte();
    }

    void flush() {
        if (bits_in_cur_ != 0) {
            cur_ <<= (8 - bits_in_cur_);
            flushByte();
        }
        os_.flush();
    }

    std::uint64_t bitLength() const { return bit_len_; }
    std::uint64_t bytesWritten() const { return bytes_written_; }

private:
    std::ostream& os_;
    std::uint8_t cur_ = 0;
    int bits_in_cur_ = 0;
    std::uint64_t bit_len_ = 0;
    std::uint64_t bytes_written_ = 0;

    void flushByte() {
        os_.put(static_cast<char>(cur_));
        if (!os_) throw std::runtime_error("StreamBitWriter write failed");
        bytes_written_++;
        cur_ = 0;
        bits_in_cur_ = 0;
    }
};

class StreamBitReader {
public:
    StreamBitReader(std::istream& is, std::uint64_t bit_len) : is_(is), bit_len_(bit_len) {}

    bool getBit() {
        if (bits_read_ >= bit_len_) return false;
        if (bits_left_ == 0) refill();
        bool b = ((cur_ >> 7) & 1) != 0;
        cur_ <<= 1;
        bits_left_--;
        bits_read_++;
        return b;
    }

    std::uint32_t getBits32() {
        std::uint32_t x = 0;
        for (int i = 0; i < 32; ++i) {
            x = (x << 1) | (getBit() ? 1u : 0u);
        }
        return x;
    }

private:
    std::istream& is_;
    std::uint64_t bit_len_ = 0;
    std::uint64_t bits_read_ = 0;
    std::uint8_t cur_ = 0;
    int bits_left_ = 0;

    void refill() {
        int c = is_.get();
        if (c == EOF) throw std::runtime_error("StreamBitReader EOF");
        cur_ = static_cast<std::uint8_t>(c);
        bits_left_ = 8;
    }
};
