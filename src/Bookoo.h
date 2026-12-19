#pragma once
#include <cstddef>
#include <cstdint>

// BOOKOO Themis Ultra protocol: frame decoding and command encoding, without any
// Bluetooth code so it can be tested on a computer (see test/test_bookoo).
// Official description:
// https://github.com/BooKooCode/OpenSource/blob/main/bookoo_ultra_scale/protocols.md
//
// GATT service 0x0FFE: weight notifications on 0xFF11, commands written to 0xFF12.
//
// Weight frame, 20 bytes, multi-byte values are big endian:
//    0     product (03)            10     flow sign ('+' / '-')
//    1     type (0B = weight)      11-12  flow * 100 (g/s)
//    2-4   timer (ms)              13     battery (%)
//    5     unit shown on scale     14-15  standby time (min * 10)
//    6     weight sign             16-18  beep level, flow smoothing, 00
//    7-9   weight * 100 (g)        19     XOR of bytes 0-18
// The weight is always in grams, whatever unit the scale shows.
//
// Command, 6 bytes: 03 0A <cmd> <d1> <d2> <XOR of the first five>.
namespace bookoo {

constexpr uint16_t SERVICE_UUID = 0x0FFE;
constexpr uint16_t NOTIFY_UUID  = 0xFF11;
constexpr uint16_t WRITE_UUID   = 0xFF12;

constexpr size_t FRAME_LEN   = 20;
constexpr size_t COMMAND_LEN = 6;

// The scale only acts on the timer commands in its timing and ratio modes.
enum Command : uint8_t {
  CMD_TARE        = 0x01,
  CMD_TIMER_START = 0x04,
  CMD_TIMER_STOP  = 0x05,
  CMD_TIMER_RESET = 0x06,
};

struct Reading {
  float grams;
  int   battery;   // percent, -1 = not valid in this frame
};

// True for advertised names like "BOOKOO_SC_U 123456".
bool isBookooName(const char* name);

void encodeCommand(uint8_t out[COMMAND_LEN], uint8_t cmd, uint8_t d1 = 0, uint8_t d2 = 0);

// Collects notification data and finds complete frames in it. Frames may be split or
// joined. Data with a wrong checksum is skipped until the next valid frame.
class Parser {
 public:
  void reset() { len_ = 0; }
  // Returns true when `data` completed at least one weight frame; `out` is the newest.
  bool feed(const uint8_t* data, size_t len, Reading& out);

 private:
  uint8_t buf_[128];
  size_t  len_ = 0;
};

}  // namespace bookoo
