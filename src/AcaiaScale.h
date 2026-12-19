#pragma once
#include <Arduino.h>
#include <vector>
#include "Bookoo.h"
#include "Elapsed.h"

// BLE driver for Acaia scales (Lunar, Pearl S, Pyxis, ...) and the
// BOOKOO Themis Ultra. The brand is detected from the advertised name and
// the GATT services found after connecting.
// Runs its own FreeRTOS task: scanning, connecting, heartbeat and
// automatic reconnect as soon as the scale is switched on again.

enum class ScaleState : uint8_t {
  Idle,          // BLE stack not started / paused
  Searching,     // scanning for the paired scale
  Connecting,
  Connected,     // connected and receiving weight
  Discovering,   // setup mode: listing all nearby supported scales
};

enum class ScaleBrand : uint8_t { Unknown, Acaia, Bookoo };

struct FoundScale {
  String  name;
  String  address;
  int     rssi;
};

class AcaiaScale {
 public:
  void begin();

  // Pairing target ("" = connect to the first Acaia scale found).
  void setTarget(const String& address);

  // Setup mode: scan and list scales instead of connecting.
  void startDiscovery();
  void stopDiscovery();
  std::vector<FoundScale> discovered();

  // Commands (queued, executed on the BLE task).
  void tare();
  void startTimer();
  void stopTimer();
  void resetTimer();
  void disconnect();

  ScaleState state() const { return state_; }
  bool       bleReady() const { return bleReady_; }   // Bluetooth stack (and the C6 link) is up
  bool       connected() const { return state_ == ScaleState::Connected; }
  String     connectedName();
  String     connectedAddress();
  ScaleBrand brand() const { return brand_; }

  // Latest weight. Returns true when a new reading arrived since last call.
  bool  poll(float& grams, uint32_t& atMs);
  float weight() const { return weight_; }
  int   battery() const { return battery_; }   // -1 = unknown
  uint32_t lastPacketMs() const { return lastPacketMs_; }
  // Connected and weight readings are arriving (Lunar and Themis Ultra send ~10 per second).
  bool  weightFresh() const {
    return connected() && elapsedMs(millis(), weightMs_) < 1500;
  }

  // Internal (called from BLE callbacks)
  void onNotify(const uint8_t* data, size_t len);
  void onDisconnected();
  void onAdvertised(const String& name, const String& addr, int rssi, void* dev);

 private:
  static void taskEntry(void* arg);
  void taskLoop();
  bool connectTo(void* advertisedDevice);
  void sendRaw(const uint8_t* data, size_t len);
  void sendMessage(uint8_t type, const uint8_t* payload, size_t len);
  void sendIdent();
  void handleMessage(const uint8_t* msg, size_t len);
  void decodeWeight(const uint8_t* p, size_t len);
  void onNotifyBookoo(const uint8_t* data, size_t len);
  void sendBookoo(uint8_t cmd);
  void subscribe();

  enum Cmd : uint8_t { CMD_TARE, CMD_TSTART, CMD_TSTOP, CMD_TRESET, CMD_DISCONNECT };

  void*           cmdQueue_ = nullptr;   // QueueHandle_t
  void*           lock_ = nullptr;       // SemaphoreHandle_t
  volatile ScaleState state_ = ScaleState::Idle;
  volatile bool   discoveryMode_ = false;
  volatile bool   linkLost_ = false;
  volatile bool   bleReady_ = false;
  volatile ScaleBrand brand_ = ScaleBrand::Unknown;
  String          target_;
  String          connName_, connAddr_;
  std::vector<FoundScale> found_;
  void*           pendingDevice_ = nullptr;   // BLEAdvertisedDevice* to connect to

  volatile float    weight_ = 0;
  volatile bool     newWeight_ = false;
  volatile uint32_t weightMs_ = 0;
  volatile int      battery_ = -1;
  volatile uint32_t lastPacketMs_ = 0;
  uint32_t          connectedMs_ = 0;
  int               reidents_ = 0;

  uint8_t  rx_[128];   // Acaia reassembly buffer
  size_t   rxLen_ = 0;
  bookoo::Parser bookoo_;
};

extern AcaiaScale scale;
