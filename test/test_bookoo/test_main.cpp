// Unit tests for the BOOKOO Themis Ultra protocol.
//   pio test -e test
#include <unity.h>
#include <cstring>
#include "Bookoo.cpp"   // the code under test, built into this test program

using namespace bookoo;

// Recorded from a Themis Ultra: 0.00 g and -0.10 g, battery 80 %
static const uint8_t ZERO[FRAME_LEN]  = {0x03, 0x0B, 0x00, 0x07, 0x6C, 0x01, 0x2B, 0x00, 0x00, 0x00,
                                         0x2D, 0x00, 0x01, 0x50, 0x00, 0x96, 0x01, 0x00, 0x00, 0xA2};
static const uint8_t MINUS[FRAME_LEN] = {0x03, 0x0B, 0x00, 0x01, 0x2C, 0x01, 0x2D, 0x00, 0x00, 0x0A,
                                         0x2D, 0x00, 0x13, 0x50, 0x00, 0x96, 0x01, 0x00, 0x00, 0xFA};

static void makeFrame(uint8_t* f, uint32_t hundredths, char sign, uint8_t battery = 80, uint8_t type = 0x0B) {
  memset(f, 0, FRAME_LEN);
  f[0] = 0x03; f[1] = type; f[5] = 0x01; f[6] = (uint8_t)sign;
  f[7] = hundredths >> 16; f[8] = hundredths >> 8; f[9] = hundredths;
  f[10] = '+'; f[13] = battery;
  for (size_t i = 0; i < FRAME_LEN - 1; i++) f[FRAME_LEN - 1] ^= f[i];
}

static Parser parser;
static Reading r;
void setUp() { parser.reset(); r = {-999, -999}; }
void tearDown() {}

static void test_recorded_frames() {
  TEST_ASSERT_TRUE(parser.feed(ZERO, FRAME_LEN, r));
  TEST_ASSERT_EQUAL_FLOAT(0, r.grams);
  TEST_ASSERT_EQUAL(80, r.battery);
  TEST_ASSERT_TRUE(parser.feed(MINUS, FRAME_LEN, r));
  TEST_ASSERT_EQUAL_FLOAT(-0.1f, r.grams);
}

static void test_large_weight_uses_all_three_bytes() {
  uint8_t f[FRAME_LEN];
  makeFrame(f, 200050, '+');
  TEST_ASSERT_TRUE(parser.feed(f, FRAME_LEN, r));
  TEST_ASSERT_EQUAL_FLOAT(2000.5f, r.grams);
}

static void test_invalid_battery_is_reported_as_unknown() {
  uint8_t f[FRAME_LEN];
  makeFrame(f, 100, '+', 255);
  TEST_ASSERT_TRUE(parser.feed(f, FRAME_LEN, r));
  TEST_ASSERT_EQUAL(-1, r.battery);
}

static void test_wrong_checksum_is_ignored() {
  uint8_t f[FRAME_LEN];
  makeFrame(f, 1800, '+');
  f[8] ^= 0x40;
  TEST_ASSERT_FALSE(parser.feed(f, FRAME_LEN, r));
  TEST_ASSERT_EQUAL_FLOAT(-999, r.grams);
}

static void test_split_frame() {
  uint8_t f[FRAME_LEN];
  makeFrame(f, 3612, '+');
  TEST_ASSERT_FALSE(parser.feed(f, 7, r));
  TEST_ASSERT_TRUE(parser.feed(f + 7, FRAME_LEN - 7, r));
  TEST_ASSERT_EQUAL_FLOAT(36.12f, r.grams);
}

static void test_joined_frames_give_the_newest() {
  uint8_t f[2 * FRAME_LEN];
  makeFrame(f, 100, '+');
  makeFrame(f + FRAME_LEN, 250, '+');
  TEST_ASSERT_TRUE(parser.feed(f, sizeof(f), r));
  TEST_ASSERT_EQUAL_FLOAT(2.5f, r.grams);
}

static void test_recovers_after_garbage() {
  uint8_t f[FRAME_LEN + 5] = {0x03, 0x0B, 0xFF, 0x03, 0x00};
  makeFrame(f + 5, 1234, '+');
  TEST_ASSERT_TRUE(parser.feed(f, sizeof(f), r));
  TEST_ASSERT_EQUAL_FLOAT(12.34f, r.grams);
}

static void test_other_frame_types_are_not_weight() {
  uint8_t f[FRAME_LEN];
  const uint8_t types[] = {0x0C, 0x0D, 0x0F};
  for (uint8_t t : types) {
    makeFrame(f, 500, '+', 80, t);
    TEST_ASSERT_FALSE(parser.feed(f, FRAME_LEN, r));
  }
  TEST_ASSERT_TRUE(parser.feed(ZERO, FRAME_LEN, r));   // and they don't disturb the next one
}

static void test_endless_garbage_does_not_overflow() {
  uint8_t junk[200];
  memset(junk, 0x03, sizeof(junk));
  for (int i = 0; i < 100; i++) parser.feed(junk, 1 + i % 120, r);
  TEST_ASSERT_FALSE(parser.feed(junk, sizeof(junk), r));   // larger than the buffer
  parser.reset();
  TEST_ASSERT_TRUE(parser.feed(ZERO, FRAME_LEN, r));
}

