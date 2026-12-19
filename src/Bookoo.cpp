#include "Bookoo.h"
#include <cctype>
#include <cstring>

namespace bookoo {

static constexpr uint8_t PRODUCT      = 0x03;
static constexpr uint8_t TYPE_COMMAND = 0x0A;
static constexpr uint8_t TYPE_WEIGHT  = 0x0B;

static uint8_t xorSum(const uint8_t* p, size_t n) {
  uint8_t x = 0;
  for (size_t i = 0; i < n; i++) x ^= p[i];
  return x;
}

bool isBookooName(const char* name) {
  for (const char* p = "BOOKOO"; *p; p++, name++) {
    if (toupper((unsigned char)*name) != *p) return false;
  }
  return true;
}

void encodeCommand(uint8_t out[COMMAND_LEN], uint8_t cmd, uint8_t d1, uint8_t d2) {
  out[0] = PRODUCT;
  out[1] = TYPE_COMMAND;
  out[2] = cmd;
  out[3] = d1;
  out[4] = d2;
  out[5] = xorSum(out, COMMAND_LEN - 1);
}

bool Parser::feed(const uint8_t* data, size_t len, Reading& out) {
  if (len > sizeof(buf_)) return false;
  if (len_ + len > sizeof(buf_)) len_ = 0;
  memcpy(buf_ + len_, data, len);
  len_ += len;

  bool got = false;
  size_t pos = 0;
  while (len_ - pos >= FRAME_LEN) {
    const uint8_t* f = buf_ + pos;
    if (f[0] != PRODUCT || xorSum(f, FRAME_LEN - 1) != f[FRAME_LEN - 1]) { pos++; continue; }
    // Other valid types (0C firmware version, 0D auto mode events, 0F powder weight)
    // are not used here.
    if (f[1] == TYPE_WEIGHT) {
      int32_t hundredths = ((int32_t)f[7] << 16) | ((int32_t)f[8] << 8) | f[9];
      out.grams = hundredths / 100.0f;
      if (f[6] == '-' || f[6] == 0x01) out.grams = -out.grams;
      out.battery = f[13] <= 100 ? f[13] : -1;
      got = true;
    }
    pos += FRAME_LEN;
  }
  memmove(buf_, buf_ + pos, len_ - pos);
  len_ -= pos;
  return got;
}

}  // namespace bookoo
