// Unit tests for the shot logic, with a fake scale and made-up weight readings.
//   pio test -e test
#include <unity.h>
#include <string>
#include "AcaiaScale.h"
#include "Backup.h"
#include "Elapsed.h"
#include "PlotAxis.h"
// the code under test, built into this test program
#include "Brew.cpp"
#include "Recipes.cpp"
#include "Settings.cpp"

// --- fake scale: records the commands it gets -----------------------------------
AcaiaScale scale;
static std::string sent;   // T = tare, S = start timer, P = stop timer, R = reset timer
void AcaiaScale::begin() { state_ = ScaleState::Connected; }
void AcaiaScale::tare() { sent += 'T'; }
void AcaiaScale::startTimer() { sent += 'S'; }
void AcaiaScale::stopTimer() { sent += 'P'; }
void AcaiaScale::resetTimer() { sent += 'R'; }
bool AcaiaScale::poll(float&, uint32_t&) { weightMs_ = millis(); return true; }   // keeps readings fresh
void backup::markDirty() {}

static uint32_t now;   // simulated time of the weight readings

static void weigh(Brew& b, float grams, uint32_t forMs) {   // 10 readings per second
  float g;
  uint32_t at;
  for (uint32_t end = now + forMs; now < end; now += 100) {
    scale.poll(g, at);
    b.onWeight(grams, now);
    b.tick(now);
  }
}

static float pour(Brew& b, float from, float to, float gramsPerSecond) {
  float g, w = from;
  uint32_t at;
  for (; w < to; w += gramsPerSecond / 10, now += 100) {
    scale.poll(g, at);
    b.onWeight(w, now);
    b.tick(now);
  }
  return w;
}

void setUp() {
  settings = Settings();
  recipes::load();
  recipes::setActive(0);   // Espresso 18 g, 1:2, auto stop after 4 s
  scale.begin();
  sent.clear();
  now = 10000;
}
void tearDown() {}

// --- time helpers -----------------------------------------------------------------
static void test_elapsed() {
  TEST_ASSERT_EQUAL_UINT32(250, elapsedMs(1250, 1000));
  TEST_ASSERT_EQUAL_UINT32(0, elapsedMs(1000, 1000));
  TEST_ASSERT_EQUAL_UINT32(0, elapsedMs(1000, 1001));        // timestamp newer than "now"
  TEST_ASSERT_EQUAL_UINT32(20, elapsedMs(10, 0xFFFFFFF6u));  // across a millis() overflow
}

static void test_plot_time_step_keeps_few_labels() {
  TEST_ASSERT_EQUAL_FLOAT(5, plotTimeStep(30));
  TEST_ASSERT_EQUAL_FLOAT(10, plotTimeStep(60));
  TEST_ASSERT_EQUAL_FLOAT(20, plotTimeStep(160));
  TEST_ASSERT_EQUAL_FLOAT(60, plotTimeStep(300));
  TEST_ASSERT_EQUAL_FLOAT(120, plotTimeStep(600));
  const float spans[] = {30, 41, 81, 161, 361, 1440, 1441, 7200, 86400, 4294967.0f};
  for (float s : spans) TEST_ASSERT_LESS_OR_EQUAL_FLOAT(13, s / plotTimeStep(s));
}

// --- shot logic ---------------------------------------------------------------------
static void test_cup_is_tared() {
  Brew b;
  b.begin();
  weigh(b, 0, 2000);
  TEST_ASSERT_EQUAL_STRING("", sent.c_str());
  pour(b, 0, 182.4f, 600);   // a cup takes a few readings to land
  weigh(b, 182.4f, 2000);
  TEST_ASSERT_TRUE(sent.find('T') != std::string::npos);
  TEST_ASSERT_TRUE(b.state() == BrewState::TarePending);
  weigh(b, 0, 2000);
  TEST_ASSERT_TRUE(b.state() == BrewState::Armed);
}

static void test_no_auto_tare_when_switched_off() {
  settings.autoTare = false;
  Brew b;
  b.begin();
  weigh(b, 0, 2000);
  weigh(b, 182.4f, 3000);
  TEST_ASSERT_TRUE(sent.find('T') == std::string::npos);
}

static void test_shot_starts_and_stops_by_itself() {
  Brew b;
  b.begin();
  weigh(b, 0, 2000);
  float w = pour(b, 0, 36, 1.5f);   // 24 s
  TEST_ASSERT_TRUE(b.state() == BrewState::Running);
  TEST_ASSERT_TRUE(b.timerRunning());
  TEST_ASSERT_EQUAL_STRING("RS", sent.c_str());
  TEST_ASSERT_TRUE(b.takeTargetReached());
  weigh(b, w, 6000);
  TEST_ASSERT_TRUE(b.state() == BrewState::Finished);
  TEST_ASSERT_FALSE(b.timerRunning());
  TEST_ASSERT_EQUAL_STRING("RSP", sent.c_str());
  TEST_ASSERT_FLOAT_WITHIN(0.1f, w, b.finalWeight());
  TEST_ASSERT_FLOAT_WITHIN(1.0f, 24, b.lastShotSeconds());   // without the 4 s of waiting
}

static void test_flow_rate() {
  Brew b;
  b.begin();
  weigh(b, 0, 2000);
  pour(b, 0, 20, 2.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.2f, 2.0f, b.flow());
}

static void test_weighing_beans_does_not_start_a_shot() {
  Brew b;
  b.begin();
  weigh(b, 0, 2000);
  b.setDosing(true);
  pour(b, 0, 18, 3);
  weigh(b, 18, 3000);
  TEST_ASSERT_TRUE(b.state() == BrewState::Armed);
  TEST_ASSERT_EQUAL_STRING("", sent.c_str());
}

// Regression: START uses the current time, the next reading was taken just before.
// Its age wrapped around to 4294967 s and the plot froze the display for 30 s per frame.
static void test_reading_older_than_manual_start() {
  Brew b;
  b.begin();
  delay(50);
  b.toggleTimer();
  uint32_t start = millis();
  b.onWeight(0.1f, start - 20);
  b.onWeight(0.2f, start + 100);
  b.onWeight(0.3f, start + 200);
  TEST_ASSERT_TRUE(b.state() == BrewState::Running);
  for (int i = 0; i < b.sampleCount(); i++) TEST_ASSERT_LESS_THAN_FLOAT(2, b.sample(i).t);
  TEST_ASSERT_GREATER_THAN(1, b.sampleCount());
  TEST_ASSERT_LESS_THAN_FLOAT(2, b.timerSeconds(start - 20));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_elapsed);
  RUN_TEST(test_plot_time_step_keeps_few_labels);
  RUN_TEST(test_cup_is_tared);
  RUN_TEST(test_no_auto_tare_when_switched_off);
  RUN_TEST(test_shot_starts_and_stops_by_itself);
  RUN_TEST(test_flow_rate);
  RUN_TEST(test_weighing_beans_does_not_start_a_shot);
  RUN_TEST(test_reading_older_than_manual_start);
  return UNITY_END();
}