static void test_commands() {
  uint8_t b[COMMAND_LEN];
  const uint8_t tare[]  = {0x03, 0x0A, 0x01, 0x00, 0x00, 0x08};
  const uint8_t start[] = {0x03, 0x0A, 0x04, 0x00, 0x00, 0x0D};
  const uint8_t stop[]  = {0x03, 0x0A, 0x05, 0x00, 0x00, 0x0C};
  const uint8_t reset[] = {0x03, 0x0A, 0x06, 0x00, 0x00, 0x0F};
  encodeCommand(b, CMD_TARE);        TEST_ASSERT_EQUAL_HEX8_ARRAY(tare, b, COMMAND_LEN);
  encodeCommand(b, CMD_TIMER_START); TEST_ASSERT_EQUAL_HEX8_ARRAY(start, b, COMMAND_LEN);
  encodeCommand(b, CMD_TIMER_STOP);  TEST_ASSERT_EQUAL_HEX8_ARRAY(stop, b, COMMAND_LEN);
  encodeCommand(b, CMD_TIMER_RESET); TEST_ASSERT_EQUAL_HEX8_ARRAY(reset, b, COMMAND_LEN);
}

static void test_command_with_data_bytes() {
  uint8_t b[COMMAND_LEN];
  const uint8_t beep3[] = {0x03, 0x0A, 0x02, 0x00, 0x03, 0x08};
  encodeCommand(b, 0x02, 0x00, 0x03);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(beep3, b, COMMAND_LEN);
}

static void test_negative_sign_as_flag_01() {
  uint8_t f[FRAME_LEN];
  makeFrame(f, 7, 0x01);
  TEST_ASSERT_TRUE(parser.feed(f, FRAME_LEN, r));
  TEST_ASSERT_EQUAL_FLOAT(-0.07f, r.grams);
}

static void test_wrong_product_is_ignored() {
  uint8_t f[FRAME_LEN];
  makeFrame(f, 1000, '+');
  f[0] = 0x04;
  f[FRAME_LEN - 1] ^= 0x03 ^ 0x04;   // checksum is right, only the product differs
  TEST_ASSERT_FALSE(parser.feed(f, FRAME_LEN, r));
}

static void test_damaged_frame_does_not_hide_the_next() {
  uint8_t f[2 * FRAME_LEN];
  makeFrame(f, 900, '+');
  makeFrame(f + FRAME_LEN, 700, '+');
  f[FRAME_LEN - 1] ^= 0x55;
  TEST_ASSERT_TRUE(parser.feed(f, sizeof(f), r));
  TEST_ASSERT_EQUAL_FLOAT(7.0f, r.grams);
}

static void test_long_stream_split_at_changing_points() {
  uint8_t f[FRAME_LEN];
  int got = 0;
  for (int i = 0; i < 1000; i++) {
    makeFrame(f, i * 10, '+');
    size_t cut = 1 + i % (FRAME_LEN - 1);
    got += parser.feed(f, cut, r);
    got += parser.feed(f + cut, FRAME_LEN - cut, r);
  }
  TEST_ASSERT_EQUAL(1000, got);
  TEST_ASSERT_EQUAL_FLOAT(99.9f, r.grams);
}

static void test_reads_on_after_oversized_data() {
  uint8_t big[500];
  memset(big, 0xAA, sizeof(big));
  TEST_ASSERT_FALSE(parser.feed(big, sizeof(big), r));
  TEST_ASSERT_TRUE(parser.feed(ZERO, FRAME_LEN, r));   // without a reset
}

static void test_name_detection() {
  TEST_ASSERT_TRUE(isBookooName("BOOKOO_SC_U 123456"));
  TEST_ASSERT_TRUE(isBookooName("bookoo_sc"));
  TEST_ASSERT_TRUE(isBookooName("BOOKOO"));
  TEST_ASSERT_FALSE(isBookooName("BOOK"));
  TEST_ASSERT_FALSE(isBookooName("LUNAR-2B41"));
  TEST_ASSERT_FALSE(isBookooName(""));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_recorded_frames);
  RUN_TEST(test_large_weight_uses_all_three_bytes);
  RUN_TEST(test_invalid_battery_is_reported_as_unknown);
  RUN_TEST(test_wrong_checksum_is_ignored);
  RUN_TEST(test_split_frame);
  RUN_TEST(test_joined_frames_give_the_newest);
  RUN_TEST(test_recovers_after_garbage);
  RUN_TEST(test_other_frame_types_are_not_weight);
  RUN_TEST(test_endless_garbage_does_not_overflow);
  RUN_TEST(test_commands);
  RUN_TEST(test_command_with_data_bytes);
  RUN_TEST(test_negative_sign_as_flag_01);
  RUN_TEST(test_wrong_product_is_ignored);
  RUN_TEST(test_damaged_frame_does_not_hide_the_next);
  RUN_TEST(test_long_stream_split_at_changing_points);
  RUN_TEST(test_reads_on_after_oversized_data);
  RUN_TEST(test_name_detection);
  return UNITY_END();
}
