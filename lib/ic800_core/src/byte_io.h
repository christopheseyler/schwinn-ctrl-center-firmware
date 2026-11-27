// Lecture / écriture little-endian bornées, utilisées par les encodages BLE.
#pragma once

#include <cstddef>
#include <cstdint>

namespace ic800 {

class LeWriter {
 public:
  LeWriter(uint8_t* buf, size_t cap) : buf_(buf), cap_(cap) {}

  void u8(uint8_t v) { put(v); }
  void u16(uint16_t v) {
    put(v & 0xFFu);
    put(v >> 8);
  }
  void s16(int16_t v) { u16(static_cast<uint16_t>(v)); }
  void u24(uint32_t v) {
    put(v & 0xFFu);
    put((v >> 8) & 0xFFu);
    put((v >> 16) & 0xFFu);
  }
  void u32(uint32_t v) {
    u16(static_cast<uint16_t>(v & 0xFFFFu));
    u16(static_cast<uint16_t>(v >> 16));
  }

  size_t size() const { return len_; }
  bool overflow() const { return overflow_; }
  // Taille écrite, ou 0 si le tampon était trop petit.
  size_t result() const { return overflow_ ? 0 : len_; }

 private:
  void put(uint32_t b) {
    if (len_ < cap_) {
      buf_[len_++] = static_cast<uint8_t>(b);
    } else {
      overflow_ = true;
    }
  }

  uint8_t* buf_;
  size_t cap_;
  size_t len_ = 0;
  bool overflow_ = false;
};

class LeReader {
 public:
  LeReader(const uint8_t* buf, size_t len) : buf_(buf), len_(len) {}

  uint8_t u8() { return static_cast<uint8_t>(get()); }
  uint16_t u16() {
    uint32_t lo = get();
    uint32_t hi = get();
    return static_cast<uint16_t>(lo | (hi << 8));
  }
  int16_t s16() { return static_cast<int16_t>(u16()); }
  uint32_t u24() {
    uint32_t b0 = get();
    uint32_t b1 = get();
    uint32_t b2 = get();
    return b0 | (b1 << 8) | (b2 << 16);
  }
  uint32_t u32() {
    uint32_t lo = u16();
    uint32_t hi = u16();
    return lo | (hi << 16);
  }

  size_t remaining() const { return pos_ <= len_ ? len_ - pos_ : 0; }
  // Faux si une lecture a dépassé la fin des données.
  bool ok() const { return !underflow_; }

 private:
  uint32_t get() {
    if (pos_ < len_) return buf_[pos_++];
    underflow_ = true;
    return 0;
  }

  const uint8_t* buf_;
  size_t len_;
  size_t pos_ = 0;
  bool underflow_ = false;
};

}  // namespace ic800
